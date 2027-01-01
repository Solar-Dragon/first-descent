/*
 * Host test of the wave plan and the enemies' movement, on real tunnels:
 * determinism, nothing in rock, a way through for the module at every speed,
 * pacing, formation sizes, growing density and hits.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/config.h"
#include "../src/enemy.h"
#include "../src/tunnel.h"
#include "../src/worlddef.h"

#define SEEDS 40 /* default, pass a number for more */
#define START_Y (SECTOR_ROWS * TUNNEL_TILE_SIZE - PLAY_HEIGHT)
#define START_X (160 - MODULE_SIZE / 2)
#define X_COUNT (320 - MODULE_SIZE + 1)
/* Sideways pixels per frame of the module, without the little inertia */
#define STEER (SIDE_MAX >> 8)
/* Parts of the first sector whose density is compared, pixels flown */
#define EARLY_END 6000
#define LATE_FROM 10000
/* Frames a drone already on the screen is allowed to leave no escape */
#define COMMITTED 40

static uint8_t s_pMap[SECTOR_ROWS][TUNNEL_COLS]; /* by map row, top first */
static uint32_t s_pRock[SECTOR_ROWS];
static tWavePlan s_sPlan, s_sAgain;
static uint8_t s_pBlocked[START_Y + 1][X_COUNT];
static uint8_t s_pCan[START_Y + 1][X_COUNT];
static uint8_t s_pWall[START_Y + 1][X_COUNT];
static uint8_t s_pWallCan[START_Y + 1][X_COUNT]; /* the same without enemies */

static long s_lSpawns, s_lByFormation[FORMATION_COUNT], s_lWaves;
static long s_lByWave;
static long s_lShortWaves, s_lLongRests; /* outside the target */
static long s_lTight; /* wave starts at top speed which need foresight */
static int s_iMaxAlive, s_iMinWave = 1 << 30, s_iMaxWave, s_iMinRest = 1 << 30, s_iMaxRest;
static long s_lBySize[FORMATION_COUNT][FORMATION_MAX_MEMBERS + 1];
static long s_lEarlyDrones, s_lLateDrones, s_lEarlyPx, s_lLatePx;
static long s_lDarkFrames, s_lDarkBeside, s_lDarkOverColumn; /* at cruise speed */
static long s_lRestsOver4, s_lRestsOver5;
static long s_lGateRests, s_lGateRestFrames;
static int s_iMaxGateRest;
static uint32_t s_ulSeed;

/* Frames without a drone at cruise speed: anywhere, and around a gate */
#define REST_MAX 300
#define GATE_REST_MAX 275

#define CHECK(isOk, ...) do { \
	if(!(isOk)) { \
		printf("FAIL (seed %u): ", s_ulSeed); \
		printf(__VA_ARGS__); \
		printf("\n"); \
		exit(1); \
	} \
} while(0)

/*
 * Does the flight from distance iFrom to iTo pass a gate? The rest there has a
 * limit of its own.
 */
static int isGateWithin(int iFrom, int iTo) {
	for(int i = 0; i < GATE_COUNT; ++i) {
		int iSeen = (GATE_ROW(i) + GATE_ROWS) * TUNNEL_TILE_SIZE - PLAY_HEIGHT;
		if(iFrom < iSeen + MODULE_SCREEN_Y && iTo > iSeen - GATE_ROWS * 16 - GATE_CALM_BEFORE) {
			return 1;
		}
	}
	return 0;
}

static void generate(uint32_t ulSeed) {
	static uint32_t pMask[SECTOR_ROWS + 1];
	static int8_t pCells[SECTOR_ROWS + 1];
	tTunnel sTunnel;

	tunnelInit(&sTunnel, ulSeed, &g_sVeridie.sTunnel);
	tunnelAddGates(&sTunnel);
	for(int i = 0; i <= SECTOR_ROWS; ++i) {
		pMask[i] = tunnelNextRow(&sTunnel, &pCells[i]);
	}
	for(int i = 0; i < SECTOR_ROWS; ++i) {
		int y = SECTOR_ROWS - 1 - i;
		tunnelBuildTiles(i ? pMask[i - 1] : pMask[0], pMask[i], pMask[i + 1], i, s_pMap[y]);
		s_pRock[y] = pMask[i];
	}
}

static int isSolid(int x, int y) {
	return tunnelTileIsSolid(s_pMap[y / 16][x / 16], x % 16, y % 16);
}

static int isBoxInRock(int x, int y, int iSize) {
	for(int dy = 0; dy < iSize; ++dy) {
		for(int dx = 0; dx < iSize; ++dx) {
			if(x + dx < 0 || x + dx >= 320 || isSolid(x + dx, y + dy)) {
				return 1;
			}
		}
	}
	return 0;
}

/* The same points as worldIsCrash() */
static int isWallCrash(int x, int y) {
	static const int pX[] = {HIT_LEFT, (HIT_LEFT + HIT_RIGHT) / 2, HIT_RIGHT};
	static const int pY[] = {HIT_TOP, 13, 20, HIT_BOTTOM};
	for(int j = 0; j < 4; ++j) {
		for(int i = 0; i < 3; ++i) {
			if(isSolid(x + pX[i], y + pY[j])) {
				return 1;
			}
		}
	}
	return 0;
}

/* Which positions have a way on, last frame first */
static void findWays(uint8_t (*pBlocked)[X_COUNT], uint8_t (*pCan)[X_COUNT], int iFrames) {
	for(int t = iFrames; t >= 0; --t) {
		for(int x = 0; x < X_COUNT; ++x) {
			uint8_t isCan = 0;
			if(!pBlocked[t][x]) {
				if(t == iFrames) {
					isCan = 1;
				}
				else {
					for(int d = -STEER; d <= STEER; ++d) {
						if(x + d >= 0 && x + d < X_COUNT && pCan[t + 1][x + d]) {
							isCan = 1;
							break;
						}
					}
				}
			}
			pCan[t][x] = isCan;
		}
	}
}

/*
 * Flies the whole sector at a constant speed with the game's own enemy code.
 * Checks that nothing is in rock, nothing is left out and, going backwards,
 * that there is a way through the whole sector, and from any place the module
 * may be in when a wave begins, as long as the tunnel alone lets it through.
 */
static void flySector(int iSpeed) {
	static int pSpawnFrame[WAVE_MAX_SPAWNS];
	static uint8_t pSeen[WAVE_MAX_SPAWNS];
	int iFrames = (START_Y - 1) / iSpeed;
	uint16_t uwNext = 0;
	int iFirstBusy = -1, iBusyFrom = -1, iEmptyFrom = -1, iLastBusy = -1;

	memset(pSeen, 0, sizeof(pSeen));
	enemiesReset(&s_sPlan, s_pRock);

	for(int t = 0; t <= iFrames; ++t) {
		int iCameraY = START_Y - t * iSpeed;
		if(t) {
			enemiesUpdate(iCameraY, iSpeed, START_X);
		}
		while(uwNext < s_sPlan.uwCount && iCameraY <= s_sPlan.pSpawns[uwNext].uwTriggerY) {
			pSpawnFrame[uwNext++] = t;
		}

		int iAlive = 0, iVisible = 0;
		int iDark = 0, iOthers = 0, iColumn = 0;
		for(int i = 0; i < ENEMY_MAX; ++i) {
			const tEnemy *pEnemy = enemiesGet(i);
			if(pEnemy->ubState != ENEMY_ALIVE) {
				continue;
			}
			++iAlive;
			if(!pEnemy->uwT) {
				pSeen[pEnemy->uwSpawn] |= 1 << pEnemy->ubMember;
			}
			int iY = pEnemy->lY - iCameraY;
			if(iY <= -DRONE_SIZE || iY >= PLAY_HEIGHT) {
				continue;
			}
			++iVisible;
			iDark += pEnemy->ubType == ENEMY_DARK;
			iOthers += pEnemy->ubType != ENEMY_DARK;
			iColumn += pEnemy->ubType != ENEMY_DARK &&
				s_sPlan.pSpawns[pEnemy->uwSpawn].ubFormation == FORMATION_COLUMN;
			/* Testing every pixel of every frame is slow: every third one */
			if(!(t % 3)) {
				CHECK(
					!isBoxInRock(pEnemy->wX, pEnemy->lY, DRONE_SIZE),
					"formation %d in rock at speed %d, x %d y %d, spawn %d",
					s_sPlan.pSpawns[pEnemy->uwSpawn].ubFormation, iSpeed,
					pEnemy->wX, (int)pEnemy->lY, pEnemy->uwSpawn
				);
			}
			if(pEnemy->ubType == ENEMY_DARK) {
				CHECK(iY + DRONE_SIZE < MODULE_SCREEN_Y, "Dark Drone comes down to the module");
			}
		}
		s_iMaxAlive = iAlive > s_iMaxAlive ? iAlive : s_iMaxAlive;

		for(int x = 0; x < X_COUNT; ++x) {
			s_pWall[t][x] = isWallCrash(x, iCameraY + MODULE_SCREEN_Y);
			s_pBlocked[t][x] = s_pWall[t][x] || enemiesCheckCrash(x, iCameraY) == CRASH_DRONE;
		}

		/* Pacing as seen at cruise speed */
		if(iSpeed * 0x100 == SPEED_CRUISE) {
			s_lDarkFrames += iDark > 0;
			s_lDarkBeside += iDark && iOthers;
			s_lDarkOverColumn += iDark && iColumn;
			if(iVisible) {
				if(iFirstBusy < 0) {
					iFirstBusy = iBusyFrom = t;
					CHECK(
						t >= (s_ulSeed % 4 == 3 ? 150 : 500),
						"enemies %d frames after the start", t
					);
				}
				else if(iEmptyFrom >= 0 && t - iEmptyFrom >= 75) {
					/* That was a rest, the wave before it is over */
					int iWave = iLastBusy + 1 - iBusyFrom, iRest = t - iEmptyFrom;
					CHECK(iWave <= 525, "wave of %d frames at %d", iWave, iBusyFrom);
					if(isGateWithin(iEmptyFrom * iSpeed, t * iSpeed)) {
						CHECK(iRest <= GATE_REST_MAX, "rest of %d frames at a gate", iRest);
						++s_lGateRests;
						s_lGateRestFrames += iRest;
						s_iMaxGateRest = iRest > s_iMaxGateRest ? iRest : s_iMaxGateRest;
					}
					s_iMinWave = iWave < s_iMinWave ? iWave : s_iMinWave;
					s_iMaxWave = iWave > s_iMaxWave ? iWave : s_iMaxWave;
					s_iMinRest = iRest < s_iMinRest ? iRest : s_iMinRest;
					s_iMaxRest = iRest > s_iMaxRest ? iRest : s_iMaxRest;
					++s_lWaves;
					/*
					 * Targets 6-10 s and 2-3 s. Where the tunnel is too narrow or
					 * split for a formation, a wave ends early or starts late.
					 */
					s_lShortWaves += iWave < 275;
					s_lLongRests += iRest > 175;
					s_lRestsOver4 += iRest > 200;
					s_lRestsOver5 += iRest > 250;
					iBusyFrom = t;
				}
				iEmptyFrom = -1;
				iLastBusy = t;
			}
			else if(iEmptyFrom < 0) {
				iEmptyFrom = t;
			}
		}
	}

	for(uint16_t i = 0; i < uwNext; ++i) {
		int iAll = (1 << s_sPlan.pSpawns[i].ubCount) - 1;
		CHECK(pSeen[i] == iAll, "spawn %d incomplete: %d of %d at speed %d", i, pSeen[i], iAll, iSpeed);
	}

	findWays(s_pBlocked, s_pCan, iFrames);
	findWays(s_pWall, s_pWallCan, iFrames);
	CHECK(s_pCan[0][START_X], "no way through the sector at speed %d", iSpeed);
	/* When a wave begins, any place will do: the player need not guess */
	for(uint16_t i = 0; i < uwNext; ++i) {
		if(i && s_sPlan.pSpawns[i].ubWave == s_sPlan.pSpawns[i - 1].ubWave) {
			continue;
		}
		int t = pSpawnFrame[i];
		s_lByWave += iSpeed == SPEED_MAX >> 8;
		uint8_t isTight = 0;
		for(int x = 0; x < X_COUNT; ++x) {
			/* Unless an older enemy is about to run into that place anyway */
			int isDoomed = 0;
			for(int u = t; u < t + COMMITTED && u <= iFrames; ++u) {
				isDoomed |= s_pBlocked[u][x];
			}
			if(isDoomed || !s_pWallCan[t][x] || s_pCan[t][x]) {
				continue;
			}
			/*
			 * At top speed a few places are too far from the lane: the module has
			 * to be on the way there when the wave comes, or fly slower.
			 */
			CHECK(
				iSpeed == SPEED_MAX >> 8,
				"no way through wave of spawn %d (formation %d) from x %d at speed %d",
				i, s_sPlan.pSpawns[i].ubFormation, x, iSpeed
			);
			isTight = 1;
		}
		s_lTight += isTight;
	}
}

static void checkPacingShare(void) {
	printf(
		"waves under 5.5 s: %ld, rests over 3.5 s: %ld, of %ld\n",
		s_lShortWaves, s_lLongRests, s_lWaves
	);
	/* One wave in four ends or starts at a gate, many of those are short */
	CHECK(s_lShortWaves * 6 <= s_lWaves, "too many short waves");
	CHECK(s_lLongRests * 8 <= s_lWaves, "too many long rests");
	CHECK(s_iMaxRest <= REST_MAX, "rest of %d frames", s_iMaxRest);
}

static void checkIntro(void) {
	static const uint8_t pOrder[] = {
		FORMATION_COLUMN, FORMATION_WEDGE, FORMATION_SNAKE, FORMATION_CROSSER,
		FORMATION_DARK
	};
	int iSeen = 0, iIntroWave = -1, iLastWave = -1;
	uint8_t pIsSeen[5] = {0};
	for(uint16_t i = 0; i < s_sPlan.uwCount && iSeen < 5; ++i) {
		const tSpawn *pSpawn = &s_sPlan.pSpawns[i];
		uint8_t ubFormation = pSpawn->ubFormation;
		if(!pIsSeen[ubFormation]) {
			/* A newcomer opens a wave of its own */
			CHECK(
				ubFormation == pOrder[iSeen] && pSpawn->ubWave != iLastWave,
				"formation %d out of order or not alone", ubFormation
			);
			pIsSeen[ubFormation] = 1;
			++iSeen;
			iIntroWave = pSpawn->ubWave;
		}
		else {
			/* Only columns may follow it, or go ahead while it has no room */
			CHECK(
				ubFormation == FORMATION_COLUMN ||
				(pSpawn->ubWave == iIntroWave && ubFormation == pOrder[iSeen - 1]),
				"intro wave %d mixed", pSpawn->ubWave
			);
		}
		iLastWave = pSpawn->ubWave;
	}
	CHECK(iSeen == 5, "only %d formations introduced", iSeen);
}

/* Formation sizes, and how many drones the parts of the first sector hold */
static void countSpawns(uint16_t uwSector) {
	int32_t lLast = 0;
	for(uint16_t i = 0; i < s_sPlan.uwCount; ++i) {
		const tSpawn *pSpawn = &s_sPlan.pSpawns[i];
		const tFormation *pFormation = &g_pFormations[pSpawn->ubFormation];
		int iSize = pSpawn->ubCount;
		CHECK(
			iSize >= pFormation->ubCountMin && iSize <= pFormation->ubCount &&
			!((pFormation->ubCount - iSize) % pFormation->ubCountStep),
			"formation %d with %d members", pSpawn->ubFormation, iSize
		);
		++s_lByFormation[pSpawn->ubFormation];
		++s_lBySize[pSpawn->ubFormation][iSize];
		int32_t lAt = START_Y - pSpawn->uwTriggerY;
		lLast = lAt > lLast ? lAt : lLast;
		if(!uwSector) {
			s_lEarlyDrones += lAt < EARLY_END ? iSize : 0;
			s_lLateDrones += lAt >= LATE_FROM ? iSize : 0;
		}
	}
	s_lSpawns += s_sPlan.uwCount;
	if(!uwSector) {
		CHECK(lLast > LATE_FROM, "sector plan ends at %d", (int)lLast);
		s_lEarlyPx += EARLY_END;
		s_lLatePx += lLast - LATE_FROM;
	}
}

/*
 * One formation of every size in an empty corridor, shot at until it is gone:
 * it is cleared with the last member, not before.
 */
static void checkHits(void) {
	static uint32_t pRock[SECTOR_ROWS];
	static tWavePlan sPlan;
	for(int i = 0; i < SECTOR_ROWS; ++i) {
		pRock[i] = 0x80001;
	}
	for(int f = 0; f < FORMATION_COUNT; ++f) {
		const tFormation *pFormation = &g_pFormations[f];
		for(
			int iSize = pFormation->ubCount; iSize >= pFormation->ubCountMin;
			iSize -= pFormation->ubCountStep
		) {
			sPlan.uwCount = 1;
			sPlan.pSpawns[0] = (tSpawn){
				.uwTriggerY = 1000, .wX = 140, .wMin = 100, .wMax = 180,
				.ubFormation = f, .ubSpread = pFormation->ubSpread, .ubCount = iSize
			};
			enemiesReset(&sPlan, pRock);
			/* The camera stops soon, so that all members get onto the screen */
			int iCameraY = 960;
			enemiesUpdate(1000, 0, 40);
			for(int t = 0; t < 180; ++t) {
				enemiesUpdate(iCameraY, 0, 40);
			}
			int iHits = 0, iAlive = 0;
			for(int i = 0; i < ENEMY_MAX; ++i) {
				const tEnemy *pEnemy = enemiesGet(i);
				iAlive += pEnemy->ubState == ENEMY_ALIVE;
				while(pEnemy->ubState == ENEMY_ALIVE) {
					CHECK(!enemiesIsCleared(0), "cleared too early");
					/* Let the armour after the last hit run out */
					while(pEnemy->ubArmour) {
						enemiesUpdate(iCameraY, 0, 40);
					}
					CHECK(
						enemiesHitByShot(pEnemy->wX + 14, SHOT_WIDTH, pEnemy->lY, pEnemy->lY + 40, iCameraY, 0, 0) >= 0,
						"shot misses formation %d", f
					);
					++iHits;
				}
			}
			int iExpected = iSize * (pFormation->ubType == ENEMY_DARK ? 3 : 1);
			CHECK(
				iAlive > 0 && iHits == iExpected,
				"formation %d of %d took %d hits", f, iSize, iHits
			);
			CHECK(enemiesIsCleared(0) && enemiesClearedCount() == 1, "formation %d not remembered", f);
		}
	}
}

/*
 * A Dark Drone's shot, aimed at a module standing anywhere in a corridor of the
 * narrowest width, must leave a way out to one side.
 */
static void checkShotDodge(void) {
	static uint32_t pRock[SECTOR_ROWS];
	static tWavePlan sPlan;
	const int iLeft = 7 * 16, iRight = 12 * 16; /* 5 tiles */
	for(int i = 0; i < SECTOR_ROWS; ++i) {
		pRock[i] = 0xFF07F;
	}
	sPlan.uwCount = 1;
	sPlan.pSpawns[0] = (tSpawn){.uwTriggerY = 1000, .wX = iLeft + 20, .ubFormation = FORMATION_DARK, .ubCount = 1};
	/* The hitbox against the walls, which begin outside the corridor */
	int iMin = iLeft - HIT_LEFT, iMax = iRight - 1 - HIT_RIGHT;
	int iShots = 0;
	for(int iStart = iMin; iStart <= iMax; ++iStart) {
		int isEscaped = 0;
		for(int iWay = -1; iWay <= 1; ++iWay) {
			enemiesReset(&sPlan, pRock);
			int x = iStart, isHit = 0, iFired = -1;
			for(int t = 0; t < 200 && !isHit; ++t) {
				enemiesUpdate(1000 - t * 2, 2, x);
				if(iFired < 0 && enemiesGetShot(0)->isActive) {
					iFired = t;
					++iShots;
				}
				/* 8 frames to react */
				if(iFired >= 0 && t >= iFired + 8) {
					x += iWay * STEER;
					x = x < iMin ? iMin : (x > iMax ? iMax : x);
				}
				isHit = enemiesCheckCrash(x, 1000 - t * 2) == CRASH_SHOT;
				if(iFired >= 0 && !enemiesGetShot(0)->isActive) {
					break;
				}
			}
			CHECK(iFired >= 0, "Dark Drone never fires");
			isEscaped |= !isHit;
		}
		CHECK(isEscaped, "no escape from a shot at x %d", iStart);
	}
}

/*
 * Every later sector is harder: more drones to the thousand pixels in the third
 * than in the second, in the sixth than in the third. No waves in the boss's
 * cavern above the tunnel.
 */
static void checkLaterSectors(int iSeeds) {
	static const uint16_t pSectors[] = {1, 2, 5};
	double pDensity[3];
	for(int s = 0; s < 3; ++s) {
		long lDrones = 0, lPx = 0;
		for(s_ulSeed = 0; s_ulSeed < (uint32_t)iSeeds; ++s_ulSeed) {
			generate(s_ulSeed);
			wavePlan(&s_sPlan, s_ulSeed, pSectors[s], s_pRock, SECTOR_ROWS, 0, &g_sVeridie.sWaves);
			int32_t lLast = 0;
			for(uint16_t i = 0; i < s_sPlan.uwCount; ++i) {
				lDrones += s_sPlan.pSpawns[i].ubCount;
				int32_t lAt = START_Y - s_sPlan.pSpawns[i].uwTriggerY;
				lLast = lAt > lLast ? lAt : lLast;
			}
			lPx += lLast;
			/* The top 300 rows left to the cavern */
			wavePlan(&s_sPlan, s_ulSeed, pSectors[s], s_pRock, SECTOR_ROWS, 300, &g_sVeridie.sWaves);
			for(uint16_t i = 0; i < s_sPlan.uwCount; ++i) {
				CHECK(
					s_sPlan.pSpawns[i].uwTriggerY > 300 * TUNNEL_TILE_SIZE,
					"a wave in the cavern"
				);
			}
		}
		pDensity[s] = 1000.0 * lDrones / lPx;
	}
	printf(
		"drones per 1000 px in sectors 2, 3 and 6: %.2f, %.2f, %.2f\n",
		pDensity[0], pDensity[1], pDensity[2]
	);
	CHECK(pDensity[1] > pDensity[0] && pDensity[2] > pDensity[1], "no harder");
}

int main(int argc, char **argv) {
	int iSeeds = argc > 1 ? atoi(argv[1]) : SEEDS;

	checkHits();
	checkShotDodge();
	for(s_ulSeed = 0; s_ulSeed < (uint32_t)iSeeds; ++s_ulSeed) {
		/* The first sector introduces the types, later ones start dense */
		uint16_t uwSector = s_ulSeed % 4 == 3;
		generate(s_ulSeed);
		memset(&s_sPlan, 0, sizeof(s_sPlan));
		memset(&s_sAgain, 0, sizeof(s_sAgain));
		wavePlan(&s_sPlan, s_ulSeed, uwSector, s_pRock, SECTOR_ROWS, 0, &g_sVeridie.sWaves);
		wavePlan(&s_sAgain, s_ulSeed, uwSector, s_pRock, SECTOR_ROWS, 0, &g_sVeridie.sWaves);
		CHECK(!memcmp(&s_sPlan, &s_sAgain, sizeof(s_sPlan)), "not deterministic");
		CHECK(s_sPlan.uwCount > 20 && s_sPlan.uwCount < WAVE_MAX_SPAWNS, "%d spawns", s_sPlan.uwCount);
		if(!uwSector) {
			checkIntro();
		}
		countSpawns(uwSector);
		for(int iSpeed = SPEED_MIN >> 8; iSpeed <= SPEED_MAX >> 8; iSpeed *= 2) {
			flySector(iSpeed);
		}
	}
	printf("wave starts needing foresight at top speed: %ld of %ld\n", s_lTight, s_lByWave);
	CHECK(s_lTight * 100 <= s_lByWave, "too many tight starts");
	checkPacingShare();
	printf("rests over 4 s: %ld, over 5 s: %ld\n", s_lRestsOver4, s_lRestsOver5);
	printf(
		"rests at the gates: %ld, average %.1f s, at most %.1f s at cruise\n",
		s_lGateRests, s_lGateRestFrames / 50.0 / s_lGateRests, s_iMaxGateRest / 50.0
	);
	for(int f = FORMATION_COLUMN; f <= FORMATION_SNAKE; ++f) {
		long lBig = s_lBySize[f][4] + s_lBySize[f][5];
		printf(
			"formation %d by size: 2: %ld, 3: %ld, 4: %ld, 5: %ld\n",
			f, s_lBySize[f][2], s_lBySize[f][3], s_lBySize[f][4], s_lBySize[f][5]
		);
		/* Smaller ones are for narrow places */
		/* A wedge is wide: in a narrow tunnel it has only three */
		int iShare = f == FORMATION_WEDGE ? 40 : 80;
		CHECK(lBig * 100 >= s_lByFormation[f] * iShare, "too many small ones of formation %d", f);
	}
	checkLaterSectors(iSeeds);
	double dEarly = 1000.0 * s_lEarlyDrones / s_lEarlyPx;
	double dLate = 1000.0 * s_lLateDrones / s_lLatePx;
	printf("drones per 1000 px of the first sector: %.2f early, %.2f late\n", dEarly, dLate);
	CHECK(dLate > dEarly * 1.1, "density does not grow");
	printf(
		"Dark Drone on screen at cruise: %.0f s per sector, %.0f %% of it beside a "
		"formation, %.0f %% over a column\n",
		s_lDarkFrames / 50.0 / iSeeds, 100.0 * s_lDarkBeside / s_lDarkFrames,
		100.0 * s_lDarkOverColumn / s_lDarkFrames
	);
	CHECK(s_lDarkBeside * 4 > s_lDarkFrames, "Dark Drone is always alone");
	CHECK(s_iMaxAlive <= ENEMY_MAX, "%d alive", s_iMaxAlive);
	printf(
		"OK: %d seeds, %.0f formations per sector (column %ld, wedge %ld, snake %ld, "
		"crosser %ld, dark %ld), at most %d alive\n",
		iSeeds, (double)s_lSpawns / iSeeds, s_lByFormation[0], s_lByFormation[1],
		s_lByFormation[2], s_lByFormation[3], s_lByFormation[4], s_iMaxAlive
	);
	printf(
		"at cruise speed: %ld waves of %.1f-%.1f s, rests %.1f-%.1f s\n",
		s_lWaves, s_iMinWave / 50.0, s_iMaxWave / 50.0, s_iMinRest / 50.0, s_iMaxRest / 50.0
	);
	return 0;
}

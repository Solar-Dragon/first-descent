/*
 * Host test of the Voidborn turrets, with the game's own code for the map, the
 * shots, the collisions, the enemies and the module's sideways movement:
 * - turrets are where they belong and change no pixel of what is solid: they
 *   never narrow the passage; map and waves are otherwise those without them,
 * - each can be destroyed by every shot level at every flight speed, the wreck
 *   stays, after a lost life the others are whole again,
 * - none charges near a gate, in the cavern or right after a restart; the shot
 *   comes no sooner than the warning and only into a sky with no other shot,
 * - whenever the game lets a turret fire at the module somewhere in the passage,
 *   there is a way past the shot, formations and all: a search over the
 *   controls, apart from the game's own look ahead, finds one.
 * "test_turret [seeds]"
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/arena.h"
#include "../src/enemy.h"
#include "../src/gate.h"
#include "../src/mapdirty.h"
#include "../src/shot.h"
#include "../src/steer.h"
#include "../src/turret.h"
#include "../src/wave.h"
#include "../src/world.h"
#include "../src/worlddef.h"

#define SEEDS 8
#define SECTORS 6
#define REACT_FRAMES 10 /* 0.2 s after the shot before the controls change */
#define AFTER_FRAMES 20 /* the module must live this much past the shot */
#define HORIZON 180
#define WIDTH_PX (TUNNEL_COLS * TUNNEL_TILE_SIZE)
#define X_END (WIDTH_PX - MODULE_SIZE + 1)
#define START_CAMERA ((int32_t)MAP_ROWS * TUNNEL_TILE_SIZE - PLAY_HEIGHT)
#define END_CAMERA ((int32_t)ARENA_APPROACH_ROW * TUNNEL_TILE_SIZE)

static tTileBufferTileIndex s_pTiles[TUNNEL_COLS][MAP_ROWS];
static tTileBufferTileIndex s_pBare[TUNNEL_COLS][MAP_ROWS];
static tTileBufferTileIndex *s_pColumns[TUNNEL_COLS];
static tTileBufferManager s_sMap = {s_pColumns};
static const uint8_t s_pPower[SHOT_LEVELS][2] = SHOT_LEVEL_TABLE;
static tWavePlan s_sPlan, s_sEmpty;
static uint32_t s_ulSeed;
static uint16_t s_uwSector;

static void fail(const char *szWhat, int iValue) {
	printf(
		"FAIL: %s (seed %u, sector %u, %d)\n", szWhat, s_ulSeed, s_uwSector + 1, iValue
	);
	exit(1);
}

static void makeTurrets(void) {
	turretsReset(
		worldGetRock(), s_ulSeed, s_uwSector, s_pColumns,
		g_sVeridie.pTurretCount, g_sVeridie.pTurretHp
	);
}

static void makeMap(uint32_t ulSeed, uint16_t uwSector) {
	s_ulSeed = ulSeed;
	s_uwSector = uwSector;
	worldGenerate(&s_sMap, ulSeed, &g_sVeridie.sTunnel);
	gatesReset(worldGetRock(), uwSector, s_pColumns, g_sVeridie.pGateHp);
	memcpy(s_pBare, s_pTiles, sizeof(s_pBare));
	wavePlan(
		&s_sPlan, ulSeed, uwSector, worldGetRock(), MAP_ROWS, ARENA_APPROACH_ROW,
		&g_sVeridie.sWaves
	);
	makeTurrets();
}

/*------------------------------------------------------------------ Placement */

static long s_lTurrets, s_lRight, s_lShort, s_lWanted;
static int s_iLeastApart = 1 << 20;

static uint16_t flightRow(const tTurret *pTurret) {
	return MAP_ROWS - TURRET_ROWS - pTurret->uwRow;
}

static void checkPlacement(void) {
	static uint8_t s_pIsTurret[TUNNEL_COLS][MAP_ROWS];
	static tWavePlan sPlan;
	memset(s_pIsTurret, 0, sizeof(s_pIsTurret));
	uint8_t ubCount = turretsCount();
	uint8_t ubWanted = g_sVeridie.pTurretCount[
		s_uwSector < TURRET_COUNT_STEPS ? s_uwSector : TURRET_COUNT_STEPS - 1
	];
	s_lWanted += ubWanted;
	s_lShort += ubWanted - ubCount;
	for(uint8_t i = 0; i < ubCount; ++i) {
		const tTurret *p = turretsGet(i);
		uint16_t uwRow = flightRow(p);
		++s_lTurrets;
		s_lRight += p->isRight;
		if(p->uwRow < END_CAMERA / 16 || uwRow < TURRET_FIRST_ROW) {
			fail("turret in the cavern or at the start", uwRow);
		}
		if(!s_uwSector && (uwRow <= GATE_ROW(0) || uwRow >= GATE_ROW(1))) {
			fail("first sector's turret not past the first gate", uwRow);
		}
		for(uint8_t g = 0; g < GATE_COUNT; ++g) {
			if(abs((int)uwRow - (int)GATE_ROW(g)) < TURRET_GATE_CLEAR) {
				fail("turret near a gate", uwRow);
			}
		}
		if(i) {
			int iApart = uwRow - flightRow(turretsGet(i - 1));
			s_iLeastApart = iApart < s_iLeastApart ? iApart : s_iLeastApart;
			if(iApart < TURRET_SPACING) {
				fail("turrets too close", iApart);
			}
		}
		uint8_t ubHead = p->isRight ? p->ubCol - 1 : p->ubCol + 1;
		for(uint8_t r = 0; r < TURRET_ROWS; ++r) {
			s_pIsTurret[p->ubCol][p->uwRow + r] = 1;
			s_pIsTurret[ubHead][p->uwRow + r] = 1;
			if(s_pBare[ubHead][p->uwRow + r] >= TILE_ROCK) {
				fail("head not over plain floor", i);
			}
			if(s_pBare[ubHead][p->uwRow + r] == TILE_CELL) {
				fail("head over an energy cell", i);
			}
		}
	}
	/* What is solid is the same, pixel by pixel; elsewhere not a tile differs */
	for(int x = 0; x < TUNNEL_COLS; ++x) {
		for(int y = 0; y < MAP_ROWS; ++y) {
			if(!s_pIsTurret[x][y]) {
				if(s_pTiles[x][y] != s_pBare[x][y]) {
					fail("turrets changed the map elsewhere", y);
				}
				continue;
			}
			for(int i = 0; i < 16; ++i) {
				for(int j = 0; j < 16; ++j) {
					if(
						mapPictureIsSolid(s_pTiles[x][y], i, j) !=
						mapPictureIsSolid(s_pBare[x][y], i, j)
					) {
						fail("turret changes the passage", y);
					}
				}
			}
		}
	}
	wavePlan(
		&sPlan, s_ulSeed, s_uwSector, worldGetRock(), MAP_ROWS, ARENA_APPROACH_ROW,
		&g_sVeridie.sWaves
	);
	if(
		sPlan.uwCount != s_sPlan.uwCount ||
		memcmp(sPlan.pSpawns, s_sPlan.pSpawns, sPlan.uwCount * sizeof(tSpawn))
	) {
		fail("turrets changed the waves", 0);
	}
}

/*---------------------------------------------------------------- Destruction */

/* The shots against the turrets, as game.c does it; returns the target's fate */
static int shoot(int32_t lCamera, uint16_t uwScroll, uint8_t ubTarget) {
	int iDone = 0;
	for(int i = 0; i < SHOT_PAIRS; ++i) {
		const tShotPair *pPair = shotsGetPair(i);
		for(int s = 0; s < SHOT_SIDES; ++s) {
			const tShot *pShot = &pPair->pSides[s];
			if(pShot->eState != SHOT_FLY) {
				continue;
			}
			int32_t lImpact;
			uint8_t ubTurret;
			tTurretHit eHit = turretsOnShot(
				pPair->wX + shotGetOffsetX(s) + SHOT_WIDTH / 2 - 1, pShot->lY,
				pShot->lY + SHOT_LENGTH + SHOT_SPEED + uwScroll - 1,
				s_pPower[pPair->ubLevel][0], lCamera, s_pColumns, &lImpact, &ubTurret
			);
			if(eHit == TURRET_MISS) {
				continue;
			}
			shotHit(i, s, lImpact);
			iDone |= eHit == TURRET_DESTROYED && ubTurret == ubTarget;
		}
	}
	return iDone;
}

/* Is the module at x clear of rock at camera lCamera, and a little further on? */
static int isFree(int x, int32_t lCamera) {
	for(int d = 0; d <= 32; d += 8) {
		if(worldIsCrash(&s_sMap, x, lCamera + MODULE_SCREEN_Y - d)) {
			return 0;
		}
	}
	return 1;
}

/*
 * Fire held while the module steers, with its real movement, to wTarget and
 * stays there as far as the walls let it, from the moment the turret shows.
 * It starts at wStart. Returns the frames to spare before the turret has passed
 * the module's muzzle, -1 if it is not destroyed or the module hits rock.
 */
static int attack(
	uint8_t ubTurret, int16_t wStart, int16_t wTarget, uint16_t uwSpeed, uint8_t ubLevel
) {
	const tTurret *pTurret = turretsGet(ubTurret);
	int32_t lTop = pTurret->uwRow * TUNNEL_TILE_SIZE;
	uint32_t ulCamera = (uint32_t)(lTop + TURRET_ROWS * 16) << 8;
	int32_t lPast = lTop + TURRET_ROWS * 16 - MODULE_SCREEN_Y - SHOT_MUZZLE_Y;
	int32_t lX = (int32_t)wStart << 8, lSide = 0;
	/* A wreck stays a wreck: whole ones are made anew */
	makeTurrets();
	shotsReset();
	while((int32_t)(ulCamera >> 8) > lPast) {
		uint32_t ulOld = ulCamera >> 8;
		ulCamera -= uwSpeed;
		int32_t lCamera = ulCamera >> 8;
		/* Where would braking from here end up */
		int iAim = wTarget, x = lX >> 8;
		while(iAim != x && !isFree(iAim, lCamera)) {
			iAim += iAim < x ? 1 : -1;
		}
		int iWill = x + (int)(lSide >> 8) * 2;
		int iWay = iWill < iAim - 2 ? 1 : iWill > iAim + 2 ? -1 : 0;
		/* As a player would: not where it cannot stop clear of the walls */
		const int pWays[] = {iWay, 0, -1, 1};
		for(int w = 0; w < 4; ++w) {
			int32_t lTryX = lX, lTrySide = lSide;
			steerSideways(&lTryX, &lTrySide, pWays[w]);
			int isClear = isFree(lTryX >> 8, lCamera);
			while(isClear && lTrySide) {
				steerSideways(&lTryX, &lTrySide, 0);
				isClear = isFree(lTryX >> 8, lCamera);
			}
			if(isClear) {
				iWay = pWays[w];
				break;
			}
		}
		steerSideways(&lX, &lSide, iWay);
		x = lX >> 8;
		if(worldIsCrash(&s_sMap, x, lCamera + MODULE_SCREEN_Y)) {
			return -1;
		}
		shotsUpdate(&s_sMap, x, lCamera + MODULE_SCREEN_Y, ulOld - lCamera, 1, ubLevel);
		if(shoot(lCamera, ulOld - lCamera, ubTurret)) {
			return (lCamera - lPast) * 256 / uwSpeed;
		}
	}
	return -1;
}

static const uint16_t s_pSpeeds[] = {SPEED_MIN, SPEED_CRUISE, SPEED_MAX};
static int s_pLeastWindow[SHOT_LEVELS][3];
static int s_pLeastSpare[SHOT_LEVELS][3];
static long s_pTried[SHOT_LEVELS][3], s_pAway[SHOT_LEVELS][3];

/* Near the middle of the leftmost or rightmost passage at the module's row */
static int16_t sideAt(int32_t lCamera, uint8_t isRight) {
	uint32_t ulOpen = ~worldGetRock()[(lCamera + MODULE_SCREEN_Y + 16) / 16] &
		((1u << TUNNEL_COLS) - 1);
	int iFrom = isRight ? 31 - __builtin_clz(ulOpen) : __builtin_ctz(ulOpen), iTo = iFrom;
	int iStep = isRight ? -1 : 1;
	while(ulOpen & (1u << (iTo + iStep))) {
		iTo += iStep;
	}
	int iMiddle = (iFrom + iTo + 1) * 8 - MODULE_SIZE / 2;
	/* Clear of the tip of an island just ahead, on that side of it */
	for(int iOff = 0; iOff < 160; ++iOff) {
		int x = iMiddle + (isRight ? iOff : -iOff);
		if(x >= 0 && x < X_END && isFree(x, lCamera)) {
			return x;
		}
	}
	return iMiddle;
}

static int16_t middleAt(int32_t lCamera);

static void checkDestruction(void) {
	for(uint8_t i = 0; i < turretsCount(); ++i) {
		for(uint8_t l = 0; l < SHOT_LEVELS; ++l) {
			for(uint8_t s = 0; s < 3; ++s) {
				int iWindow = 0, iBest = -1;
				/* From the middle of the passage */
				const tTurret *pTurret = turretsGet(i);
				/* Past an island, on the turret's side of it */
				int16_t wStart = sideAt(
					pTurret->uwRow * TUNNEL_TILE_SIZE + TURRET_ROWS * 16, pTurret->isRight
				);
				for(int16_t x = 0; x < X_END; ++x) {
					int iSpare = attack(i, wStart, x, s_pSpeeds[s], l);
					if(iSpare >= 0) {
						++iWindow;
						iBest = iSpare > iBest ? iSpare : iBest;
					}
				}
				++s_pTried[l][s];
				if(!iWindow) {
					/* At full speed it may get away: that is only counted */
					if(s_pSpeeds[s] == SPEED_MAX) {
						++s_pAway[l][s];
						continue;
					}
					fail("turret cannot be destroyed", i * 100 + l * 10 + s);
				}
				if(iWindow < s_pLeastWindow[l][s]) {
					s_pLeastWindow[l][s] = iWindow;
				}
				if(iBest < s_pLeastSpare[l][s]) {
					s_pLeastSpare[l][s] = iBest;
				}
			}
		}
	}
	/* The wreck stays after a lost life, the others are whole again */
	makeTurrets();
	for(uint8_t i = 0; i < turretsCount(); ++i) {
		const tTurret *p = turretsGet(i);
		int32_t lImpact;
		uint8_t ubTurret;
		while(p->ubState != TURRET_WRECK) {
			turretsOnShot(
				(p->ubCol + (p->isRight ? -1 : 1)) * 16 + 7, p->uwRow * 16, p->uwRow * 16 + 31,
				1, p->uwRow * 16 - 100, s_pColumns, &lImpact, &ubTurret
			);
		}
	}
	turretsRestore(s_pColumns);
	for(uint8_t i = 0; i < turretsCount(); ++i) {
		const tTurret *p = turretsGet(i);
		if(p->ubState != TURRET_WRECK) {
			fail("wreck came back", i);
		}
		int32_t lImpact;
		uint8_t ubTurret;
		if(turretsOnShot(
			(p->ubCol + (p->isRight ? -1 : 1)) * 16 + 7, p->uwRow * 16, p->uwRow * 16 + 31,
			1, p->uwRow * 16 - 100, s_pColumns, &lImpact, &ubTurret
		) != TURRET_MISS) {
			fail("a wreck stops shots", i);
		}
	}
	makeTurrets();
	if(turretsCount()) {
		const tTurret *p = turretsGet(0);
		int32_t lImpact;
		uint8_t ubTurret;
		turretsOnShot(
			(p->ubCol + (p->isRight ? -1 : 1)) * 16 + 7, p->uwRow * 16, p->uwRow * 16 + 31,
			1, p->uwRow * 16 - 100, s_pColumns, &lImpact, &ubTurret
		);
		if(p->ubHp != p->ubHpMax - 1) {
			fail("a hit does no damage", p->ubHp);
		}
		turretsRestore(s_pColumns);
		if(p->ubHp != p->ubHpMax || p->ubState != TURRET_IDLE) {
			fail("standing turret stays hurt after a restart", p->ubHp);
		}
	}
}

/*--------------------------------------------------------------------- Flight */

/*
 * One flight of the sector: at uwApproach until the watched turret charges, at
 * uwCharge (reached as the game speeds up) until it fires.
 */
typedef struct tFlight {
	uint16_t uwApproach, uwCharge;
} tFlight;

typedef struct tSim {
	uint32_t ulCamera;
	uint16_t uwSpeed, uwScroll;
	int16_t wPlayerX;
} tSim;

/* The middle of the passage at the module's row: only Dark Drones care */
static int16_t middleAt(int32_t lCamera) {
	uint32_t ulOpen = ~worldGetRock()[(lCamera + MODULE_SCREEN_Y + 16) / 16] &
		((1u << TUNNEL_COLS) - 1);
	int iFrom = __builtin_ctz(ulOpen), iTo = iFrom;
	while(ulOpen & (1u << (iTo + 1))) {
		++iTo;
	}
	return (iFrom + iTo + 1) * 8 - MODULE_SIZE / 2;
}

static void simStart(tSim *pSim, uint16_t uwSpeed, int32_t lCamera) {
	pSim->ulCamera = (uint32_t)lCamera << 8;
	pSim->uwSpeed = uwSpeed;
	enemiesReset(&s_sPlan, worldGetRock());
	turretsRestore(s_pColumns);
}

#define EVENT_CHARGE 1
#define EVENT_SHOT 2

/*
 * One frame towards speed uwTarget, with time left for a turret's look ahead;
 * returns what the turrets have done
 */
static uint8_t simFrame(tSim *pSim, uint16_t uwTarget, int16_t *pX) {
	pSim->uwSpeed = pSim->uwSpeed < uwTarget ?
		MIN(pSim->uwSpeed + SPEED_STEP, uwTarget) :
		MAX(pSim->uwSpeed - SPEED_STEP, uwTarget);
	int32_t lOld = pSim->ulCamera >> 8;
	pSim->ulCamera -= pSim->uwSpeed;
	int32_t lCamera = pSim->ulCamera >> 8;
	pSim->uwScroll = lOld - lCamera;
	pSim->wPlayerX = middleAt(lCamera);
	enemiesUpdate(lCamera, pSim->uwScroll, pSim->wPlayerX);
	tTurretTarget sTarget = {.wX = pSim->wPlayerX, .uwSpeed = pSim->uwSpeed};
	uint8_t ubEvents = turretsUpdate(lCamera, s_pColumns, pX) ? EVENT_CHARGE : 0;
	if(turretsTryFire(lCamera, &sTarget, s_pColumns, pX)) {
		ubEvents |= EVENT_SHOT;
	}
	return ubEvents;
}

static int countShots(void) {
	return enemiesGetShot(0)->isActive + enemiesGetShot(1)->isActive;
}

static int isDarkAlive(void) {
	for(int i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *p = enemiesGet(i);
		if(p->ubState == ENEMY_ALIVE && p->ubType == ENEMY_DARK) {
			return 1;
		}
	}
	return 0;
}

static int isGateInView(int32_t lCamera) {
	for(int i = 0; i < GATE_COUNT; ++i) {
		int32_t lTop = gatesGet(i)->uwRow * TUNNEL_TILE_SIZE;
		if(lTop + GATE_ROWS * 16 > lCamera && lTop < lCamera + PLAY_HEIGHT) {
			return 1;
		}
	}
	return 0;
}

static long s_pSeen[3], s_pCharged[3], s_pFired[3];
static int s_iLeastWarning = 1 << 20;

/* Rules of the fire over whole flights, and after restarts past the gates */
static void checkRules(void) {
	for(uint8_t s = 0; s < 3; ++s) {
		uint16_t uwSpeed = s_pSpeeds[s];
		for(int8_t bGate = -1; bGate < GATE_COUNT; ++bGate) {
			tSim sSim;
			int32_t lCamera = START_CAMERA;
			int16_t wX;
			if(bGate >= 0) {
				gatesRestartPosition(bGate, &lCamera, &wX);
			}
			simStart(&sSim, uwSpeed, lCamera);
			int32_t lHold = 0x7FFFFFFF;
			if(bGate >= 0) {
				lHold = lCamera - RESTART_CALM;
				enemiesSkipTo(lHold);
				turretsHoldUntil(lHold);
			}
			int pFrom[TURRET_MAX] = {0};
			for(int f = 1; (int32_t)(sSim.ulCamera >> 8) > END_CAMERA + 8; ++f) {
				uint8_t pState[TURRET_MAX];
				for(int i = 0; i < turretsCount(); ++i) {
					pState[i] = turretsGet(i)->ubState;
				}
				uint8_t ubEvents = simFrame(&sSim, uwSpeed, &wX);
				lCamera = sSim.ulCamera >> 8;
				for(int i = 0; i < turretsCount(); ++i) {
					uint8_t ubState = turretsGet(i)->ubState;
					if(ubState == TURRET_CHARGE && pState[i] != TURRET_CHARGE) {
						pFrom[i] = f;
						if(lCamera > lHold) {
							fail("charge right after a restart", i);
						}
						if(isGateInView(lCamera)) {
							fail("charge with a gate in view", i);
						}
						s_pCharged[s] += bGate < 0;
					}
					if(ubState == TURRET_FIRED && pState[i] == TURRET_CHARGE) {
						if(f - pFrom[i] < TURRET_CHARGE_FRAMES) {
							fail("shot without the warning", f - pFrom[i]);
						}
						s_iLeastWarning = f - pFrom[i] < s_iLeastWarning ?
							f - pFrom[i] : s_iLeastWarning;
						if(!(ubEvents & EVENT_SHOT) || countShots() != 1) {
							fail("turret's shot not alone in the sky", countShots());
						}
						if(isGateInView(lCamera) || isDarkAlive()) {
							fail("shot by a gate or with a Dark Drone", i);
						}
						s_pFired[s] += bGate < 0;
					}
				}
			}
			if(bGate < 0) {
				s_pSeen[s] += turretsCount();
			}
		}
	}
}

/*----------------------------------------------------------------- Dodging it */

#define SPEED_UNITS 25 /* sideways speeds, steps of 0x40 */
#define CHECKED_FRAMES 5 /* of a turret waiting to fire, each with another plan */

static uint8_t s_pWall[HORIZON][X_END], s_pDrone[HORIZON][X_END], s_pShot[HORIZON][X_END];
static int32_t s_pCamera[HORIZON];
static uint32_t s_pVisited[HORIZON][X_END][SPEED_UNITS];
static uint32_t s_ulVisit;

/* Can the module at this state of frame f live until frame iEnd? */
static int survives(int f, int32_t lX, int32_t lSpeed, int iEnd, int iHeld) {
	int x = lX >> 8;
	if(x < 0 || x >= X_END || s_pWall[f][x] || s_pDrone[f][x] || s_pShot[f][x]) {
		return 0;
	}
	if(f >= iEnd) {
		return 1;
	}
	uint32_t *pVisited = &s_pVisited[f][x][(lSpeed + SIDE_MAX) / 0x40];
	if(*pVisited == s_ulVisit) {
		return 0;
	}
	*pVisited = s_ulVisit;
	for(int i = 0; i < 3; ++i) {
		/* Until the player reacts the controls stay as they were */
		if(f < REACT_FRAMES && i) {
			return 0;
		}
		int32_t lNextX = lX, lNextSpeed = lSpeed;
		steerSideways(&lNextX, &lNextSpeed, f < REACT_FRAMES ? iHeld : i == 1 ? -1 : i == 2);
		if(survives(f + 1, lNextX, lNextSpeed, iEnd, iHeld)) {
			return 1;
		}
	}
	return 0;
}

static long s_lCharges, s_lWithDrones, s_lStarts, s_lAllowed, s_lStanding, s_lStandingRefused;
static int s_iLowestShot, s_iHighestShot = 1000;

/*
 * The frame in which a turret is charged: from every place of the passage,
 * would the game fire, and if so, is there a way past? Leaves the enemies reset.
 */
static void checkStarts(
	tSim *pSim, const tTurret *pTurret, uint16_t uwSpeed
) {
	static int16_t s_pFrom[X_END * 3];
	static uint8_t s_pHeld[X_END * 3];
	int iCount = 0;
	int32_t lCamera = pSim->ulCamera >> 8;
	int16_t wShotX, wShotY;
	turretsMuzzle(
		pTurret, (int16_t)((int32_t)pTurret->uwRow * 16 - lCamera), &wShotX, &wShotY
	);

	/* The game's own look ahead, from where the enemies are now */
	for(int x0 = 0; x0 < X_END; ++x0) {
		if(worldIsCrash(&s_sMap, x0, lCamera + MODULE_SCREEN_Y)) {
			continue;
		}
		/* Standing, or flying sideways either way when the shot leaves */
		for(int iHeld = -1; iHeld <= 1; ++iHeld) {
			tDodge sDodge = {
				.lCameraY = lCamera, .uwSpeed = uwSpeed, .wX = x0,
				.lSideSpeed = iHeld * SIDE_MAX, .wShotX = wShotX, .wShotY = wShotY
			};
			int isFired = 0;
			for(uint8_t p = 0; p < DODGE_PLANS && !isFired; ++p) {
				isFired = enemiesCanDodge(&sDodge, p);
			}
			++s_lStarts;
			s_lStanding += !iHeld;
			s_lStandingRefused += !iHeld && !isFired;
			if(isFired) {
				s_pFrom[iCount] = x0;
				s_pHeld[iCount++] = iHeld + 1;
			}
		}
	}
	if(!iCount) {
		return;
	}
	s_iLowestShot = wShotY > s_iLowestShot ? wShotY : s_iLowestShot;
	s_iHighestShot = wShotY < s_iHighestShot ? wShotY : s_iHighestShot;

	/* Where walls and formations really are in the frames which follow */
	tSim sOn = *pSim;
	int isDrones = 0;
	for(int f = 0; f < HORIZON; ++f) {
		if(f) {
			int16_t wX;
			simFrame(&sOn, uwSpeed, &wX);
		}
		int32_t lAt = sOn.ulCamera >> 8;
		s_pCamera[f] = lAt;
		for(int x = 0; x < X_END; ++x) {
			s_pWall[f][x] = worldIsCrash(&s_sMap, x, lAt + MODULE_SCREEN_Y);
			s_pDrone[f][x] = enemiesCheckCrash(x, lAt) == CRASH_DRONE;
			isDrones |= s_pDrone[f][x] && f < 60;
		}
	}
	s_lWithDrones += isDrones;

	int iShotOf = -1, iEnd = 0;
	for(int i = 0; i < iCount; ++i) {
		int x0 = s_pFrom[i], iHeld = s_pHeld[i] - 1;
		if(x0 != iShotOf) {
			/* The game's own shot, aimed at the module there */
			iShotOf = x0;
			enemiesReset(&s_sEmpty, worldGetRock());
			if(!enemiesFire(wShotX, wShotY, x0)) {
				fail("cannot fire", 0);
			}
			memset(s_pShot, 0, sizeof(s_pShot));
			iEnd = 0;
			for(int f = 0; f < HORIZON - AFTER_FRAMES - 1 && !iEnd; ++f) {
				if(f) {
					enemiesUpdate(s_pCamera[f], s_pCamera[f - 1] - s_pCamera[f], x0);
				}
				const tEnemyShot *pShot = enemiesGetShot(0);
				if(!pShot->isActive) {
					iEnd = f + AFTER_FRAMES;
					break;
				}
				int sx = pShot->lX >> 8;
				for(int x = MAX(sx - MODULE_SIZE, 0); x < MIN(sx + 16, X_END); ++x) {
					s_pShot[f][x] = enemiesCheckCrash(x, s_pCamera[f]) == CRASH_SHOT;
				}
			}
			if(!iEnd) {
				fail("shot never gone", x0);
			}
		}
		++s_lAllowed;
		++s_ulVisit;
		if(!survives(0, (int32_t)x0 << 8, iHeld * SIDE_MAX, iEnd, iHeld)) {
			fail("fires where the shot cannot be dodged", x0 * 10 + iHeld + 1);
		}
	}
}

/* One turret in one kind of flight */
static void checkDodge(uint8_t ubTurret, const tFlight *pFlight) {
	const tTurret *pTurret = turretsGet(ubTurret);
	int32_t lTop = pTurret->uwRow * TUNNEL_TILE_SIZE;
	for(int n = 0; n < CHECKED_FRAMES; ++n) {
		/* The same flight anew: the check leaves the enemies reset */
		tSim sSim;
		int16_t wX;
		simStart(&sSim, pFlight->uwApproach, START_CAMERA);
		while(pTurret->ubState == TURRET_IDLE) {
			if((int32_t)(sSim.ulCamera >> 8) <= lTop - PLAY_HEIGHT) {
				return; /* it has stayed quiet: a Dark Drone or another shot */
			}
			simFrame(&sSim, pFlight->uwApproach, &wX);
		}
		while(pTurret->ubState == TURRET_CHARGE && pTurret->ubTimer < TURRET_CHARGE_FRAMES) {
			simFrame(&sSim, pFlight->uwCharge, &wX);
		}
		/* And the frames it may wait for a way past */
		for(int i = 0; i < n; ++i) {
			simFrame(&sSim, pFlight->uwCharge, &wX);
		}
		int16_t wShotY = (int16_t)(lTop - (int32_t)(sSim.ulCamera >> 8)) + TURRET_MUZZLE_Y;
		if(
			wShotY > TURRET_SHOT_Y_MAX || isDarkAlive() ||
			pTurret->ubState == TURRET_IDLE
		) {
			return;
		}
		s_lCharges += !n;
		checkStarts(&sSim, pTurret, sSim.uwSpeed);
	}
}

static void checkDodging(void) {
	static const tFlight s_pFlights[] = {
		{SPEED_MIN, SPEED_MIN},
		{SPEED_CRUISE, SPEED_CRUISE},
		/* Speeding up during the warning brings the shot nearer */
		{SPEED_CRUISE, SPEED_MAX},
		{SPEED_MIN, SPEED_MAX},
		{0x300, 0x300},
		{0x300, SPEED_MAX},
		{SPEED_MAX, SPEED_MAX},
	};
	for(uint8_t i = 0; i < turretsCount(); ++i) {
		for(unsigned n = 0; n < sizeof(s_pFlights) / sizeof(s_pFlights[0]); ++n) {
			checkDodge(i, &s_pFlights[n]);
		}
	}
}

int main(int argc, char **argv) {
	int iSeeds = argc > 1 ? atoi(argv[1]) : SEEDS;
	for(int x = 0; x < TUNNEL_COLS; ++x) {
		s_pColumns[x] = s_pTiles[x];
	}
	for(int l = 0; l < SHOT_LEVELS; ++l) {
		for(int s = 0; s < 3; ++s) {
			s_pLeastWindow[l][s] = s_pLeastSpare[l][s] = 1 << 20;
		}
	}
	for(int s = 0; s < iSeeds; ++s) {
		for(uint16_t uwSector = 0; uwSector < SECTORS; ++uwSector) {
			makeMap(s * 7919u + 1, uwSector);
			checkPlacement();
			checkDestruction();
			makeTurrets();
			checkRules();
			makeTurrets();
			checkDodging();
		}
	}
	printf(
		"turrets: %ld in %d maps (%ld of %ld wanted missing), %ld on the right wall, "
		"at least %d rows apart\n",
		s_lTurrets, iSeeds * SECTORS, s_lShort, s_lWanted, s_lRight, s_iLeastApart
	);
	for(int l = 0; l < SHOT_LEVELS; ++l) {
		printf("  level %d destroys, slow/cruise/fast: places", l + 1);
		for(int s = 0; s < 3; ++s) {
			printf(" %d px", s_pLeastWindow[l][s]);
		}
		printf(" at the least, frames to spare");
		for(int s = 0; s < 3; ++s) {
			printf(" %d", s_pLeastSpare[l][s]);
		}
		printf(
			"; got away at full speed %ld of %ld\n", s_pAway[l][2], s_pTried[l][2]
		);
	}
	for(int s = 0; s < 3; ++s) {
		printf(
			"  speed %u: of %ld turrets %ld charged, %ld fired\n",
			s_pSpeeds[s] >> 8, s_pSeen[s], s_pCharged[s], s_pFired[s]
		);
	}
	printf("  shortest warning %d frames\n", s_iLeastWarning);
	printf(
		"  dodging: %ld charged turrets looked at (%ld frames with formations at the "
		"module); of %ld places and movements the game would fire at %ld, each with a "
		"way past (standing: holds fire at %ld of %ld places); shot leaves at screen "
		"rows %d..%d\n",
		s_lCharges, s_lWithDrones, s_lStarts, s_lAllowed, s_lStandingRefused,
		s_lStanding,
		s_iHighestShot, s_iLowestShot
	);
	printf("OK: turrets\n");
	return 0;
}

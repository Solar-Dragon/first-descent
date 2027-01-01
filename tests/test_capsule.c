/*
 * Host test of the capsule and the shot levels: a capsule only for a whole
 * formation of three or more, its time, and on real tunnels that it is never in
 * rock and within reach of the module.
 */
#include <stdio.h>
#include <stdlib.h>
#include "../src/capsule.h"
#include "../src/config.h"
#include "../src/enemy.h"
#include "../src/tunnel.h"
#include "../src/worlddef.h"

#define SEEDS 40 /* default, pass a number for more */
#define START_Y (SECTOR_ROWS * TUNNEL_TILE_SIZE - PLAY_HEIGHT)

static uint8_t s_pMap[SECTOR_ROWS][TUNNEL_COLS]; /* by map row, top first */
static uint32_t s_pRock[SECTOR_ROWS];
static tWavePlan s_sPlan;
static uint32_t s_ulSeed;

#define CHECK(isOk, ...) do { \
	if(!(isOk)) { \
		printf("FAIL (seed %u): ", s_ulSeed); \
		printf(__VA_ARGS__); \
		printf("\n"); \
		exit(1); \
	} \
} while(0)

static void generate(uint32_t ulSeed) {
	static uint32_t pMask[SECTOR_ROWS + 1];
	static int8_t pCells[SECTOR_ROWS + 1];
	tTunnel sTunnel;

	tunnelInit(&sTunnel, ulSeed, &g_sVeridie.sTunnel);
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
	return x < 0 || x >= 320 || tunnelTileIsSolid(s_pMap[y / 16][x / 16], x % 16, y % 16);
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

/* One formation in an empty corridor, waiting on the screen */
static int s_iCameraY;

static void place(int iFormation, int iSize) {
	static uint32_t pRock[SECTOR_ROWS];
	static tWavePlan sPlan;
	for(int i = 0; i < SECTOR_ROWS; ++i) {
		pRock[i] = 0x80001;
	}
	sPlan.uwCount = 1;
	sPlan.pSpawns[0] = (tSpawn){
		.uwTriggerY = 1000, .wX = 140, .wMin = 100, .wMax = 180,
		.ubFormation = iFormation, .ubSpread = g_pFormations[iFormation].ubSpread,
		.ubCount = iSize
	};
	enemiesReset(&sPlan, pRock);
	s_iCameraY = 960;
	enemiesUpdate(1000, 0, 40);
	for(int t = 0; t < 180; ++t) {
		enemiesUpdate(s_iCameraY, 0, 40);
	}
}

/* One shot over the drone's whole height; returns as enemiesHitByShot() */
static int shoot(const tEnemy *pEnemy, int iShot, int iLevel) {
	while(pEnemy->ubArmour) {
		enemiesUpdate(s_iCameraY, 0, 40);
	}
	enemiesForgetShot(iShot);
	return enemiesHitByShot(
		pEnemy->wX + 14, SHOT_WIDTH, pEnemy->lY, pEnemy->lY + 40, s_iCameraY,
		iShot, iLevel
	);
}

/* A capsule comes with the last member of a whole formation of 3 or more */
static void checkDrop(void) {
	for(int f = 0; f < FORMATION_COUNT; ++f) {
		const tFormation *pFormation = &g_pFormations[f];
		for(
			int iSize = pFormation->ubCount; iSize >= pFormation->ubCountMin;
			iSize -= pFormation->ubCountStep
		) {
			for(int isOneLeft = 0; isOneLeft <= 1; ++isOneLeft) {
				place(f, iSize);
				int iLeft = iSize, iX = 0, iY = 0;
				for(int i = 0; i < ENEMY_MAX; ++i) {
					const tEnemy *pEnemy = enemiesGet(i);
					while(pEnemy->ubState == ENEMY_ALIVE && iLeft > isOneLeft) {
						CHECK(!capsuleGet()->ubTimer, "capsule too early, formation %d", f);
						iX = pEnemy->wX + DRONE_SIZE / 2;
						iY = pEnemy->lY + DRONE_SIZE / 2;
						shoot(pEnemy, 0, SHOT_LEVELS - 1);
						iLeft -= pEnemy->ubState != ENEMY_ALIVE;
					}
				}
				const tCapsule *pCapsule = capsuleGet();
				int isDue = !isOneLeft && iSize >= CAPSULE_MIN_FORMATION;
				CHECK(!!pCapsule->ubTimer == isDue, "formation %d of %d, %d left", f, iSize, isOneLeft);
				if(isDue) {
					CHECK(
						pCapsule->wX == iX && pCapsule->lY >> 8 == iY,
						"capsule not where the last one died"
					);
				}
				/* The one left flies off the screen: still nothing */
				if(isOneLeft && pFormation->ubType != ENEMY_DARK) {
					for(int t = 0; t < 600; ++t) {
						enemiesUpdate(s_iCameraY, 0, 40);
					}
					CHECK(!capsuleGet()->ubTimer, "capsule for an escaped one");
				}
			}
		}
	}
}

static void checkLevels(void) {
	/* Dark Drone: three hits by the basic shot, two by the stronger ones */
	for(int iLevel = 0; iLevel < SHOT_LEVELS; ++iLevel) {
		place(FORMATION_DARK, 1);
		const tEnemy *pDark = enemiesGet(0);
		int iHits = 0;
		while(pDark->ubState == ENEMY_ALIVE) {
			int iResult = shoot(pDark, 0, iLevel);
			CHECK((iResult < 0) == (iLevel == 2), "level %d returns %d", iLevel, iResult);
			++iHits;
		}
		CHECK(iHits == (iLevel ? 2 : 3), "Dark Drone took %d hits at level %d", iHits, iLevel);
	}

	/* A piercing shot meets a Dark Drone only once, also after its armour */
	place(FORMATION_DARK, 1);
	const tEnemy *pDark = enemiesGet(0);
	shoot(pDark, 3, 2);
	for(int t = 0; t < 20; ++t) {
		enemiesUpdate(s_iCameraY, 0, 40);
		enemiesHitByShot(pDark->wX + 14, SHOT_WIDTH, pDark->lY, pDark->lY + 40, s_iCameraY, 3, 2);
	}
	CHECK(pDark->ubHp == 1, "hit twice by one shot, hp %d", pDark->ubHp);

	/* One piercing shot through a whole column, an ordinary one stops at once */
	for(int iLevel = 1; iLevel < SHOT_LEVELS; ++iLevel) {
		place(FORMATION_COLUMN, 5);
		enemiesForgetShot(0);
		enemiesHitByShot(enemiesGet(0)->wX + 14, SHOT_WIDTH, 0, 1 << 20, s_iCameraY, 0, iLevel);
		CHECK(enemiesKillCount() == (iLevel == 2 ? 5 : 1), "level %d killed %d", iLevel, enemiesKillCount());
	}

	uint8_t ubLevel = 0;
	uint16_t uwEnergy = 100;
	capsuleTake(&ubLevel, &uwEnergy);
	capsuleTake(&ubLevel, &uwEnergy);
	CHECK(ubLevel == 2 && uwEnergy == 100, "two capsules: level %d", ubLevel);
	capsuleTake(&ubLevel, &uwEnergy);
	CHECK(ubLevel == 2 && uwEnergy == 100 + CAPSULE_ENERGY, "energy at the top level");
	uwEnergy = ENERGY_MAX - 1;
	capsuleTake(&ubLevel, &uwEnergy);
	CHECK(uwEnergy == ENERGY_MAX, "energy over the maximum");
	CHECK(
		levelAfterCrash(2) == 1 && levelAfterCrash(1) == 0 && levelAfterCrash(0) == 0,
		"crash"
	);
}

static void checkTime(void) {
	static uint32_t pRock[SECTOR_ROWS];
	for(int i = 0; i < SECTOR_ROWS; ++i) {
		pRock[i] = 0x80001;
	}
	capsuleReset(pRock);
	capsuleDrop(160, 1000);
	int iFrames = 0, iDark = 0;
	while(capsuleGet()->ubTimer) {
		if(!capsuleIsVisible()) {
			CHECK(capsuleGet()->ubTimer <= CAPSULE_BLINK, "blinks too early");
			++iDark;
		}
		capsuleUpdate(900, 0);
		++iFrames;
	}
	CHECK(iFrames == CAPSULE_FRAMES && iDark > CAPSULE_BLINK / 3, "%d frames, %d dark", iFrames, iDark);
	CHECK(!capsuleIsVisible() && !capsuleCollect(144, 800), "still there");

	/* A second one leaves the first where it is, with the full time again */
	capsuleDrop(160, 1000);
	capsuleUpdate(900, 0);
	capsuleDrop(60, 500);
	CHECK(capsuleGet()->wX == 160 && capsuleGet()->ubTimer == CAPSULE_FRAMES, "second capsule");

	/* Picked up by any overlap with the module's sprite, once */
	int iCameraY = 1000 - MODULE_SCREEN_Y - MODULE_SIZE / 2;
	CHECK(!capsuleCollect(160 - 16 + 28, iCameraY), "too generous");
	CHECK(!capsuleCollect(160 - 16, iCameraY + 28), "too generous downwards");
	CHECK(capsuleCollect(160 - 16 + 27, iCameraY), "not picked up at its edge");
	CHECK(!capsuleCollect(160 - 16, iCameraY), "picked up twice");
}

/* The capsule's box, against the tiles as drawn */
static int isInRock(int x, int y) {
	for(int dy = -CAPSULE_SIZE / 2; dy < CAPSULE_SIZE / 2; ++dy) {
		for(int dx = -CAPSULE_SIZE / 2; dx < CAPSULE_SIZE / 2; ++dx) {
			if(isSolid(x + dx, y + dy)) {
				return 1;
			}
		}
	}
	return 0;
}

static long s_lFrames, s_lJumps, s_lDrops, s_lFloor, s_lFar;

/*
 * Capsules dropped along a whole sector at a constant speed, wherever a drone
 * of the plan could die.
 */
static void flyTunnel(int iSpeed) {
	capsuleReset(s_pRock);
	int iNext = 0;
	for(int iCameraY = START_Y; iCameraY > 1200; iCameraY -= iSpeed) {
		int isNew = !capsuleGet()->ubTimer;
		int iOldX = capsuleGet()->wX;
		capsuleUpdate(iCameraY, iSpeed);
		if(isNew && iCameraY < START_Y - 500) {
			/* Any free place in the upper half of the screen */
			int y = iCameraY + 20 + iNext * 13 % 100;
			int x = 20 + iNext * 61 % 280;
			++iNext;
			while(x < 308 && isInRock(x, y)) {
				x += 4;
			}
			if(x < 308) {
				capsuleDrop(x, y);
				iOldX = capsuleGet()->wX;
				++s_lDrops;
			}
		}
		const tCapsule *pCapsule = capsuleGet();
		if(!pCapsule->ubTimer) {
			continue;
		}
		int y = pCapsule->lY >> 8;
		++s_lFrames;
		CHECK(!isInRock(pCapsule->wX, y), "in rock at x %d y %d, speed %d", pCapsule->wX, y, iSpeed);
		s_lJumps += abs(pCapsule->wX - iOldX) > CAPSULE_SIDE;
		/* Level with the module: there must be a place to take it from */
		if(y - iCameraY == MODULE_SCREEN_Y + MODULE_SIZE / 2) {
			++s_lFloor;
			int isReached = 0;
			for(int x = 0; x <= 320 - MODULE_SIZE && !isReached; ++x) {
				isReached = abs(x + MODULE_SIZE / 2 - pCapsule->wX) < (CAPSULE_SIZE + MODULE_SIZE) / 2 &&
					!isWallCrash(x, iCameraY + MODULE_SCREEN_Y);
			}
			s_lFar += !isReached;
			CHECK(isReached, "out of reach at x %d y %d", pCapsule->wX, y);
		}
	}
}

int main(int argc, char **argv) {
	int iSeeds = argc > 1 ? atoi(argv[1]) : SEEDS;
	long lEligible = 0, lFirst = 0, lFirstSectors = 0;

	checkDrop();
	checkLevels();
	checkTime();
	for(s_ulSeed = 0; s_ulSeed < (uint32_t)iSeeds; ++s_ulSeed) {
		generate(s_ulSeed);
		for(int iSpeed = SPEED_MIN >> 8; iSpeed <= SPEED_MAX >> 8; iSpeed *= 2) {
			flyTunnel(iSpeed);
		}
		uint16_t uwSector = s_ulSeed % 4 == 3;
		wavePlan(&s_sPlan, s_ulSeed, uwSector, s_pRock, SECTOR_ROWS, 0, &g_sVeridie.sWaves);
		int iBig = 0;
		for(int i = 0; i < s_sPlan.uwCount; ++i) {
			iBig += s_sPlan.pSpawns[i].ubCount >= CAPSULE_MIN_FORMATION;
		}
		lEligible += iBig;
		if(!uwSector) {
			lFirst += iBig;
			++lFirstSectors;
		}
	}
	/* Only right after a drop close under a wall it has to leap */
	CHECK(s_lJumps * 50 < s_lDrops, "%ld jumps of %ld drops", s_lJumps, s_lDrops);
	printf(
		"OK capsule: %ld drops, %ld frames none in rock, %ld sideways jumps, "
		"%ld frames at the module's height all within reach\n",
		s_lDrops, s_lFrames, s_lJumps, s_lFloor
	);
	printf(
		"formations of %d+ per sector: %.0f (first sector %.0f)\n",
		CAPSULE_MIN_FORMATION, (double)lEligible / iSeeds, (double)lFirst / lFirstSectors
	);
	return 0;
}

/*
 * Host test of the Voidborn gates and the checkpoints, with the game's own code
 * for the map, the shots, the collisions and the enemies:
 * - a gate takes a number of salvos and can still be destroyed in time, at
 *   every width of the passage, with every shot level and in every sector,
 * - in real maps a gate closes the whole passage, leaves a free way once it is
 *   destroyed, and the place to start again from is free of rock,
 * - no formation is around while a gate is on the screen, and after a restart
 *   none comes for a while.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/arena.h"
#include "../src/enemy.h"
#include "../src/gate.h"
#include "../src/shot.h"
#include "../src/wave.h"
#include "../src/world.h"
#include "../src/worlddef.h"

#define SEEDS 60 /* default, pass a number for more */
#define FPS 50
#define REACT_FRAMES 35 /* 0.7 s after the gate is in full view */
/* Least frames between destruction and touching: fire held, braking late */
#define SPARE_HELD 15  /* 0.3 s */
#define SPARE_BRAKE 25 /* 0.5 s */
#define SECTORS 3      /* kinds of health: the first, the second, any later */
/* Accurate salvos (both barrels) a gate takes at the least */
static const int s_pLeastSalvos[SHOT_LEVELS] = {4, 2, 2};
#define START_CAMERA ((int32_t)MAP_ROWS * TUNNEL_TILE_SIZE - PLAY_HEIGHT)

static tTileBufferTileIndex s_pTiles[TUNNEL_COLS][MAP_ROWS];
static tTileBufferTileIndex *s_pColumns[TUNNEL_COLS];
static tTileBufferManager s_sMap = {s_pColumns};
static uint32_t s_pRock[MAP_ROWS];
static const uint8_t s_pPower[SHOT_LEVELS][2] = SHOT_LEVEL_TABLE;


static void fail(const char *szWhat, uint32_t ulSeed, int iValue) {
	printf("FAIL: %s (seed %u, %d)\n", szWhat, ulSeed, iValue);
	exit(1);
}

/*------------------------------------------------------------------ The proof */

/* A straight passage of ubWidth tiles with a gate in the middle of the sector */
static void makePassage(uint8_t ubLeft, uint8_t ubWidth, uint16_t uwSector) {
	uint32_t ulRock = ((1u << TUNNEL_COLS) - 1) & ~(((1u << ubWidth) - 1) << ubLeft);
	for(int y = 0; y < MAP_ROWS; ++y) {
		s_pRock[y] = ulRock;
		for(int x = 0; x < TUNNEL_COLS; ++x) {
			s_pTiles[x][y] = (ulRock >> x) & 1 ? PICTURE_ROCK : TILE_FLOOR;
		}
	}
	gatesReset(s_pRock, uwSector, s_pColumns, g_sVeridie.pGateHp);
}

typedef struct tAttack {
	uint16_t uwSpeed;  /* 8.8, when the gate comes on */
	uint16_t uwAfter;  /* and from the reaction on */
	uint8_t ubLevel;
	int16_t wOff;      /* of the module from the gate's middle */
	uint8_t isHeld;    /* fire held all along */
	uint16_t uwReact;  /* frames from full view to the reaction */
	uint16_t uwPhase;  /* subpixel start of the camera */
} tAttack;

/*
 * Frames from the first one with the whole gate on the screen: until it is
 * destroyed (*pDone, -1: never) and until the module would touch it closed.
 */
static int attack(const tAttack *pAttack, int *pDone) {
	const tGate *pGate = gatesGet(0);
	int32_t lTop = pGate->uwRow * TUNNEL_TILE_SIZE;
	int16_t wX = pGate->ubLeft * 16 + pGate->ubWidth * 8 - MODULE_SIZE / 2 + pAttack->wOff;
	/* Well before the gate shows, so that held fire is in flight already */
	uint32_t ulCamera = (uint32_t)(lTop + 120) * 256 + pAttack->uwPhase;
	uint16_t uwSpeed = pAttack->uwSpeed;
	int iSeen = -1;

	shotsReset();
	*pDone = -1;
	for(int f = 0; f < 2000; ++f) {
		int isReacting = iSeen >= 0 && f - iSeen >= pAttack->uwReact;
		if(isReacting) {
			uint16_t uwTarget = pAttack->uwAfter;
			uwSpeed = uwSpeed < uwTarget ? MIN(uwSpeed + SPEED_STEP, uwTarget) :
				MAX(uwSpeed - SPEED_STEP, uwTarget);
		}
		uint32_t ulOld = ulCamera >> 8;
		ulCamera -= uwSpeed;
		int32_t lCamera = ulCamera >> 8;
		if(iSeen < 0 && lCamera <= lTop) {
			iSeen = f;
		}
		shotsUpdate(
			&s_sMap, wX, lCamera + MODULE_SCREEN_Y, ulOld - lCamera,
			pAttack->isHeld || (iSeen >= 0 && f - iSeen >= pAttack->uwReact), pAttack->ubLevel
		);
		for(int i = 0; i < SHOT_PAIRS; ++i) {
			const tShotPair *pPair = shotsGetPair(i);
			for(int s = 0; s < SHOT_SIDES; ++s) {
				const tShot *pShot = &pPair->pSides[s];
				if(pShot->eState != SHOT_SPARK || pShot->ubTimer != SPARK_FRAMES) {
					continue;
				}
				tGateHit eHit = gatesOnShot(
					pPair->wX + shotGetOffsetX(s) + SHOT_WIDTH / 2, pShot->lY,
					s_pPower[pPair->ubLevel][0], lCamera, s_pColumns
				);
				if(eHit == GATE_DESTROYED) {
					*pDone = f - iSeen;
				}
			}
		}
		int16_t wBoomX;
		int32_t lBoomY;
		gatesUpdate(s_pColumns, &wBoomX, &lBoomY);
		if(worldIsCrash(&s_sMap, wX, lCamera + MODULE_SCREEN_Y)) {
			if(*pDone >= 0) {
				fail("crash into a destroyed gate", 0, f);
			}
			return f - iSeen;
		}
		if(*pDone >= 0 && lCamera + MODULE_SCREEN_Y + MODULE_SIZE < lTop) {
			/* Past it: when it would have been touched */
			return 1 << 20;
		}
	}
	return 1 << 20;
}

/* The frame at which a module which never fires touches the gate */
static int crashFrame(
	uint8_t ubWidth, uint16_t uwSpeed, uint16_t uwAfter, uint16_t uwReact, uint16_t uwPhase
) {
	makePassage((TUNNEL_COLS - ubWidth) / 2, ubWidth, 0);
	const tGate *pGate = gatesGet(0);
	int32_t lTop = pGate->uwRow * TUNNEL_TILE_SIZE;
	int16_t wX = pGate->ubLeft * 16 + pGate->ubWidth * 8 - MODULE_SIZE / 2;
	uint32_t ulCamera = (uint32_t)(lTop + 120) * 256 + uwPhase;
	int iSeen = -1;
	for(int f = 0;; ++f) {
		if(iSeen >= 0 && f - iSeen >= uwReact) {
			uwSpeed = uwSpeed < uwAfter ? MIN(uwSpeed + SPEED_STEP, uwAfter) :
				MAX(uwSpeed - SPEED_STEP, uwAfter);
		}
		ulCamera -= uwSpeed;
		int32_t lCamera = ulCamera >> 8;
		if(iSeen < 0 && lCamera <= lTop) {
			iSeen = f;
		}
		if(worldIsCrash(&s_sMap, wX, lCamera + MODULE_SCREEN_Y)) {
			return f - iSeen;
		}
	}
}

typedef struct tWorst {
	int iSpare;  /* least frames between destruction and touching */
	int isAll;   /* destroyed every time */
} tWorst;

/* Over the given widths and all subpixel places of the camera */
static tWorst worstOfWidths(uint16_t uwSector, tAttack sAttack, uint8_t ubFrom, uint8_t ubTo) {
	tWorst sWorst = {1 << 20, 1};
	for(uint8_t ubWidth = ubFrom; ubWidth <= ubTo; ++ubWidth) {
		for(uint16_t uwPhase = 0; uwPhase < 4 * 256; uwPhase += 64) {
			sAttack.uwPhase = uwPhase;
			int iCrash = crashFrame(
				ubWidth, sAttack.uwSpeed, sAttack.uwAfter, sAttack.uwReact, uwPhase
			);
			makePassage((TUNNEL_COLS - ubWidth) / 2, ubWidth, uwSector);
			int iDone, iTouch = attack(&sAttack, &iDone);
			if(iDone < 0) {
				sWorst.isAll = 0;
				if(iTouch != iCrash) {
					fail("closed gate not touched when expected", uwSector, iTouch);
				}
				continue;
			}
			sWorst.iSpare = MIN(sWorst.iSpare, iCrash - iDone);
		}
	}
	return sWorst;
}

static tWorst worstCase(uint16_t uwSector, tAttack sAttack) {
	return worstOfWidths(uwSector, sAttack, TUNNEL_MIN_SPAN, GATE_WIDTH_MAX);
}

/* Over the offsets at which both barrels meet the lock */
static tWorst worstAimed(
	uint16_t uwSector, tAttack sAttack, uint8_t ubFrom, uint8_t ubTo
) {
	tWorst sWorst = {1 << 20, 1};
	for(int16_t wOff = -12; wOff <= 12; wOff += 3) {
		sAttack.wOff = wOff;
		tWorst sOne = worstOfWidths(uwSector, sAttack, ubFrom, ubTo);
		sWorst.iSpare = MIN(sWorst.iSpare, sOne.iSpare);
		sWorst.isAll &= sOne.isAll;
	}
	return sWorst;
}

/* (a): fire held from the moment the gate is in full view, at cruise */
static tAttack heldAttack(uint8_t ubLevel) {
	return (tAttack){
		.uwSpeed = SPEED_CRUISE, .uwAfter = SPEED_CRUISE, .ubLevel = ubLevel,
		.uwReact = 0
	};
}

/* (b): the first shot 0.7 s after, braking to the lowest speed from then */
static tAttack brakeAttack(uint8_t ubLevel) {
	return (tAttack){
		.uwSpeed = SPEED_CRUISE, .uwAfter = SPEED_MIN, .ubLevel = ubLevel,
		.uwReact = REACT_FRAMES
	};
}

static const char *seconds(tWorst sWorst) {
	static char pText[4][16];
	static int i;
	i = (i + 1) % 4;
	if(!sWorst.isAll) {
		return "never";
	}
	snprintf(pText[i], sizeof(pText[i]), "%.2f s", (double)sWorst.iSpare / FPS);
	return pText[i];
}

static uint8_t healthOf(uint16_t uwSector) {
	makePassage(5, 10, uwSector);
	return gatesGet(0)->ubHp;
}

/* "test_gate table": the margins of (a) and (b) for every width */
static void printTable(void) {
	for(int c = 0; c < 2; ++c) {
		printf("%s\nsector level  width:", c ? "braking 0.7 s after" : "fire held");
		for(uint8_t w = TUNNEL_MIN_SPAN; w <= GATE_WIDTH_MAX; ++w) {
			printf(" %4u", w);
		}
		for(uint16_t uwSector = 0; uwSector < SECTORS; ++uwSector) {
			for(uint8_t ubLevel = 0; ubLevel < SHOT_LEVELS; ++ubLevel) {
				printf("\n%4u%s %5u       ", uwSector + 1, uwSector == 2 ? "+" : " ", ubLevel + 1);
				for(uint8_t w = TUNNEL_MIN_SPAN; w <= GATE_WIDTH_MAX; ++w) {
					tAttack sAttack = c ? brakeAttack(ubLevel) : heldAttack(ubLevel);
					tWorst sWorst = worstAimed(uwSector, sAttack, w, w);
					printf(" %4.2f", sWorst.isAll ? (double)sWorst.iSpare / FPS : -1.0);
				}
			}
		}
		printf("\n");
	}
}

/* The latest first shot, braking from then on, which still leaves iSpare */
static double latestBrake(uint16_t uwSector, tAttack sAttack, int iSpare) {
	int iLatest = -1;
	sAttack.uwAfter = SPEED_MIN;
	for(uint16_t uwReact = 0; uwReact < 4 * FPS; uwReact += 2) {
		sAttack.uwReact = uwReact;
		tWorst sWorst = worstCase(uwSector, sAttack);
		if(!sWorst.isAll || sWorst.iSpare < iSpare) {
			break;
		}
		iLatest = uwReact;
	}
	return (double)iLatest / FPS;
}

static void proveInTime(void) {
	printf(
		"cruise: the gate is touched %.2f s after it is in full view\n",
		(double)crashFrame(8, SPEED_CRUISE, SPEED_CRUISE, 0, 0) / FPS
	);
	printf("margins before touching, aimed within 12 px, all widths:\n");
	for(uint16_t uwSector = 0; uwSector < SECTORS; ++uwSector) {
		uint8_t ubHp = healthOf(uwSector);
		for(uint8_t ubLevel = 0; ubLevel < SHOT_LEVELS; ++ubLevel) {
			int iSalvo = SHOT_SIDES * s_pPower[ubLevel][0];
			int iSalvos = (ubHp + iSalvo - 1) / iSalvo;
			if(iSalvos < s_pLeastSalvos[ubLevel]) {
				fail("too few salvos destroy a gate", uwSector, iSalvos);
			}
			/* The damaged look shows before the last salvo */
			int iLeft = ubHp - (iSalvos - 1) * iSalvo;
			if(!gateIsHurt(iLeft, ubHp)) {
				fail("the damaged look is never seen", uwSector, ubLevel);
			}
			tWorst sHeld = worstAimed(
				uwSector, heldAttack(ubLevel), TUNNEL_MIN_SPAN, GATE_WIDTH_MAX
			);
			tWorst sBrake = worstAimed(
				uwSector, brakeAttack(ubLevel), TUNNEL_MIN_SPAN, GATE_WIDTH_MAX
			);
			if(!sHeld.isAll || sHeld.iSpare < SPARE_HELD) {
				fail("held fire cannot destroy the gate in time", uwSector, ubLevel);
			}
			if(!sBrake.isAll || sBrake.iSpare < SPARE_BRAKE) {
				fail("braking cannot destroy the gate in time", uwSector, ubLevel);
			}
			tAttack sOne = heldAttack(ubLevel), sOneBrake = brakeAttack(ubLevel);
			sOne.wOff = sOneBrake.wOff = 14;
			printf(
				"  sector %u%s health %2u level %u: %d salvos, held %s, braking %s; "
				"one barrel: held %s, braking %s; latest shot and brake %.2f s\n",
				uwSector + 1, uwSector == 2 ? "+" : " ", ubHp, ubLevel + 1, iSalvos,
				seconds(sHeld), seconds(sBrake),
				seconds(worstCase(uwSector, sOne)),
				seconds(worstCase(uwSector, sOneBrake)),
				latestBrake(uwSector, brakeAttack(ubLevel), 1)
			);
		}
	}
	/* Full speed: what it takes, the first and the hardest health */
	printf(
		"full speed: the gate is touched %.2f s after it is in full view\n",
		(double)crashFrame(8, SPEED_MAX, SPEED_MAX, 0, 0) / FPS
	);
	for(uint16_t uwSector = 0; uwSector < SECTORS; uwSector += 2) {
		for(uint8_t ubLevel = 0; ubLevel < 2; ++ubLevel) {
			tAttack sAttack = heldAttack(ubLevel);
			sAttack.uwSpeed = sAttack.uwAfter = SPEED_MAX;
			tWorst sFull = worstCase(uwSector, sAttack);
			sAttack.isHeld = 1;
			tWorst sAlong = worstCase(uwSector, sAttack);
			sAttack.isHeld = 0;
			printf(
				"  sector %u%s level %u: held from full view %s, held all along %s, "
				"latest shot and brake %.2f s\n",
				uwSector + 1, uwSector == 2 ? "+" : " ", ubLevel + 1, seconds(sFull),
				seconds(sAlong), latestBrake(uwSector, sAttack, 1)
			);
		}
	}
}

/*------------------------------------------------------------------ Real maps */

static void destroy(uint8_t ubGate) {
	const tGate *pGate = gatesGet(ubGate);
	int32_t lTop = pGate->uwRow * TUNNEL_TILE_SIZE;
	int16_t wMiddle = pGate->ubLeft * 16 + pGate->ubWidth * 8;
	for(int i = 0; i < 20 && !pGate->isDestroyed; ++i) {
		gatesOnShot(wMiddle, lTop + 27, 1, lTop - 100, s_pColumns);
	}
}

/* The pixel columns uwX, uwX + 1 across the gate's rows */
static int isClosedAt(const tGate *pGate, int16_t wX) {
	int32_t lTop = pGate->uwRow * TUNNEL_TILE_SIZE;
	return worldFindStop(&s_sMap, wX, lTop + 47, lTop, 0) >= 0;
}

static void checkMap(uint32_t ulSeed, uint16_t uwSector, long *pWidths) {
	static tTileBufferTileIndex pBefore[TUNNEL_COLS][MAP_ROWS];
	worldGenerate(&s_sMap, ulSeed, &g_sVeridie.sTunnel);
	memcpy(pBefore, s_pTiles, sizeof(pBefore));
	const uint32_t *pRock = worldGetRock();
	gatesReset(pRock, uwSector, s_pColumns, g_sVeridie.pGateHp);
	if(gatesCheckpoint() != -1) {
		fail("new gates already destroyed", ulSeed, 0);
	}
	for(uint8_t i = 0; i < GATE_COUNT; ++i) {
		const tGate *pGate = gatesGet(i);
		uint32_t ulOpen = (((1u << pGate->ubWidth) - 1) << pGate->ubLeft);
		if(pGate->ubWidth < TUNNEL_MIN_SPAN || pGate->ubWidth > GATE_WIDTH_MAX) {
			fail("gate of an unexpected width", ulSeed, pGate->ubWidth);
		}
		++pWidths[pGate->ubWidth];
		/* It sits on rock and fills the passage, in both of its rows */
		for(int r = 0; r < GATE_ROWS; ++r) {
			if(pRock[pGate->uwRow + r] != (0xFFFFF & ~ulOpen)) {
				fail("gate does not span its passage", ulSeed, i);
			}
		}
		for(int16_t x = pGate->ubLeft * 16; x < (pGate->ubLeft + pGate->ubWidth) * 16 - 1; ++x) {
			if(!isClosedAt(pGate, x)) {
				fail("a way past a closed gate", ulSeed, x);
			}
		}
	}

	for(uint8_t i = 0; i < GATE_COUNT; ++i) {
		const tGate *pGate = gatesGet(i);
		destroy(i);
		if(!pGate->isDestroyed || gatesCheckpoint() != i) {
			fail("gate not destroyed", ulSeed, i);
		}
		/* The way is free at both ends of the passage too */
		int32_t lTop = pGate->uwRow * TUNNEL_TILE_SIZE;
		for(
			int16_t x = pGate->ubLeft * 16 - HIT_LEFT;
			x <= (pGate->ubLeft + pGate->ubWidth) * 16 - 1 - HIT_RIGHT; ++x
		) {
			for(int32_t y = lTop - 40; y < lTop + 40; y += 3) {
				if(worldIsCrash(&s_sMap, x, y)) {
					fail("a destroyed gate is in the way", ulSeed, x);
				}
			}
		}
		/* Only the stumps at the walls differ from the map before the gate */
		for(int c = 1; c < pGate->ubWidth - 1; ++c) {
			for(int r = 0; r < GATE_ROWS; ++r) {
				int x = pGate->ubLeft + c, y = pGate->uwRow + r;
				if(s_pTiles[x][y] != pBefore[x][y]) {
					fail("floor not put back", ulSeed, i);
				}
			}
		}

		/* Restart just past it: free, and closed gates whole again */
		int32_t lCamera;
		int16_t wX;
		gatesRestartPosition(i, &lCamera, &wX);
		gatesRestore(s_pColumns);
		if(!gatesGet(i)->isDestroyed) {
			fail("destroyed gate came back", ulSeed, i);
		}
		if(lCamera <= 0 || lCamera > START_CAMERA) {
			fail("restart outside the map", ulSeed, i);
		}
		/* Room for a moment of flight without steering */
		for(int32_t d = 0; d <= 48; d += 2) {
			if(worldIsCrash(&s_sMap, wX, lCamera - d + MODULE_SCREEN_Y)) {
				fail("restart in rock", ulSeed, i);
			}
		}
	}
	gatesReset(pRock, uwSector, s_pColumns, g_sVeridie.pGateHp);
	/* A shot elsewhere on a gate or before it is in full view does no damage */
	const tGate *pGate = gatesGet(0);
	int32_t lTop = pGate->uwRow * TUNNEL_TILE_SIZE;
	int16_t wMiddle = pGate->ubLeft * 16 + pGate->ubWidth * 8;
	if(gatesOnShot(wMiddle, lTop + 27, 1, lTop + 1, s_pColumns) != GATE_BOUNCE) {
		fail("damage before the gate is in view", ulSeed, 0);
	}
	if(
		pGate->ubWidth * 8 > GATE_LOCK_HALF + 1 && gatesOnShot(
			wMiddle + GATE_LOCK_HALF + 1, lTop + 27, 1, lTop, s_pColumns
		) != GATE_BOUNCE
	) {
		fail("damage beside the lock", ulSeed, 0);
	}
	/* Hurt, then whole again after a lost life */
	for(int i = 0; i < pGate->ubHpMax - 1; ++i) {
		gatesOnShot(wMiddle, lTop + 27, 1, lTop, s_pColumns);
	}
	gatesRestore(s_pColumns);
	if(pGate->ubHp != pGate->ubHpMax) {
		fail("closed gate stays hurt after a restart", ulSeed, pGate->ubHp);
	}
}

/*------------------------------------------------------------------ The waves */

static tWavePlan s_sPlan;

static int isAnyOnScreen(int32_t lCamera) {
	for(int i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = enemiesGet(i);
		int32_t lY = pEnemy->lY - lCamera;
		if(pEnemy->ubState == ENEMY_ALIVE && lY > -DRONE_SIZE && lY < PLAY_HEIGHT) {
			return 1;
		}
	}
	return enemiesGetShot(0)->isActive || enemiesGetShot(1)->isActive;
}

/*
 * The whole sector at a constant speed: nothing is on the screen from the gate's
 * first row showing until the module is at it.
 */
static void checkQuiet(uint32_t ulSeed, uint16_t uwSpeed) {
	enemiesReset(&s_sPlan, worldGetRock());
	int16_t wX = 144;
	int32_t lEnd = ARENA_APPROACH_ROW * TUNNEL_TILE_SIZE;
	for(int32_t lCamera = START_CAMERA - uwSpeed; lCamera > lEnd; lCamera -= uwSpeed) {
		enemiesUpdate(lCamera, uwSpeed, wX);
		for(uint8_t i = 0; i < GATE_COUNT; ++i) {
			int32_t lTop = gatesGet(i)->uwRow * TUNNEL_TILE_SIZE;
			int32_t lTouch = lTop + GATE_ROWS * TUNNEL_TILE_SIZE - MODULE_SCREEN_Y - HIT_TOP;
			if(lCamera < lTop + GATE_ROWS * 16 && lCamera >= lTouch && isAnyOnScreen(lCamera)) {
				fail("formation at a gate", ulSeed, i * 100 + uwSpeed);
			}
		}
	}
}

/* After a restart past a gate: a calm, then no formation appears on the module */
static void checkRestart(uint32_t ulSeed, uint16_t uwSpeed, long *pFirst, long *pCount) {
	for(uint8_t i = 0; i < GATE_COUNT; ++i) {
		int32_t lCamera;
		int16_t wX;
		gatesRestartPosition(i, &lCamera, &wX);
		enemiesReset(&s_sPlan, worldGetRock());
		enemiesSkipTo(lCamera - RESTART_CALM);
		int32_t lStart = lCamera;
		int iSeen = -1;
		for(int f = 1; f <= 600 && lCamera > ARENA_APPROACH_ROW * 16 + uwSpeed; ++f) {
			lCamera -= uwSpeed;
			enemiesUpdate(lCamera, uwSpeed, wX);
			if(isAnyOnScreen(lCamera)) {
				if(lStart - lCamera < RESTART_CALM) {
					fail("no calm after a restart", ulSeed, i);
				}
				if(iSeen < 0) {
					iSeen = f;
					*pFirst += lStart - lCamera;
					++*pCount;
				}
				/* It comes from above: its first frames are far from the module */
				if(f - iSeen < 20 && enemiesCheckCrash(wX, lCamera) != CRASH_NONE) {
					fail("formation on the module after a restart", ulSeed, i);
				}
			}
		}
	}
}

int main(int argc, char **argv) {
	int iSeeds = argc > 1 ? atoi(argv[1]) : SEEDS;
	for(int x = 0; x < TUNNEL_COLS; ++x) {
		s_pColumns[x] = s_pTiles[x];
	}
	if(argc > 1 && !strcmp(argv[1], "table")) {
		printTable();
		return 0;
	}
	proveInTime();

	long pWidths[TUNNEL_COLS] = {0}, lFirst = 0, lCount = 0;
	for(int s = 0; s < iSeeds; ++s) {
		uint32_t ulSeed = s * 7919u + 1;
		uint16_t uwSector = s % 5;
		checkMap(ulSeed, uwSector, pWidths);
		wavePlan(
			&s_sPlan, ulSeed, uwSector, worldGetRock(), MAP_ROWS, ARENA_APPROACH_ROW,
			&g_sVeridie.sWaves
		);
		for(uint16_t uwSpeed = SPEED_MIN >> 8; uwSpeed <= SPEED_MAX >> 8; uwSpeed *= 2) {
			checkQuiet(ulSeed, uwSpeed);
			checkRestart(ulSeed, uwSpeed, &lFirst, &lCount);
		}
	}
	printf("gate widths:");
	for(int w = 0; w <= GATE_WIDTH_MAX; ++w) {
		if(pWidths[w]) {
			printf(" %d: %ld", w, pWidths[w]);
		}
	}
	printf(
		"\nOK: gates in %d maps; after a restart the first drone shows %ld px on\n",
		iSeeds, lCount ? lFirst / lCount : 0
	);
	return 0;
}

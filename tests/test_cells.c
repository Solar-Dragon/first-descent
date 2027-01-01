/*
 * Host test of the energy cells and of the pipes in the rock, with the game's
 * own code for the map, the shots and the score:
 * - a cell takes CELL_HITS hits, fewer leave it to be collected, the last one
 *   scores SCORE_CELL,
 * - no shot passes over a cell between two frames, none hits one above the
 *   screen,
 * - after a lost life cells shot down, cracked and collected are whole again,
 * - in real maps the cells are where the tunnel puts them, the energy lasts
 *   from one to the next without shooting any, and the pipes change nothing but
 *   the look of inner rock.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/arena.h"
#include "../src/gate.h"
#include "../src/score.h"
#include "../src/shot.h"
#include "../src/world.h"
#include "../src/worlddef.h"

#define SEEDS 500 /* default, pass a number for more */

#define CHECK(isOk, ...) do { \
	if(!(isOk)) { \
		printf("FAIL (cells): "); \
		printf(__VA_ARGS__); \
		printf("\n"); \
		exit(1); \
	} \
} while(0)

static tTileBufferTileIndex s_pTiles[TUNNEL_COLS][MAP_ROWS];
static tTileBufferTileIndex *s_pColumns[TUNNEL_COLS];
static tTileBufferManager s_sMap = {s_pColumns};

#define COL 8
#define ROW 1000
#define CELL_MID_X (COL * 16 + 8)

static void clearMap(void) {
	memset(s_pTiles, 0, sizeof(s_pTiles));
	s_pTiles[COL][ROW] = TILE_CELL;
}

static void checkHits(void) {
	WORD wX;
	LONG lY;
	LONG lHit = ROW * 16 + CELL_BOTTOM;
	scoreReset();
	clearMap();
	/* Beside the crystal and in other tiles: nothing */
	CHECK(worldHitCell(&s_sMap, COL * 16 - 2, lHit, &wX, &lY) == CELL_MISS, "left of it");
	CHECK(worldHitCell(&s_sMap, COL * 16 + 14, lHit, &wX, &lY) == CELL_MISS, "right of it");
	CHECK(s_pTiles[COL][ROW] == TILE_CELL && !scoreGet(), "changed by a miss");
	for(int i = 1; i < CELL_HITS; ++i) {
		CHECK(worldHitCell(&s_sMap, CELL_MID_X, lHit, &wX, &lY) == CELL_DAMAGE, "hit %d", i);
		CHECK(s_pTiles[COL][ROW] == PICTURE_CELL_HIT + i - 1, "picture after hit %d", i);
		CHECK(mapPictureIsCell(s_pTiles[COL][ROW]) && !scoreGet(), "gone after hit %d", i);
		CHECK(!mapPictureIsSolid(s_pTiles[COL][ROW], 8, 8), "a cracked cell is solid");
		/* Still collected, then put back for the next hit */
		tTileBufferTileIndex uwCracked = s_pTiles[COL][ROW];
		CHECK(
			worldCollectCells(&s_sMap, CELL_MID_X - MODULE_SIZE / 2, ROW * 16 - 10) == 1,
			"cracked cell not collected"
		);
		s_pTiles[COL][ROW] = uwCracked;
	}
	CHECK(worldHitCell(&s_sMap, CELL_MID_X, lHit, &wX, &lY) == CELL_DESTROYED, "last hit");
	CHECK(s_pTiles[COL][ROW] == TILE_CELL_USED && scoreGet() == SCORE_CELL, "score %u", scoreGet());
	CHECK(wX == CELL_MID_X && lY == ROW * 16 + 8, "middle");
	CHECK(worldHitCell(&s_sMap, CELL_MID_X, lHit, &wX, &lY) == CELL_MISS, "hit when gone");
	CHECK(!worldCollectCells(&s_sMap, CELL_MID_X - MODULE_SIZE / 2, ROW * 16 - 10), "collected when gone");
	CHECK(CELL_HITS == 6 && SCORE_CELL == 200, "not what was specified");
	CHECK(CELL_SHOT_TOP * 3 == PLAY_HEIGHT, "not the lower two thirds");
}

static int newSparks(LONG *pY) {
	int iCount = 0;
	for(int i = 0; i < SHOT_PAIRS; ++i) {
		for(int s = 0; s < SHOT_SIDES; ++s) {
			const tShot *pShot = &shotsGetPair(i)->pSides[s];
			if(pShot->eState == SHOT_SPARK && pShot->ubTimer == SPARK_FRAMES) {
				*pY = pShot->lY;
				++iCount;
			}
		}
	}
	return iCount;
}

/*
 * Fire held under a cell with one barrel, at every speed and place of the
 * camera; with no flight the module waits with the cell low enough
 */
static void checkShots(void) {
	for(int iScroll = 0; iScroll <= SPEED_MAX >> 8; ++iScroll) {
		for(int iPhase = 0; iPhase < 32; ++iPhase) {
			for(int iSide = 0; iSide < SHOT_SIDES; ++iSide) {
				/* The barrel's two columns in the middle of the cell */
				WORD wModuleX = CELL_MID_X - shotGetOffsetX(iSide) - SHOT_WIDTH / 2;
				LONG lModuleY = ROW * 16 + (iScroll ? 330 : 80) + iPhase;
				int iHits = 0, isGone = 0;
				clearMap();
				shotsReset();
				for(int f = 0; f < 400 && lModuleY > ROW * 16 + 16; ++f) {
					lModuleY -= iScroll;
					LONG lLine = lModuleY - MODULE_SCREEN_Y + CELL_SHOT_TOP;
					shotsUpdate(&s_sMap, wModuleX, lModuleY, iScroll, 1, 0);
					LONG lY;
					WORD wX;
					LONG lCellY;
					int iNew = newSparks(&lY);
					CHECK(iNew <= 1, "two sparks at once");
					if(iNew) {
						CHECK(!isGone, "a shot stopped by a destroyed cell");
						CHECK(lY >= lLine, "hit in the upper third");
						tCellHit eHit = worldHitCell(
							&s_sMap, wModuleX + shotGetOffsetX(iSide) + SHOT_WIDTH / 2 - 1, lY,
							&wX, &lCellY
						);
						CHECK(eHit != CELL_MISS, "spark away from the cell, row %d", (int)lY);
						++iHits;
						isGone = eHit == CELL_DESTROYED;
					}
					for(int i = 0; i < SHOT_PAIRS; ++i) {
						const tShot *pShot = &shotsGetPair(i)->pSides[iSide];
						/* A shot is shorter than a step: it cannot jump the crystal */
						CHECK(
							isGone || pShot->eState != SHOT_FLY || pShot->lY < lLine ||
							pShot->lY < ROW * 16 + CELL_TOP || pShot->lY > ROW * 16 + CELL_BOTTOM,
							"a shot through a cell, scroll %d phase %d", iScroll, iPhase
						);
					}
				}
				/* At full speed the cell is not under fire quite long enough */
				CHECK(
					iScroll < SPEED_MAX >> 8 ? isGone && iHits == CELL_HITS : iHits >= CELL_HITS - 1,
					"scroll %d: %d hits", iScroll, iHits
				);
			}
		}
	}
	/*
	 * The cell on the screen but in its upper third, then above it: shots fly on
	 * and it stays whole
	 */
	const LONG pHigh[] = {ROW * 16 + 150, ROW * 16 + MODULE_SCREEN_Y + 18};
	LONG lModuleY = 0;
	for(int i = 0; i < 2; ++i) {
		lModuleY = pHigh[i];
		clearMap();
		shotsReset();
		for(int f = 0; f < 60; ++f) {
			LONG lY;
			shotsUpdate(&s_sMap, CELL_MID_X - SHOT_LEFT_X - SHOT_WIDTH / 2, lModuleY, 0, 1, 0);
			CHECK(!newSparks(&lY), "a hit high up, %d", i);
		}
	}
	/* Rock stops them there all the same */
	s_pTiles[COL][ROW] = PICTURE_ROCK;
	int iRock = 0;
	shotsReset();
	for(int f = 0; f < 60; ++f) {
		LONG lY;
		shotsUpdate(&s_sMap, CELL_MID_X - SHOT_LEFT_X - SHOT_WIDTH / 2, lModuleY, 0, 1, 0);
		iRock += newSparks(&lY);
	}
	CHECK(iRock, "rock above the screen");
}

static void checkRestore(void) {
	clearMap();
	s_pTiles[1][10] = TILE_CELL_USED;
	s_pTiles[2][20] = PICTURE_CELL_HIT;
	s_pTiles[3][30] = PICTURE_CELL_HIT + 1;
	s_pTiles[4][200] = PICTURE_CELL_HIT;
	s_pTiles[5][210] = TILE_CELL_USED;
	s_pTiles[6][40] = PICTURE_PIPE;
	worldRestoreCells(&s_sMap, 100);
	CHECK(s_pTiles[1][10] == TILE_CELL, "collected or shot down");
	CHECK(s_pTiles[2][20] == TILE_CELL && s_pTiles[3][30] == TILE_CELL, "cracked");
	CHECK(s_pTiles[4][200] == PICTURE_CELL_HIT && s_pTiles[5][210] == TILE_CELL_USED, "behind");
	CHECK(s_pTiles[6][40] == PICTURE_PIPE && s_pTiles[0][0] == TILE_FLOOR, "something else");
}

static uint32_t s_uPipeTiles, s_uCells, s_uMaxGap, s_uLeast = ENERGY_MAX;

static void checkMap(uint32_t ulSeed) {
	static uint8_t pPlain[MAP_ROWS][TUNNEL_COLS];
	tTunnel sTunnel;
	int8_t bCellCur, bCellNext;
	worldGenerate(&s_sMap, ulSeed, &g_sVeridie.sTunnel);

	/* The map as made before there were pipes */
	tunnelInit(&sTunnel, ulSeed, &g_sVeridie.sTunnel);
	tunnelAddGates(&sTunnel);
	uint32_t ulCur = arenaFlightRow(&sTunnel, 0, 0, 0, &bCellCur);
	uint32_t ulBelow = ulCur;
	int iEnergy = ENERGY_MAX, iLast = 0;
	for(int r = 0; r < MAP_ROWS; ++r) {
		uint32_t ulAbove = arenaFlightRow(&sTunnel, r + 1, ulBelow, ulCur, &bCellNext);
		int y = MAP_ROWS - 1 - r;
		tunnelBuildPictures(
			ulBelow, ulCur, ulAbove, y < ARENA_CAVERN_END ? arenaTextureRow(y) : r, pPlain[y]
		);
		if(bCellCur >= 0) {
			pPlain[y][bCellCur] = TILE_CELL;
		}
		/*
		 * The flight at cruise, collecting every cell and shooting none, up to
		 * the cavern: 8 frames a row, one unit of energy a frame
		 */
		if(y >= ARENA_APPROACH_ROW) {
			iEnergy -= 16 * 256 / SPEED_CRUISE;
			CHECK(iEnergy > 0, "seed %u row %d: out of energy", ulSeed, r);
			if((uint32_t)iEnergy < s_uLeast) {
				s_uLeast = iEnergy;
			}
			if(bCellCur >= 0) {
				iEnergy = MIN(iEnergy + ENERGY_CELL, ENERGY_MAX);
				if((uint32_t)(r - iLast) > s_uMaxGap) {
					s_uMaxGap = r - iLast;
				}
				iLast = r;
				++s_uCells;
			}
		}
		ulBelow = ulCur;
		ulCur = ulAbove;
		bCellCur = bCellNext;
	}

	for(int x = 0; x < TUNNEL_COLS; ++x) {
		for(int y = 0; y < MAP_ROWS; ++y) {
			uint16_t uwNow = s_pTiles[x][y], uwWas = pPlain[y][x];
			if(uwNow == uwWas) {
				continue;
			}
			CHECK(
				uwNow >= PICTURE_PIPE && uwNow < PICTURE_ALL && y >= ARENA_CAVERN_END &&
				uwWas >= PICTURE_ROCK && uwWas < PICTURE_EDGE,
				"seed %u at %d,%d: %u instead of %u", ulSeed, x, y, uwNow, uwWas
			);
			CHECK(mapPictureIsSolid(uwNow, 0, 0) && mapPictureIsSolid(uwNow, 15, 15), "pipe not solid");
			++s_uPipeTiles;
		}
	}
}

int main(int argc, char **argv) {
	int iSeeds = argc > 1 ? atoi(argv[1]) : SEEDS;
	for(int x = 0; x < TUNNEL_COLS; ++x) {
		s_pColumns[x] = s_pTiles[x];
	}
	checkHits();
	checkShots();
	checkRestore();
	for(int i = 1; i <= iSeeds; ++i) {
		checkMap(i * 977u);
	}
	printf(
		"OK: energy cells; %d seeds: %.0f cells a sector, at most %u rows apart, at least "
		"%u energy left at cruise; %.0f pipe tiles a sector\n",
		iSeeds, (double)s_uCells / iSeeds, s_uMaxGap, s_uLeast, (double)s_uPipeTiles / iSeeds
	);
	return 0;
}

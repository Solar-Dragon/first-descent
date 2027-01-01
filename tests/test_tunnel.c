/*
 * Host test of the tunnel generator: determinism, minimal passage width,
 * reachability of the whole sector by a module flying at top speed, and tile
 * pictures which have the solid pixels of their shapes. All of it with the
 * gates, which must change the tunnel only near them.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/config.h"
#include "../src/tunnel.h"
#include "../src/worlddef.h"

#define SEEDS 300 /* default, pass a number for more */
#define ROWS SECTOR_ROWS
#define WIDTH_PX (TUNNEL_COLS * TUNNEL_TILE_SIZE)
/* Pixel rows: flight goes towards higher index */
#define HEIGHT_PX (ROWS * TUNNEL_TILE_SIZE)

static uint8_t s_pMap[ROWS][TUNNEL_COLS];      /* shapes */
static uint8_t s_pPictures[ROWS][TUNNEL_COLS]; /* what the game's map holds */
static long s_pUsed[PICTURE_COUNT];
static uint32_t s_pMask[ROWS];
static int s_iIslands, s_iCells, s_iMinSpan = TUNNEL_COLS;

static void fail(const char *szWhat, uint32_t ulSeed, int iRow) {
	printf("FAIL: %s (seed %u, row %d)\n", szWhat, ulSeed, iRow);
	exit(1);
}

static void generate(uint32_t ulSeed, int isGated) {
	tTunnel sTunnel;
	int8_t pCells[ROWS + 1];
	static uint32_t pMask[ROWS + 1];

	tunnelInit(&sTunnel, ulSeed, &g_sVeridie.sTunnel);
	if(isGated) {
		tunnelAddGates(&sTunnel);
	}
	for(int i = 0; i <= ROWS; ++i) {
		pMask[i] = tunnelNextRow(&sTunnel, &pCells[i]);
	}
	for(int i = 0; i < ROWS; ++i) {
		s_pMask[i] = pMask[i];
		tunnelBuildTiles(i ? pMask[i - 1] : pMask[0], pMask[i], pMask[i + 1], i, s_pMap[i]);
		if(pCells[i] >= 0) {
			if(pMask[i] & (1u << pCells[i])) {
				fail("cell inside rock", ulSeed, i);
			}
			s_pMap[i][pCells[i]] = TILE_CELL;
			++s_iCells;
		}
		tunnelBuildPictures(
			i ? pMask[i - 1] : pMask[0], pMask[i], pMask[i + 1], i, s_pPictures[i]
		);
		if(pCells[i] >= 0) {
			s_pPictures[i][pCells[i]] = TILE_CELL;
		}
	}
}

/*
 * Every picture stands for one shape only and has exactly its solid pixels, so
 * a picture is compared pixel by pixel when it first appears.
 */
static void checkPictures(uint32_t ulSeed) {
	static int pShape[PICTURE_COUNT]; /* shape + 1, 0: not seen yet */

	for(int r = 0; r < ROWS; ++r) {
		for(int c = 0; c < TUNNEL_COLS; ++c) {
			int iShape = s_pMap[r][c], iPicture = s_pPictures[r][c];
			if(iPicture >= PICTURE_COUNT) {
				fail("no such picture", ulSeed, r);
			}
			++s_pUsed[iPicture];
			/* The plain rock shapes share their pictures */
			int iKind = iShape >= TILE_ROCK && iShape <= TILE_EDGE_BASE ? TILE_ROCK : iShape;
			if(pShape[iPicture]) {
				if(pShape[iPicture] != iKind + 1) {
					fail("picture of two shapes", ulSeed, r);
				}
				continue;
			}
			pShape[iPicture] = iKind + 1;
			for(int y = 0; y < 16; ++y) {
				for(int x = 0; x < 16; ++x) {
					if(
						tunnelPictureIsSolid(iPicture, x, y) != tunnelTileIsSolid(iShape, x, y)
					) {
						fail("picture and shape differ in solidity", ulSeed, r);
					}
				}
			}
		}
	}
}

/* Every open span is wide enough and continues into the next and previous row. */
static void checkSpans(uint32_t ulSeed) {
	for(int r = 0; r < ROWS; ++r) {
		uint32_t ulMask = s_pMask[r];
		int iSpans = 0;
		if(!(ulMask & 1) || !(ulMask & (1u << (TUNNEL_COLS - 1)))) {
			fail("side column open", ulSeed, r);
		}
		for(int c = 0; c < TUNNEL_COLS; ++c) {
			if(ulMask & (1u << c)) {
				continue;
			}
			int e = c;
			while(e + 1 < TUNNEL_COLS && !(ulMask & (1u << (e + 1)))) {
				++e;
			}
			uint32_t ulSpan = ((2u << e) - 1) & ~((1u << c) - 1);
			int iWidth = e - c + 1;
			if(iWidth < s_iMinSpan) {
				s_iMinSpan = iWidth;
			}
			if(iWidth < TUNNEL_MIN_SPAN) {
				fail("span too narrow", ulSeed, r);
			}
			for(int n = r - 1; n <= r + 1; n += 2) {
				if(n >= 0 && n < ROWS && __builtin_popcount(ulSpan & ~s_pMask[n]) < 3) {
					fail("span is a dead end", ulSeed, r);
				}
			}
			++iSpans;
			c = e;
		}
		if(!iSpans || iSpans > 2) {
			fail("wrong span count", ulSeed, r);
		}
		if(iSpans == 2) {
			++s_iIslands;
		}
	}
}

/*
 * Pixel exact flight: the full 32x32 sprite box (bigger than the game's hitbox)
 * must get through at top speed, with 3 px sideways per 4 px forward.
 */
static uint8_t s_pFree[HEIGHT_PX][WIDTH_PX];
static uint8_t s_pReach[HEIGHT_PX / 4][WIDTH_PX];

static void checkFlight(uint32_t ulSeed) {
	static uint8_t pRun[WIDTH_PX];
	static uint16_t pClear[HEIGHT_PX][WIDTH_PX];

	for(int y = 0; y < HEIGHT_PX; ++y) {
		int r = y / 16;
		for(int x = 0; x < WIDTH_PX; ++x) {
			/* map y grows down, flight y grows up */
			uint8_t isSolid = tunnelTileIsSolid(s_pMap[r][x / 16], x % 16, 15 - y % 16);
			pRun[x] = isSolid;
		}
		/* columns of 32 free pixels to the right */
		int iFree = 0;
		for(int x = WIDTH_PX - 1; x >= 0; --x) {
			iFree = pRun[x] ? 0 : iFree + 1;
			pClear[y][x] = iFree >= MODULE_SIZE ? (y ? pClear[y - 1][x] + 1 : 1) : 0;
			s_pFree[y][x] = pClear[y][x] >= MODULE_SIZE;
		}
	}

	/* s_pFree[y][x]: box with bottom y-31 and top y is clear. */
	int iFirst = MODULE_SIZE - 1;
	int iSteps = (HEIGHT_PX - iFirst) / 4;
	memset(s_pReach, 0, sizeof(s_pReach));
	for(int x = 0; x < WIDTH_PX; ++x) {
		s_pReach[0][x] = s_pFree[iFirst][x];
	}
	for(int s = 1; s < iSteps; ++s) {
		int y = iFirst + s * 4, iAny = 0;
		for(int x = 0; x < WIDTH_PX; ++x) {
			if(!s_pFree[y][x]) {
				continue;
			}
			for(int d = -3; d <= 3; ++d) {
				if(x + d >= 0 && x + d < WIDTH_PX && s_pReach[s - 1][x + d]) {
					s_pReach[s][x] = 1;
					iAny = 1;
					break;
				}
			}
		}
		if(!iAny) {
			fail("tunnel not passable at top speed", ulSeed, y / 16);
		}
	}
}

static uint32_t hashMap(void) {
	uint32_t ulHash = 2166136261u;
	const uint8_t *p = &s_pMap[0][0];
	for(size_t i = 0; i < sizeof(s_pMap); ++i) {
		ulHash = (ulHash ^ p[i]) * 16777619u;
	}
	return ulHash;
}

static void ends(uint32_t ulMask, int *pLeft, int *pRight) {
	*pLeft = 1;
	while(ulMask & (1u << *pLeft)) {
		++*pLeft;
	}
	*pRight = TUNNEL_COLS - 2;
	while(ulMask & (1u << *pRight)) {
		--*pRight;
	}
}

/* Rows further than this from a gate are those of the tunnel without gates */
#define GATE_REACH 40
static long s_lChanged;
static int s_iReach;

static int fromGate(int r) {
	int iBest = ROWS;
	for(int i = 0; i < GATE_COUNT; ++i) {
		int d = r < GATE_ROW(i) ? GATE_ROW(i) - r :
			r > GATE_ROW(i) + GATE_ROWS - 1 ? r - GATE_ROW(i) - GATE_ROWS + 1 : 0;
		iBest = d < iBest ? d : iBest;
	}
	return iBest;
}

/*
 * The gated map against that without gates: a straight passage of the same ends
 * as without them around each gate, no island and no cell in it, and the same
 * rows everywhere further away.
 */
static void checkGates(uint32_t ulSeed) {
	static uint32_t pRaw[ROWS];
	static uint8_t pRawMap[ROWS][TUNNEL_COLS];
	generate(ulSeed, 0);
	memcpy(pRaw, s_pMask, sizeof(pRaw));
	memcpy(pRawMap, s_pMap, sizeof(pRawMap));
	generate(ulSeed, 1);
	for(int r = 0; r < ROWS; ++r) {
		if(s_pMask[r] != pRaw[r]) {
			int d = fromGate(r);
			s_iReach = d > s_iReach ? d : s_iReach;
			++s_lChanged;
		}
		/* A shape takes its neighbours, hence one row more */
		if(fromGate(r) > GATE_REACH + 1 && memcmp(s_pMap[r], pRawMap[r], TUNNEL_COLS)) {
			/* A cell may move on: its next row came up earlier or later */
			fail("changed far from a gate", ulSeed, r);
		}
	}
	for(int i = 0; i < GATE_COUNT; ++i) {
		int g = GATE_ROW(i), iLeft, iRight;
		ends(pRaw[g], &iLeft, &iRight);
		if(iRight - iLeft >= GATE_WIDTH_MAX) {
			iRight = iLeft + GATE_WIDTH_MAX - 1;
		}
		uint32_t ulStraight = 0xFFFFF & ~(((2u << iRight) - 1) & ~((1u << iLeft) - 1));
		for(int r = g - GATE_STRAIGHT_BEFORE; r < g + GATE_ROWS + GATE_STRAIGHT_AFTER; ++r) {
			if(s_pMask[r] != ulStraight) {
				fail("passage not straight at a gate", ulSeed, r);
			}
		}
		for(int r = g; r < g + GATE_ROWS; ++r) {
			for(int c = 0; c < TUNNEL_COLS; ++c) {
				if(s_pMap[r][c] == TILE_CELL) {
					fail("cell in a gate", ulSeed, r);
				}
			}
		}
	}
}

/* A sector was twice as long; its map of seed 1 had this hash */
#define LONG_ROWS 3000
#define LONG_HASH 0x3eac9996u
#define SECTOR_HASH 0x82feede0u
/*
 * The sector of seed 1 with its gates: it differs from the one above only near
 * them, see checkGates()
 */
#define GATED_HASH 0x11655f8fu

/*
 * The shapes of the flight's first rows do not depend on where the sector ends:
 * the first SECTOR_ROWS rows of the long sector are today's sector. Returns the
 * hash of the first iKept rows of the long one.
 */
static uint32_t longHash(uint32_t ulSeed, int iKept) {
	static uint32_t pMask[LONG_ROWS + 1];
	static int8_t pCells[LONG_ROWS + 1];
	tTunnel sTunnel;
	uint32_t ulHash = 2166136261u;

	tunnelInit(&sTunnel, ulSeed, &g_sVeridie.sTunnel);
	for(int i = 0; i <= LONG_ROWS; ++i) {
		pMask[i] = tunnelNextRow(&sTunnel, &pCells[i]);
	}
	for(int i = 0; i < iKept; ++i) {
		uint8_t pShapes[TUNNEL_COLS];
		tunnelBuildTiles(i ? pMask[i - 1] : pMask[0], pMask[i], pMask[i + 1], i, pShapes);
		if(pCells[i] >= 0) {
			pShapes[pCells[i]] = TILE_CELL;
		}
		for(int x = 0; x < TUNNEL_COLS; ++x) {
			ulHash = (ulHash ^ pShapes[x]) * 16777619u;
		}
	}
	return ulHash;
}

int main(int argc, char **argv) {
	int iSeeds = argc > 1 ? atoi(argv[1]) : SEEDS;
	for(uint32_t ulSeed = 0; ulSeed < (uint32_t)iSeeds; ++ulSeed) {
		checkGates(ulSeed);
		uint32_t ulHash = hashMap();
		checkPictures(ulSeed);
		checkSpans(ulSeed);
		checkFlight(ulSeed);
		generate(ulSeed, 1);
		if(hashMap() != ulHash) {
			fail("not deterministic", ulSeed, 0);
		}
	}
	generate(1, 1);
	uint32_t ulGated = hashMap();
	generate(1, 0);
	uint32_t ulOne = hashMap();
	generate(2, 0);
	if(hashMap() == ulOne) {
		fail("seeds give the same tunnel", 2, 0);
	}
	long lRock = 0, lDecor = 0, lRare = 0;
	for(int i = PICTURE_ROCK; i < PICTURE_EDGE; ++i) {
		*(i < PICTURE_DECOR ? &lRock : &lDecor) += s_pUsed[i];
	}
	for(int i = PICTURE_RARE; i < PICTURE_SLANT; ++i) {
		lRare += s_pUsed[i];
	}
	printf(
		"pictures: %.1f%% of plain rock with crystals, %ld rare shapes\n",
		100.0 * lDecor / (lRock + lDecor), lRare
	);
	/*
	 * Fixed value: the same seed must give the same tunnel on every build. It is
	 * of the shapes, so that the tunnel is proven not to change with its pictures.
	 */
	printf("seed 1 map hash: %08x without gates, %08x with them\n", ulOne, ulGated);
	if(longHash(1, LONG_ROWS) != LONG_HASH) {
		fail("the generator has changed", 1, LONG_ROWS);
	}
	if(ulOne != longHash(1, ROWS) || ulOne != SECTOR_HASH) {
		fail("not the start of the long sector", 1, ROWS);
	}
	if(ulGated != GATED_HASH) {
		fail("the gated tunnel has changed", 1, ROWS);
	}
	printf(
		"gates: %.1f rows of a sector differ, the furthest %d rows from its gate\n",
		(double)s_lChanged / iSeeds, s_iReach
	);
	printf(
		"OK: %d seeds x %d rows, narrowest span %d tiles, %.1f%% rows split, "
		"%.1f rows per energy cell\n",
		iSeeds, ROWS, s_iMinSpan, 100.0 * s_iIslands / 2 / ((double)iSeeds * ROWS),
		2.0 * iSeeds * ROWS / s_iCells
	);
	return 0;
}

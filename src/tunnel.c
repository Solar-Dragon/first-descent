#include "tunnel.h"

static uint32_t rngNext(tTunnel *pTunnel) {
	/* xorshift32 */
	uint32_t ulX = pTunnel->ulRng;
	ulX ^= ulX << 13;
	ulX ^= ulX >> 17;
	ulX ^= ulX << 5;
	pTunnel->ulRng = ulX;
	return ulX;
}

static uint8_t rngBelow(tTunnel *pTunnel, uint8_t ubLimit) {
	return (uint8_t)((uint16_t)(rngNext(pTunnel) >> 16) % ubLimit);
}

/* The pattern is 10 tiles wide and 2 high, every second row shifted by 4 */
#define PATTERN_WIDTH (TUNNEL_PHASES / 2)

/*
 * A picture is the first one of its shape plus, where the shape has all of them,
 * the phase.
 */
#define EDGE_(i) (PICTURE_EDGE + (i) * TUNNEL_PHASES)
#define SLANT_(i) (PICTURE_SLANT + (i) * TUNNEL_PHASES)
/* Shapes from TILE_EDGE_BASE + 1 on: masks 1-15 and the corners */
#define EDGE_PICTURES \
	PICTURE_RARE + 0, EDGE_(0), SLANT_(0), \
	PICTURE_RARE + 1, PICTURE_RARE + 2, SLANT_(1), \
	PICTURE_RARE + 3, EDGE_(1), SLANT_(3), \
	PICTURE_RARE + 4, PICTURE_RARE + 5, SLANT_(2), \
	PICTURE_RARE + 6, PICTURE_RARE + 7, PICTURE_RARE + 8, \
	EDGE_(2), EDGE_(3), EDGE_(4), EDGE_(5)
/* By shape, free space not used; the second table is for rows with crystals */
static const uint8_t s_pFirstPicture[2][TILE_COUNT] = {
	{0, 1, 2, 3, TILE_CELL, TILE_CELL_USED,
		PICTURE_ROCK, PICTURE_ROCK, PICTURE_ROCK, EDGE_PICTURES},
	{0, 1, 2, 3, TILE_CELL, TILE_CELL_USED,
		PICTURE_ROCK, PICTURE_DECOR, PICTURE_ROCK, EDGE_PICTURES},
};
/* 0xFF: the shape has a picture for every phase */
static const uint8_t s_pPhaseMask[TILE_COUNT] = {
	0, 0, 0, 0, 0, 0,
	0xFF, 0xFF, 0xFF,
	0, 0xFF, 0xFF, 0, 0, 0xFF, 0, 0xFF, 0xFF, 0, 0, 0xFF, 0, 0, 0,
	0xFF, 0xFF, 0xFF, 0xFF
};
static const uint8_t s_pWrapped[PATTERN_WIDTH + TUNNEL_COLS] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9
};

void tunnelInit(tTunnel *pTunnel, uint32_t ulSeed, const tTunnelShape *pShape) {
	pTunnel->pShape = pShape;
	pTunnel->ulRng = ulSeed ^ 0x9E3779B9u;
	if(!pTunnel->ulRng) {
		pTunnel->ulRng = 1;
	}
	for(uint8_t i = 0; i < 8; ++i) {
		rngNext(pTunnel);
	}
	pTunnel->uwRow = 0;
	pTunnel->bLeft = pTunnel->bTargetLeft = 5;
	pTunnel->bRight = pTunnel->bTargetRight = 14;
	pTunnel->ubTargetRows = 0;
	pTunnel->ubIslandRows = 0;
	pTunnel->ubIslandLength = 0;
	pTunnel->bIslandCol = 0;
	pTunnel->ubIslandCooldown = pShape->ubIslandFirst;
	pTunnel->ubCellCountdown = pShape->ubCellGapMin;
	pTunnel->isGated = 0;
	pTunnel->isIslandHidden = 0;
}

static void chooseTarget(tTunnel *pTunnel) {
	const tTunnelShape *pShape = pTunnel->pShape;
	/* The narrowest corridor shrinks with distance */
	uint16_t uwLevel = pTunnel->uwRow >> pShape->ubNarrowShift;
	uint8_t ubMin = pShape->ubNarrowStart - (
		uwLevel > pShape->ubNarrowSteps ? pShape->ubNarrowSteps : (uint8_t)uwLevel
	);
	uint8_t ubWidth = ubMin + rngBelow(pTunnel, pShape->ubWidthMax - ubMin + 1);
	/* Column 0 and the last column always stay rock. */
	int8_t bLeft = 1 + rngBelow(pTunnel, TUNNEL_COLS - 2 - ubWidth + 1);

	pTunnel->bTargetLeft = bLeft;
	pTunnel->bTargetRight = bLeft + ubWidth - 1;
	pTunnel->ubTargetRows = pShape->ubTargetMin + rngBelow(pTunnel, pShape->ubTargetRange);
}

static int8_t stepTowards(int8_t bValue, int8_t bTarget) {
	if(bValue < bTarget) {
		return bValue + 1;
	}
	if(bValue > bTarget) {
		return bValue - 1;
	}
	return bValue;
}

static uint32_t columnBits(int8_t bFirst, int8_t bLast) {
	return ((2uL << bLast) - 1) & ~((1uL << bFirst) - 1);
}

void tunnelAddGates(tTunnel *pTunnel) {
	tTunnel sAhead = *pTunnel;
	int8_t bCell;
	uint8_t i = 0;
	while(i < GATE_COUNT) {
		uint16_t uwRow = sAhead.uwRow;
		tunnelNextRow(&sAhead, &bCell);
		if(uwRow == GATE_ROW(i)) {
			pTunnel->pGateLeft[i] = sAhead.bLeft;
			pTunnel->pGateRight[i] = sAhead.bRight;
			/* The walls move on their own and may be further apart than any chosen */
			if(sAhead.bRight - sAhead.bLeft >= GATE_WIDTH_MAX) {
				pTunnel->pGateRight[i] = sAhead.bLeft + GATE_WIDTH_MAX - 1;
			}
			++i;
		}
	}
	pTunnel->isGated = 1;
}

static int8_t clampTo(int8_t bValue, int8_t bMiddle, uint16_t uwReach) {
	if(uwReach >= TUNNEL_COLS) {
		return bValue;
	}
	int8_t bReach = (int8_t)uwReach;
	return bValue < bMiddle - bReach ? bMiddle - bReach :
		bValue > bMiddle + bReach ? bMiddle + bReach : bValue;
}

/*
 * The walls of row uwRow near a gate: the further from the gate's straight part,
 * the further from its walls they may be, one tile every second row, the left
 * one and the right one in turns. Returns whether the row is in that part.
 */
static uint8_t nearGates(
	const tTunnel *pTunnel, uint16_t uwRow, int8_t *pLeft, int8_t *pRight
) {
	uint8_t isStraight = 0;
	for(uint8_t i = 0; i < GATE_COUNT; ++i) {
		uint16_t uwFrom = GATE_ROW(i) - GATE_STRAIGHT_BEFORE;
		uint16_t uwTo = GATE_ROW(i) + GATE_ROWS - 1 + GATE_STRAIGHT_AFTER;
		uint16_t uwAway = uwRow < uwFrom ? uwFrom - uwRow :
			uwRow > uwTo ? uwRow - uwTo : 0;
		*pLeft = clampTo(*pLeft, pTunnel->pGateLeft[i], (uwAway + 1) / 2);
		*pRight = clampTo(*pRight, pTunnel->pGateRight[i], uwAway / 2);
		isStraight |= !uwAway;
	}
	return isStraight;
}

/*
 * An island from row uwRow on, while the walls stand still: is any of it, or a
 * row beside it, where a gate changes the passage?
 */
static uint8_t isIslandAtGate(const tTunnel *pTunnel, uint16_t uwRow, uint8_t ubLength) {
	for(uint16_t y = uwRow - 1; y <= uwRow + ubLength; ++y) {
		int8_t bLeft = pTunnel->bLeft, bRight = pTunnel->bRight;
		if(
			nearGates(pTunnel, y, &bLeft, &bRight) ||
			bLeft != pTunnel->bLeft || bRight != pTunnel->bRight
		) {
			return 1;
		}
	}
	return 0;
}

uint32_t tunnelNextRow(tTunnel *pTunnel, int8_t *pCellCol) {
	const tTunnelShape *pShape = pTunnel->pShape;
	uint32_t ulSolid;

	if(pTunnel->uwRow >= pShape->ubStartRows && !pTunnel->ubIslandRows) {
		if(!pTunnel->ubTargetRows) {
			chooseTarget(pTunnel);
		}
		--pTunnel->ubTargetRows;

		uint8_t ubWidth = pTunnel->bRight - pTunnel->bLeft + 1;
		if(pTunnel->ubIslandCooldown) {
			--pTunnel->ubIslandCooldown;
		}
		if(
			!pTunnel->ubIslandCooldown && ubWidth >= pShape->ubIslandMinWidth &&
			!rngBelow(pTunnel, pShape->ubIslandChance)
		) {
			/* Walls stay still while the island passes. */
			pTunnel->ubIslandLength = pShape->ubIslandMin +
				rngBelow(pTunnel, pShape->ubIslandRange);
			pTunnel->ubIslandRows = pTunnel->ubIslandLength;
			pTunnel->bIslandCol = pTunnel->bLeft + ((ubWidth - pShape->ubIslandWidth) >> 1);
			pTunnel->isIslandHidden = pTunnel->isGated && isIslandAtGate(
				pTunnel, pTunnel->uwRow, pTunnel->ubIslandLength
			);
		}
		else {
			/*
			 * Each wall moves at most one tile every second row, so the corridor
			 * never shifts faster than the module can follow at top speed.
			 */
			int8_t bLeft = pTunnel->bLeft, bRight = pTunnel->bRight;
			if(pTunnel->uwRow & 1) {
				bRight = stepTowards(bRight, pTunnel->bTargetRight);
			}
			else {
				bLeft = stepTowards(bLeft, pTunnel->bTargetLeft);
			}
			/* A step must not squeeze the corridor below the minimum. */
			if(bRight - bLeft + 1 >= TUNNEL_MIN_SPAN) {
				pTunnel->bLeft = bLeft;
				pTunnel->bRight = bRight;
			}
		}
	}

	ulSolid = ((1uL << TUNNEL_COLS) - 1) & ~columnBits(pTunnel->bLeft, pTunnel->bRight);
	uint32_t ulIsland = 0;

	if(pTunnel->ubIslandRows) {
		uint8_t isTip = (
			pTunnel->ubIslandRows == 1 ||
			pTunnel->ubIslandRows == pTunnel->ubIslandLength
		);
		int8_t bFirst = pTunnel->bIslandCol + (isTip ? 1 : 0);
		int8_t bLast = pTunnel->bIslandCol + pShape->ubIslandWidth - 1 - (isTip ? 1 : 0);
		ulIsland = columnBits(bFirst, bLast);
		ulSolid |= ulIsland;
		if(!--pTunnel->ubIslandRows) {
			pTunnel->ubIslandCooldown = pShape->ubIslandCooldown;
		}
	}

	*pCellCol = -1;
	if(pTunnel->ubCellCountdown) {
		--pTunnel->ubCellCountdown;
	}
	else {
		/* Keep the cell away from the walls: both neighbours must be open. */
		uint8_t ubCol = pTunnel->bLeft + 1 + rngBelow(
			pTunnel, pTunnel->bRight - pTunnel->bLeft - 1
		);
		if(!(ulSolid & (7uL << (ubCol - 1)))) {
			*pCellCol = ubCol;
			pTunnel->ubCellCountdown = pShape->ubCellGapMin +
				rngBelow(pTunnel, pShape->ubCellGapRange);
		}
	}

	/*
	 * The gates change only what is given out: everything above, the state and
	 * the random numbers included, goes on as without them
	 */
	if(pTunnel->isGated) {
		int8_t bLeft = pTunnel->bLeft, bRight = pTunnel->bRight;
		nearGates(pTunnel, pTunnel->uwRow, &bLeft, &bRight);
		ulSolid = ((1uL << TUNNEL_COLS) - 1) & ~columnBits(bLeft, bRight);
		if(!pTunnel->isIslandHidden) {
			ulSolid |= ulIsland;
		}
		if(*pCellCol >= 0) {
			for(uint8_t i = 0; i < GATE_COUNT; ++i) {
				if((uint16_t)(pTunnel->uwRow - GATE_ROW(i)) < GATE_ROWS) {
					*pCellCol = -1;
				}
			}
		}
		if(*pCellCol >= 0 && (ulSolid & (7uL << (*pCellCol - 1)))) {
			*pCellCol = -1;
		}
	}

	++pTunnel->uwRow;
	return ulSolid;
}

/*
 * Shapes and pictures come from the same code, made twice by the compiler, so
 * that the game pays next to nothing for the pictures: most rock needs only its
 * phase. Tile (col, row) has phase row % 2 * 10 + (col + shift) % 10.
 */
static inline __attribute__((always_inline)) void buildRow(
	uint32_t ulBelow, uint32_t ulCur, uint32_t ulAbove, uint16_t uwRow,
	uint8_t pTiles[TUNNEL_COLS], const uint8_t isPictures
) {
	const uint32_t ulOutside = ~(((uint32_t)1 << TUNNEL_COLS) - 1);
	ulBelow |= ulOutside;
	ulCur |= ulOutside;
	ulAbove |= ulOutside;

	/*
	 * Only rock which touches the tunnel needs a look at its neighbours. Find
	 * those columns for the whole row at once, to keep generation quick.
	 */
	uint32_t ulOpenNear = ~ulAbove | ~ulBelow | ~ulCur;
	ulOpenNear |= (~ulAbove | ~ulBelow) << 1 | (~ulAbove | ~ulBelow) >> 1;
	ulOpenNear |= ~ulCur << 1 | ~ulCur >> 1;
	uint8_t ubHash = (uint8_t)(uwRow * 7 + (uwRow >> 4));
	uint32_t ulBit = 1;
	const uint8_t *pPhase = 0, *pFirst = 0;
	uint8_t ubRowPhase = 0, ubDecorRow = 0;
	if(isPictures) {
		pPhase = &s_pWrapped[(uint16_t)(((uwRow + 1) >> 1) * 4) % PATTERN_WIDTH];
		ubRowPhase = (uwRow & 1) * PATTERN_WIDTH;
		/* One variant of plain rock has a crystal in every fourth row */
		ubDecorRow = !(uwRow & 3);
		pFirst = s_pFirstPicture[ubDecorRow];
	}

	for(uint8_t ubCol = 0; ubCol < TUNNEL_COLS; ++ubCol, ulBit <<= 1) {
		uint8_t ubTile;
		ubHash = (uint8_t)(ubHash * 5 + 23);
		if(!(ulCur & ulBit)) {
			/* Mostly plain floor, sometimes a speckled variant */
			ubTile = TILE_FLOOR + ((ubHash >> 4) < 4 ? (ubHash >> 4) : 0);
		}
		else if(!(ulOpenNear & ulBit)) {
			if(isPictures) {
				/* The same as pFirst of the variant, without working it out */
				pTiles[ubCol] = (
					ubDecorRow && (uint8_t)(ubHash - 86) < 85 ? PICTURE_DECOR : PICTURE_ROCK
				) + ubRowPhase + pPhase[ubCol];
				continue;
			}
			ubTile = TILE_ROCK + (ubHash < 86 ? 0 : (ubHash < 171 ? 1 : 2));
		}
		else {
			/* The outside of the map is rock: column -1 has no bit to test */
			uint32_t ulLeftBit = ulBit >> 1, ulRightBit = ulBit << 1;
			uint8_t ubMask = (
				((ulAbove & ulBit) ? 0 : TUNNEL_OPEN_UP) |
				((ulCur & ulRightBit) ? 0 : TUNNEL_OPEN_RIGHT) |
				((ulBelow & ulBit) ? 0 : TUNNEL_OPEN_DOWN) |
				((!ulLeftBit || (ulCur & ulLeftBit)) ? 0 : TUNNEL_OPEN_LEFT)
			);
			if(ubMask) {
				ubTile = TILE_EDGE_BASE + ubMask;
			}
			else if(!(ulAbove & ulRightBit)) {
				ubTile = TILE_CORNER_UR;
			}
			else if(!(ulBelow & ulRightBit)) {
				ubTile = TILE_CORNER_RD;
			}
			else if(ulLeftBit && !(ulBelow & ulLeftBit)) {
				ubTile = TILE_CORNER_DL;
			}
			else if(ulLeftBit && !(ulAbove & ulLeftBit)) {
				ubTile = TILE_CORNER_LU;
			}
			else {
				ubTile = TILE_ROCK;
			}
		}
		/* Free space keeps its number */
		if(isPictures && ubTile >= TILE_ROCK) {
			ubTile = pFirst[ubTile] + ((ubRowPhase + pPhase[ubCol]) & s_pPhaseMask[ubTile]);
		}
		pTiles[ubCol] = ubTile;
	}
}

void tunnelBuildTiles(
	uint32_t ulBelow, uint32_t ulCur, uint32_t ulAbove, uint16_t uwRow,
	uint8_t pTiles[TUNNEL_COLS]
) {
	buildRow(ulBelow, ulCur, ulAbove, uwRow, pTiles, 0);
}

void tunnelBuildPictures(
	uint32_t ulBelow, uint32_t ulCur, uint32_t ulAbove, uint16_t uwRow,
	uint8_t pTiles[TUNNEL_COLS]
) {
	buildRow(ulBelow, ulCur, ulAbove, uwRow, pTiles, 1);
}

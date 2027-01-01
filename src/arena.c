#include "arena.h"

#define ALL_COLS ((1uL << TUNNEL_COLS) - 1)
/* First and last open column of the corridor a sector starts with */
#define EXIT_LEFT 5
#define EXIT_RIGHT 14

/*
 * Width of the walls in tiles beside the rock column at the edge; both lengths
 * divide ARENA_PERIOD. Neighbouring rows differ by one at most, and a wall which
 * turns back stays for two rows first: a single row would show as a square stub
 * or notch.
 */
static const uint8_t s_pLeft[38] = {
	0, 0, 1, 1, 2, 2, 1, 0, 0, 0, 1, 1, 2, 2, 1, 1, 0, 0, 0,
	0, 1, 2, 2, 2, 1, 0, 0, 1, 1, 0, 0, 0, 1, 2, 2, 1, 1, 0,
};
static const uint8_t s_pRight[20] = {
	1, 2, 2, 1, 0, 0, 0, 1, 1, 0, 0, 1, 2, 2, 1, 1, 0, 0, 0, 0,
};

static uint32_t openBetween(uint8_t ubLeft, uint8_t ubRight) {
	return ALL_COLS & ~(((2uL << ubRight) - 1) & ~((1uL << ubLeft) - 1));
}

static void openEnds(uint32_t ulRock, uint8_t *pLeft, uint8_t *pRight) {
	uint8_t ubLeft = 1, ubRight = TUNNEL_COLS - 2;
	while(ubLeft < TUNNEL_COLS - 2 && (ulRock & (1uL << ubLeft))) {
		++ubLeft;
	}
	while(ubRight > 1 && (ulRock & (1uL << ubRight))) {
		--ubRight;
	}
	*pLeft = ubLeft;
	*pRight = ubRight;
}

uint32_t arenaCavernRow(uint16_t uwRow) {
	uint16_t uwPart = uwRow % ARENA_PERIOD;
	return openBetween(
		1 + s_pLeft[uwPart % sizeof(s_pLeft)],
		TUNNEL_COLS - 2 - s_pRight[uwPart % sizeof(s_pRight)]
	);
}

/*
 * The next row's end of the open part: a tile nearer to ubGoal, but it does not
 * turn back right after a step, from ubBelow to ubPrevious.
 */
static uint8_t stepEnd(uint8_t ubBelow, uint8_t ubPrevious, uint8_t ubGoal) {
	int8_t bStep = ubGoal > ubPrevious ? 1 : (ubGoal < ubPrevious ? -1 : 0);
	if((ubPrevious - ubBelow) * bStep < 0) {
		bStep = 0;
	}
	return ubPrevious + bStep;
}

uint32_t arenaWidenRow(uint32_t ulBelow, uint32_t ulPrevious, uint16_t uwRow) {
	uint8_t ubLeft, ubRight, ubBelowLeft, ubBelowRight, ubGoalLeft, ubGoalRight;
	openEnds(ulBelow, &ubBelowLeft, &ubBelowRight);
	openEnds(ulPrevious, &ubLeft, &ubRight);
	openEnds(arenaCavernRow(uwRow), &ubGoalLeft, &ubGoalRight);
	/*
	 * An island which the end of the sector has cut: a row which has only just
	 * begun is made twice, then it ends with its narrow tip
	 */
	uint32_t ulInner = ulPrevious & ~openBetween(ubLeft, ubRight);
	uint32_t ulIsland = (ulInner & ~ulBelow) ?
		ulInner : (ulInner & (ulInner << 1) & (ulInner >> 1));
	return ulIsland | openBetween(
		stepEnd(ubBelowLeft, ubLeft, ubGoalLeft),
		stepEnd(ubBelowRight, ubRight, ubGoalRight)
	);
}

uint32_t arenaNarrowRow(uint32_t ulBelow, uint32_t ulPrevious, uint16_t uwIndex) {
	if(uwIndex % 3) {
		return ulPrevious;
	}
	uint8_t ubLeft, ubRight, ubBelowLeft, ubBelowRight;
	openEnds(ulBelow, &ubBelowLeft, &ubBelowRight);
	openEnds(ulPrevious, &ubLeft, &ubRight);
	return openBetween(
		stepEnd(ubBelowLeft, ubLeft, ubLeft < EXIT_LEFT ? EXIT_LEFT : ubLeft),
		stepEnd(ubBelowRight, ubRight, ubRight > EXIT_RIGHT ? EXIT_RIGHT : ubRight)
	);
}

uint32_t arenaFlightRow(
	tTunnel *pTunnel, uint16_t uwRow, uint32_t ulBelow, uint32_t ulPrevious,
	int8_t *pCellCol
) {
	/* The tunnel of the sector and one row more, which the one below is shaped by */
	if(uwRow <= SECTOR_ROWS) {
		uint32_t ulRock = tunnelNextRow(pTunnel, pCellCol);
		if(uwRow == SECTOR_ROWS) {
			*pCellCol = -1;
		}
		return ulRock;
	}
	*pCellCol = -1;
	uint16_t uwY = MAP_ROWS - 1 - uwRow;
	if(uwRow < SECTOR_ROWS + ARENA_WIDEN_ROWS) {
		return arenaWidenRow(ulBelow, ulPrevious, uwY);
	}
	return arenaCavernRow(uwY);
}

uint16_t arenaCloseRows(uint32_t *pRock, uint16_t uwCameraRow) {
	uint16_t uwFirst = uwCameraRow - ARENA_EXIT_GAP;
	for(uint16_t i = 0; i < ARENA_EXIT_ROWS; ++i) {
		uint16_t y = uwFirst - i;
		pRock[y] = i < ARENA_EXIT_NARROW ?
			arenaNarrowRow(pRock[y + 2], pRock[y + 1], i) : pRock[y + 1];
	}
	return uwFirst - (ARENA_EXIT_ROWS - 1);
}

uint16_t arenaTextureRow(uint16_t uwRow) {
	/* The same every period, and in step with the true flight row modulo it */
	return MAP_ROWS - 1 - uwRow % ARENA_PERIOD;
}

int32_t arenaLoop(int32_t lCameraY) {
	if(lCameraY >= ARENA_LOOP_ROW * TUNNEL_TILE_SIZE) {
		return 0;
	}
	return (int32_t)ARENA_PERIOD * TUNNEL_TILE_SIZE;
}

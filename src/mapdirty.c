#include "mapdirty.h"
#include "gate.h"
#include "turret.h"

#define BOTH_BUFFERS 3
/* Every tile which can change, so the list cannot overflow */
#define DIRTY_MAX (GATE_COUNT * GATE_ROWS * GATE_WIDTH_MAX + TURRET_MAX * TURRET_TILES)

typedef struct tDirty {
	uint16_t uwRow;
	uint8_t ubCol;
	uint8_t ubBuffers; /* a bit for each buffer still to be drawn, 0: done */
} tDirty;

static tDirty s_pDirty[DIRTY_MAX];
/* Entries in use, those done among them included until none is left */
static uint8_t s_ubCount;

void mapDirtyPaint(uint16_t **ppTiles, uint8_t ubCol, uint16_t uwRow, uint16_t uwPicture) {
	if(ppTiles[ubCol][uwRow] == uwPicture) {
		return;
	}
	ppTiles[ubCol][uwRow] = uwPicture;
	uint8_t ubPlace = s_ubCount;
	for(uint8_t i = 0; i < s_ubCount; ++i) {
		if(s_pDirty[i].uwRow == uwRow && s_pDirty[i].ubCol == ubCol) {
			s_pDirty[i].ubBuffers = BOTH_BUFFERS;
			return;
		}
		if(!s_pDirty[i].ubBuffers && ubPlace == s_ubCount) {
			ubPlace = i;
		}
	}
	s_pDirty[ubPlace] = (tDirty){uwRow, ubCol, BOTH_BUFFERS};
	s_ubCount += ubPlace == s_ubCount;
}

uint8_t mapDirtyNext(
	uint8_t ubBuffer, uint16_t uwTop, uint16_t uwBottom, uint8_t *pCol, uint16_t *pRow
) {
	uint8_t ubBit = 1 << ubBuffer;
	uint8_t isLeft = 0;
	for(uint8_t i = 0; i < s_ubCount; ++i) {
		tDirty *pDirty = &s_pDirty[i];
		if(!pDirty->ubBuffers) {
			continue;
		}
		if(pDirty->uwRow < uwTop || pDirty->uwRow > uwBottom) {
			pDirty->ubBuffers = 0;
		}
		else if(pDirty->ubBuffers & ubBit) {
			pDirty->ubBuffers &= ~ubBit;
			*pCol = pDirty->ubCol;
			*pRow = pDirty->uwRow;
			return 1;
		}
		/* Still to be drawn into the other buffer */
		isLeft |= pDirty->ubBuffers;
	}
	/* Most frames have nothing to draw: no list to look through then */
	if(!isLeft) {
		s_ubCount = 0;
	}
	return 0;
}

void mapDirtyDrawn(void) {
	s_ubCount = 0;
}

uint8_t mapDirtyIsAny(void) {
	for(uint8_t i = 0; i < s_ubCount; ++i) {
		if(s_pDirty[i].ubBuffers) {
			return 1;
		}
	}
	return 0;
}

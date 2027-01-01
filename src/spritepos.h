/*
 * Moves a 32 px wide AGA sprite by writing its control words. ACE's
 * spriteProcess() does the same with a byte loop, which costs several raster
 * lines a frame with half a dozen moving sprites.
 */
#ifndef SPRITEPOS_H
#define SPRITEPOS_H

#include <ace/utils/extview.h>

/* wX and wY as in tSprite, uwHeight is that of the picture */
static inline void spritePosition(
	const tView *pView, tBitMap *pBitmap, WORD wX, WORD wY, UWORD uwHeight
) {
	UWORD uwVStart = pView->ubPosY + wY;
	UWORD uwVStop = uwVStart + uwHeight;
	UWORD uwHStart = pView->ubPosX - 1 + wX;
	UWORD *pControl = (UWORD *)pBitmap->Planes[0];
	/* The first word of each half of the 64-bit slot */
	pControl[0] = (UWORD)((uwVStart << 8) | (uwHStart >> 1));
	pControl[2] = (UWORD)(
		(uwVStop << 8) | (BTST(uwVStart, 8) << 2) | (BTST(uwVStop, 8) << 1) |
		BTST(uwHStart, 0)
	);
}

#endif

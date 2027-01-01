#include "picture.h"
#include "data.h"
#include <ace/managers/blit.h>
#include <ace/managers/copper.h>
#include <ace/managers/memory.h>
#include <ace/managers/system.h>
#include <ace/utils/bitmap.h>
#include <ace/utils/custom.h>
#include <ace/utils/palette.h>

#define PICTURE_BPP 8
/* 64-bit bitplane fetch */
#define PICTURE_FMODE 3
/* BPLCON0: composite colour, 8 bitplanes (BPU3) */
#define BPLCON0_PICTURE (BV(9) | BV(4))
/* BPLCON2: the reset value of viewLoad() */
#define BPLCON2_PICTURE (BV(5) | BV(2))

static void drawPatch(tPicture *pPicture, UBYTE isShown) {
	const tPictureDef *pDef = pPicture->pDef;
	blitCopyAligned(
		pPicture->pBlink, 0, isShown ? pDef->uwBlinkHeight : 0,
		pPicture->pBuffer->pBack, pDef->uwBlinkX, pDef->uwBlinkY,
		pDef->uwBlinkWidth, pDef->uwBlinkHeight
	);
}

tPicture *pictureCreate(const tPictureDef *pDef) {
	tPicture *pPicture = memAllocFastClear(sizeof(tPicture));
	pPicture->pDef = pDef;
	pPicture->pView = viewCreate(0,
		TAG_VIEW_GLOBAL_PALETTE, 1,
		TAG_VIEW_USES_AGA, 1,
		TAG_END
	);
	pPicture->pVPort = vPortCreate(0,
		TAG_VPORT_VIEW, pPicture->pView,
		TAG_VPORT_BPP, PICTURE_BPP,
		TAG_VPORT_USES_AGA, 1,
		TAG_VPORT_FMODE, PICTURE_FMODE,
		TAG_END
	);
	pPicture->pBuffer = simpleBufferCreate(0,
		TAG_SIMPLEBUFFER_VPORT, pPicture->pVPort,
		TAG_SIMPLEBUFFER_BITMAP_FLAGS, BMF_CLEAR | BMF_INTERLEAVED,
		TAG_SIMPLEBUFFER_USE_X_SCROLLING, 0,
		TAG_SIMPLEBUFFER_IS_DBLBUF, 0,
		TAG_END
	);
	/*
	 * The copper list of the view shown before may run once more after
	 * viewLoad() has set these, so this one sets them again every frame.
	 */
	tCopList *pCopList = pPicture->pView->pCopList;
	tCopBlock *pBlock = copBlockCreate(pCopList, 3, 0, 0);
	copMove(pCopList, pBlock, &g_pCustom->bplcon0, BPLCON0_PICTURE);
	copMove(pCopList, pBlock, &g_pCustom->bplcon2, BPLCON2_PICTURE);
	copMove(pCopList, pBlock, &g_pCustom->bplcon4, BPLCON4_AGA_RESET);
	bitmapLoadFromFd(
		pPicture->pBuffer->pBack, dataOpen(pDef->szBitmap), 0, 0
	);
	pPicture->pBlink = bitmapCreateFromFd(dataOpen(pDef->szBlink), 0);
	/* viewLoad() loads them into the colour registers */
	paletteLoadFromFd(
		dataOpen(pDef->szPalette), pPicture->pVPort->pPalette, 1 << PICTURE_BPP
	);
	return pPicture;
}

void pictureDestroy(tPicture *pPicture) {
	viewDestroy(pPicture->pView);
	bitmapDestroy(pPicture->pBlink);
	memFree(pPicture, sizeof(tPicture));
}

static void load(tPicture *pPicture) {
	/* Its copper list sets no sprite pointers */
	systemSetDmaBit(DMAB_SPRITE, 0);
	/* Nothing of the old view with the new palette; viewLoad() restores it */
	systemSetDmaBit(DMAB_RASTER, 0);
	viewLoad(pPicture->pView);
}

void pictureShow(tPicture *pPicture) {
	pPicture->ubFrame = 0;
	pPicture->isBlinking = 1;
	drawPatch(pPicture, 1);
	load(pPicture);
}

void pictureShowStill(tPicture *pPicture) {
	load(pPicture);
}

void pictureProcess(tPicture *pPicture) {
	vPortWaitForEnd(pPicture->pVPort);
	copProcessBlocks();
	if(pPicture->isBlinking && ++pPicture->ubFrame % PICTURE_BLINK_FRAMES == 0) {
		if(pPicture->ubFrame == 2 * PICTURE_BLINK_FRAMES) {
			pPicture->ubFrame = 0;
		}
		drawPatch(pPicture, pPicture->ubFrame == 0);
	}
}

void pictureHideBlink(tPicture *pPicture) {
	pPicture->isBlinking = 0;
	drawPatch(pPicture, 0);
}

void pictureShowBlink(tPicture *pPicture) {
	pPicture->isBlinking = 1;
	pPicture->ubFrame = 0;
	drawPatch(pPicture, 1);
}

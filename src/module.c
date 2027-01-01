#include "module.h"
#include <stdio.h>
#include <ace/managers/sprite.h>
#include <ace/managers/system.h>
#include <ace/utils/bitmap.h>
#include "config.h"
#include "data.h"
#include "spritepos.h"

#define PARTS 2 /* low and high bits of the attached pair */

static const tView *s_pView;
static tBitMap *s_pBitmaps[MODULE_FRAME_COUNT][PARTS];
static tSprite *s_pSprites[PARTS];
static tModuleFrame s_pShownFrame;
static UBYTE s_isShown;

void moduleCreate(const tView *pView) {
	static const char *pHalves[] = {"lo", "hi"};
	char szPath[32];
	s_pView = pView;

	for(UBYTE ubFrame = 0; ubFrame < MODULE_FRAME_COUNT; ++ubFrame) {
		for(UBYTE i = 0; i < PARTS; ++i) {
			sprintf(szPath, "data/module%hu_%s.bm", (UWORD)ubFrame, pHalves[i]);
			s_pBitmaps[ubFrame][i] = bitmapCreateFromFd(dataOpen(szPath), 0);
		}
	}

	spriteManagerCreate(pView, 0, 0);
	for(UBYTE i = 0; i < PARTS; ++i) {
		s_pSprites[i] = spriteAdd(i, s_pBitmaps[MODULE_FRAME_IDLE][i]);
		if(i & 1) {
			spriteSetAttached(s_pSprites[i], 1);
		}
	}
	s_pShownFrame = MODULE_FRAME_IDLE;
	s_isShown = 1;
}

void moduleDestroy(void) {
	systemSetDmaBit(DMAB_SPRITE, 0);
	spriteManagerDestroy();
	for(UBYTE ubFrame = 0; ubFrame < MODULE_FRAME_COUNT; ++ubFrame) {
		for(UBYTE i = 0; i < PARTS; ++i) {
			bitmapDestroy(s_pBitmaps[ubFrame][i]);
		}
	}
}

void moduleMove(WORD wX, WORD wY) {
	for(UBYTE i = 0; i < PARTS; ++i) {
		tSprite *pSprite = s_pSprites[i];
		/* The position is kept for when moduleSetFrame() changes the bitmap */
		pSprite->wX = wX;
		pSprite->wY = wY;
		tBitMap *pBitmap = s_pBitmaps[s_pShownFrame][i];
		spritePosition(s_pView, pBitmap, wX, wY, MODULE_PICTURE_HEIGHT);
		if(i & 1) {
			((UWORD *)pBitmap->Planes[0])[2] |= BV(7); /* attached */
		}
	}
}

void moduleSetFrame(tModuleFrame eFrame, UBYTE isVisible) {
	for(UBYTE i = 0; i < PARTS; ++i) {
		tSprite *pSprite = s_pSprites[i];
		if(eFrame != s_pShownFrame) {
			spriteSetBitmap(pSprite, s_pBitmaps[eFrame][i]);
			spriteRequestMetadataUpdate(pSprite);
			/* The new bitmap needs its header before it is published */
			spriteProcess(pSprite);
		}
		if(isVisible != s_isShown) {
			spriteSetEnabled(pSprite, isVisible);
		}
		spriteProcessChannel(i);
	}
	s_pShownFrame = eFrame;
	s_isShown = isVisible;
}

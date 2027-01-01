#include "storygfx.h"
#include <string.h>
#include <ace/managers/blit.h>
#include <ace/managers/copper.h>
#include <ace/managers/memory.h>
#include <ace/managers/system.h>
#include <ace/managers/viewport/simplebuffer.h>
#include <ace/utils/bitmap.h>
#include <ace/utils/custom.h>
#include <ace/utils/extview.h>
#include <ace/utils/file.h>
#include <ace/utils/palette.h>
#include "data.h"
#include "display.h"
#include "story.h"
#include "textgfx.h"
#include "unpack.h"

#define STORY_BPP 5
#define STORY_COLORS (1 << STORY_BPP)
/* 64-bit bitplane fetch */
#define STORY_FMODE 3
/* BPLCON0: composite colour, 5 bitplanes */
#define BPLCON0_STORY (BV(14) | BV(12) | BV(9))
/* BPLCON2: the reset value of viewLoad() */
#define BPLCON2_STORY (BV(5) | BV(2))

#define PICTURE_Y 24
#define PICTURE_WIDTH 320
#define PICTURE_HEIGHT 144
#define TEXT_Y 196
#define TEXT_LINE 14

static tView *s_pView;
static tVPort *s_pVPort;
static tSimpleBufferManager *s_pBuffer;
/* The pictures, packed as in the files: unpacked only when drawn */
static UBYTE *s_pPictures[STORY_SCREENS];
static ULONG s_pPictureSizes[STORY_SCREENS];
static ULONG s_pPalettes[STORY_SCREENS][STORY_COLORS];
static UBYTE s_pTextColors[STORY_SCREENS];
static UBYTE s_ubDrawn;

static UBYTE brightest(const ULONG *pPalette) {
	UBYTE ubBest = 0;
	UWORD uwBest = 0;
	for(UBYTE i = 0; i < STORY_COLORS; ++i) {
		UWORD uwLight = 3 * (UBYTE)(pPalette[i] >> 16) +
			6 * (UBYTE)(pPalette[i] >> 8) + (UBYTE)pPalette[i];
		if(uwLight > uwBest) {
			uwBest = uwLight;
			ubBest = i;
		}
	}
	return ubBest;
}

static void draw(UBYTE ubScreen) {
	if(ubScreen == s_ubDrawn) {
		return;
	}
	tBitMap *pBack = s_pBuffer->pBack;
	/*
	 * Straight into the view's bitmap: interleaved and as wide as the picture,
	 * so the picture's rows follow one another there as in the file
	 */
	if(s_pPictures[ubScreen]) {
		blitWait();
		unpack(
			s_pPictures[ubScreen], pBack->Planes[0] + PICTURE_Y * pBack->BytesPerRow,
			PICTURE_HEIGHT * pBack->BytesPerRow
		);
	}
	blitRect(pBack, 0, TEXT_Y - 1, PICTURE_WIDTH, STORY_LINES * TEXT_LINE, 0);
	blitWait();
	for(UBYTE i = 0; i < STORY_LINES; ++i) {
		const char *szLine = storyLine(ubScreen, i);
		UWORD uwX = (PICTURE_WIDTH / TEXT_CHAR_WIDTH - strlen(szLine)) / 2;
		textDraw(
			pBack, uwX * TEXT_CHAR_WIDTH, TEXT_Y + i * TEXT_LINE, szLine,
			s_pTextColors[ubScreen], 0
		);
	}
	s_ubDrawn = ubScreen;
}

void storyGfxCreate(void) {
	s_pView = viewCreate(0,
		TAG_VIEW_GLOBAL_PALETTE, 1,
		TAG_VIEW_USES_AGA, 1,
		TAG_END
	);
	s_pVPort = vPortCreate(0,
		TAG_VPORT_VIEW, s_pView,
		TAG_VPORT_BPP, STORY_BPP,
		TAG_VPORT_USES_AGA, 1,
		TAG_VPORT_FMODE, STORY_FMODE,
		TAG_END
	);
	s_pBuffer = simpleBufferCreate(0,
		TAG_SIMPLEBUFFER_VPORT, s_pVPort,
		TAG_SIMPLEBUFFER_BITMAP_FLAGS, BMF_CLEAR | BMF_INTERLEAVED,
		TAG_SIMPLEBUFFER_USE_X_SCROLLING, 0,
		TAG_SIMPLEBUFFER_IS_DBLBUF, 0,
		TAG_END
	);
	/* As in picture.c: set again every frame */
	tCopList *pCopList = s_pView->pCopList;
	tCopBlock *pBlock = copBlockCreate(pCopList, 3, 0, 0);
	copMove(pCopList, pBlock, &g_pCustom->bplcon0, BPLCON0_STORY);
	copMove(pCopList, pBlock, &g_pCustom->bplcon2, BPLCON2_STORY);
	copMove(pCopList, pBlock, &g_pCustom->bplcon4, BPLCON4_AGA_RESET);

	char szPath[] = "data/story1.pk";
	char szPalette[] = "data/story1.plt";
	for(UBYTE i = 0; i < STORY_SCREENS; ++i) {
		szPath[10] = szPalette[10] = '1' + i;
		tFile *pFile = dataOpen(szPath);
		s_pPictureSizes[i] = fileGetSize(pFile);
		s_pPictures[i] = memAllocFast(s_pPictureSizes[i]);
		fileReadBytes(pFile, s_pPictures[i], s_pPictureSizes[i]);
		fileClose(pFile);
		paletteLoadFromFd(
			dataOpen(szPalette), (UWORD *)s_pPalettes[i], STORY_COLORS
		);
		s_pTextColors[i] = brightest(s_pPalettes[i]);
	}
	s_ubDrawn = STORY_SCREENS;
}

static void freePictures(void) {
	for(UBYTE i = 0; i < STORY_SCREENS; ++i) {
		if(s_pPictures[i]) {
			memFree(s_pPictures[i], s_pPictureSizes[i]);
			s_pPictures[i] = 0;
		}
	}
}

void storyGfxDestroy(void) {
	freePictures();
	viewDestroy(s_pView);
}

void storyGfxShow(UBYTE ubScreen) {
	/* Its copper list sets no sprite pointers */
	systemSetDmaBit(DMAB_SPRITE, 0);
	/* Black while drawn and recoloured; viewLoad() switches the planes on */
	systemSetDmaBit(DMAB_RASTER, 0);
	draw(ubScreen);
	memcpy(s_pVPort->pPalette, s_pPalettes[ubScreen], sizeof(s_pPalettes[0]));
	viewLoad(s_pView);
}

void storyGfxPrepare(void) {
	/* The first picture now: unpacking it takes a while */
	draw(0);
	displayPrepare(s_pView);
}

void storyGfxProcess(void) {
	vPortWaitForEnd(s_pVPort);
	copProcessBlocks();
}

void storyGfxRelease(void) {
	draw(STORY_AFTER_BOSS);
	freePictures();
}

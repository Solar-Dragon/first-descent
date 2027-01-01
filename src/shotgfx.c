#include "shotgfx.h"
#include <string.h>
#include <ace/managers/sprite.h>
#include <ace/utils/bitmap.h>
#include "config.h"
#include "shot.h"
#include "spritepos.h"

/* A sprite line is two bit planes of 32 pixels */
#define LINE_BYTES 8
#define SPARK_SIZE 8
/* Shot and spark pictures are 8 px wide, centred on the shot */
#define PICTURE_SHIFT ((8 - SHOT_WIDTH) / 2)

/*
 * Rows of the pictures, two bits of each 16-bit word per pixel plane. Sprite
 * colour 1 is pale cyan and 2 is white, see design/mech/mech.gpl. Colour 3
 * differs between the channel pairs and is not used.
 */
typedef struct tRow {
	UBYTE ubPlane0, ubPlane1; /* leftmost pixel in bit 7 */
} tRow;

static const tRow s_pShotRows[SHOT_LEVELS][SHOT_LENGTH] = {
	{ /* a thin bolt */
		{0x00, 0x18}, {0x00, 0x18}, {0x24, 0x18}, {0x24, 0x18}, {0x24, 0x18},
		{0x24, 0x18}, {0x24, 0x18}, {0x3C, 0x00}, {0x18, 0x00}, {0x18, 0x00},
	},
	{ /* a fat white one */
		{0x00, 0x18}, {0x00, 0x3C}, {0x42, 0x3C}, {0x42, 0x3C}, {0x42, 0x3C},
		{0x42, 0x3C}, {0x42, 0x3C}, {0x66, 0x18}, {0x3C, 0x00}, {0x18, 0x00},
	},
	{ /* a barbed spear */
		{0x00, 0x18}, {0x00, 0x3C}, {0x00, 0x7E}, {0x00, 0xDB}, {0x00, 0x99},
		{0x24, 0x18}, {0x66, 0x18}, {0xC3, 0x18}, {0x81, 0x18}, {0x00, 0x18},
	},
};

static const tRow s_pSparkRows[SPARK_SIZE] = {
	{0x81, 0x00}, {0x42, 0x00}, {0x00, 0x24}, {0x00, 0x18},
	{0x00, 0x18}, {0x00, 0x24}, {0x42, 0x00}, {0x81, 0x00},
};

/* What a sprite's bitmap contains, to redraw it only when this changes */
typedef struct tPicture {
	UBYTE ubLevel;
	UBYTE pStates[SHOT_SIDES];
	WORD pRows[SHOT_SIDES]; /* first row of each element within the sprite */
} tPicture;

static const tView *s_pView;
static tBitMap *s_pBitmaps[SHOT_PAIRS];
static tPicture s_pDrawn[SHOT_PAIRS];

void shotGfxCreate(const tView *pView) {
	s_pView = pView;
	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		/* One line before and after the picture for the control words */
		s_pBitmaps[i] = bitmapCreate(
			32, SHOT_SPRITE_HEIGHT + 2, 2, BMF_CLEAR | BMF_INTERLEAVED
		);
		spriteAdd(SHOT_SPRITE_CHANNEL + i, s_pBitmaps[i]);
	}
	memset(s_pDrawn, 0, sizeof(s_pDrawn));
}

void shotGfxDestroy(void) {
	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		bitmapDestroy(s_pBitmaps[i]);
	}
}

/*
 * Draws or erases one shot or spark. Only its own rows are touched: clearing
 * the whole bitmap costs too much.
 */
static void drawElement(
	ULONG *pData, UBYTE ubSide, UBYTE ubState, UBYTE ubLevel, WORD wRow,
	UBYTE isErase
) {
	const tRow *pRows = s_pShotRows[ubLevel];
	UBYTE ubHeight = SHOT_LENGTH;
	UBYTE ubX = shotGetOffsetX(ubSide) - PICTURE_SHIFT;
	if(ubState == SHOT_SPARK) {
		pRows = s_pSparkRows;
		ubHeight = SPARK_SIZE;
	}

	for(UBYTE y = 0; y < ubHeight; ++y, ++wRow) {
		if(wRow < 0 || wRow >= SHOT_SPRITE_HEIGHT) {
			continue;
		}
		ULONG *pLine = &pData[wRow * (LINE_BYTES / 4)];
		ULONG ulPlane0 = ((ULONG)pRows[y].ubPlane0 << 24) >> ubX;
		ULONG ulPlane1 = ((ULONG)pRows[y].ubPlane1 << 24) >> ubX;
		/* The two sides never share a pixel, so erasing one keeps the other */
		if(isErase) {
			pLine[0] &= ~ulPlane0;
			pLine[1] &= ~ulPlane1;
		}
		else {
			pLine[0] |= ulPlane0;
			pLine[1] |= ulPlane1;
		}
	}
}

static void updatePicture(UBYTE ubPair, const tPicture *pPicture) {
	tPicture *pDrawn = &s_pDrawn[ubPair];
	/* The first line holds the control words */
	ULONG *pData = (ULONG *)(s_pBitmaps[ubPair]->Planes[0] + LINE_BYTES);
	for(UBYTE i = 0; i < SHOT_SIDES; ++i) {
		if(
			pPicture->ubLevel == pDrawn->ubLevel &&
			pPicture->pStates[i] == pDrawn->pStates[i] &&
			pPicture->pRows[i] == pDrawn->pRows[i]
		) {
			continue;
		}
		if(pDrawn->pStates[i] != SHOT_NONE) {
			drawElement(
				pData, i, pDrawn->pStates[i], pDrawn->ubLevel, pDrawn->pRows[i], 1
			);
		}
		if(pPicture->pStates[i] != SHOT_NONE) {
			drawElement(
				pData, i, pPicture->pStates[i], pPicture->ubLevel, pPicture->pRows[i], 0
			);
		}
		pDrawn->pStates[i] = pPicture->pStates[i];
		pDrawn->pRows[i] = pPicture->pRows[i];
	}
	/* Both sides have been redrawn if it differs */
	pDrawn->ubLevel = pPicture->ubLevel;
}

/* Screen row of an element within the playfield, negative above it */
static WORD getTop(const tShot *pShot, UWORD uwCameraY) {
	WORD wTop = (WORD)(pShot->lY - uwCameraY);
	return pShot->eState == SHOT_SPARK ? wTop - SPARK_SIZE / 2 : wTop;
}

static void showPair(UBYTE ubPair, UWORD uwCameraY, WORD wMinTop) {
	const tShotPair *pPair = shotsGetPair(ubPair);
	tPicture sPicture = {
		.ubLevel = pPair->ubLevel, .pStates = {SHOT_NONE, SHOT_NONE}
	};
	WORD pTops[SHOT_SIDES] = {PLAY_HEIGHT, PLAY_HEIGHT};

	for(UBYTE i = 0; i < SHOT_SIDES; ++i) {
		if(pPair->pSides[i].eState != SHOT_NONE) {
			sPicture.pStates[i] = pPair->pSides[i].eState;
			pTops[i] = getTop(&pPair->pSides[i], uwCameraY);
		}
	}

	/*
	 * The sprite never starts above the playfield, the HUD stays clean; nor so
	 * low that it would run past the last raster line of the frame. A shot just
	 * fired and its sparks begin above MODULE_SCREEN_Y, the lowest start.
	 */
	WORD wTop = MIN(pTops[0], pTops[1]);
	wTop = MAX(MIN(wTop, MODULE_SCREEN_Y), wMinTop);
	for(UBYTE i = 0; i < SHOT_SIDES; ++i) {
		if(sPicture.pStates[i] != SHOT_NONE) {
			sPicture.pRows[i] = pTops[i] - wTop;
		}
	}
	updatePicture(ubPair, &sPicture);

	/* An unused sprite stays enabled with an empty picture */
	spritePosition(
		s_pView, s_pBitmaps[ubPair], pPair->wX, HUD_HEIGHT + wTop, SHOT_SPRITE_HEIGHT
	);
}

static UBYTE isBlank(UBYTE ubPair) {
	const tShotPair *pPair = shotsGetPair(ubPair);
	return (
		pPair->pSides[0].eState == SHOT_NONE && pPair->pSides[1].eState == SHOT_NONE &&
		s_pDrawn[ubPair].pStates[0] == SHOT_NONE &&
		s_pDrawn[ubPair].pStates[1] == SHOT_NONE
	);
}

void shotGfxShow(UWORD uwCameraY, UWORD uwTop) {
	for(UBYTE ubPair = 0; ubPair < SHOT_PAIRS; ++ubPair) {
		/* Publishes the sprite pointer set by spriteAdd(), then does nothing */
		spriteProcessChannel(SHOT_SPRITE_CHANNEL + ubPair);
		if(!isBlank(ubPair)) {
			showPair(ubPair, uwCameraY, uwTop);
		}
	}
}

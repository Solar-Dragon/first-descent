#include "gameover.h"
#include "display.h"
#include <ace/managers/blit.h>
#include <ace/utils/bitmap.h>
#include "config.h"
#include "hiscore.h"
#include "picture.h"
#include "textgfx.h"

/*
 * The two lines, as in design/gameover/b_3x.png: twelve cells of 8x9 pixels, a
 * label of six and a number. The colours are fixed entries of the picture's
 * palette.
 */
#define LINE_X 112
#define LINE_WIDTH 96
#define LINE_HEIGHT TEXT_HEIGHT
#define RESULT_Y 193
#define BEST_Y 206
#define AREA_HEIGHT (BEST_Y + LINE_HEIGHT - RESULT_Y)
#define LABEL_CHARS 6
#define COLOR_OUTLINE 1
#define COLOR_WHITE 9
#define COLOR_CYAN 10
#define COLOR_GOLD 11
#define COLOR_AMBER 12

static const tPictureDef s_sDef = {
	.szBitmap = "data/gameover.bm", .szPalette = "data/gameover.plt",
	.szBlink = "data/gameover_fire.bm",
	.uwBlinkX = 112, .uwBlinkY = 228, .uwBlinkWidth = 80, .uwBlinkHeight = 9
};

static tPicture *s_pPicture;
static tBitMap *s_pClean; /* the picture where the lines go */
static ULONG s_ulBest, s_ulResult;
static UBYTE s_isRecord;

static void printLine(
	UWORD uwY, const char *szLabel, ULONG ulValue,
	UBYTE ubLabelColor, UBYTE ubValueColor
) {
	tBitMap *pBitmap = s_pPicture->pBuffer->pBack;
	char szValue[LINE_WIDTH / 8 - LABEL_CHARS + 1];
	for(UBYTE i = sizeof(szValue) - 1; i--;) {
		szValue[i] = '0' + ulValue % 10;
		ulValue /= 10;
	}
	szValue[sizeof(szValue) - 1] = '\0';
	textDraw(pBitmap, LINE_X, uwY, szLabel, ubLabelColor, COLOR_OUTLINE);
	textDraw(
		pBitmap, LINE_X + LABEL_CHARS * 8, uwY, szValue, ubValueColor, COLOR_OUTLINE
	);
}

static void restoreLine(UWORD uwY) {
	blitCopyAligned(
		s_pClean, 0, uwY - RESULT_Y,
		s_pPicture->pBuffer->pBack, LINE_X, uwY, LINE_WIDTH, LINE_HEIGHT
	);
}

static void printBest(void) {
	printLine(BEST_Y, "BEST", s_ulBest, COLOR_AMBER, COLOR_GOLD);
}

void gameOverCreate(void) {
	s_pPicture = pictureCreate(&s_sDef);
	s_pClean = bitmapCreate(
		LINE_WIDTH, AREA_HEIGHT, s_pPicture->pBuffer->pBack->Depth, BMF_INTERLEAVED
	);
	blitCopyAligned(
		s_pPicture->pBuffer->pBack, LINE_X, RESULT_Y, s_pClean, 0, 0,
		LINE_WIDTH, AREA_HEIGHT
	);
}

void gameOverPrepare(void) {
	displayPrepare(s_pPicture->pView);
}

void gameOverDestroy(void) {
	pictureDestroy(s_pPicture);
	bitmapDestroy(s_pClean);
}

UBYTE gameOverShow(ULONG ulResult) {
	s_ulResult = ulResult;
	/* The table does not have this result yet */
	s_isRecord = ulResult > hiscoreBest(0);
	s_ulBest = hiscoreBest(ulResult);
	restoreLine(RESULT_Y);
	restoreLine(BEST_Y);
	printLine(RESULT_Y, RESULT_LABEL, s_ulResult, COLOR_CYAN, COLOR_WHITE);
	printBest();
	pictureShow(s_pPicture);
	return s_isRecord;
}

void gameOverProcess(void) {
	pictureProcess(s_pPicture);
	/* A new record blinks in step with PRESS FIRE */
	if(s_isRecord && !(s_pPicture->ubFrame % PICTURE_BLINK_FRAMES)) {
		if(s_pPicture->ubFrame) {
			restoreLine(BEST_Y);
		}
		else {
			printBest();
		}
	}
}

void gameOverHide(void) {
	pictureHideBlink(s_pPicture);
	if(s_isRecord) {
		printBest();
	}
}

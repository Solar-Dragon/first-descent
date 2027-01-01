#include "hud.h"
#include <ace/managers/blit.h>
#include <ace/managers/viewport/simplebuffer.h>
#include <ace/utils/bitmap.h>
#include "config.h"
#include "data.h"
#include "score.h"

/* Layout of data/hud.bm, see tools/gen_art.py */
#define SHEET_PANEL_Y 0
#define SHEET_DIGITS_Y 16
#define SHEET_LIFE_X 80 /* a spare life, a lost one 16 px further */
#define SHEET_LIFE_Y 16

#define SHEET_LEVEL_X 112 /* a reached level, an unreached one 16 px further */

#define BAR_X 54
#define BAR_Y 5
#define BAR_HEIGHT 6
/* A multiple of 8. The label left of it, from x 227, is in the panel. */
#define DIGITS_X 264
#define DIGITS_Y 4
#define LIFE_X 158
#define LIFE_Y 3
#define LIFE_PITCH 10
#define LIFE_WIDTH 9
#define LIFE_HEIGHT 10
#if LIVES > 4
#error "The HUD has room for four lives"
#endif
/* One mark per shot level. Right of x 224 is the score. */
#define LEVEL_X 199
#define LEVEL_Y 3
#define LEVEL_PITCH 8
#define LEVEL_WIDTH 7

static tSimpleBufferManager *s_pBuffer;
static tBitMap *s_pSheet;
static UWORD s_uwBarWidth;
static UBYTE s_isBarLow;
static ULONG s_ulScore;
static UBYTE s_ubLives, s_ubLevel;
static UBYTE s_pDigits[SCORE_DIGITS];

static void drawPanel(void) {
	blitCopyAligned(
		s_pSheet, 0, SHEET_PANEL_Y,
		s_pBuffer->pBack, 0, 0, 320, HUD_HEIGHT
	);
	/* Force everything to be drawn */
	s_uwBarWidth = 0;
	s_isBarLow = 0;
	s_ulScore = 0xFFFFFFFF;
	s_ubLives = 0xFF;
	s_ubLevel = 0xFF;
	for(UBYTE i = 0; i < SCORE_DIGITS; ++i) {
		s_pDigits[i] = 0xFF;
	}
	blitRect(s_pBuffer->pBack, BAR_X, BAR_Y, ENERGY_BAR_WIDTH, BAR_HEIGHT, COLOR_BAR_BG);
	/* The digits are drawn by the CPU */
	blitWait();
}

/*
 * A digit of the score: whole bytes, copied by the CPU, which is much cheaper
 * than setting up a blit
 */
static void drawDigit(UBYTE ubPlace, UBYTE ubDigit) {
	tBitMap *pDst = s_pBuffer->pBack;
	for(UBYTE p = 0; p < PLAYFIELD_BPP; ++p) {
		const UBYTE *pFrom = (const UBYTE *)s_pSheet->Planes[p] +
			SHEET_DIGITS_Y * s_pSheet->BytesPerRow + ubDigit;
		UBYTE *pTo = (UBYTE *)pDst->Planes[p] +
			DIGITS_Y * pDst->BytesPerRow + DIGITS_X / 8 + ubPlace;
		for(UBYTE y = 0; y < 8; ++y) {
			*pTo = *pFrom;
			pFrom += s_pSheet->BytesPerRow;
			pTo += pDst->BytesPerRow;
		}
	}
}

const tSimpleBufferManager *hudCreate(tVPort *pVPort) {
	s_pBuffer = simpleBufferCreate(0,
		TAG_SIMPLEBUFFER_VPORT, pVPort,
		TAG_SIMPLEBUFFER_BITMAP_FLAGS, BMF_CLEAR | BMF_INTERLEAVED,
		TAG_SIMPLEBUFFER_IS_DBLBUF, 0,
		TAG_END
	);
	s_pSheet = bitmapCreateFromFd(dataOpen("data/hud.bm"), 0);
	drawPanel();
	return s_pBuffer;
}

void hudDestroy(void) {
	bitmapDestroy(s_pSheet);
}

const tBitMap *hudGetSheet(void) {
	return s_pSheet;
}

void hudUpdate(UWORD uwEnergy, ULONG ulScore, UBYTE ubLives, UBYTE ubLevel) {
	UWORD uwWidth = (ULONG)uwEnergy * ENERGY_BAR_WIDTH / ENERGY_MAX;
	UBYTE isLow = uwEnergy < ENERGY_LOW;
	if(uwWidth != s_uwBarWidth || isLow != s_isBarLow) {
		UBYTE ubColor = isLow ? COLOR_BAR_LOW : COLOR_BAR_FILL;
		if(isLow != s_isBarLow) {
			if(uwWidth) {
				blitRect(s_pBuffer->pBack, BAR_X, BAR_Y, uwWidth, BAR_HEIGHT, ubColor);
			}
		}
		else if(uwWidth > s_uwBarWidth) {
			blitRect(s_pBuffer->pBack, BAR_X + s_uwBarWidth, BAR_Y, uwWidth - s_uwBarWidth, BAR_HEIGHT, ubColor);
		}
		if(uwWidth < ENERGY_BAR_WIDTH) {
			blitRect(s_pBuffer->pBack, BAR_X + uwWidth, BAR_Y, ENERGY_BAR_WIDTH - uwWidth, BAR_HEIGHT, COLOR_BAR_BG);
		}
		s_uwBarWidth = uwWidth;
		s_isBarLow = isLow;
	}

	if(ubLives != s_ubLives) {
		s_ubLives = ubLives;
		for(UBYTE i = 0; i < LIVES; ++i) {
			blitCopy(
				s_pSheet, SHEET_LIFE_X + (i < ubLives ? 0 : 16), SHEET_LIFE_Y,
				s_pBuffer->pBack, LIFE_X + i * LIFE_PITCH, LIFE_Y,
				LIFE_WIDTH, LIFE_HEIGHT, MINTERM_COOKIE
			);
		}
	}

	if(ubLevel != s_ubLevel) {
		s_ubLevel = ubLevel;
		for(UBYTE i = 0; i < SHOT_LEVELS; ++i) {
			blitCopy(
				s_pSheet, SHEET_LEVEL_X + (i <= ubLevel ? 0 : 16), SHEET_LIFE_Y,
				s_pBuffer->pBack, LEVEL_X + i * LEVEL_PITCH, LEVEL_Y,
				LEVEL_WIDTH, LIFE_HEIGHT, MINTERM_COOKIE
			);
		}
	}

	if(ulScore != s_ulScore) {
		s_ulScore = ulScore;
		UBYTE pDigits[SCORE_DIGITS];
		scoreDigits(ulScore, pDigits);
		for(UBYTE i = 0; i < SCORE_DIGITS; ++i) {
			UBYTE ubDigit = pDigits[i];
			if(ubDigit != s_pDigits[i]) {
				s_pDigits[i] = ubDigit;
				drawDigit(i, ubDigit);
			}
		}
	}
}

#include "amikagfx.h"
#include <string.h>
#include <ace/managers/blit.h>
#include "amika.h"
#include "config.h"
#include "layer.h"
#include "textgfx.h"

/* The layer's colours, see res/drones.gpl */
#define COLOR_NAME 14   /* cyan */
#define COLOR_TEXT 12
#define COLOR_URGENT 15 /* orange: low energy and a boss */
#define COLOR_OUTLINE 11

#define LINE_WIDTH 320
#define LINE_WORDS (LINE_WIDTH / 16)
#define NAME "AMIKA"
/* The name, a space and the text */
#define NAME_CHARS 6
/*
 * Of a new message's line in one frame, and none in the frame it changes in:
 * that is often a busy one, of the explosion it comments on
 */
#define WORDS_A_FRAME 6

_Static_assert(AMIKA_ROWS == TEXT_HEIGHT, "strip height");
_Static_assert(AMIKA_ROWS <= LAYER_PANEL_ROWS, "strip within the panel");
_Static_assert(
	(NAME_CHARS + AMIKA_TEXT_MAX) * TEXT_CHAR_WIDTH <= LINE_WIDTH, "text width"
);

/* One line for every message, one below another */
static tBitMap *s_pLines;
/*
 * What each buffer of the layer holds: the words of the message's line, of which
 * the first ubDone are there so far
 */
static struct {
	UBYTE isDrawn, ubMessage, ubWord, ubWords, ubDone;
} s_pShown[2];

/* Where a message's line is: centred, at a whole byte */
static UWORD getX(const char *szText) {
	UWORD uwWidth = (NAME_CHARS + strlen(szText)) * TEXT_CHAR_WIDTH;
	return ((LINE_WIDTH - uwWidth) / 2) & ~7;
}

void amikaGfxCreate(void) {
	s_pLines = bitmapCreate(
		LINE_WIDTH, amikaGetCount() * AMIKA_ROWS, PLAYFIELD_BPP,
		BMF_CLEAR | BMF_INTERLEAVED
	);
	for(UBYTE i = 0; i < amikaGetCount(); ++i) {
		const char *szText = amikaGetText(i);
		UWORD uwX = getX(szText), uwY = i * AMIKA_ROWS;
		textDraw(s_pLines, uwX, uwY, NAME, COLOR_NAME, COLOR_OUTLINE);
		textDraw(
			s_pLines, uwX + NAME_CHARS * TEXT_CHAR_WIDTH, uwY, szText,
			amikaGetOccasion(i) >= AMIKA_LOW ? COLOR_URGENT : COLOR_TEXT, COLOR_OUTLINE
		);
	}
	amikaGfxReset();
}

void amikaGfxDestroy(void) {
	bitmapDestroy(s_pLines);
}

void amikaGfxReset(void) {
	s_pShown[0].isDrawn = s_pShown[1].isDrawn = 0;
}

/* Words ubFirst and on of the message's line, or clears them with bMessage none */
static void copyWords(int8_t bMessage, UBYTE ubFirst, UBYTE ubWords) {
	layerPanelCopy(
		bMessage == AMIKA_NONE ? 0 :
			s_pLines->Planes[0] + (ULONG)bMessage * AMIKA_ROWS * s_pLines->BytesPerRow,
		LINE_WORDS, ubFirst, ubWords, AMIKA_ROWS, 0xFFFF, 0xFFFF
	);
}

/* The words drones have just been drawn over or cleared, run by run */
static void repair(int8_t bMessage, UBYTE ubFirst, UBYTE ubEnd) {
	ULONG ulWords = layerGetTouchedWords() >> ubFirst;
	for(UBYTE i = ubFirst; i < ubEnd && ulWords; ++i, ulWords >>= 1) {
		if(!(ulWords & 1)) {
			continue;
		}
		UBYTE ubStart = i;
		while(i + 1 < ubEnd && (ulWords & 2)) {
			++i;
			ulWords >>= 1;
		}
		copyWords(bMessage, ubStart, i + 1 - ubStart);
	}
}

/* Another message than the buffer's, or none: takes away what would be left */
static void change(UBYTE ubBuffer, int8_t bMessage, UBYTE isBarShown) {
	UBYTE ubWord = s_pShown[ubBuffer].ubWord;
	UBYTE ubEnd = ubWord + s_pShown[ubBuffer].ubWords;
	UBYTE ubNewWord = 0, ubNewEnd = 0;
	if(bMessage != AMIKA_NONE) {
		const char *szText = amikaGetText(bMessage);
		UWORD uwX = getX(szText);
		ubNewWord = uwX / 16;
		ubNewEnd = (uwX + (NAME_CHARS + strlen(szText)) * TEXT_CHAR_WIDTH + 15) / 16;
	}
	/* Beside the new one; the bar covers it all */
	if(s_pShown[ubBuffer].isDrawn && !isBarShown) {
		if(bMessage == AMIKA_NONE) {
			copyWords(AMIKA_NONE, ubWord, ubEnd - ubWord);
		}
		else {
			if(ubWord < ubNewWord) {
				copyWords(AMIKA_NONE, ubWord, ubNewWord - ubWord);
			}
			if(ubEnd > ubNewEnd) {
				copyWords(AMIKA_NONE, ubNewEnd, ubEnd - ubNewEnd);
			}
		}
	}
	s_pShown[ubBuffer].isDrawn = bMessage != AMIKA_NONE;
	s_pShown[ubBuffer].ubMessage = bMessage;
	s_pShown[ubBuffer].ubWord = ubNewWord;
	s_pShown[ubBuffer].ubWords = ubNewEnd - ubNewWord;
	s_pShown[ubBuffer].ubDone = 0;
}

void amikaGfxDraw(UBYTE isBarShown) {
	UBYTE ubBuffer = layerGetBack();
	int8_t bMessage = isBarShown ? AMIKA_NONE : amikaGet();
	if(
		s_pShown[ubBuffer].isDrawn ?
			s_pShown[ubBuffer].ubMessage != (UBYTE)bMessage : bMessage != AMIKA_NONE
	) {
		change(ubBuffer, bMessage, isBarShown);
		return;
	}
	if(!s_pShown[ubBuffer].isDrawn) {
		return;
	}
	UBYTE ubNext = s_pShown[ubBuffer].ubWord + s_pShown[ubBuffer].ubDone;
	repair(bMessage, s_pShown[ubBuffer].ubWord, ubNext);
	UBYTE ubWords = MIN(
		s_pShown[ubBuffer].ubWords - s_pShown[ubBuffer].ubDone, WORDS_A_FRAME
	);
	if(ubWords) {
		copyWords(bMessage, ubNext, ubWords);
		s_pShown[ubBuffer].ubDone += ubWords;
	}
}

#ifdef AUTOPILOT
UWORD amikaGfxGetRows(void) {
	return s_pShown[layerGetBack()].isDrawn ? AMIKA_ROWS : 0;
}
#endif

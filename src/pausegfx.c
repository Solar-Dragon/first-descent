#include "pausegfx.h"
#include <string.h>
#include <ace/managers/blit.h>
#include <ace/utils/bitmap.h>
#include "config.h"
#include "layer.h"
#include "textgfx.h"

/* The box, within the playfield; x and the width in whole words */
#define BOX_X 80
#define BOX_Y 84
#define BOX_WIDTH 160
#define BOX_HEIGHT 57
/* Rows of its lines */
#define TITLE_Y 8
#define CONTINUE_Y 26
#define QUIT_Y 40
#define LINE_CHARS 18 /* at most */
/* In the layer's buffer, whose margin is above the playfield */
#define BOX_ROW(uwY) (LAYER_DRONE_HEIGHT + BOX_Y + (uwY))

/* The layer's colours, see res/drones.gpl */
#define COLOR_TITLE 14 /* cyan */
#define COLOR_ITEM 8   /* dim */
#define COLOR_CHOSEN 10 /* yellow */
#define COLOR_BACK 11  /* black, not the transparent 0 */

static tBitMap *s_pUnder; /* what the box covers */
static tBitMap *s_pLine;  /* a line of text, to be centred to the pixel */

void pauseGfxCreate(void) {
	s_pUnder = bitmapCreate(BOX_WIDTH, BOX_HEIGHT, PLAYFIELD_BPP, BMF_INTERLEAVED);
	s_pLine = bitmapCreate(
		LINE_CHARS * TEXT_CHAR_WIDTH, TEXT_HEIGHT, PLAYFIELD_BPP, BMF_INTERLEAVED
	);
}

void pauseGfxDestroy(void) {
	bitmapDestroy(s_pUnder);
	bitmapDestroy(s_pLine);
}

static void print(UWORD uwY, const char *szText, UBYTE ubColor) {
	UWORD uwWidth = strlen(szText) * TEXT_CHAR_WIDTH;
	blitRect(s_pLine, 0, 0, LINE_CHARS * TEXT_CHAR_WIDTH, TEXT_HEIGHT, COLOR_BACK);
	textDraw(s_pLine, 0, 0, szText, ubColor, COLOR_BACK);
	blitCopy(
		s_pLine, 0, 0, layerGetShown(), (320 - uwWidth) / 2,
		BOX_ROW(uwY), uwWidth, TEXT_HEIGHT, MINTERM_COOKIE
	);
}

void pauseGfxSelect(UBYTE isQuitChosen) {
	print(
		CONTINUE_Y, isQuitChosen ? "  CONTINUE  " : "> CONTINUE <",
		isQuitChosen ? COLOR_ITEM : COLOR_CHOSEN
	);
	print(
		QUIT_Y, isQuitChosen ? "> QUIT TO TITLE <" : "  QUIT TO TITLE  ",
		isQuitChosen ? COLOR_CHOSEN : COLOR_ITEM
	);
}

void pauseGfxShow(UBYTE isQuitChosen) {
	tBitMap *pShown = layerGetShown();
	UWORD uwY = BOX_ROW(0);
	blitCopyAligned(pShown, BOX_X, uwY, s_pUnder, 0, 0, BOX_WIDTH, BOX_HEIGHT);
	blitRect(pShown, BOX_X, uwY, BOX_WIDTH, BOX_HEIGHT, COLOR_TITLE);
	blitRect(pShown, BOX_X + 1, uwY + 1, BOX_WIDTH - 2, BOX_HEIGHT - 2, COLOR_BACK);
	print(TITLE_Y, "PAUSED", COLOR_TITLE);
	pauseGfxSelect(isQuitChosen);
}

void pauseGfxHide(void) {
	blitCopyAligned(
		s_pUnder, 0, 0, layerGetShown(), BOX_X, BOX_ROW(0), BOX_WIDTH, BOX_HEIGHT
	);
	blitWait();
}

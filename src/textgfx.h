/*
 * The bold outlined characters of the Game Over screen and the tables: 8x9 pixel
 * cells which start at a whole byte, drawn by the CPU into interleaved bitmaps.
 */
#ifndef TEXTGFX_H
#define TEXTGFX_H

#include <ace/utils/bitmap.h>

#define TEXT_CHAR_WIDTH 8
#define TEXT_HEIGHT 9
/* Besides A-Z, 0-9, space and . - / , ' ! ? < >: arrows up and down */
#define TEXT_ARROW_UP "^"
#define TEXT_ARROW_DOWN "_"

/* uwX is a multiple of 8. Characters without a picture leave a gap. */
void textDraw(
	tBitMap *pBitmap, UWORD uwX, UWORD uwY, const char *szText,
	UBYTE ubColor, UBYTE ubOutlineColor
);

#endif

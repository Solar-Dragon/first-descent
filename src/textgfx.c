#include "textgfx.h"
#include <string.h>
#include <ace/managers/blit.h>

#define GLYPH_ROWS 7

/* Rows of 5 pixels */
static const char s_szGlyphs[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-/^_,'!?<>";
static const UBYTE s_pGlyphs[][GLYPH_ROWS] = {
	{14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},
	{14, 17, 1, 6, 8, 16, 31}, {30, 1, 1, 14, 1, 1, 30},
	{2, 6, 10, 18, 31, 2, 2}, {31, 16, 30, 1, 1, 17, 14},
	{6, 8, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
	{14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 2, 12},
	{14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30},
	{14, 17, 16, 16, 16, 17, 14}, {30, 17, 17, 17, 17, 17, 30},
	{31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
	{14, 17, 16, 19, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17},
	{14, 4, 4, 4, 4, 4, 14}, {7, 2, 2, 2, 2, 18, 12},
	{17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
	{17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 21, 19, 17, 17},
	{14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16},
	{14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
	{15, 16, 16, 14, 1, 1, 30}, {31, 4, 4, 4, 4, 4, 4},
	{17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4},
	{17, 17, 17, 21, 21, 27, 17}, {17, 17, 10, 4, 10, 17, 17},
	{17, 17, 10, 4, 4, 4, 4}, {31, 1, 2, 4, 8, 16, 31},
	{0, 0, 0, 0, 0, 12, 12}, {0, 0, 0, 14, 0, 0, 0},
	{1, 1, 2, 4, 8, 16, 16},
	{0, 0, 4, 14, 31, 0, 0}, {0, 0, 31, 14, 4, 0, 0},
	{0, 0, 0, 0, 12, 4, 8}, {4, 4, 8, 0, 0, 0, 0},
	{4, 4, 4, 4, 4, 0, 4}, {14, 17, 1, 2, 4, 0, 4},
	{2, 4, 8, 16, 8, 4, 2}, {8, 4, 2, 1, 2, 4, 8},
};

/*
 * M and W have too many strokes to be made bold like the others: their rows are
 * given as drawn, 7 pixels from the left edge of the cell
 */
static const UBYTE s_pWideM[GLYPH_ROWS] = {0xC6, 0xEE, 0xFE, 0xD6, 0xC6, 0xC6, 0xC6};
static const UBYTE s_pWideW[GLYPH_ROWS] = {0xC6, 0xC6, 0xC6, 0xD6, 0xFE, 0xEE, 0xC6};

static void drawChar(
	tBitMap *pBitmap, UWORD uwX, UWORD uwY, const UBYTE *pGlyph,
	UBYTE isWide, UBYTE ubColor, UBYTE ubOutlineColor
) {
	UBYTE pFace[TEXT_HEIGHT] = {0};
	for(UBYTE i = 0; i < GLYPH_ROWS; ++i) {
		pFace[i + 1] = isWide ? pGlyph[i] : (pGlyph[i] << 2) | (pGlyph[i] << 1);
	}
	for(UBYTE ubRow = 0; ubRow < TEXT_HEIGHT; ++ubRow) {
		UBYTE ubOutline = 0;
		for(BYTE y = ubRow - 1; y <= ubRow + 1; ++y) {
			if(y >= 0 && y < TEXT_HEIGHT) {
				ubOutline |= pFace[y] | (pFace[y] << 1) | (pFace[y] >> 1);
			}
		}
		ULONG ulOffset = (ULONG)(uwY + ubRow) * pBitmap->BytesPerRow + (uwX >> 3);
		for(UBYTE ubPlane = 0; ubPlane < pBitmap->Depth; ++ubPlane) {
			UBYTE *pByte = (UBYTE *)pBitmap->Planes[ubPlane] + ulOffset;
			UBYTE ubByte = *pByte & ~ubOutline;
			if(ubColor & BV(ubPlane)) {
				ubByte |= pFace[ubRow];
			}
			if(ubOutlineColor & BV(ubPlane)) {
				ubByte |= ubOutline & ~pFace[ubRow];
			}
			*pByte = ubByte;
		}
	}
}

void textDraw(
	tBitMap *pBitmap, UWORD uwX, UWORD uwY, const char *szText,
	UBYTE ubColor, UBYTE ubOutlineColor
) {
	blitWait();
	for(; *szText; ++szText, uwX += TEXT_CHAR_WIDTH) {
		const char *pFound = strchr(s_szGlyphs, *szText);
		if(pFound) {
			const UBYTE *pGlyph = s_pGlyphs[pFound - s_szGlyphs];
			UBYTE isWide = *szText == 'M' || *szText == 'W';
			if(isWide) {
				pGlyph = *szText == 'M' ? s_pWideM : s_pWideW;
			}
			drawChar(pBitmap, uwX, uwY, pGlyph, isWide, ubColor, ubOutlineColor);
		}
	}
}

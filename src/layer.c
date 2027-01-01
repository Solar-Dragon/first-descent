#include "layer.h"
#include <ace/managers/blit.h>
#include <ace/utils/bitmap.h>
#include <ace/utils/custom.h>
#include "config.h"
#include "display.h"
#include "effects.h"
#include "enemy.h"
#include "pickup.h"

#define LAYER_BPP 4
#define DRONE_BYTES (LAYER_DRONE_WIDTH / 8)
#define LINE_BYTES 40 /* one bitplane line */
#define ROW_BYTES (LAYER_BPP * LINE_BYTES)
/* A margin above and below the screen, for drones partly off it */
#define BUFFER_HEIGHT (PLAY_HEIGHT + 2 * LAYER_DRONE_HEIGHT)
#define BLIT_SIZE(uwRows, uwWords) \
	((((uwRows) * LAYER_BPP) << HSIZEBITS) | (uwWords))

_Static_assert(DISPLAY_LAYER_MARGIN == LAYER_DRONE_HEIGHT, "layer margin");

/* A drone drawn into a buffer, in whole words and rows */
typedef struct tRect {
	UWORD uwWordX, uwWords, uwY, uwHeight;
	ULONG ulOffset;
} tRect;

typedef struct tLayerBuffer {
	tBitMap *pBitmap;
	/*
	 * Drones, capsule and bonus, two energy cells; of the boss its body, the
	 * flame in two parts, two engines, the warning and the bonus; the large
	 * explosion
	 */
	tRect pRects[ENEMY_MAX + PICKUP_MAX + 11];
	UBYTE ubCount;
	/* Where in the bitmap the upper word of each spark is */
	ULONG pSparks[SPARK_MAX];
	UBYTE ubSparks;
} tLayerBuffer;

static tLayerBuffer s_pBuffers[2];
static UBYTE s_ubBack;
static UWORD s_uwTouched; /* the topmost row of the playfield touched */
static ULONG s_ulTouchedWords;

const tBitMap *layerCreate(void) {
	for(UBYTE i = 0; i < 2; ++i) {
		s_pBuffers[i].pBitmap = bitmapCreate(
			320, BUFFER_HEIGHT, LAYER_BPP, BMF_CLEAR | BMF_INTERLEAVED
		);
		s_pBuffers[i].ubCount = s_pBuffers[i].ubSparks = 0;
	}
	s_ubBack = 0;
	return s_pBuffers[1].pBitmap;
}

void layerDestroy(void) {
	for(UBYTE i = 0; i < 2; ++i) {
		bitmapDestroy(s_pBuffers[i].pBitmap);
	}
}

/* Remembers how high up this frame has changed the buffer */
static void touch(const tRect *pRect) {
	s_uwTouched = MIN(s_uwTouched, pRect->uwY);
	if(
		pRect->uwY < LAYER_DRONE_HEIGHT + LAYER_PANEL_ROWS &&
		pRect->uwY + pRect->uwHeight > LAYER_DRONE_HEIGHT
	) {
		ULONG ulWords = ((1uL << pRect->uwWords) - 1) << (pRect->uwWordX & 31);
		/* What runs over the line's end comes out at the next one's start */
		s_ulTouchedWords |= ulWords | (ulWords >> (LINE_BYTES / 2));
	}
}

static UBYTE isInside(const tRect *pRect, const tRect *pOuter) {
	return pRect->uwWordX >= pOuter->uwWordX &&
		pRect->uwWordX + pRect->uwWords <= pOuter->uwWordX + pOuter->uwWords &&
		pRect->uwY >= pOuter->uwY &&
		pRect->uwY + pRect->uwHeight <= pOuter->uwY + pOuter->uwHeight;
}

/* Where a copy lands; *pSkip is the rows cut off at the top */
static UBYTE getCopyRect(const tLayerCopy *pCopy, tRect *pRect, UWORD *pSkip) {
	WORD wRow = pCopy->wY + LAYER_DRONE_HEIGHT;
	WORD wHeight = pCopy->uwHeight;
	*pSkip = 0;
	if(wRow < 0) {
		*pSkip = -wRow;
		wHeight += wRow;
		wRow = 0;
	}
	if(wHeight > (WORD)BUFFER_HEIGHT - wRow) {
		wHeight = (WORD)BUFFER_HEIGHT - wRow;
	}
	if(wHeight <= 0) {
		return 0;
	}
	pRect->uwWordX = pCopy->wX >> 4;
	pRect->uwWords = pCopy->uwSrcWords + ((pCopy->wX & 15) ? 1 : 0);
	pRect->uwY = wRow;
	pRect->uwHeight = wHeight;
	pRect->ulOffset = (ULONG)wRow * ROW_BYTES + 2 * pRect->uwWordX;
	return 1;
}

/*
 * The rectangle without the picture's empty border: what has to be cleared later
 * and what others must not be copied over.
 */
static void getContentRect(const tLayerCopy *pCopy, tRect *pRect) {
	UWORD uwLeft = pCopy->wX + pCopy->ubMargin;
	UWORD uwRight = pCopy->wX + 16 * pCopy->uwSrcWords - 1 - pCopy->ubMargin;
	WORD wTop = pCopy->wY + pCopy->ubMargin + LAYER_DRONE_HEIGHT;
	WORD wEnd = pCopy->wY + pCopy->uwHeight - pCopy->ubMargin + LAYER_DRONE_HEIGHT;
	wTop = MAX(wTop, 0);
	wEnd = MAX(MIN(wEnd, (WORD)BUFFER_HEIGHT), wTop);
	pRect->uwWordX = uwLeft >> 4;
	pRect->uwWords = (uwRight >> 4) - pRect->uwWordX + 1;
	pRect->uwY = wTop;
	pRect->uwHeight = wEnd - wTop;
	pRect->ulOffset = (ULONG)wTop * ROW_BYTES + 2 * pRect->uwWordX;
}

void layerBegin(const tLayerCopy *pCopies, UBYTE ubCount) {
	tLayerBuffer *pBuffer = &s_pBuffers[s_ubBack];
	tRect pNew[2];
	UWORD pSkip[2];
	UBYTE pIsShown[2] = {0, 0};
	for(UBYTE i = 0; i < ubCount; ++i) {
		pIsShown[i] = getCopyRect(&pCopies[i], &pNew[i], &pSkip[i]);
	}
	s_uwTouched = BUFFER_HEIGHT;
	s_ulTouchedWords = 0;

	blitWait();
	/* The whole words: everything near a spark is drawn anew anyway */
	for(UBYTE i = 0; i < pBuffer->ubSparks; ++i) {
		UBYTE *pWord = pBuffer->pBitmap->Planes[0] + pBuffer->pSparks[i];
		for(UBYTE p = 0; p < 2 * LAYER_BPP; ++p, pWord += LINE_BYTES) {
			*(UWORD *)pWord = 0;
		}
	}
	pBuffer->ubSparks = 0;

	/* D channel only */
	g_pCustom->bltcon0 = USED;
	g_pCustom->bltcon1 = 0;
	for(UBYTE i = 0; i < pBuffer->ubCount; ++i) {
		const tRect *pRect = &pBuffer->pRects[i];
		if(
			(pIsShown[0] && isInside(pRect, &pNew[0])) ||
			(pIsShown[1] && isInside(pRect, &pNew[1]))
		) {
			continue;
		}
		touch(pRect);
		blitWait();
		g_pCustom->bltdmod = LINE_BYTES - 2 * pRect->uwWords;
		g_pCustom->bltdpt = pBuffer->pBitmap->Planes[0] + pRect->ulOffset;
		g_pCustom->bltsize = BLIT_SIZE(pRect->uwHeight, pRect->uwWords);
	}
	pBuffer->ubCount = 0;

	for(UBYTE i = 0; i < ubCount; ++i) {
		if(!pIsShown[i]) {
			continue;
		}
		const tRect *pRect = &pNew[i];
		UWORD uwSrcBytes = 2 * pCopies[i].uwSrcWords;
		UBYTE ubShift = pCopies[i].wX & 15;
		touch(pRect);
		tRect sContent;
		getContentRect(&pCopies[i], &sContent);
		if(sContent.uwHeight) {
			pBuffer->pRects[pBuffer->ubCount++] = sContent;
		}
		blitWait();
		g_pCustom->bltcon0 = (ubShift << ASHIFTSHIFT) | USEA | USED | MINTERM_A;
		g_pCustom->bltcon1 = 0;
		g_pCustom->bltafwm = 0xFFFF;
		/* The last word only takes the bits shifted out of the one before */
		g_pCustom->bltalwm = ubShift ? 0 : 0xFFFF;
		g_pCustom->bltamod = uwSrcBytes - 2 * pRect->uwWords;
		g_pCustom->bltdmod = LINE_BYTES - 2 * pRect->uwWords;
		g_pCustom->bltapt = (APTR)(
			pCopies[i].pSrc + (ULONG)pSkip[i] * uwSrcBytes * LAYER_BPP
		);
		g_pCustom->bltdpt = pBuffer->pBitmap->Planes[0] + pRect->ulOffset;
		g_pCustom->bltsize = BLIT_SIZE(pRect->uwHeight, pRect->uwWords);
	}
}

/* Does the rectangle share words with anything already drawn? */
static UBYTE isOverlapping(const tLayerBuffer *pBuffer, const tRect *pRect) {
	for(UBYTE i = 0; i < pBuffer->ubCount; ++i) {
		const tRect *pOther = &pBuffer->pRects[i];
		if(
			pRect->uwWordX < pOther->uwWordX + pOther->uwWords &&
			pOther->uwWordX < pRect->uwWordX + pRect->uwWords &&
			pRect->uwY < pOther->uwY + pOther->uwHeight &&
			pOther->uwY < pRect->uwY + pRect->uwHeight
		) {
			return 1;
		}
	}
	return 0;
}

void layerDrawWide(
	const UBYTE *pFrame, const UBYTE *pMask, UWORD uwSrcWords, WORD wX, WORD wY,
	UWORD uwHeight
) {
	tLayerBuffer *pBuffer = &s_pBuffers[s_ubBack];
	UBYTE ubShift = wX & 15;
	tRect sRect = {
		.uwWordX = wX >> 4, .uwWords = uwSrcWords + (ubShift ? 1 : 0),
		.uwY = wY + LAYER_DRONE_HEIGHT, .uwHeight = uwHeight
	};
	sRect.ulOffset = (ULONG)sRect.uwY * ROW_BYTES + 2 * sRect.uwWordX;
	UBYTE *pDst = pBuffer->pBitmap->Planes[0] + sRect.ulOffset;
	WORD wSrcMod = 2 * uwSrcWords - 2 * sRect.uwWords;
	WORD wDstMod = LINE_BYTES - 2 * sRect.uwWords;
	UBYTE isCut = isOverlapping(pBuffer, &sRect);
	touch(&sRect);
	pBuffer->pRects[pBuffer->ubCount++] = sRect;

	blitWait();
	g_pCustom->bltafwm = 0xFFFF;
	/* The last word only takes the bits shifted out of the one before */
	g_pCustom->bltalwm = ubShift ? 0 : 0xFFFF;
	g_pCustom->bltamod = wSrcMod;
	g_pCustom->bltdmod = wDstMod;
	g_pCustom->bltdpt = pDst;
	if(!isCut) {
		/* Nothing there but empty pixels: a plain copy, A to D */
		g_pCustom->bltcon0 = (ubShift << ASHIFTSHIFT) | USEA | USED | MINTERM_A;
		g_pCustom->bltcon1 = 0;
		g_pCustom->bltapt = (APTR)pFrame;
	}
	else {
		/* Cookie cut: mask in A, picture in B, what is there in C */
		g_pCustom->bltcon0 = (ubShift << ASHIFTSHIFT) |
			USEA | USEB | USEC | USED | MINTERM_COOKIE;
		g_pCustom->bltcon1 = ubShift << BSHIFTSHIFT;
		g_pCustom->bltapt = (APTR)pMask;
		g_pCustom->bltbmod = wSrcMod;
		g_pCustom->bltbpt = (APTR)pFrame;
		g_pCustom->bltcmod = wDstMod;
		g_pCustom->bltcpt = pDst;
	}
	g_pCustom->bltsize = BLIT_SIZE(uwHeight, sRect.uwWords);
}

void layerDraw(
	const UBYTE *pFrame, const UBYTE *pMask, WORD wX, WORD wY, UWORD uwHeight
) {
	layerDrawWide(pFrame, pMask, DRONE_BYTES / 2, wX, wY, uwHeight);
}

void layerSpark(WORD wX, WORD wY, UBYTE ubColor, UBYTE isSmall) {
	tLayerBuffer *pBuffer = &s_pBuffers[s_ubBack];
	if(
		wX < 0 || wX > 318 || wY < LAYER_PANEL_ROWS || wY > PLAY_HEIGHT - 2 ||
		pBuffer->ubSparks >= SPARK_MAX
	) {
		return;
	}
	ULONG ulOffset = (ULONG)(wY + LAYER_DRONE_HEIGHT) * ROW_BYTES + (wX >> 3);
	pBuffer->pSparks[pBuffer->ubSparks++] = ulOffset;
	UWORD uwMask = (isSmall ? 0x8000 : 0xC000) >> (wX & 7);
	UBYTE *pWord = pBuffer->pBitmap->Planes[0] + ulOffset;
	/* Interleaved: the planes of one row, then those of the next */
	for(UBYTE y = isSmall; y < 2; ++y) {
		for(UBYTE p = 0; p < LAYER_BPP; ++p, pWord += LINE_BYTES) {
			UWORD uwData = *(UWORD *)pWord & ~uwMask;
			*(UWORD *)pWord = ubColor & (1 << p) ? uwData | uwMask : uwData;
		}
	}
}

UBYTE layerGetBack(void) {
	return s_ubBack;
}

tBitMap *layerGetShown(void) {
	return s_pBuffers[!s_ubBack].pBitmap;
}

UBYTE layerIsTouched(UWORD uwHeight) {
	return s_uwTouched < LAYER_DRONE_HEIGHT + uwHeight;
}

ULONG layerGetTouchedWords(void) {
	return s_ulTouchedWords;
}

void layerPanelCopy(
	const UBYTE *pSrc, UWORD uwSrcWords, UWORD uwWordX, UWORD uwWords,
	UWORD uwHeight, UWORD uwFirstMask, UWORD uwLastMask
) {
	UBYTE *pDst = s_pBuffers[s_ubBack].pBitmap->Planes[0] +
		(ULONG)LAYER_DRONE_HEIGHT * ROW_BYTES + 2 * uwWordX;
	blitWait();
	g_pCustom->bltcon1 = 0;
	g_pCustom->bltdmod = LINE_BYTES - 2 * uwWords;
	g_pCustom->bltdpt = pDst;
	if(!pSrc) {
		g_pCustom->bltcon0 = USED;
	}
	else if(uwFirstMask == 0xFFFF && uwLastMask == 0xFFFF) {
		g_pCustom->bltcon0 = USEA | USED | MINTERM_A;
		g_pCustom->bltafwm = 0xFFFF;
		g_pCustom->bltalwm = 0xFFFF;
		g_pCustom->bltamod = 2 * uwSrcWords - 2 * uwWords;
		g_pCustom->bltapt = (APTR)(pSrc + 2 * uwWordX);
	}
	else {
		/* Only the masked pixels: mask made in A, picture in B, the rest from C */
		g_pCustom->bltcon0 = USEB | USEC | USED | MINTERM_COOKIE;
		g_pCustom->bltafwm = uwFirstMask;
		g_pCustom->bltalwm = uwLastMask;
		g_pCustom->bltadat = 0xFFFF;
		g_pCustom->bltbmod = 2 * uwSrcWords - 2 * uwWords;
		g_pCustom->bltbpt = (APTR)(pSrc + 2 * uwWordX);
		g_pCustom->bltcmod = LINE_BYTES - 2 * uwWords;
		g_pCustom->bltcpt = pDst;
	}
	g_pCustom->bltsize = BLIT_SIZE(uwHeight, uwWords);
}

void layerReset(void) {
	for(UBYTE i = 0; i < 2; ++i) {
		tLayerBuffer *pBuffer = &s_pBuffers[i];
		blitWait();
		g_pCustom->bltcon0 = USED;
		g_pCustom->bltcon1 = 0;
		g_pCustom->bltdmod = 0;
		g_pCustom->bltdpt = pBuffer->pBitmap->Planes[0];
		/* In two halves: one blit takes 1024 lines at most; D runs on */
		g_pCustom->bltsize = BLIT_SIZE(BUFFER_HEIGHT / 2, LINE_BYTES / 2);
		blitWait();
		g_pCustom->bltsize = BLIT_SIZE(BUFFER_HEIGHT - BUFFER_HEIGHT / 2, LINE_BYTES / 2);
		pBuffer->ubCount = pBuffer->ubSparks = 0;
	}
	blitWait();
}

#ifdef AUTOPILOT
ULONG layerFindLeftovers(UWORD uwPanelHeight) {
	const tLayerBuffer *pBuffer = &s_pBuffers[s_ubBack];
	ULONG ulBad = 0;
	blitWait();
	const UWORD *pData = (const UWORD *)pBuffer->pBitmap->Planes[0];
	for(UWORD y = 0; y < BUFFER_HEIGHT; ++y) {
		for(UBYTE p = 0; p < LAYER_BPP; ++p) {
			for(UWORD x = 0; x < LINE_BYTES / 2; ++x, ++pData) {
				if(
					!*pData ||
					(y >= LAYER_DRONE_HEIGHT && y < LAYER_DRONE_HEIGHT + uwPanelHeight)
				) {
					continue;
				}
				UBYTE isFound = 0;
				ULONG ulByte = (ULONG)y * ROW_BYTES + 2 * x;
				for(UBYTE i = 0; i < pBuffer->ubSparks && !isFound; ++i) {
					/* A spark's word may start at an odd byte */
					ULONG ulSpark = pBuffer->pSparks[i];
					for(UBYTE r = 0; r < 2 && !isFound; ++r, ulSpark += ROW_BYTES) {
						isFound = ulSpark + 1 >= ulByte && ulSpark <= ulByte + 1;
					}
				}
				for(UBYTE i = 0; i < pBuffer->ubCount && !isFound; ++i) {
					const tRect *pRect = &pBuffer->pRects[i];
					isFound = x >= pRect->uwWordX && x < pRect->uwWordX + pRect->uwWords &&
						y >= pRect->uwY && y < pRect->uwY + pRect->uwHeight;
				}
				ulBad += !isFound;
			}
		}
	}
	return ulBad;
}
#endif

void layerShow(void) {
	displaySetLayer(s_pBuffers[s_ubBack].pBitmap);
	s_ubBack = !s_ubBack;
}

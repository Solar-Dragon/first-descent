#include "lzss.h"

#define RING_MASK (LZSS_RING_SIZE - 1)
#define COPY_MIN_LENGTH 3

void lzssInit(tLzss *pLzss, tLzssRefill cbRefill, void *pContext) {
	pLzss->cbRefill = cbRefill;
	pLzss->pContext = pContext;
	pLzss->pIn = pLzss->pInEnd = 0;
	pLzss->ulOut = 0;
	pLzss->ubCopyLeft = 0;
	pLzss->ubBits = 0;
}

static int16_t getByte(tLzss *pLzss) {
	if(pLzss->pIn == pLzss->pInEnd) {
		uint32_t ulLength = pLzss->cbRefill(pLzss->pContext, &pLzss->pIn);
		pLzss->pInEnd = pLzss->pIn + ulLength;
		if(!ulLength) {
			return -1;
		}
	}
	return *(pLzss->pIn++);
}

uint32_t lzssRead(tLzss *pLzss, uint8_t *pDest, uint32_t ulSize) {
	uint8_t *pRing = pLzss->pRing;
	uint32_t ulOut = pLzss->ulOut;
	uint32_t ulLeft = ulSize;
	while(ulLeft) {
		if(pLzss->ubCopyLeft) {
			uint16_t uwFrom = pLzss->uwCopyPos;
			uint8_t ubCount = pLzss->ubCopyLeft;
			if(ubCount > ulLeft) {
				ubCount = ulLeft;
			}
			pLzss->ubCopyLeft -= ubCount;
			ulLeft -= ubCount;
			do {
				uint8_t ubByte = pRing[uwFrom];
				uwFrom = (uwFrom + 1) & RING_MASK;
				pRing[ulOut++ & RING_MASK] = ubByte;
				*(pDest++) = ubByte;
			} while(--ubCount);
			pLzss->uwCopyPos = uwFrom;
			continue;
		}
		if(!pLzss->ubBits) {
			int16_t wCtl = getByte(pLzss);
			if(wCtl < 0) {
				break;
			}
			pLzss->ubCtl = wCtl;
			pLzss->ubBits = 8;
		}
		uint8_t isLiteral = pLzss->ubCtl & 1;
		pLzss->ubCtl >>= 1;
		--pLzss->ubBits;
		int16_t wFirst = getByte(pLzss);
		if(wFirst < 0) {
			break;
		}
		if(isLiteral) {
			pRing[ulOut++ & RING_MASK] = wFirst;
			*(pDest++) = wFirst;
			--ulLeft;
		}
		else {
			/* A run: 12 bits of the place in the ring, 4 of the length */
			int16_t wSecond = getByte(pLzss);
			if(wSecond < 0) {
				break;
			}
			pLzss->uwCopyPos = (wFirst << 4) | (wSecond >> 4);
			pLzss->ubCopyLeft = (wSecond & 0xF) + COPY_MIN_LENGTH;
		}
	}
	pLzss->ulOut = ulOut;
	return ulSize - ulLeft;
}

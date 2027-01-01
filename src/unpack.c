#include "unpack.h"

static uint32_t length(const uint8_t **pFrom, uint32_t ulNibble) {
	uint32_t ulLength = ulNibble;
	if(ulNibble == 15) {
		uint8_t ubMore;
		do {
			ubMore = *(*pFrom)++;
			ulLength += ubMore;
		} while(ubMore == 255);
	}
	return ulLength;
}

uint32_t unpack(const uint8_t *pPacked, uint8_t *pOut, uint32_t ulOutSize) {
	const uint8_t *pFrom = pPacked;
	uint8_t *pTo = pOut, *pEnd = pOut + ulOutSize;
	while(pTo < pEnd) {
		uint8_t ubToken = *pFrom++;
		uint32_t ulCount = length(&pFrom, ubToken >> 4);
		while(ulCount--) {
			*pTo++ = *pFrom++;
		}
		if(pTo >= pEnd) {
			break;
		}
		const uint8_t *pCopy = pTo - ((pFrom[0] << 8) | pFrom[1]);
		pFrom += 2;
		ulCount = length(&pFrom, ubToken & 15) + 4;
		/* Byte by byte: a copy may overlap what it writes */
		while(ulCount--) {
			*pTo++ = *pCopy++;
		}
	}
	return pFrom - pPacked;
}

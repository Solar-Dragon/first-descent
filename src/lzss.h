/*
 * Reading a compressed subfile of data.pak, as ACE's pak_tool writes
 * them (LZSS). Plain C with no Amiga dependencies. It stands in for ACE's own,
 * which reads the disk a few bytes at a time.
 */
#ifndef LZSS_H
#define LZSS_H

#include <stdint.h>

#define LZSS_RING_SIZE 4096

/* Gives the next piece of the packed data; returns its length, 0 at the end */
typedef uint32_t (*tLzssRefill)(void *pContext, const uint8_t **ppData);

typedef struct tLzss {
	tLzssRefill cbRefill;
	void *pContext;
	const uint8_t *pIn, *pInEnd;
	uint32_t ulOut; /* bytes produced so far */
	uint16_t uwCopyPos;
	uint8_t ubCopyLeft;
	uint8_t ubCtl, ubBits;
	uint8_t pRing[LZSS_RING_SIZE]; /* the last bytes produced */
} tLzss;

void lzssInit(tLzss *pLzss, tLzssRefill cbRefill, void *pContext);

/*
 * The next bytes of the file. Returns how many there were: less than asked only
 * if the packed data end. The caller does not ask past the unpacked size.
 */
uint32_t lzssRead(tLzss *pLzss, uint8_t *pDest, uint32_t ulSize);

#endif

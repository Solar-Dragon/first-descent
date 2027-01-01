/*
 * Host test of the LZSS reader of data.pak, on data packed by hand. The data of a
 * build can be checked too: test_lzss data.pak-entry unpacked-file.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/lzss.h"

#define CHECK(isOk, ...) do { \
	if(!(isOk)) { \
		printf("FAIL line %d: ", __LINE__); \
		printf(__VA_ARGS__); \
		printf("\n"); \
		exit(1); \
	} \
} while(0)

typedef struct tSource {
	const uint8_t *pData;
	uint32_t ulSize, ulPos, ulPiece;
} tSource;

/* In pieces of a given length, as the disk gives them */
static uint32_t refill(void *pContext, const uint8_t **ppData) {
	tSource *pSource = pContext;
	uint32_t ulLength = pSource->ulSize - pSource->ulPos;
	if(ulLength > pSource->ulPiece) {
		ulLength = pSource->ulPiece;
	}
	*ppData = pSource->pData + pSource->ulPos;
	pSource->ulPos += ulLength;
	return ulLength;
}

static void check(
	const uint8_t *pPacked, uint32_t ulPacked,
	const uint8_t *pExpected, uint32_t ulSize
) {
	static const uint32_t pPieces[] = {1, 2, 7, 40, 512, 16384, 1000000};
	static tLzss sLzss;
	uint8_t *pOut = malloc(ulSize + 1);
	for(unsigned i = 0; i < sizeof(pPieces) / sizeof(pPieces[0]); ++i) {
		for(unsigned j = 0; j < sizeof(pPieces) / sizeof(pPieces[0]); ++j) {
			tSource sSource = {pPacked, ulPacked, 0, pPieces[i]};
			lzssInit(&sLzss, refill, &sSource);
			uint32_t ulDone = 0;
			while(ulDone < ulSize) {
				uint32_t ulAsked = ulSize - ulDone;
				if(ulAsked > pPieces[j]) {
					ulAsked = pPieces[j];
				}
				uint32_t ulRead = lzssRead(&sLzss, pOut + ulDone, ulAsked);
				CHECK(ulRead == ulAsked, "short read at %u", (unsigned)ulDone);
				ulDone += ulRead;
			}
			CHECK(!memcmp(pOut, pExpected, ulSize), "pieces %u/%u", i, j);
		}
	}
	free(pOut);
}

static uint8_t *load(const char *szPath, uint32_t *pSize) {
	FILE *pFile = fopen(szPath, "rb");
	CHECK(pFile, "no file %s", szPath);
	fseek(pFile, 0, SEEK_END);
	*pSize = ftell(pFile);
	fseek(pFile, 0, SEEK_SET);
	uint8_t *pData = malloc(*pSize + 1);
	CHECK(fread(pData, 1, *pSize, pFile) == *pSize, "read %s", szPath);
	fclose(pFile);
	return pData;
}

int main(int argc, char **argv) {
	if(argc == 3) {
		uint32_t ulPacked, ulSize;
		uint8_t *pPacked = load(argv[1], &ulPacked);
		uint8_t *pExpected = load(argv[2], &ulSize);
		check(pPacked, ulPacked, pExpected, ulSize);
		return 0;
	}
	/*
	 * Three literals, then runs: 9 bytes from the start of the ring, which
	 * repeat themselves as they are written; a second control byte after eight
	 * items; the last one not full.
	 */
	static const uint8_t pPacked[] = {
		0x87, 'a', 'b', 'c', 0x00, 0x06, 0x00, 0x16, 0x00, 0x20, 0x00, 0x00,
		'd', 0x03, '!', '?'
	};
	static const uint8_t pExpected[] =
		"abc" "abcabcabc" "bcabcabca" "cab" "abc" "d" "!?";
	check(pPacked, sizeof(pPacked), pExpected, sizeof(pExpected) - 1);
	printf("lzss: OK\n");
	return 0;
}

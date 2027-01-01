/*
 * What shot.c and world.c need of ACE, so that the tests can run the game's own
 * code: a map of tiles and nothing else.
 */
#ifndef STUB_TILEBUFFER_H
#define STUB_TILEBUFFER_H

#include <stdint.h>

typedef uint8_t UBYTE;
typedef int8_t BYTE;
typedef uint16_t UWORD;
typedef int16_t WORD;
typedef uint32_t ULONG;
typedef int32_t LONG;
typedef uint16_t tTileBufferTileIndex;

typedef struct tTileBufferManager {
	tTileBufferTileIndex **pTileData; /* by column, then row */
} tTileBufferManager;

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

static inline void tileBufferSetTile(
	tTileBufferManager *pManager, UWORD uwX, UWORD uwY, tTileBufferTileIndex Index
) {
	pManager->pTileData[uwX][uwY] = Index;
}

#endif

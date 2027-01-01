/* The tunnel map of the current sector, stored in the tile buffer. */
#ifndef WORLD_H
#define WORLD_H

#include <ace/managers/viewport/tilebuffer.h>
#include "tunnel.h"

/*
 * Fills the whole tile map for the given seed: tunnel of that shape and cavern,
 * arena.h.
 */
void worldGenerate(
	tTileBufferManager *pBuffer, ULONG ulSeed, const tTunnelShape *pShape
);

/* Rock columns of each map row, top first, as for the wave plan */
const uint32_t *worldGetRock(void);

/* Puts collected energy cells back in the map rows above row uwRows, further on. */
void worldRestoreCells(tTileBufferManager *pBuffer, UWORD uwRows);

/*
 * The way out of the cavern: narrows it, in the rows above the screen whose top
 * is in map row uwCameraRow. Returns the camera row at which the screen shows
 * the start corridor.
 */
UWORD worldCloseCavern(tTileBufferManager *pBuffer, UWORD uwCameraRow);

/* Is the module at (x, map pixel y) touching rock or a closed gate? */
UBYTE worldIsCrash(const tTileBufferManager *pBuffer, WORD wX, UWORD uwY);

/*
 * What first stops a shot in the two pixel columns uwX and uwX + 1 going up
 * from map row lFrom to lTo (lFrom >= lTo), both included: rock, or an energy
 * cell at row lCellTop or below. Returns its row, or -1
 * when the way is free.
 */
LONG worldFindStop(
	const tTileBufferManager *pBuffer, UWORD uwX, LONG lFrom, LONG lTo, LONG lCellTop
);

typedef enum tCellHit {
	CELL_MISS,     /* what stopped the shot is no cell */
	CELL_DAMAGE,
	CELL_DESTROYED /* this hit has done it */
} tCellHit;

/*
 * A shot which has just stopped, its two middle columns from uwX, at map row
 * lY. A hit cell gets one more crack or is gone and scores SCORE_CELL; *pX and
 * *pY are then its middle, in map pixels.
 */
tCellHit worldHitCell(
	tTileBufferManager *pBuffer, UWORD uwX, LONG lY, WORD *pX, LONG *pY
);

/* Collects cells under the module, returns their count. */
UBYTE worldCollectCells(tTileBufferManager *pBuffer, WORD wX, UWORD uwY);

#endif

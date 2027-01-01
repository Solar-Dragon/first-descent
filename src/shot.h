/* Shots of the module: firing, flight and hits. Pictures are in shotgfx.c. */
#ifndef SHOT_H
#define SHOT_H

#include <ace/managers/viewport/tilebuffer.h>
#include "config.h"

#define SHOT_SIDES 2 /* left and right barrel */

typedef enum tShotState {
	SHOT_NONE,
	SHOT_FLY,
	SHOT_SPARK /* just hit something */
} tShotState;

typedef struct tShot {
	tShotState eState;
	LONG lY;       /* map pixels: tip of a flying shot, point of impact of a spark */
	UBYTE ubTimer; /* remaining frames of the spark */
} tShot;

/* Both barrels fire together, so a pair shares x. */
typedef struct tShotPair {
	WORD wX; /* module x when fired */
	UBYTE ubLevel; /* shot level when fired */
	tShot pSides[SHOT_SIDES];
} tShotPair;

/* Left edge of a flying shot, relative to the pair's x */
static inline UBYTE shotGetOffsetX(UBYTE ubSide) {
	return ubSide ? SHOT_RIGHT_X : SHOT_LEFT_X;
}

void shotsReset(void);

/*
 * One frame: moves the shots, stops those which hit rock or an energy
 * cell and fires new ones.
 * uwScroll is how far the camera has moved up in this frame, ubLevel the shot
 * level of the module. Returns whether a pair has been fired.
 */
UBYTE shotsUpdate(
	const tTileBufferManager *pBuffer, WORD wModuleX, ULONG ulModuleMapY,
	UWORD uwScroll, UBYTE isFire, UBYTE ubLevel
);

/*
 * Has the map stopped any shot in the last update? Most frames it has not, and
 * then no spark needs a look at what it has hit.
 */
UBYTE shotsIsAnyStopped(void);

/* The camera has jumped by lDy map pixels */
void shotsShift(LONG lDy);

const tShotPair *shotsGetPair(UBYTE ubPair);

/* Ends a flying shot with a spark at map pixel lY. */
void shotHit(UBYTE ubPair, UBYTE ubSide, LONG lY);

#endif

/*
 * Pictures of the enemies: drones, explosions and the capsule in their own
 * playfield, see layer.h, their shots as hardware sprites on channels 6 and 7.
 */
#ifndef ENEMYGFX_H
#define ENEMYGFX_H

#include <ace/utils/bitmap.h>
#include <ace/utils/extview.h>

/* Call after moduleCreate() and layerCreate() */
void enemyGfxCreate(const tView *pView);

/* Call after moduleDestroy(), which removes all sprites */
void enemyGfxDestroy(void);

/* Draws the drones of this frame and puts them on screen with the next one. */
/*
 * Enemy shots from now on look like the boss's: two pictures of 16x16 pixels
 * from row uwY of pSheet, side by side, in the colours of uwLight and uwDark,
 * see tBossGfxDef; 0 goes back to the drones' shots.
 */
void enemyGfxSetBossShots(
	const tBitMap *pSheet, UWORD uwY, UWORD uwLight, UWORD uwDark
);

/*
 * uwLines: raster lines the frame has used so far. Sparks, and the large
 * explosion, give way when it is late.
 */
void enemyGfxDraw(UWORD uwCameraY, UWORD uwLines);

/* Shows the enemy shots; call right after copProcessBlocks(). */
void enemyGfxShowShots(void);

#endif

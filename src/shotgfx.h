/*
 * Shots as hardware sprites: each pair is one 32 px wide sprite on its own
 * channel, its picture drawn by the CPU whenever it changes.
 */
#ifndef SHOTGFX_H
#define SHOTGFX_H

#include <ace/utils/extview.h>

/* Call after moduleCreate(), which sets up the sprite manager. */
void shotGfxCreate(const tView *pView);

/* Call after moduleDestroy(), which removes all sprites. */
void shotGfxDestroy(void);

/*
 * Shows the shots over the picture drawn for camera position uwCameraY. Call
 * right after copProcessBlocks(), like moduleMove(). Nothing is shown above row
 * uwTop of the playfield, where the boss's health bar is.
 */
void shotGfxShow(UWORD uwCameraY, UWORD uwTop);

#endif

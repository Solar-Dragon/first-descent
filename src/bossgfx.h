/*
 * Draws the boss fight into the drones' playfield: body, flame, health bar,
 * warning and bonus. Call bossGfxBegin() first, the drones after it and
 * bossGfxEnd() on top of them; layerShow() comes last.
 */
#ifndef BOSSGFX_H
#define BOSSGFX_H

#include <ace/utils/bitmap.h>
#include "boss.h"

/* Height of the health bar at the top of the playfield */
#define BOSS_BAR_HEIGHT 12

/* Of all worlds together */
#define BOSS_GFX_MAX 4

/*
 * Loads a boss's pictures, once however often it is asked for; call while the
 * system is in use, for every boss of the game
 */
void bossGfxLoad(const tBossDef *pDef);
void bossGfxDestroy(void);

/* The boss of the sector, loaded before; call before anything below */
void bossGfxSelect(const tBossDef *pDef);

/* For the hits, see bossStart() */
const UBYTE *bossGfxGetBottom(void);

/* The two pictures of the boss's aimed shot, 16x16 pixels of 4 bitplanes */
const tBitMap *bossGfxGetShotSheet(UWORD *pY);

/* Empties the drones' layer, while the screen is black */
void bossGfxReset(void);

/*
 * Makes the picture of the bonus: the points of the victory and those of the
 * energy left, with the digits of the HUD's sheet.
 */
void bossGfxSetBonus(const tBitMap *pHudSheet, ULONG ulVictory, ULONG ulEnergy);

/* Starts the layer's frame, without a boss too */
void bossGfxBegin(void);
void bossGfxEnd(void);

#endif

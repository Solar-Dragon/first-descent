/*
 * Amika's message in the strip under the HUD, which the boss's health bar takes
 * over: the word AMIKA and one line of text, in the drones' playfield. The lines
 * are all made when the game starts, so that a frame only has a copy to do.
 */
#ifndef AMIKAGFX_H
#define AMIKAGFX_H

#include <ace/types.h>

/* Rows of the strip, at the top of the playfield */
#define AMIKA_ROWS 9

void amikaGfxCreate(void);
void amikaGfxDestroy(void);

/* The layer has been emptied */
void amikaGfxReset(void);

/*
 * Draws amikaGet() into the hidden buffer, or takes the last message away;
 * after everything else in the layer. isBarShown: the strip is about to be
 * drawn over as a whole, so there is nothing to take away.
 */
void amikaGfxDraw(UBYTE isBarShown);

#ifdef AUTOPILOT
/* Rows at the top of the hidden buffer which hold a message, 0 for none */
UWORD amikaGfxGetRows(void);
#endif

#endif

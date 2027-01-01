/*
 * The drones' playfield, and the boss's. It never scrolls: two screen buffers,
 * in each of which what moves is cleared and drawn anew for its frame.
 */
#ifndef LAYER_H
#define LAYER_H

#include <ace/utils/bitmap.h>

#define LAYER_DRONE_HEIGHT 28
#define LAYER_DRONE_WIDTH 32
#define LAYER_PANEL_ROWS 12 /* of the playfield, see layerGetTouchedWords() */

/* The buffer to be shown first; call layerCreate() before displayCreate() */
const tBitMap *layerCreate(void);

void layerDestroy(void);

/*
 * A picture without a mask which replaces what is below it: interleaved, 4
 * bitplanes, uwSrcWords words a line. uwHeight rows from pSrc go to (wX, wY) of
 * the playfield; what is above the buffer is cut off. The picture has ubMargin
 * empty pixels on every side: while it moves by no more than that, its copy
 * wipes the last one out and nothing needs clearing.
 */
typedef struct tLayerCopy {
	const UBYTE *pSrc;
	UWORD uwSrcWords;
	WORD wX, wY;
	UWORD uwHeight;
	UBYTE ubMargin;
} tLayerCopy;

/*
 * Starts the hidden buffer's frame: clears what was drawn into it, except where
 * one of the copies replaces it anyway, and draws the copies (two at most). Before
 * any layerDraw().
 */
void layerBegin(const tLayerCopy *pCopies, UBYTE ubCount);

/*
 * Draws a drone into the hidden buffer. pFrame and pMask point to an
 * interleaved 4 bitplane picture, of which the top uwHeight rows are drawn, at
 * most LAYER_DRONE_HEIGHT; wY is relative to the playfield and may put the
 * drone partly above or below it.
 */
void layerDraw(
	const UBYTE *pFrame, const UBYTE *pMask, WORD wX, WORD wY, UWORD uwHeight
);

/* The same for a picture uwSrcWords wide, within the buffer from top to bottom */
void layerDrawWide(
	const UBYTE *pFrame, const UBYTE *pMask, UWORD uwSrcWords, WORD wX, WORD wY,
	UWORD uwHeight
);

/*
 * A spark of 2x2 pixels, or of one with isSmall, in colour ubColor at (wX, wY)
 * of the playfield, written by the CPU; there have to be no blits running over
 * it. Call after layerBegin() and before the drones, which then cover it.
 * Nothing is drawn off the screen or into the panel's rows. layerBegin() takes
 * it away again.
 */
void layerSpark(WORD wX, WORD wY, UBYTE ubColor, UBYTE isSmall);

/*
 * The panel: a strip at the top of the playfield which stays in a buffer until
 * drawn anew. Which buffer is the hidden one, has anything been cleared or drawn
 * in its top uwHeight rows in this frame, and a plain copy of whole words.
 */
UBYTE layerGetBack(void);
UBYTE layerIsTouched(UWORD uwHeight);
/*
 * The words, a bit each from the left, of the top LAYER_PANEL_ROWS rows in which
 * anything has been cleared or drawn in this frame: to repair only those
 */
ULONG layerGetTouchedWords(void);
void layerPanelCopy(
	const UBYTE *pSrc, UWORD uwSrcWords, UWORD uwWordX, UWORD uwWords,
	UWORD uwHeight, UWORD uwFirstMask, UWORD uwLastMask
);
/* pSrc 0 clears the panel's words */

/* The buffer on screen, after the copProcessBlocks() which follows layerShow() */
tBitMap *layerGetShown(void);

/* Empties both buffers, while nothing of them is to be seen */
void layerReset(void);

#ifdef AUTOPILOT
/* Words of the hidden buffer with pixels which nothing drawn accounts for */
ULONG layerFindLeftovers(UWORD uwPanelHeight);
#endif

/* Puts the hidden buffer on screen with the next copProcessBlocks(). */
void layerShow(void);

#endif

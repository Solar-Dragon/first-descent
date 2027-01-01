/* The drop module: one attached pair of 32 px wide AGA sprites. */
#ifndef MODULE_H
#define MODULE_H

#include <ace/utils/extview.h>

/*
 * Height of the pictures: the mech in the top MODULE_SIZE lines, below it what
 * trails from it short of energy, see tools/gen_art.py
 */
#define MODULE_PICTURE_HEIGHT 44

typedef enum tModuleFrame {
	MODULE_FRAME_IDLE,
	MODULE_FRAME_THRUST,
	MODULE_FRAME_BOOM_1,
	MODULE_FRAME_BOOM_2,
	MODULE_FRAME_BOOM_3,
	MODULE_FRAME_LOW_1, /* short of energy, the two in turn */
	MODULE_FRAME_LOW_2,
	MODULE_FRAME_COUNT
} tModuleFrame;

void moduleCreate(const tView *pView);
void moduleDestroy(void);

/*
 * Moves the displayed sprite. Call right after copProcessBlocks(), so that the
 * headers of the published bitmaps are written before the next frame starts.
 */
void moduleMove(WORD wX, WORD wY);

/* Chooses the picture to be published by the next copProcessBlocks(). */
void moduleSetFrame(tModuleFrame eFrame, UBYTE isVisible);

#endif

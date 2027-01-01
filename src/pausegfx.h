/*
 * The pause's menu, a box in the middle of the drones' playfield, drawn into the
 * buffer on screen. What was there is kept and put back, so the flight goes on
 * with both buffers as they were.
 */
#ifndef PAUSEGFX_H
#define PAUSEGFX_H

#include <ace/types.h>

void pauseGfxCreate(void);
void pauseGfxDestroy(void);

void pauseGfxShow(UBYTE isQuitChosen);
void pauseGfxSelect(UBYTE isQuitChosen);
void pauseGfxHide(void);

#endif

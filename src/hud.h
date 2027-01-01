/* Status line: energy bar, lives, shot level and score. */
#ifndef HUD_H
#define HUD_H

#include <ace/managers/viewport/simplebuffer.h>

/* Returns the HUD's buffer, for displayCreate() */
const tSimpleBufferManager *hudCreate(tVPort *pVPort);
void hudDestroy(void);
/* ubLevel counts from 0 */
/* The loaded picture of the HUD's parts, digits included */
const tBitMap *hudGetSheet(void);

void hudUpdate(UWORD uwEnergy, ULONG ulScore, UBYTE ubLives, UBYTE ubLevel);

#endif

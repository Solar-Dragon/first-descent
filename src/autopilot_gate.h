/*
 * The unattended test's gate scenario, chosen by a file "gate.txt" next to the
 * executable: "SEED c" checks the screen buffers against the map after the
 * gates' changes and stops at places to be photographed, "SEED m" only flies,
 * to measure the frames, "SEED d" also fires straight at each lock 0.7 s after
 * the gate is in full view, as the host proof does. The seed fixes the sector and with it the widths of
 * the gates.
 *
 * A life is lost in every part of the sector, each gate is destroyed with the
 * next shot level, the second one is flown into first, and at the end the
 * flight goes on to the boss. Everything is noted in autopilot.log.
 */
#ifndef AUTOPILOT_GATE_H
#define AUTOPILOT_GATE_H

#ifdef AUTOPILOT

#include "autopilot.h"

/* Reads the file */
void autopilotGateLoad(void);
UBYTE autopilotGateIsOn(void);
/* The sector's seed, 0 for a random one */
ULONG autopilotGateSeed(void);
tAutopilotAction autopilotGateProcess(const tAutopilotView *pView, tInput *pInput);
const char *autopilotGateSnapName(void);
/* Compares both buffers of the screen with the map; the totals so far */
void autopilotCheckBuffers(const tTileBufferManager *pTiles, UWORD uwCameraY);
void autopilotCheckResult(ULONG *pChecks, ULONG *pWrong);
/* Where AUTOPILOT_JUMP leads and the shot level to have there */
void autopilotGateJump(LONG *pCameraY, WORD *pModuleX, UBYTE *pLevel);

#endif /* AUTOPILOT */
#endif

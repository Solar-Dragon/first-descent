/*
 * The unattended test's turret scenario, chosen by a file "turret.txt" next to
 * the executable: "SEED SECTOR MODE".
 *   c  checks the screen buffers against the map and stops at every look of a
 *      turret on the left and on the right wall to be photographed: each is
 *      waited for, shot down, and looked at again after a lost life
 *   m  flies the whole sector with endless lives, to measure the frames
 *   w  the forced worst case at the turrets, their tiles changing all the time
 * Everything is noted in autopilot.log.
 */
#ifndef AUTOPILOT_TURRET_H
#define AUTOPILOT_TURRET_H

#ifdef AUTOPILOT

#include "autopilot.h"

/* Reads the file */
void autopilotTurretLoad(void);
/* The raster lines a turret's look ahead has taken */
void autopilotOnTurretLook(UWORD uwLines);
UBYTE autopilotTurretIsOn(void);
UBYTE autopilotTurretIsStress(void);
/* Nothing hurts, so that the flight gets where it is to go */
UBYTE autopilotTurretIsSafe(void);
/* The sector's seed, 0 for a random one, and its number from 0 */
ULONG autopilotTurretSeed(void);
UWORD autopilotTurretSector(void);
tAutopilotAction autopilotTurretProcess(const tAutopilotView *pView, tInput *pInput);
const char *autopilotTurretSnapName(void);
/* Where AUTOPILOT_JUMP leads and the shot level to have there */
void autopilotTurretJump(LONG *pCameraY, WORD *pModuleX, UBYTE *pLevel);

#endif /* AUTOPILOT */
#endif

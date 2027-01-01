/*
 * A part of the boss scenario, "boss.txt" starting with "l": lives run out for
 * real. Games with Escape in the warning, the fight and the boss's death, one
 * lost by a wall in the arrival and twice the flame, one by energy; each new
 * game is checked to start clean. The game which is to see the boss die has
 * endless lives.
 */
#ifndef AUTOPILOT_LOSE_H
#define AUTOPILOT_LOSE_H

#ifdef AUTOPILOT

#include "autopilot.h"

/* *pSnap is the name of the picture for AUTOPILOT_SNAP */
tAutopilotAction autopilotLoseProcess(
	const tAutopilotView *pView, tInput *pInput, const char **pSnap
);
void autopilotLoseOnStart(void);
UWORD autopilotLoseGame(void); /* of the running or last one, from 1 */
/* The game which has to reach the boss's death costs no lives */
UBYTE autopilotLoseIsEndless(void);
/* A picture to be taken of the title or Game Over */
void autopilotSnapFile(const char *szName, UWORD uwIndex);

#endif /* AUTOPILOT */
#endif

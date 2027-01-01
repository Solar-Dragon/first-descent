/*
 * The unattended test's boss scenario, chosen by a file "boss.txt" next to the
 * executable: it flies the end of a sector into the cavern, fights the boss,
 * loses a life there, wins, flies on and fights the second one. The word in the
 * file: "fight" measures the frames, "stress" does so with everything at once,
 * "check" looks for left over pixels and for a seam after the cavern's loop,
 * "snap" stops at places to be photographed and names each in a file. A digit
 * in the file starts every game at that sector, counted from 0, to reach its
 * boss at once; "lose" takes it too.
 */
#ifndef AUTOPILOT_BOSS_H
#define AUTOPILOT_BOSS_H

#ifdef AUTOPILOT

#include "autopilot.h"

/* Reads the file; without it the long script of autopilot.c runs */
void autopilotBossLoad(void);
UBYTE autopilotBossIsOn(void);
/* The sector a game starts at */
UWORD autopilotBossSector(void);
/* The work of a measured frame, to tell where the long ones are */
void autopilotBossOnFrame(UWORD uwLines);
UBYTE autopilotBossIsLose(void);
/* Where the module's centre is to go in the fight */
WORD autopilotBossTarget(const tAutopilotView *pView);
tAutopilotAction autopilotBossProcess(const tAutopilotView *pView, tInput *pInput);

/* Of autopilot.c */
void autopilotLog(const char *szLine);
void autopilotLogPhase(const char *szName);
WORD autopilotDodge(const tAutopilotView *pView, WORD wTarget, WORD wMin, WORD wMax);
/* The way through the tunnel, clear of walls and drones */
WORD autopilotTunnelTarget(const tAutopilotView *pView);
void autopilotQuit(void);

#endif /* AUTOPILOT */
#endif

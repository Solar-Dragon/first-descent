/*
 * The unattended test of the pause, chosen by a file "pause.txt" next to the
 * executable, on top of any other scenario: "pause" interrupts the flight with
 * the pause at several places, "none" is the control run without it. Both use
 * the same seed and note the state of the game every 100 frames of flight in
 * pause.log: the two files must hold the same lines starting with "f=".
 */
#ifndef AUTOPILOT_PAUSE_H
#define AUTOPILOT_PAUSE_H

#ifdef AUTOPILOT

#include <ace/types.h>

UBYTE autopilotPauseIsOn(void);
/* The first sector's seed, 0 without the file */
ULONG autopilotPauseSeed(void);
/*
 * The controls of the pause in one frame, see pause.h; once a frame of the
 * flight, crashes included, and once a frame of the pause.
 */
UBYTE autopilotPauseInput(UBYTE isPaused, UBYTE isCrashing);
/*
 * The state of the game: of a frame of the flight (which may note it), at the
 * pause's start and after it.
 */
void autopilotPauseState(UBYTE isPaused, UBYTE wasPaused, const char *szState);
void autopilotPauseWrite(void);

#endif /* AUTOPILOT */
#endif

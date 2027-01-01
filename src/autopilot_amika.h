/*
 * Watches Amika's messages in the unattended test build: counts them, checks
 * that none is shown with the boss's bar, and with a file "amika.txt" next to
 * the executable has the first of every occasion photographed.
 */
#ifndef AUTOPILOT_AMIKA_H
#define AUTOPILOT_AMIKA_H

#ifdef AUTOPILOT

#include <ace/types.h>

/* Once a frame of flight, after its drawing; returns whether to snap now */
UBYTE autopilotAmikaProcess(void);
/* The name of the picture asked for, 0 when the next snap is not Amika's */
const char *autopilotAmikaSnapName(void);
/* The line of the log */
void autopilotAmikaStats(char *szLine);

#endif /* AUTOPILOT */
#endif

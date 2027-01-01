/*
 * The unattended test's table scenario, chosen by a file "scores.txt" next to
 * the executable. "g" plays one game, enters the initials after Game Over,
 * watches the table and the title take turns and quits; "v" only watches the
 * title until the table has been shown, and quits. In other scenarios the
 * initials are confirmed as offered.
 */
#ifndef AUTOPILOT_SCORES_H
#define AUTOPILOT_SCORES_H

#ifdef AUTOPILOT

#include "autopilot.h"

UBYTE autopilotScoresIsOn(void);
/* Like autopilotTitle(), autopilotProcess() and autopilotGameOver() */
UBYTE autopilotScoresTitle(tInput *pInput);
tAutopilotAction autopilotScoresFly(const tAutopilotView *pView, tInput *pInput);
UBYTE autopilotScoresGameOver(tInput *pInput);
/* Input of one frame of entering the initials, in every scenario */
void autopilotScoresEntry(tInput *pInput);

#endif /* AUTOPILOT */
#endif

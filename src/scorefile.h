/*
 * The table of best results on the disk, "scores.dat" next to the program. No
 * requester of the system is ever shown.
 */
#ifndef SCOREFILE_H
#define SCOREFILE_H

#include <ace/types.h>
#include "scores.h"

/* Fills the table from the disk, or with the default one. Needs the system. */
void scoreFileLoad(tScores *pScores);

/*
 * Writes the table and returns whether it is on the disk. The old file stays
 * until the new one is complete. Call with the system unused: it is used for the
 * time of the write, after which the keys held are forgotten.
 */
UBYTE scoreFileSave(const tScores *pScores);

#endif

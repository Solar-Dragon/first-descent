/*
 * The best results on the screen: entering the initials of a new one, and the
 * table, which takes turns with the title picture. Both are drawn in a panel
 * over the title picture.
 */
#ifndef HISCORE_H
#define HISCORE_H

#include <ace/types.h>
#include "input.h"
#include "picture.h"

/* Loads the table; call while the system is in use */
void hiscoreCreate(tPicture *pTitle);
void hiscoreDestroy(void);

UBYTE hiscoreQualifies(ULONG ulScore);

/* The table's first place, or the given result if that is higher */
ULONG hiscoreBest(ULONG ulResult);

/* LOADING in place of PRESS FIRE on the title, until pictureShow() */
void hiscoreLoading(void);

/* Shows the screen for the initials of a result which qualifies */
void hiscoreEntryStart(ULONG ulScore, UWORD uwSector);
/*
 * One frame of it, with the held joystick or cursor keys; typed keys are read
 * here. Returns 1 once the name is in the table: then it is on the screen and
 * hiscoreSave() follows.
 */
UBYTE hiscoreEntryProcess(const tInput *pInput, UBYTE isFinish);
/* Writes the table. Takes a while on a floppy and forgets the keys held. */
void hiscoreSave(void);

/*
 * In place of PRESS FIRE on the title, over the picture and the table alike:
 * asks for a second Escape, or puts PRESS FIRE back. Nothing while not shown
 * and asked to hide.
 */
void hiscoreQuitPrompt(UBYTE isShown);

/*
 * The title is about to be shown: with the picture, or with the table and the
 * result just entered marked.
 */
void hiscoreTitleStart(UBYTE isTable);
/* Once a frame of the title, before pictureProcess() waits for the next */
void hiscoreTitleProcess(void);

#endif

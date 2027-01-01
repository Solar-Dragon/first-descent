/*
 * Entering three initials with a joystick or keys. Plain C with no Amiga
 * dependencies.
 */
#ifndef NAMEENTRY_H
#define NAMEENTRY_H

#include <stdint.h>
#include "scores.h"

/* Controls held in a frame */
#define NAME_UP 1
#define NAME_DOWN 2
#define NAME_NEXT 4  /* right, fire, space, return */
#define NAME_BACK 8  /* left, backspace */

/* Frames a held up or down waits before it repeats, and between repeats */
#define NAME_REPEAT_DELAY 20
#define NAME_REPEAT_PERIOD 6

typedef struct tNameEntry {
	char szName[SCORES_NAME_LENGTH + 1];
	uint8_t ubPos;
	uint8_t isDone;
	uint8_t ubHeld; /* of the last frame */
	uint8_t ubWait; /* frames to the next repeat */
} tNameEntry;

/* Whether a character may be part of a name: A-Z, 0-9 and the space */
uint8_t nameEntryIsChar(char c);

/* Controls held at the start do nothing until released */
void nameEntryStart(tNameEntry *pEntry, const char *szDefault);

/* One frame. Returns whether the picture of the entry has changed. */
uint8_t nameEntryProcess(tNameEntry *pEntry, uint8_t ubHeld);

/*
 * A typed character, small letters too: it goes to the cursor's place, which
 * moves on. Returns whether it was one a name can have.
 */
uint8_t nameEntryType(tNameEntry *pEntry, char c);

#endif

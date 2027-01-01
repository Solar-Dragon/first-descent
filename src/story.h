/*
 * The screens of the story (#14): their words and when one gives way to the
 * next. Screens 1-3 introduce the first game after the program starts, screen 4
 * follows the first beaten boss of every game. Plain C with no Amiga
 * dependencies; drawing is in storygfx.c.
 */
#ifndef STORY_H
#define STORY_H

#include <stdint.h>

#define STORY_SCREENS 4
#define STORY_INTRO_LAST 2  /* the intro is screens 0-2 */
#define STORY_AFTER_BOSS 3
#define STORY_LINES 2
/* A screen gives way by itself after 8 s */
#define STORY_SCREEN_FRAMES 400
/* and to a press only after half a second: a player tapping fire is not to skip it */
#define STORY_MIN_FRAMES 25

typedef enum tStoryEvent {
	STORY_NOTHING,
	STORY_NEXT, /* show the screen ubScreen */
	STORY_END
} tStoryEvent;

typedef struct tStory {
	uint8_t ubScreen, ubLast;
	uint8_t isFireFree; /* fire has been seen released */
	uint16_t uwFrames;  /* of the screen */
} tStory;

const char *storyLine(uint8_t ubScreen, uint8_t ubLine);

void storyStart(tStory *pStory, uint8_t ubFirst, uint8_t ubLast);

/*
 * One frame, with the controls as the pause takes them (pause.h): a press of
 * fire, of P or of another key goes to the next screen, Escape ends them all.
 * Fire held from before does nothing until it has been released.
 */
tStoryEvent storyUpdate(tStory *pStory, uint8_t ubInput);

#endif

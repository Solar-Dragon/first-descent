/*
 * The decisions of the pause and of Escape on the title: what a press does and
 * when it counts. Plain C with no Amiga dependencies; the times are in vertical
 * blanks, 50 a second. Drawing is in pausegfx.c and hiscore.c.
 */
#ifndef PAUSE_H
#define PAUSE_H

#include <stdint.h>

/* A further Escape counts only this long after the one before: not by mashing */
#define ESCAPE_GAP_VBLANKS 25
/* How long the title asks for the second Escape */
#define QUIT_PROMPT_VBLANKS 150

/* The controls of a frame: the first four are held, the others new presses */
#define PAUSE_UP 1
#define PAUSE_DOWN 2
#define PAUSE_FIRE 4   /* of the joystick or the space bar */
#define PAUSE_FIRE2 8  /* the joystick's second button */
#define PAUSE_ESCAPE 16
#define PAUSE_P 32
#define PAUSE_KEY 64   /* any other key which the flight does not use */

typedef enum tPauseEvent {
	PAUSE_NOTHING,
	PAUSE_BEGIN,
	PAUSE_SELECT, /* the other item of the menu */
	PAUSE_RESUME,
	PAUSE_QUIT    /* to the title */
} tPauseEvent;

typedef struct tPause {
	uint32_t ulEscape;     /* of the last Escape */
	uint8_t isPaused;
	uint8_t isQuitChosen;  /* in the menu */
	uint8_t isEscaped;     /* an Escape has been pressed in this pause */
	uint8_t isFire2Free;   /* the second button has been seen released */
	uint8_t ubHeld;        /* of the frame before */
	uint8_t ubBlocked;     /* held since the menu, not for the flight */
} tPause;

/* A new game */
void pauseReset(tPause *pPause);

/*
 * One frame of the flight or of the pause. isAllowed: the flight can be paused
 * now, it cannot during the explosion of a lost life.
 */
tPauseEvent pauseUpdate(
	tPause *pPause, uint8_t ubInput, uint8_t isAllowed, uint32_t ulNow
);

/*
 * The controls for a frame of the flight: fire, up and down still held from the
 * menu are taken out until released.
 */
uint8_t pauseFilter(tPause *pPause, uint8_t ubInput);

/*
 * For a screen where one Escape already does something, as entering a name:
 * whether this new press counts, coming long enough after the last one, on that
 * screen or before it. *pLast is kept up to date.
 */
uint8_t escapeCounts(uint32_t *pLast, uint32_t ulNow);

typedef enum tPromptEvent {
	PROMPT_NOTHING,
	PROMPT_SHOW,
	PROMPT_HIDE,
	PROMPT_QUIT
} tPromptEvent;

typedef struct tQuitPrompt {
	uint32_t ulShown, ulEscape;
	uint8_t isShown;
} tQuitPrompt;

/* One frame of the title; isEscape: newly pressed */
tPromptEvent quitPromptUpdate(
	tQuitPrompt *pPrompt, uint8_t isEscape, uint32_t ulNow
);

#endif

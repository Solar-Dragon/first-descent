/*
 * Amika's short messages during flight: the texts, which one is said, which
 * occasion may interrupt which and for how long it stays. Plain C with no Amiga
 * dependencies; drawing is in amikagfx.c.
 */
#ifndef AMIKA_H
#define AMIKA_H

#include <stdint.h>

/*
 * In the order of priority: a message interrupts only one of a lower occasion,
 * otherwise it is dropped, never queued.
 */
typedef enum tAmikaOccasion {
	AMIKA_FORMATION, /* a whole formation shot down */
	AMIKA_GATE,      /* a gate destroyed */
	AMIKA_START,     /* a new game */
	AMIKA_VICTORY,   /* over a boss */
	AMIKA_LIFE,      /* the flight goes on after a lost life */
	AMIKA_LOW,       /* energy */
	AMIKA_BOSS,      /* a boss arrives */
	AMIKA_OCCASIONS
} tAmikaOccasion;

/* Occasions below this one are ordinary and keep a pause */
#define AMIKA_ORDINARY_END AMIKA_START

#define AMIKA_FRAMES 125      /* 2.5 s */
/* Over before the boss's health bar takes the strip, at a retry too */
#define AMIKA_BOSS_FRAMES 90
#define AMIKA_PAUSE 400       /* 8 s of silence before an ordinary message */
#define AMIKA_LOW_PAUSE 500   /* between two warnings of low energy */

#define AMIKA_TEXT_MAX 30
#define AMIKA_NONE (-1)

/* A new game: nothing is shown, nothing waited for. The last texts are kept. */
void amikaNewGame(uint32_t ulSeed);
/* Takes the message away, after a crash */
void amikaDrop(void);
/* Returns whether the occasion gets its message */
uint8_t amikaSay(tAmikaOccasion eOccasion);
/*
 * Every frame in which energy is drained: warns as it gets low, once, or again
 * after it has been refilled.
 */
void amikaEnergy(uint8_t isLow);
/* One frame. isBlocked: the boss's bar holds the strip, the message is gone. */
void amikaUpdate(uint8_t isBlocked);

/* The message to show, AMIKA_NONE for none */
int8_t amikaGet(void);
uint8_t amikaGetCount(void);
const char *amikaGetText(uint8_t ubMessage);
tAmikaOccasion amikaGetOccasion(uint8_t ubMessage);

#endif

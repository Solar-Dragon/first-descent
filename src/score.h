/*
 * The score of the running game, points as in config.h. Plain C with no Amiga
 * dependencies.
 */
#ifndef SCORE_H
#define SCORE_H

#include <stdint.h>

#define SCORE_DIGITS 6
#define SCORE_MAX 999999

void scoreReset(void);

/* Stops at SCORE_MAX */
void scoreAdd(uint32_t ulPoints);

/*
 * uwPixels of tunnel reached for the first time in this game, flown at uwSpeed
 * (8.8 pixels per frame). Returns the points they are worth.
 */
uint16_t scoreFly(uint16_t uwPixels, uint16_t uwSpeed);

uint32_t scoreGet(void);

/* The SCORE_DIGITS decimal digits of a score, highest first, without division */
void scoreDigits(uint32_t ulScore, uint8_t *pDigits);

#endif

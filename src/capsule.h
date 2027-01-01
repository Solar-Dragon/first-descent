/*
 * The upgrade capsule left by a formation shot down completely, the number of
 * its bonus points and the rules of the shot levels. Plain C with no Amiga dependencies; drawing is in
 * enemygfx.c.
 */
#ifndef CAPSULE_H
#define CAPSULE_H

#include <stdint.h>

typedef struct tCapsule {
	uint8_t ubTimer; /* frames left, 0: there is none */
	int16_t wX;      /* centre */
	int32_t lY;      /* centre in the map, 8.8 */
} tCapsule;

/* The number shown where a formation has been completed */
typedef struct tBonus {
	uint8_t ubTimer; /* frames left, 0: there is none */
	int16_t wX;      /* centre */
	int16_t wY;      /* top on the screen, 8.8 */
} tBonus;

/* Removes the capsule and the bonus number; pRock as for wavePlan(), valid while in use. */
void capsuleReset(const uint32_t *pRock);

/*
 * A capsule centred on (wX, map row lY). There is only one: while it is there,
 * another one earned does not move it, it gets the full time again.
 */
void capsuleDrop(int16_t wX, int32_t lY);

/* One frame: lCameraY and uwScroll as for enemiesUpdate(). */
void capsuleUpdate(int32_t lCameraY, uint16_t uwScroll);

/* Does the module at (wPlayerX, camera position) pick it up? Removes it. */
uint8_t capsuleCollect(int16_t wPlayerX, int32_t lCameraY);

/* The camera has jumped by lDy map pixels */
void capsuleShift(int32_t lDy);

const tCapsule *capsuleGet(void);

/*
 * Shows the bonus number above (wX, map row lY), the centre of the last drone,
 * and clear of the capsule; call after capsuleDrop(). It rises slowly and
 * capsuleUpdate() runs its time.
 */
void capsuleShowBonus(int16_t wX, int32_t lY, int32_t lCameraY);

const tBonus *capsuleGetBonus(void);

/* Not there, or in the dark half of its final blinking */
uint8_t capsuleIsVisible(void);

/*
 * Effect of a capsule: the next shot level, or energy at the highest one.
 * Levels count from 0.
 */
void capsuleTake(uint8_t *pLevel, uint16_t *pEnergy);

/* A lost life takes one level */
static inline uint8_t levelAfterCrash(uint8_t ubLevel) {
	return ubLevel ? ubLevel - 1 : 0;
}

#endif

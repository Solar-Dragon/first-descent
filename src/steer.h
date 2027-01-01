/*
 * The module's sideways movement, shared by the game and by the test which
 * proves that the boss's attacks can be avoided. Plain C.
 */
#ifndef STEER_H
#define STEER_H

#include <stdint.h>
#include "config.h"

/* One frame: position and speed are 8.8, iWay is -1 left, 1 right or 0 */
static inline void steerSideways(int32_t *pX, int32_t *pSpeed, int iWay) {
	int32_t lTarget = 0, lStep = SIDE_BRAKE;
	if(iWay) {
		lTarget = iWay < 0 ? -SIDE_MAX : SIDE_MAX;
		/* Turning around is as quick as braking */
		lStep = (*pSpeed * lTarget < 0) ? SIDE_BRAKE + SIDE_ACCEL : SIDE_ACCEL;
	}
	if(*pSpeed < lTarget) {
		*pSpeed = *pSpeed + lStep < lTarget ? *pSpeed + lStep : lTarget;
	}
	else {
		*pSpeed = *pSpeed - lStep > lTarget ? *pSpeed - lStep : lTarget;
	}
	*pX += *pSpeed;
}

#endif

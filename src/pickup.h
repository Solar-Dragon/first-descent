/*
 * Energy cells which shot down minions leave: they fall down the screen and are
 * collected by touching. Plain C with no Amiga dependencies.
 */
#ifndef PICKUP_H
#define PICKUP_H

#include <stdint.h>

#define PICKUP_MAX 2
#define PICKUP_SIZE 20 /* of its picture, for collecting */

typedef struct tPickup {
	uint8_t isActive;
	int16_t wX;  /* centre */
	int32_t lY;  /* centre on the screen, 8.8 */
} tPickup;

void pickupReset(void);

/* Nothing happens when PICKUP_MAX of them already fall */
void pickupDrop(int16_t wX, int16_t wY);

void pickupUpdate(void);

/* Removes those the module at wPlayerX touches and returns how many */
uint8_t pickupCollect(int16_t wPlayerX);

const tPickup *pickupGet(uint8_t ubIdx);

#endif

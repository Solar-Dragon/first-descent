#include "pickup.h"
#include <string.h>
#include "config.h"

#define FALL 0x140 /* 8.8 pixels per frame */

static tPickup s_pPickups[PICKUP_MAX];

void pickupReset(void) {
	memset(s_pPickups, 0, sizeof(s_pPickups));
}

void pickupDrop(int16_t wX, int16_t wY) {
	for(uint8_t i = 0; i < PICKUP_MAX; ++i) {
		tPickup *pPickup = &s_pPickups[i];
		if(!pPickup->isActive) {
			pPickup->isActive = 1;
			pPickup->wX = wX;
			pPickup->lY = (int32_t)wY << 8;
			return;
		}
	}
}

void pickupUpdate(void) {
	for(uint8_t i = 0; i < PICKUP_MAX; ++i) {
		tPickup *pPickup = &s_pPickups[i];
		if(pPickup->isActive) {
			pPickup->lY += FALL;
			if((pPickup->lY >> 8) > PLAY_HEIGHT + PICKUP_SIZE / 2) {
				pPickup->isActive = 0;
			}
		}
	}
}

uint8_t pickupCollect(int16_t wPlayerX) {
	uint8_t ubCount = 0;
	int16_t wReach = (PICKUP_SIZE + MODULE_SIZE) / 2;
	for(uint8_t i = 0; i < PICKUP_MAX; ++i) {
		tPickup *pPickup = &s_pPickups[i];
		int16_t wDx = pPickup->wX - (wPlayerX + MODULE_SIZE / 2);
		int16_t wDy = (int16_t)(pPickup->lY >> 8) - (MODULE_SCREEN_Y + MODULE_SIZE / 2);
		if(pPickup->isActive && wDx > -wReach && wDx < wReach && wDy > -wReach && wDy < wReach) {
			pPickup->isActive = 0;
			++ubCount;
		}
	}
	return ubCount;
}

const tPickup *pickupGet(uint8_t ubIdx) {
	return &s_pPickups[ubIdx];
}

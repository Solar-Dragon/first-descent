#include "capsule.h"
#include "config.h"
#include "tunnel.h"

#define HALF (CAPSULE_SIZE / 2)
#define BONUS_RISE 0x80 /* 8.8 pixels per frame */
#define BONUS_BESIDE 30 /* sideways from the capsule */
#define LOOK_AHEAD 128 /* rows above it which scroll down to it */
#define FLOOR_Y (MODULE_SCREEN_Y + MODULE_SIZE / 2) /* goes no lower */

static const uint32_t *s_pRock;
static tCapsule s_sCapsule;
static tBonus s_sBonus;

void capsuleReset(const uint32_t *pRock) {
	s_pRock = pRock;
	s_sCapsule.ubTimer = 0;
	s_sBonus.ubTimer = 0;
}

/* Rock columns of map rows lTop..lBottom */
static uint32_t rockBetween(int32_t lTop, int32_t lBottom) {
	uint32_t ulRock = 0;
	for(int32_t y = (lTop < 0 ? 0 : lTop) / TUNNEL_TILE_SIZE; y <= lBottom / TUNNEL_TILE_SIZE; ++y) {
		ulRock |= s_pRock[y];
	}
	return ulRock;
}

/* The columns under pixels wFrom..wTo */
static uint32_t columns(int16_t wFrom, int16_t wTo) {
	return ((2uL << (wTo / TUNNEL_TILE_SIZE)) - 1) & ~((1uL << (wFrom / TUNNEL_TILE_SIZE)) - 1);
}

/*
 * The centre nearest to wX where the capsule is clear of the columns ulRock,
 * reached without passing through the columns ulWall. Returns -1 if none.
 */
static int16_t findClear(uint32_t ulRock, uint32_t ulWall, int16_t wX) {
	int16_t wBest = -1, wBestDistance = 0x7FFF;
	for(uint8_t c = 0; c < TUNNEL_COLS; ++c) {
		if(ulRock & (1uL << c)) {
			continue;
		}
		int16_t wLeft = c * TUNNEL_TILE_SIZE + HALF;
		while(c + 1 < TUNNEL_COLS && !(ulRock & (1uL << (c + 1)))) {
			++c;
		}
		int16_t wRight = (c + 1) * TUNNEL_TILE_SIZE - HALF;
		if(wRight < wLeft) {
			continue;
		}
		int16_t wNearest = wX < wLeft ? wLeft : wX > wRight ? wRight : wX;
		int16_t wDistance = wNearest > wX ? wNearest - wX : wX - wNearest;
		if(
			wDistance < wBestDistance &&
			!(ulWall & columns(wNearest < wX ? wNearest : wX, wNearest < wX ? wX : wNearest))
		) {
			wBestDistance = wDistance;
			wBest = wNearest;
		}
	}
	return wBest;
}

/* Sideways towards room which stays open, never into rock */
static void steerClear(void) {
	int32_t lY = s_sCapsule.lY >> 8;
	uint32_t ulHere = rockBetween(lY - HALF, lY + HALF - 1);
	int16_t wTarget = -1;
	for(int16_t wAhead = LOOK_AHEAD; wTarget < 0 && wAhead >= 0; wAhead -= LOOK_AHEAD / 4) {
		wTarget = findClear(
			rockBetween(lY - HALF - wAhead, lY + HALF - 1), wAhead ? ulHere : 0,
			s_sCapsule.wX
		);
	}
	if(wTarget >= 0) {
		int16_t wStep = wTarget - s_sCapsule.wX;
		wStep = wStep > CAPSULE_SIDE ? CAPSULE_SIDE : wStep < -CAPSULE_SIDE ? -CAPSULE_SIDE : wStep;
		s_sCapsule.wX += wStep;
	}
	/* The rows it now covers may have changed under it: then out at once */
	if(ulHere & columns(s_sCapsule.wX - HALF, s_sCapsule.wX + HALF - 1)) {
		int16_t wClear = findClear(ulHere, 0, s_sCapsule.wX);
		if(wClear >= 0) {
			s_sCapsule.wX = wClear;
		}
	}
}

void capsuleDrop(int16_t wX, int32_t lY) {
	if(!s_sCapsule.ubTimer) {
		s_sCapsule.wX = wX;
		s_sCapsule.lY = lY << 8;
		steerClear();
	}
	s_sCapsule.ubTimer = CAPSULE_FRAMES;
}

void capsuleShowBonus(int16_t wX, int32_t lY, int32_t lCameraY) {
	int16_t wY = lY - lCameraY - BONUS_GAP - BONUS_HEIGHT / 2;
	if(s_sCapsule.ubTimer) {
		int16_t wCapsuleY = (s_sCapsule.lY >> 8) - lCameraY;
		int16_t wDx = wX - s_sCapsule.wX;
		/* Over it, or so close that they would cover each other */
		if(
			wDx > -CAPSULE_SIZE && wDx < CAPSULE_SIZE &&
			wY > wCapsuleY - BONUS_GAP - BONUS_HEIGHT && wY < wCapsuleY + CAPSULE_SIZE / 2
		) {
			wY = wCapsuleY - BONUS_GAP - BONUS_HEIGHT / 2;
		}
		/* No room above at the top of the screen: beside it */
		if(wY < 0 && wCapsuleY < BONUS_GAP + BONUS_HEIGHT) {
			wX = s_sCapsule.wX + (s_sCapsule.wX < 160 ? BONUS_BESIDE : -BONUS_BESIDE);
			wY = wCapsuleY - BONUS_HEIGHT / 2;
		}
	}
	s_sBonus.ubTimer = BONUS_FRAMES;
	s_sBonus.wX = wX;
	s_sBonus.wY = (wY > 0 ? wY : 0) << 8;
}

static void updateBonus(void) {
	if(s_sBonus.ubTimer) {
		--s_sBonus.ubTimer;
		s_sBonus.wY = s_sBonus.wY > BONUS_RISE ? s_sBonus.wY - BONUS_RISE : 0;
	}
}

void capsuleUpdate(int32_t lCameraY, uint16_t uwScroll) {
	updateBonus();
	if(!s_sCapsule.ubTimer || !--s_sCapsule.ubTimer) {
		return;
	}
	/* The tunnel moves down by uwScroll, the capsule by a part of that */
	s_sCapsule.lY -= (int32_t)uwScroll * (256 - CAPSULE_FALL);
	int32_t lFloor = (lCameraY + FLOOR_Y) << 8;
	if(s_sCapsule.lY > lFloor) {
		s_sCapsule.lY = lFloor;
	}
	steerClear();
}

uint8_t capsuleCollect(int16_t wPlayerX, int32_t lCameraY) {
	if(!s_sCapsule.ubTimer) {
		return 0;
	}
	/* Its box against the whole sprite of the module */
	int16_t wDx = s_sCapsule.wX - (wPlayerX + MODULE_SIZE / 2);
	int32_t lDy = (s_sCapsule.lY >> 8) - lCameraY - FLOOR_Y;
	int16_t wReach = (CAPSULE_SIZE + MODULE_SIZE) / 2;
	if(wDx <= -wReach || wDx >= wReach || lDy <= -wReach || lDy >= wReach) {
		return 0;
	}
	s_sCapsule.ubTimer = 0;
	return 1;
}

void capsuleShift(int32_t lDy) {
	s_sCapsule.lY += lDy << 8;
}

const tCapsule *capsuleGet(void) {
	return &s_sCapsule;
}

const tBonus *capsuleGetBonus(void) {
	return &s_sBonus;
}

uint8_t capsuleIsVisible(void) {
	return s_sCapsule.ubTimer > CAPSULE_BLINK || (s_sCapsule.ubTimer & 4);
}

void capsuleTake(uint8_t *pLevel, uint16_t *pEnergy) {
	if(*pLevel < SHOT_LEVELS - 1) {
		++*pLevel;
	}
	else {
		uint16_t uwEnergy = *pEnergy + CAPSULE_ENERGY;
		*pEnergy = uwEnergy > ENERGY_MAX ? ENERGY_MAX : uwEnergy;
	}
}

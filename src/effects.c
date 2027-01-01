#include "effects.h"
#include <string.h>

#define BIG_BOOM_REACH 40 /* half of its picture and a bit */

typedef struct tBurstDef {
	uint8_t ubCount, ubLife, ubSpeed; /* speed in 1/8 of those of the table */
	uint8_t pColors[2];
} tBurstDef;

/*
 * Colours of res/drones.gpl. No yellow and no light blue: enemy shots and the
 * capsule must not be mistaken for sparks.
 */
static const tBurstDef s_pBursts[BURST_COUNT] = {
	[BURST_HIT_DRONE] = {2, 8, 6, {3, 4}},
	[BURST_HIT_VOIDBORN] = {3, 9, 6, {7, 4}},
	[BURST_HIT_ARMOUR] = {3, 9, 6, {4, 8}},
	[BURST_COLLECTOR] = {6, 14, 6, {3, 2}},
	[BURST_VOIDBORN] = {10, 16, 8, {7, 9}},
	[BURST_LARGE] = {SPARK_MAX, 22, 11, {15, 4}},
	[BURST_MECH] = {SPARK_MAX, 24, 10, {4, 9}},
	[BURST_HIT_CELL] = {3, 9, 6, {15, 4}},
	[BURST_CELL] = {8, 14, 7, {15, 4}},
};

/* Sixteen directions, 8.8 pixels per frame, about 3 pixels */
static const int16_t s_pDirs[16][2] = {
	{768, 0}, {710, 294}, {543, 543}, {294, 710},
	{0, 768}, {-294, 710}, {-543, 543}, {-710, 294},
	{-768, 0}, {-710, -294}, {-543, -543}, {-294, -710},
	{0, -768}, {294, -710}, {543, -543}, {710, -294},
};

static tSpark s_pSparks[SPARK_MAX];
static tBigBoom s_sBig;
static uint8_t s_ubAlive, s_ubLimit = SPARK_MAX;
static uint16_t s_uwRandom = 1;

static uint16_t rnd(void) {
	/* xorshift16, apart from those of the map */
	s_uwRandom ^= s_uwRandom << 7;
	s_uwRandom ^= s_uwRandom >> 9;
	s_uwRandom ^= s_uwRandom << 8;
	return s_uwRandom;
}

void effectsReset(void) {
	memset(s_pSparks, 0, sizeof(s_pSparks));
	s_sBig.ubTimer = 0;
	s_ubAlive = 0;
	s_ubLimit = SPARK_MAX;
}

void effectsUpdate(uint16_t uwScroll) {
	if(s_sBig.ubTimer) {
		--s_sBig.ubTimer;
		s_sBig.wY += uwScroll;
	}
	uint8_t ubLeft = s_ubAlive;
	for(tSpark *pSpark = s_pSparks; ubLeft; ++pSpark) {
		if(!pSpark->ubLife) {
			continue;
		}
		--ubLeft;
		if(!--pSpark->ubLife) {
			--s_ubAlive;
			continue;
		}
		pSpark->lX += pSpark->wDx;
		pSpark->lY += pSpark->wDy + ((int32_t)uwScroll << 8);
		/* They slow down as they fly */
		pSpark->wDx -= pSpark->wDx >> 4;
		pSpark->wDy -= pSpark->wDy >> 4;
	}
}

void effectsBurst(int16_t wX, int16_t wY, tBurst eBurst) {
	const tBurstDef *pDef = &s_pBursts[eBurst];
	if(s_ubAlive >= s_ubLimit) {
		return;
	}
	uint8_t ubLeft = s_ubLimit - s_ubAlive;
	ubLeft = ubLeft < pDef->ubCount ? ubLeft : pDef->ubCount;
	/* Spread round the circle from a random direction */
	uint16_t uwStep = (16 << 4) / ubLeft;
	uint16_t uwDir = rnd();
	for(uint8_t i = 0; i < SPARK_MAX && ubLeft; ++i) {
		tSpark *pSpark = &s_pSparks[i];
		if(pSpark->ubLife) {
			continue;
		}
		--ubLeft;
		++s_ubAlive;
		uwDir += uwStep;
		uint16_t uwRandom = rnd();
		const int16_t *pDir = s_pDirs[(uwDir >> 4) & 15];
		/* Some faster and longer lived than others */
		int16_t wSpeed = pDef->ubSpeed - (uwRandom & 3);
		pSpark->wDx = (pDir[0] >> 3) * wSpeed;
		pSpark->wDy = (pDir[1] >> 3) * wSpeed;
		pSpark->lX = ((int32_t)wX << 8) + pSpark->wDx;
		pSpark->lY = ((int32_t)wY << 8) + pSpark->wDy;
		pSpark->ubLife = pDef->ubLife - ((uwRandom >> 2) & 3);
		pSpark->ubColor = pDef->pColors[(uwRandom >> 4) & 1];
	}
}

void effectsBigBoom(int16_t wX, int16_t wY, tBurst eBurst) {
	s_sBig.ubTimer = BIG_BOOM_FRAMES;
	s_sBig.wX = wX;
	s_sBig.wY = wY;
	effectsBurst(wX, wY, eBurst);
}

void effectsLimit(uint8_t ubLimit) {
	s_ubLimit = ubLimit;
	for(uint8_t i = SPARK_MAX; s_ubAlive > ubLimit && i--;) {
		if(s_pSparks[i].ubLife) {
			s_pSparks[i].ubLife = 0;
			--s_ubAlive;
		}
	}
}

uint8_t effectsGetSparkCount(void) {
	return s_ubAlive;
}

const tSpark *effectsGetSpark(uint8_t ubIdx) {
	return &s_pSparks[ubIdx];
}

const tBigBoom *effectsGetBigBoom(void) {
	return &s_sBig;
}

uint8_t effectsIsInBigBoom(int16_t wX) {
	int16_t wDx = wX - s_sBig.wX;
	return s_sBig.ubTimer && wDx > -BIG_BOOM_REACH && wDx < BIG_BOOM_REACH;
}

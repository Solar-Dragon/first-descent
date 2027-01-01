/*
 * What flies apart and goes up in flames around the enemies: sparks, and the
 * large explosion of a gate, the boss or the mech. The small and medium
 * explosions are those of the enemy slots, see enemy.h. All places are on the
 * screen and move down with the tunnel. Plain C; drawing is in enemygfx.c.
 */
#ifndef EFFECTS_H
#define EFFECTS_H

#include <stdint.h>

#define SPARK_MAX 24
#define BIG_BOOM_FRAMES 24

/* Where sparks fly from: their colour and how many */
typedef enum tBurst {
	BURST_HIT_DRONE,
	BURST_HIT_VOIDBORN, /* Dark Drone or turret */
	BURST_HIT_ARMOUR,   /* a gate or the boss */
	BURST_COLLECTOR,    /* a small explosion */
	BURST_VOIDBORN,     /* a medium one */
	BURST_LARGE,
	BURST_MECH,
	BURST_HIT_CELL,     /* an energy cell */
	BURST_CELL,         /* and its end */
	BURST_COUNT
} tBurst;

typedef struct tSpark {
	uint8_t ubLife; /* frames left, 0: free */
	uint8_t ubColor; /* of the drones' palette */
	int32_t lX, lY;  /* 8.8, left top of its pixels */
	int16_t wDx, wDy;
} tSpark;

typedef struct tBigBoom {
	uint8_t ubTimer; /* frames left, 0: none */
	int16_t wX, wY;  /* its centre */
} tBigBoom;

void effectsReset(void);

/* One frame: uwScroll is how far the camera has moved */
void effectsUpdate(uint16_t uwScroll);

/* Sparks from screen (wX, wY); those without a free place are left out */
void effectsBurst(int16_t wX, int16_t wY, tBurst eBurst);

/* The large explosion and its sparks; a new one replaces the last */
void effectsBigBoom(int16_t wX, int16_t wY, tBurst eBurst);

/*
 * How many sparks there is time for in this frame: any more are gone, and none
 * above that number fly until there is time again
 */
void effectsLimit(uint8_t ubLimit);

/* Sparks alive: most frames have none, and nothing is looked through then */
uint8_t effectsGetSparkCount(void);
const tSpark *effectsGetSpark(uint8_t ubIdx);
const tBigBoom *effectsGetBigBoom(void);

/*
 * Is screen column wX within the large explosion? Smaller ones there would not
 * be seen apart and only take time.
 */
uint8_t effectsIsInBigBoom(int16_t wX);

#endif

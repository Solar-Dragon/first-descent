/*
 * The enemies in flight: they appear as the wave plan says, move, shoot, get
 * shot and crash into the module. Plain C with no Amiga dependencies; drawing
 * is in enemygfx.c.
 */
#ifndef ENEMY_H
#define ENEMY_H

#include <stdint.h>
#include "wave.h"

/*
 * Drones and explosions on screen. Eight fit a frame with all shots of both
 * sides, see the layer in layer.h.
 */
#define ENEMY_MAX 8
#define ENEMY_SHOTS 2    /* one hardware sprite each */
#define ENEMY_SHOT_SIZE 10
#define DARK_CHARGE_FRAMES 30 /* warning before a shot, 0.6 s */
#define BOOM_FRAMES 18
#define FLASH_FRAMES 4

typedef enum tEnemyState {
	ENEMY_FREE,
	ENEMY_ALIVE,
	ENEMY_BOOM
} tEnemyState;

typedef enum tDarkPhase {
	DARK_ENTER,
	DARK_HOVER,
	DARK_CHARGE,
	DARK_LEAVE
} tDarkPhase;

typedef struct tEnemy {
	uint8_t ubState;  /* tEnemyState */
	uint8_t ubType;   /* tEnemyType */
	uint8_t ubHp;
	uint8_t ubFlash;  /* frames left of the hit flash */
	uint8_t ubTimer;  /* frames left of the explosion or Dark Drone phase */
	uint8_t ubMember;
	uint8_t ubPhase;  /* tDarkPhase */
	uint8_t ubArmour; /* frames in which hits do not count */
	uint8_t ubHitBy;  /* piercing shots which have met it, one bit each */
	uint16_t uwSpawn; /* index in the wave plan, or SPAWN_MINION + group, or SPAWN_NONE */
	uint16_t uwT;     /* frames since it appeared */
	int16_t wX;       /* left edge */
	int32_t lY;       /* top edge in the map */
	int16_t wScreenY; /* Dark Drone only: it holds its place on the screen */
	int16_t wHoverY;
	int16_t wMinX, wMaxX; /* Dark Drone: clear of rock */
	uint16_t uwTravel; /* Dark Drone: distance flown beside it */
	/* A minion of the boss: place on the screen and sideways speed, all 8.8 */
	int32_t lMinionX, lMinionY;
	int16_t wMinionDx, wMinionFall;
} tEnemy;

#define SPAWN_MINION 0x8000 /* + number of its group */
#define SPAWN_NONE 0xFFFF   /* only an explosion */
#define ENEMY_CELL_BOOM 2   /* ubType of the explosion of an energy cell */
#define MINION_GROUPS 8     /* those remembered, a ring */
/* Screen row below which a minion no longer turns towards the module */
#define MINION_LOCK_Y 110

typedef struct tEnemyShot {
	uint8_t isActive;
	int32_t lX, lY;   /* 8.8, left top on the screen */
	int16_t wDx, wDy; /* 8.8 pixels per frame */
} tEnemyShot;

typedef enum tEnemyCrash {
	CRASH_NONE,
	CRASH_DRONE,
	CRASH_SHOT
} tEnemyCrash;

/*
 * Starts the plan from its beginning. pRock as for wavePlan(); both must stay
 * valid while the enemies are in use.
 */
void enemiesReset(const tWavePlan *pPlan, const uint32_t *pRock);

/*
 * Call after enemiesReset() when the flight starts further on: the formations
 * of the plan which would appear before the camera is at lCameraY never do.
 */
void enemiesSkipTo(int32_t lCameraY);

/*
 * One frame. lCameraY is the new top of the playfield in the map, uwScroll how
 * far the camera has moved and wPlayerX the module's left edge.
 */
void enemiesUpdate(int32_t lCameraY, uint16_t uwScroll, int16_t wPlayerX);

/*
 * A player's shot of width uwWidth at wX covering map rows lTop..lBottom. If it
 * hits a drone, damages it and returns the row of impact, otherwise -1. A
 * piercing level damages every drone it meets once, flies on and returns -1.
 * ubShot tells the shots in flight apart, 0..7. Drones shot down add to the
 * score, see score.h. The last member of a formation shot down completely also
 * gives the bonus and leaves a capsule, see capsule.h.
 */
int32_t enemiesHitByShot(
	int16_t wX, uint8_t ubWidth, int32_t lTop, int32_t lBottom, int32_t lCameraY,
	uint8_t ubShot, uint8_t ubLevel
);

/* Shot ubShot has been fired anew: it has not met any drone yet. */
void enemiesForgetShot(uint8_t ubShot);

/* Does a drone or an enemy shot touch the module at (wX, camera position)? */
tEnemyCrash enemiesCheckCrash(int16_t wPlayerX, int32_t lCameraY);

/*
 * Minions of the boss: Collectors which come out of its hatches, turn towards
 * the module and then dive straight. A group shot down completely counts as a
 * formation. uwFall is its speed (8.8) before it dives, wDrift its sideways
 * speed out of the hatch in the first half second.
 */
void enemiesStartGroup(uint8_t ubGroup, uint8_t ubSize, uint8_t isDropping);
uint8_t enemiesSpawnMinion(
	uint8_t ubGroup, int16_t wX, int16_t wY, int16_t wDrift, uint16_t uwFall
);
uint8_t enemiesMinionsAlive(void);

/*
 * An explosion with no drone before it, of the medium size, centred on screen
 * (wX, wY)
 */
void enemiesBoom(int16_t wX, int16_t wY, int32_t lCameraY);

/* A small one in warm colours: a destroyed energy cell */
void enemiesCellBoom(int16_t wX, int16_t wY, int32_t lCameraY);

/* One aimed shot from screen (wX, wY), left top; 0 if both are in flight */
uint8_t enemiesFire(int16_t wX, int16_t wY, int16_t wPlayerX);

/*
 * Where the module is and how it moves when a shot is about to leave screen
 * (wShotX, wShotY)
 */
typedef struct tDodge {
	int32_t lCameraY;
	uint16_t uwSpeed;    /* of the flight, 8.8 */
	int16_t wX;          /* module left edge... */
	int32_t lSideSpeed;  /* ...and its sideways speed, 8.8 */
	int16_t wShotX, wShotY;
} tDodge;

#define DODGE_PLANS 5        /* ways tried: stay, or one of four places beside */
#define DODGE_DRONES_MAX 4   /* more on the way are too long to look at */
#define DODGE_REACT_FRAMES 10 /* 0.2 s before the controls change */

/*
 * Flies the module ahead in thought, with the flight speed held: the controls
 * stay as they are for the reaction time, then it moves to the place of plan
 * ubPlan. Returns whether it gets past the shot, the walls and every Collector
 * of the waves, those yet to appear included. No Dark Drone and no other shot
 * may be around.
 */
uint8_t enemiesCanDodge(const tDodge *pDodge, uint8_t ubPlan);

/* Removes shots and turns every drone into an explosion, for no points */
void enemiesDestroyAll(void);

/* The camera has jumped by lDy map pixels: everything in the map moves along */
void enemiesShift(int32_t lDy);

const tEnemy *enemiesGet(uint8_t ubIdx);
const tEnemyShot *enemiesGetShot(uint8_t ubIdx);

/* Has every member of this formation of the plan been shot down? */
uint8_t enemiesIsCleared(uint16_t uwSpawn);

/* Formations cleared and drones shot down since enemiesReset() */
uint16_t enemiesClearedCount(void);
uint16_t enemiesKillCount(void);

#ifdef AUTOPILOT
/* Formations large enough for a capsule which have appeared, ever */
uint16_t enemiesBigCount(void);
/* Members of this formation of the plan */
uint8_t enemiesFormationSize(uint16_t uwSpawn);
/* Forced worst case: keeps every drone and shot slot busy. */
void enemiesStress(int32_t lCameraY);
#endif

#endif

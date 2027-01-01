/*
 * The Voidborn gates of a sector: where they are, what a hit does, what their
 * tiles of the map show and where a lost life starts again. Plain C with no
 * Amiga dependencies; game.c draws the changed tiles (mapdirty.h).
 *
 * A gate spans the passage, GATE_ROWS tiles high:
 *   anchor, plates.., left of the lock, [its middle], its right, plates.., anchor
 */
#ifndef GATE_H
#define GATE_H

#include <stdint.h>
#include "config.h"
#include "tunnel.h"

/*
 * The gate's pictures follow those of the tunnel in the tile set, two for each
 * part, upper and lower tile; tools/gen_art.py builds them in this order.
 */
typedef enum tGatePart {
	/* Closed; only these and the lit and damaged ones are solid */
	GATE_PART_ANCHOR_L,
	GATE_PART_PLATE,
	GATE_PART_LOCK_L,
	GATE_PART_LOCK_M,
	GATE_PART_LOCK_R,
	GATE_PART_ANCHOR_R,
	/* The lock while it is hit */
	GATE_PART_LIT_L,
	GATE_PART_LIT_M,
	GATE_PART_LIT_R,
	/* At half health or less */
	GATE_PART_HURT_ANCHOR_L,
	GATE_PART_HURT_PLATE,
	GATE_PART_HURT_LOCK_L,
	GATE_PART_HURT_LOCK_M,
	GATE_PART_HURT_LOCK_R,
	GATE_PART_HURT_ANCHOR_R,
	GATE_PART_HURT_PLATE_2,
	/* What stays at the walls, not solid */
	GATE_PART_STUMP_L,
	GATE_PART_STUMP_R,
	GATE_PART_COUNT
} tGatePart;

#define PICTURE_GATE PICTURE_COUNT
#define PICTURE_GATE_COUNT (GATE_PART_COUNT * GATE_ROWS)
/*
 * The turrets' pictures follow the gate's: for each wall, left first, those of
 * tTurretPicture, each TURRET_TILES tiles: upper base and head, lower base and
 * head. See turret.h.
 */
typedef enum tTurretPicture {
	TURRET_PICTURE_IDLE,
	TURRET_PICTURE_CHARGE_1,
	TURRET_PICTURE_CHARGE_2,
	TURRET_PICTURE_HIT,
	TURRET_PICTURE_WRECK,
	TURRET_PICTURE_COUNT
} tTurretPicture;

#define PICTURE_TURRET (PICTURE_GATE + PICTURE_GATE_COUNT)
#define PICTURE_TURRET_COUNT (2 * TURRET_PICTURE_COUNT * TURRET_TILES)
/*
 * Then the energy cell after 1 and more hits, CELL_HITS - 1 pictures, and the
 * pipes in the rock, in the order of the pieces in world.c.
 */
#define PICTURE_CELL_HIT (PICTURE_TURRET + PICTURE_TURRET_COUNT)
#define PICTURE_PIPE (PICTURE_CELL_HIT + CELL_HITS - 1)
#define PICTURE_PIPE_COUNT 13
#define PICTURE_ALL (PICTURE_PIPE + PICTURE_PIPE_COUNT)

/* An energy cell still to be collected or shot */
static inline uint8_t mapPictureIsCell(uint16_t uwPicture) {
	return uwPicture == TILE_CELL ||
		(uint16_t)(uwPicture - PICTURE_CELL_HIT) < CELL_HITS - 1;
}

/* Collision shape of any picture of the map */
static inline uint8_t mapPictureIsSolid(uint16_t uwPicture, uint8_t ubX, uint8_t ubY) {
	if(uwPicture < PICTURE_GATE) {
		return tunnelPictureIsSolid((uint8_t)uwPicture, ubX, ubY);
	}
	if(uwPicture >= PICTURE_TURRET) {
		if(uwPicture >= PICTURE_CELL_HIT) {
			/* A damaged cell is floor, a pipe is rock */
			return uwPicture >= PICTURE_PIPE;
		}
		/* The base is the rock it replaces, the head is passed like floor */
		return !((uwPicture - PICTURE_TURRET) & 1);
	}
	uint16_t uwGate = uwPicture - PICTURE_GATE;
	return uwGate < GATE_PART_STUMP_L * GATE_ROWS &&
		(!(uwGate & 1) || ubY < GATE_SOLID_LOW);
}

/*
 * The damaged look: from two thirds of the health down, so that even the
 * strongest shots show it before the last salvo
 */
static inline uint8_t gateIsHurt(uint8_t ubHp, uint8_t ubHpMax) {
	return ubHp * 3 <= ubHpMax * 2;
}

typedef struct tGate {
	uint16_t uwRow;  /* map row of its upper tiles */
	uint8_t ubLeft;  /* first column */
	uint8_t ubWidth;
	uint8_t ubHp, ubHpMax;
	uint8_t ubFlash; /* frames left of the lit lock */
	uint8_t isDestroyed;
} tGate;

typedef enum tGateHit {
	GATE_MISS,      /* not at a closed gate */
	GATE_BOUNCE,    /* the gate, but no damage */
	GATE_DAMAGE,
	GATE_DESTROYED  /* this hit has done it */
} tGateHit;

/*
 * New, closed gates in a new map. pRock holds the rock columns of each map row,
 * ppTiles the columns of the map, of MAP_ROWS tiles each. pHp holds
 * GATE_HP_STEPS values: the health in the first, second and any later sector.
 */
void gatesReset(
	const uint32_t *pRock, uint16_t uwSector, uint16_t **ppTiles, const uint8_t *pHp
);

/*
 * After a lost life: closed gates are whole again, destroyed ones stay so. Call
 * mapDirtyDrawn() after redrawing the whole screen.
 */
void gatesRestore(uint16_t **ppTiles);

/*
 * A shot which has just stopped at pixel column wX, map row lY, with damage
 * ubPower; lCameraY is the top of the screen. Only the lock takes damage, and
 * only once the whole gate is on the screen.
 */
tGateHit gatesOnShot(
	int16_t wX, int32_t lY, uint8_t ubPower, int32_t lCameraY, uint16_t **ppTiles
);

/*
 * One frame. Returns whether an explosion of a gate just destroyed starts now,
 * centred on (*pX, map row *pY).
 */
uint8_t gatesUpdate(uint16_t **ppTiles, int16_t *pX, int32_t *pY);

const tGate *gatesGet(uint8_t ubGate);

/* The last destroyed gate of the sector, -1 for none */
int8_t gatesCheckpoint(void);

/*
 * Where the flight starts again past gate ubGate: the camera's top and the
 * module's left edge. The module's sprite ends just above the gate.
 */
void gatesRestartPosition(uint8_t ubGate, int32_t *pCameraY, int16_t *pModuleX);

/* Frames left of the CHECKPOINT text */
uint8_t gatesCheckpointTimer(void);

#endif

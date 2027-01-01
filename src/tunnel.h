/*
 * Tunnel generator and tile shapes. Plain C with no Amiga dependencies, so that
 * it can be tested on the host.
 *
 * Rows are produced in flight order: row 0 is the start, every next row is one
 * step "above" it on screen. A row is a bit mask, bit c set = column c is rock.
 */
#ifndef TUNNEL_H
#define TUNNEL_H

#include <stdint.h>
#include "config.h"

#define TUNNEL_COLS 20
#define TUNNEL_TILE_SIZE 16
#define TUNNEL_MIN_SPAN 4 /* narrowest open passage, in tiles */

enum {
	TILE_FLOOR = 0,        /* 4 variants */
	TILE_CELL = 4,         /* energy cell */
	TILE_CELL_USED = 5,    /* collected cell, looks like floor */
	TILE_ROCK = 6,         /* 3 variants */
	TILE_EDGE_BASE = 8,    /* + open side mask 1..15 */
	TILE_CORNER_UR = 24,   /* only a diagonal neighbour is open */
	TILE_CORNER_RD = 25,
	TILE_CORNER_DL = 26,
	TILE_CORNER_LU = 27,
	TILE_COUNT = 28
};

/* Open side mask bits */
#define TUNNEL_OPEN_UP 1
#define TUNNEL_OPEN_RIGHT 2
#define TUNNEL_OPEN_DOWN 4
#define TUNNEL_OPEN_LEFT 8

/*
 * The numbers of a world's tunnel. Lengths are rows of the map, widths are
 * columns. Limits: ubWidthMax at most TUNNEL_COLS - 2, ubNarrowStart -
 * ubNarrowSteps at least TUNNEL_MIN_SPAN, an island narrower than
 * ubIslandMinWidth by two passages.
 */
typedef struct tTunnelShape {
	uint8_t ubStartRows;    /* straight corridor before the tunnel starts to move */
	uint8_t ubWidthMax;
	/* The narrowest corridor: this wide at first, a column less every... */
	uint8_t ubNarrowStart;
	uint8_t ubNarrowSteps;  /* ...1 << ubNarrowShift rows, this many times */
	uint8_t ubNarrowShift;
	uint8_t ubTargetMin, ubTargetRange; /* rows before the walls aim elsewhere */
	uint8_t ubIslandMinWidth; /* corridor width needed to fit an island */
	uint8_t ubIslandWidth;
	uint8_t ubIslandChance;   /* one row in this many starts one where it fits */
	uint8_t ubIslandMin, ubIslandRange; /* its length */
	uint8_t ubIslandFirst;    /* rows before the first one can come... */
	uint8_t ubIslandCooldown; /* ...and after one */
	uint8_t ubCellGapMin, ubCellGapRange; /* rows between energy cells */
} tTunnelShape;

typedef struct tTunnel {
	const tTunnelShape *pShape;
	uint32_t ulRng;
	uint16_t uwRow;
	int8_t bLeft, bRight;             /* first and last open column */
	int8_t bTargetLeft, bTargetRight;
	uint8_t ubTargetRows;             /* rows until a new target is chosen */
	uint8_t ubIslandRows;             /* remaining rows of the current island */
	uint8_t ubIslandLength;
	int8_t bIslandCol;                /* first column of the widest part */
	uint8_t ubIslandCooldown;
	uint8_t ubCellCountdown;
	/* Only with gates, see tunnelAddGates() */
	uint8_t isGated;
	uint8_t isIslandHidden;
	int8_t pGateLeft[GATE_COUNT], pGateRight[GATE_COUNT];
} tTunnel;

/* pShape must stay valid while rows are asked for */
void tunnelInit(tTunnel *pTunnel, uint32_t ulSeed, const tTunnelShape *pShape);

/*
 * Call right after tunnelInit(): the passage becomes straight around each gate,
 * with no island and no energy cell in the gate. The walls near a gate are held
 * close to those the gate's row has without gates, the rest of the tunnel is
 * the same as without them.
 */
void tunnelAddGates(tTunnel *pTunnel);

/* Returns the next row. *pCellCol is the energy cell column, or -1. */
uint32_t tunnelNextRow(tTunnel *pTunnel, int8_t *pCellCol);

/*
 * The map and the tile set hold pictures: several of each shape, see
 * tunnelBuildPictures(). Those of free space have the numbers of their shape
 * (floor variants, cell, used cell), all from TILE_ROCK on are rock, and the four
 * slanted edges come last. tools/gen_art.py builds data/tiles.bm in this order.
 */
#define TUNNEL_PHASES 20 /* positions after which the rock texture repeats */
#define PICTURE_ROCK TILE_ROCK
#define PICTURE_DECOR (PICTURE_ROCK + TUNNEL_PHASES) /* rock with crystals */
#define PICTURE_EDGE (PICTURE_DECOR + TUNNEL_PHASES) /* 6 shapes, all phases */
#define PICTURE_RARE (PICTURE_EDGE + 6 * TUNNEL_PHASES) /* 9 shapes, one each */
#define PICTURE_SLANT (PICTURE_RARE + 9) /* open UR, RD, DL, LU, all phases */
#define PICTURE_COUNT (PICTURE_SLANT + 4 * TUNNEL_PHASES)

/* Picks tile shapes for row ulCur, given its neighbours in flight order. */
void tunnelBuildTiles(
	uint32_t ulBelow, uint32_t ulCur, uint32_t ulAbove, uint16_t uwRow,
	uint8_t pTiles[TUNNEL_COLS]
);

/*
 * The same row as pictures of the map: by the position in the rock pattern and,
 * for plain rock, here and there one with a crystal. Solid pixels are those of
 * the shapes.
 */
void tunnelBuildPictures(
	uint32_t ulBelow, uint32_t ulCur, uint32_t ulAbove, uint16_t uwRow,
	uint8_t pTiles[TUNNEL_COLS]
);

/* Collision shape of a tile shape; x, y are 0..15 within the tile, y grows down. */
static inline uint8_t tunnelTileIsSolid(uint8_t ubTile, uint8_t ubX, uint8_t ubY) {
	if(ubTile < TILE_ROCK) {
		return 0;
	}
	switch(ubTile) {
		case TILE_EDGE_BASE + (TUNNEL_OPEN_UP | TUNNEL_OPEN_RIGHT):
			return ubX <= ubY;
		case TILE_EDGE_BASE + (TUNNEL_OPEN_RIGHT | TUNNEL_OPEN_DOWN):
			return ubX + ubY <= 15;
		case TILE_EDGE_BASE + (TUNNEL_OPEN_DOWN | TUNNEL_OPEN_LEFT):
			return ubX >= ubY;
		case TILE_EDGE_BASE + (TUNNEL_OPEN_LEFT | TUNNEL_OPEN_UP):
			return ubX + ubY >= 15;
		default:
			return 1;
	}
}

/* The same for a picture of the map */
static inline uint8_t tunnelPictureIsSolid(uint8_t ubPicture, uint8_t ubX, uint8_t ubY) {
	if(ubPicture < PICTURE_SLANT) {
		return ubPicture >= PICTURE_ROCK;
	}
	if(ubPicture < PICTURE_SLANT + TUNNEL_PHASES) {
		return ubX <= ubY;
	}
	if(ubPicture < PICTURE_SLANT + 2 * TUNNEL_PHASES) {
		return ubX + ubY <= 15;
	}
	if(ubPicture < PICTURE_SLANT + 3 * TUNNEL_PHASES) {
		return ubX >= ubY;
	}
	return ubX + ubY >= 15;
}

#endif

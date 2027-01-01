/*
 * The cavern at the end of a sector, where the boss is fought: the layout of the
 * map, the rock of its rows and the loop which makes it endless. Plain C with no
 * Amiga dependencies.
 *
 * Map rows, top first:
 *   0 .. ARENA_CAVERN_END - 1   the cavern, the same every ARENA_PERIOD rows
 *   .. + ARENA_WIDEN_ROWS       the tunnel widens into it
 *   .. + SECTOR_ROWS            the tunnel of the sector, flight starts at the bottom
 */
#ifndef ARENA_H
#define ARENA_H

#include <stdint.h>
#include "config.h"
#include "tunnel.h"

/*
 * A multiple of the scroll buffer's height in tiles (19), so that the picture in
 * the buffer stays valid over the jump, and of TUNNEL_PHASES (20), so that the
 * rock texture repeats too.
 */
#define ARENA_PERIOD 380
/* The camera jumps a period back above this row; leaves room for the exit */
#define ARENA_LOOP_ROW 40
/* Rows of the screen and ACE's margins */
#define ARENA_VIEW_ROWS 20
#define ARENA_CAVERN_END (ARENA_LOOP_ROW + ARENA_PERIOD + ARENA_VIEW_ROWS)
#define ARENA_WIDEN_ROWS 20
#define MAP_ROWS (ARENA_CAVERN_END + ARENA_WIDEN_ROWS + SECTOR_ROWS)

/* Camera row at which the flight starts to slow down */
#define ARENA_APPROACH_ROW (ARENA_CAVERN_END + ARENA_WIDEN_ROWS)
/* Camera row at which the screen is all cavern and the fight begins */
#define ARENA_FIGHT_ROW (ARENA_CAVERN_END - 16)
/* Camera row where a fight starts again after a lost life */
#define ARENA_RESTART_ROW 400

/*
 * The narrowing way out: at most this many rows are written above the screen,
 * the first ARENA_EXIT_NARROW of them narrow to the corridor in which the next
 * sector starts, see tunnelInit().
 */
#define ARENA_EXIT_ROWS 32
#define ARENA_EXIT_NARROW 16
#define ARENA_EXIT_GAP 4 /* between the camera's row and the first row written */

/* Rock columns of cavern map row uwRow, a bit set for rock */
uint32_t arenaCavernRow(uint16_t uwRow);

/*
 * The next row while widening, above ulPrevious, which is above ulBelow: each
 * wall moves at most one tile until it is that of the cavern row uwRow, and no
 * wall turns back after a single row. Islands end.
 */
uint32_t arenaWidenRow(uint32_t ulBelow, uint32_t ulPrevious, uint16_t uwRow);

/*
 * Row uwIndex of the way out, above ulPrevious, which is above ulBelow: every
 * third one brings the walls a tile nearer to the start corridor.
 */
uint32_t arenaNarrowRow(uint32_t ulBelow, uint32_t ulPrevious, uint16_t uwIndex);

/*
 * Rock of flight row uwRow (0 at the start): the tunnel of the sector, the
 * widening, the cavern. ulPrevious and ulBelow are the two rows before it.
 * *pCellCol is the column of an energy cell, -1 for none.
 */
uint32_t arenaFlightRow(
	tTunnel *pTunnel, uint16_t uwRow, uint32_t ulBelow, uint32_t ulPrevious,
	int8_t *pCellCol
);

/*
 * The way out above the screen: rewrites ARENA_EXIT_ROWS rows of pRock, indexed
 * by map row. Returns the topmost of them.
 */
uint16_t arenaCloseRows(uint32_t *pRock, uint16_t uwCameraRow);

/* The number of the flight row which map row uwRow is drawn with */
uint16_t arenaTextureRow(uint16_t uwRow);

/*
 * The endless cavern: by how many pixels the camera has to jump down (towards
 * the start) when it is at lCameraY, 0 for not at all.
 */
int32_t arenaLoop(int32_t lCameraY);

#endif

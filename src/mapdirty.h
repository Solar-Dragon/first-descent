/*
 * Tiles of the map changed during the flight (gates, turrets), still to be drawn
 * into the two buffers of the screen. game.c draws a few of them each frame.
 * Plain C with no Amiga dependencies.
 */
#ifndef MAPDIRTY_H
#define MAPDIRTY_H

#include <stdint.h>
#include "config.h"

/* Writes a picture into the map and, if it changes the tile, notes it */
void mapDirtyPaint(uint16_t **ppTiles, uint8_t ubCol, uint16_t uwRow, uint16_t uwPicture);

/*
 * The next changed tile which buffer ubBuffer (0 or 1) has not been drawn with,
 * in the order of the changes, within map rows uwTop..uwBottom, those the buffer
 * holds; changes outside them are forgotten, such rows are drawn from the map
 * later or never seen again. Returns whether there is one.
 */
uint8_t mapDirtyNext(
	uint8_t ubBuffer, uint16_t uwTop, uint16_t uwBottom, uint8_t *pCol, uint16_t *pRow
);
/* Both buffers show the map as it is */
void mapDirtyDrawn(void);
/* Is any change still to be drawn? */
uint8_t mapDirtyIsAny(void);

#endif

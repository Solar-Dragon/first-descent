/*
 * Host dumper for the tunnel mock-ups, linked with the game's own generator:
 *   dump solid             collision shapes of all tiles, 256 chars per line
 *   dump map SEED ROWS     per row in flight order: 20 tile numbers
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../src/tunnel.h"

int main(int argc, char **argv) {
	if(argc > 1 && !strcmp(argv[1], "solid")) {
		for(int t = 0; t < TILE_COUNT; ++t) {
			for(int i = 0; i < 256; ++i) {
				putchar('0' + tunnelTileIsSolid(t, i % 16, i / 16));
			}
			putchar('\n');
		}
		return 0;
	}
	uint32_t seed = strtoul(argv[2], 0, 10);
	int rows = atoi(argv[3]);
	tTunnel t;
	int8_t cell, next;
	tunnelInit(&t, seed);
	uint32_t cur = tunnelNextRow(&t, &cell), below = cur;
	for(int r = 0; r < rows; ++r) {
		uint32_t above = tunnelNextRow(&t, &next);
		uint8_t tiles[TUNNEL_COLS];
		tunnelBuildTiles(below, cur, above, r, tiles);
		if(cell >= 0) {
			tiles[cell] = TILE_CELL;
		}
		for(int c = 0; c < TUNNEL_COLS; ++c) {
			printf("%d ", tiles[c]);
		}
		putchar('\n');
		below = cur;
		cur = above;
		cell = next;
	}
	return 0;
}

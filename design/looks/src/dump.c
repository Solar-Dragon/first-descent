/*
 * Host dumper for the mock-ups of design/looks, linked with the game's own
 * generator: dump SEED ROWS prints per flight row the rock mask and the 20
 * pictures of the map, with the shape numbers of Veridie (src/veridie.c).
 */
#include <stdio.h>
#include <stdlib.h>
#include "../../../src/tunnel.h"

int main(int argc, char **argv) {
	static const tTunnelShape sShape = {
		.ubStartRows = 20, .ubWidthMax = 14,
		.ubNarrowStart = 8, .ubNarrowSteps = 3, .ubNarrowShift = 9,
		.ubTargetMin = 10, .ubTargetRange = 16,
		.ubIslandMinWidth = 12, .ubIslandWidth = 4, .ubIslandChance = 4,
		.ubIslandMin = 4, .ubIslandRange = 7,
		.ubIslandFirst = 30, .ubIslandCooldown = 24,
		.ubCellGapMin = 24, .ubCellGapRange = 17,
	};
	if(argc < 3) {
		return 1;
	}
	tTunnel sTunnel;
	int8_t bCell, bNext;
	tunnelInit(&sTunnel, strtoul(argv[1], 0, 10), &sShape);
	int lRows = atoi(argv[2]);
	uint32_t ulCur = tunnelNextRow(&sTunnel, &bCell), ulBelow = ulCur;
	for(int r = 0; r < lRows; ++r) {
		uint32_t ulAbove = tunnelNextRow(&sTunnel, &bNext);
		uint8_t pTiles[TUNNEL_COLS];
		tunnelBuildPictures(ulBelow, ulCur, ulAbove, r, pTiles);
		printf("%u", (unsigned)ulCur);
		for(int c = 0; c < TUNNEL_COLS; ++c) {
			printf(" %d", pTiles[c]);
		}
		putchar('\n');
		ulBelow = ulCur;
		ulCur = ulAbove;
		bCell = bNext;
	}
	return 0;
}

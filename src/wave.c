#include "wave.h"
#include <string.h>
#include "config.h"
#include "tunnel.h"

/* type, count, speed, sweep, spread, min, amp, min, wave shift, members */
const tFormation g_pFormations[FORMATION_COUNT] = {
	/* type, count, min, step, speed, sweep, spread, min, amp, min, wave shift */
	[FORMATION_COLUMN] = {
		ENEMY_COLLECTOR, 5, 2, 1, 0x100, 0, 0, 0, 0, 0, 0,
		{{0, 0}, {0, 36}, {0, 72}, {0, 108}, {0, 144}}
	},
	/* Loses its wings in pairs, to stay symmetric */
	[FORMATION_WEDGE] = {
		ENEMY_COLLECTOR, 5, 3, 2, 0x100, 0, 28, 16, 0, 0, 0,
		{{0, 0}, {-1, 28}, {1, 28}, {-2, 56}, {2, 56}}
	},
	[FORMATION_SNAKE] = {
		ENEMY_COLLECTOR, 5, 3, 1, 0x100, 0, 0, 0, 44, 12, 1,
		{{0, 0}, {0, 34}, {0, 68}, {0, 102}, {0, 136}}
	},
	[FORMATION_CROSSER] = {
		ENEMY_COLLECTOR, 1, 1, 1, 0x80, 0x180, 0, 0, 0, 0, 0,
		{{0, 0}}
	},
	/* Moves by its own rules, see enemy.c */
	[FORMATION_DARK] = {
		ENEMY_DARK, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0,
		{{0, 0}}
	},
};

/*
 * The pacing table and its numbers belong to the world (tWaveDef); what follows
 * keeps the waves fair in any of them.
 */
/*
 * The first formation past a gate comes this much after the module has got
 * there: the walls just past a gate are still settling
 */
#define GATE_AFTER 16
/*
 * Before a gate, so that the calm there stays short: a wave which cannot last up
 * to the gate ends early enough to leave room for one more after a short break,
 * at least WAVE_BREAK long; no wave with that last formation is longer than
 * WAVE_STRETCHED
 */
#define WAVE_BREAK 180
#define WAVE_STRETCHED 1040
#define WAVE_BEFORE_GATE 520 /* from a wave's end to the calm before a gate */
#define WAVE_SHORTEST 300
#define REAR_SHIFT 96
/*
 * Free width left beside a formation's pictures: the module's hitbox (20 px).
 * The drones crash with a box 5 px narrower on each side, which is the margin.
 */
#define LANE 20
/*
 * After the first formation of a wave the next one waits this much longer: the
 * module may be anywhere when a wave begins, and needs time to get to the lane
 */
#define FIRST_GAP 100
/* No formation lasts this much longer than one planned after it */
#define LONGEST_LIFE 1200
/* A sweeping drone needs enough room to be passed on either side */
#define CROSSER_ROOM 124
/* Map rows above its appearance free of islands for a Dark Drone's first shot */
#define DARK_ROWS 28

/* Tries before a column wave goes ahead of a newcomer which does not fit */
#define INTRO_PATIENCE 8
/* Each type and formation comes alone for the first time, in this order */
static const uint8_t s_pIntro[] = {
	FORMATION_COLUMN, FORMATION_WEDGE, FORMATION_SNAKE, FORMATION_CROSSER,
	FORMATION_DARK
};

/* sin() * 127, one period */
static const int8_t s_pSine[64] = {
	0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126,
	127, 126, 125, 122, 117, 112, 106, 98, 90, 81, 71, 60, 49, 37, 25, 12,
	0, -12, -25, -37, -49, -60, -71, -81, -90, -98, -106, -112, -117, -122, -125, -126,
	-127, -126, -125, -122, -117, -112, -106, -98, -90, -81, -71, -60, -49, -37, -25, -12
};

/* Centre line of the tunnel at map pixel lY, between the middles of the rows */
static int16_t centreAt(const tSpawn *pSpawn, int32_t lY) {
	if(pSpawn->uwBandRow == SPAWN_NO_CENTRE) {
		return 0;
	}
	int32_t lInBand = lY - (int32_t)pSpawn->uwBandRow * TUNNEL_TILE_SIZE - TUNNEL_TILE_SIZE / 2;
	lInBand = lInBand < 0 ? 0 : lInBand;
	uint16_t uwRow = lInBand / TUNNEL_TILE_SIZE;
	if(uwRow >= BAND_ROWS - 1) {
		return pSpawn->pCentre[BAND_ROWS - 1] * 2;
	}
	int16_t wFrom = pSpawn->pCentre[uwRow] * 2, wTo = pSpawn->pCentre[uwRow + 1] * 2;
	return wFrom + (wTo - wFrom) * (int16_t)(lInBand % TUNNEL_TILE_SIZE) / TUNNEL_TILE_SIZE;
}

void waveMemberPos(
	const tSpawn *pSpawn, uint8_t ubMember, uint16_t uwT, int16_t *pX, int32_t *pY
) {
	const tFormation *pFormation = &g_pFormations[pSpawn->ubFormation];
	const tMember *pMember = &pFormation->pMembers[ubMember];
	/* Distance descended along the shared path */
	int32_t lU = (int32_t)(((uint32_t)uwT * pFormation->uwSpeed) >> 8) - pMember->ubLag;
	*pY = (int32_t)pSpawn->uwTriggerY - DRONE_SIZE + lU;
	int16_t wCentre = centreAt(pSpawn, *pY + DRONE_SIZE / 2);

	if(pFormation->uwSweep) {
		/* Back and forth between the walls */
		int32_t lRange = pSpawn->wMax - pSpawn->wMin;
		int32_t lWay = (int32_t)(((uint32_t)uwT * pFormation->uwSweep) >> 8);
		int32_t lPhase = pSpawn->wX - pSpawn->wMin + (pSpawn->bAmp < 0 ? -lWay : lWay);
		if(lRange <= 0) {
			*pX = wCentre + pSpawn->wMin;
			return;
		}
		lPhase %= 2 * lRange;
		if(lPhase < 0) {
			lPhase += 2 * lRange;
		}
		*pX = wCentre + pSpawn->wMin + (lPhase > lRange ? 2 * lRange - lPhase : lPhase);
		return;
	}

	int16_t wX = pSpawn->wX + pMember->bSide * pSpawn->ubSpread;
	if(pSpawn->bAmp) {
		uint8_t ubPhase = (uint8_t)((uint32_t)lU >> pFormation->ubWaveShift) & 63;
		wX += (pSpawn->bAmp * s_pSine[ubPhase]) / 128;
	}
	*pX = wCentre + wX;
}

/*------------------------------------------------------------------ Planning */

typedef struct tPlanner {
	const uint32_t *pRock;
	uint16_t uwRows;
	uint32_t ulRng;
	tWavePlan *pPlan;
	const tWaveDef *pWaves;
	/* Distance at which each planned formation is surely gone */
	int32_t pEnd[WAVE_MAX_SPAWNS];
} tPlanner;

static uint16_t rnd(tPlanner *pPlanner, uint16_t uwLimit) {
	/* xorshift32, apart from the tunnel's generator */
	uint32_t ulX = pPlanner->ulRng;
	ulX ^= ulX << 13;
	ulX ^= ulX >> 17;
	ulX ^= ulX << 5;
	pPlanner->ulRng = ulX;
	return (uint16_t)((ulX >> 16) % uwLimit);
}

static uint8_t lagMax(const tFormation *pFormation, uint8_t ubCount) {
	uint8_t ubMax = 0;
	for(uint8_t i = 0; i < ubCount; ++i) {
		if(pFormation->pMembers[i].ubLag > ubMax) {
			ubMax = pFormation->pMembers[i].ubLag;
		}
	}
	return ubMax;
}

/*
 * Distance the player flies while a formation exists, at speed wScroll (8.8).
 * The faster the flight, the longer the distance.
 */
static int32_t lifeDistance(
	uint8_t ubFormation, uint8_t ubCount, uint16_t uwScroll
) {
	const tFormation *pFormation = &g_pFormations[ubFormation];
	if(pFormation->ubType == ENEMY_DARK) {
		/* Stays for a distance, then flies out, see enemy.c. Top speed: worst case */
		return 500 + (uwScroll > SPEED_CRUISE ? 46 * 4 : 26 * 2);
	}
	int32_t lWay = PLAY_HEIGHT + DRONE_SIZE + lagMax(pFormation, ubCount);
	return lWay * uwScroll / (uwScroll + pFormation->uwSpeed) + 1;
}

/*
 * The planner runs while the player waits for the sector, so columns are searched
 * with bit operations (one instruction on the 68020) instead of loops.
 */
static uint8_t lowestBit(uint32_t ulBits) {
	return (uint8_t)__builtin_ctzl(ulBits);
}

static uint8_t highestBit(uint32_t ulBits) {
	return (uint8_t)(31 - __builtin_clz((unsigned)ulBits));
}

/*
 * The leftmost or rightmost open passage of a map row as pixels [left, right).
 * Returns the number of passages: 0, 1 or, for more, 2.
 */
static uint8_t openRun(
	const tPlanner *pPlanner, int32_t lRow, uint8_t isRight,
	int16_t *pLeft, int16_t *pRight
) {
	if(lRow < 0) {
		lRow = 0;
	}
	else if(lRow >= pPlanner->uwRows) {
		lRow = pPlanner->uwRows - 1;
	}
	uint32_t ulOpen = ~pPlanner->pRock[lRow] & ((1uL << TUNNEL_COLS) - 1);
	if(!ulOpen) {
		return 0;
	}
	/* Adding the lowest open column carries over the whole lowest passage */
	uint32_t ulCarried = ulOpen + (ulOpen & (0 - ulOpen));
	uint8_t ubFirst, ubEnd;
	if(isRight) {
		ubEnd = highestBit(ulOpen) + 1;
		uint32_t ulRockBelow = ~ulOpen & ((1uL << (ubEnd - 1)) - 1);
		ubFirst = ulRockBelow ? highestBit(ulRockBelow) + 1 : 0;
	}
	else {
		ubFirst = lowestBit(ulOpen);
		ubEnd = lowestBit(ulCarried);
	}
	*pLeft = ubFirst * TUNNEL_TILE_SIZE;
	*pRight = ubEnd * TUNNEL_TILE_SIZE;
	return (ulOpen & ulCarried) ? 2 : 1;
}

/* Do the map rows lFrom..lTo hold an island, i.e. two ways past? */
static uint8_t hasIsland(const tPlanner *pPlanner, int32_t lFrom, int32_t lTo) {
	for(int32_t y = lFrom; y <= lTo; ++y) {
		int32_t lRow = y < 0 ? 0 : y >= pPlanner->uwRows ? pPlanner->uwRows - 1 : y;
		uint32_t ulOpen = ~pPlanner->pRock[lRow] & ((1uL << TUNNEL_COLS) - 1);
		ulOpen += ulOpen & (0 - ulOpen); /* carries away the lowest run */
		if(ulOpen & (ulOpen - 1)) {
			return 1;
		}
	}
	return 0;
}

/*
 * Lays the centre line of the band along the open part of the tunnel, past an
 * island on the left or right of it. The line turns towards the island's side
 * early, at most 8 px per row, which is as fast as the walls move. Returns
 * whether there is an island, i.e. a second way to try.
 */
static uint8_t layCentre(
	const tPlanner *pPlanner, tSpawn *pSpawn, uint8_t isRight, int32_t lLastRow
) {
	int16_t pCentre[BAND_ROWS];
	uint32_t ulSplit = 0;
	int16_t wNarrowest = 0x7FFF, wBeside = 160;
	for(uint8_t i = 0; i < BAND_ROWS; ++i) {
		int16_t wLeft = 0, wRight = 0;
		uint8_t ubRuns = openRun(pPlanner, pSpawn->uwBandRow + i, isRight, &wLeft, &wRight);
		pCentre[i] = ubRuns ? (wLeft + wRight) >> 1 : 160;
		/* Islands the drones never reach must not pull the line */
		if(ubRuns > 1 && pSpawn->uwBandRow + i <= lLastRow) {
			ulSplit |= 1uL << i;
			if(wRight - wLeft < wNarrowest) {
				wNarrowest = wRight - wLeft;
				wBeside = pCentre[i];
			}
		}
	}
	/* Straight past the island, by its widest part; its tips leave more room */
	for(uint8_t i = 0; i < BAND_ROWS; ++i) {
		if(ulSplit & (1uL << i)) {
			pCentre[i] = wBeside;
		}
	}
	/*
	 * Towards the island's rows the line may move 8 px a row. They all hold the
	 * same value, so only the distance to the nearest one matters.
	 */
	if(ulSplit) {
		uint8_t pDistance[BAND_ROWS];
		uint8_t ubDistance = BAND_ROWS;
		for(uint8_t i = 0; i < BAND_ROWS; ++i) {
			ubDistance = (ulSplit & (1uL << i)) ? 0 : ubDistance + 1;
			pDistance[i] = ubDistance;
		}
		ubDistance = BAND_ROWS * 2;
		for(uint8_t i = BAND_ROWS; i--;) {
			ubDistance = (ulSplit & (1uL << i)) ? 0 : ubDistance + 1;
			int16_t wReach = 8 * (pDistance[i] < ubDistance ? pDistance[i] : ubDistance);
			if(pCentre[i] > wBeside + wReach) {
				pCentre[i] = wBeside + wReach;
			}
			else if(pCentre[i] < wBeside - wReach) {
				pCentre[i] = wBeside - wReach;
			}
		}
	}
	for(uint8_t i = 0; i < BAND_ROWS; ++i) {
		pSpawn->pCentre[i] = (uint8_t)(pCentre[i] / 2);
	}
	return ulSplit != 0;
}

/* The centre line at the middle of band row wRow, held beyond both ends */
static int16_t centreKnot(const tSpawn *pSpawn, int16_t wRow) {
	wRow = wRow < 0 ? 0 : wRow >= BAND_ROWS ? BAND_ROWS - 1 : wRow;
	return pSpawn->pCentre[wRow] * 2;
}

/*
 * Room free of rock beside the centre line for drones between map rows of pixels
 * lTop and lBottom, as offsets [*pLeft, *pRight) from the line. Gives up as soon
 * as it is narrower than wNeeded.
 */
static void freeBeside(
	const tPlanner *pPlanner, const tSpawn *pSpawn, int32_t lTop, int32_t lBottom,
	int16_t wNeeded, int16_t *pLeft, int16_t *pRight
) {
	*pLeft = -320;
	*pRight = 320;
	int32_t lLast = (lBottom + DRONE_SIZE - 1) / TUNNEL_TILE_SIZE;
	for(
		int32_t lRow = (lTop < 0 ? 0 : lTop) / TUNNEL_TILE_SIZE;
		lRow <= lLast && *pRight - *pLeft >= wNeeded; ++lRow
	) {
		/*
		 * A drone touches the row while its centre is within -15..31 px of the
		 * row's top. The line is straight between the middles of rows (knots), so
		 * its extremes are at the three knots inside and at both ends.
		 */
		int16_t wBandRow = (int16_t)(lRow - pSpawn->uwBandRow);
		int16_t pAt[5];
		for(uint8_t i = 0; i < 5; ++i) {
			pAt[i] = centreKnot(pSpawn, wBandRow - 2 + i);
		}
		/* The ends: 9/16 of the way from knot 0 to 1, 7/16 from knot 3 to 4 */
		pAt[0] = wBandRow >= 2 ? pAt[0] + (pAt[1] - pAt[0]) * 9 / 16 : pAt[1];
		pAt[4] = wBandRow >= -1 ? pAt[3] + (pAt[4] - pAt[3]) * 7 / 16 : pAt[3];
		int16_t wMin = 320, wMax = 0;
		for(uint8_t i = 0; i < 5; ++i) {
			wMin = pAt[i] < wMin ? pAt[i] : wMin;
			wMax = pAt[i] > wMax ? pAt[i] : wMax;
		}
		/* The open columns around the line */
		uint32_t ulRock = pPlanner->pRock[lRow < pPlanner->uwRows ? lRow : pPlanner->uwRows - 1];
		int16_t c = wMin / TUNNEL_TILE_SIZE, wLast = wMax / TUNNEL_TILE_SIZE;
		uint32_t ulBetween = ((2uL << wLast) - 1) & ~((1uL << c) - 1);
		if(ulRock & ulBetween) {
			*pLeft = *pRight = 0;
			return;
		}
		uint32_t ulRockLeft = ulRock & ((1uL << c) - 1);
		c = ulRockLeft ? highestBit(ulRockLeft) + 1 : 0;
		uint32_t ulRockRight = (ulRock | (1uL << TUNNEL_COLS)) >> (wLast + 1);
		wLast += lowestBit(ulRockRight);
		int16_t wL = c * TUNNEL_TILE_SIZE - wMin;
		int16_t wR = (wLast + 1) * TUNNEL_TILE_SIZE - wMax;
		*pLeft = wL > *pLeft ? wL : *pLeft;
		*pRight = wR < *pRight ? wR : *pRight;
	}
}

/*
 * The centre lines past an island on the left and right for one place, kept for
 * the attempts with fewer members: laying them takes long on the Amiga.
 */
typedef struct tCentres {
	uint16_t pLaid[2]; /* first map row of the line + 1, 0: not laid yet */
	uint8_t pIsSplit[2];
	uint8_t pCentre[2][BAND_ROWS];
} tCentres;

/*
 * Finds room for pSpawn->ubCount members of a formation, tightening its shape
 * if need be.
 */
static uint8_t fitShape(
	tPlanner *pPlanner, tCentres *pCentres, uint8_t isMirrored, uint8_t isRight,
	uint8_t isLaneLeft, tSpawn *pSpawn
);

/*
 * Finds room for a formation appearing at uwTriggerY, shrinking it if need be:
 * first tighter, then with fewer members, down to the formation's least.
 */
static uint8_t fit(
	tPlanner *pPlanner, uint8_t ubFormation, uint8_t ubCount,
	uint16_t uwTriggerY, uint8_t isLaneLeft, tSpawn *pSpawn
) {
	const tFormation *pFormation = &g_pFormations[ubFormation];
	uint8_t isMirrored = rnd(pPlanner, 2);
	uint8_t isRight = rnd(pPlanner, 2);
	tCentres sCentres = {{0, 0}, {0, 0}, {{0}}};

	for(;; ubCount -= pFormation->ubCountStep) {
		pSpawn->uwTriggerY = uwTriggerY;
		pSpawn->ubFormation = ubFormation;
		pSpawn->ubCount = ubCount;
		pSpawn->wMin = pSpawn->wMax = 0;
		pSpawn->ubSpread = pFormation->ubSpread;
		pSpawn->bAmp = 0;
		if(fitShape(pPlanner, &sCentres, isMirrored, isRight, isLaneLeft, pSpawn)) {
			return 1;
		}
		if(ubCount < pFormation->ubCountMin + pFormation->ubCountStep) {
			return 0;
		}
	}
}

static uint8_t fitShape(
	tPlanner *pPlanner, tCentres *pCentres, uint8_t isMirrored, uint8_t isRight,
	uint8_t isLaneLeft, tSpawn *pSpawn
) {
	const tFormation *pFormation = &g_pFormations[pSpawn->ubFormation];
	uint16_t uwTriggerY = pSpawn->uwTriggerY;

	if(pFormation->ubType == ENEMY_DARK) {
		/*
		 * It hovers while the tunnel scrolls past and keeps itself away from the
		 * walls, but it cannot cross an island: it leaves before one, so there
		 * must be none near enough to make it leave at once.
		 */
		int32_t lRow = uwTriggerY / TUNNEL_TILE_SIZE;
		if(hasIsland(pPlanner, lRow - DARK_ROWS, lRow + 4)) {
			return 0;
		}
		/* Room to fly in */
		uint32_t ulRock = 0;
		for(int32_t y = (int32_t)uwTriggerY / TUNNEL_TILE_SIZE - 5; y <= uwTriggerY / TUNNEL_TILE_SIZE + 4; ++y) {
			ulRock |= pPlanner->pRock[y < 0 ? 0 : y];
		}
		uint8_t ubFits = 0, pColumns[TUNNEL_COLS];
		for(uint8_t c = 0; c + 2 < TUNNEL_COLS; ++c) {
			if(!(ulRock & (7uL << c))) {
				pColumns[ubFits++] = c;
			}
		}
		if(!ubFits) {
			return 0;
		}
		pSpawn->uwBandRow = SPAWN_NO_CENTRE;
		pSpawn->wX = pColumns[rnd(pPlanner, ubFits)] * TUNNEL_TILE_SIZE + 8;
		return 1;
	}

	/*
	 * All map rows any member can ever be in while on the screen, at any flight
	 * speed: the slowest flight lets it descend the furthest.
	 */
	int32_t lDeepest = (int32_t)(PLAY_HEIGHT + DRONE_SIZE) * pFormation->uwSpeed /
		(SPEED_MIN + pFormation->uwSpeed);
	int32_t lTop = (int32_t)uwTriggerY - DRONE_SIZE - lagMax(pFormation, pSpawn->ubCount) - 8;
	int32_t lBottom = (int32_t)uwTriggerY - DRONE_SIZE + lDeepest + 8;
	/*
	 * The line starts where the full formation needs it and serves the sizes in
	 * between too; the smallest, the last resort, gets one of its own.
	 */
	uint8_t ubLineCount = pSpawn->ubCount == pFormation->ubCountMin ?
		pSpawn->ubCount : pFormation->ubCount;
	int32_t lBandRow = (
		(int32_t)uwTriggerY - DRONE_SIZE - lagMax(pFormation, ubLineCount) - 8
	) / TUNNEL_TILE_SIZE - 1;
	pSpawn->uwBandRow = lBandRow < 0 ? 0 : (uint16_t)lBandRow;

	/* The narrowest it can get, lane included */
	int8_t bMaxSide = 0;
	for(uint8_t m = 0; m < pSpawn->ubCount; ++m) {
		if(pFormation->pMembers[m].bSide > bMaxSide) {
			bMaxSide = pFormation->pMembers[m].bSide;
		}
	}
	int16_t wNeeded = pFormation->uwSweep ? CROSSER_ROOM :
		DRONE_SIZE + LANE + 2 * (bMaxSide * pFormation->ubSpreadMin + pFormation->ubAmpMin);

	for(uint8_t ubSide = 0; ubSide < 2; ++ubSide, isRight = !isRight) {
		if(pCentres->pLaid[isRight] != pSpawn->uwBandRow + 1) {
			pCentres->pIsSplit[isRight] = layCentre(
				pPlanner, pSpawn, isRight, (lBottom + DRONE_SIZE) / TUNNEL_TILE_SIZE
			);
			memcpy(pCentres->pCentre[isRight], pSpawn->pCentre, BAND_ROWS);
			pCentres->pLaid[isRight] = pSpawn->uwBandRow + 1;
		}
		memcpy(pSpawn->pCentre, pCentres->pCentre[isRight], BAND_ROWS);
		if(!pCentres->pIsSplit[isRight]) {
			ubSide = 1; /* the other side is the same */
		}
		int16_t wLeft, wRight;
		freeBeside(pPlanner, pSpawn, lTop, lBottom, wNeeded, &wLeft, &wRight);
		int16_t wWidth = wRight - wLeft;

		if(pFormation->uwSweep) {
			if(wWidth < CROSSER_ROOM) {
				continue;
			}
			pSpawn->wMin = wLeft;
			pSpawn->wMax = wRight - DRONE_SIZE;
			/* Appears at a wall and crosses to the other one */
			pSpawn->wX = isMirrored ? pSpawn->wMax : pSpawn->wMin;
			pSpawn->bAmp = isMirrored ? -1 : 1;
			return 1;
		}

		/* Shrink the path and the spread until a lane stays free beside */
		int16_t wAmp = pFormation->ubAmp, wSpread = pFormation->ubSpread;
		/* Shapes are symmetric: bMaxSide units and the amplitude to each side */
		int16_t wShape = DRONE_SIZE + 2 * (bMaxSide * wSpread + wAmp);
		while(wShape + LANE > wWidth) {
			if(wAmp > pFormation->ubAmpMin) {
				wAmp -= 4;
				wAmp = wAmp < pFormation->ubAmpMin ? pFormation->ubAmpMin : wAmp;
			}
			else if(wSpread > pFormation->ubSpreadMin) {
				--wSpread;
			}
			else {
				break;
			}
			wShape = DRONE_SIZE + 2 * (bMaxSide * wSpread + wAmp);
		}
		if(wShape + LANE > wWidth) {
			continue;
		}

		/*
		 * Anywhere in the room as long as the lane stays free on the wave's side:
		 * one formation after another never makes the module swap sides.
		 */
		int16_t wOffset = rnd(pPlanner, wWidth - wShape - LANE + 1);
		if(isLaneLeft) {
			wOffset += LANE;
		}
		pSpawn->wX = wLeft + wOffset + bMaxSide * wSpread + wAmp;
		pSpawn->ubSpread = (uint8_t)wSpread;
		pSpawn->bAmp = (int8_t)(isMirrored ? -wAmp : wAmp);
		return 1;
	}
	return 0;
}

/*
 * Earliest distance from lFrom on at which ubCount members of ubFormation can
 * join without exceeding the limits, even at top speed.
 */
static int32_t makeRoom(
	const tPlanner *pPlanner, const tWaveLevel *pLevel, uint8_t ubFormation,
	uint8_t ubCount, int32_t lFrom
) {
	const tFormation *pFormation = &g_pFormations[ubFormation];
	for(;;) {
		uint8_t ubAlive = ubCount;
		uint8_t ubDark = pFormation->ubType == ENEMY_DARK;
		int32_t lNext = 0x7FFFFFFF;
		for(uint16_t i = pPlanner->pPlan->uwCount; i--;) {
			if(pPlanner->pEnd[i] <= lFrom) {
				/* All before this one appeared earlier still and are long gone */
				if(pPlanner->pEnd[i] <= lFrom - LONGEST_LIFE) {
					break;
				}
				continue;
			}
			const tSpawn *pOther = &pPlanner->pPlan->pSpawns[i];
			ubAlive += pOther->ubCount;
			ubDark += pOther->ubFormation == FORMATION_DARK;
			if(pPlanner->pEnd[i] < lNext) {
				lNext = pPlanner->pEnd[i];
			}
		}
		if(ubAlive <= pLevel->ubMaxAlive && ubDark <= pLevel->ubMaxDark) {
			return lFrom;
		}
		lFrom = lNext;
	}
}

/* Is a formation of this kind still around at distance d? */
static uint8_t isAlive(const tPlanner *pPlanner, uint8_t ubFormation, int32_t d) {
	for(uint16_t i = pPlanner->pPlan->uwCount; i--;) {
		if(pPlanner->pEnd[i] <= d - LONGEST_LIFE) {
			break;
		}
		if(
			pPlanner->pEnd[i] > d &&
			pPlanner->pPlan->pSpawns[i].ubFormation == ubFormation
		) {
			return 1;
		}
	}
	return 0;
}

/*
 * No formation is around while a gate is on the screen and still has to be shot
 * open. For a formation around from distance lFrom to lTo: 0 if it keeps clear
 * of all gates, else the distance at which the one it would meet is passed.
 * *pStart is then where the calm before that gate begins.
 */
static int32_t gateInWay(int32_t lFrom, int32_t lTo, int32_t *pStart) {
	for(uint8_t i = 0; i < GATE_COUNT; ++i) {
		/* Where the gate is in full view */
		int32_t lSeen = (int32_t)(GATE_ROW(i) + GATE_ROWS) * TUNNEL_TILE_SIZE - PLAY_HEIGHT;
		int32_t lStart = lSeen - GATE_ROWS * TUNNEL_TILE_SIZE - GATE_CALM_BEFORE;
		/* By then the module is at the gate, or through it */
		int32_t lEnd = lSeen + MODULE_SCREEN_Y + GATE_AFTER;
		if(lFrom < lEnd && lTo > lStart) {
			*pStart = lStart;
			return lEnd;
		}
	}
	return 0;
}

/* Where the calm before the next gate after distance d begins */
static int32_t nextGateStart(int32_t d) {
	int32_t lStart;
	/* Everything from d on meets it */
	return gateInWay(d, 0x7FFFFFFF, &lStart) ? lStart : 0x3FFFFFFF;
}

/*
 * The last formation before a gate: moved to the latest place from which it is
 * surely gone by lStart, shortened as far as that needs, so that the calm before
 * the gate is not longer than it has to be. It comes no earlier than lFrom.
 * Plans it into the plan's next place and returns its distance, -1 if none fits.
 */
static int32_t rearGuard(
	tPlanner *pPlanner, const tWaveLevel *pLevel, uint8_t ubPicked, uint8_t isOnly,
	int32_t lFrom,
	int32_t lStart, int32_t lStartY, uint8_t isLaneLeft
) {
	/* The one the wave has picked, else the ones which need the least room */
	const uint8_t pTry[] = {ubPicked, FORMATION_COLUMN, FORMATION_WEDGE};
	tSpawn *pSpawn = &pPlanner->pPlan->pSpawns[pPlanner->pPlan->uwCount];
	/* Where none fits at the latest place, a little earlier */
	for(int32_t lShift = 0; lShift <= REAR_SHIFT; lShift += REAR_SHIFT / 2) {
		for(uint8_t i = 0; i < (isOnly ? 1 : sizeof(pTry)); ++i) {
			uint8_t ubFormation = pTry[i];
			const tFormation *pFormation = &g_pFormations[ubFormation];
			for(
				int8_t bCount = pFormation->ubCount; bCount >= pFormation->ubCountMin;
				bCount -= pFormation->ubCountStep
			) {
				int32_t lAt = lStart - lShift -
					lifeDistance(ubFormation, bCount, SPEED_MAX);
				if(
					lAt < lFrom ||
					makeRoom(pPlanner, pLevel, ubFormation, bCount, lAt) != lAt ||
					(ubFormation == FORMATION_COLUMN && isAlive(pPlanner, FORMATION_DARK, lAt)) ||
					(ubFormation == FORMATION_DARK && isAlive(pPlanner, FORMATION_COLUMN, lAt))
				) {
					continue;
				}
				if(fit(
					pPlanner, ubFormation, bCount, (uint16_t)(lStartY - lAt), isLaneLeft, pSpawn
				)) {
					return lAt;
				}
			}
		}
	}
	return -1;
}

void wavePlan(
	tWavePlan *pPlan, uint32_t ulSeed, uint16_t uwSector,
	const uint32_t *pRock, uint16_t uwRows, uint16_t uwEndRows,
	const tWaveDef *pWaves
) {
	/* Large for the stack of an Amiga task */
	static tPlanner sPlanner;
	sPlanner.pRock = pRock;
	sPlanner.uwRows = uwRows;
	sPlanner.pPlan = pPlan;
	sPlanner.pWaves = pWaves;
	sPlanner.ulRng = ulSeed ^ 0x5EED0E17u;
	if(!sPlanner.ulRng) {
		sPlanner.ulRng = 1;
	}
	for(uint8_t i = 0; i < 8; ++i) {
		rnd(&sPlanner, 2);
	}
	pPlan->uwCount = 0;

	int32_t lStartY = (int32_t)uwRows * TUNNEL_TILE_SIZE - PLAY_HEIGHT;
	int32_t lLimit = lStartY - (int32_t)uwEndRows * TUNNEL_TILE_SIZE - pWaves->uwSectorEnd;
	int32_t d = uwSector ? pWaves->uwSectorStart : pWaves->uwQuietStart;
	uint8_t ubWave = 0, ubIntro = 0;
	/* The formation planned last: where it is, and whether it opened its wave */
	int32_t lPrevAt = 0;
	uint8_t isPrevFirst = 0;
	uint8_t isPastGate = 0;
	/* The span of the current or the last wave */
	int32_t lBusyStart = 0, lBusyEnd = 0;

	while(d < lLimit && pPlan->uwCount < WAVE_MAX_SPAWNS) {
		/* Later sectors start at the densest level */
		uint8_t ubLevel = pWaves->ubLevelCount - 1;
		while(!uwSector && ubLevel && d < pWaves->pLevels[ubLevel].uwFrom) {
			--ubLevel;
		}
		tWaveLevel sLevel = pWaves->pLevels[ubLevel];
		if(uwSector > 1) {
			uint16_t uwBeyond = uwSector - 1 > 8 ? 8 : uwSector - 1;
			sLevel.uwGap = sLevel.uwGap > pWaves->uwGapLeast + uwBeyond * pWaves->uwGapStep ?
				sLevel.uwGap - uwBeyond * pWaves->uwGapStep : pWaves->uwGapLeast;
			sLevel.uwRest = sLevel.uwRest > pWaves->uwRestLeast + uwBeyond * pWaves->uwRestStep ?
				sLevel.uwRest - uwBeyond * pWaves->uwRestStep : pWaves->uwRestLeast;
		}
		const tWaveLevel *pLevel = &sLevel;
		uint8_t isIntro = !uwSector && ubIntro < sizeof(s_pIntro);
		uint8_t isFiller = 0; /* columns while the newcomer has no room */
		int32_t lWaveStart = -1, lWaveEnd = 0;
		int32_t lLength = pLevel->uwWave + rnd(&sPlanner, 201);
		uint8_t isLaneLeft = rnd(&sPlanner, 2);
		uint8_t ubDarkInWave = 0, ubFailed = 0, ubTooLong = 0;
		uint8_t ubLast = FORMATION_COUNT;
		int32_t lGatePast = 0; /* the wave has ended at a gate */
		uint8_t isShort = 0;   /* only a column still fits before the gate */

		while(d < lLimit && pPlan->uwCount < WAVE_MAX_SPAWNS) {
			uint8_t ubFormation;
			if(isIntro) {
				/* The newcomer alone first; no room for more of it: a column */
				/* Just past a gate a late wave would stretch the calm: do not wait */
				isFiller |= lWaveStart < 0 && ubFailed >= (isPastGate ? 1 : INTRO_PATIENCE);
				ubFormation = (isFiller || (ubFailed >= 2 && lWaveStart >= 0)) ?
					FORMATION_COLUMN : s_pIntro[ubIntro];
			}
			else {
				ubFormation = pWaves->pMix[rnd(&sPlanner, pWaves->ubMixCount)];
				if(ubFormation == ubLast) {
					ubFormation = pWaves->pMix[rnd(&sPlanner, pWaves->ubMixCount)];
				}
				if(ubFormation == FORMATION_DARK && ubDarkInWave >= pLevel->ubMaxDark) {
					ubFormation = FORMATION_SNAKE;
				}
				/*
				 * A Dark Drone follows the module, which shoots at a column from
				 * below: better not both at once
				 */
				if(
					(ubFormation == FORMATION_COLUMN && isAlive(&sPlanner, FORMATION_DARK, d)) ||
					(ubFormation == FORMATION_DARK && isAlive(&sPlanner, FORMATION_COLUMN, d))
				) {
					ubFormation = rnd(&sPlanner, 2) ? FORMATION_WEDGE : FORMATION_SNAKE;
				}
				/* Too narrow for it: the column, two at least, fits almost anywhere */
				if(ubFailed) {
					ubFormation = FORMATION_COLUMN;
				}
			}
			if(isShort) {
				ubFormation = FORMATION_COLUMN;
				isFiller |= isIntro;
			}

			/*
			 * Full size or one less where the shape allows it. Where the limit of
			 * drones is near, four come at once rather than five later.
			 */
			const tFormation *pFormation = &g_pFormations[ubFormation];
			uint8_t ubCount = pFormation->ubCount;
			if(ubCount > 4 && pFormation->ubCountStep == 1) {
				ubCount -= rnd(&sPlanner, 2);
			}
			int32_t lAt = makeRoom(&sPlanner, pLevel, ubFormation, ubCount, d);
			while(lAt > d && ubCount >= 4 + pFormation->ubCountStep) {
				ubCount -= pFormation->ubCountStep;
				lAt = makeRoom(&sPlanner, pLevel, ubFormation, ubCount, d);
			}
			/* A gate ends the wave, the next formations come behind it */
			int32_t lStart;
			int32_t lPast = gateInWay(
				lAt, lAt + lifeDistance(ubFormation, ubCount, SPEED_MAX), &lStart
			);
			if(lPast) {
				/* Rather a column in its usual place than a hole before the gate */
				if(
					!isShort && (!isIntro || ubIntro) &&
					lAt + lifeDistance(FORMATION_COLUMN, ubCount, SPEED_MAX) <= lStart
				) {
					isShort = 1;
					continue;
				}
				/* One more may still go before it */
				/* While types are still being introduced, only the column */
				if(lAt < lLimit && (!isIntro || ubIntro)) {
					/* Part of the wave unless that makes it too long, else apart */
					int32_t lFrom = lPrevAt + pLevel->uwGap + (isPrevFirst ? FIRST_GAP : 0);
					int32_t lRear = -1;
					uint8_t isApart = 0;
					tSpawn *pRear = &pPlan->pSpawns[pPlan->uwCount];
					for(uint8_t i = 0; i < 2 && lRear < 0; ++i, lFrom = lBusyEnd + WAVE_BREAK) {
						lRear = rearGuard(
							&sPlanner, pLevel, isIntro ? FORMATION_COLUMN : ubFormation,
							isIntro, lFrom, lStart, lStartY, isLaneLeft
						);
						if(lRear < 0) {
							continue;
						}
						isApart = lRear >= lBusyEnd + WAVE_BREAK;
						if(!isApart && lRear + lifeDistance(
							pRear->ubFormation, pRear->ubCount, SPEED_CRUISE
						) - lBusyStart > WAVE_STRETCHED) {
							lRear = -1;
						}
					}
					if(lRear >= 0) {
						/* The wave it is part of, or one of its own */
						uint8_t isOpen = lWaveStart >= 0;
						/* Not the newcomer's wave: it comes later */
						isFiller |= !isOpen;
						ubWave += isOpen && isApart;
						pRear->ubWave = isOpen || isApart ? ubWave : ubWave - 1;
						int32_t lRearEnd = lRear +
							lifeDistance(pRear->ubFormation, pRear->ubCount, SPEED_CRUISE);
						sPlanner.pEnd[pPlan->uwCount] =
							lRear + lifeDistance(pRear->ubFormation, pRear->ubCount, SPEED_MAX);
						++pPlan->uwCount;
						isPrevFirst = isApart;
						lPrevAt = lRear;
						lBusyStart = isApart ? lRear : lBusyStart;
						lBusyEnd = lRearEnd > lBusyEnd ? lRearEnd : lBusyEnd;
						if(isOpen || isApart) {
							lWaveStart = lBusyStart;
						}
					}
				}
				if(lWaveStart >= 0) {
					lGatePast = lPast;
					break;
				}
				d = lPast;
				isPastGate = 1;
				continue;
			}
			int32_t lEnd = lAt + lifeDistance(ubFormation, ubCount, SPEED_CRUISE);
			if(lWaveStart >= 0 && lWaveEnd - lWaveStart >= WAVE_SHORTEST) {
				int32_t lGate = nextGateStart(lAt);
				if(lEnd > lGate - WAVE_BEFORE_GATE && lGate - lWaveStart > WAVE_STRETCHED) {
					break;
				}
			}
			if(lWaveStart >= 0 && lEnd - lWaveStart > pWaves->uwWaveLongest) {
				if(lWaveEnd - lWaveStart >= pLevel->uwWave || ++ubTooLong > 3) {
					break;
				}
				ubFailed = 2;
				continue;
			}
			tSpawn *pSpawn = &pPlan->pSpawns[pPlan->uwCount];
			if(lAt >= lLimit) {
				break;
			}
			if(!fit(
				&sPlanner, ubFormation, ubCount, (uint16_t)(lStartY - lAt), isLaneLeft, pSpawn
			)) {
				/*
				 * A wave must not start late, so then look a little further on at
				 * once; within a wave try the column first.
				 */
				if(++ubFailed > 2 || lWaveStart < 0) {
					d = lAt + 16;
				}
				continue;
			}
			pSpawn->ubWave = ubWave;
			/* It may have shrunk since */
			lEnd = lAt + lifeDistance(ubFormation, pSpawn->ubCount, SPEED_CRUISE);
			sPlanner.pEnd[pPlan->uwCount] =
				lAt + lifeDistance(ubFormation, pSpawn->ubCount, SPEED_MAX);
			++pPlan->uwCount;
			ubFailed = 0;
			ubLast = ubFormation;
			ubDarkInWave += ubFormation == FORMATION_DARK;
			isPrevFirst = lWaveStart < 0;
			lPrevAt = lAt;
			if(lWaveStart < 0) {
				lWaveStart = lAt;
			}
			if(lEnd > lWaveEnd) {
				lWaveEnd = lEnd;
			}
			lBusyStart = lWaveStart;
			lBusyEnd = lWaveEnd;
			d = lAt + pLevel->uwGap + (lWaveStart == lAt ? FIRST_GAP : 0);
			if(lWaveEnd - lWaveStart >= lLength) {
				break;
			}
			/* Never a hole inside a wave */
			if(d > lWaveEnd - 60) {
				d = lWaveEnd - 60;
			}
		}
		if(lWaveStart < 0) {
			break;
		}
		/* Past a gate the next wave comes at once, its calm has been the rest */
		d = lGatePast ? lGatePast : lWaveEnd + pLevel->uwRest;
		isPastGate = lGatePast != 0;
		++ubWave;
		if(isIntro && !isFiller) {
			++ubIntro;
		}
	}
}

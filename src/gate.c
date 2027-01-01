#include "gate.h"
#include <string.h>
#include "arena.h"
#include "mapdirty.h"

static tGate s_pGates[GATE_COUNT];
/* What the map held where the gates are */
static uint16_t s_pUnder[GATE_COUNT][GATE_ROWS][GATE_WIDTH_MAX];
static int8_t s_bBlast = -1; /* gate which is blowing up */
static uint8_t s_ubBlasts, s_ubBlastWait, s_ubCheckpoint;

/* The part in column ubCol, counted from the left end of the gate */
static tGatePart partAt(const tGate *pGate, uint8_t ubCol) {
	uint8_t ubWidth = pGate->ubWidth;
	if(pGate->isDestroyed) {
		return !ubCol ? GATE_PART_STUMP_L :
			ubCol == ubWidth - 1 ? GATE_PART_STUMP_R : GATE_PART_COUNT;
	}
	uint8_t isHurt = gateIsHurt(pGate->ubHp, pGate->ubHpMax);
	uint8_t ubPlates = (ubWidth - 4) / 2;
	tGatePart ePart;
	if(!ubCol) {
		ePart = GATE_PART_ANCHOR_L;
	}
	else if(ubCol == ubWidth - 1) {
		ePart = GATE_PART_ANCHOR_R;
	}
	else if(ubCol <= ubPlates || ubCol >= ubWidth - 1 - ubPlates) {
		if(isHurt && (ubCol & 1)) {
			return GATE_PART_HURT_PLATE_2;
		}
		ePart = GATE_PART_PLATE;
	}
	else {
		ePart = ubCol == ubPlates + 1 ? GATE_PART_LOCK_L :
			ubCol == ubWidth - 2 - ubPlates ? GATE_PART_LOCK_R : GATE_PART_LOCK_M;
		if(pGate->ubFlash) {
			return ePart - GATE_PART_LOCK_L + GATE_PART_LIT_L;
		}
	}
	return isHurt ? ePart + GATE_PART_HURT_ANCHOR_L : ePart;
}

/* Writes the gate's pictures into the map, to be drawn from the middle outwards */
static void paint(uint8_t ubGate, uint16_t **ppTiles) {
	const tGate *pGate = &s_pGates[ubGate];
	for(uint8_t n = 0; n < pGate->ubWidth; ++n) {
		int8_t bStep = (n + 1) / 2;
		uint8_t ubCol = (pGate->ubWidth - 1) / 2 + ((n & 1) ? bStep : -bStep);
		tGatePart ePart = partAt(pGate, ubCol);
		for(uint8_t r = 0; r < GATE_ROWS; ++r) {
			mapDirtyPaint(
				ppTiles, pGate->ubLeft + ubCol, pGate->uwRow + r, ePart == GATE_PART_COUNT ?
					s_pUnder[ubGate][r][ubCol] : PICTURE_GATE + ePart * GATE_ROWS + r
			);
		}
	}
}

static void stopEffects(void) {
	s_bBlast = -1;
	s_ubCheckpoint = 0;
}

void gatesReset(
	const uint32_t *pRock, uint16_t uwSector, uint16_t **ppTiles, const uint8_t *pHp
) {
	uint8_t ubHp = pHp[uwSector < GATE_HP_STEPS ? uwSector : GATE_HP_STEPS - 1];
	for(uint8_t i = 0; i < GATE_COUNT; ++i) {
		tGate *pGate = &s_pGates[i];
		memset(pGate, 0, sizeof(*pGate));
		/* Flight goes up: the gate's last flight row is its upper map row */
		pGate->uwRow = MAP_ROWS - GATE_ROWS - GATE_ROW(i);
		uint32_t ulRock = pRock[pGate->uwRow];
		uint8_t ubCol = 1;
		while(ulRock & (1uL << ubCol)) {
			++ubCol;
		}
		pGate->ubLeft = ubCol;
		while(ubCol < TUNNEL_COLS - 1 && !(ulRock & (1uL << ubCol))) {
			++ubCol;
		}
		pGate->ubWidth = ubCol - pGate->ubLeft;
		pGate->ubHp = pGate->ubHpMax = ubHp;
		for(uint8_t r = 0; r < GATE_ROWS; ++r) {
			for(uint8_t c = 0; c < pGate->ubWidth; ++c) {
				s_pUnder[i][r][c] = ppTiles[pGate->ubLeft + c][pGate->uwRow + r];
			}
		}
		paint(i, ppTiles);
	}
	stopEffects();
	mapDirtyDrawn();
}

void gatesRestore(uint16_t **ppTiles) {
	for(uint8_t i = 0; i < GATE_COUNT; ++i) {
		tGate *pGate = &s_pGates[i];
		if(!pGate->isDestroyed) {
			pGate->ubHp = pGate->ubHpMax;
		}
		pGate->ubFlash = 0;
		paint(i, ppTiles);
	}
	stopEffects();
}

tGateHit gatesOnShot(
	int16_t wX, int32_t lY, uint8_t ubPower, int32_t lCameraY, uint16_t **ppTiles
) {
	for(uint8_t i = 0; i < GATE_COUNT; ++i) {
		tGate *pGate = &s_pGates[i];
		int32_t lTop = (int32_t)pGate->uwRow * TUNNEL_TILE_SIZE;
		int16_t wLeft = pGate->ubLeft * TUNNEL_TILE_SIZE;
		int16_t wWidth = pGate->ubWidth * TUNNEL_TILE_SIZE;
		if(
			pGate->isDestroyed || lY < lTop || lY >= lTop + GATE_ROWS * TUNNEL_TILE_SIZE ||
			wX < wLeft || wX >= wLeft + wWidth
		) {
			continue;
		}
		int16_t wOff = wX - (wLeft + wWidth / 2);
		if(wOff < -GATE_LOCK_HALF || wOff > GATE_LOCK_HALF || lCameraY > lTop) {
			return GATE_BOUNCE;
		}
		tGateHit eHit = GATE_DAMAGE;
		if(pGate->ubHp > ubPower) {
			pGate->ubHp -= ubPower;
			pGate->ubFlash = GATE_FLASH_FRAMES;
		}
		else {
			pGate->ubHp = 0;
			pGate->ubFlash = 0;
			pGate->isDestroyed = 1;
			s_bBlast = i;
			s_ubBlasts = 0;
			s_ubBlastWait = 0;
			s_ubCheckpoint = CHECKPOINT_FRAMES;
			eHit = GATE_DESTROYED;
		}
		paint(i, ppTiles);
		return eHit;
	}
	return GATE_MISS;
}

uint8_t gatesUpdate(uint16_t **ppTiles, int16_t *pX, int32_t *pY) {
	for(uint8_t i = 0; i < GATE_COUNT; ++i) {
		if(s_pGates[i].ubFlash && !--s_pGates[i].ubFlash) {
			paint(i, ppTiles);
		}
	}
	if(s_ubCheckpoint) {
		--s_ubCheckpoint;
	}
	if(s_bBlast < 0) {
		return 0;
	}
	if(s_ubBlastWait) {
		--s_ubBlastWait;
		return 0;
	}
	s_ubBlastWait = GATE_BLAST_PERIOD - 1;
	const tGate *pGate = &s_pGates[s_bBlast];
	/* One every two tiles, from the middle outwards, left and right in turns */
	uint8_t ubCount = (pGate->ubWidth + 1) / 2;
	int8_t bStep = (s_ubBlasts + 1) / 2;
	uint8_t ubPlace = (ubCount - 1) / 2 + ((s_ubBlasts & 1) ? bStep : -bStep);
	*pX = pGate->ubLeft * TUNNEL_TILE_SIZE +
		(int16_t)((2 * ubPlace + 1) * pGate->ubWidth * TUNNEL_TILE_SIZE / (2 * ubCount));
	*pY = (int32_t)(pGate->uwRow + GATE_ROWS / 2) * TUNNEL_TILE_SIZE;
	if(++s_ubBlasts >= ubCount) {
		s_bBlast = -1;
	}
	return 1;
}

const tGate *gatesGet(uint8_t ubGate) {
	return &s_pGates[ubGate];
}

int8_t gatesCheckpoint(void) {
	for(int8_t i = GATE_COUNT - 1; i >= 0; --i) {
		if(s_pGates[i].isDestroyed) {
			return i;
		}
	}
	return -1;
}

void gatesRestartPosition(uint8_t ubGate, int32_t *pCameraY, int16_t *pModuleX) {
	const tGate *pGate = &s_pGates[ubGate];
	*pCameraY = (int32_t)pGate->uwRow * TUNNEL_TILE_SIZE - MODULE_SIZE - MODULE_SCREEN_Y;
	*pModuleX = pGate->ubLeft * TUNNEL_TILE_SIZE +
		pGate->ubWidth * TUNNEL_TILE_SIZE / 2 - MODULE_SIZE / 2;
}

uint8_t gatesCheckpointTimer(void) {
	return s_ubCheckpoint;
}

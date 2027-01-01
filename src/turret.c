#include "turret.h"
#include <string.h>
#include "arena.h"
#include "enemy.h"
#include "mapdirty.h"
#include "tunnel.h"

static tTurret s_pTurrets[TURRET_MAX];
static uint8_t s_ubCount;
static int32_t s_lHold;

/* Flight rows count from the start of the sector, map rows from its end */
#define MAP_ROW_OF(uwFlight) (MAP_ROWS - TURRET_ROWS - (uwFlight))

static tTurretPicture pictureOf(const tTurret *pTurret) {
	if(pTurret->ubState == TURRET_WRECK) {
		return TURRET_PICTURE_WRECK;
	}
	if(pTurret->ubFlash) {
		return TURRET_PICTURE_HIT;
	}
	if(pTurret->ubState == TURRET_CHARGE) {
		return pTurret->ubTimer < TURRET_CHARGE_FRAMES / 2 ?
			TURRET_PICTURE_CHARGE_1 : TURRET_PICTURE_CHARGE_2;
	}
	return TURRET_PICTURE_IDLE;
}

/* The head's column */
static uint8_t headCol(const tTurret *pTurret) {
	return pTurret->isRight ? pTurret->ubCol - 1 : pTurret->ubCol + 1;
}

static void paint(const tTurret *pTurret, uint16_t **ppTiles) {
	uint16_t uwPicture = PICTURE_TURRET +
		(pTurret->isRight * TURRET_PICTURE_COUNT + pictureOf(pTurret)) * TURRET_TILES;
	/* In the order of the tile set: base and head, upper row first */
	for(uint8_t r = 0; r < TURRET_ROWS; ++r) {
		mapDirtyPaint(ppTiles, pTurret->ubCol, pTurret->uwRow + r, uwPicture++);
		mapDirtyPaint(ppTiles, headCol(pTurret), pTurret->uwRow + r, uwPicture++);
	}
}

/* Is there rock in column ubWall and floor in column ubOpen in all these rows? */
static uint8_t isWall(
	const uint32_t *pRock, uint16_t uwFrom, uint16_t uwTo, uint8_t ubWall, uint8_t ubOpen
) {
	for(uint16_t y = uwFrom; y <= uwTo; ++y) {
		if(!(pRock[y] & (1uL << ubWall)) || (pRock[y] & (1uL << ubOpen))) {
			return 0;
		}
	}
	return 1;
}

/*
 * A place on the wall of one side at map row uwRow: the wall goes straight past
 * the turret, and below it the column of its head is open, so that shots from
 * there reach it. Returns the base's column, or 0.
 */
static uint8_t findSite(const uint32_t *pRock, uint16_t uwRow, uint8_t isRight) {
	uint32_t ulOpen = ~pRock[uwRow] & ((1uL << TUNNEL_COLS) - 1);
	if(!ulOpen) {
		return 0;
	}
	uint8_t ubOpen = isRight ?
		31 - __builtin_clz((unsigned)ulOpen) : (uint8_t)__builtin_ctzl(ulOpen);
	uint8_t ubWall = isRight ? ubOpen + 1 : ubOpen - 1;
	if(!isWall(pRock, uwRow - 1, uwRow + TURRET_ROWS, ubWall, ubOpen)) {
		return 0;
	}
	for(uint16_t y = uwRow + TURRET_ROWS; y < uwRow + TURRET_ROWS + TURRET_BELOW; ++y) {
		if(pRock[y] & (1uL << ubOpen)) {
			return 0;
		}
	}
	return ubWall;
}

/* Is flight row uwRow far enough from all gates? */
static uint8_t isClearOfGates(uint16_t uwRow) {
	for(uint8_t i = 0; i < GATE_COUNT; ++i) {
		if(
			uwRow + TURRET_GATE_CLEAR > GATE_ROW(i) &&
			uwRow < GATE_ROW(i) + TURRET_GATE_CLEAR
		) {
			return 0;
		}
	}
	return 1;
}

static uint16_t rnd(uint32_t *pRng, uint16_t uwLimit) {
	/* xorshift32, apart from the tunnel's and the waves' */
	uint32_t ulX = *pRng;
	ulX ^= ulX << 13;
	ulX ^= ulX >> 17;
	ulX ^= ulX << 5;
	*pRng = ulX;
	return (uint16_t)((ulX >> 16) % uwLimit);
}

void turretsReset(
	const uint32_t *pRock, uint32_t ulSeed, uint16_t uwSector, uint16_t **ppTiles,
	const uint8_t *pCount, const uint8_t *pHp
) {
	uint8_t ubWanted = pCount[
		uwSector < TURRET_COUNT_STEPS ? uwSector : TURRET_COUNT_STEPS - 1
	];
	ubWanted = ubWanted > TURRET_MAX ? TURRET_MAX : ubWanted;
	uint8_t ubHp = pHp[uwSector < GATE_HP_STEPS ? uwSector : GATE_HP_STEPS - 1];
	/* In the first sector only past the first gate, before the second one */
	uint16_t uwFrom = uwSector ? TURRET_FIRST_ROW : GATE_ROW(0) + TURRET_GATE_CLEAR;
	uint16_t uwTo = uwSector ? SECTOR_ROWS - TURRET_END_ROWS : GATE_ROW(1) - TURRET_GATE_CLEAR;
	uint32_t ulRng = ulSeed ^ 0x7C4A11EDu;
	if(!ulRng) {
		ulRng = 1;
	}
	for(uint8_t i = 0; i < 8; ++i) {
		rnd(&ulRng, 2);
	}

	s_ubCount = 0;
	s_lHold = 0x7FFFFFFF;
	/* One in each of equal stretches, TURRET_SPACING rows apart at the least */
	uint16_t uwLength = ubWanted ? (uwTo - uwFrom) / ubWanted : 0;
	for(uint8_t i = 0; i < ubWanted; ++i) {
		uint16_t uwStart = uwFrom + i * uwLength;
		uint16_t uwRoom = uwLength - TURRET_SPACING;
		uint16_t uwOffset = rnd(&ulRng, uwRoom);
		uint8_t isRight = rnd(&ulRng, 2);
		uint8_t isFound = 0;
		/* From the row drawn on, round the stretch */
		for(uint16_t n = 0; n < uwRoom && !isFound; ++n) {
			uint16_t uwFlight = uwStart + (uwOffset + n) % uwRoom;
			if(!isClearOfGates(uwFlight)) {
				continue;
			}
			for(uint8_t s = 0; s < 2 && !isFound; ++s) {
				uint8_t ubSide = isRight ^ s;
				uint16_t uwRow = MAP_ROW_OF(uwFlight);
				uint8_t ubCol = findSite(pRock, uwRow, ubSide);
				if(ubCol) {
					tTurret *pTurret = &s_pTurrets[s_ubCount++];
					memset(pTurret, 0, sizeof(*pTurret));
					pTurret->uwRow = uwRow;
					pTurret->ubCol = ubCol;
					pTurret->isRight = ubSide;
					pTurret->ubHp = pTurret->ubHpMax = ubHp;
					paint(pTurret, ppTiles);
					isFound = 1;
				}
			}
		}
	}
	mapDirtyDrawn();
}

void turretsRestore(uint16_t **ppTiles) {
	for(uint8_t i = 0; i < s_ubCount; ++i) {
		tTurret *pTurret = &s_pTurrets[i];
		if(pTurret->ubState != TURRET_WRECK) {
			pTurret->ubState = TURRET_IDLE;
			pTurret->ubHp = pTurret->ubHpMax;
		}
		pTurret->ubFlash = 0;
		paint(pTurret, ppTiles);
	}
	s_lHold = 0x7FFFFFFF;
}

void turretsHoldUntil(int32_t lCameraY) {
	s_lHold = lCameraY;
}

/*
 * No Dark Drone is around and no enemy shot in flight: the turret's shot is the
 * only one to be avoided. A Dark Drone which comes later fires only after it.
 * Collectors are looked at in enemiesCanDodge().
 */
static uint8_t isSkyQuiet(void) {
	for(uint8_t i = 0; i < ENEMY_SHOTS; ++i) {
		if(enemiesGetShot(i)->isActive) {
			return 0;
		}
	}
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = enemiesGet(i);
		if(pEnemy->ubState == ENEMY_ALIVE && pEnemy->ubType == ENEMY_DARK) {
			return 0;
		}
	}
	return 1;
}

int16_t turretsCentreX(const tTurret *pTurret) {
	return (pTurret->ubCol + !pTurret->isRight) * TUNNEL_TILE_SIZE;
}

/* The edge between wall and passage */
static int16_t wallX(const tTurret *pTurret) {
	return (pTurret->ubCol + !pTurret->isRight) * TUNNEL_TILE_SIZE;
}

void turretsMuzzle(const tTurret *pTurret, int16_t wTop, int16_t *pX, int16_t *pY) {
	*pX = pTurret->isRight ?
		wallX(pTurret) - TURRET_MUZZLE_X - ENEMY_SHOT_SIZE :
		wallX(pTurret) + TURRET_MUZZLE_X;
	*pY = wTop + TURRET_MUZZLE_Y;
}

uint8_t turretsUpdate(
	int32_t lCameraY, uint16_t **ppTiles, int16_t *pX
) {
	uint8_t ubEvents = 0;
	for(uint8_t i = 0; i < s_ubCount; ++i) {
		tTurret *pTurret = &s_pTurrets[i];
		int32_t lScreenY = (int32_t)pTurret->uwRow * TUNNEL_TILE_SIZE - lCameraY;
		uint8_t isChanged = 0;
		/* Nothing happens to one which waits out of sight */
		if(
			pTurret->ubState != TURRET_CHARGE && !pTurret->ubFlash &&
			(lScreenY < TURRET_SEEN_Y || lScreenY > TURRET_START_Y)
		) {
			continue;
		}
		if(pTurret->ubFlash) {
			isChanged = !--pTurret->ubFlash;
		}
		if(pTurret->ubState == TURRET_IDLE) {
			if(
				lScreenY >= TURRET_SEEN_Y && lScreenY <= TURRET_START_Y &&
				lCameraY <= s_lHold && isSkyQuiet()
			) {
				pTurret->ubState = TURRET_CHARGE;
				pTurret->ubTimer = 0;
				pTurret->ubTry = 0;
				isChanged = 1;
				ubEvents = 1;
				*pX = turretsCentreX(pTurret);
			}
		}
		else if(pTurret->ubState == TURRET_CHARGE) {
			if(pTurret->ubTimer < TURRET_CHARGE_FRAMES) {
				isChanged |= ++pTurret->ubTimer == TURRET_CHARGE_FRAMES / 2;
			}
			int16_t wShotX, wShotY;
			turretsMuzzle(pTurret, (int16_t)lScreenY, &wShotX, &wShotY);
			if(wShotY > TURRET_SHOT_Y_MAX) {
				/* Too near the module by now to be fair */
				pTurret->ubState = TURRET_IDLE;
				isChanged = 1;
			}
		}
		if(isChanged) {
			paint(pTurret, ppTiles);
		}
	}
	return ubEvents;
}

tTurretHit turretsOnShot(
	int16_t wX, int32_t lTop, int32_t lBottom, uint8_t ubPower, int32_t lCameraY,
	uint16_t **ppTiles, int32_t *pImpact, uint8_t *pTurret
) {
	for(uint8_t i = 0; i < s_ubCount; ++i) {
		tTurret *p = &s_pTurrets[i];
		int32_t lHeadTop = (int32_t)p->uwRow * TUNNEL_TILE_SIZE;
		int32_t lHeadBottom = lHeadTop + TURRET_ROWS * TUNNEL_TILE_SIZE - 1;
		int16_t wHead = headCol(p) * TUNNEL_TILE_SIZE;
		if(
			lBottom < lHeadTop || lTop > lHeadBottom || lHeadBottom < lCameraY ||
			p->ubState == TURRET_WRECK || wX + 1 < wHead || wX >= wHead + TUNNEL_TILE_SIZE
		) {
			continue;
		}
		*pImpact = lHeadBottom;
		*pTurret = i;
		tTurretHit eHit = TURRET_DAMAGE;
		if(p->ubHp > ubPower) {
			p->ubHp -= ubPower;
			p->ubFlash = TURRET_FLASH_FRAMES;
		}
		else {
			p->ubHp = 0;
			p->ubFlash = 0;
			p->ubState = TURRET_WRECK;
			eHit = TURRET_DESTROYED;
		}
		paint(p, ppTiles);
		return eHit;
	}
	return TURRET_MISS;
}

uint8_t turretsIsOnScreen(int32_t lCameraY) {
	for(uint8_t i = 0; i < s_ubCount; ++i) {
		int32_t lY = (int32_t)s_pTurrets[i].uwRow * TUNNEL_TILE_SIZE - lCameraY;
		if(
			lY > -TURRET_ROWS * TUNNEL_TILE_SIZE && lY < PLAY_HEIGHT &&
			s_pTurrets[i].ubState != TURRET_WRECK
		) {
			return 1;
		}
	}
	return 0;
}

uint8_t turretsIsWaiting(void) {
	for(uint8_t i = 0; i < s_ubCount; ++i) {
		if(
			s_pTurrets[i].ubState == TURRET_CHARGE &&
			s_pTurrets[i].ubTimer == TURRET_CHARGE_FRAMES
		) {
			return 1;
		}
	}
	return 0;
}

uint8_t turretsCount(void) {
	return s_ubCount;
}

const tTurret *turretsGet(uint8_t ubTurret) {
	return &s_pTurrets[ubTurret];
}

#ifdef AUTOPILOT
void turretsStress(int32_t lCameraY, uint16_t **ppTiles) {
	for(uint8_t i = 0; i < s_ubCount; ++i) {
		tTurret *pTurret = &s_pTurrets[i];
		int32_t lY = (int32_t)pTurret->uwRow * TUNNEL_TILE_SIZE - lCameraY;
		if(lY < 0 || lY > PLAY_HEIGHT - 32) {
			continue;
		}
		/* The strongest shots are flying: wrecks stand up to be shot again */
		if(pTurret->ubState == TURRET_WRECK) {
			pTurret->ubState = TURRET_IDLE;
			pTurret->ubHp = pTurret->ubHpMax;
		}
		pTurret->ubFlash = pTurret->ubFlash ? 0 : 2;
		paint(pTurret, ppTiles);
	}
}
#endif

uint8_t turretsTryFire(
	int32_t lCameraY, const tTurretTarget *pTarget, uint16_t **ppTiles, int16_t *pX
) {
	for(uint8_t i = 0; i < s_ubCount; ++i) {
		tTurret *pTurret = &s_pTurrets[i];
		if(
			pTurret->ubState != TURRET_CHARGE ||
			pTurret->ubTimer != TURRET_CHARGE_FRAMES || !isSkyQuiet()
		) {
			continue;
		}
		int16_t wShotX, wShotY;
		turretsMuzzle(
			pTurret,
			(int16_t)((int32_t)pTurret->uwRow * TUNNEL_TILE_SIZE - lCameraY),
			&wShotX, &wShotY
		);
		/* One way past it at a time: looking ahead takes long */
		tDodge sDodge = {
			.lCameraY = lCameraY, .uwSpeed = pTarget->uwSpeed, .wX = pTarget->wX,
			.lSideSpeed = pTarget->lSideSpeed, .wShotX = wShotX, .wShotY = wShotY
		};
		if(
			enemiesCanDodge(&sDodge, pTurret->ubTry++ % DODGE_PLANS) &&
			enemiesFire(wShotX, wShotY, pTarget->wX)
		) {
			pTurret->ubState = TURRET_FIRED;
			paint(pTurret, ppTiles);
			*pX = turretsCentreX(pTurret);
			return 1;
		}
		return 0;
	}
	return 0;
}

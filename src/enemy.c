#include "enemy.h"
#include <string.h>
#include "capsule.h"
#include "config.h"
#include "pickup.h"
#include "score.h"
#include "steer.h"
#include "tunnel.h"

/* Picture box hit by the player's shots, within the 32x32 drone */
#define TARGET_LEFT 2
#define TARGET_RIGHT 30
#define TARGET_TOP 4
#define TARGET_BOTTOM 28
/* Smaller box which crashes the module */
#define BODY_LEFT 5
#define BODY_RIGHT 27
#define BODY_TOP 7
#define BODY_BOTTOM 25
#define SHOT_CORE_LOW 2
#define SHOT_CORE_HIGH 8

#define DARK_HP 3
#define DARK_HOVER_Y 20
#define DARK_HOVER_STEP 40 /* second Dark Drone hangs lower */
#define DARK_SPEED 2       /* flying in */
#define DARK_LEAVE_SPEED 3
#define DARK_FIRST_WAIT 1  /* charges as soon as it is in place */
/*
 * After a hit: both barrels count once, and the Dark Drone lasts long enough to
 * get its first shot away.
 */
#define DARK_ARMOUR_FRAMES 12
#define DARK_WAIT 80
#define DARK_STAY 500      /* pixels of flight, see lifeDistance() in wave.c */
#define DARK_STAY_FRAMES 400
#define DARK_FOLLOW 1
#define DARK_DODGE 4       /* away from the walls */
#define DARK_LOOK_AHEAD 112
/* An island this far above makes it leave: it cannot cross one */
#define DARK_ISLAND_AHEAD 240
#define SHOT_FALL 0x280
#define SHOT_AIM_MAX 0x180

#define MINION_DIVE_EXTRA 0x80 /* faster once it dives */
#define MINION_DRIFT_FRAMES 25
#define MINION_TURN 0x100      /* sideways, 8.8 */

typedef struct tShotLevel {
	uint8_t ubPower;
	uint8_t isPierce;
} tShotLevel;

static const tShotLevel s_pShotLevels[SHOT_LEVELS] = SHOT_LEVEL_TABLE;
#ifdef AUTOPILOT
static uint16_t s_uwBig;
#endif

static const tWavePlan *s_pPlan;
static const uint32_t *s_pRock;
static uint16_t s_uwNext;
static tEnemy s_pEnemies[ENEMY_MAX];
static tEnemyShot s_pShots[ENEMY_SHOTS];
static uint8_t s_pKills[WAVE_MAX_SPAWNS];
static uint16_t s_uwCleared, s_uwKills;

typedef struct tGroup {
	uint8_t ubSize, ubKills, isDropping;
} tGroup;

static tGroup s_pGroups[MINION_GROUPS];
static uint8_t s_ubMinionKills; /* every second one leaves energy */

void enemiesReset(const tWavePlan *pPlan, const uint32_t *pRock) {
	s_pPlan = pPlan;
	s_pRock = pRock;
	s_uwNext = 0;
	s_uwCleared = s_uwKills = 0;
	memset(s_pEnemies, 0, sizeof(s_pEnemies));
	memset(s_pShots, 0, sizeof(s_pShots));
	memset(s_pKills, 0, sizeof(s_pKills));
	memset(s_pGroups, 0, sizeof(s_pGroups));
	s_ubMinionKills = 0;
	capsuleReset(pRock);
}

void enemiesSkipTo(int32_t lCameraY) {
	while(s_uwNext < s_pPlan->uwCount && s_pPlan->pSpawns[s_uwNext].uwTriggerY > lCameraY) {
		++s_uwNext;
	}
}

/* A free slot, else one whose explosion can be cut short */
static tEnemy *findSlot(void) {
	tEnemy *pBoom = 0;
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		if(s_pEnemies[i].ubState == ENEMY_FREE) {
			return &s_pEnemies[i];
		}
		if(s_pEnemies[i].ubState == ENEMY_BOOM) {
			pBoom = &s_pEnemies[i];
		}
	}
	return pBoom;
}

static void findClearance(tEnemy *pEnemy);

static void spawn(uint16_t uwSpawn, int32_t lCameraY) {
	const tSpawn *pSpawn = &s_pPlan->pSpawns[uwSpawn];
	const tFormation *pFormation = &g_pFormations[pSpawn->ubFormation];
#ifdef AUTOPILOT
	s_uwBig += pSpawn->ubCount >= CAPSULE_MIN_FORMATION;
#endif
	for(uint8_t i = 0; i < pSpawn->ubCount; ++i) {
		int16_t wHoverY = DARK_HOVER_Y;
		for(uint8_t j = 0; j < ENEMY_MAX; ++j) {
			const tEnemy *pOther = &s_pEnemies[j];
			if(
				pOther->ubState == ENEMY_ALIVE && pOther->ubType == ENEMY_DARK &&
				pOther->wHoverY == wHoverY
			) {
				wHoverY += DARK_HOVER_STEP;
			}
		}
		tEnemy *pEnemy = findSlot();
		if(!pEnemy) {
			return;
		}
		memset(pEnemy, 0, sizeof(*pEnemy));
		pEnemy->ubState = ENEMY_ALIVE;
		pEnemy->ubType = pFormation->ubType;
		pEnemy->uwSpawn = uwSpawn;
		pEnemy->ubMember = i;
		if(pFormation->ubType == ENEMY_DARK) {
			pEnemy->ubHp = DARK_HP;
			pEnemy->ubPhase = DARK_ENTER;
			pEnemy->wX = pSpawn->wX;
			pEnemy->wScreenY = -DRONE_SIZE;
			pEnemy->wMinX = pEnemy->wMaxX = pSpawn->wX;
			pEnemy->wHoverY = wHoverY;
			pEnemy->lY = lCameraY - DRONE_SIZE;
			/* It appears clear of the walls, not only moves clear of them */
			findClearance(pEnemy);
			pEnemy->wX = pEnemy->wX < pEnemy->wMinX ? pEnemy->wMinX :
				pEnemy->wX > pEnemy->wMaxX ? pEnemy->wMaxX : pEnemy->wX;
		}
		else {
			pEnemy->ubHp = 1;
			waveMemberPos(pSpawn, i, 0, &pEnemy->wX, &pEnemy->lY);
		}
	}
}

static uint8_t isRock(int16_t wX, int32_t lY) {
	return (s_pRock[lY / TUNNEL_TILE_SIZE] >> (wX / TUNNEL_TILE_SIZE)) & 1;
}

static int16_t stepTo(int16_t wValue, int16_t wTarget, int16_t wStep) {
	if(wTarget > wValue) {
		return wTarget - wValue > wStep ? wValue + wStep : wTarget;
	}
	return wValue - wTarget > wStep ? wValue - wStep : wTarget;
}

/*
 * The bounds for the left edge of a Dark Drone at lY which keep it clear of
 * rock, in the open part it is in, looking lAhead pixels up: the walls there
 * scroll down to it. Returns 0 if no such part spans that whole stretch.
 */
static uint8_t clearBand(tEnemy *pEnemy, int32_t lY, int32_t lAhead) {
	int32_t lFirst = (lY - lAhead) / TUNNEL_TILE_SIZE;
	int32_t lOwn = lY / TUNNEL_TILE_SIZE;
	/* Flying in slowly it moves down the map: look a little behind too */
	int32_t lLast = (lY + DRONE_SIZE - 1 + 8) / TUNNEL_TILE_SIZE;
	uint32_t ulRock = 0, ulHere = 0;
	for(int32_t y = lFirst < 0 ? 0 : lFirst; y <= lLast; ++y) {
		ulRock |= s_pRock[y];
		if(y >= lOwn) {
			ulHere |= s_pRock[y];
		}
	}
	int16_t wCentre = pEnemy->wX + DRONE_SIZE / 2;
	int16_t wBestDistance = 0x7FFF;
	for(uint8_t c = 0; c < TUNNEL_COLS; ++c) {
		if(ulRock & (1uL << c)) {
			continue;
		}
		int16_t wLeft = c * TUNNEL_TILE_SIZE;
		while(c + 1 < TUNNEL_COLS && !(ulRock & (1uL << (c + 1)))) {
			++c;
		}
		int16_t wRight = (c + 1) * TUNNEL_TILE_SIZE - DRONE_SIZE;
		if(wRight < wLeft) {
			continue;
		}
		int16_t wDistance = 0;
		int16_t wNearest = pEnemy->wX;
		if(wNearest < wLeft) {
			wDistance = wLeft - wCentre;
			wNearest = wLeft;
		}
		else if(wNearest > wRight) {
			wDistance = wCentre - wRight - DRONE_SIZE;
			wNearest = wRight;
		}
		if(wDistance >= wBestDistance) {
			continue;
		}
		/* Not a part which only an island or a wall leads to */
		int16_t wFrom = pEnemy->wX < wNearest ? pEnemy->wX : wNearest;
		int16_t wTo = (pEnemy->wX < wNearest ? wNearest : pEnemy->wX) + DRONE_SIZE - 1;
		uint32_t ulWay = ((2uL << (wTo / TUNNEL_TILE_SIZE)) - 1) &
			~((1uL << (wFrom / TUNNEL_TILE_SIZE)) - 1);
		if(lAhead && (ulHere & ulWay)) {
			continue;
		}
		wBestDistance = wDistance;
		pEnemy->wMinX = wLeft;
		pEnemy->wMaxX = wRight;
	}
	return wBestDistance != 0x7FFF;
}

/* Looks as far ahead as the tunnel allows */
static void findClearance(tEnemy *pEnemy) {
	for(int32_t lAhead = DARK_LOOK_AHEAD; lAhead >= 0; lAhead -= DARK_LOOK_AHEAD / 4) {
		if(clearBand(pEnemy, pEnemy->lY, lAhead)) {
			return;
		}
	}
}

/* Is there an island in the map rows about to scroll down to lY? */
static uint8_t isIslandAhead(int32_t lY) {
	int32_t lFirst = (lY - DARK_ISLAND_AHEAD) / TUNNEL_TILE_SIZE;
	for(int32_t y = lFirst < 0 ? 0 : lFirst; y <= (lY + DRONE_SIZE) / TUNNEL_TILE_SIZE; ++y) {
		/* Rock in two parts means one open run; more make an island */
		uint32_t ulOpen = ~s_pRock[y] & ((1uL << TUNNEL_COLS) - 1);
		ulOpen += ulOpen & (0 - ulOpen); /* carries away the lowest run */
		if(ulOpen & (ulOpen - 1)) {
			return 1;
		}
	}
	return 0;
}

static tEnemyShot *findShot(void) {
	for(uint8_t i = 0; i < ENEMY_SHOTS; ++i) {
		if(!s_pShots[i].isActive) {
			return &s_pShots[i];
		}
	}
	return 0;
}

/* A new shot from screen (wX, wY), aimed at the module at wPlayerX */
static void aimShot(tEnemyShot *pShot, int16_t wX, int16_t wY, int16_t wPlayerX) {
	int32_t lDx = wPlayerX + (MODULE_SIZE - ENEMY_SHOT_SIZE) / 2 - wX;
	int32_t lDy = MODULE_SCREEN_Y + (MODULE_SIZE - ENEMY_SHOT_SIZE) / 2 - wY;
	int32_t lAim = lDy > 0 ? lDx * SHOT_FALL / lDy : 0;
	lAim = lAim > SHOT_AIM_MAX ? SHOT_AIM_MAX : lAim;
	lAim = lAim < -SHOT_AIM_MAX ? -SHOT_AIM_MAX : lAim;
	pShot->isActive = 1;
	pShot->lX = (int32_t)wX << 8;
	pShot->lY = (int32_t)wY << 8;
	pShot->wDx = (int16_t)lAim;
	pShot->wDy = SHOT_FALL;
}

uint8_t enemiesFire(int16_t wX, int16_t wY, int16_t wPlayerX) {
	tEnemyShot *pShot = findShot();
	if(!pShot) {
		return 0;
	}
	aimShot(pShot, wX, wY, wPlayerX);
	return 1;
}

/* One slow shot towards where the module is now */
static void fire(const tEnemy *pEnemy, int16_t wPlayerX) {
	enemiesFire(
		pEnemy->wX + (DRONE_SIZE - ENEMY_SHOT_SIZE) / 2,
		pEnemy->wScreenY + DRONE_SIZE - ENEMY_SHOT_SIZE, wPlayerX
	);
}

static void updateDark(tEnemy *pEnemy, int32_t lCameraY, uint16_t uwScroll, int16_t wPlayerX) {
	pEnemy->uwTravel += uwScroll;
	if(
		pEnemy->ubPhase != DARK_LEAVE &&
		(
			pEnemy->uwTravel > DARK_STAY || pEnemy->uwT > DARK_STAY_FRAMES ||
			(!(pEnemy->uwT & 3) && isIslandAhead(lCameraY + pEnemy->wScreenY))
		)
	) {
		pEnemy->ubPhase = DARK_LEAVE;
	}

	int16_t wWanted = pEnemy->wX;
	int16_t wFollow = DARK_FOLLOW;
	switch(pEnemy->ubPhase) {
		case DARK_ENTER:
			pEnemy->wScreenY += DARK_SPEED;
			if(pEnemy->wScreenY >= pEnemy->wHoverY) {
				pEnemy->ubPhase = DARK_HOVER;
				pEnemy->ubTimer = DARK_FIRST_WAIT;
			}
			break;
		case DARK_HOVER:
			wWanted = wPlayerX;
			if(pEnemy->ubTimer) {
				--pEnemy->ubTimer;
			}
			else if(findShot()) {
				pEnemy->ubPhase = DARK_CHARGE;
				pEnemy->ubTimer = DARK_CHARGE_FRAMES;
			}
			break;
		case DARK_CHARGE:
			/* Stands still, which is part of the warning */
			if(!--pEnemy->ubTimer) {
				fire(pEnemy, wPlayerX);
				pEnemy->ubPhase = DARK_HOVER;
				pEnemy->ubTimer = DARK_WAIT;
			}
			break;
		default:
			pEnemy->wScreenY -= DARK_LEAVE_SPEED;
			if(pEnemy->wScreenY <= -DRONE_SIZE) {
				pEnemy->ubState = ENEMY_FREE;
				return;
			}
			break;
	}
	pEnemy->lY = lCameraY + pEnemy->wScreenY;
	/* The walls move slowly: every fourth frame is enough to look at them */
	if(!(pEnemy->uwT & 3)) {
		findClearance(pEnemy);
	}
	/* Hurry only if the walls close in */
	if(pEnemy->wX < pEnemy->wMinX || pEnemy->wX > pEnemy->wMaxX) {
		wFollow = DARK_DODGE;
		wWanted = pEnemy->wX;
	}
	wWanted = wWanted < pEnemy->wMinX ? pEnemy->wMinX : wWanted;
	wWanted = wWanted > pEnemy->wMaxX ? pEnemy->wMaxX : wWanted;
	pEnemy->wX = stepTo(pEnemy->wX, wWanted, wFollow);
}

static void moveShot(tEnemyShot *pShot, int32_t lCameraY) {
	pShot->lX += pShot->wDx;
	pShot->lY += pShot->wDy;
	int16_t wX = pShot->lX >> 8, wY = pShot->lY >> 8;
	if(
		wY > PLAY_HEIGHT - ENEMY_SHOT_SIZE || wX < 0 || wX > 320 - ENEMY_SHOT_SIZE ||
		isRock(wX + ENEMY_SHOT_SIZE / 2, lCameraY + wY + ENEMY_SHOT_SIZE / 2)
	) {
		pShot->isActive = 0;
	}
}

static void updateShots(int32_t lCameraY) {
	for(uint8_t i = 0; i < ENEMY_SHOTS; ++i) {
		if(s_pShots[i].isActive) {
			moveShot(&s_pShots[i], lCameraY);
		}
	}
}

/* Kept in screen pixels, so that neither speed nor a loop of the map moves it */
static void updateMinion(tEnemy *pEnemy, int32_t lCameraY, int16_t wPlayerX) {
	int32_t lFall = pEnemy->wMinionFall;
	if((pEnemy->lMinionY >> 8) < MINION_LOCK_Y) {
		int16_t wDx = wPlayerX - (int16_t)(pEnemy->lMinionX >> 8);
		int16_t wWanted = wDx > 8 ? MINION_TURN : wDx < -8 ? -MINION_TURN : 0;
		if(pEnemy->uwT > MINION_DRIFT_FRAMES) {
			pEnemy->wMinionDx = wWanted;
		}
	}
	else {
		pEnemy->wMinionDx = 0;
		lFall += MINION_DIVE_EXTRA;
	}
	pEnemy->lMinionX += pEnemy->wMinionDx;
	pEnemy->lMinionY += lFall;
	/* The walls of the cavern are never wider than three tiles */
	int32_t lMin = 3L * TUNNEL_TILE_SIZE << 8;
	int32_t lMax = (320L - 3 * TUNNEL_TILE_SIZE - DRONE_SIZE) << 8;
	pEnemy->lMinionX = pEnemy->lMinionX < lMin ? lMin :
		pEnemy->lMinionX > lMax ? lMax : pEnemy->lMinionX;
	pEnemy->wX = pEnemy->lMinionX >> 8;
	pEnemy->lY = lCameraY + (pEnemy->lMinionY >> 8);
	if((pEnemy->lMinionY >> 8) >= PLAY_HEIGHT) {
		pEnemy->ubState = ENEMY_FREE;
	}
}

void enemiesStartGroup(uint8_t ubGroup, uint8_t ubSize, uint8_t isDropping) {
	tGroup *pGroup = &s_pGroups[ubGroup % MINION_GROUPS];
	pGroup->ubSize = ubSize;
	pGroup->ubKills = 0;
	pGroup->isDropping = isDropping;
}

uint8_t enemiesSpawnMinion(
	uint8_t ubGroup, int16_t wX, int16_t wY, int16_t wDrift, uint16_t uwFall
) {
	tEnemy *pEnemy = findSlot();
	if(!pEnemy) {
		return 0;
	}
	memset(pEnemy, 0, sizeof(*pEnemy));
	pEnemy->ubState = ENEMY_ALIVE;
	pEnemy->ubType = ENEMY_COLLECTOR;
	pEnemy->ubHp = 1;
	pEnemy->uwSpawn = SPAWN_MINION + ubGroup % MINION_GROUPS;
	pEnemy->lMinionX = (int32_t)wX << 8;
	pEnemy->lMinionY = (int32_t)wY << 8;
	pEnemy->wMinionDx = wDrift;
	pEnemy->wMinionFall = uwFall;
	pEnemy->wX = wX;
	return 1;
}

uint8_t enemiesMinionsAlive(void) {
	uint8_t ubCount = 0;
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = &s_pEnemies[i];
		ubCount += (
			pEnemy->ubState == ENEMY_ALIVE && pEnemy->uwSpawn != SPAWN_NONE &&
			(pEnemy->uwSpawn & SPAWN_MINION)
		);
	}
	return ubCount;
}

static void boomAt(int16_t wX, int16_t wY, int32_t lCameraY, uint8_t ubType) {
	tEnemy *pEnemy = findSlot();
	if(!pEnemy) {
		return;
	}
	memset(pEnemy, 0, sizeof(*pEnemy));
	pEnemy->ubState = ENEMY_BOOM;
	pEnemy->ubType = ubType;
	pEnemy->ubTimer = BOOM_FRAMES;
	pEnemy->uwSpawn = SPAWN_NONE;
	pEnemy->wX = wX - DRONE_SIZE / 2;
	pEnemy->lY = lCameraY + wY - DRONE_SIZE / 2;
}

void enemiesBoom(int16_t wX, int16_t wY, int32_t lCameraY) {
	boomAt(wX, wY, lCameraY, ENEMY_DARK); /* the medium size */
}

void enemiesCellBoom(int16_t wX, int16_t wY, int32_t lCameraY) {
	boomAt(wX, wY, lCameraY, ENEMY_CELL_BOOM);
}

void enemiesDestroyAll(void) {
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		tEnemy *pEnemy = &s_pEnemies[i];
		if(pEnemy->ubState == ENEMY_ALIVE) {
			pEnemy->ubState = ENEMY_BOOM;
			pEnemy->ubTimer = BOOM_FRAMES;
			pEnemy->ubFlash = 0;
			pEnemy->uwSpawn = SPAWN_NONE;
		}
	}
	memset(s_pShots, 0, sizeof(s_pShots));
}

void enemiesShift(int32_t lDy) {
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		s_pEnemies[i].lY += lDy;
	}
}

void enemiesUpdate(int32_t lCameraY, uint16_t uwScroll, int16_t wPlayerX) {
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		tEnemy *pEnemy = &s_pEnemies[i];
		if(pEnemy->ubState == ENEMY_FREE) {
			continue;
		}
		if(pEnemy->ubFlash) {
			--pEnemy->ubFlash;
		}
		if(pEnemy->ubArmour) {
			--pEnemy->ubArmour;
		}
		if(pEnemy->ubState == ENEMY_BOOM) {
			if(!--pEnemy->ubTimer) {
				pEnemy->ubState = ENEMY_FREE;
			}
			continue;
		}
		++pEnemy->uwT;
		if(pEnemy->uwSpawn & SPAWN_MINION) {
			updateMinion(pEnemy, lCameraY, wPlayerX);
		}
		else if(pEnemy->ubType == ENEMY_DARK) {
			updateDark(pEnemy, lCameraY, uwScroll, wPlayerX);
		}
		else {
			waveMemberPos(
				&s_pPlan->pSpawns[pEnemy->uwSpawn], pEnemy->ubMember, pEnemy->uwT,
				&pEnemy->wX, &pEnemy->lY
			);
			if(pEnemy->lY - lCameraY >= PLAY_HEIGHT) {
				pEnemy->ubState = ENEMY_FREE;
			}
		}
	}
	updateShots(lCameraY);

	while(s_uwNext < s_pPlan->uwCount && lCameraY <= s_pPlan->pSpawns[s_uwNext].uwTriggerY) {
		/* Formations far behind were jumped over, not flown past */
		if(s_pPlan->pSpawns[s_uwNext].uwTriggerY - lCameraY < 48) {
			spawn(s_uwNext, lCameraY);
		}
		++s_uwNext;
	}
}

/* A shot down formation's last drone: capsule and bonus */
static void completeFormation(const tEnemy *pEnemy, int32_t lCameraY) {
	int16_t wX = pEnemy->wX + DRONE_SIZE / 2;
	int32_t lY = pEnemy->lY + DRONE_SIZE / 2;
	capsuleDrop(wX, lY);
	scoreAdd(SCORE_FORMATION);
	capsuleShowBonus(wX, lY, lCameraY);
}

static void damageMinion(const tEnemy *pEnemy, int32_t lCameraY) {
	tGroup *pGroup = &s_pGroups[pEnemy->uwSpawn - SPAWN_MINION];
	if(!(++s_ubMinionKills & 1) && pGroup->isDropping) {
		pickupDrop(pEnemy->wX + DRONE_SIZE / 2, pEnemy->lY - lCameraY + DRONE_SIZE / 2);
	}
	if(++pGroup->ubKills == pGroup->ubSize && pGroup->ubSize >= CAPSULE_MIN_FORMATION) {
		completeFormation(pEnemy, lCameraY);
	}
}

/*
 * Takes ubPower of the drone's hits and counts the points; the last of a
 * formation may give the bonus and leave a capsule
 */
static void damage(tEnemy *pEnemy, uint8_t ubPower, int32_t lCameraY) {
	pEnemy->ubFlash = FLASH_FRAMES;
	if(pEnemy->ubHp > ubPower) {
		pEnemy->ubHp -= ubPower;
		return;
	}
	pEnemy->ubHp = 0;
	pEnemy->ubState = ENEMY_BOOM;
	pEnemy->ubTimer = BOOM_FRAMES;
	pEnemy->ubFlash = 0;
	++s_uwKills;
	scoreAdd(pEnemy->ubType == ENEMY_DARK ? SCORE_DARK : SCORE_COLLECTOR);
	uint16_t uwSpawn = pEnemy->uwSpawn;
	if(uwSpawn & SPAWN_MINION) {
		damageMinion(pEnemy, lCameraY);
		return;
	}
	uint8_t ubCount = s_pPlan->pSpawns[uwSpawn].ubCount;
	/* Members which got away or were never made are not among the kills */
	if(++s_pKills[uwSpawn] == ubCount) {
		++s_uwCleared;
		if(ubCount >= CAPSULE_MIN_FORMATION) {
			completeFormation(pEnemy, lCameraY);
		}
	}
}

int32_t enemiesHitByShot(
	int16_t wX, uint8_t ubWidth, int32_t lTop, int32_t lBottom, int32_t lCameraY,
	uint8_t ubShot, uint8_t ubLevel
) {
	const tShotLevel *pLevel = &s_pShotLevels[ubLevel];
	uint8_t ubBit = 1 << ubShot;
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		tEnemy *pEnemy = &s_pEnemies[i];
		if(
			pEnemy->ubState != ENEMY_ALIVE ||
			wX + ubWidth <= pEnemy->wX + TARGET_LEFT || wX >= pEnemy->wX + TARGET_RIGHT ||
			lBottom < pEnemy->lY + TARGET_TOP || lTop >= pEnemy->lY + TARGET_BOTTOM ||
			/* Not yet on the screen */
			pEnemy->lY + TARGET_BOTTOM <= lCameraY
		) {
			continue;
		}
		if(pLevel->isPierce) {
			if(pEnemy->ubHitBy & ubBit) {
				continue;
			}
			pEnemy->ubHitBy |= ubBit;
		}
		int32_t lImpact = pEnemy->lY + TARGET_BOTTOM;
		uint8_t isShielded = 0;
		if(pEnemy->ubType == ENEMY_DARK) {
			/* No damage while it flies in or right after a hit */
			isShielded = pEnemy->ubPhase == DARK_ENTER || pEnemy->ubArmour;
			if(!isShielded) {
				pEnemy->ubArmour = DARK_ARMOUR_FRAMES;
			}
		}
		if(!isShielded) {
			damage(pEnemy, pLevel->ubPower, lCameraY);
		}
		if(!pLevel->isPierce) {
			return lImpact;
		}
	}
	return -1;
}

void enemiesForgetShot(uint8_t ubShot) {
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		s_pEnemies[i].ubHitBy &= ~(1 << ubShot);
	}
}

/*
 * The look ahead keeps this much further from drones and shots: the camera's
 * fraction is not known to it
 */
#define DODGE_MARGIN 1
#define DODGE_STEP 28        /* between the places the plans move to */
#define DODGE_AFTER 20       /* frames to live once the shot is past */
#define DODGE_FRAMES_MAX 160

/* Drones of this look ahead whose frames have had to be gone through */
static uint8_t s_ubDodgeDrones;
/* The module's left edge in each frame of the plan looked at */
static int16_t s_pDodgeX[DODGE_FRAMES_MAX];

/*
 * Does member ubMember of formation uwSpawn, wT0 frames old now (negative: it
 * appears so many frames from now), crash into the module on its planned way
 * of uwFrames frames? Only the frames in which it is at the module's height are
 * looked at: there are but a few.
 */
static uint8_t isDroneInWay(
	const tDodge *pDodge, uint16_t uwSpawn, uint8_t ubMember, int16_t wT0,
	uint16_t uwFrames
) {
	const tSpawn *pSpawn = &s_pPlan->pSpawns[uwSpawn];
	const tFormation *pFormation = &g_pFormations[pSpawn->ubFormation];
	/* Its top on the screen now; it comes down at its and the flight's speed */
	int32_t lY = (int32_t)pSpawn->uwTriggerY - DRONE_SIZE +
		((int32_t)wT0 * pFormation->uwSpeed >> 8) -
		pFormation->pMembers[ubMember].ubLag - pDodge->lCameraY;
	int32_t lRate = (int32_t)pFormation->uwSpeed + pDodge->uwSpeed;
	int32_t lFrom = (MODULE_SCREEN_Y + HIT_TOP - DODGE_MARGIN - BODY_BOTTOM - lY) *
		256 / lRate - 1;
	int32_t lTo = (MODULE_SCREEN_Y + HIT_BOTTOM + DODGE_MARGIN - BODY_TOP - lY) *
		256 / lRate + 2;
	lFrom = lFrom < -wT0 ? -wT0 : lFrom;
	lFrom = lFrom < 0 ? 0 : lFrom;
	lTo = lTo >= uwFrames ? uwFrames - 1 : lTo;
	if(lFrom <= lTo && ++s_ubDodgeDrones > DODGE_DRONES_MAX) {
		return 1;
	}
	for(int32_t f = lFrom; f <= lTo; ++f) {
		int16_t wDroneX;
		int32_t lDroneY;
		waveMemberPos(pSpawn, ubMember, (uint16_t)(wT0 + f), &wDroneX, &lDroneY);
		int16_t wX = s_pDodgeX[f];
		int32_t lScreenY = lDroneY - pDodge->lCameraY + (f * pDodge->uwSpeed >> 8);
		if(
			wX + HIT_RIGHT + DODGE_MARGIN >= wDroneX + BODY_LEFT &&
			wX + HIT_LEFT - DODGE_MARGIN < wDroneX + BODY_RIGHT &&
			MODULE_SCREEN_Y + HIT_BOTTOM + DODGE_MARGIN >= lScreenY + BODY_TOP &&
			MODULE_SCREEN_Y + HIT_TOP - DODGE_MARGIN < lScreenY + BODY_BOTTOM
		) {
			return 1;
		}
	}
	return 0;
}

/*
 * The module's way of plan ubPlan against the walls and the shot. Returns the
 * frames it takes to get past the shot, 0 if it does not.
 */
static uint16_t planWay(const tDodge *pDodge, uint8_t ubPlan) {
	static const int8_t pPlace[DODGE_PLANS] = {0, -1, 1, -2, 2};
	tEnemyShot sShot;
	aimShot(&sShot, pDodge->wShotX, pDodge->wShotY, pDodge->wX);
	int32_t lX = (int32_t)pDodge->wX << 8, lSpeed = pDodge->lSideSpeed;
	int16_t wPlace = pDodge->wX + pPlace[ubPlan] * DODGE_STEP;
	int8_t bHeld = lSpeed > 0 ? 1 : lSpeed < 0 ? -1 : 0;
	uint32_t ulScrolled = 0;
	uint8_t ubAfter = 0;

	for(uint16_t uwFrame = 0; uwFrame < DODGE_FRAMES_MAX; ++uwFrame) {
		if(uwFrame) {
			int iWay = bHeld;
			if(uwFrame > DODGE_REACT_FRAMES) {
				int16_t wWill = (int16_t)((lX + lSpeed * 2) >> 8);
				iWay = wWill < wPlace - 2 ? 1 : wWill > wPlace + 2 ? -1 : 0;
			}
			steerSideways(&lX, &lSpeed, iWay);
			ulScrolled += pDodge->uwSpeed;
		}
		int32_t lCamera = pDodge->lCameraY - (int32_t)(ulScrolled >> 8);
		int16_t wX = (int16_t)(lX >> 8);
		s_pDodgeX[uwFrame] = wX;
		if(wX < 0 || wX > 320 - MODULE_SIZE) {
			return 0;
		}
		/* The rock under the hitbox, a bit for each column */
		uint32_t ulColumns = (2uL << ((wX + HIT_RIGHT) / TUNNEL_TILE_SIZE)) -
			(1uL << ((wX + HIT_LEFT) / TUNNEL_TILE_SIZE));
		int32_t lLast = (lCamera + MODULE_SCREEN_Y + HIT_BOTTOM) / TUNNEL_TILE_SIZE;
		for(
			int32_t lRow = (lCamera + MODULE_SCREEN_Y + HIT_TOP) / TUNNEL_TILE_SIZE;
			lRow <= lLast; ++lRow
		) {
			if(s_pRock[lRow] & ulColumns) {
				return 0;
			}
		}

		if(sShot.isActive) {
			if(uwFrame) {
				moveShot(&sShot, lCamera);
			}
			int16_t wShotX = sShot.lX >> 8, wShotY = sShot.lY >> 8;
			if(
				sShot.isActive &&
				wX + HIT_RIGHT + DODGE_MARGIN >= wShotX + SHOT_CORE_LOW &&
				wX + HIT_LEFT - DODGE_MARGIN < wShotX + SHOT_CORE_HIGH &&
				MODULE_SCREEN_Y + HIT_BOTTOM + DODGE_MARGIN >= wShotY + SHOT_CORE_LOW &&
				MODULE_SCREEN_Y + HIT_TOP - DODGE_MARGIN < wShotY + SHOT_CORE_HIGH
			) {
				return 0;
			}
		}
		else if(++ubAfter > DODGE_AFTER) {
			return uwFrame + 1;
		}
	}
	return 0;
}

uint8_t enemiesCanDodge(const tDodge *pDodge, uint8_t ubPlan) {
	uint16_t uwFrames = planWay(pDodge, ubPlan);
	if(!uwFrames) {
		return 0;
	}
	s_ubDodgeDrones = 0;
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = &s_pEnemies[i];
		if(
			pEnemy->ubState == ENEMY_ALIVE && pEnemy->ubType == ENEMY_COLLECTOR &&
			!(pEnemy->uwSpawn & SPAWN_MINION) && isDroneInWay(
				pDodge, pEnemy->uwSpawn, pEnemy->ubMember, pEnemy->uwT, uwFrames
			)
		) {
			return 0;
		}
	}
	/* Formations which appear on the way */
	int32_t lEnd = pDodge->lCameraY -
		(int32_t)((uint32_t)(uwFrames - 1) * pDodge->uwSpeed >> 8);
	for(
		uint16_t n = s_uwNext;
		n < s_pPlan->uwCount && lEnd <= s_pPlan->pSpawns[n].uwTriggerY; ++n
	) {
		const tSpawn *pSpawn = &s_pPlan->pSpawns[n];
		if(g_pFormations[pSpawn->ubFormation].ubType != ENEMY_COLLECTOR) {
			continue;
		}
		/* It appears as the camera passes its trigger */
		int32_t lUntil = pDodge->lCameraY - pSpawn->uwTriggerY;
		int16_t wIn = lUntil > 0 ? (int16_t)(lUntil * 256 / pDodge->uwSpeed) : 0;
		for(uint8_t m = 0; m < pSpawn->ubCount; ++m) {
			if(isDroneInWay(pDodge, n, m, -wIn, uwFrames)) {
				return 0;
			}
		}
	}
	return 1;
}

tEnemyCrash enemiesCheckCrash(int16_t wPlayerX, int32_t lCameraY) {
	int16_t wLeft = wPlayerX + HIT_LEFT, wRight = wPlayerX + HIT_RIGHT;
	int16_t wTop = MODULE_SCREEN_Y + HIT_TOP, wBottom = MODULE_SCREEN_Y + HIT_BOTTOM;
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = &s_pEnemies[i];
		if(pEnemy->ubState != ENEMY_ALIVE) {
			continue;
		}
		int32_t lY = pEnemy->lY - lCameraY;
		if(
			wRight >= pEnemy->wX + BODY_LEFT && wLeft < pEnemy->wX + BODY_RIGHT &&
			wBottom >= lY + BODY_TOP && wTop < lY + BODY_BOTTOM
		) {
			return CRASH_DRONE;
		}
	}
	for(uint8_t i = 0; i < ENEMY_SHOTS; ++i) {
		const tEnemyShot *pShot = &s_pShots[i];
		int16_t wX = pShot->lX >> 8, wY = pShot->lY >> 8;
		if(
			pShot->isActive &&
			wRight >= wX + SHOT_CORE_LOW && wLeft < wX + SHOT_CORE_HIGH &&
			wBottom >= wY + SHOT_CORE_LOW && wTop < wY + SHOT_CORE_HIGH
		) {
			return CRASH_SHOT;
		}
	}
	return CRASH_NONE;
}

const tEnemy *enemiesGet(uint8_t ubIdx) {
	return &s_pEnemies[ubIdx];
}

const tEnemyShot *enemiesGetShot(uint8_t ubIdx) {
	return &s_pShots[ubIdx];
}

uint8_t enemiesIsCleared(uint16_t uwSpawn) {
	if(uwSpawn & SPAWN_MINION) {
		const tGroup *pGroup = &s_pGroups[uwSpawn - SPAWN_MINION];
		return pGroup->ubKills == pGroup->ubSize;
	}
	return s_pKills[uwSpawn] == s_pPlan->pSpawns[uwSpawn].ubCount;
}

uint16_t enemiesClearedCount(void) {
	return s_uwCleared;
}

uint16_t enemiesKillCount(void) {
	return s_uwKills;
}

#ifdef AUTOPILOT
uint16_t enemiesBigCount(void) {
	return s_uwBig;
}

uint8_t enemiesFormationSize(uint16_t uwSpawn) {
	if(uwSpawn & SPAWN_MINION) {
		return s_pGroups[uwSpawn - SPAWN_MINION].ubSize;
	}
	return s_pPlan->pSpawns[uwSpawn].ubCount;
}

void enemiesStress(int32_t lCameraY) {
	static uint16_t s_uwStressT;
	++s_uwStressT;
	/*
	 * Two Dark Drones which never leave, the others Collectors going round in
	 * two overlapping groups, so that most of them have to be cut out
	 */
	for(uint8_t i = 0; i < ENEMY_MAX; ++i) {
		tEnemy *pEnemy = &s_pEnemies[i];
		if(i < 2) {
			if(pEnemy->ubState != ENEMY_ALIVE || pEnemy->ubType != ENEMY_DARK) {
				memset(pEnemy, 0, sizeof(*pEnemy));
				pEnemy->ubState = ENEMY_ALIVE;
				pEnemy->ubType = ENEMY_DARK;
				pEnemy->ubPhase = DARK_HOVER;
				pEnemy->wScreenY = pEnemy->wHoverY = DARK_HOVER_Y + i * DARK_HOVER_STEP;
				pEnemy->wX = pEnemy->wMinX = pEnemy->wMaxX = 100 + i * 90;
			}
			pEnemy->ubHp = DARK_HP;
			pEnemy->uwTravel = 0;
			pEnemy->uwT = 0;
			if(pEnemy->ubPhase == DARK_HOVER && pEnemy->ubTimer > 5) {
				pEnemy->ubTimer = 5;
			}
		}
		else {
			uint8_t ubGroup = (i - 2) / 3, ubPlace = (i - 2) % 3;
			pEnemy->ubState = ENEMY_ALIVE;
			pEnemy->ubType = ENEMY_COLLECTOR;
			pEnemy->ubHp = 1;
			pEnemy->uwSpawn = 0;
			/* Down the whole screen, over the module and the wrap of the buffer */
			pEnemy->wX = 60 + ubGroup * 110 + ubPlace * 25;
			pEnemy->lY = lCameraY - 30 + (s_uwStressT + ubGroup * 97 + ubPlace * 18) % 230;
		}
	}
}
#endif

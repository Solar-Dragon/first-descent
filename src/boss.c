#include "boss.h"
#include <string.h>
#include "config.h"
#include "enemy.h"

/* Speeds, 8.8 pixels per frame; a round adds, so does half health */
#define DRIFT_ROUND 0x20
#define DRIFT_ENRAGED 0x40
#define STALK_ROUND 0x20
#define SLOW_SPEED 0x40
/* The layer allows two pixels a frame, see checkMovement() in tests/test_boss.c */
#define LUNGE_SPEED 0x200
#define SHUDDER 1
#define BLINK_FRAMES 6
#define ARRIVE_SPEED 0x100
#define RETRY_ARRIVE_SPEED 0x200
#define MINION_FALL_ROUND 0x20
#define MINION_DRIFT 0x80

/* The hatch is open this long around the moment a minion comes out */
#define HATCH_BEFORE 12
#define HATCH_AFTER 14

static const tBossDef *s_pDef;
static const uint8_t *s_pBottom;
static tBossPhase s_ePhase;
static uint16_t s_uwTimer;
static int32_t s_lX, s_lY; /* 8.8 */
static int8_t s_bDir;
static uint16_t s_uwHp, s_uwHpMax;
static uint8_t s_ubRound, s_isRetry;
static uint8_t s_ubState;
static uint16_t s_uwStateT; /* frames in the state */
static int16_t s_wStalkX;
static uint8_t s_ubFlash;
static uint8_t s_ubGroup, s_ubGroupSize, s_ubReleased;
static uint16_t s_uwBob;
static uint16_t s_uwRandom;

void bossReset(void) {
	s_ePhase = BOSS_IDLE;
}

void bossStart(
	const tBossDef *pDef, uint8_t ubRound, uint8_t isRetry, const uint8_t *pBottom
) {
	s_pDef = pDef;
	s_pBottom = pBottom;
	s_ubRound = ubRound > BOSS_ROUND_MAX ? BOSS_ROUND_MAX : ubRound;
	s_isRetry = isRetry;
	if(!isRetry) {
		s_uwHpMax = s_uwHp = pDef->uwHp + s_ubRound * pDef->uwHpRound;
		s_ubGroup = 0;
	}
	s_ePhase = BOSS_WARNING;
	s_uwTimer = 0;
	s_lX = (int32_t)((pDef->ubXMin + pDef->ubXMax) / 2) << 8;
	s_lY = (int32_t)BOSS_Y_START * 256;
	s_bDir = 1;
	s_ubState = 0;
	s_uwStateT = 0;
	s_ubFlash = 0;
	s_uwBob = 0;
	s_uwRandom = 0xACE1;
}

uint8_t bossIsDamaged(void) {
	return s_uwHp * 2 < s_uwHpMax;
}

static const tBossState *getState(void) {
	return &s_pDef->pStates[s_ubState];
}

static uint16_t getStateFrames(void) {
	return bossIsDamaged() ? getState()->uwEnragedFrames : getState()->uwFrames;
}

static uint16_t random16(void) {
	s_uwRandom = (s_uwRandom >> 1) ^ ((s_uwRandom & 1) ? 0xB400 : 0);
	return s_uwRandom;
}

/* From side to side between the bounds */
static void drift(int32_t lSpeed) {
	s_lX += s_bDir * lSpeed;
	if(s_lX >= (int32_t)s_pDef->ubXMax << 8) {
		s_lX = (int32_t)s_pDef->ubXMax << 8;
		s_bDir = -1;
	}
	else if(s_lX <= (int32_t)s_pDef->ubXMin << 8) {
		s_lX = (int32_t)s_pDef->ubXMin << 8;
		s_bDir = 1;
	}
}

/* Towards the column of the state's beginning */
static void follow(int32_t lSpeed) {
	int32_t lWay = ((int32_t)s_wStalkX << 8) - s_lX;
	s_lX += lWay > lSpeed ? lSpeed : lWay < -lSpeed ? -lSpeed : lWay;
}

static void move(void) {
	switch(getState()->ubMove) {
		case MOVE_STALK:
			follow(s_pDef->uwStalk + s_ubRound * STALK_ROUND);
			break;
		case MOVE_LUNGE:
			follow(LUNGE_SPEED);
			break;
		case MOVE_BRACE:
			/* A pixel to and fro, and back where it was */
			if(!(s_uwStateT & 1)) {
				s_lX += (s_uwStateT & 2 ? -SHUDDER : SHUDDER) * 256;
			}
			break;
		case MOVE_SLOW:
			drift(SLOW_SPEED);
			break;
		default:
			drift(
				s_pDef->uwDrift + s_ubRound * DRIFT_ROUND + (bossIsDamaged() ? DRIFT_ENRAGED : 0)
			);
			break;
	}
	/* A slow bob: a row every eighth frame */
	uint16_t uwBob = (++s_uwBob >> 3) % (2 * BOSS_Y_BOB);
	s_lY = (int32_t)(BOSS_Y_REST + (uwBob < BOSS_Y_BOB ? uwBob : 2 * BOSS_Y_BOB - uwBob)) << 8;
}

static void release(void) {
	if(!s_uwStateT) {
		s_ubGroupSize = !s_ubRound && !(s_ubGroup & 1) ?
			s_pDef->ubGroupFirst : s_pDef->ubGroup;
		++s_ubGroup;
		s_ubReleased = 0;
		enemiesStartGroup(s_ubGroup, s_ubGroupSize, s_ubGroup <= BOSS_DROP_GROUPS);
	}
	if(
		s_ubReleased >= s_ubGroupSize || s_uwStateT != s_pDef->pReleaseAt[s_ubReleased]
	) {
		return;
	}
	uint8_t ubHatch = s_ubReleased & 1;
	++s_ubReleased;
	if(enemiesMinionsAlive() < BOSS_MINIONS_ALIVE) {
		enemiesSpawnMinion(
			s_ubGroup, bossGetX() + s_pDef->pHatchX[ubHatch] - DRONE_SIZE / 2,
			bossGetY() + s_pDef->ubHatchY - DRONE_SIZE / 2,
			ubHatch ? MINION_DRIFT : -MINION_DRIFT,
			s_pDef->uwMinionFall + s_ubRound * MINION_FALL_ROUND
		);
	}
}

static void fire(uint8_t ubGun, int16_t wPlayerX) {
	enemiesFire(
		bossGetX() + s_pDef->pGunX[ubGun] - ENEMY_SHOT_SIZE / 2,
		bossGetY() + s_pDef->ubGunY - ENEMY_SHOT_SIZE / 2, wPlayerX
	);
}

static void attack(int16_t wPlayerX, uint8_t *pEvents) {
	switch(getState()->ubAttack) {
		case ATTACK_RELEASE:
			release();
			break;
		case ATTACK_FIRE:
			if(!s_uwStateT) {
				fire(0, wPlayerX);
				fire(1, wPlayerX);
			}
			break;
		case ATTACK_FIRE_LEFT:
		case ATTACK_FIRE_RIGHT:
			if(!s_uwStateT) {
				fire(getState()->ubAttack == ATTACK_FIRE_RIGHT, wPlayerX);
			}
			break;
		case ATTACK_ANNOUNCE:
			if(!s_uwStateT) {
				*pEvents |= BOSS_EVENT_LUNGE;
			}
			break;
		case ATTACK_FLAME:
			if(!s_uwStateT) {
				*pEvents |= BOSS_EVENT_FLAME;
			}
			break;
		default:
			break;
	}
}

static void enterState(uint8_t ubState, int16_t wPlayerX) {
	s_ubState = ubState;
	s_uwStateT = 0;
	if(getState()->ubMove == MOVE_STALK || getState()->ubMove == MOVE_LUNGE) {
		int16_t wX = wPlayerX + MODULE_SIZE / 2 - s_pDef->ubCoreX;
		s_wStalkX = wX < s_pDef->ubXMin ? s_pDef->ubXMin :
			wX > s_pDef->ubXMax ? s_pDef->ubXMax : wX;
	}
	else if(getState()->ubMove == MOVE_SLOW) {
		/* Towards the side with more room */
		s_bDir = bossGetX() < (s_pDef->ubXMin + s_pDef->ubXMax) / 2 ? 1 : -1;
	}
}

static void enterPhase(tBossPhase ePhase) {
	s_ePhase = ePhase;
	s_uwTimer = 0;
}

static void die(int32_t lCameraY) {
	if(s_uwTimer % 6 == 1) {
		uint16_t uwRandom = random16();
		enemiesBoom(
			bossGetX() + 16 + (uwRandom & 0xFF) % (BOSS_WIDTH - 32),
			bossGetY() + 14 + (uwRandom >> 8) % (BOSS_HEIGHT - 28), lCameraY
		);
	}
}

/* The body goes up in five explosions at once */
static void blast(int32_t lCameraY) {
	static const uint8_t pAt[5][2] = {{30, 30}, {98, 30}, {64, 43}, {44, 60}, {84, 16}};
	for(uint8_t i = 0; i < 5; ++i) {
		enemiesBoom(bossGetX() + pAt[i][0], bossGetY() + pAt[i][1], lCameraY);
	}
}

uint8_t bossUpdate(int16_t wPlayerX, int32_t lCameraY) {
	uint8_t ubEvents = 0;
	if(s_ePhase == BOSS_IDLE || s_ePhase == BOSS_DONE) {
		return 0;
	}
	if(s_ubFlash) {
		--s_ubFlash;
	}
	switch(s_ePhase) {
		case BOSS_WARNING:
			if(!s_uwTimer) {
				ubEvents |= BOSS_EVENT_WARNING;
			}
			if(++s_uwTimer >= (s_isRetry ? BOSS_RETRY_WARNING_FRAMES : BOSS_WARNING_FRAMES)) {
				enterPhase(BOSS_ARRIVE);
			}
			break;
		case BOSS_ARRIVE:
			++s_uwTimer;
			s_lY += s_isRetry ? RETRY_ARRIVE_SPEED : ARRIVE_SPEED;
			if(s_lY >= (int32_t)BOSS_Y_REST << 8) {
				s_lY = (int32_t)BOSS_Y_REST << 8;
				enterPhase(BOSS_BAR);
			}
			break;
		case BOSS_BAR:
			if(++s_uwTimer >= (s_isRetry ? BOSS_RETRY_BAR_FRAMES : BOSS_BAR_FRAMES)) {
				enterPhase(BOSS_FIGHT);
				enterState(0, wPlayerX);
			}
			break;
		case BOSS_FIGHT:
			++s_uwTimer;
			move();
			attack(wPlayerX, &ubEvents);
			if(++s_uwStateT >= getStateFrames()) {
				enterState((s_ubState + 1) % s_pDef->ubStateCount, wPlayerX);
			}
			break;
		case BOSS_DYING:
			++s_uwTimer;
			die(lCameraY);
			if(s_uwTimer >= BOSS_DYING_FRAMES) {
				blast(lCameraY);
				ubEvents |= BOSS_EVENT_BLAST;
				enterPhase(BOSS_BONUS);
			}
			break;
		case BOSS_BONUS:
			if(++s_uwTimer >= BOSS_BONUS_FRAMES) {
				enterPhase(BOSS_DONE);
			}
			break;
		default:
			break;
	}
	return ubEvents;
}

tBossHit bossHitByShot(int16_t wX, int16_t wTop, uint8_t ubPower, int16_t *pImpact) {
	if(s_ePhase < BOSS_ARRIVE || s_ePhase > BOSS_FIGHT) {
		return BOSS_MISS;
	}
	int16_t wColumn = wX - bossGetX();
	if(wColumn < 0 || wColumn >= BOSS_WIDTH || !s_pBottom[wColumn]) {
		return BOSS_MISS;
	}
	int16_t wBottom = bossGetY() + s_pBottom[wColumn];
	if(wTop >= wBottom || wTop + SHOT_LENGTH < bossGetY() || wBottom <= 0) {
		return BOSS_MISS;
	}
	*pImpact = wBottom > 4 ? wBottom - 4 : 0;
	int16_t wFromCore = wColumn - s_pDef->ubCoreX;
	if(
		s_ePhase != BOSS_FIGHT || !getState()->isOpen ||
		wFromCore < -s_pDef->ubCoreHalf || wFromCore > s_pDef->ubCoreHalf
	) {
		return BOSS_BOUNCE;
	}
	s_ubFlash = BOSS_FLASH_FRAMES;
	if(s_uwHp > ubPower) {
		s_uwHp -= ubPower;
	}
	else {
		s_uwHp = 0;
		enterPhase(BOSS_DYING);
		enemiesDestroyAll();
	}
	return BOSS_DAMAGE;
}

uint16_t bossGetFlameRows(void) {
	if(s_ePhase != BOSS_FIGHT || getState()->ubAttack != ATTACK_FLAME || !s_uwStateT) {
		return 0;
	}
	uint32_t ulRows = (uint32_t)s_uwStateT * BOSS_FLAME_GROW;
	return ulRows > BOSS_FLAME_ROWS ? BOSS_FLAME_ROWS : (uint16_t)ulRows;
}

uint8_t bossIsBurning(int16_t wPlayerX) {
	uint16_t uwRows = bossGetFlameRows();
	if(!uwRows || bossGetY() + s_pDef->ubMouthY + uwRows <= MODULE_SCREEN_Y + HIT_TOP) {
		return 0;
	}
	int16_t wCore = bossGetX() + s_pDef->ubCoreX;
	return wPlayerX + HIT_RIGHT >= wCore - BOSS_FLAME_HALF &&
		wPlayerX + HIT_LEFT < wCore + BOSS_FLAME_HALF;
}

tBossPhase bossGetPhase(void) {
	return s_ePhase;
}

uint16_t bossGetTimer(void) {
	return s_uwTimer;
}

int16_t bossGetX(void) {
	return s_lX >> 8;
}

int16_t bossGetY(void) {
	return s_lY >> 8;
}

const tBossDef *bossGetDef(void) {
	return s_pDef;
}

uint16_t bossGetHp(void) {
	return s_uwHp;
}

uint16_t bossGetHpMax(void) {
	return s_uwHpMax;
}

uint8_t bossGetState(void) {
	return s_ubState;
}

tBossPose bossGetPose(void) {
	if(s_ePhase != BOSS_FIGHT) {
		return POSE_CLOSED;
	}
	const tBossState *pState = getState();
	if(s_ubFlash && pState->isOpen) {
		return POSE_HIT;
	}
	if(pState->ubAttack == ATTACK_RELEASE) {
		for(uint8_t i = 0; i < s_ubGroupSize; ++i) {
			if(
				s_uwStateT + HATCH_BEFORE >= s_pDef->pReleaseAt[i] &&
				s_uwStateT < s_pDef->pReleaseAt[i] + HATCH_AFTER
			) {
				return POSE_HATCH;
			}
		}
	}
	if(pState->ubMove == MOVE_BRACE && (s_uwStateT / BLINK_FRAMES) & 1) {
		return POSE_HALF;
	}
	return pState->ubPose;
}

uint8_t bossIsVisible(void) {
	return s_ePhase >= BOSS_ARRIVE && s_ePhase <= BOSS_DYING;
}

uint8_t bossIsBarShown(void) {
	return s_ePhase >= BOSS_BAR && s_ePhase <= BOSS_DYING;
}

/* The bar fills up to the health before the fight */
uint8_t bossGetBarCells(void) {
	uint8_t ubCells = ((uint32_t)s_uwHp * BOSS_BAR_CELLS + s_uwHpMax - 1) / s_uwHpMax;
	if(s_ePhase == BOSS_BAR) {
		uint16_t uwFrames = s_isRetry ? BOSS_RETRY_BAR_FRAMES : BOSS_BAR_FRAMES;
		return (uint16_t)ubCells * (s_uwTimer + 1) / uwFrames;
	}
	return ubCells;
}

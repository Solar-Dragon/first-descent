/*
 * The boss fight: arrival, the table of states with their movement and attacks,
 * hits, death. Plain C with no Amiga dependencies; drawing is in bossgfx.c.
 * A boss with these kinds of states and attacks needs only another tBossDef
 * and its pictures.
 *
 * Positions are screen pixels within the playfield: the boss does not move with
 * the map, so the cavern's loop does not touch it.
 */
#ifndef BOSS_H
#define BOSS_H

#include <stdint.h>

#define BOSS_WIDTH 128
#define BOSS_HEIGHT 72
#define BOSS_Y_REST 18
#define BOSS_Y_BOB 6
#define BOSS_Y_START (-(BOSS_HEIGHT + 4)) /* just above the screen */

#define BOSS_WARNING_FRAMES 100
#define BOSS_RETRY_WARNING_FRAMES 50
#define BOSS_BAR_FRAMES 50
#define BOSS_RETRY_BAR_FRAMES 20
#define BOSS_BAR_CELLS 57 /* of the health bar */
#define BOSS_DYING_FRAMES 100
#define BOSS_BONUS_FRAMES 110
#define BOSS_FLASH_FRAMES 3
#define BOSS_FLAME_ROWS 176
#define BOSS_FLAME_GROW 16  /* rows a frame */
#define BOSS_FLAME_HALF 15  /* of the width which burns */
#define BOSS_MINIONS_ALIVE 3

typedef enum tBossPose {
	POSE_CLOSED,
	POSE_HATCH, /* closed, hangars open */
	POSE_HALF,
	POSE_OPEN,
	POSE_AIM,   /* the guns lit: open, MANTIS half open */
	POSE_WARN,  /* core and guns lit: the flame comes */
	POSE_HIT,
	POSE_COUNT
} tBossPose;

typedef enum tBossMove {
	MOVE_DRIFT, /* from side to side */
	MOVE_STALK, /* above where the module was when the state began */
	MOVE_SLOW,
	MOVE_BRACE, /* shudders in place, flashing POSE_AIM and POSE_HALF */
	MOVE_LUNGE  /* fast to where the module was when the state began */
} tBossMove;

typedef enum tBossAttack {
	ATTACK_NONE,
	ATTACK_RELEASE, /* minions out of the hatches */
	ATTACK_FIRE,    /* aimed shots from both guns as the state begins */
	ATTACK_FIRE_LEFT,  /* from one gun only */
	ATTACK_FIRE_RIGHT,
	ATTACK_ANNOUNCE, /* only the sound of the lunge to come */
	ATTACK_WARN,    /* only the warning of the flame */
	ATTACK_FLAME
} tBossAttack;

typedef struct tBossState {
	uint16_t uwFrames;
	uint16_t uwEnragedFrames; /* below half of the health */
	uint8_t ubPose;           /* tBossPose */
	uint8_t ubMove;           /* tBossMove */
	uint8_t ubAttack;         /* tBossAttack */
	uint8_t isOpen;           /* the core takes damage */
} tBossState;

/*
 * The pictures of a boss, made by tools/gen_art.py: a sheet of the body and the
 * small pieces which make its poses (put together at the start of the program),
 * and the layout of the sheet, see src/bossgfx.c. The body is at most
 * BOSS_WIDTH x BOSS_HEIGHT, a narrower one centred in it.
 */
typedef struct tBossGfxDef {
	const char *szParts, *szLayout;
	/*
	 * The shot is a sprite of two colours: bit i says that colour i of the
	 * drones' palette is drawn light, or dark; the others are left out
	 */
	uint16_t uwShotLight, uwShotDark;
} tBossGfxDef;

/* What a boss is */
typedef struct tBossDef {
	const char *szName; /* as written in its pictures */
	tBossGfxDef sGfx;
	const tBossState *pStates;
	uint8_t ubStateCount;
	uint16_t uwHp, uwHpRound;       /* health, and more for every round */
	uint8_t ubCoreX, ubCoreHalf;    /* within the body */
	uint8_t ubMouthY;               /* the flame starts here */
	uint8_t pGunX[2], ubGunY;
	uint8_t pHatchX[2], ubHatchY;
	/* Bounds of the body's left edge: the flame always leaves room at both sides */
	uint8_t ubXMin, ubXMax;
	/* 8.8 pixels per frame: from side to side, and after the module */
	uint16_t uwDrift, uwStalk;
	/* Frames of ATTACK_RELEASE at which a minion comes out */
	uint8_t pReleaseAt[BOSS_MINIONS_ALIVE];
	uint16_t uwMinionFall; /* 8.8, before a minion dives */
	/* Minions of every other release in the first round, and of all others */
	uint8_t ubGroupFirst, ubGroup;
} tBossDef;

extern const tBossDef g_sBulwark, g_sMatriarch, g_sMantis;

typedef enum tBossPhase {
	BOSS_IDLE,
	BOSS_WARNING,
	BOSS_ARRIVE,
	BOSS_BAR,    /* the health bar fills up */
	BOSS_FIGHT,
	BOSS_DYING,  /* a chain of explosions */
	BOSS_BONUS,  /* gone, the bonus is shown */
	BOSS_DONE
} tBossPhase;

/* Events of a frame, bits of the result of bossUpdate() */
#define BOSS_EVENT_WARNING 1
#define BOSS_EVENT_FLAME 2
#define BOSS_EVENT_BLAST 4 /* the last explosion */
#define BOSS_EVENT_LUNGE 8 /* announced */

typedef enum tBossHit {
	BOSS_MISS,
	BOSS_BOUNCE,
	BOSS_DAMAGE
} tBossHit;

/*
 * A fight of round ubRound. isRetry: after a lost life, the health stays and the
 * arrival is shorter. pBottom holds for each column of the body the row below
 * its lowest pixel, 0 for an empty one.
 */
void bossStart(
	const tBossDef *pDef, uint8_t ubRound, uint8_t isRetry, const uint8_t *pBottom
);

void bossReset(void); /* back to BOSS_IDLE */

/*
 * One frame; wPlayerX is the module's left edge. Releases minions and fires
 * shots through enemy.h. Returns BOSS_EVENT bits.
 */
uint8_t bossUpdate(int16_t wPlayerX, int32_t lCameraY);

/*
 * A player's shot with its middle at column wX and its top at screen row wTop.
 * On a hit *pImpact is the row of impact.
 */
tBossHit bossHitByShot(int16_t wX, int16_t wTop, uint8_t ubPower, int16_t *pImpact);

/* Does the flame burn the module now? */
uint8_t bossIsBurning(int16_t wPlayerX);

tBossPhase bossGetPhase(void);
uint16_t bossGetTimer(void); /* frames in the phase */
int16_t bossGetX(void);      /* left top of the body */
int16_t bossGetY(void);
const tBossDef *bossGetDef(void); /* of the fight last started, 0 before one */
uint16_t bossGetHp(void);
uint16_t bossGetHpMax(void);
uint8_t bossGetState(void);  /* index in the table */
tBossPose bossGetPose(void);
uint8_t bossIsDamaged(void); /* below half of the health */
uint8_t bossIsVisible(void); /* the body */
uint8_t bossGetBarCells(void);
uint8_t bossIsBarShown(void);
/* Rows of the flame below the mouth, 0 for none */
uint16_t bossGetFlameRows(void);

#endif

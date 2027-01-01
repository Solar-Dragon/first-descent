/*
 * The Voidborn turrets on the tunnel's walls: where they sit, when they charge
 * and fire, what a hit does and what their tiles of the map show. Plain C with
 * no Amiga dependencies; game.c draws the changed tiles (mapdirty.h).
 *
 * A turret is 2x2 tiles. Its base replaces two rock tiles of a straight wall,
 * its head hangs over the two floor tiles beside them. The base is solid like
 * the rock it replaces, the head is not: a turret never narrows the passage.
 * The module's shots stop at the head.
 */
#ifndef TURRET_H
#define TURRET_H

#include <stdint.h>
#include "config.h"
#include "gate.h"

typedef enum tTurretState {
	TURRET_IDLE,
	TURRET_CHARGE, /* the warning before the shot */
	TURRET_FIRED,  /* its one shot is gone, looks idle */
	TURRET_WRECK
} tTurretState;

typedef struct tTurret {
	uint16_t uwRow;  /* map row of its upper tiles */
	uint8_t ubCol;   /* column of its base; the head is beside it */
	uint8_t isRight; /* on the right wall */
	uint8_t ubState; /* tTurretState */
	uint8_t ubHp, ubHpMax;
	uint8_t ubTimer; /* frames of the charge so far */
	uint8_t ubFlash; /* frames left of the hit picture */
	uint8_t ubTry;   /* the next way past its shot to be looked at */
} tTurret;

/* The module as the turrets see it */
typedef struct tTurretTarget {
	int16_t wX;          /* left edge */
	int32_t lSideSpeed;  /* 8.8 */
	uint16_t uwSpeed;    /* of the flight, 8.8 */
} tTurretTarget;

typedef enum tTurretHit {
	TURRET_MISS,
	TURRET_DAMAGE,
	TURRET_DESTROYED /* this hit has done it */
} tTurretHit;

/*
 * New turrets in a new map which has its gates already. pRock and ppTiles as for
 * gatesReset(). pCount holds TURRET_COUNT_STEPS values, the number of turrets in
 * the first, second, third and any later sector; pHp their health, as for gates.
 */
void turretsReset(
	const uint32_t *pRock, uint32_t ulSeed, uint16_t uwSector, uint16_t **ppTiles,
	const uint8_t *pCount, const uint8_t *pHp
);

/*
 * After a lost life: turrets which still stand are whole again and have their
 * shot, wrecks stay.
 */
void turretsRestore(uint16_t **ppTiles);

/* No turret starts to charge until the camera has got to lCameraY */
void turretsHoldUntil(int32_t lCameraY);

/*
 * One frame, after the enemies have been updated: charging and pictures.
 * Returns 1 if a turret has started to charge, *pX is then its middle.
 */
uint8_t turretsUpdate(int32_t lCameraY, uint16_t **ppTiles, int16_t *pX);

/*
 * A charged turret looks for one way past its shot and fires if it finds it,
 * see enemiesCanDodge(). That takes long: the game calls it at the end of a
 * frame and only if there is time left. Returns 1 if a shot has left, *pX is
 * then the middle of the turret.
 */
uint8_t turretsTryFire(
	int32_t lCameraY, const tTurretTarget *pTarget, uint16_t **ppTiles, int16_t *pX
);

/*
 * A flying shot whose two middle columns start at pixel wX, covering map rows
 * lTop..lBottom. If it meets a turret, damages it with ubPower and gives the
 * row of impact and the turret's number.
 */
tTurretHit turretsOnShot(
	int16_t wX, int32_t lTop, int32_t lBottom, uint8_t ubPower, int32_t lCameraY,
	uint16_t **ppTiles, int32_t *pImpact, uint8_t *pTurret
);

/*
 * Is a standing turret on the screen? Most frames none is: then no shot has to
 * be tried against them.
 */
uint8_t turretsIsOnScreen(int32_t lCameraY);

uint8_t turretsCount(void);

/* Is a charged one waiting for a frame in which it can look ahead and fire? */
uint8_t turretsIsWaiting(void);
const tTurret *turretsGet(uint8_t ubTurret);
/* The left top of its shot on the screen, the turret's top at screen row wTop */
void turretsMuzzle(const tTurret *pTurret, int16_t wTop, int16_t *pX, int16_t *pY);
/* The middle of its picture in the map */
int16_t turretsCentreX(const tTurret *pTurret);

#ifdef AUTOPILOT
/* Forced worst case: the turrets on the screen stand again and change pictures */
void turretsStress(int32_t lCameraY, uint16_t **ppTiles);
#endif

#endif

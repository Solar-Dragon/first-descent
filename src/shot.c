#include "shot.h"
#include <string.h>
#include "enemy.h"
#include "world.h"

static tShotPair s_pPairs[SHOT_PAIRS];
static UBYTE s_ubCooldown;
static UBYTE s_isStopped; /* in the last update, by the map */

static UBYTE isPairFree(const tShotPair *pPair) {
	return pPair->pSides[0].eState == SHOT_NONE && pPair->pSides[1].eState == SHOT_NONE;
}

/*
 * Tests the two middle columns of a shot between map rows lFrom and lTo; lTop is
 * the top of the screen.
 */
static void collide(
	const tTileBufferManager *pBuffer, UBYTE ubPair, UBYTE ubSide, LONG lFrom, LONG lTo,
	LONG lTop
) {
	UWORD uwX = s_pPairs[ubPair].wX + shotGetOffsetX(ubSide) + SHOT_WIDTH / 2 - 1;
	LONG lHit = worldFindStop(pBuffer, uwX, lFrom, lTo, lTop + CELL_SHOT_TOP);
	if(lHit >= 0) {
		s_isStopped = 1;
		shotHit(ubPair, ubSide, lHit);
	}
}

static UBYTE fire(
	const tTileBufferManager *pBuffer, WORD wModuleX, ULONG ulModuleMapY, UBYTE ubLevel
) {
	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		tShotPair *pPair = &s_pPairs[i];
		if(!isPairFree(pPair)) {
			continue;
		}
		LONG lMuzzle = ulModuleMapY + SHOT_MUZZLE_Y;
		pPair->wX = wModuleX;
		pPair->ubLevel = ubLevel;
		for(UBYTE ubSide = 0; ubSide < SHOT_SIDES; ++ubSide) {
			enemiesForgetShot(i * SHOT_SIDES + ubSide);
			pPair->pSides[ubSide].eState = SHOT_FLY;
			pPair->pSides[ubSide].lY = lMuzzle - SHOT_LENGTH;
			collide(
				pBuffer, i, ubSide, lMuzzle - 1, lMuzzle - SHOT_LENGTH,
				(LONG)ulModuleMapY - MODULE_SCREEN_Y
			);
		}
		s_ubCooldown = SHOT_PERIOD;
		return 1;
	}
	return 0;
}

void shotsReset(void) {
	memset(s_pPairs, 0, sizeof(s_pPairs));
	s_ubCooldown = 0;
}

UBYTE shotsUpdate(
	const tTileBufferManager *pBuffer, WORD wModuleX, ULONG ulModuleMapY,
	UWORD uwScroll, UBYTE isFire, UBYTE ubLevel
) {
	/* Top row of the playfield in the map */
	LONG lTop = (LONG)ulModuleMapY - MODULE_SCREEN_Y;
	s_isStopped = 0;

	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		for(UBYTE ubSide = 0; ubSide < SHOT_SIDES; ++ubSide) {
			tShot *pShot = &s_pPairs[i].pSides[ubSide];
			if(pShot->eState == SHOT_SPARK) {
				if(!--pShot->ubTimer) {
					pShot->eState = SHOT_NONE;
				}
			}
			else if(pShot->eState == SHOT_FLY) {
				/* The same speed on the screen at any flight speed */
				LONG lOld = pShot->lY;
				pShot->lY -= SHOT_SPEED + uwScroll;
				collide(pBuffer, i, ubSide, lOld - 1, pShot->lY, lTop);
				if(pShot->eState == SHOT_FLY && pShot->lY + SHOT_LENGTH <= lTop) {
					pShot->eState = SHOT_NONE;
				}
			}
		}
	}

	if(s_ubCooldown) {
		--s_ubCooldown;
	}
	if(isFire && !s_ubCooldown) {
		return fire(pBuffer, wModuleX, ulModuleMapY, ubLevel);
	}
	return 0;
}

UBYTE shotsIsAnyStopped(void) {
	return s_isStopped;
}

void shotsShift(LONG lDy) {
	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		for(UBYTE ubSide = 0; ubSide < SHOT_SIDES; ++ubSide) {
			s_pPairs[i].pSides[ubSide].lY += lDy;
		}
	}
}

const tShotPair *shotsGetPair(UBYTE ubPair) {
	return &s_pPairs[ubPair];
}

void shotHit(UBYTE ubPair, UBYTE ubSide, LONG lY) {
	tShot *pShot = &s_pPairs[ubPair].pSides[ubSide];
	pShot->eState = SHOT_SPARK;
	pShot->lY = lY;
	pShot->ubTimer = SPARK_FRAMES;
}

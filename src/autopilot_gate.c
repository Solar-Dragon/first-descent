#ifdef AUTOPILOT
#include "autopilot_gate.h"
#include "autopilot_boss.h"
#include <stdio.h>
#include <string.h>
#include <ace/managers/viewport/tilebuffer.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#include "arena.h"
#include "boss.h"
#include "config.h"
#include "enemy.h"
#include "gate.h"
#include "mapdirty.h"
#include "shot.h"
#include "world.h"

#define REACT_FRAMES 35  /* from the gate in full view to the first shot */
#define ABOVE 200        /* the jump ends this far before the gate shows */
#define PAST_FRAMES 150  /* flown past a destroyed gate before the life is lost */
#define QUIT_FRAMES (50 * 60 * 5)

typedef enum tStep {
	STEP_PART_ONE,  /* a life lost before the first gate */
	STEP_JUMP,      /* before the next gate */
	STEP_APPROACH,  /* until it is in full view */
	STEP_AIM_SIDE,  /* second gate: a shot beside the lock */
	STEP_ONE_PAIR,  /* first gate: single pairs at the lock, to see it hurt */
	STEP_SHOOT,     /* until destroyed */
	STEP_RAM,       /* second gate, the first time: into it */
	STEP_PAST,
	STEP_DIE,
	STEP_RESTARTED,
	STEP_BOSS
} tStep;

static ULONG s_ulSeed;
static UBYTE s_isOn, s_isCheck, s_isDirect, s_isRammed, s_isDying;
static tStep s_eStep;
static UBYTE s_ubGate;
static ULONG s_ulFrame, s_ulStepFrame, s_ulSeen, s_ulDone;
static const char *s_szSnap;
static ULONG s_ulSnapped;
static ULONG s_ulChecks, s_ulWrong;
static LONG s_lStartCamera;
/* A gate just destroyed, noted later: writing a line in flight misses a frame */
static tAutopilotView s_sAtGate;
static ULONG s_ulAfterSeen;
static LONG s_lBeforeTouch;
static UBYTE s_isGatePending, s_ubHpAfterPair;
/* Frames from full view to the deliberate shot beside the lock */
static ULONG s_ulSideSpark;

static void logf1(const char *szFormat, ULONG a, ULONG b, ULONG c, ULONG d) {
	char szLine[120];
	sprintf(szLine, szFormat, a, b, c, d);
	autopilotLog(szLine);
}

void autopilotGateLoad(void) {
	static UBYTE s_isLoaded;
	if(s_isLoaded) {
		return;
	}
	s_isLoaded = 1;
	tFile *pFile = diskFileOpen("gate.txt", DISK_FILE_MODE_READ, 0);
	if(!pFile) {
		return;
	}
	char szText[20] = {0};
	fileReadBytes(pFile, (UBYTE *)szText, sizeof(szText) - 1);
	fileClose(pFile);
	const char *p = szText;
	while(*p >= '0' && *p <= '9') {
		s_ulSeed = s_ulSeed * 10 + *p++ - '0';
	}
	s_isCheck = p[0] && p[1] == 'c';
	s_isDirect = p[0] && p[1] == 'd';
	s_isOn = 1;
}

UBYTE autopilotGateIsOn(void) {
	return s_isOn;
}

ULONG autopilotGateSeed(void) {
	return s_ulSeed;
}

const char *autopilotGateSnapName(void) {
	const char *szName = s_szSnap;
	s_szSnap = 0;
	return szName;
}

void autopilotGateJump(LONG *pCameraY, WORD *pModuleX, UBYTE *pLevel) {
	const tGate *pGate = gatesGet(s_ubGate);
	*pCameraY = (LONG)pGate->uwRow * TUNNEL_TILE_SIZE + ABOVE;
	*pModuleX = pGate->ubLeft * 16 + pGate->ubWidth * 8 - MODULE_SIZE / 2;
	*pLevel = s_ubGate;
}

/* One picture per name, held until the host has it */
static void snap(const char *szName, UBYTE ubId) {
	if(s_isCheck && !s_szSnap && !(s_ulSnapped & (1uL << ubId))) {
		s_ulSnapped |= 1uL << ubId;
		s_szSnap = szName;
	}
}

void autopilotCheckResult(ULONG *pChecks, ULONG *pWrong) {
	*pChecks = s_ulChecks;
	*pWrong = s_ulWrong;
}

/*
 * Every tile on the screen in both buffers against its picture of the tile set:
 * what a redraw of the whole screen would give
 */
void autopilotCheckBuffers(const tTileBufferManager *pTiles, UWORD uwCameraY) {
	if(
		mapDirtyIsAny() || pTiles->pRedrawStates[0].ubPendingCount ||
		pTiles->pRedrawStates[1].ubPendingCount
	) {
		return;
	}
	const tBitMap *pSet = pTiles->pTileSet;
	const tBitMap *pBuffers[2] = {pTiles->pScroll->pFront, pTiles->pScroll->pBack};
	UWORD uwLast = (uwCameraY + PLAY_HEIGHT - 1) / 16;
	++s_ulChecks;
	for(UBYTE b = 0; b < 2; ++b) {
		/* The hidden buffer may still lack the row which is coming in */
		for(UWORD uwRow = uwCameraY / 16 + b; uwRow <= uwLast; ++uwRow) {
			UWORD uwY = (uwRow * 16) % pTiles->uwMarginedHeight;
			for(UBYTE c = 0; c < TUNNEL_COLS; ++c) {
				UWORD uwTile = pTiles->pTileData[c][uwRow];
				UBYTE isWrong = 0;
				for(UBYTE p = 0; p < PLAYFIELD_BPP && !isWrong; ++p) {
					const UBYTE *pFrom = pSet->Planes[p] + (ULONG)uwTile * 16 * pSet->BytesPerRow;
					const UBYTE *pShown = pBuffers[b]->Planes[p] +
						(ULONG)uwY * pBuffers[b]->BytesPerRow + 2 * c;
					for(UBYTE y = 0; y < 16; ++y) {
						if(*(const UWORD *)pFrom != *(const UWORD *)pShown) {
							isWrong = 1;
							break;
						}
						pFrom += pSet->BytesPerRow;
						pShown += pBuffers[b]->BytesPerRow;
					}
				}
				if(isWrong && ++s_ulWrong <= 5) {
					logf1("wrong tile %lu in buffer %lu at col %lu row %lu", uwTile, b, c, uwRow);
				}
			}
		}
	}
}

static void toStep(tStep eStep) {
	s_eStep = eStep;
	s_ulStepFrame = s_ulFrame;
}

static void logState(const char *szWhat, const tAutopilotView *pView) {
	char szLine[120];
	sprintf(
		szLine, "%s: part %u camera=%lu x=%d energy=%u lives=%u level=%u score=%lu",
		szWhat, s_ubGate + 1, (ULONG)pView->uwMapY - MODULE_SCREEN_Y, pView->wX,
		pView->uwEnergy, (UWORD)pView->ubLives, (UWORD)(pView->ubLevel + 1),
		pView->ulScore
	);
	autopilotLog(szLine);
}

tAutopilotAction autopilotGateProcess(const tAutopilotView *pView, tInput *pInput) {
	static const char *const s_pClosed[] = {"closed_narrow", "closed_wide", "closed_third"};
	static const char *const s_pBlast[] = {"blast", "blast_wide", "blast_third"};
	static const char *const s_pRemains[] = {"remains", "remains_wide", "remains_third"};
	static const char *const s_pRestart[] = {"restart2", "restart3", "restart4"};
	LONG lCameraY = (LONG)pView->uwMapY - MODULE_SCREEN_Y;
	++s_ulFrame;
	memset(pInput, 0, sizeof(*pInput));
	if(!s_lStartCamera) {
		s_lStartCamera = lCameraY;
		logf1(
			"gate widths %lu %lu %lu, map bytes %lu", gatesGet(0)->ubWidth,
			gatesGet(1)->ubWidth, gatesGet(2)->ubWidth,
			(ULONG)TUNNEL_COLS * MAP_ROWS * sizeof(tTileBufferTileIndex)
		);
	}
	/* Two checks in a row look at both buffers as the one in front */
	if(s_isCheck && s_eStep != STEP_BOSS && (s_ulFrame % 9) < 2) {
		autopilotCheckBuffers(pView->pBuffer, lCameraY);
	}

	const tGate *pGate = gatesGet(s_ubGate);
	LONG lTop = (LONG)pGate->uwRow * TUNNEL_TILE_SIZE;
	WORD wMiddle = pGate->ubLeft * 16 + pGate->ubWidth * 8;
	ULONG ulSince = s_ulFrame - s_ulStepFrame;
	WORD wTarget = -1;
	tAutopilotAction eAction = AUTOPILOT_NONE;

	if(pView->isCrashing) {
		if(!s_isDying) {
			s_isDying = 1;
			logState(s_eStep == STEP_RAM ? "flew into the gate" : "life lost", pView);
		}
		return AUTOPILOT_NONE;
	}
	if(s_isDying) {
		/* The first frame after the restart */
		s_isDying = 0;
		if(s_isGatePending) {
			s_isGatePending = 0;
			logf1(
				"gate %lu destroyed %lu frames after full view, %lu px before touching",
				gatesCheckpoint() + 1, s_ulAfterSeen, s_lBeforeTouch, 0
			);
			logState("  there", &s_sAtGate);
			if(gatesCheckpoint() == 1) {
				logf1("  shot beside the lock first, its spark %lu frames after full view", s_ulSideSpark, 0, 0, 0);
			}
			if(gatesCheckpoint() == 0 && !s_isDirect) {
				logf1("  health %lu when first looking damaged", s_ubHpAfterPair, 0, 0, 0);
			}
		}
		s_isRammed |= s_eStep == STEP_RAM;
		logState("restarted", pView);
		int8_t bGate = gatesCheckpoint();
		LONG lWanted = s_lStartCamera;
		WORD wX = 144;
		if(bGate >= 0) {
			int32_t lCamera;
			int16_t wModule;
			gatesRestartPosition(bGate, &lCamera, &wModule);
			lWanted = lCamera;
			wX = wModule;
		}
		LONG lOff = lWanted - lCameraY;
		UBYTE isWhole = 1;
		for(UBYTE i = 0; i < GATE_COUNT; ++i) {
			const tGate *p = gatesGet(i);
			isWhole &= p->isDestroyed || p->ubHp == p->ubHpMax;
		}
		logf1(
			"  checkpoint %lu: %lu px from it, x off by %lu, closed gates whole %lu",
			bGate + 1, lOff < 0 ? -lOff : lOff, ABS(wX - pView->wX), isWhole
		);
		toStep(STEP_RESTARTED);
		return AUTOPILOT_NONE;
	}

	switch(s_eStep) {
		case STEP_PART_ONE:
			if(ulSince > 100) {
				pInput->isLeft = 1;
			}
			break;
		case STEP_RESTARTED:
			if(ulSince == 25 && gatesCheckpoint() >= 0) {
				snap(s_pRestart[gatesCheckpoint()], 10 + gatesCheckpoint());
			}
			if(ulSince > 40) {
				if(s_ubGate == 2 && pGate->isDestroyed) {
					toStep(STEP_BOSS);
					return AUTOPILOT_SKIP_TO_SECTOR_END;
				}
				s_ubGate += pGate->isDestroyed;
				toStep(STEP_JUMP);
			}
			break;
		case STEP_JUMP:
			toStep(STEP_APPROACH);
			s_ulSeen = 0;
			s_ulDone = 0;
			autopilotLogPhase("flight");
			return AUTOPILOT_JUMP;
		case STEP_APPROACH:
			/* The walls further back may be elsewhere than at the gate */
			wTarget = lCameraY > lTop - 16 ? autopilotTunnelTarget(pView) : wMiddle;
			if(!s_ulSeen && lCameraY <= lTop) {
				s_ulSeen = s_ulFrame;
				snap(s_pClosed[s_ubGate], s_ubGate);
			}
			if(s_ubGate == 1 && !s_isRammed) {
				toStep(STEP_RAM);
			}
			else if(s_ulSeen && s_ulFrame - s_ulSeen >= REACT_FRAMES) {
				toStep(s_isDirect ? STEP_SHOOT : !s_ubGate ? STEP_ONE_PAIR : s_ubGate == 1 ? STEP_AIM_SIDE : STEP_SHOOT);
			}
			break;
		case STEP_RAM:
			wTarget = lCameraY > lTop - 16 ? autopilotTunnelTarget(pView) : wMiddle;
			break;
		case STEP_AIM_SIDE: {
			/* Both barrels hit the plates beside the lock */
			wTarget = wMiddle + 56;
			pInput->isDown = 1;
			UBYTE isThere = ABS(pView->wX + MODULE_SIZE / 2 - wTarget) < 7;
			pInput->isFire = isThere && !(s_ulFrame % 8);
			for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
				const tShot *pShot = &shotsGetPair(i)->pSides[0];
				if(
					pShot->eState == SHOT_SPARK && pShot->ubTimer == SPARK_FRAMES - 1 &&
					pShot->lY < lTop + 32
				) {
					s_ulSideSpark = s_ulFrame - s_ulSeen;
					snap("spark", 3);
					toStep(STEP_SHOOT);
				}
			}
			break;
		}
		case STEP_ONE_PAIR:
			wTarget = lCameraY > lTop - 16 ? autopilotTunnelTarget(pView) : wMiddle;
			pInput->isDown = 1;
			/* Single pairs until it looks damaged, each to be seen on its own */
			if(!gateIsHurt(pGate->ubHp, pGate->ubHpMax) && (!s_ulDone || s_ulFrame - s_ulDone >= 24)) {
				if(ABS(pView->wX + MODULE_SIZE / 2 - wTarget) < 10) {
					pInput->isFire = 1;
					s_ulDone = s_ulFrame;
				}
			}
			else {
				if(pGate->ubFlash == GATE_FLASH_FRAMES - 3) {
					snap("flash", 4);
				}
				if(s_ulFrame - s_ulDone > 22 && gateIsHurt(pGate->ubHp, pGate->ubHpMax)) {
					snap("damaged", 5);
					s_ubHpAfterPair = pGate->ubHp;
					s_ulDone = 0;
					toStep(STEP_SHOOT);
				}
			}
			break;
		case STEP_SHOOT:
			wTarget = wMiddle;
			/* Braking, as the host proof does */
			pInput->isDown = 1;
			pInput->isFire = 1;
			if(pGate->isDestroyed) {
				s_ulDone = s_ulFrame;
				s_isGatePending = 1;
				s_sAtGate = *pView;
				s_ulAfterSeen = s_ulFrame - s_ulSeen;
				s_lBeforeTouch = lCameraY - (lTop + GATE_ROWS * 16 - MODULE_SCREEN_Y - HIT_TOP);
				toStep(STEP_PAST);
			}
			break;
		case STEP_PAST:
			wTarget = wMiddle;
			pInput->isDown = ulSince < 30;
			if(ulSince == 9) {
				snap(s_pBlast[s_ubGate], 13 + s_ubGate);
			}
			if(ulSince == 45) {
				snap(s_pRemains[s_ubGate], 16 + s_ubGate);
			}
			if(ulSince == 90) {
				snap("after", 19);
			}
			if(ulSince > PAST_FRAMES) {
				toStep(STEP_DIE);
			}
			else if(ulSince > 60) {
				wTarget = autopilotTunnelTarget(pView);
			}
			break;
		case STEP_DIE:
			pInput->isLeft = 1;
			break;
		case STEP_BOSS:
			wTarget = 160;
			if(bossGetPhase() == BOSS_ARRIVE && bossGetTimer() == 20) {
				snap("boss", 20);
				s_ulDone = s_ulFrame;
			}
			break;
	}
	if(wTarget >= 0) {
		WORD wFuture = pView->wX + MODULE_SIZE / 2 + (pView->lSideSpeed >> 6);
		pInput->isLeft = wFuture > wTarget + 3;
		pInput->isRight = wFuture < wTarget - 3;
	}

	if(s_szSnap) {
		eAction = AUTOPILOT_SNAP;
	}
	else if(
		(s_eStep == STEP_BOSS && bossGetPhase() == BOSS_FIGHT) || s_ulFrame > QUIT_FRAMES
	) {
		autopilotLogPhase("end");
		logf1(
			"gates: %lu buffer checks, %lu wrong tiles; boss reached %lu",
			s_ulChecks, s_ulWrong, bossGetPhase() == BOSS_FIGHT, 0
		);
		autopilotQuit();
		eAction = AUTOPILOT_ESCAPE;
	}
	return eAction;
}

#endif /* AUTOPILOT */

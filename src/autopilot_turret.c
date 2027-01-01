#ifdef AUTOPILOT
#include "autopilot_turret.h"
#include "autopilot_boss.h"
#include <stdio.h>
#include <string.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#include "arena.h"
#include "autopilot_gate.h"
#include "config.h"
#include "enemy.h"
#include "turret.h"
#include "world.h"

#define ABOVE 90            /* the jump ends this far below a turret's top */
#define AFTER_WRECK 40      /* frames from a turret's end to its picture */
#define STRESS_FRAMES (50 * 30)
#define STRESS_STAY 120     /* frames at one turret */
#define QUIT_FRAMES (50 * 60 * 5)

typedef enum tStep {
	STEP_JUMP,
	STEP_WATCH,  /* from the middle, until it has fired */
	STEP_SHOOT,  /* at the wall, until it is a wreck */
	STEP_DIE,    /* a lost life... */
	STEP_AGAIN,  /* ...and back: the wreck is still there */
	STEP_DONE
} tStep;

static ULONG s_ulSeed;
static UWORD s_uwSector;
static char s_cMode;
static tStep s_eStep;
static UBYTE s_ubTurret, s_ubSide, s_isDying, s_isLooked;
static ULONG s_ulFrame, s_ulStepFrame, s_ulSnapped, s_ulWreckFrame;
static char s_szSnap[16];
static UBYTE s_isSnap;
static UBYTE s_pState[TURRET_MAX];
static UWORD s_uwCharges, s_uwShots, s_uwWrecks;
static UWORD s_uwLookMax, s_uwLooks;

void autopilotTurretLoad(void) {
	static UBYTE s_isLoaded;
	if(s_isLoaded) {
		return;
	}
	s_isLoaded = 1;
	tFile *pFile = diskFileOpen("turret.txt", DISK_FILE_MODE_READ, 0);
	if(!pFile) {
		return;
	}
	char szText[24] = {0};
	fileReadBytes(pFile, (UBYTE *)szText, sizeof(szText) - 1);
	fileClose(pFile);
	const char *p = szText;
	while(*p >= '0' && *p <= '9') {
		s_ulSeed = s_ulSeed * 10 + *p++ - '0';
	}
	UWORD uwSector = 0;
	p += *p == ' ';
	while(*p >= '0' && *p <= '9') {
		uwSector = uwSector * 10 + *p++ - '0';
	}
	s_uwSector = uwSector ? uwSector - 1 : 0;
	p += *p == ' ';
	s_cMode = *p ? *p : 'c';
}

UBYTE autopilotTurretIsOn(void) {
	return s_cMode != 0;
}

UBYTE autopilotTurretIsStress(void) {
	return s_cMode == 'w';
}

UBYTE autopilotTurretIsSafe(void) {
	/* The checked flight does not dodge, it loses a life only when it is to */
	return s_cMode == 'm' || (s_cMode == 'c' && s_eStep != STEP_DIE);
}

ULONG autopilotTurretSeed(void) {
	return s_ulSeed;
}

UWORD autopilotTurretSector(void) {
	return s_uwSector;
}

const char *autopilotTurretSnapName(void) {
	s_isSnap = 0;
	return s_szSnap;
}

void autopilotTurretJump(LONG *pCameraY, WORD *pModuleX, UBYTE *pLevel) {
	const tTurret *pTurret = turretsGet(s_ubTurret);
	*pCameraY = (LONG)pTurret->uwRow * TUNNEL_TILE_SIZE + ABOVE;
	*pModuleX = turretsCentreX(pTurret) + (pTurret->isRight ? -72 : 72) - MODULE_SIZE / 2;
	*pLevel = 0;
}

void autopilotOnTurretLook(UWORD uwLines) {
	/* A frame without a charged turret does not look at anything */
	/* The timer now and then steps back a little and the difference wraps */
	if(uwLines > 2 && uwLines < 2 * 313) {
		++s_uwLooks;
		s_uwLookMax = MAX(s_uwLookMax, uwLines);
	}
}

/* One picture per name, held until the host has it */
static void snap(const char *szName, UBYTE ubId) {
	if(!s_isSnap && !(s_ulSnapped & (1uL << (ubId + 16 * s_ubSide)))) {
		s_ulSnapped |= 1uL << (ubId + 16 * s_ubSide);
		sprintf(s_szSnap, "%s_%s", s_ubSide ? "right" : "left", szName);
		s_isSnap = 1;
	}
}

static void toStep(tStep eStep) {
	s_eStep = eStep;
	s_ulStepFrame = s_ulFrame;
}

static void logf1(const char *szFormat, ULONG a, ULONG b, ULONG c, ULONG d) {
	char szLine[120];
	sprintf(szLine, szFormat, a, b, c, d);
	autopilotLog(szLine);
}

/* The first turret of that side, from the start of the sector */
static UBYTE findTurret(UBYTE isRight) {
	for(UBYTE i = 0; i < turretsCount(); ++i) {
		if(turretsGet(i)->isRight == isRight) {
			s_ubTurret = i;
			return 1;
		}
	}
	return 0;
}

/* What the turrets have done since the last frame */
static void watchTurrets(void) {
	for(UBYTE i = 0; i < turretsCount(); ++i) {
		UBYTE ubState = turretsGet(i)->ubState;
		if(ubState != s_pState[i]) {
			s_uwCharges += ubState == TURRET_CHARGE;
			s_uwShots += ubState == TURRET_FIRED;
			s_uwWrecks += ubState == TURRET_WRECK;
			s_pState[i] = ubState;
		}
	}
}

static tAutopilotAction finish(void) {
	ULONG ulChecks, ulWrong;
	autopilotCheckResult(&ulChecks, &ulWrong);
	autopilotLogPhase("turrets");
	logf1(
		"turrets %lu: %lu charges, %lu shots, %lu wrecks",
		turretsCount(), s_uwCharges, s_uwShots, s_uwWrecks
	);
	logf1("turrets: %lu looks ahead, %lu lines at the most", s_uwLooks, s_uwLookMax, 0, 0);
	logf1("turrets: %lu buffer checks, %lu wrong tiles", ulChecks, ulWrong, 0, 0);
	autopilotQuit();
	return AUTOPILOT_ESCAPE;
}

/* Every look of one turret after another, see the header */
static tAutopilotAction check(const tAutopilotView *pView, tInput *pInput, WORD *pTarget) {
	LONG lCameraY = (LONG)pView->uwMapY - MODULE_SCREEN_Y;
	const tTurret *pTurret = turretsGet(s_ubTurret);
	LONG lScreenY = (LONG)pTurret->uwRow * TUNNEL_TILE_SIZE - lCameraY;
	/* The module's middle which puts a barrel under the turret's head */
	WORD wUnder = turretsCentreX(pTurret) + (pTurret->isRight ? -17 : 16);
	ULONG ulSince = s_ulFrame - s_ulStepFrame;

	if((s_ulFrame % 9) < 2 && s_eStep != STEP_JUMP) {
		autopilotCheckBuffers(pView->pBuffer, lCameraY);
	}
	switch(s_eStep) {
		case STEP_JUMP:
			if(s_ubSide > 1) {
				return finish();
			}
			if(!findTurret(s_ubSide)) {
				++s_ubSide;
				break;
			}
			toStep(STEP_WATCH);
			return AUTOPILOT_JUMP;
		case STEP_WATCH:
			pInput->isDown = 1;
			if(pTurret->ubState == TURRET_IDLE && lScreenY >= -16 && lScreenY < TURRET_SEEN_Y) {
				snap("idle", 0);
			}
			if(pTurret->ubState == TURRET_CHARGE && pTurret->ubTimer == 9) {
				snap("charge1", 1);
			}
			if(pTurret->ubState == TURRET_CHARGE && pTurret->ubTimer == 28) {
				snap("charge2", 2);
			}
			if(pTurret->ubState == TURRET_FIRED) {
				logf1("turret %lu fired, its top at screen row %lu", s_ubTurret, lScreenY, 0, 0);
				toStep(STEP_SHOOT);
			}
			break;
		case STEP_SHOOT:
			pInput->isDown = 1;
			/* Past its shot first, then under it */
			if(ulSince == 12) {
				snap("shot", 3);
			}
			if(ulSince > 40) {
				*pTarget = wUnder;
				pInput->isFire = 1;
			}
			if(pTurret->ubFlash == 1) {
				snap("hit", 4);
			}
			if(pTurret->ubState == TURRET_WRECK) {
				if(!s_ulWreckFrame) {
					s_ulWreckFrame = s_ulFrame;
					logf1(
						"turret %lu destroyed, its top at screen row %lu, score %lu",
						s_ubTurret, lScreenY, pView->ulScore, 0
					);
				}
				if(s_ulFrame - s_ulWreckFrame == 4) {
					snap("boom", 5);
				}
				if(s_ulFrame - s_ulWreckFrame >= AFTER_WRECK) {
					snap("wreck", 6);
					toStep(STEP_DIE);
				}
			}
			else if(lScreenY > MODULE_SCREEN_Y) {
				logf1("turret %lu got away", s_ubTurret, 0, 0, 0);
				toStep(STEP_DIE);
			}
			break;
		case STEP_DIE:
			pInput->isLeft = 1;
			break;
		case STEP_AGAIN:
			toStep(STEP_DONE);
			return AUTOPILOT_JUMP;
		case STEP_DONE:
			pInput->isDown = 1;
			if(lScreenY >= 60 && !s_isLooked) {
				s_isLooked = 1;
				logf1(
					"after a lost life turret %lu is a wreck: %lu",
					s_ubTurret, pTurret->ubState == TURRET_WRECK, 0, 0
				);
				snap("restart", 7);
			}
			if(lScreenY > 80) {
				++s_ubSide;
				s_isLooked = 0;
				s_ulWreckFrame = 0;
				toStep(STEP_JUMP);
			}
			break;
	}
	return AUTOPILOT_NONE;
}

tAutopilotAction autopilotTurretProcess(const tAutopilotView *pView, tInput *pInput) {
	++s_ulFrame;
	memset(pInput, 0, sizeof(*pInput));
	watchTurrets();
	if(pView->isCrashing) {
		s_isDying = 1;
		return AUTOPILOT_NONE;
	}
	if(s_isDying) {
		s_isDying = 0;
		if(s_eStep == STEP_DIE) {
			toStep(STEP_AGAIN);
		}
	}

	WORD wTarget = autopilotTunnelTarget(pView);
	tAutopilotAction eAction = AUTOPILOT_NONE;
	if(s_cMode == 'c') {
		WORD wUnder = -1;
		eAction = check(pView, pInput, &wUnder);
		/* Under the turret only while the walls leave room */
		if(
			wUnder >= 0 && !worldIsCrash(
				pView->pBuffer, wUnder - MODULE_SIZE / 2, pView->uwMapY - 24
			)
		) {
			wTarget = wUnder;
		}
	}
	else if(s_cMode == 'w') {
		pInput->isFire = 1;
		if(!s_ulStepFrame || s_ulFrame - s_ulStepFrame >= STRESS_STAY) {
			if(s_ulStepFrame) {
				s_ubTurret = (s_ubTurret + 1) % turretsCount();
			}
			s_ulStepFrame = s_ulFrame;
			eAction = AUTOPILOT_JUMP;
		}
		if(s_ulFrame > STRESS_FRAMES) {
			eAction = finish();
		}
	}
	else {
		pInput->isFire = 1;
		if(
			(LONG)pView->uwMapY - MODULE_SCREEN_Y <=
				(LONG)(ARENA_APPROACH_ROW + 4) * TUNNEL_TILE_SIZE ||
			s_ulFrame > QUIT_FRAMES
		) {
			eAction = finish();
		}
	}
	WORD wFuture = pView->wX + MODULE_SIZE / 2 + (pView->lSideSpeed >> 6);
	pInput->isLeft |= wFuture > wTarget + 3;
	pInput->isRight = !pInput->isLeft && wFuture < wTarget - 3;
	return s_isSnap ? AUTOPILOT_SNAP : eAction;
}

#endif /* AUTOPILOT */

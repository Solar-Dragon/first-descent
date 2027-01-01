#ifdef AUTOPILOT
#include "autopilot_lose.h"
#include <stdio.h>
#include <string.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#include "amikagfx.h"
#include "arena.h"
#include "autopilot_boss.h"
#include "boss.h"
#include "capsule.h"
#include "config.h"
#include "enemy.h"
#include "layer.h"
#include "pickup.h"

#define CHECK_FRAME 2    /* of a game: its state */
#define SCROLL_FRAMES 50 /* later: how far it has scrolled, what is drawn */
#define SKIP_FRAME 60
#define STRIP_FRAME 160 /* the start's message is gone by then */

typedef enum tGame {
	GAME_ESCAPE_WARNING = 1,
	GAME_WALL_AND_FLAME, /* a life in the arrival, two in the flame */
	GAME_ENERGY_OUT,
	GAME_ESCAPE_FIGHT,
	GAME_ESCAPE_DEATH,
	GAME_LAST
} tGame;

static UBYTE s_ubGame, s_ubCrashes, s_ubSnapped;
static UWORD s_uwFrame, s_uwCameraY;
static tBossPhase s_ePrevPhase;
static UBYTE s_isSkipped, s_isCrashing, s_isDone, s_isStripChecked;
static ULONG s_ulLeftovers;

void autopilotSnapFile(const char *szName, UWORD uwIndex) {
	char szFile[40];
	sprintf(szFile, "snap_%s_%u", szName, uwIndex);
	tFile *pFile = diskFileOpen(szFile, DISK_FILE_MODE_WRITE, 0);
	if(pFile) {
		fileClose(pFile);
	}
}

UBYTE autopilotLoseIsEndless(void) {
	return s_ubGame == GAME_ESCAPE_DEATH;
}

UWORD autopilotLoseGame(void) {
	return s_ubGame;
}

void autopilotLoseOnStart(void) {
	++s_ubGame;
	s_uwFrame = 0;
	s_ubCrashes = 0;
	s_ubSnapped = 0;
	s_isSkipped = s_isCrashing = s_isStripChecked = 0;
	s_ePrevPhase = BOSS_IDLE;
}

static void logState(const char *szWhen, const tAutopilotView *pView) {
	UBYTE ubEnemies = 0, ubShots = 0, ubPickups = 0;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		ubEnemies += enemiesGet(i)->ubState != ENEMY_FREE;
	}
	for(UBYTE i = 0; i < ENEMY_SHOTS; ++i) {
		ubShots += enemiesGetShot(i)->isActive;
	}
	for(UBYTE i = 0; i < PICKUP_MAX; ++i) {
		ubPickups += pickupGet(i)->isActive;
	}
	char szLine[120];
	sprintf(
		szLine, "g%u %s: sector=%u lives=%u energy=%u score=%lu level=%u row=%u",
		(UWORD)s_ubGame, szWhen, pView->uwSector, (UWORD)pView->ubLives,
		pView->uwEnergy, pView->ulScore, (UWORD)(pView->ubLevel + 1),
		(UWORD)((pView->uwMapY - MODULE_SCREEN_Y) / TUNNEL_TILE_SIZE)
	);
	autopilotLog(szLine);
	sprintf(
		szLine, "g%u %s: phase=%u bar=%u hp=%u/%u enemies=%u shots=%u pickups=%u capsule=%u",
		(UWORD)s_ubGame, szWhen, (UWORD)bossGetPhase(), (UWORD)bossIsBarShown(),
		bossGetPhase() == BOSS_IDLE ? 0 : bossGetHp(),
		bossGetPhase() == BOSS_IDLE ? 0 : bossGetHpMax(), (UWORD)ubEnemies,
		(UWORD)ubShots, (UWORD)ubPickups, (UWORD)capsuleGet()->ubTimer
	);
	autopilotLog(szLine);
}

tAutopilotAction autopilotLoseProcess(
	const tAutopilotView *pView, tInput *pInput, const char **pSnap
) {
	static const char *s_pNames[] = {"warning", "arrival", "fight", "dying", "clean"};
	static char s_szSnap[24];
	tBossPhase ePhase = bossGetPhase();
	UWORD uwCameraY = pView->uwMapY - MODULE_SCREEN_Y;
	UWORD t = bossGetTimer();
	const char *szSnap = 0;
	++s_uwFrame;
	memset(pInput, 0, sizeof(*pInput));
	if(s_isDone) {
		return AUTOPILOT_ESCAPE;
	}

	/* A new game has to be as clean as the first one */
	if(s_uwFrame == CHECK_FRAME) {
		logState("new", pView);
		s_uwCameraY = uwCameraY;
		s_ulLeftovers = 0;
	}
	if(s_uwFrame == CHECK_FRAME + SCROLL_FRAMES) {
		char szLine[120];
		/* Nothing may lie in the layer's buffers, but Amika's new message */
		s_ulLeftovers = layerFindLeftovers(amikaGfxGetRows());
		sprintf(
			szLine, "g%u new: scrolled %u px in %u frames, %lu words left over",
			(UWORD)s_ubGame, s_uwCameraY - uwCameraY, SCROLL_FRAMES, s_ulLeftovers
		);
		autopilotLog(szLine);
		szSnap = s_pNames[4];
	}

	/* Once no message is left: the strip has to be empty, the bar's rows too */
	if(
		!s_isStripChecked && s_uwFrame >= STRIP_FRAME && !bossIsBarShown() &&
		!amikaGfxGetRows()
	) {
		s_isStripChecked = 1;
		char szLine[80];
		sprintf(
			szLine, "g%u strip: frame %u, %lu words left over", (UWORD)s_ubGame,
			s_uwFrame, layerFindLeftovers(0)
		);
		autopilotLog(szLine);
		szSnap = "strip";
	}

	if(ePhase != s_ePrevPhase) {
		if(ePhase == BOSS_WARNING || ePhase == BOSS_FIGHT) {
			logState(ePhase == BOSS_WARNING ? s_pNames[0] : s_pNames[2], pView);
		}
		s_ePrevPhase = ePhase;
		s_ubSnapped = 0;
	}

	if(pView->isCrashing) {
		if(!s_isCrashing) {
			s_isCrashing = 1;
			++s_ubCrashes;
			logState("crash", pView);
			/* The sector starts again: jump to its end once more */
			if(ePhase == BOSS_IDLE) {
				s_isSkipped = 0;
				s_uwFrame = SKIP_FRAME - 5;
			}
		}
		return AUTOPILOT_NONE;
	}
	s_isCrashing = 0;

	pInput->isFire = 1;
	WORD wCentre = pView->wX + MODULE_SIZE / 2;
	WORD wTarget = 160;
	if(ePhase == BOSS_IDLE) {
		if(uwCameraY / TUNNEL_TILE_SIZE > ARENA_CAVERN_END) {
			wTarget = autopilotTunnelTarget(pView);
		}
	}
	else {
		wTarget = autopilotBossTarget(pView);
		tBossAttack eAttack = bossGetDef()->pStates[bossGetState()].ubAttack;
		if(
			s_ubGame == GAME_WALL_AND_FLAME && ePhase == BOSS_FIGHT &&
			(eAttack == ATTACK_WARN || eAttack == ATTACK_FLAME)
		) {
			wTarget = bossGetX() + bossGetDef()->ubCoreX;
		}
	}
	WORD wFuture = wCentre + (pView->lSideSpeed >> 6);
	pInput->isLeft = wFuture > wTarget + 3;
	pInput->isRight = wFuture < wTarget - 3;

	tAutopilotAction eAction = AUTOPILOT_NONE;
	UBYTE isSnapTime = 0;
	switch(s_ubGame) {
		case GAME_ESCAPE_WARNING:
			isSnapTime = ePhase == BOSS_WARNING && t >= 8;
			if(ePhase == BOSS_WARNING && t == 30) {
				logState("escape", pView);
				eAction = AUTOPILOT_ESCAPE;
			}
			break;
		case GAME_WALL_AND_FLAME:
			if(ePhase == BOSS_ARRIVE && !s_ubCrashes) {
				/* Into the wall while the boss flies in */
				pInput->isLeft = 1;
				pInput->isRight = 0;
			}
			isSnapTime = ePhase == BOSS_FIGHT && s_ubCrashes;
			break;
		case GAME_ENERGY_OUT:
			isSnapTime = ePhase == BOSS_FIGHT && t >= 5;
			if(ePhase == BOSS_FIGHT && t == 10) {
				eAction = AUTOPILOT_DRAIN_ENERGY;
			}
			break;
		case GAME_ESCAPE_FIGHT:
			if(ePhase == BOSS_FIGHT && t == 250) {
				logState("escape", pView);
				eAction = AUTOPILOT_ESCAPE;
			}
			break;
		case GAME_ESCAPE_DEATH:
			isSnapTime = ePhase == BOSS_DYING && t >= 20;
			if(ePhase == BOSS_DYING && t == 40) {
				logState("escape", pView);
				eAction = AUTOPILOT_ESCAPE;
			}
			break;
		default:
			if(ePhase == BOSS_FIGHT && t == 100) {
				logState("end", pView);
				autopilotQuit();
				s_isDone = 1;
				eAction = AUTOPILOT_ESCAPE;
			}
			break;
	}
	if(isSnapTime && !s_ubSnapped) {
		s_ubSnapped = 1;
		szSnap = s_pNames[ePhase == BOSS_WARNING ? 0 : ePhase == BOSS_DYING ? 3 : 2];
	}
	if(!s_isSkipped && s_uwFrame >= SKIP_FRAME && ePhase == BOSS_IDLE) {
		s_isSkipped = 1;
		eAction = AUTOPILOT_SKIP_TO_SECTOR_END;
	}
	if(szSnap && eAction == AUTOPILOT_NONE) {
		sprintf(s_szSnap, "%s_%u", szSnap, (UWORD)s_ubGame);
		*pSnap = s_szSnap;
		eAction = AUTOPILOT_SNAP;
	}
	return eAction;
}

#endif /* AUTOPILOT */

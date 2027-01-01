#ifdef AUTOPILOT
#include "autopilot_boss.h"
#include "autopilot_lose.h"
#include "amikagfx.h"
#include <stdio.h>
#include <string.h>
#include <ace/managers/blit.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include "arena.h"
#include "boss.h"
#include "capsule.h"
#include "config.h"
#include "enemy.h"
#include "layer.h"
#include "bossgfx.h"
#include "pickup.h"
#include "worlddef.h"

#define SKIP_FRAME 20
#define SKIP_ROWS 24      /* of tunnel flown before the cavern */
#define SECOND_FLIGHT 250 /* frames in the next sector before its skip */
#define QUIT_FRAMES (60 * 50 * 6)
#define LOSE_BELOW 60     /* percent of the health */
/* Camera row just above the loop, for the test of it */
#define NEAR_LOOP_ROW (ARENA_LOOP_ROW + 8)
/* Room for the module's centre between walls three tiles wide */
#define CENTRE_MIN (48 + 11)
#define CENTRE_MAX (272 - 11)

typedef enum tMode {
	MODE_OFF,
	MODE_FIGHT,
	MODE_STRESS,
	MODE_CHECK,
	MODE_SNAP,
	MODE_LOSE
} tMode;

static tMode s_eMode;
static ULONG s_ulFrame, s_ulFightFrames, s_ulSectorStart;
static tBossPhase s_ePrevPhase;
static UBYTE s_ubPrevState;
static UWORD s_uwStateT, s_uwSector, s_uwStartSector;
static UBYTE s_isLost, s_isNearLoopDone, s_isSkipDone;
static UWORD s_uwBounces, s_uwDamages, s_uwPickups, s_uwBossCrashes;
static UWORD s_uwMinEnergy;
static ULONG s_ulSnapped;
static const char *s_szSnap;
static UWORD s_uwSinceBounce = 0xFFFF;
/* Of the checks */
static ULONG s_ulLeftovers, s_ulChecked;
static UWORD s_uwLoops, s_uwSinceLoop = 0xFFFF, s_uwSeamChecks, s_uwSeamRows;

/* Frames with more work than this are counted, and the worst ones kept */
#define LONG_LINES 270
#define LONG_KEPT 8

typedef struct tLong {
	UWORD uwLines, uwFrame, uwTimer;
	UBYTE ubPhase, ubState, ubShots, ubDrones;
} tLong;

static tLong s_pLong[LONG_KEPT];
static ULONG s_ulLong;
static UBYTE s_isDefeatedNow;

static void logf1(const char *szFormat, ULONG a, ULONG b, ULONG c, ULONG d) {
	char szLine[120];
	sprintf(szLine, szFormat, a, b, c, d);
	autopilotLog(szLine);
}

void autopilotBossOnFrame(UWORD uwLines) {
	if(uwLines <= LONG_LINES) {
		return;
	}
	++s_ulLong;
	tLong *pLeast = &s_pLong[0];
	for(UBYTE i = 1; i < LONG_KEPT; ++i) {
		if(s_pLong[i].uwLines < pLeast->uwLines) {
			pLeast = &s_pLong[i];
		}
	}
	if(uwLines <= pLeast->uwLines) {
		return;
	}
	UBYTE ubDrones = 0;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		ubDrones += enemiesGet(i)->ubState != ENEMY_FREE;
	}
	*pLeast = (tLong){
		.uwLines = uwLines, .uwFrame = s_ulFrame, .uwTimer = bossGetTimer(),
		.ubPhase = bossGetPhase(), .ubState = bossGetState(), .ubDrones = ubDrones,
		.ubShots = enemiesGetShot(0)->isActive + enemiesGetShot(1)->isActive
	};
}

static void logLong(void) {
	logf1("frames over %lu lines: %lu", LONG_LINES, s_ulLong, 0, 0);
	for(UBYTE i = 0; i < LONG_KEPT; ++i) {
		const tLong *pLong = &s_pLong[i];
		if(!pLong->uwLines) {
			continue;
		}
		char szLine[120];
		sprintf(
			szLine, "  %u lines at frame %u: phase %u timer %u state %u drones %u shots %u",
			pLong->uwLines, pLong->uwFrame, (UWORD)pLong->ubPhase, pLong->uwTimer,
			(UWORD)pLong->ubState, (UWORD)pLong->ubDrones, (UWORD)pLong->ubShots
		);
		autopilotLog(szLine);
	}
}

/* The boss of the sector being flown, before its fight too */
static const tBossDef *getBoss(const tAutopilotView *pView) {
	return worldDefBoss(g_pWorlds, g_ubWorldCount, pView->uwSector);
}

void autopilotBossLoad(void) {
	static UBYTE s_isLoaded;
	if(s_isLoaded) {
		return;
	}
	s_isLoaded = 1;
	tFile *pFile = diskFileOpen("boss.txt", DISK_FILE_MODE_READ, 0);
	if(!pFile) {
		return;
	}
	char szWord[8] = {0};
	fileReadBytes(pFile, (UBYTE *)szWord, sizeof(szWord) - 1);
	fileClose(pFile);
	char cFirst = szWord[0], cSecond = szWord[1];
	for(UBYTE i = 0; szWord[i]; ++i) {
		if(szWord[i] >= '0' && szWord[i] <= '9') {
			s_uwStartSector = s_uwSector = szWord[i] - '0';
		}
	}
	s_eMode = cFirst == 'f' ? MODE_FIGHT : cFirst == 'c' ? MODE_CHECK :
		cFirst == 'l' ? MODE_LOSE : cSecond == 't' ? MODE_STRESS : MODE_SNAP;
}

UWORD autopilotBossSector(void) {
	return s_uwStartSector;
}

UBYTE autopilotBossIsOn(void) {
	return s_eMode != MODE_OFF;
}

UBYTE autopilotBossIsLose(void) {
	return s_eMode == MODE_LOSE;
}

UBYTE autopilotBossIsStress(void) {
	return s_eMode == MODE_STRESS;
}

const char *autopilotBossSnapName(void) {
	return s_szSnap;
}

void autopilotOnBossHit(UBYTE isDamage) {
	if(isDamage) {
		++s_uwDamages;
	}
	else {
		++s_uwBounces;
		s_uwSinceBounce = 0;
	}
}

void autopilotOnBossDefeated(void) {
	/* The line is written after the frame has been measured */
	s_isDefeatedNow = 1;
}

static void logDefeat(void) {
	logf1(
		"boss defeated after %lu frames of fight, %lu damaging hits, %lu bounces, energy %lu",
		s_ulFightFrames, s_uwDamages, s_uwBounces, 0
	);
}

void autopilotOnPickup(UBYTE ubCount) {
	s_uwPickups += ubCount;
}

void autopilotOnLoop(void) {
	++s_uwLoops;
	s_uwSinceLoop = 0;
}

/* Is the screen after the jumps the same as one redrawn from the map? */
static void checkSeam(const tTileBufferManager *pBuffer) {
	tTileBufferManager *pTiles = (tTileBufferManager *)pBuffer;
	tScrollBufferManager *pScroll = pTiles->pScroll;
	UWORD uwRing = pScroll->uwBmAvailHeight;
	ULONG ulRowBytes = pScroll->pFront->BytesPerRow;
	UWORD uwStart = pTiles->pCamera->uPos.uwY % uwRing;
	UBYTE *pSaved = AllocMem(ulRowBytes * PLAY_HEIGHT, MEMF_ANY);
	if(!pSaved) {
		autopilotLog("seam: no memory");
		return;
	}
	blitWait();
	for(UWORD y = 0; y < PLAY_HEIGHT; ++y) {
		memcpy(
			pSaved + y * ulRowBytes,
			pScroll->pFront->Planes[0] + ((uwStart + y) % uwRing) * ulRowBytes, ulRowBytes
		);
	}
	ULONG ulCacheBits = CacheControl(0, 0);
	tileBufferRedrawAll(pTiles);
	CacheControl(ulCacheBits, ~0uL);
	blitWait();
	UWORD uwBad = 0;
	for(UWORD y = 0; y < PLAY_HEIGHT; ++y) {
		uwBad += memcmp(
			pSaved + y * ulRowBytes,
			pScroll->pFront->Planes[0] + ((uwStart + y) % uwRing) * ulRowBytes, ulRowBytes
		) != 0;
	}
	FreeMem(pSaved, ulRowBytes * PLAY_HEIGHT);
	++s_uwSeamChecks;
	s_uwSeamRows += uwBad;
}

static void snap(const char *szName, UBYTE ubIndex, UBYTE isNow) {
	if(!isNow || s_eMode != MODE_SNAP || (s_ulSnapped & (1uL << ubIndex)) || s_szSnap) {
		return;
	}
	s_ulSnapped |= 1uL << ubIndex;
	s_szSnap = szName;
}

static void findSnaps(const tAutopilotView *pView, UWORD uwRow, const tBossState *pState) {
	tBossPhase ePhase = bossGetPhase();
	UWORD t = bossGetTimer();
	UBYTE isFight = ePhase == BOSS_FIGHT;
	UBYTE ubState = bossGetState();
	s_szSnap = 0;
	snap("widening", 0, ePhase == BOSS_IDLE && uwRow <= ARENA_CAVERN_END + 6);
	snap("warning", 1, ePhase == BOSS_WARNING && t == 8);
	snap("arrival", 2, ePhase == BOSS_ARRIVE && t == 55);
	snap("bar", 3, ePhase == BOSS_BAR && t == 25);
	/* Where Amika's message after a lost life has just given way to the bar */
	snap("handover", 23, s_isLost && ePhase == BOSS_BAR && t == 3);
	snap("covered", 4, isFight && ubState == 0 && s_uwStateT == 75);
	snap("announce", 21, isFight && pState->ubMove == MOVE_BRACE && s_uwStateT == 8);
	snap("lunge", 22, isFight && pState->ubMove == MOVE_LUNGE && s_uwStateT == 12);
	snap("hatch", 5, isFight && bossGetPose() == POSE_HATCH && s_uwStateT > 40);
	snap("bounce", 6, isFight && !pState->isOpen && s_uwSinceBounce == 1);
	snap("open", 7, isFight && pState->ubPose == POSE_OPEN && s_uwStateT == 30);
	snap("shots", 8, isFight && (pState->ubAttack == ATTACK_FIRE ||
		pState->ubAttack == ATTACK_FIRE_RIGHT) && s_uwStateT == 20);
	snap("flame_warning", 9, isFight && pState->ubAttack == ATTACK_WARN && s_uwStateT == 25);
	snap("flame", 10, isFight && pState->ubAttack == ATTACK_FLAME && s_uwStateT == 20);
	snap("hit", 11, isFight && bossGetPose() == POSE_HIT);
	snap("damaged", 12, isFight && bossIsDamaged() && s_uwStateT == 30);
	snap("restart", 13, s_isLost && ePhase == BOSS_ARRIVE && t == 25);
	snap("death", 14, ePhase == BOSS_DYING && t == 60);
	snap("blast", 15, ePhase == BOSS_BONUS && t == 3);
	snap("bonus", 16, ePhase == BOSS_BONUS && t == 60);
	snap("exit", 17, ePhase == BOSS_DONE && uwRow < NEAR_LOOP_ROW + 400 && s_uwStateT == 70);
	UBYTE isNext = pView->uwSector == s_uwStartSector + 1;
	snap("next_sector", 18, isNext && s_ulFrame - s_ulSectorStart == 60);
	snap("round2_flame", 19, isNext && isFight && pState->ubAttack == ATTACK_FLAME && s_uwStateT == 25);
	snap("round2_damaged", 20, isNext && isFight && bossIsDamaged() && pState->ubAttack == ATTACK_RELEASE && s_uwStateT == 70);
}

/*
 * Keeps what the fight can have on the screen there all at once: three minions,
 * two explosions, the cells, the capsule, the bonus number and every shot
 */
static void stress(const tAutopilotView *pView) {
	LONG lCameraY = (LONG)pView->uwMapY - MODULE_SCREEN_Y;
	if(bossGetPhase() != BOSS_FIGHT) {
		return;
	}
	/* The flame is only aimed once every minion has dived: none come with it */
	UBYTE ubAttack = getBoss(pView)->pStates[bossGetState()].ubAttack;
	if(
		ubAttack != ATTACK_WARN && ubAttack != ATTACK_FLAME &&
		enemiesMinionsAlive() < BOSS_MINIONS_ALIVE && !(s_ulFrame % 8)
	) {
		enemiesStartGroup(7, 3, 1);
		enemiesSpawnMinion(7, 60 + (s_ulFrame % 160), 40, 0x80, 0x100);
	}
	if(!(s_ulFrame % 24)) {
		enemiesBoom(70 + (s_ulFrame % 150), 60 + (s_ulFrame % 40), lCameraY);
	}
	pickupDrop(100, 100);
	pickupDrop(220, 150);
	if(!capsuleGet()->ubTimer) {
		capsuleDrop(160, lCameraY + 140);
	}
	if(!capsuleGetBonus()->ubTimer) {
		capsuleShowBonus(160, lCameraY + 80, lCameraY);
	}
}

static WORD chooseTarget(const tAutopilotView *pView, const tBossState *pState) {
	WORD wCentre = pView->wX + MODULE_SIZE / 2;
	WORD wCore = bossGetPhase() >= BOSS_ARRIVE && bossGetPhase() <= BOSS_FIGHT ?
		bossGetX() + getBoss(pView)->ubCoreX : 160;
	/* A barrel under the core rather than the gap between them */
	WORD wTarget = wCentre < wCore ? wCore - 10 : wCore + 10;
	for(UBYTE i = 0; i < PICKUP_MAX; ++i) {
		const tPickup *pPickup = pickupGet(i);
		if(pPickup->isActive && (pPickup->lY >> 8) > 110) {
			wTarget = pPickup->wX;
		}
	}
	if(bossGetPhase() == BOSS_FIGHT) {
		if(pState->ubAttack == ATTACK_WARN || pState->ubAttack == ATTACK_FLAME) {
			/* Once, to lose a life */
			if(
				s_eMode != MODE_LOSE && !s_isLost && bossGetHp() * 100uL < bossGetHpMax() * (ULONG)LOSE_BELOW
			) {
				return wCore;
			}
			WORD wLeft = wCore - BOSS_FLAME_HALF - 26, wRight = wCore + BOSS_FLAME_HALF + 26;
			return wCentre < wCore ? MAX(wLeft, CENTRE_MIN) : MIN(wRight, CENTRE_MAX);
		}
	}
	return autopilotDodge(pView, wTarget, CENTRE_MIN, CENTRE_MAX);
}

WORD autopilotBossTarget(const tAutopilotView *pView) {
	return chooseTarget(
		pView, &getBoss(pView)->pStates[bossGetPhase() == BOSS_FIGHT ? bossGetState() : 0]
	);
}

tAutopilotAction autopilotBossProcess(const tAutopilotView *pView, tInput *pInput) {
	if(s_eMode == MODE_LOSE) {
		return autopilotLoseProcess(pView, pInput, &s_szSnap);
	}
	tAutopilotAction eAction = AUTOPILOT_NONE;
	UWORD uwRow = (pView->uwMapY - MODULE_SCREEN_Y) / TUNNEL_TILE_SIZE;
	tBossPhase ePhase = bossGetPhase();
	const tBossState *pState =
		&getBoss(pView)->pStates[ePhase == BOSS_FIGHT ? bossGetState() : 0];
	++s_ulFrame;
	memset(pInput, 0, sizeof(*pInput));
	s_uwSinceBounce += s_uwSinceBounce < 0xFFFF;

	if(s_isDefeatedNow) {
		s_isDefeatedNow = 0;
		logDefeat();
	}

	if(!s_uwSinceLoop) {
		logf1("loop %lu of the cavern in frame %lu", s_uwLoops, s_ulFrame, 0, 0);
	}
	UBYTE isNewPhase = ePhase != s_ePrevPhase;
	if(isNewPhase || bossGetState() != s_ubPrevState) {
		s_uwStateT = 0;
	}
	else {
		++s_uwStateT;
	}
	s_ubPrevState = bossGetState();
	s_ulFightFrames += ePhase == BOSS_FIGHT && pView->isFlying;
	s_uwMinEnergy = pView->isFlying && ePhase == BOSS_FIGHT ?
		MIN(s_uwMinEnergy, pView->uwEnergy) : s_uwMinEnergy;

	if(isNewPhase) {
		if(ePhase == BOSS_WARNING) {
			autopilotLogPhase(s_isLost == 1 ? "lost life" : "approach");
			char szName[40];
			sprintf(szName, "boss: %s", getBoss(pView)->szName);
			autopilotLog(szName);
			if(s_isLost != 1) {
				s_uwDamages = s_uwBounces = s_uwPickups = 0;
				s_uwMinEnergy = ENERGY_MAX;
				s_ulFightFrames = 0;
			}
		}
		else if(ePhase == BOSS_FIGHT) {
			autopilotLogPhase("arrival");

		}
		else if(ePhase == BOSS_DYING) {
			autopilotLogPhase("fight");
		}
		else if(ePhase == BOSS_DONE) {
			autopilotLogPhase("death");
			logf1(
				"fight: %lu pickups, lowest energy %lu, level %lu",
				s_uwPickups, s_uwMinEnergy, pView->ubLevel + 1, 0
			);
		}
		s_ePrevPhase = ePhase;
	}
	if(pView->uwSector != s_uwSector) {
		autopilotLogPhase("exit");
		logf1(
			"sector %lu: score %lu, energy %lu, lives %lu",
			pView->uwSector, pView->ulScore, pView->uwEnergy, pView->ubLives
		);
		s_uwSector = pView->uwSector;
		s_ulSectorStart = s_ulFrame;
		s_isSkipDone = 0;
	}
	if(s_isLost == 1 && ePhase == BOSS_ARRIVE) {
		s_isLost = 2;
	}
	if(pView->isCrashing) {
		if(!s_isLost && ePhase != BOSS_IDLE) {
			s_isLost = 1;
		}
		/* The sector starts again: jump to its end once more */
		if(ePhase == BOSS_IDLE) {
			s_isSkipDone = 0;
			s_ulSectorStart = s_ulFrame;
		}
		return AUTOPILOT_NONE;
	}

	/* A capsule put under the module once the boss is gone has to be taken */
	static UWORD s_uwCapsuleWait;
	if(isNewPhase && ePhase == BOSS_DONE) {
		capsuleDrop(pView->wX + MODULE_SIZE / 2, (LONG)pView->uwMapY + MODULE_SIZE / 2);
		s_uwCapsuleWait = 20;
	}
	else if(s_uwCapsuleWait && !--s_uwCapsuleWait) {
		logf1("capsule after the boss: left %lu (0: taken)", capsuleGet()->ubTimer, 0, 0, 0);
	}

	pInput->isFire = 1;
	WORD wTarget;
	if(ePhase == BOSS_IDLE || ePhase == BOSS_DONE) {
		wTarget = 160;
		if(ePhase == BOSS_IDLE && uwRow > ARENA_CAVERN_END) {
			wTarget = autopilotTunnelTarget(pView);
		}
	}
	else {
		wTarget = chooseTarget(pView, pState);
	}
	WORD wFuture = pView->wX + MODULE_SIZE / 2 + (pView->lSideSpeed >> 6);
	pInput->isLeft = wFuture > wTarget + 3;
	pInput->isRight = wFuture < wTarget - 3;

	if(s_eMode == MODE_STRESS) {
		stress(pView);
	}
	if(s_eMode == MODE_CHECK) {
		/*
		 * The scan is slow. A left over pixel stays, so a look every few frames
		 * finds it; an odd number of them, to see both buffers.
		 */
		if(!(s_ulFrame % 15)) {
			/* The hidden buffer still has the bar as the boss has just gone */
			UBYTE isBar = bossIsBarShown() ||
				(bossGetPhase() == BOSS_BONUS && bossGetTimer() < 2);
			s_ulLeftovers += layerFindLeftovers(isBar ? BOSS_BAR_HEIGHT : amikaGfxGetRows());
			++s_ulChecked;
		}
		/* Right after a jump, a few frames later and well after it */
		if(s_uwSinceLoop == 0 || s_uwSinceLoop == 7 || s_uwSinceLoop == 99) {
			checkSeam(pView->pBuffer);
		}
		if(ePhase == BOSS_DONE && s_uwStateT == 100) {
			checkSeam(pView->pBuffer);
		}
	}
	s_uwSinceLoop += s_uwSinceLoop < 0xFFFF;
	findSnaps(pView, uwRow, pState);
	if(s_szSnap) {
		eAction = AUTOPILOT_SNAP;
	}
	if(
		!s_isSkipDone && ePhase != BOSS_FIGHT && uwRow > ARENA_APPROACH_ROW + SKIP_ROWS &&
		s_ulFrame - s_ulSectorStart >=
			(pView->uwSector != s_uwStartSector ? SECOND_FLIGHT : SKIP_FRAME)
	) {
		s_isSkipDone = 1;
		eAction = AUTOPILOT_SKIP_TO_SECTOR_END;
	}
	/* The fight after the lost life goes on next to the loop */
	else if(!s_isNearLoopDone && s_isLost == 2 && ePhase == BOSS_BAR) {
		s_isNearLoopDone = 1;
		eAction = AUTOPILOT_NEAR_LOOP;
	}

	if(
		(pView->uwSector == s_uwStartSector + 1 && ePhase == BOSS_DONE) ||
		pView->uwSector > s_uwStartSector + 1 ||
		s_ulFrame >= QUIT_FRAMES
	) {
		autopilotLogPhase("end");
		logLong();
		logf1("boss crashes %lu, loops %lu, frames %lu", s_uwBossCrashes, s_uwLoops, s_ulFrame, 0);
		if(s_eMode == MODE_CHECK) {
			logf1(
				"check: %lu frames, %lu words left over; %lu seam checks, %lu rows differ",
				s_ulChecked, s_ulLeftovers, s_uwSeamChecks, s_uwSeamRows
			);
		}
		autopilotQuit();
		eAction = AUTOPILOT_ESCAPE;
	}
	return eAction;
}

#endif /* AUTOPILOT */

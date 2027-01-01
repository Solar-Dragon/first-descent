#ifdef AUTOPILOT
#include "autopilot.h"
#include "autopilot_amika.h"
#include "autopilot_boss.h"
#include "autopilot_gate.h"
#include "autopilot_lose.h"
#include "autopilot_turret.h"
#include "pause.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <ace/managers/timer.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include "capsule.h"
#include "config.h"
#include "enemy.h"
#include "gate.h"
#include "score.h"
#include "tunnel.h"

/* Script, in frames of the whole run (50 per second) */
#define FRAME_FORCE_CRASH (30 * 50)     /* steer into a wall */
#define FRAME_DRAIN (45 * 50)           /* run out of energy */
#define FRAME_DENSE (55 * 50)           /* jump to the densest waves */
#define FRAME_STRESS (153 * 50)         /* worst case, after 150 s of flight */
#define FRAME_QUIT (193 * 50)

/* Before the script: short flights which end with Escape, the second one in a crash */
#define CYCLES 3
#define CYCLE_FRAMES (5 * 50)
#define TITLE_HELD_FRAMES 50
#define TITLE_PRESS_FRAMES 150

/* Then whole games, each lost in one way */
#define GAMES 3
#define GAME_WALL 0   /* fire held into Game Over, then released and pressed */
#define GAME_DRONES 1 /* further than the first; early press, then Escape */
#define GAME_ENERGY 2 /* less far than the second */
#define GAME_LIFE_FRAMES 100 /* flying before the end of a life is provoked */
#define OVER_HELD_FRAMES 150
#define OVER_EARLY_FRAME 20
#define OVER_END_FRAMES 250

/*
 * The music key, in frames since the program started: off on the first title,
 * on during the first flight, then off and on once more in the long flight
 * (frames of its script).
 */
#define MUSIC_OFF_TITLE 120
#define MUSIC_ON_FLIGHT 300
#define MUSIC_OFF_FRAME (70 * 50)
#define MUSIC_ON_FRAME (80 * 50)

/* The screens of the story, see autopilotStory() */
#define STORY_SNAP_FRAME 40
#define STORY_HELD_FRAMES 150
#define STORY_PRESS_FRAME 200
/* Frames of the flight after screen 4 before it is photographed */
#define STORY_FLIGHT_FRAMES 250

#define LOOK_ROWS 9
#define LOG_SIZE 12000

static ULONG s_ulFrame;
static ULONG s_ulMeasured, s_ulMissed, s_ulOver313;
static UWORD s_uwMaxLines;
static ULONG s_ulMaxFrame;
static UBYTE s_ubMaxDrones, s_ubMaxShots;
static UWORD s_uwDroneCrashes, s_uwShotCrashes;
static UWORD s_uwKills, s_uwCleared, s_uwPrevKills, s_uwPrevCleared;
static UWORD s_uwDrops, s_uwPicked, s_uwRenewed, s_uwBigBefore;
static UBYTE s_ubPrevCapsule, s_ubTopLevel;
static ULONG s_ulSumLines;
static ULONG s_ulPrevVblank;
static UBYTE s_isPrevMeasured;
static UWORD s_uwCrashes, s_uwRestarts, s_uwCells;
static UWORD s_uwCellHits, s_uwCellsShot;
static UWORD s_uwCellsMet, s_uwMetRow; /* cells which have come on screen */
static UBYTE s_ubMaxShotPairs;
static UBYTE s_isWallCrashDone, s_isDrainDone;
static UBYTE s_ubCycle, s_isQuitting;
static UWORD s_uwTitleFrame;
static ULONG s_ulAllFrames;
static UBYTE s_ubGame;
static UWORD s_uwOverFrame, s_uwLifeFrames;
/* What has scored in this game */
static UWORD s_uwCollectors, s_uwDarks, s_uwBonuses, s_uwGates, s_uwTurrets;
static UWORD s_uwGameCells; /* shot down */
static ULONG s_ulDistancePoints;
static tAutopilotView s_sPrevView;
static ULONG s_ulSectorFrame; /* when a new one is to be looked at again */
static tAutopilotView s_sLaterView;
static char s_szLog[LOG_SIZE];

static void logLine(const char *szFormat, ...) {
	char szLine[120];
	va_list vaArgs;
	va_start(vaArgs, szFormat);
	vsprintf(szLine, szFormat, vaArgs);
	va_end(vaArgs);
	if(strlen(s_szLog) + strlen(szLine) + 2 < LOG_SIZE) {
		strcat(s_szLog, szLine);
		strcat(s_szLog, "\n");
	}
}

void autopilotWriteLog(void) {
	char szStats[240];
	tFile *pFile = diskFileOpen("autopilot.log", DISK_FILE_MODE_WRITE, 1);
	if(!pFile) {
		return;
	}
	sprintf(
		szStats,
		"frames=%lu measured=%lu missed=%lu over_one_frame=%lu max_work_lines=%u "
		"avg_work_lines=%lu (frame=313 lines)\ncrashes=%u restarts=%u cells=%u max_shot_pairs=%u\ncell_hits=%u cells_shot=%u cells_met=%u\n",
		s_ulFrame, s_ulMeasured, s_ulMissed, s_ulOver313, s_uwMaxLines,
		s_ulMeasured ? s_ulSumLines / s_ulMeasured : 0,
		s_uwCrashes, s_uwRestarts, s_uwCells, (UWORD)s_ubMaxShotPairs,
		s_uwCellHits, s_uwCellsShot, s_uwCellsMet
	);
	fileWriteStr(pFile, szStats);
	sprintf(
		szStats,
		"max_drones=%u max_enemy_shots=%u kills=%u formations_cleared=%u "
		"drone_crashes=%u shot_crashes=%u\n",
		(UWORD)s_ubMaxDrones, (UWORD)s_ubMaxShots, s_uwKills, s_uwCleared,
		s_uwDroneCrashes, s_uwShotCrashes
	);
	fileWriteStr(pFile, szStats);
	sprintf(
		szStats,
		"long flight: formations_of_3+=%u capsules=%u renewed=%u picked=%u "
		"top_level=%u\n",
		(UWORD)(enemiesBigCount() - s_uwBigBefore), s_uwDrops, s_uwRenewed,
		s_uwPicked, (UWORD)(s_ubTopLevel + 1)
	);
	fileWriteStr(pFile, szStats);
	autopilotAmikaStats(szStats);
	fileWriteStr(pFile, szStats);
	fileWriteStr(pFile, s_szLog);
	fileClose(pFile);
}

static void logScore(const char *szName, ULONG ulScore) {
	ULONG ulSum = (ULONG)s_uwCollectors * SCORE_COLLECTOR +
		(ULONG)s_uwDarks * SCORE_DARK + (ULONG)s_uwBonuses * SCORE_FORMATION +
		(ULONG)s_uwGates * SCORE_GATE +
		(ULONG)s_uwTurrets * SCORE_TURRET +
		(ULONG)s_uwGameCells * SCORE_CELL +
		s_ulDistancePoints;
	logLine(
		"%s: score=%lu sum=%lu %s collectors=%u dark=%u formations=%u gates=%u turrets=%u cells_shot=%u distance=%lu",
		szName, ulScore, ulSum, ulScore == MIN(ulSum, SCORE_MAX) ? "OK" : "MISMATCH",
		s_uwCollectors, s_uwDarks, s_uwBonuses, s_uwGates, s_uwTurrets,
		s_uwGameCells, s_ulDistancePoints
	);
}

void autopilotOnHits(void) {
	uint16_t pBonus[ENEMY_MAX];
	UBYTE ubBonuses = 0;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = enemiesGet(i);
		/* Shot down in this very frame */
		if(
			pEnemy->ubState != ENEMY_BOOM || pEnemy->ubTimer != BOOM_FRAMES ||
			pEnemy->uwSpawn == SPAWN_NONE
		) {
			continue;
		}
		s_uwCollectors += pEnemy->ubType == ENEMY_COLLECTOR;
		s_uwDarks += pEnemy->ubType == ENEMY_DARK;
		if(
			enemiesIsCleared(pEnemy->uwSpawn) &&
			enemiesFormationSize(pEnemy->uwSpawn) >= CAPSULE_MIN_FORMATION
		) {
			UBYTE isNew = 1;
			for(UBYTE j = 0; j < ubBonuses; ++j) {
				isNew &= pBonus[j] != pEnemy->uwSpawn;
			}
			if(isNew) {
				pBonus[ubBonuses++] = pEnemy->uwSpawn;
				++s_uwBonuses;
			}
		}
	}
}

void autopilotOnGate(void) {
	++s_uwGates;
}

void autopilotOnTurret(void) {
	++s_uwTurrets;
}

void autopilotOnCellHit(UBYTE isDestroyed) {
	++s_uwCellHits;
	s_uwCellsShot += isDestroyed;
	s_uwGameCells += isDestroyed;
}

void autopilotOnDistance(UWORD uwPoints) {
	s_ulDistancePoints += uwPoints;
}

static void logSector(const tAutopilotView *pView) {
	logLine(
		"sector %u: score=%lu reached=%lu energy=%u lives=%u level=%u",
		pView->uwSector, pView->ulScore, pView->ulReached, pView->uwEnergy,
		(UWORD)pView->ubLives, (UWORD)(pView->ubLevel + 1)
	);
}

/*
 * Values just before a new sector and just after it, and two seconds later. The
 * latter are only kept: writing a line in flight would miss a frame.
 */
static void watchSector(const tAutopilotView *pView) {
	if(pView->uwSector > s_sPrevView.uwSector) {
		/* The frame which made the sector is not measured */
		logSector(&s_sPrevView);
		logSector(pView);
		s_ulSectorFrame = s_ulFrame + 100;
	}
	else if(s_ulFrame == s_ulSectorFrame) {
		s_sLaterView = *pView;
	}
	s_sPrevView = *pView;
}

static void logPhase(const char *szName) {
	logLine(
		"%s: measured=%lu missed=%lu over_one_frame=%lu avg=%lu peak=%u lines (frame %lu)",
		szName, s_ulMeasured, s_ulMissed, s_ulOver313,
		s_ulMeasured ? s_ulSumLines / s_ulMeasured : 0, s_uwMaxLines,
		s_ulMaxFrame
	);
	s_ulMeasured = s_ulMissed = s_ulOver313 = s_ulSumLines = 0;
	s_uwMaxLines = 0;
}

UBYTE autopilotIsMusicKey(void) {
	++s_ulAllFrames;
	if(s_ulAllFrames == MUSIC_OFF_TITLE || s_ulAllFrames == MUSIC_ON_FLIGHT) {
		return 1;
	}
	return s_ubCycle == CYCLES && s_ubGame >= GAMES &&
		(s_ulFrame == MUSIC_OFF_FRAME || s_ulFrame == MUSIC_ON_FRAME);
}

void autopilotLog(const char *szLine) {
	logLine("%s", szLine);
}

void autopilotLogPhase(const char *szName) {
	logPhase(szName);
	/* The line takes time of its own, not to count against the game */
	s_isPrevMeasured = 0;
}

ULONG autopilotSeed(ULONG ulSeed) {
	static ULONG s_ulFixed;
	static UBYTE s_isAsked;
	if(!s_isAsked) {
		s_isAsked = 1;
		tFile *pFile = diskFileOpen("seed.txt", DISK_FILE_MODE_READ, 0);
		if(pFile) {
			char szText[16] = {0};
			fileReadBytes(pFile, (UBYTE *)szText, sizeof(szText) - 1);
			fileClose(pFile);
			for(const char *p = szText; *p >= '0' && *p <= '9'; ++p) {
				s_ulFixed = s_ulFixed * 10 + *p - '0';
			}
		}
	}
	else if(s_ulFixed) {
		s_ulFixed = (s_ulFixed * 1103515245uL + 12345) & 0x7FFFFFFF;
	}
	return s_ulFixed ? s_ulFixed : ulSeed;
}

UBYTE autopilotLook(UBYTE ubLook, UBYTE ubCount) {
	static UBYTE s_ubShift, s_isAsked;
	if(!s_isAsked) {
		s_isAsked = 1;
		tFile *pFile = diskFileOpen("look.txt", DISK_FILE_MODE_READ, 0);
		if(pFile) {
			char cDigit = '0';
			fileReadBytes(pFile, (UBYTE *)&cDigit, 1);
			fileClose(pFile);
			s_ubShift = cDigit - '0';
		}
	}
	ubLook = (ubLook + s_ubShift) % ubCount;
	logLine("look %u", (UWORD)ubLook + 1);
	return ubLook;
}

void autopilotQuit(void) {
	s_isQuitting = 1;
}

void autopilotOnTitle(void) {
	autopilotBossLoad();
	autopilotGateLoad();
	autopilotTurretLoad();
	if((autopilotBossIsOn() || autopilotGateIsOn() || autopilotTurretIsOn()) && !s_isQuitting) {
		/* No cycles and no lost games, endless lives */
		s_ubCycle = CYCLES;
		s_ubGame = GAMES;
	}
	s_uwTitleFrame = 0;
	s_isPrevMeasured = 0;
	logLine(
		"title: chip free=%lu largest=%lu cache=%lx",
		AvailMem(MEMF_CHIP), AvailMem(MEMF_CHIP | MEMF_LARGEST), CacheControl(0, 0)
	);
}

UBYTE autopilotTitle(tInput *pInput) {
	++s_uwTitleFrame;
	memset(pInput, 0, sizeof(*pInput));
	if(autopilotBossIsLose() && s_uwTitleFrame == 20 && autopilotLoseGame()) {
		autopilotSnapFile("title", autopilotLoseGame());
	}
	pInput->isFire = !s_isQuitting && (
		s_uwTitleFrame <= TITLE_HELD_FRAMES || s_uwTitleFrame > TITLE_PRESS_FRAMES
	);
	return s_isQuitting && s_uwTitleFrame > TITLE_PRESS_FRAMES;
}

void autopilotOnStart(UWORD uwFrames) {
	s_uwLifeFrames = 0;
	if(autopilotBossIsLose()) {
		autopilotLoseOnStart();
	}
	s_uwCollectors = s_uwDarks = s_uwBonuses = s_uwGates = s_uwTurrets = 0;
	s_uwGameCells = 0;
	s_ulDistancePoints = 0;
	s_ulSectorFrame = 0;
	s_sPrevView.uwSector = 0;
	logLine(
		"start: title frame %u, over frame %u, %u vblanks to the game, cache=%lx",
		s_uwTitleFrame, s_uwOverFrame, uwFrames, CacheControl(0, 0)
	);
	s_uwTitleFrame = s_uwOverFrame = 0;
}

void autopilotOnGameOver(ULONG ulScore, UBYTE isRecord) {
	s_uwOverFrame = 0;
	s_isPrevMeasured = 0;
	logLine(
		"game over %u: score=%lu record=%u chip free=%lu largest=%lu",
		(UWORD)s_ubGame, ulScore, (UWORD)isRecord,
		AvailMem(MEMF_CHIP), AvailMem(MEMF_CHIP | MEMF_LARGEST)
	);
	logScore("game", ulScore);
}

UBYTE autopilotGameOver(tInput *pInput) {
	++s_uwOverFrame;
	memset(pInput, 0, sizeof(*pInput));
	if(autopilotBossIsLose() && s_uwOverFrame == 100) {
		autopilotSnapFile("over", autopilotLoseGame());
	}
	if(s_ubGame == GAME_WALL) {
		pInput->isFire = s_uwOverFrame <= OVER_HELD_FRAMES;
	}
	else if(s_ubGame == GAME_DRONES) {
		pInput->isFire = (
			s_uwOverFrame >= OVER_EARLY_FRAME && s_uwOverFrame < OVER_EARLY_FRAME + 10
		);
	}
	if(s_uwOverFrame < OVER_END_FRAMES) {
		return 0;
	}
	UBYTE isEscape = s_ubGame == GAME_DRONES;
	pInput->isFire = !isEscape;
	/* The last of them leads into the long flight */
	if(++s_ubGame == GAMES) {
		logPhase("games");
		s_ulFrame = 0;
		s_uwBigBefore = enemiesBigCount();
		s_uwPicked = s_ubTopLevel = 0;
	}
	return isEscape;
}

UBYTE autopilotStory(UBYTE ubScreen, UWORD uwFrames) {
	if(uwFrames == STORY_SNAP_FRAME) {
		autopilotSnapFile("story", ubScreen + 1);
	}
	switch(ubScreen) {
		case 1: /* only the time */
			return 0;
		case 2:
			return uwFrames == STORY_PRESS_FRAME ? PAUSE_KEY : 0;
		default:
			return uwFrames < STORY_HELD_FRAMES || uwFrames == STORY_PRESS_FRAME ?
				PAUSE_FIRE : 0;
	}
}

static UWORD s_uwAfterStory;

void autopilotOnStory(UBYTE ubScreen, UWORD uwVblanks) {
	s_isPrevMeasured = 0;
	logLine("story %u: shown in %u vblanks", (UWORD)ubScreen + 1, uwVblanks);
}

void autopilotOnStoryEnd(UBYTE ubScreen, UWORD uwFrames, UBYTE ubInput) {
	logLine(
		"story %u: left after %u frames, input %u, chip free=%lu largest=%lu",
		(UWORD)ubScreen + 1, uwFrames, (UWORD)ubInput,
		AvailMem(MEMF_CHIP), AvailMem(MEMF_CHIP | MEMF_LARGEST)
	);
	if(ubScreen == 3) {
		s_uwAfterStory = STORY_FLIGHT_FRAMES;
	}
}

UBYTE autopilotStorySnap(void) {
	if(!s_uwAfterStory || --s_uwAfterStory) {
		return 0;
	}
	autopilotSnapFile("after_story", 4);
	logLine("after story 4: flying, cache=%lx", CacheControl(0, 0));
	return 1;
}

UBYTE autopilotIsEndless(void) {
	return autopilotBossIsLose() ? autopilotLoseIsEndless() : s_ubGame >= GAMES;
}

UBYTE autopilotIsStress(void) {
	return autopilotTurretIsStress() || (!autopilotBossIsOn() && !autopilotGateIsOn() &&
		!autopilotTurretIsOn() && s_ulFrame >= FRAME_STRESS);
}

void autopilotFrameDone(UWORD uwWorkLines, ULONG ulStartVblank, UBYTE isMeasured) {
	/*
	 * Frames start at a fixed beam position, so consecutive starts are exactly
	 * one vertical blank apart unless a frame has been missed.
	 */
	/* The first frame of the worst case closes the normal play */
	if(s_ulFrame == FRAME_STRESS && !autopilotBossIsOn() && !autopilotGateIsOn() &&
		!autopilotTurretIsOn()) {
		logPhase("play");
		s_isPrevMeasured = 0;
		/* Writing the line takes time of its own, not to count against the game */
		isMeasured = 0;
	}
	if(isMeasured && s_isPrevMeasured) {
		++s_ulMeasured;
		s_ulSumLines += uwWorkLines;
		if(uwWorkLines > s_uwMaxLines) {
			s_uwMaxLines = uwWorkLines;
			s_ulMaxFrame = s_ulFrame;
		}
		if(uwWorkLines >= 313) {
			++s_ulOver313;
		}
		autopilotBossOnFrame(uwWorkLines);
		ULONG ulPassed = ulStartVblank - s_ulPrevVblank;
		if(ulPassed > 1) {
			s_ulMissed += ulPassed - 1;
		}
	}
	s_ulPrevVblank = ulStartVblank;
	s_isPrevMeasured = isMeasured;
	if(s_ulFrame == FRAME_QUIT - 1 && !autopilotBossIsOn() && !autopilotGateIsOn() &&
		!autopilotTurretIsOn()) {
		logPhase("worst");
	}
}

void autopilotOnCapsule(UBYTE ubLevel) {
	if(s_ulFrame >= FRAME_STRESS) {
		return;
	}
	++s_uwPicked;
	/* No log line: writing one takes longer than a frame */
	s_ubTopLevel = MAX(s_ubTopLevel, ubLevel);
}

void autopilotOnCrash(
	const char *szReason, UWORD uwDistance, UBYTE ubLives, UBYTE ubLevel
) {
	++s_uwCrashes;
	s_uwDroneCrashes += !strcmp(szReason, "drone");
	s_uwShotCrashes += !strcmp(szReason, "shot");
	logLine(
		"t=%lu crash %s dist=%u lives=%u level=%u",
		s_ulFrame / 50, szReason, uwDistance, (UWORD)ubLives, (UWORD)(ubLevel + 1)
	);
}

void autopilotOnRestart(UWORD uwFrames) {
	++s_uwRestarts;
	logLine("t=%lu restart after %u vblanks", s_ulFrame / 50, uwFrames);
}

void autopilotOnCells(UBYTE ubCount) {
	s_uwCells += ubCount;
}

void autopilotOnSector(ULONG ulSeed, UWORD uwFrames) {
	logLine("t=%lu sector seed=%lu generated in %u vblanks", s_ulFrame / 50, ulSeed, uwFrames);
}

static UBYTE isOpen(const tTileBufferManager *pBuffer, BYTE bCol, UWORD uwRow) {
	if(bCol < 0 || bCol >= TUNNEL_COLS) {
		return 0;
	}
	UWORD uwTile = pBuffer->pTileData[(UBYTE)bCol][uwRow];
	/* The stumps of a destroyed gate are passed like floor */
	return uwTile < TILE_ROCK || (
		uwTile >= PICTURE_GATE + GATE_PART_STUMP_L * GATE_ROWS &&
		!mapPictureIsSolid(uwTile, 0, 0)
	);
}

/* What threatens the module's row soon: centre x and weight */
typedef struct tThreat {
	WORD wX;
	UBYTE ubReach;
	UWORD uwWeight;
} tThreat;

static tThreat s_pThreats[ENEMY_MAX + ENEMY_SHOTS];
static UBYTE s_ubThreats;

static void findThreats(const tAutopilotView *pView) {
	LONG lCameraY = (LONG)pView->uwMapY - MODULE_SCREEN_Y;
	s_ubThreats = 0;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = enemiesGet(i);
		WORD wBelow = (WORD)(pEnemy->lY - lCameraY) - MODULE_SCREEN_Y;
		/* The nearer a drone, the more it matters */
		if(pEnemy->ubState == ENEMY_ALIVE && wBelow > -100 && wBelow < 24) {
			s_pThreats[s_ubThreats++] = (tThreat){
				.wX = pEnemy->wX + DRONE_SIZE / 2, .ubReach = 23, .uwWeight = 200 + wBelow
			};
		}
	}
	for(UBYTE i = 0; i < ENEMY_SHOTS; ++i) {
		const tEnemyShot *pShot = enemiesGetShot(i);
		WORD wY = pShot->lY >> 8;
		if(!pShot->isActive || wY > MODULE_SCREEN_Y + HIT_BOTTOM) {
			continue;
		}
		WORD wFrames = (WORD)(MODULE_SCREEN_Y + 12 - wY) * 256 / pShot->wDy;
		if(wFrames < 40) {
			s_pThreats[s_ubThreats++] = (tThreat){
				.wX = (pShot->lX >> 8) + ENEMY_SHOT_SIZE / 2 +
					(WORD)(((LONG)pShot->wDx * wFrames) >> 8),
				.ubReach = 17, .uwWeight = 300
			};
		}
	}
}

/* How bad it is to be with the module's centre at wX */
static UWORD danger(WORD wX) {
	UWORD uwDanger = 0;
	for(UBYTE i = 0; i < s_ubThreats; ++i) {
		if(ABS(s_pThreats[i].wX - wX) < s_pThreats[i].ubReach) {
			uwDanger += s_pThreats[i].uwWeight;
		}
	}
	return uwDanger;
}

/*
 * Leaves the tunnel target for a safe place, preferably under a drone which is
 * still far enough to be shot down.
 */
WORD autopilotDodge(const tAutopilotView *pView, WORD wTarget, WORD wMin, WORD wMax) {
	LONG lCameraY = (LONG)pView->uwMapY - MODULE_SCREEN_Y;
	/* A closed gate on the screen is to be shot open, at its lock */
	for(UBYTE i = 0; i < GATE_COUNT; ++i) {
		const tGate *pGate = gatesGet(i);
		LONG lY = (LONG)pGate->uwRow * TUNNEL_TILE_SIZE - lCameraY;
		if(!pGate->isDestroyed && lY > -64 && lY < MODULE_SCREEN_Y) {
			return MIN(MAX(pGate->ubLeft * 16 + pGate->ubWidth * 8, wMin), wMax);
		}
	}
	WORD wWanted = wTarget, wNearest = -32;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = enemiesGet(i);
		WORD wY = (WORD)(pEnemy->lY - lCameraY);
		WORD wX = pEnemy->wX + DRONE_SIZE / 2;
		if(
			pEnemy->ubState == ENEMY_ALIVE && wY > wNearest && wY < MODULE_SCREEN_Y - 60 &&
			wX >= wMin && wX <= wMax
		) {
			wNearest = wY;
			wWanted = wX;
		}
	}
	/* A capsule comes before a target */
	const tCapsule *pCapsule = capsuleGet();
	if(pCapsule->ubTimer) {
		wWanted = pCapsule->wX;
	}
	findThreats(pView);
	wWanted = MIN(MAX(wWanted, wMin), wMax);
	if(!s_ubThreats || !danger(wWanted)) {
		return wWanted;
	}
	WORD wCentre = pView->wX + MODULE_SIZE / 2;
	WORD wBest = wTarget;
	ULONG ulBest = 0xFFFFFFFF;
	for(WORD wX = wMin; wX <= wMax; wX += 8) {
		/* Danger on the way counts too, not to run into what is being avoided */
		UWORD uwDanger = danger(wX) + danger((wX + wCentre) >> 1);
		UWORD uwScore = MIN(uwDanger, 2000) * 32 + ABS(wX - wWanted);
		if(uwScore < ulBest) {
			ulBest = uwScore;
			wBest = wX;
		}
	}
	/* The ends of the passage: a lane beside a formation is narrow */
	if(danger(wBest)) {
		wBest = danger(wMin) <= danger(wMax) ? (danger(wMin) < danger(wBest) ? wMin : wBest) :
			(danger(wMax) < danger(wBest) ? wMax : wBest);
	}
	return wBest;
}

/* Returns the x the module's centre should move to. */
static WORD chooseTarget(const tAutopilotView *pView, WORD *pMin, WORD *pMax) {
	const tTileBufferManager *pBuffer = pView->pBuffer;
	UWORD uwRow = (pView->uwMapY + HIT_BOTTOM) >> 4;
	WORD wCentre = pView->wX + MODULE_SIZE / 2;
	BYTE bLo = wCentre >> 4, bHi = bLo;

	while(isOpen(pBuffer, bLo - 1, uwRow)) {
		--bLo;
	}
	while(isOpen(pBuffer, bHi + 1, uwRow)) {
		++bHi;
	}

	WORD wCell = -1;
	for(UBYTE i = 1; i <= LOOK_ROWS && uwRow >= i; ++i) {
		UWORD uwY = uwRow - i;
		/*
		 * Open run of this row overlapping the passage so far. Around an island
		 * the one nearer to the module wins, so that it does not change its mind.
		 */
		BYTE bBestLo = 0, bBestHi = -1;
		WORD wBestDistance = 0x7FFF;
		for(BYTE x = bLo; x <= bHi; ++x) {
			if(!isOpen(pBuffer, x, uwY)) {
				continue;
			}
			BYTE bRunHi = x;
			while(bRunHi < bHi && isOpen(pBuffer, bRunHi + 1, uwY)) {
				++bRunHi;
			}
			WORD wDistance = (x + bRunHi + 1) * 8 - wCentre;
			if(wDistance < 0) {
				wDistance = -wDistance;
			}
			if(bRunHi > x && wDistance < wBestDistance) {
				wBestDistance = wDistance;
				bBestLo = x;
				bBestHi = bRunHi;
			}
			x = bRunHi;
		}
		if(bBestHi - bBestLo < 1) {
			break;
		}
		bLo = bBestLo;
		bHi = bBestHi;
		if(wCell < 0) {
			for(BYTE x = bLo; x <= bHi; ++x) {
				if(mapPictureIsCell(pBuffer->pTileData[(UBYTE)x][uwY])) {
					wCell = x * 16 + 8;
				}
			}
		}
	}

	WORD wMin = bLo * 16 + 16, wMax = bHi * 16;
	/* Dodging may go nearer to the walls: the hitbox ends 10 px from the centre */
	*pMin = bLo * 16 + 11;
	*pMax = bHi * 16 + 5;
	if(wCell >= wMin && wCell <= wMax) {
		return wCell;
	}
	return (bLo + bHi + 1) * 8;
}

/* The x of the nearest drone within the passage, to run into it */
static WORD ramTarget(const tAutopilotView *pView, WORD wTarget, WORD wMin, WORD wMax) {
	LONG lCameraY = (LONG)pView->uwMapY - MODULE_SCREEN_Y;
	WORD wNearest = -32;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = enemiesGet(i);
		WORD wY = (WORD)(pEnemy->lY - lCameraY);
		WORD wX = pEnemy->wX + DRONE_SIZE / 2;
		if(pEnemy->ubState == ENEMY_ALIVE && wY > wNearest && wY < MODULE_SCREEN_Y + HIT_BOTTOM) {
			wNearest = wY;
			wTarget = MIN(MAX(wX, wMin), wMax);
		}
	}
	return wTarget;
}

/*
 * The worst case needs no path: nothing hurts there. Looking for one takes some
 * 30 lines of a frame which has few to spare, and would miss frames of its own.
 */
static WORD stressTarget(const tAutopilotView *pView) {
	UWORD uwRow = ((pView->uwMapY + HIT_BOTTOM) >> 4) - 4;
	BYTE bCol = (pView->wX + MODULE_SIZE / 2) >> 4;
	/* The open column nearest to the module's, then the run it is in */
	for(BYTE i = 0; i < TUNNEL_COLS && !isOpen(pView->pBuffer, bCol, uwRow); ++i) {
		bCol += (i & 1) ? i + 1 : -(i + 1);
	}
	BYTE bLo = bCol, bHi = bCol;
	while(isOpen(pView->pBuffer, bLo - 1, uwRow)) {
		--bLo;
	}
	while(isOpen(pView->pBuffer, bHi + 1, uwRow)) {
		++bHi;
	}
	return (bLo + bHi + 1) * 8;
}

WORD autopilotTunnelTarget(const tAutopilotView *pView) {
	static WORD s_wTarget = 160;
	static UBYTE s_ubWait;
	/* Thinking every frame would itself miss frames */
	if(autopilotIsStress()) {
		return stressTarget(pView);
	}
	if(!(++s_ubWait & 3)) {
		WORD wMin, wMax;
		s_wTarget = chooseTarget(pView, &wMin, &wMax);
		if(wMax >= wMin) {
			s_wTarget = autopilotDodge(pView, s_wTarget, wMin, wMax);
		}
	}
	return s_wTarget;
}

/* One frame of a game which is to be lost */
static tAutopilotAction loseGame(const tAutopilotView *pView, tInput *pInput) {
	static WORD s_wTarget = 160;
	if(pView->isCrashing) {
		s_uwLifeFrames = 0;
		/* Fire stays held into Game Over */
		pInput->isFire = s_ubGame == GAME_WALL;
		return AUTOPILOT_NONE;
	}
	++s_uwLifeFrames;
	pInput->isFire = s_ubGame != GAME_DRONES;
	if(s_ubGame == GAME_WALL && s_uwLifeFrames > GAME_LIFE_FRAMES) {
		pInput->isLeft = 1;
		return AUTOPILOT_NONE;
	}
	if(!(s_uwLifeFrames % 4)) {
		WORD wMin, wMax;
		s_wTarget = chooseTarget(pView, &wMin, &wMax);
		if(wMax >= wMin) {
			s_wTarget = s_ubGame == GAME_DRONES ?
				ramTarget(pView, s_wTarget, wMin, wMax) :
				autopilotDodge(pView, s_wTarget, wMin, wMax);
		}
	}
	WORD wFuture = pView->wX + MODULE_SIZE / 2 + (pView->lSideSpeed >> 6);
	pInput->isLeft = wFuture > s_wTarget + 3;
	pInput->isRight = wFuture < s_wTarget - 3;
	if(s_ubGame == GAME_DRONES && pView->uwTravelled < AUTOPILOT_DENSE_DISTANCE) {
		return AUTOPILOT_JUMP_TO_DENSE;
	}
	if(s_ubGame == GAME_ENERGY && !(s_uwLifeFrames % GAME_LIFE_FRAMES)) {
		return AUTOPILOT_DRAIN_ENERGY;
	}
	return AUTOPILOT_NONE;
}

/* Counts the cells of every map row which comes on screen */
static void watchCells(const tAutopilotView *pView) {
	UWORD uwRow = (pView->uwMapY - MODULE_SCREEN_Y) >> 4;
	/* A jump or a restart: everything on screen is met anew */
	if(uwRow > s_uwMetRow || s_uwMetRow - uwRow > 2) {
		s_uwMetRow = uwRow + PLAY_HEIGHT / 16;
	}
	while(s_uwMetRow > uwRow) {
		--s_uwMetRow;
		for(UBYTE x = 0; x < TUNNEL_COLS; ++x) {
			s_uwCellsMet += mapPictureIsCell(pView->pBuffer->pTileData[x][s_uwMetRow]);
		}
	}
}

tAutopilotAction autopilotProcess(const tAutopilotView *pView, tInput *pInput) {
	tAutopilotAction eAction = AUTOPILOT_NONE;
	++s_ulFrame;
	memset(pInput, 0, sizeof(*pInput));
	if(pView->isFlying && !pView->isCrashing) {
		watchCells(pView);
	}
	if(pView->ubShotPairs > s_ubMaxShotPairs) {
		s_ubMaxShotPairs = pView->ubShotPairs;
	}
	UBYTE ubDrones = 0, ubShots = 0;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		ubDrones += enemiesGet(i)->ubState != ENEMY_FREE;
	}
	for(UBYTE i = 0; i < ENEMY_SHOTS; ++i) {
		ubShots += enemiesGetShot(i)->isActive;
	}
	s_ubMaxDrones = MAX(s_ubMaxDrones, ubDrones);
	s_ubMaxShots = MAX(s_ubMaxShots, ubShots);
	/* The counts start again with every restart */
	UWORD uwKills = enemiesKillCount(), uwCleared = enemiesClearedCount();
	if(s_ulFrame < FRAME_STRESS) {
		s_uwKills += uwKills >= s_uwPrevKills ? uwKills - s_uwPrevKills : uwKills;
		s_uwCleared += uwCleared >= s_uwPrevCleared ? uwCleared - s_uwPrevCleared : uwCleared;
	}
	/* A new or renewed capsule: its time jumps to the full one */
	UBYTE ubCapsule = capsuleGet()->ubTimer;
	if(
		s_ubCycle == CYCLES && s_ubGame >= GAMES && s_ulFrame < FRAME_STRESS &&
		ubCapsule > s_ubPrevCapsule
	) {
		if(s_ubPrevCapsule) {
			++s_uwRenewed;
		}
		else {
			++s_uwDrops;
		}
	}
	s_ubPrevCapsule = ubCapsule;
	s_uwPrevKills = uwKills;
	s_uwPrevCleared = uwCleared;

	if(autopilotBossIsOn()) {
		return autopilotBossProcess(pView, pInput);
	}
	if(autopilotGateIsOn()) {
		return autopilotGateProcess(pView, pInput);
	}
	if(autopilotTurretIsOn()) {
		return autopilotTurretProcess(pView, pInput);
	}
	if(s_ubCycle < CYCLES && s_ulFrame >= CYCLE_FRAMES) {
		if(s_ubCycle != 1 || pView->isCrashing) {
			logPhase("cycle");
			++s_ubCycle;
			/* The script starts again with the next flight */
			s_ulFrame = 0;
			return AUTOPILOT_ESCAPE;
		}
		/* Into the wall */
		pInput->isLeft = 1;
		return AUTOPILOT_NONE;
	}
	watchSector(pView);
	if(s_ulFrame == FRAME_STRESS) {
		/* The end of normal play, the worst case fakes its drones */
		logScore("play", pView->ulScore);
		if(s_sLaterView.uwSector) {
			logLine("two seconds after the sector end:");
			logSector(&s_sLaterView);
		}
	}
	if(s_ubCycle == CYCLES && s_ubGame < GAMES) {
		return loseGame(pView, pInput);
	}

	if(pView->isCrashing) {
		/* Nothing to do, the same tunnel comes back by itself */
	}
	else if(
		s_ulFrame >= FRAME_FORCE_CRASH && !s_isWallCrashDone
	) {
		pInput->isLeft = 1;
		pInput->isFire = 1;
	}
	else {
		pInput->isFire = 1;
		/* Thinking every frame would itself miss frames */
		static WORD s_wTarget = 160;
		/* In the worst case it is invulnerable and only needs to stay clear */
		if(autopilotIsStress()) {
			s_wTarget = stressTarget(pView);
		}
		else if(!(s_ulFrame % 4)) {
			WORD wMin, wMax;
			s_wTarget = chooseTarget(pView, &wMin, &wMax);
			if(wMax >= wMin) {
				s_wTarget = autopilotDodge(pView, s_wTarget, wMin, wMax);
			}
		}
		WORD wTarget = s_wTarget;
		/* Allow for the inertia */
		WORD wFuture = pView->wX + MODULE_SIZE / 2 + (pView->lSideSpeed >> 6);
		pInput->isLeft = wFuture > wTarget + 3;
		pInput->isRight = wFuture < wTarget - 3;
		/* 10 s cruise, 10 s full speed, 5 s slow */
		UWORD uwPhase = (s_ulFrame / 50) % 25;
		pInput->isUp = uwPhase >= 10 && uwPhase < 20;
		pInput->isDown = uwPhase >= 20;
		if(s_ulFrame >= FRAME_STRESS) {
			pInput->isUp = 1;
			pInput->isDown = 0;
		}

		if(s_ulFrame >= FRAME_DRAIN && !s_isDrainDone) {
			s_isDrainDone = 1;
			eAction = AUTOPILOT_DRAIN_ENERGY;
		}
		/* Again after every crash there, which leads back to the start */
		else if(
			s_ulFrame >= FRAME_DENSE &&
			/* Also back from far on: the flight's test stays in the tunnel */
			(
				pView->uwTravelled < AUTOPILOT_DENSE_DISTANCE ||
				pView->uwTravelled > AUTOPILOT_DENSE_DISTANCE + 7000
			)
		) {
			eAction = AUTOPILOT_JUMP_TO_DENSE;
		}
	}

	/* A forced wall crash is done once the module is exploding */
	if(pView->isCrashing && s_ulFrame >= FRAME_FORCE_CRASH) {
		s_isWallCrashDone = 1;
	}

	if(s_ulFrame >= FRAME_QUIT) {
		s_isQuitting = 1;
		eAction = AUTOPILOT_ESCAPE;
	}
	return eAction;
}

#endif /* AUTOPILOT */

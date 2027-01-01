#ifdef AUTOPILOT
#include "autopilot_pause.h"
#include <stdio.h>
#include <string.h>
#include <ace/managers/blit.h>
#include <ace/managers/timer.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#include "amika.h"
#include "autopilot_boss.h"
#include "autopilot_lose.h"
#include "boss.h"
#include "gate.h"
#include "layer.h"
#include "pause.h"

#define SEED 4242
#define LOG_SIZE 24000
#define STATE_PERIOD 100 /* frames of flight */
/* Of the layer's buffer, margins included */
#define LAYER_BYTES (160uL * (240 + 2 * LAYER_DRONE_HEIGHT))

typedef enum tCause {
	CAUSE_EARLY,  /* long, with the menu walked through and Escape mashed */
	CAUSE_AMIKA,  /* with a message of hers on the screen */
	CAUSE_FIGHT,  /* in a boss fight */
	CAUSE_GATE,   /* with the text of a checkpoint */
	CAUSE_COUNT
} tCause;

static const char *s_pCauses[CAUSE_COUNT] = {"early", "amika", "fight", "gate"};

static char s_cMode = '?';
static ULONG s_ulFrame, s_ulPauses, s_ulCrashes;
static UBYTE s_pDone[CAUSE_COUNT], s_ubCause, s_isCrashAsked, s_isCrashBefore;
static UWORD s_uwFight, s_uwMessage, s_uwGate;
static int8_t s_bCheckpoint = -1;
static ULONG s_ulBegin, s_ulShownBefore;
static char s_szState[200], s_szLog[LOG_SIZE];

static void note(const char *szLine) {
	if(strlen(s_szLog) + strlen(szLine) + 2 < LOG_SIZE) {
		strcat(s_szLog, szLine);
		strcat(s_szLog, "\n");
	}
}

UBYTE autopilotPauseIsOn(void) {
	if(s_cMode == '?') {
		s_cMode = 0;
		tFile *pFile = diskFileOpen("pause.txt", DISK_FILE_MODE_READ, 0);
		if(pFile) {
			fileReadBytes(pFile, (UBYTE *)&s_cMode, 1);
			fileClose(pFile);
		}
	}
	return s_cMode != 0;
}

ULONG autopilotPauseSeed(void) {
	return autopilotPauseIsOn() ? SEED : 0;
}

/* Of the buffer on screen, to tell that the menu leaves nothing behind */
static ULONG sumShown(void) {
	blitWait();
	const ULONG *pData = (const ULONG *)layerGetShown()->Planes[0];
	ULONG ulSum = 0;
	for(UWORD i = 0; i < LAYER_BYTES / 4; ++i) {
		ulSum = (ulSum << 1 | ulSum >> 31) ^ pData[i];
	}
	return ulSum;
}

static void snap(const char *szName) {
	autopilotSnapFile(szName, s_ubCause);
}

/*
 * The controls in the pause, by its cause. The early one, begun by Escape: 60 s
 * long, down and up in the menu, Escape mashed, left by fire. The others are
 * left by P, fire and the second button.
 */
static UBYTE menu(UWORD t) {
	if(s_ubCause == CAUSE_EARLY) {
		/* Every 0.4 s for 8 s, from the press which paused: must not leave */
		if(t < 400) {
			return !(t % 20) && t ? PAUSE_ESCAPE : 0;
		}
		if(t == 420) {
			snap("pause_first");
		}
		if(t == 480) {
			snap("pause_again");
		}
		if(t >= 500 && t < 510) {
			return PAUSE_DOWN;
		}
		if(t == 540) {
			snap("pause_quit_chosen");
		}
		if(t >= 600 && t < 610) {
			return PAUSE_UP;
		}
		if(t == 3040) {
			snap("pause_long");
		}
		return t >= 3100 ? PAUSE_FIRE : 0;
	}
	if(t == 40) {
		snap(s_ubCause == CAUSE_AMIKA ? "pause_amika" :
			s_ubCause == CAUSE_FIGHT ? "pause_fight" : "pause_gate");
	}
	if(t < 100) {
		return 0;
	}
	return s_ubCause == CAUSE_AMIKA ? PAUSE_P :
		s_ubCause == CAUSE_FIGHT ? PAUSE_FIRE : PAUSE_FIRE2;
}

UBYTE autopilotPauseInput(UBYTE isPaused, UBYTE isCrashing) {
	if(!autopilotPauseIsOn() || s_cMode != 'p') {
		return 0;
	}
	if(isPaused) {
		return menu((UWORD)(timerGet() - s_ulBegin));
	}
	/* Once during the explosion of a lost life: nothing is to happen */
	if(isCrashing) {
		s_ulCrashes += !s_isCrashBefore;
	}
	s_isCrashBefore = isCrashing;
	if(isCrashing && !s_isCrashAsked) {
		s_isCrashAsked = 1;
		note("escape in an explosion");
		return PAUSE_ESCAPE;
	}
	if(isCrashing) {
		return 0;
	}
	int8_t bCheckpoint = gatesCheckpoint();
	if(bCheckpoint != s_bCheckpoint) {
		s_uwGate = bCheckpoint >= 0 ? 20 : 0;
		s_bCheckpoint = bCheckpoint;
	}
	s_uwMessage = amikaGet() != AMIKA_NONE ? s_uwMessage + 1 : 0;
	s_uwFight = bossGetPhase() == BOSS_FIGHT ? s_uwFight + 1 : 0;
	tCause eCause;
	if(!s_pDone[CAUSE_EARLY] && s_ulFrame == 200) {
		eCause = CAUSE_EARLY;
	}
	else if(!s_pDone[CAUSE_AMIKA] && s_ulFrame > 300 && s_uwMessage == 30) {
		eCause = CAUSE_AMIKA;
	}
	else if(!s_pDone[CAUSE_FIGHT] && s_uwFight == 300) {
		eCause = CAUSE_FIGHT;
	}
	else if(!s_pDone[CAUSE_GATE] && s_uwGate && !--s_uwGate) {
		eCause = CAUSE_GATE;
	}
	else {
		return 0;
	}
	s_pDone[eCause] = 1;
	s_ubCause = eCause;
	return eCause == CAUSE_EARLY ? PAUSE_ESCAPE :
		eCause == CAUSE_AMIKA ? PAUSE_KEY :
		eCause == CAUSE_FIGHT ? PAUSE_P : PAUSE_FIRE2;
}

void autopilotPauseState(UBYTE isPaused, UBYTE wasPaused, const char *szState) {
	if(!autopilotPauseIsOn()) {
		return;
	}
	char szLine[260];
	if(isPaused && !wasPaused) {
		++s_ulPauses;
		s_ulBegin = timerGet();
		strcpy(s_szState, szState);
		s_ulShownBefore = sumShown();
		sprintf(szLine, "pause %lu (%s) at %s", s_ulPauses, s_pCauses[s_ubCause], szState);
		note(szLine);
	}
	else if(!isPaused && wasPaused) {
		sprintf(
			szLine, "  left after %lu vblanks: state %s, layer on screen %s",
			timerGet() - s_ulBegin, strcmp(szState, s_szState) ? "DIFFERENT" : "same",
			sumShown() == s_ulShownBefore ? "restored" : "CHANGED"
		);
		note(szLine);
	}
	else if(!isPaused && !(++s_ulFrame % STATE_PERIOD)) {
		sprintf(szLine, "f=%lu %s", s_ulFrame, szState);
		note(szLine);
	}
}

void autopilotPauseWrite(void) {
	if(!autopilotPauseIsOn()) {
		return;
	}
	tFile *pFile = diskFileOpen("pause.log", DISK_FILE_MODE_WRITE, 1);
	if(pFile) {
		char szLine[80];
		sprintf(
			szLine, "frames=%lu pauses=%lu explosions=%lu\n",
			s_ulFrame, s_ulPauses, s_ulCrashes
		);
		fileWriteStr(pFile, szLine);
		fileWriteStr(pFile, s_szLog);
		fileClose(pFile);
	}
}

#endif /* AUTOPILOT */

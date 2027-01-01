#ifdef AUTOPILOT
#include "autopilot_scores.h"
#include <string.h>
#include <ace/managers/system.h>
#include <ace/utils/custom.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#include "autopilot_boss.h"
#include "autopilot_lose.h"
#include "config.h"

#define FLY_FRAMES 900 /* of steering and shooting, then into the walls */
#define SNAP_HOLD 150  /* vblanks for the host to take the picture */
#define ENTRY_STEP 6   /* frames for each press or release */

static char s_cMode = '?';
static UWORD s_uwFrame, s_uwEntry, s_uwFly, s_uwOver;
static UBYTE s_ubGames;

UBYTE autopilotScoresIsOn(void) {
	if(s_cMode == '?') {
		s_cMode = 0;
		if(diskFileExists("scores.txt")) {
			tFile *pFile = diskFileOpen("scores.txt", DISK_FILE_MODE_READ, 0);
			if(pFile) {
				fileReadBytes(pFile, (UBYTE *)&s_cMode, 1);
				fileClose(pFile);
			}
		}
	}
	return s_cMode != 0;
}

/* The picture now shown, kept while the host takes it */
static void snap(const char *szName) {
	autopilotSnapFile(szName, s_ubGames);
	for(UBYTE i = 0; i < SNAP_HOLD; ++i) {
		while(g_pCustom->vposr & 1 || (g_pCustom->vhposr >> 8) != 0x80) continue;
		while((g_pCustom->vhposr >> 8) == 0x80) continue;
	}
}

UBYTE autopilotScoresTitle(tInput *pInput) {
	memset(pInput, 0, sizeof(*pInput));
	++s_uwFrame;
	UBYTE isAfterGame = s_cMode == 'v' || s_ubGames;
	if(!isAfterGame) {
		/* Fire held on arrival, released, then pressed */
		pInput->isFire = s_uwFrame <= 50 || s_uwFrame > 150;
		return 0;
	}
	/* The turns are 400 frames of picture and 300 of table */
	if(s_cMode == 'v') {
		if(s_uwFrame == 100) {
			snap("picture");
		}
		if(s_uwFrame == 500) {
			snap("titletable");
			return 1;
		}
		return 0;
	}
	if(s_uwFrame == 40) {
		snap("marked");
	}
	else if(s_uwFrame == 400) {
		snap("picture");
	}
	else if(s_uwFrame == 800) {
		snap("titletable");
		return 1;
	}
	return 0;
}

tAutopilotAction autopilotScoresFly(const tAutopilotView *pView, tInput *pInput) {
	memset(pInput, 0, sizeof(*pInput));
	if(++s_uwFly >= FLY_FRAMES) {
		pInput->isLeft = 1;
		return AUTOPILOT_NONE;
	}
	WORD wFuture = pView->wX + MODULE_SIZE / 2 + (pView->lSideSpeed >> 6);
	WORD wTarget = autopilotTunnelTarget(pView);
	pInput->isLeft = wFuture > wTarget + 3;
	pInput->isRight = wFuture < wTarget - 3;
	pInput->isUp = 1;
	pInput->isFire = 1;
	return AUTOPILOT_NONE;
}

UBYTE autopilotScoresGameOver(tInput *pInput) {
	memset(pInput, 0, sizeof(*pInput));
	pInput->isFire = ++s_uwOver > 100;
	return 0;
}

void autopilotScoresEntry(tInput *pInput) {
	/*
	 * Each letter is a press: up twice (C), next, down three times, next, back,
	 * down once more, next, up once, next
	 */
	static const char s_szScript[] = "UUNDDDNBDNUN";
	UBYTE isFire = 0;
	if(!autopilotScoresIsOn()) {
		/* Three presses confirm the initials offered */
		isFire = (++s_uwEntry / ENTRY_STEP) & 1;
		memset(pInput, 0, sizeof(*pInput));
		pInput->isFire = isFire;
		return;
	}
	s_uwFrame = 0;
	memset(pInput, 0, sizeof(*pInput));
	if(++s_uwEntry == 30) {
		s_ubGames = 1;
		snap("entry");
	}
	if(s_uwEntry < 40 || (s_uwEntry - 40) % (2 * ENTRY_STEP) >= ENTRY_STEP) {
		return;
	}
	UWORD uwStep = (s_uwEntry - 40) / (2 * ENTRY_STEP);
	if(uwStep >= sizeof(s_szScript) - 1) {
		return;
	}
	switch(s_szScript[uwStep]) {
		case 'U': pInput->isUp = 1; break;
		case 'D': pInput->isDown = 1; break;
		case 'N': pInput->isFire = 1; break;
		default: pInput->isLeft = 1;
	}
	/* The last press finishes: taken while the letters are still there */
	if(uwStep == sizeof(s_szScript) - 2 && (s_uwEntry - 40) % (2 * ENTRY_STEP) == 0) {
		pInput->isFire = 0;
		snap("letters");
	}
}

#endif /* AUTOPILOT */

/*
 * Effects use two voices only, one on each side: channel 3 left and channel 2
 * right. Channels 0 (left) and 1 (right) belong to the music; the title song
 * alone also has notes on 2 and 3, which an effect there interrupts.
 *
 * A sound takes a free voice if there is one, else the less important one,
 * provided it is at least as important as what plays there; otherwise it is
 * dropped. SIDE sounds prefer the voice of their side of the screen. BOTH
 * sounds play in the middle: on every voice they may take. So shots, the least
 * important, never cut off anything else, and go on in one voice while the
 * other is taken.
 */
#include "sfx.h"
#include "data.h"
#include <ace/managers/ptplayer.h>
#include <ace/managers/system.h>
#include <ace/managers/timer.h>
#include <ace/utils/custom.h>
#include <hardware/dmabits.h>
#ifdef AUTOPILOT
#include <stdio.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#endif

#define VOICES 2
#define LEFT 0
#define RIGHT 1
#define SCREEN_MIDDLE 160

typedef enum tPlace {
	SIDE,
	BOTH
} tPlace;

typedef struct tSound {
	const char *szPath;
	UBYTE ubVolume;   /* 0..64 */
	UBYTE ubPriority; /* from 1, the higher the more important */
	tPlace ePlace;
} tSound;

/* In the order of tSfxId */
static const tSound s_pSounds[SFX_COUNT] = {
	{"data/sfx/shot1.sfx", 14, 1, BOTH},
	{"data/sfx/shot2.sfx", 18, 1, BOTH},
	{"data/sfx/shot3.sfx", 20, 1, BOTH},
	{"data/sfx/hit.sfx", 20, 2, SIDE},
	{"data/sfx/boom1.sfx", 44, 5, SIDE},
	{"data/sfx/boom2.sfx", 44, 5, SIDE},
	{"data/sfx/mech_boom.sfx", 64, 9, BOTH},
	{"data/sfx/cell.sfx", 28, 3, SIDE},
	{"data/sfx/capsule.sfx", 40, 6, SIDE},
	{"data/sfx/bonus.sfx", 48, 8, SIDE},
	{"data/sfx/charge.sfx", 40, 7, SIDE},
	{"data/sfx/dark_shot.sfx", 42, 5, SIDE},
	{"data/sfx/low_energy.sfx", 20, 4, BOTH},
	{"data/sfx/start.sfx", 40, 10, BOTH},
	{"data/sfx/game_over.sfx", 48, 10, BOTH},
	{"data/sfx/boss_warning.sfx", 48, 10, BOTH},
	{"data/sfx/bounce.sfx", 30, 2, SIDE},
	{"data/sfx/core_hit.sfx", 34, 3, SIDE},
	{"data/sfx/flame.sfx", 48, 6, SIDE},
	{"data/sfx/boss_boom.sfx", 64, 10, BOTH},
	{"data/sfx/checkpoint.sfx", 44, 9, BOTH},
};

static const UBYTE s_pChannels[VOICES] = {3, 2};

typedef struct tVoice {
	ULONG ulEnd;      /* vertical blank at which its sound is over */
	UBYTE ubPriority;
} tVoice;

static tPtplayerSfx *s_pSamples[SFX_COUNT];
static UBYTE s_pLengths[SFX_COUNT]; /* in frames */
static tVoice s_pVoices[VOICES];
/* The audio filter (and power LED) as the system had it */
static UBYTE s_ubFilter;

#ifdef AUTOPILOT
/* What was played when, for the test of the recorded sound */
#define LOG_ENTRIES 6000
#define LOG_STOP 0xFF

typedef struct tLogEntry {
	ULONG ulVblank;
	UBYTE ubSfx;
	UWORD uwValue; /* mask of the voices, 0 if dropped, or the song's position */
} tLogEntry;

static tLogEntry s_pLog[LOG_ENTRIES];
static UWORD s_uwLogged;

static void logEvent(UBYTE ubSfx, UWORD uwValue) {
	if(s_uwLogged < LOG_ENTRIES) {
		s_pLog[s_uwLogged++] = (tLogEntry){timerGet(), ubSfx, uwValue};
	}
}

/* The audio filter as the system had it, while playing and after */
static UBYTE s_pFilter[2], s_ubFilterLogged;

static void logFilter(void) {
	s_pFilter[s_ubFilterLogged++ & 1] = g_pCia[CIA_A]->pra & BV(1);
}

void sfxLog(UBYTE ubEvent, UWORD uwValue) {
	logEvent(ubEvent, uwValue);
}

static void logWriteFile(void) {
	tFile *pFile = diskFileOpen("sfx.log", DISK_FILE_MODE_WRITE, 1);
	if(!pFile) {
		return;
	}
	char szLine[40];
	sprintf(
		szLine, "# filter %u %u %u\n", (UWORD)s_ubFilter,
		(UWORD)s_pFilter[0], (UWORD)s_pFilter[1]
	);
	fileWriteStr(pFile, szLine);
	for(UWORD i = 0; i < s_uwLogged; ++i) {
		sprintf(
			szLine, "%lu %u %u\n", s_pLog[i].ulVblank,
			(UWORD)s_pLog[i].ubSfx, s_pLog[i].uwValue
		);
		fileWriteStr(pFile, szLine);
	}
	fileClose(pFile);
}
#endif

void sfxCreate(void) {
	for(UBYTE i = 0; i < SFX_COUNT; ++i) {
		s_pSamples[i] = ptplayerSfxCreateFromFd(dataOpen(s_pSounds[i].szPath), 0);
		if(s_pSamples[i]) {
			s_pLengths[i] = ptplayerSfxLengthInFrames(s_pSamples[i]);
		}
	}
}

void sfxStart(void) {
	s_ubFilter = g_pCia[CIA_A]->pra & BV(1);
	ptplayerCreate(1);
}

void sfxEnd(void) {
#ifdef AUTOPILOT
	logFilter();
#endif
	ptplayerDestroy();
	for(UBYTE i = 0; i < 4; ++i) {
		g_pCustom->aud[i].ac_vol = 0;
	}
	/* ptplayer leaves its two timers running */
	systemSetCiaCr(CIA_B, 0, 0);
	systemSetCiaCr(CIA_B, 1, 0);
	/* A start of a note may have been pending when ptplayer stopped them */
	systemSetDmaMask(DMAF_AUDIO, 0);
	g_pCia[CIA_A]->pra = (g_pCia[CIA_A]->pra & ~BV(1)) | s_ubFilter;
#ifdef AUTOPILOT
	logFilter();
#endif
}

void sfxDestroy(void) {
#ifdef AUTOPILOT
	logWriteFile();
#endif
	for(UBYTE i = 0; i < SFX_COUNT; ++i) {
		if(s_pSamples[i]) {
			ptplayerSfxDestroy(s_pSamples[i]);
		}
	}
}

void sfxProcess(void) {
	ptplayerProcess();
}

/* What plays on the voice now, 0 if nothing */
static UBYTE getPriority(const tVoice *pVoice) {
	return (LONG)(timerGet() - pVoice->ulEnd) < 0 ? pVoice->ubPriority : 0;
}

static void playOnVoice(tSfxId eSfx, UBYTE ubVoice) {
	const tSound *pSound = &s_pSounds[eSfx];
	s_pVoices[ubVoice].ubPriority = pSound->ubPriority;
	s_pVoices[ubVoice].ulEnd = timerGet() + s_pLengths[eSfx];
	/*
	 * The priorities are kept here: ptplayer gets the same one for all, so that
	 * it always replaces what it plays
	 */
	ptplayerSfxPlay(s_pSamples[eSfx], s_pChannels[ubVoice], pSound->ubVolume, 1);
}

void sfxPlay(tSfxId eSfx, WORD wX) {
	const tSound *pSound = &s_pSounds[eSfx];
	UBYTE ubPlayed = 0;
	if(!s_pSamples[eSfx]) {
		return;
	}
	if(pSound->ePlace == BOTH) {
		for(UBYTE i = 0; i < VOICES; ++i) {
			if(getPriority(&s_pVoices[i]) <= pSound->ubPriority) {
				playOnVoice(eSfx, i);
				ubPlayed |= BV(i);
			}
		}
	}
	else {
		UBYTE ubVoice = wX < SCREEN_MIDDLE ? LEFT : RIGHT;
		if(getPriority(&s_pVoices[ubVoice ^ 1]) < getPriority(&s_pVoices[ubVoice])) {
			ubVoice ^= 1;
		}
		if(getPriority(&s_pVoices[ubVoice]) <= pSound->ubPriority) {
			playOnVoice(eSfx, ubVoice);
			ubPlayed = BV(ubVoice);
		}
	}
#ifdef AUTOPILOT
	logEvent(eSfx, ubPlayed);
#else
	(void)ubPlayed;
#endif
}

void sfxStop(void) {
	for(UBYTE i = 0; i < VOICES; ++i) {
		ptplayerSfxStopOnChannel(s_pChannels[i]);
		s_pVoices[i].ubPriority = 0;
	}
#ifdef AUTOPILOT
	logEvent(LOG_STOP, 0);
#endif
}

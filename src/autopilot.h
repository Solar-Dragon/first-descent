/*
 * Unattended test driver, compiled only with -DAUTOPILOT=ON. It flies through
 * the title, goes back to it a few times with Escape (once in the middle of a
 * crash), loses three games (by walls, by drones, by energy) with Game Over
 * after each, then flies through the tunnel with endless lives, shoots and
 * dodges the enemies, picks up capsules, provokes crashes, forces the worst
 * case, records timing and quits by itself from the title. On the way it
 * presses the music key a few times. Results go to autopilot.log next to the
 * executable.
 *
 * A file "seed.txt" fixes the maps, see autopilotSeed().
 *
 * With a file "boss.txt" there instead: the boss scenario, autopilot_boss.h,
 * with "gate.txt": the gate scenario, autopilot_gate.h.
 */
#ifndef AUTOPILOT_H
#define AUTOPILOT_H

#ifdef AUTOPILOT

#include <ace/managers/viewport/tilebuffer.h>
#include "input.h"

typedef struct tAutopilotView {
	const tTileBufferManager *pBuffer;
	WORD wX;          /* module x */
	LONG lSideSpeed;  /* 8.8 */
	UWORD uwMapY;     /* module top in map pixels */
	UWORD uwTravelled; /* pixels flown in the sector */
	UBYTE isFlying;
	UBYTE isCrashing;
	UBYTE ubShotPairs; /* pairs alive, for the log */
	/* The state of the game, for the log */
	UWORD uwSector;
	ULONG ulReached, ulScore;
	UWORD uwEnergy;
	UBYTE ubLives, ubLevel;
} tAutopilotView;

typedef enum tAutopilotAction {
	AUTOPILOT_NONE,
	AUTOPILOT_DRAIN_ENERGY,
	AUTOPILOT_SKIP_TO_SECTOR_END,
	AUTOPILOT_JUMP_TO_DENSE, /* where the waves are densest */
	AUTOPILOT_NEAR_LOOP,     /* in the cavern, just before it loops */
	AUTOPILOT_SNAP,          /* hold the picture to be photographed */
	AUTOPILOT_JUMP,          /* before a gate, see autopilot_gate.h */
	AUTOPILOT_ESCAPE /* back to the title */
} tAutopilotAction;

tAutopilotAction autopilotProcess(const tAutopilotView *pView, tInput *pInput);

/*
 * Input of one title frame: fire is held on arrival, which must not start the
 * game, then released and pressed. Returns whether to quit.
 */
UBYTE autopilotTitle(tInput *pInput);
/* Logs the free chip memory and the cache state */
void autopilotOnTitle(void);
/* Whether to press the music key now; once a frame */
UBYTE autopilotIsMusicKey(void);
/* uwFrames: from fire to the game's view */
void autopilotOnStart(UWORD uwFrames);

/*
 * Input of one Game Over frame: after the first game fire is held on arrival,
 * after the second pressed too early and Escape later. Returns whether to go to
 * the title.
 */
UBYTE autopilotGameOver(tInput *pInput);
void autopilotOnGameOver(ULONG ulScore, UBYTE isRecord);
/*
 * The events which score, counted on their own and checked against the score:
 * call after the hits of a frame, and with the points of the distance.
 */
void autopilotOnHits(void);
void autopilotOnDistance(UWORD uwPoints);
/*
 * The look of a sector for the test: with a file "look.txt" next to the
 * executable, as many looks further on as its digit says. Nothing else changes,
 * so runs of different looks can be compared.
 */
UBYTE autopilotLook(UBYTE ubLook, UBYTE ubCount);

/* Crashes of the long flight cost no life */
UBYTE autopilotIsEndless(void);

/* Pixels flown where the jump to the densest waves leads */
#define AUTOPILOT_DENSE_DISTANCE 11000

/*
 * The seed of the next game: ulSeed as drawn, or with a file "seed.txt" next to
 * the executable one of a chain starting at its number, so that a run can be
 * repeated exactly.
 */
ULONG autopilotSeed(ULONG ulSeed);

/* Forced worst case: all drones and shots at once, no crashes */
UBYTE autopilotIsStress(void);

/*
 * Frame timing: call once per frame, after the frame's work is done, with the
 * vertical blank counter read at its start.
 */
void autopilotFrameDone(UWORD uwWorkLines, ULONG ulStartVblank, UBYTE isMeasured);

/*
 * The screens of the story: on the first, fire is held on arrival, then released
 * and pressed; the second goes by its time; the third takes a key; screen 4 is
 * like the first. Each is photographed. Returns the controls, as pause.h.
 */
UBYTE autopilotStory(UBYTE ubScreen, UWORD uwFrames);
/* A screen is shown; uwVblanks: what it took to draw it */
void autopilotOnStory(UBYTE ubScreen, UWORD uwVblanks);
void autopilotOnStoryEnd(UBYTE ubScreen, UWORD uwFrames, UBYTE ubInput);
/* Once a frame of the flight: photographs it a while after screen 4 */
UBYTE autopilotStorySnap(void);

void autopilotOnCrash(
	const char *szReason, UWORD uwDistance, UBYTE ubLives, UBYTE ubLevel
);
/* A capsule picked up, with the shot level it leads to */
void autopilotOnCapsule(UBYTE ubLevel);
void autopilotOnRestart(UWORD uwFrames);
void autopilotOnCells(UBYTE ubCount);
/* A cell hit by a shot, destroyed by that one it scores */
void autopilotOnCellHit(UBYTE isDestroyed);
/* A gate destroyed, it scores */
void autopilotOnGate(void);
void autopilotOnTurret(void);
void autopilotOnSector(ULONG ulSeed, UWORD uwFrames);
void autopilotWriteLog(void);

/* The boss fight, see autopilot_boss.h */
void autopilotOnBossHit(UBYTE isDamage);
void autopilotOnBossDefeated(void);
void autopilotOnPickup(UBYTE ubCount);
void autopilotOnLoop(void);
UBYTE autopilotBossIsStress(void);
const char *autopilotBossSnapName(void);

#endif /* AUTOPILOT */
#endif

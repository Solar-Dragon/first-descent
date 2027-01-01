#include "game.h"
#include <ace/managers/memory.h>
#include <ace/managers/blit.h>
#include <ace/managers/copper.h>
#include <ace/managers/game.h>
#include <ace/managers/joy.h>
#include <ace/managers/key.h>
#include <ace/managers/system.h>
#include <ace/managers/timer.h>
#include <ace/managers/viewport/tilebuffer.h>
#include <ace/utils/custom.h>
#include <ace/utils/extview.h>
#include <ace/utils/palette.h>
#include <exec/execbase.h>
#include <proto/exec.h>
#include <string.h>
#include "amika.h"
#include "amikagfx.h"
#include "arena.h"
#include "autopilot.h"
#ifdef AUTOPILOT
#include "autopilot_amika.h"
#include "autopilot_boss.h"
#include "autopilot_gate.h"
#include "autopilot_pause.h"
#include "autopilot_scores.h"
#include "autopilot_turret.h"
#endif
#include "boss.h"
#include "bossgfx.h"
#include "capsule.h"
#include "config.h"
#include "data.h"
#include "display.h"
#include "effects.h"
#include "enemy.h"
#include "enemygfx.h"
#include "gameover.h"
#include "gate.h"
#include "hiscore.h"
#include "hud.h"
#include "input.h"
#include "layer.h"
#include "mapdirty.h"
#include "module.h"
#include "music.h"
#include "pause.h"
#include "pausegfx.h"
#include "pickup.h"
#include "picture.h"
#include "score.h"
#include "sfx.h"
#include "shot.h"
#include "shotgfx.h"
#include "steer.h"
#include "story.h"
#include "storygfx.h"
#include "turret.h"
#include "wave.h"
#include "world.h"
#include "worlddef.h"
#ifdef AUTOPILOT
#include <stdio.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#endif

/* Chip memory for what the copper lists of the views take, about 1 KB */
#ifdef AUTOPILOT
/* The test build takes 16 KB more at the first title */
#define COPPER_ROOM (4096 + 16384)
#else
#define COPPER_ROOM 4096
#endif
/* Free chip memory with which there is certainly room for it */
#define COPPER_ROOM_IF_FREE (200 * 1024UL)
#define PAL_LINES 313 /* a frame */
#define GLOW_PHASES 8
#define GLOW_PHASE_FRAMES 8

#define MAP_HEIGHT_PX ((ULONG)MAP_ROWS * TUNNEL_TILE_SIZE)
#define CAMERA_START_Y (MAP_HEIGHT_PX - PLAY_HEIGHT)
#define START_X (160 - MODULE_SIZE / 2)
/* Game Over takes a new press of fire only after this long */
#define OVER_WAIT_FRAMES 50
/* A faint tint of the tunnel floor when a capsule is picked up */
#define PICKUP_FLASH_FRAMES 6
/* The floor flashes white as the boss blows up */
#define BLAST_FLASH_FRAMES 10
/* The start corridor, in which the module has to be on the way out of the cavern */
#define EXIT_X_MIN (5 * TUNNEL_TILE_SIZE - HIT_LEFT)
#define EXIT_X_MAX (15 * TUNNEL_TILE_SIZE - 1 - HIT_RIGHT)

typedef enum tFlightState {
	STATE_TITLE,
	STATE_FLY,
	STATE_CRASH,
	STATE_OVER,
	STATE_ENTRY, /* the initials of a new result in the table */
	STATE_STORY  /* a screen of the story, from the title or the flight */
} tFlightState;

/* Which part of a sector is being flown */
typedef enum tStage {
	STAGE_TUNNEL,
	STAGE_ARENA, /* the cavern: slowing down, then the fight */
	STAGE_EXIT   /* the boss is gone, the cavern closes */
} tStage;

static ULONG s_pGlowRamps[GLOW_PHASES][GLOW_STEPS];
static ULONG s_pDroneColors[16]; /* and the HUD's */
static ULONG s_pSpriteColors[16];

static const tPictureDef s_sTitleDef = {
	.szBitmap = "data/title.bm", .szPalette = "data/title.plt",
	.szBlink = "data/title_fire.bm",
	.uwBlinkX = 112, .uwBlinkY = 228, .uwBlinkWidth = 80, .uwBlinkHeight = 9
};
static tPicture *s_pTitle;
/* The screens of the story, see story.h */
static tStory s_sStory;
static UBYTE s_isIntroShown;
static UBYTE s_isBossStoryShown, s_isBossStoryDue; /* of the game */
/* Escape has ended a screen: its repeats must not reach the flight */
static UBYTE s_isStoryEscape;
static ULONG s_ulStoryEscape;
/* Fire held while the title or Game Over appears must not start the game */
static UBYTE s_isFireReleased;
static UWORD s_uwOverFrames;

static tView *s_pView;
static tVPort *s_pHudVPort;
static tVPort *s_pPlayVPort;
static tTileBufferManager *s_pTiles;
/* The pictures and colours of every world's looks, all loaded at the start */
static tBitMap *s_pTilesets[WORLD_MAX][LOOK_MAX];
static ULONG s_pTunnelColors[WORLD_MAX][LOOK_MAX][PLAYFIELD_COLORS];
/*
 * Those of the sector: the world, its place in g_pWorlds, its look and the boss
 * at the sector's end
 */
static const tWorldDef *s_pWorld;
static UBYTE s_ubWorld;
static const tLookDef *s_pLook;
static const tBossDef *s_pBoss;

static tFlightState s_eState;
static ULONG s_ulSeed;
static UWORD s_uwSector; /* sectors flown in this run */
static tWavePlan s_sPlan;
static ULONG s_ulCameraY; /* 24.8 */
static LONG s_lX;         /* module x, 24.8 */
static LONG s_lSideSpeed;
static UWORD s_uwSpeed;
static UWORD s_uwEnergy;
static UBYTE s_ubLives;     /* including the one flying */
static UBYTE s_ubLevel;     /* of the shots, from 0 */
static UBYTE s_ubPickupFlash;
static UBYTE s_ubAlarmWait;  /* frames to the next low energy alarm */
static UBYTE s_ubEnemyShots; /* those flying, one bit each */
static UBYTE s_ubBoom;       /* the two drone explosions take turns */
static tStage s_eStage;
static UWORD s_uwExitRow;    /* the camera's row at which the next sector starts */
static UBYTE s_ubBlastFlash;
/*
 * Furthest point of this game, in pixels of tunnel. A crash leads back to the
 * start of the sector, flying the same stretch again adds no distance points.
 */
static ULONG s_ulReached;
static UWORD s_uwCrashFrame;
static UWORD s_uwFrame;
static UWORD s_uwStartLine; /* of the frame's work */
static UBYTE s_ubSkipMeasure;
static UBYTE s_isUnblankPending;
static tPause s_sPause;
static tQuitPrompt s_sQuitPrompt;
/* The last Escape before and on the screen of the initials */
static uint32_t s_ulEscape;
#ifdef AUTOPILOT
static ULONG s_ulCrashStart;
static tInput s_sAutoInput;
static tAutopilotAction s_eAutoAction;
#endif

/*
 * One 24-bit colour. Leaves BPLCON3 pointing at its bank: set it to
 * DISPLAY_BPLCON3 after the last write.
 */
static void setColor(UBYTE ubIndex, ULONG ulRgb) {
	UWORD uwBank = ((ubIndex >> 5) << 13) | DISPLAY_BPLCON3;
	g_pCustom->bplcon3 = uwBank;
	g_pCustom->color[ubIndex & 31] = (
		((ulRgb >> 12) & 0xF00) | ((ulRgb >> 8) & 0x0F0) | ((ulRgb >> 4) & 0x00F)
	);
	g_pCustom->bplcon3 = uwBank | BV(9); /* low nibbles */
	g_pCustom->color[ubIndex & 31] = (
		((ulRgb >> 8) & 0xF00) | ((ulRgb >> 4) & 0x0F0) | (ulRgb & 0x00F)
	);
}

static const ULONG *getPalette(void) {
	return (const ULONG *)s_pHudVPort->pPalette;
}

/*
 * With the first picture of the mech short of energy its colours turn to red,
 * the ones which the shots, ours and the enemies', do not use
 */
static const struct {
	UBYTE ubColor; /* of data/module.plt */
	ULONG ulRgb;
} s_pAlarmColors[] = {
	{1, 0x440000}, {2, 0x991111}, {3, 0xDD3322}, {4, 0xFF8866}, {7, 0x771100},
	{8, 0xFF3311}, {11, 0xBB2200}, {12, 0x991100}, {13, 0xFF8822}
};
static UBYTE s_isAlarm, s_isAlarmShown; /* wanted and in the colour registers */

/* What updatePalette() last wrote, to write only changes */
static const ULONG *s_pShownGlow;
static ULONG s_ulShownFloor;

static void setDisplayBlank(UBYTE isBlank) {
	s_pShownGlow = 0;
	s_ulShownFloor = 0xFFFFFFFF;
	s_isAlarmShown = 0;
	/* Colour registers only: the palette is global and loaded once */
	for(UBYTE i = 0; i < PLAYFIELD_COLORS; ++i) {
		setColor(i, isBlank ? 0 : getPalette()[i]);
		setColor(DISPLAY_DRONE_COLOR_BASE + i, isBlank ? 0 : s_pDroneColors[i]);
	}
	for(UBYTE i = 0; i < 16; ++i) {
		setColor(SPRITE_COLOR_BASE + i, isBlank ? 0 : s_pSpriteColors[i]);
	}
	g_pCustom->bplcon3 = DISPLAY_BPLCON3;
}

static ULONG mixColor(ULONG ulFrom, ULONG ulTo, UBYTE ubStep, UBYTE ubSteps) {
	ULONG ulColor = 0;
	for(UBYTE ubShift = 0; ubShift < 24; ubShift += 8) {
		LONG lFrom = (ulFrom >> ubShift) & 0xFF;
		LONG lTo = (ulTo >> ubShift) & 0xFF;
		ulColor |= (ULONG)(lFrom + (lTo - lFrom) * ubStep / ubSteps) << ubShift;
	}
	return ulColor;
}

/*
 * The ramps of all pulse steps, from the dim colours to the bright ones and
 * back. The five colours of a ramp: the three keys and those half way.
 */
static void initGlowRamps(void) {
	const UBYTE ubHalf = GLOW_PHASES / 2;
	for(UBYTE ubPhase = 0; ubPhase < GLOW_PHASES; ++ubPhase) {
		UBYTE ubBright = ubPhase <= ubHalf ? ubPhase : GLOW_PHASES - ubPhase;
		/* Step 0 is never drawn */
		ULONG *pRamp = &s_pGlowRamps[ubPhase][1];
		for(UBYTE i = 0; i < GLOW_KEYS; ++i) {
			pRamp[2 * i] = mixColor(
				s_pLook->pGlow[0][i], s_pLook->pGlow[1][i], ubBright, ubHalf
			);
		}
		for(UBYTE i = 0; i < GLOW_KEYS - 1; ++i) {
			pRamp[2 * i + 1] = mixColor(pRamp[2 * i], pRamp[2 * i + 2], 1, 2);
		}
	}
}

static void loadTilesets(void) {
	for(UBYTE i = 0; i < g_ubWorldCount; ++i) {
		for(UBYTE j = 0; j < g_pWorlds[i]->ubLookCount; ++j) {
			s_pTilesets[i][j] = bitmapCreateFromFd(
				dataOpen(g_pWorlds[i]->pLooks[j].szTiles), 0
			);
		}
	}
}

static void loadTunnelColors(void) {
	for(UBYTE i = 0; i < g_ubWorldCount; ++i) {
		for(UBYTE j = 0; j < g_pWorlds[i]->ubLookCount; ++j) {
			paletteLoadFromFd(
				dataOpen(g_pWorlds[i]->pLooks[j].szPalette),
				(UWORD *)s_pTunnelColors[i][j], PLAYFIELD_COLORS
			);
		}
	}
}

/*
 * Takes over a world and the pictures and colours of one of its looks; call
 * while the game's view is not shown or black.
 */
static void selectLook(UBYTE ubWorld, UBYTE ubLook) {
	s_ubWorld = ubWorld;
	s_pWorld = g_pWorlds[ubWorld];
	s_pLook = &s_pWorld->pLooks[ubLook];
	memcpy(
		s_pHudVPort->pPalette, s_pTunnelColors[ubWorld][ubLook],
		sizeof(s_pTunnelColors[0][0])
	);
	initGlowRamps();
	/* ACE has no call to change the tile set: its table of the tiles is redone */
	tBitMap *pTileset = s_pTilesets[ubWorld][ubLook];
	s_pTiles->pTileSet = pTileset;
	for(UWORD i = 0; i < PICTURE_ALL; ++i) {
		s_pTiles->pTileSetOffsets[i] =
			pTileset->Planes[0] + (ULONG)pTileset->BytesPerRow * (i * TUNNEL_TILE_SIZE);
	}
}

#ifdef AUTOPILOT
/* The furthest point in tiles, for the log */
static UWORD getDistance(void) {
	return (UWORD)(s_ulReached >> 4);
}
#endif

static WORD getModuleX(void) {
	return (WORD)(s_lX >> 8);
}

static UWORD getCameraY(void) {
	return (UWORD)(s_ulCameraY >> 8);
}

/* Pixels of tunnel flown in this game, over all its sectors */
static ULONG getFlown(void) {
	return (ULONG)s_uwSector * CAMERA_START_Y + CAMERA_START_Y - getCameraY();
}

/* Draws the whole playfield at the current camera position. Takes a while. */
static void redrawAll(void) {
	cameraReset(
		s_pTiles->pCamera, 0, getCameraY(),
		TUNNEL_COLS * TUNNEL_TILE_SIZE, MAP_HEIGHT_PX, 1
	);
	/*
	 * ACE switches the CPU caches off for the redraw and fails to switch them on
	 * again: the game would run without its instruction cache from here on.
	 */
	ULONG ulCacheBits = CacheControl(0, 0);
	tileBufferRedrawAll(s_pTiles);
	CacheControl(ulCacheBits, ~0uL);
	mapDirtyDrawn();
	displayFixScroll(s_pTiles->pScroll);
	s_ubSkipMeasure = 4;
}

static void resetBoss(void) {
	bossReset();
	pickupReset();
	enemyGfxSetBossShots(0, 0, 0, 0);
	bossGfxReset();
	s_ubBlastFlash = 0;
}

static void startBoss(UBYTE isRetry) {
	bossStart(s_pBoss, s_uwSector, isRetry, bossGfxGetBottom());
	UWORD uwShotY;
	const tBitMap *pShots = bossGfxGetShotSheet(&uwShotY);
	enemyGfxSetBossShots(
		pShots, uwShotY, s_pBoss->sGfx.uwShotLight, s_pBoss->sGfx.uwShotDark
	);
}

static void resetFlight(void) {
	s_ulCameraY = (ULONG)CAMERA_START_Y << 8;
	s_lX = (LONG)START_X << 8;
	s_lSideSpeed = 0;
	s_uwSpeed = SPEED_CRUISE;
	s_uwEnergy = ENERGY_MAX;
	s_ubPickupFlash = 0;
	s_ubAlarmWait = 0;
	s_ubEnemyShots = 0;
	s_eStage = STAGE_TUNNEL;
	shotsReset();
	enemiesReset(&s_sPlan, worldGetRock());
	effectsReset();
}

static void generateSector(void) {
#ifdef AUTOPILOT
	/* The vertical blank counter only runs with interrupts on, which they are */
	ULONG ulStart = timerGet();
#endif
	UBYTE ubWorld = worldDefIndex(g_ubWorldCount, s_uwSector);
	UBYTE ubLook = worldDefLook(g_pWorlds[ubWorld], s_uwSector);
#ifdef AUTOPILOT
	ubLook = autopilotLook(ubLook, g_pWorlds[ubWorld]->ubLookCount);
#endif
	if(ubWorld != s_ubWorld || &g_pWorlds[ubWorld]->pLooks[ubLook] != s_pLook) {
		selectLook(ubWorld, ubLook);
	}
	s_pBoss = worldDefBoss(g_pWorlds, g_ubWorldCount, s_uwSector);
	bossGfxSelect(s_pBoss);
	worldGenerate(s_pTiles, s_ulSeed, &s_pWorld->sTunnel);
	gatesReset(worldGetRock(), s_uwSector, s_pTiles->pTileData, s_pWorld->pGateHp);
	turretsReset(
		worldGetRock(), s_ulSeed, s_uwSector, s_pTiles->pTileData,
		s_pWorld->pTurretCount, s_pWorld->pTurretHp
	);
	wavePlan(
		&s_sPlan, s_ulSeed, s_uwSector, worldGetRock(), MAP_ROWS, ARENA_APPROACH_ROW,
		&s_pWorld->sWaves
	);
#ifdef AUTOPILOT
	autopilotOnSector(s_ulSeed, (UWORD)(timerGet() - ulStart));
#endif
}

/*
 * A new sector takes a while to make, with the screen black. The bitplane fetch
 * of a picture nobody sees would slow the CPU down by more than a third.
 */
static void stopDisplayFetch(UBYTE isStopped) {
	systemSetDmaBit(DMAB_RASTER, !isStopped);
}

/*
 * After a crash in the tunnel: from just past the last destroyed gate, or from
 * the start of the sector. Closed gates are whole again, the energy cells from
 * there on are back, and no formation comes for a while.
 */
static void restartTunnel(void) {
	int8_t bGate = gatesCheckpoint();
	resetFlight();
	resetBoss();
	gatesRestore(s_pTiles->pTileData);
	turretsRestore(s_pTiles->pTileData);
	if(bGate < 0) {
		worldRestoreCells(s_pTiles, MAP_ROWS);
		return;
	}
	int32_t lCameraY;
	int16_t wX;
	gatesRestartPosition(bGate, &lCameraY, &wX);
	s_ulCameraY = (ULONG)lCameraY << 8;
	s_lX = (LONG)wX << 8;
	worldRestoreCells(s_pTiles, gatesGet(bGate)->uwRow);
	enemiesSkipTo(lCameraY - RESTART_CALM);
	turretsHoldUntil(lCameraY - RESTART_CALM);
}

/*
 * After a crash: the tunnel again from the last checkpoint, or, once the fight
 * has begun, the fight again with the boss as damaged as it is.
 */
static void restart(void) {
	setDisplayBlank(1);
	if(bossGetPhase() == BOSS_IDLE) {
		restartTunnel();
	}
	else {
		resetFlight();
		s_eStage = STAGE_ARENA;
		s_ulCameraY = (ULONG)ARENA_RESTART_ROW * TUNNEL_TILE_SIZE << 8;
		s_uwSpeed = SPEED_ARENA;
		pickupReset();
		bossGfxReset();
		startBoss(1);
	}
	redrawAll();
	s_isUnblankPending = 1;
}

static void nextSector(void) {
	setDisplayBlank(1);
	++s_ulSeed;
	++s_uwSector;
	stopDisplayFetch(1);
	UBYTE ubOldWorld = s_ubWorld;
	generateSector();
	stopDisplayFetch(0);
	if(s_ubWorld != ubOldWorld) {
		musicPlay(SONG_FLIGHT(s_ubWorld));
	}
	s_ulCameraY = (ULONG)CAMERA_START_Y << 8;
	s_lX = (LONG)START_X << 8;
	s_lSideSpeed = 0;
	s_eStage = STAGE_TUNNEL;
	shotsReset();
	enemiesReset(&s_sPlan, worldGetRock());
	effectsReset();
	resetBoss();
	/* The way through the cavern was no distance of its own */
	s_ulReached = MAX(s_ulReached, getFlown());
	redrawAll();
	s_isUnblankPending = 1;
}

static void crash(const char *szReason) {
	s_eState = STATE_CRASH;
	s_uwCrashFrame = 0;
	--s_ubLives;
	amikaDrop();
	sfxPlay(SFX_MECH_BOOM, getModuleX() + MODULE_SIZE / 2);
	effectsBigBoom(
		getModuleX() + MODULE_SIZE / 2, MODULE_SCREEN_Y + MODULE_SIZE / 2, BURST_MECH
	);
	s_ubLevel = levelAfterCrash(s_ubLevel);
#ifdef AUTOPILOT
	/* The long flight of the test is not to end */
	s_ubLives += autopilotIsEndless();
#endif
	/* The last one: the explosion and the Game Over sting are heard alone */
	if(!s_ubLives) {
		musicFadeOut();
	}
#ifdef AUTOPILOT
	s_ulCrashStart = timerGet();
	autopilotOnCrash(szReason, getDistance(), s_ubLives, s_ubLevel);
#else
	(void)szReason;
#endif
}

static void readInput(tInput *pInput) {
	keyProcess();
	joyProcess();
	pInput->isLeft = joyCheck(JOY1_LEFT) || keyCheck(KEY_LEFT);
	pInput->isRight = joyCheck(JOY1_RIGHT) || keyCheck(KEY_RIGHT);
	pInput->isUp = joyCheck(JOY1_UP) || keyCheck(KEY_UP);
	pInput->isDown = joyCheck(JOY1_DOWN) || keyCheck(KEY_DOWN);
	pInput->isFire = joyCheck(JOY1_FIRE) || keyCheck(KEY_SPACE);
	UBYTE isMusicKey = keyUse(KEY_M);
#ifdef AUTOPILOT
	isMusicKey |= autopilotIsMusicKey();
#endif
	if(isMusicKey) {
		musicToggle();
	}
}

static void showTitle(void) {
	s_sQuitPrompt.isShown = 0;
	hiscoreQuitPrompt(0);
	sfxStop();
	musicPlay(SONG_TITLE);
	s_eState = STATE_TITLE;
	s_isFireReleased = 0;
	s_isUnblankPending = 0;
	hiscoreTitleStart(0);
	/*
	 * That took a while: the sprites are switched off by pictureShow(), which in
	 * the middle of one would leave its line on the screen as a stripe
	 */
	vPortWaitForEnd(s_pPlayVPort);
	pictureShow(s_pTitle);
#ifdef AUTOPILOT
	autopilotOnTitle();
#endif
}

static void showGameOver(void) {
	s_eState = STATE_OVER;
	s_isFireReleased = 0;
	s_uwOverFrames = 0;
	s_isUnblankPending = 0;
	UBYTE isRecord = gameOverShow(scoreGet());
#ifdef AUTOPILOT
	autopilotOnGameOver(scoreGet(), isRecord);
#else
	(void)isRecord;
#endif
}

/* The title's song starts here and plays on through the table and the title */
static void startEntry(void) {
	s_eState = STATE_ENTRY;
	sfxStop();
	musicPlay(SONG_TITLE);
	hiscoreEntryStart(scoreGet(), s_uwSector + 1);
}

/*
 * The initials are in: the table is on the screen, the disk is written, then the
 * title goes on from the table. Fire has to be pressed anew, the keys held have
 * been forgotten.
 */
static void finishEntry(void) {
	hiscoreSave();
	s_eState = STATE_TITLE;
	s_isFireReleased = 0;
	hiscoreTitleStart(1);
	/* It also restores PRESS FIRE */
	pictureShow(s_pTitle);
#ifdef AUTOPILOT
	autopilotOnTitle();
#endif
}

static void entryLoop(void) {
	pictureProcess(s_pTitle);
	keyProcess();
	joyProcess();
	tInput sInput = {
		.isLeft = joyCheck(JOY1_LEFT) || keyCheck(KEY_LEFT),
		.isRight = joyCheck(JOY1_RIGHT) || keyCheck(KEY_RIGHT),
		.isUp = joyCheck(JOY1_UP) || keyCheck(KEY_UP),
		.isDown = joyCheck(JOY1_DOWN) || keyCheck(KEY_DOWN),
		.isFire = joyCheck(JOY1_FIRE) || keyCheck(KEY_SPACE)
	};
#ifdef AUTOPILOT
	autopilotScoresEntry(&sInput);
#endif
	/*
	 * Escape keeps the name as it is: the result is not to be lost. Not by the
	 * mashing which may have led here.
	 */
	UBYTE isFinish = keyUse(KEY_ESCAPE) && escapeCounts(&s_ulEscape, timerGet());
	if(hiscoreEntryProcess(&sInput, isFinish)) {
		finishEntry();
	}
}

/*
 * The controls which the pause takes: the menu's, Escape, and every key the
 * flight does not use, that is all but the arrows, the space bar, the music key
 * and the Shift, Ctrl, Alt and Amiga keys. It takes the presses of those keys.
 */
static UBYTE readPauseInput(const tInput *pInput) {
	UBYTE ubInput = (pInput->isUp ? PAUSE_UP : 0) |
		(pInput->isDown ? PAUSE_DOWN : 0) | (pInput->isFire ? PAUSE_FIRE : 0) |
		(joyCheck(JOY1_FIRE2) ? PAUSE_FIRE2 : 0);
	/* Four keys at a time: in nearly every frame nearly all have no press */
	const volatile ULONG *pWords = (const volatile ULONG *)g_sKeyManager.pStates;
	for(UBYTE ubWord = 0; ubWord < KEY_LSHIFT / 4; ++ubWord) {
		if(!pWords[ubWord]) {
			continue;
		}
		for(UBYTE ubKey = ubWord * 4; ubKey < ubWord * 4 + 4; ++ubKey) {
			if(
				ubKey != KEY_SPACE && ubKey != KEY_M && ubKey != KEY_UP &&
				ubKey != KEY_DOWN && ubKey != KEY_LEFT && ubKey != KEY_RIGHT &&
				keyUse(ubKey)
			) {
				ubInput |= ubKey == KEY_ESCAPE ? PAUSE_ESCAPE :
					ubKey == KEY_P ? PAUSE_P : PAUSE_KEY;
			}
		}
	}
	return ubInput;
}

#ifdef AUTOPILOT
/* What a pause must not change, for its test */
static void noteState(UBYTE wasPaused) {
	if(!autopilotPauseIsOn()) {
		return;
	}
	ULONG ulEnemies = 0, ulShots = 0;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = enemiesGet(i);
		if(pEnemy->ubState != ENEMY_FREE) {
			ulEnemies = ulEnemies * 31 + pEnemy->ubState + pEnemy->ubTimer * 7 +
				pEnemy->wX * 1009uL + pEnemy->lY;
		}
	}
	for(UBYTE i = 0; i < ENEMY_SHOTS; ++i) {
		const tEnemyShot *pShot = enemiesGetShot(i);
		if(pShot->isActive) {
			ulEnemies = ulEnemies * 31 + pShot->lX * 1009uL + pShot->lY;
		}
	}
	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		const tShotPair *pPair = shotsGetPair(i);
		for(UBYTE ubSide = 0; ubSide < SHOT_SIDES; ++ubSide) {
			if(pPair->pSides[ubSide].eState != SHOT_NONE) {
				ulShots = ulShots * 31 + pPair->wX * 1009uL + pPair->pSides[ubSide].lY;
			}
		}
	}
	char szState[200];
	sprintf(
		szState,
		"cam=%lu x=%ld vx=%ld v=%u e=%u s=%lu l=%u lv=%u sec=%u boss=%u/%u/%u/%u "
		"en=%08lx sh=%08lx am=%d frame=%u",
		s_ulCameraY, s_lX, s_lSideSpeed, s_uwSpeed, s_uwEnergy, scoreGet(),
		(UWORD)s_ubLives, (UWORD)s_ubLevel, s_uwSector, (UWORD)bossGetPhase(),
		(UWORD)bossGetState(), (UWORD)bossGetTimer(), (UWORD)bossGetHp(),
		ulEnemies, ulShots, (WORD)amikaGet(), s_uwFrame
	);
	autopilotPauseState(s_sPause.isPaused, wasPaused, szState);
}
#endif

/*
 * The pause: the frame's logic is not run at all, so the picture stands and
 * nothing in the game moves on. Called at the start of a frame, when what the
 * last one has prepared is on the screen.
 */
static void beginPause(void) {
	sfxStop();
	musicPause(1);
	pauseGfxShow(0);
	displaySetMenu(1);
	copProcessBlocks();
}

static void endPause(void) {
	pauseGfxHide();
	/* Published with the next frame */
	displaySetMenu(0);
	s_ubSkipMeasure = 4;
}

/*
 * Leaving a game from the pause: a result for the table goes there first, as from
 * Game Over. The press which left, fire or Escape, confirms nothing there: held
 * controls count only after a release, and Escape after a rest.
 */
static void quitFlight(void) {
	if(!hiscoreQualifies(scoreGet())) {
		showTitle();
		return;
	}
	if(s_sPause.isEscaped) {
		s_ulEscape = s_sPause.ulEscape;
	}
	/*
	 * The sprites off between two frames: in the middle of one they would leave a
	 * stripe behind
	 */
	vPortWaitForEnd(s_pPlayVPort);
	systemSetDmaBit(DMAB_SPRITE, 0);
	startEntry();
}

static void pauseLoop(void) {
	vPortWaitForEnd(s_pPlayVPort);
	tInput sInput;
	readInput(&sInput);
	UBYTE ubInput = readPauseInput(&sInput);
#ifdef AUTOPILOT
	ubInput = autopilotPauseInput(1, 0);
#endif
	switch(pauseUpdate(&s_sPause, ubInput, 1, timerGet())) {
		case PAUSE_SELECT:
			pauseGfxSelect(s_sPause.isQuitChosen);
			break;
		case PAUSE_RESUME:
			endPause();
			musicPause(0);
#ifdef AUTOPILOT
			noteState(1);
#endif
			break;
		case PAUSE_QUIT:
			endPause();
			quitFlight();
			break;
		default:
			break;
	}
}

/*
 * A new game. The title or Game Over stays on the screen while the tunnel is
 * being made; the sprites, the drones' layer and the HUD are prepared before the
 * game's view is shown, black for its first frame.
 */
static void startGame(void) {
#ifdef AUTOPILOT
	ULONG ulStart = timerGet();
	s_sAutoInput = (tInput){0};
	s_eAutoAction = AUTOPILOT_NONE;
#endif
	sfxStop();
	s_sQuitPrompt.isShown = 0;
	hiscoreQuitPrompt(0);
	/* The flight song goes on until the game is over, crashes and all */
	musicPlay(SONG_FLIGHT(worldDefIndex(g_ubWorldCount, 0)));
	sfxPlay(SFX_START, 0);
	/* The moment of the key press makes the seed unpredictable */
	s_ulSeed = (s_ulSeed * 1103515245uL + 12345 + timerGet()) & 0x7FFFFFFF;
#ifdef AUTOPILOT
	s_ulSeed = autopilotSeed(s_ulSeed);
	if(autopilotGateSeed()) {
		s_ulSeed = autopilotGateSeed();
	}
	if(autopilotTurretSeed()) {
		s_ulSeed = autopilotTurretSeed();
	}
#endif
	s_uwSector = 0;
#ifdef AUTOPILOT
	if(autopilotPauseSeed() && !autopilotGateSeed()) {
		s_ulSeed = autopilotPauseSeed();
	}
	/* A test of a later sector's boss need not fly there */
	s_uwSector = autopilotTurretIsOn() ? autopilotTurretSector() : autopilotBossSector();
#endif
	amikaNewGame(s_ulSeed);
	amikaSay(AMIKA_START);
	s_ubLives = LIVES;
	s_ubLevel = 0;
	s_ulReached = 0;
	scoreReset();
	s_isBossStoryShown = s_isBossStoryDue = 0;
	generateSector();
	resetFlight();
	resetBoss();
	redrawAll();
	s_eState = STATE_FLY;

	moduleSetFrame(MODULE_FRAME_IDLE, 1);
	moduleMove(getModuleX(), HUD_HEIGHT + MODULE_SCREEN_Y);
	shotGfxShow(getCameraY(), 0);
	enemyGfxShowShots();
	bossGfxBegin();
	enemyGfxDraw(getCameraY(), 0);
	bossGfxEnd();
	layerShow();
	hudUpdate(s_uwEnergy, scoreGet(), s_ubLives, s_ubLevel);

	viewLoad(s_pView);
	/* viewLoad() has loaded the colours of playfield 1 */
	setDisplayBlank(1);
	systemSetDmaBit(DMAB_SPRITE, 1);
	s_isUnblankPending = 1;
	pauseReset(&s_sPause);
	/* A key pressed before the game is no pause */
	tInput sNone = {0};
	readPauseInput(&sNone);
#ifdef AUTOPILOT
	autopilotOnStart((UWORD)(timerGet() - ulStart));
#endif
}

/*
 * The screens of the story, from the title before the first game or from the
 * flight after a boss. The controls are taken as the pause takes them.
 */
static void startStory(UBYTE ubFirst, UBYTE ubLast) {
#ifdef AUTOPILOT
	ULONG ulStart = timerGet();
#endif
	sfxStop();
	s_eState = STATE_STORY;
	storyStart(&s_sStory, ubFirst, ubLast);
	storyGfxShow(ubFirst);
	/* A key pressed before is no press on the screen */
	tInput sNone = {0};
	readPauseInput(&sNone);
#ifdef AUTOPILOT
	autopilotOnStory(ubFirst, (UWORD)(timerGet() - ulStart));
#endif
}

static void endStory(UBYTE isEscape) {
	if(isEscape) {
		s_isStoryEscape = 1;
		s_ulStoryEscape = timerGet();
	}
	if(s_sStory.ubLast != STORY_AFTER_BOSS) {
		startGame();
		storyGfxRelease();
		return;
	}
	/*
	 * Back to the flight, which leaves the sector in its next frame: black until
	 * then, and generateSector() takes a while as it always does
	 */
	s_eState = STATE_FLY;
	s_isBossStoryDue = 0;
	viewLoad(s_pView);
	setDisplayBlank(1);
	systemSetDmaBit(DMAB_SPRITE, 1);
	tInput sNone = {0};
	readPauseInput(&sNone);
}

static void storyLoop(void) {
	storyGfxProcess();
	tInput sInput;
	readInput(&sInput);
	UBYTE ubInput = readPauseInput(&sInput);
#ifdef AUTOPILOT
	ubInput = autopilotStory(s_sStory.ubScreen, s_sStory.uwFrames);
	UWORD uwFrames = s_sStory.uwFrames + 1;
	UBYTE ubScreen = s_sStory.ubScreen;
#endif
	tStoryEvent eEvent = storyUpdate(&s_sStory, ubInput);
	if(eEvent == STORY_NOTHING) {
		return;
	}
#ifdef AUTOPILOT
	autopilotOnStoryEnd(ubScreen, uwFrames, ubInput);
	ULONG ulStart = timerGet();
#endif
	if(eEvent == STORY_NEXT) {
		storyGfxShow(s_sStory.ubScreen);
#ifdef AUTOPILOT
		autopilotOnStory(s_sStory.ubScreen, (UWORD)(timerGet() - ulStart));
#endif
		return;
	}
	endStory((ubInput & PAUSE_ESCAPE) != 0);
}

/* The way out of a sector, by way of screen 4 after the first boss of a game */
static void leaveSector(void) {
	if(!s_isBossStoryDue) {
		nextSector();
		return;
	}
	s_isBossStoryShown = 1;
	/* The sprites off between two frames, see quitFlight() */
	vPortWaitForEnd(s_pPlayVPort);
	startStory(STORY_AFTER_BOSS, STORY_AFTER_BOSS);
}

static void titleLoop(void) {
	hiscoreTitleProcess();
	pictureProcess(s_pTitle);
	tInput sInput;
	readInput(&sInput);
	UBYTE isQuit = 0;
	switch(quitPromptUpdate(&s_sQuitPrompt, keyUse(KEY_ESCAPE), timerGet())) {
		case PROMPT_SHOW:
			hiscoreQuitPrompt(1);
			break;
		case PROMPT_HIDE:
			hiscoreQuitPrompt(0);
			break;
		case PROMPT_QUIT:
			isQuit = 1;
			break;
		default:
			break;
	}
#ifdef AUTOPILOT
	isQuit = autopilotScoresIsOn() ?
		autopilotScoresTitle(&sInput) : autopilotTitle(&sInput);
#endif
	if(isQuit) {
		gameExit();
	}
	else if(!sInput.isFire) {
		s_isFireReleased = 1;
	}
	else if(s_isFireReleased) {
		s_sQuitPrompt.isShown = 0;
		hiscoreQuitPrompt(0);
		pictureHideBlink(s_pTitle);
		if(s_isIntroShown) {
			startGame();
		}
		else {
			s_isIntroShown = 1;
			startStory(0, STORY_INTRO_LAST);
		}
	}
}

static void gameOverLoop(void) {
	gameOverProcess();
	tInput sInput;
	readInput(&sInput);
	UBYTE isTitle = keyUse(KEY_ESCAPE);
#ifdef AUTOPILOT
	isTitle = autopilotScoresIsOn() ?
		autopilotScoresGameOver(&sInput) : autopilotGameOver(&sInput);
#endif
	if(s_uwOverFrames < OVER_WAIT_FRAMES) {
		if(++s_uwOverFrames == OVER_STING_FRAME) {
			sfxPlay(SFX_GAME_OVER, 0);
		}
	}
	/* A result for the table goes there before anything else */
	UBYTE isStart = sInput.isFire && s_isFireReleased;
#ifndef AUTOPILOT
	if(isTitle) {
		s_ulEscape = timerGet();
	}
#endif
	if((isTitle || isStart) && hiscoreQualifies(scoreGet())) {
		startEntry();
	}
	else if(isTitle) {
		showTitle();
	}
	else if(!sInput.isFire) {
		/* Released and the screen has been seen for a while */
		s_isFireReleased = s_uwOverFrames >= OVER_WAIT_FRAMES;
	}
	else if(s_isFireReleased) {
		gameOverHide();
		startGame();
	}
}

static void steer(const tInput *pInput) {
	int32_t lX = s_lX, lSpeed = s_lSideSpeed;
	steerSideways(&lX, &lSpeed, pInput->isRight - pInput->isLeft);
	s_lX = lX;
	s_lSideSpeed = lSpeed;

	if(s_eStage == STAGE_EXIT) {
		/* Faster and faster, out of the closing cavern, and clear of its walls */
		s_uwSpeed = MIN(s_uwSpeed + SPEED_EXIT_STEP, SPEED_MAX);
		if(getModuleX() < EXIT_X_MIN) {
			s_lX += 0x100;
		}
		else if(getModuleX() > EXIT_X_MAX) {
			s_lX -= 0x100;
		}
		return;
	}
	if(getCameraY() <= ARENA_APPROACH_ROW * TUNNEL_TILE_SIZE) {
		/* In the cavern the flight slows down and stays slow */
		s_uwSpeed = s_uwSpeed > SPEED_ARENA + SPEED_ARENA_STEP ?
			s_uwSpeed - SPEED_ARENA_STEP :
			MIN(s_uwSpeed + SPEED_ARENA_STEP, SPEED_ARENA);
		return;
	}

	/* Up and down change the speed, releasing returns to cruise. Never stops. */
	UWORD uwTarget = SPEED_CRUISE;
	if(pInput->isUp) {
		uwTarget = SPEED_MAX;
	}
	else if(pInput->isDown) {
		uwTarget = SPEED_MIN;
	}
	if(s_uwSpeed < uwTarget) {
		s_uwSpeed = MIN(s_uwSpeed + SPEED_STEP, uwTarget);
	}
	else if(s_uwSpeed > uwTarget) {
		s_uwSpeed = MAX(s_uwSpeed - SPEED_STEP, uwTarget);
	}
}

/* The player's shots against the drones, over the way of this frame */
static void hitEnemies(UWORD uwScroll) {
	UBYTE isAny = 0;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		isAny |= enemiesGet(i)->ubState == ENEMY_ALIVE;
	}
	if(!isAny) {
		return;
	}
	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		const tShotPair *pPair = shotsGetPair(i);
		for(UBYTE ubSide = 0; ubSide < SHOT_SIDES; ++ubSide) {
			const tShot *pShot = &pPair->pSides[ubSide];
			if(pShot->eState != SHOT_FLY) {
				continue;
			}
			LONG lHit = enemiesHitByShot(
				pPair->wX + shotGetOffsetX(ubSide), SHOT_WIDTH, pShot->lY,
				pShot->lY + SHOT_LENGTH + SHOT_SPEED + uwScroll - 1, getCameraY(),
				i * SHOT_SIDES + ubSide, pPair->ubLevel
			);
			if(lHit >= 0) {
				shotHit(i, ubSide, MAX(lHit, pShot->lY));
			}
		}
	}
}

/* Sparks from the middle of a drone or of an explosion */
static void sparkAt(const tEnemy *pEnemy, tBurst eBurst) {
	effectsBurst(
		pEnemy->wX + DRONE_SIZE / 2,
		(WORD)(pEnemy->lY - getCameraY()) + DRONE_SIZE / 2, eBurst
	);
}

/*
 * The sounds and sparks of what has happened to the enemies in this frame, after
 * the hits. One explosion and one hit at most to be heard: more at once would
 * not be told apart.
 */
static void playEnemySounds(void) {
	UBYTE isBoom = 0, isHit = 0;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = enemiesGet(i);
		if(pEnemy->ubState == ENEMY_BOOM) {
			if(pEnemy->ubTimer == BOOM_FRAMES) {
				sparkAt(
					pEnemy,
					pEnemy->ubType == ENEMY_COLLECTOR ? BURST_COLLECTOR : BURST_VOIDBORN
				);
				if(!isBoom) {
					isBoom = 1;
					s_ubBoom ^= 1;
					sfxPlay(SFX_BOOM_1 + s_ubBoom, pEnemy->wX + DRONE_SIZE / 2);
				}
			}
		}
		else if(pEnemy->ubState == ENEMY_ALIVE) {
			if(pEnemy->ubFlash == FLASH_FRAMES) {
				sparkAt(
					pEnemy,
					pEnemy->ubType == ENEMY_COLLECTOR ? BURST_HIT_DRONE : BURST_HIT_VOIDBORN
				);
				if(!isHit) {
					isHit = 1;
					sfxPlay(SFX_HIT, pEnemy->wX + DRONE_SIZE / 2);
				}
			}
			/* A Dark Drone starting to charge */
			if(
				pEnemy->ubType == ENEMY_DARK && pEnemy->ubPhase == DARK_CHARGE &&
				pEnemy->ubTimer == DARK_CHARGE_FRAMES
			) {
				sfxPlay(SFX_CHARGE, pEnemy->wX + DRONE_SIZE / 2);
			}
		}
	}
	UBYTE ubShots = 0;
	for(UBYTE i = 0; i < ENEMY_SHOTS; ++i) {
		const tEnemyShot *pShot = enemiesGetShot(i);
		if(pShot->isActive) {
			ubShots |= BV(i);
			if(!(s_ubEnemyShots & BV(i))) {
				sfxPlay(SFX_DARK_SHOT, pShot->lX >> 8);
			}
		}
	}
	s_ubEnemyShots = ubShots;
	/* On the other voice than the explosion it comes with */
	const tBonus *pBonus = capsuleGetBonus();
	if(pBonus->ubTimer == BONUS_FRAMES) {
		sfxPlay(SFX_BONUS, pBonus->wX);
		amikaSay(AMIKA_FORMATION);
	}
}

/*
 * The cavern goes on for ever: the camera jumps back a whole period, which looks
 * the same. ACE's idea of where it was and which rows its margins hold moves
 * along, and so does everything which has a place in the map.
 */
static void loopCavern(void) {
	LONG lJump = arenaLoop(getCameraY());
	if(!lJump) {
		return;
	}
	s_ulCameraY += (ULONG)lJump << 8;
	s_pTiles->pCamera->uPos.uwY += lJump;
	for(UBYTE i = 0; i < 2; ++i) {
		s_pTiles->pCamera->uLastPos[i].uwY += lJump;
		s_pTiles->pRedrawStates[i].sMarginU.wTilePos += lJump / TUNNEL_TILE_SIZE;
		s_pTiles->pRedrawStates[i].sMarginD.wTilePos += lJump / TUNNEL_TILE_SIZE;
	}
	shotsShift(lJump);
	enemiesShift(lJump);
	capsuleShift(lJump);
#ifdef AUTOPILOT
	autopilotOnLoop();
#endif
}

/* The boss is beaten: its points and those of the energy left */
static void defeatBoss(void) {
	ULONG ulEnergy = (ULONG)s_uwEnergy * SCORE_BOSS_ENERGY;
	scoreAdd(SCORE_BOSS + ulEnergy);
	bossGfxSetBonus(hudGetSheet(), SCORE_BOSS, ulEnergy);
	s_isBossStoryDue = !s_isBossStoryShown;
#ifdef AUTOPILOT
	autopilotOnBossDefeated();
#endif
}

/* The player's shots against the boss, after those against its minions */
static void hitBoss(void) {
	static const UBYTE pPower[SHOT_LEVELS][2] = SHOT_LEVEL_TABLE;
	UBYTE isBounce = 0, isDamage = 0;
	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		const tShotPair *pPair = shotsGetPair(i);
		for(UBYTE ubSide = 0; ubSide < SHOT_SIDES; ++ubSide) {
			const tShot *pShot = &pPair->pSides[ubSide];
			if(pShot->eState != SHOT_FLY) {
				continue;
			}
			WORD wX = pPair->wX + shotGetOffsetX(ubSide) + SHOT_WIDTH / 2;
			int16_t wImpact;
			tBossHit eHit = bossHitByShot(
				wX, (WORD)(pShot->lY - getCameraY()), pPower[pPair->ubLevel][0], &wImpact
			);
			if(eHit == BOSS_MISS) {
				continue;
			}
			shotHit(i, ubSide, (LONG)getCameraY() + wImpact);
			effectsBurst(wX, wImpact, BURST_HIT_ARMOUR);
			if(eHit == BOSS_BOUNCE && !isBounce) {
				isBounce = 1;
				sfxPlay(SFX_BOUNCE, wX);
			}
			else if(eHit == BOSS_DAMAGE && !isDamage) {
				isDamage = 1;
				sfxPlay(SFX_CORE_HIT, wX);
			}
			/*
			 * Not only for the first damage of the frame: the second barrel can
			 * be the one which kills. Later shots miss a dying boss.
			 */
			if(eHit == BOSS_DAMAGE && bossGetPhase() == BOSS_DYING) {
				defeatBoss();
			}
#ifdef AUTOPILOT
			autopilotOnBossHit(eHit == BOSS_DAMAGE);
#endif
		}
	}
}

/*
 * The shots which have just stopped, against the gates: only they know whether
 * what stopped them was one.
 */
static void hitGates(void) {
	static const UBYTE pPower[SHOT_LEVELS][2] = SHOT_LEVEL_TABLE;
	UBYTE isBounce = 0, isDamage = 0;
	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		const tShotPair *pPair = shotsGetPair(i);
		for(UBYTE ubSide = 0; ubSide < SHOT_SIDES; ++ubSide) {
			const tShot *pShot = &pPair->pSides[ubSide];
			/* A spark with its whole time left is one of this frame */
			if(pShot->eState != SHOT_SPARK || pShot->ubTimer != SPARK_FRAMES) {
				continue;
			}
			WORD wX = pPair->wX + shotGetOffsetX(ubSide) + SHOT_WIDTH / 2;
			tGateHit eHit = gatesOnShot(
				wX, pShot->lY, pPower[pPair->ubLevel][0], getCameraY(), s_pTiles->pTileData
			);
			WORD wY = (WORD)(pShot->lY - getCameraY());
			if(eHit == GATE_DAMAGE) {
				effectsBurst(wX, wY, BURST_HIT_ARMOUR);
			}
			else if(eHit == GATE_DESTROYED) {
				effectsBigBoom(wX, wY, BURST_LARGE);
			}
			if(eHit == GATE_BOUNCE && !isBounce) {
				isBounce = 1;
				sfxPlay(SFX_BOUNCE, wX);
			}
			else if(eHit == GATE_DAMAGE && !isDamage) {
				isDamage = 1;
				sfxPlay(SFX_CORE_HIT, wX);
			}
			else if(eHit == GATE_DESTROYED) {
				/* The checkpoint: the gate stays destroyed, its points count once */
				scoreAdd(SCORE_GATE);
				s_uwEnergy = MIN(s_uwEnergy + GATE_ENERGY, ENERGY_MAX);
				sfxPlay(SFX_CHECKPOINT, wX);
				amikaSay(AMIKA_GATE);
#ifdef AUTOPILOT
				autopilotOnGate();
#endif
			}
		}
	}
}

/*
 * The shots which have just stopped, against the energy cells. Before the
 * enemies are updated: the explosion is then not also taken for one of theirs.
 */
static void hitCells(void) {
	UBYTE isDamage = 0;
	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		const tShotPair *pPair = shotsGetPair(i);
		for(UBYTE ubSide = 0; ubSide < SHOT_SIDES; ++ubSide) {
			const tShot *pShot = &pPair->pSides[ubSide];
			/* A spark with its whole time left is one of this frame */
			if(pShot->eState != SHOT_SPARK || pShot->ubTimer != SPARK_FRAMES) {
				continue;
			}
			WORD wX;
			LONG lY;
			tCellHit eHit = worldHitCell(
				s_pTiles, pPair->wX + shotGetOffsetX(ubSide) + SHOT_WIDTH / 2 - 1,
				pShot->lY, &wX, &lY
			);
			if(eHit == CELL_MISS) {
				continue;
			}
			WORD wY = (WORD)(lY - getCameraY());
			if(eHit == CELL_DAMAGE) {
				effectsBurst(wX, (WORD)(pShot->lY - getCameraY()), BURST_HIT_CELL);
				if(!isDamage) {
					isDamage = 1;
					sfxPlay(SFX_HIT, wX);
				}
			}
			else {
				effectsBurst(wX, wY, BURST_CELL);
				enemiesCellBoom(wX, wY, getCameraY());
				sfxPlay(SFX_BOOM_2, wX);
			}
#ifdef AUTOPILOT
			autopilotOnCellHit(eHit == CELL_DESTROYED);
#endif
		}
	}
}

/* The explosions across a destroyed gate, the end of the lock's flash */
static void updateGates(void) {
	int16_t wX;
	int32_t lY;
	if(gatesUpdate(s_pTiles->pTileData, &wX, &lY)) {
		/* Those in the middle are within the large one, but are still heard */
		if(effectsIsInBigBoom(wX)) {
			sfxPlay(SFX_BOOM_1, wX);
		}
		else {
			enemiesBoom(wX, lY - getCameraY(), getCameraY());
		}
	}
}

/*
 * The turrets after the enemies have moved: the player's shots against their
 * heads, their warning and their one shot
 */
static void updateTurrets(UWORD uwScroll) {
	static const UBYTE pPower[SHOT_LEVELS][2] = SHOT_LEVEL_TABLE;
	UBYTE ubPairs = turretsIsOnScreen(getCameraY()) ? SHOT_PAIRS : 0;
	for(UBYTE i = 0; i < ubPairs; ++i) {
		const tShotPair *pPair = shotsGetPair(i);
		for(UBYTE ubSide = 0; ubSide < SHOT_SIDES; ++ubSide) {
			const tShot *pShot = &pPair->pSides[ubSide];
			if(pShot->eState != SHOT_FLY) {
				continue;
			}
			int32_t lImpact;
			uint8_t ubTurret;
			tTurretHit eHit = turretsOnShot(
				pPair->wX + shotGetOffsetX(ubSide) + SHOT_WIDTH / 2 - 1, pShot->lY,
				pShot->lY + SHOT_LENGTH + SHOT_SPEED + uwScroll - 1,
				pPower[pPair->ubLevel][0], getCameraY(), s_pTiles->pTileData,
				&lImpact, &ubTurret
			);
			if(eHit == TURRET_MISS) {
				continue;
			}
			shotHit(i, ubSide, MAX(lImpact, pShot->lY));
			const tTurret *pTurret = turretsGet(ubTurret);
			WORD wCentre = turretsCentreX(pTurret);
			if(eHit == TURRET_DAMAGE) {
				effectsBurst(wCentre, (WORD)(lImpact - getCameraY()), BURST_HIT_VOIDBORN);
				sfxPlay(SFX_HIT, wCentre);
				continue;
			}
			scoreAdd(SCORE_TURRET);
			enemiesBoom(
				wCentre, pTurret->uwRow * TUNNEL_TILE_SIZE + TUNNEL_TILE_SIZE - getCameraY(),
				getCameraY()
			);
			sfxPlay(SFX_BOOM_1, wCentre);
#ifdef AUTOPILOT
			autopilotOnTurret();
#endif
		}
	}
	int16_t wTurretX;
	if(turretsUpdate(getCameraY(), s_pTiles->pTileData, &wTurretX)) {
		sfxPlay(SFX_CHARGE, wTurretX);
	}
#ifdef AUTOPILOT
	if(autopilotTurretIsStress() && !(s_uwFrame % 6)) {
		turretsStress(getCameraY(), s_pTiles->pTileData);
	}
#endif
}

/*
 * A charged turret looks ahead and fires. Last in the frame, so that it is
 * known whether there is time for it; the shot's sound is that of any enemy shot.
 */
static void fireTurrets(ULONG ulFrameStart) {
	if(
		s_eState != STATE_FLY ||
		timerGetDelta(ulFrameStart, timerGetPrec()) >= TURRET_LOOK_LINES * 160uL
	) {
		return;
	}
	tTurretTarget sTarget = {
		.wX = getModuleX(), .lSideSpeed = s_lSideSpeed, .uwSpeed = s_uwSpeed
	};
	int16_t wX;
#ifdef AUTOPILOT
	ULONG ulStart = timerGetPrec();
#endif
	turretsTryFire(getCameraY(), &sTarget, s_pTiles->pTileData, &wX);
#ifdef AUTOPILOT
	autopilotOnTurretLook((UWORD)(timerGetDelta(ulStart, timerGetPrec()) / 160));
#endif
}

/*
 * A few of the tiles a gate or turret has changed, into the hidden buffer: all
 * of a wide gate at once would take too long, the explosions hide the rest meanwhile.
 */
static void drawChangedTiles(void) {
	/* The buffer holds the rows on the screen and the one coming in above */
	UWORD uwTop = getCameraY() / TUNNEL_TILE_SIZE;
	UWORD uwBottom = (getCameraY() + PLAY_HEIGHT - 1) / TUNNEL_TILE_SIZE;
	UBYTE ubCol;
	UWORD uwRow;
	for(UBYTE i = 0; i < GATE_REDRAW_TILES; ++i) {
		if(!mapDirtyNext(
			s_uwFrame & 1, uwTop ? uwTop - 1 : 0, uwBottom, &ubCol, &uwRow
		)) {
			return;
		}
		tileBufferDrawTile(s_pTiles, ubCol, uwRow);
	}
}

/* The capsule, also after the boss is beaten */
static void collectCapsule(WORD wX) {
	if(!capsuleCollect(wX, getCameraY())) {
		return;
	}
	capsuleTake(&s_ubLevel, &s_uwEnergy);
	s_ubPickupFlash = PICKUP_FLASH_FRAMES;
	sfxPlay(SFX_CAPSULE, wX + MODULE_SIZE / 2);
#ifdef AUTOPILOT
	autopilotOnCapsule(s_ubLevel);
#endif
}

/* One frame of the boss and of what its minions leave */
static void updateBoss(WORD wX) {
	UBYTE ubEvents = bossUpdate(wX, getCameraY());
	if(ubEvents & BOSS_EVENT_WARNING) {
		sfxPlay(SFX_BOSS_WARNING, 160);
	}
	if(ubEvents & BOSS_EVENT_LUNGE) {
		sfxPlay(SFX_CHARGE, bossGetX() + BOSS_WIDTH / 2);
	}
	if(ubEvents & BOSS_EVENT_FLAME) {
		sfxPlay(SFX_FLAME, bossGetX() + BOSS_WIDTH / 2);
	}
	if(ubEvents & BOSS_EVENT_BLAST) {
		sfxPlay(SFX_BOSS_BOOM, bossGetX() + BOSS_WIDTH / 2);
		s_ubBlastFlash = BLAST_FLASH_FRAMES;
		effectsBigBoom(
			bossGetX() + BOSS_WIDTH / 2, bossGetY() + BOSS_HEIGHT / 2, BURST_LARGE
		);
		amikaSay(AMIKA_VICTORY);
	}
	pickupUpdate();
	UBYTE ubCells = pickupCollect(wX);
	if(ubCells) {
		sfxPlay(SFX_CELL, wX + MODULE_SIZE / 2);
		s_uwEnergy = MIN(s_uwEnergy + ubCells * PICKUP_ENERGY, ENERGY_MAX);
		s_ubPickupFlash = PICKUP_FLASH_FRAMES;
#ifdef AUTOPILOT
		autopilotOnPickup(ubCells);
#endif
	}
}

/* Into the cavern, the fight, and out of it again */
static void updateStage(void) {
	if(s_eStage == STAGE_TUNNEL) {
		if(getCameraY() <= ARENA_APPROACH_ROW * TUNNEL_TILE_SIZE) {
			s_eStage = STAGE_ARENA;
		}
	}
	else if(s_eStage == STAGE_ARENA) {
		if(bossGetPhase() == BOSS_DONE) {
			s_eStage = STAGE_EXIT;
			s_uwExitRow = worldCloseCavern(s_pTiles, getCameraY() / TUNNEL_TILE_SIZE);
		}
		else {
			loopCavern();
			if(
				bossGetPhase() == BOSS_IDLE &&
				getCameraY() <= ARENA_FIGHT_ROW * TUNNEL_TILE_SIZE
			) {
				startBoss(0);
				amikaSay(AMIKA_BOSS);
			}
		}
	}
}

static void fly(UBYTE isFire) {
	if(
		s_eStage == STAGE_EXIT &&
		getCameraY() <= s_uwExitRow * TUNNEL_TILE_SIZE
	) {
		leaveSector();
		return;
	}
	updateStage();
	if(s_ulCameraY <= s_uwSpeed) {
		leaveSector();
		return;
	}
	UWORD uwOldCameraY = getCameraY();
	s_ulCameraY -= s_uwSpeed;
	ULONG ulFlown = getFlown();
	/* Circling in the cavern is not flying further */
	if(ulFlown > s_ulReached && bossGetPhase() == BOSS_IDLE && s_eStage != STAGE_EXIT) {
		UWORD uwPoints = scoreFly(ulFlown - s_ulReached, s_uwSpeed);
		s_ulReached = ulFlown;
#ifdef AUTOPILOT
		autopilotOnDistance(uwPoints);
#else
		(void)uwPoints;
#endif
	}

	WORD wX = getModuleX();
	UWORD uwMapY = getCameraY() + MODULE_SCREEN_Y;
	UBYTE ubCells = worldCollectCells(s_pTiles, wX, uwMapY);
	if(ubCells) {
		sfxPlay(SFX_CELL, wX + MODULE_SIZE / 2);
		s_uwEnergy = MIN(s_uwEnergy + ubCells * ENERGY_CELL, ENERGY_MAX);
#ifdef AUTOPILOT
		autopilotOnCells(ubCells);
#endif
	}
	UWORD uwScroll = uwOldCameraY - getCameraY();
	if(shotsUpdate(s_pTiles, wX, uwMapY, uwScroll, isFire, s_ubLevel)) {
		sfxPlay(SFX_SHOT_1 + s_ubLevel, wX + MODULE_SIZE / 2);
	}
	if(shotsIsAnyStopped()) {
		hitGates();
		hitCells();
	}
	/* Before the enemies: a capsule dropped in this frame stays where it fell */
	capsuleUpdate(getCameraY(), uwScroll);
	enemiesUpdate(getCameraY(), uwScroll, wX);
	/* After the enemies: an explosion of this frame still sounds */
	updateGates();
	updateTurrets(uwScroll);
	updateBoss(wX);
#ifdef AUTOPILOT
	if(autopilotBossIsStress()) {
		/* Everything at once and nothing hurts */
		s_uwEnergy = ENERGY_MAX;
	}
	if(autopilotIsStress()) {
		enemiesStress(getCameraY());
		/* The capsule and the strongest shots on top of everything else */
		s_ubLevel = SHOT_LEVELS - 1;
		if(!capsuleGet()->ubTimer) {
			capsuleDrop(160, getCameraY() + 60);
		}
		if(!capsuleGetBonus()->ubTimer) {
			capsuleShowBonus(160, getCameraY() + 80, getCameraY());
		}
		hitEnemies(uwScroll);
		hitBoss();
		playEnemySounds();
		autopilotOnHits();
		s_uwEnergy = ENERGY_MAX;
		/* A message all the time, the most urgent one, to be measured */
		amikaSay(AMIKA_BOSS);
		return;
	}
#endif
	hitEnemies(uwScroll);
	hitBoss();
	playEnemySounds();
#ifdef AUTOPILOT
	autopilotOnHits();
#endif

#ifdef AUTOPILOT
	if(
		autopilotTurretIsSafe() ||
		(autopilotBossIsStress() && bossGetPhase() != BOSS_IDLE)
	) {
		return;
	}
#endif
	/* Nothing hurts any more once the boss is beaten */
	if(bossGetPhase() >= BOSS_DYING || s_eStage == STAGE_EXIT) {
		s_ubAlarmWait = 0;
		collectCapsule(wX);
		return;
	}
	tEnemyCrash eHit = enemiesCheckCrash(wX, getCameraY());
	if(worldIsCrash(s_pTiles, wX, uwMapY)) {
		crash("wall");
	}
	else if(eHit != CRASH_NONE) {
		crash(eHit == CRASH_DRONE ? "drone" : "shot");
	}
	else if(bossIsBurning(wX)) {
		crash("flame");
	}
	/*
	 * Nothing to refill it with between the tunnel's end and the fight: the
	 * approach and the boss's arrival, a quarter of a minute, cost no energy
	 */
	else if(
		(s_eStage != STAGE_ARENA || bossGetPhase() == BOSS_FIGHT) && !--s_uwEnergy
	) {
		crash("energy");
	}
	else {
		collectCapsule(wX);
	}

	/* The bar holds the strip in a fight, the HUD's red bar warns there */
	if(s_eState == STATE_FLY && !bossIsBarShown()) {
		amikaEnergy(s_uwEnergy < ENERGY_LOW);
	}

	/* Not in the frame of a crash, whose sound it would only disturb */
	if(s_eState == STATE_FLY && s_uwEnergy < ENERGY_LOW) {
		if(!s_ubAlarmWait) {
			sfxPlay(SFX_LOW_ENERGY, wX + MODULE_SIZE / 2);
			s_ubAlarmWait = ALARM_PERIOD;
		}
		--s_ubAlarmWait;
	}
	else {
		s_ubAlarmWait = 0;
	}
}

static void updateModulePicture(void) {
	tModuleFrame eFrame = MODULE_FRAME_IDLE;
	UBYTE isVisible = 1;
	s_isAlarm = 0;
	if(s_eState == STATE_CRASH) {
		UBYTE ubStep = s_uwCrashFrame / 8;
		isVisible = ubStep < 3;
		eFrame = MODULE_FRAME_BOOM_1 + MIN(ubStep, 2);
	}
	else if(s_eState == STATE_FLY && s_uwEnergy < ENERGY_LOW) {
		/* Seen on the mech itself: it flares up red, then trails smoke */
		eFrame = MODULE_FRAME_LOW_1 + ((s_uwFrame >> LOW_FRAME_SHIFT) & 1);
		s_isAlarm = eFrame == MODULE_FRAME_LOW_1;
	}
	else if(s_eState == STATE_FLY && s_uwSpeed > SPEED_CRUISE && (s_uwFrame & 2)) {
		eFrame = MODULE_FRAME_THRUST;
	}
	moduleSetFrame(eFrame, isVisible);
}

static void updatePalette(void) {
	const ULONG *pGlow = s_pGlowRamps[(s_uwFrame / GLOW_PHASE_FRAMES) % GLOW_PHASES];
	/* A flash of the tunnel floor on a crash, a faint tint for a capsule */
	ULONG ulFloor = getPalette()[0];
	if(s_eState == STATE_CRASH && s_uwCrashFrame < 6) {
		ulFloor = s_pLook->pFlash[s_uwCrashFrame < 3 ? 0 : 1];
	}
	else if(s_ubBlastFlash) {
		ulFloor = s_pLook->pFlash[s_ubBlastFlash-- > BLAST_FLASH_FRAMES / 2 ? 0 : 1];
	}
	else if(s_ubPickupFlash) {
		ulFloor = s_pLook->pTint[s_ubPickupFlash-- > PICKUP_FLASH_FRAMES / 2 ? 0 : 1];
	}
	if(pGlow != s_pShownGlow) {
		s_pShownGlow = pGlow;
		/* The faintest step is not used, see config.h */
		for(UBYTE i = 1; i < GLOW_STEPS; ++i) {
			setColor(COLOR_GLOW + i, pGlow[i]);
		}
	}
	if(ulFloor != s_ulShownFloor) {
		s_ulShownFloor = ulFloor;
		setColor(0, ulFloor);
	}
	if(s_isAlarm != s_isAlarmShown) {
		s_isAlarmShown = s_isAlarm;
		for(UBYTE i = 0; i < sizeof(s_pAlarmColors) / sizeof(s_pAlarmColors[0]); ++i) {
			UBYTE ubColor = s_pAlarmColors[i].ubColor;
			setColor(
				SPRITE_COLOR_BASE + ubColor,
				s_isAlarm ? s_pAlarmColors[i].ulRgb : s_pSpriteColors[ubColor]
			);
		}
	}
	g_pCustom->bplcon3 = DISPLAY_BPLCON3;
}

void gameCreate(void) {
	s_pView = viewCreate(0,
		TAG_VIEW_GLOBAL_PALETTE, 1,
		TAG_VIEW_USES_AGA, 1,
		TAG_END
	);
	s_pHudVPort = vPortCreate(0,
		TAG_VPORT_VIEW, s_pView,
		TAG_VPORT_BPP, PLAYFIELD_BPP,
		TAG_VPORT_USES_AGA, 1,
		TAG_VPORT_FMODE, GAME_FMODE,
		TAG_VPORT_HEIGHT, HUD_HEIGHT,
		TAG_END
	);
	s_pPlayVPort = vPortCreate(0,
		TAG_VPORT_VIEW, s_pView,
		TAG_VPORT_BPP, PLAYFIELD_BPP,
		TAG_VPORT_USES_AGA, 1,
		TAG_VPORT_FMODE, GAME_FMODE,
		TAG_END
	);
	dataCreate();
	/*
	 * First of all the title: loading the rest from a floppy takes a while, and
	 * it is on the screen meanwhile with LOADING where PRESS FIRE comes. The
	 * same as in play: the system off to show it, on again to read the disk.
	 */
	s_pTitle = pictureCreate(&s_sTitleDef);
	hiscoreCreate(s_pTitle);
	systemUnuse();
	/* Written first: PRESS FIRE would be seen for a frame otherwise */
	hiscoreLoading();
	pictureShowStill(s_pTitle);
	pictureProcess(s_pTitle);
	systemUse();
	const tSimpleBufferManager *pHud = hudCreate(s_pHudVPort);

	loadTilesets();
	s_pTiles = tileBufferCreate(0,
		TAG_TILEBUFFER_VPORT, s_pPlayVPort,
		TAG_TILEBUFFER_BITMAP_FLAGS, BMF_CLEAR | BMF_INTERLEAVED,
		TAG_TILEBUFFER_BOUND_TILE_X, TUNNEL_COLS,
		TAG_TILEBUFFER_BOUND_TILE_Y, MAP_ROWS,
		TAG_TILEBUFFER_TILE_SHIFT, 4,
		TAG_TILEBUFFER_TILESET, s_pTilesets[0][0],
		TAG_TILEBUFFER_IS_DBLBUF, 1,
		TAG_TILEBUFFER_REDRAW_QUEUE_LENGTH, 16,
		TAG_TILEBUFFER_MAX_TILESET_SIZE, PICTURE_ALL,
		TAG_END
	);
	displayCreate(s_pView, pHud, layerCreate());

	/* The tunnel uses colours 0-15, drones and HUD 16-31, sprites the last 16 */
	loadTunnelColors();
	paletteLoadFromFd(dataOpen("data/drones.plt"), (UWORD *)s_pDroneColors, 16);
	paletteLoadFromFd(dataOpen("data/module.plt"), (UWORD *)s_pSpriteColors, 16);
	selectLook(0, 0);
	moduleCreate(s_pView);
	/* The title's copper list sets no sprite pointers */
	systemSetDmaBit(DMAB_SPRITE, 0);
	shotGfxCreate(s_pView);
	enemyGfxCreate(s_pView);
	for(UBYTE i = 0; i < g_ubWorldCount; ++i) {
		const tWorldDef *pWorld = g_pWorlds[i];
		for(UBYTE j = 0; j < pWorld->ubBossCount; ++j) {
			bossGfxLoad(pWorld->ppBosses[j]);
		}
	}
	keyCreate();
	joyOpen();

	gameOverCreate();
#ifdef AUTOPILOT
	ULONG ulLinesStart = timerGet();
#endif
	amikaGfxCreate();
	pauseGfxCreate();
#ifdef AUTOPILOT
	char szLines[60];
	sprintf(szLines, "amika: lines made in %lu vblanks", timerGet() - ulLinesStart);
	autopilotLog(szLines);
#endif
	sfxCreate();
	musicCreate();
	/*
	 * Last: the intro's pictures leave their memory in one piece when freed.
	 * The copper lists built when the views are first shown must not land above
	 * them and cut that piece off: a hole is kept for them below.
	 */
	/* Not when the memory is short: it would add to the most taken */
	void *pCopperRoom = AvailMem(MEMF_CHIP) > COPPER_ROOM_IF_FREE ?
		memAllocChip(COPPER_ROOM) : 0;
	storyGfxCreate();
	if(pCopperRoom) {
		memFree(pCopperRoom, COPPER_ROOM);
	}
	dataDestroy();
	s_ulSeed = 1;

	systemUnuse();
	sfxStart();
	/* The blitter first: the frame is mostly waiting for its many blits */
	systemSetDmaBit(DMAB_BLITHOG, 1);
	/*
	 * ACE allocates each of the two copper buffers when it first shows it, and
	 * any allocation gives the system a moment in which the keys held are
	 * forgotten: build both now, not at the start of the first flight. The title
	 * stays on the screen meanwhile.
	 */
	displayPrepare(s_pView);
	gameOverPrepare();
	storyGfxPrepare();
	showTitle();
}

/*
 * ACE draws one tile of the coming row a frame and all the rest at once when the
 * row is due. This shares the rest out evenly over the frames left, so that no
 * frame has a whole row to draw.
 */
static void spreadTiles(void) {
	tTileBufferManager *pTiles = s_pTiles;
	/* The state and movement tileBufferProcess() has just worked with */
	tMarginState *pRow = pTiles->pRedrawStates[!pTiles->ubStateIdx].pMarginY;
	WORD wDelta = cameraGetDeltaY(pTiles->pCamera);
	if(wDelta >= 0 || pRow->wTileCurr >= pRow->wTileEnd) {
		return;
	}
	UWORD uwTurnsAfter = (pTiles->pCamera->uPos.uwY & (TUNNEL_TILE_SIZE - 1)) / -wDelta;
	UWORD uwCount = (pRow->wTileEnd - pRow->wTileCurr + uwTurnsAfter) / (uwTurnsAfter + 1);
	while(uwCount--) {
		tileBufferDrawTile(pTiles, pRow->wTileCurr, pRow->wTilePos);
		++pRow->wTileCurr;
	}
}

void gameLoop(void) {
	sfxProcess();
	musicProcess();
	if(s_eState == STATE_TITLE) {
		titleLoop();
		return;
	}
	if(s_eState == STATE_OVER) {
		gameOverLoop();
		return;
	}
	if(s_eState == STATE_ENTRY) {
		entryLoop();
		return;
	}
	if(s_eState == STATE_STORY) {
		storyLoop();
		return;
	}
	if(s_sPause.isPaused) {
		pauseLoop();
		return;
	}
	vPortWaitForEnd(s_pPlayVPort);
	s_uwStartLine = getRayPos().bfPosY;
	ULONG ulStart = timerGetPrec();
#ifdef AUTOPILOT
	ULONG ulStartVblank = timerGet();
#endif

	/* Show what the previous frame has prepared */
	copProcessBlocks();
	if(s_isUnblankPending) {
		s_isUnblankPending = 0;
		setDisplayBlank(0);
	}

	tInput sInput;
	readInput(&sInput);
	/* Before anything of the frame changes, the colours' flashes included */
	UBYTE ubPause = readPauseInput(&sInput);
#ifdef AUTOPILOT
	ubPause = autopilotPauseInput(0, s_eState == STATE_CRASH);
#endif
	if((ubPause & PAUSE_ESCAPE) && s_isStoryEscape) {
		if(escapeCounts(&s_ulStoryEscape, timerGet())) {
			s_isStoryEscape = 0;
		}
		else {
			ubPause &= ~PAUSE_ESCAPE;
		}
	}
	if(
		pauseUpdate(&s_sPause, ubPause, s_eState == STATE_FLY, timerGet()) ==
		PAUSE_BEGIN
	) {
#ifdef AUTOPILOT
		/* Before the menu is drawn */
		noteState(0);
#endif
		beginPause();
		return;
	}
	updatePalette();
	UBYTE ubHeld = pauseFilter(&s_sPause, ubPause);
	sInput.isUp = (ubHeld & PAUSE_UP) != 0;
	sInput.isDown = (ubHeld & PAUSE_DOWN) != 0;
	sInput.isFire = (ubHeld & PAUSE_FIRE) != 0;
#ifdef AUTOPILOT
	noteState(0);
	/* Decided at the end of the previous frame, not to delay the sprite */
	sInput = s_sAutoInput;
	if(s_eAutoAction == AUTOPILOT_ESCAPE) {
		showTitle();
		return;
	}
#endif

	/* The sprite follows the controls before the next picture starts */
	if(s_eState == STATE_FLY) {
		steer(&sInput);
	}
	moduleMove(getModuleX(), HUD_HEIGHT + MODULE_SCREEN_Y);
	/* The camera has not moved yet, it matches the picture now shown */
	/* Not over the bar, nor across Amika's text */
	shotGfxShow(
		getCameraY(),
		bossIsBarShown() ? BOSS_BAR_HEIGHT : amikaGet() != AMIKA_NONE ? AMIKA_ROWS : 0
	);
	enemyGfxShowShots();

#ifdef AUTOPILOT
	switch(s_eAutoAction) {
		case AUTOPILOT_DRAIN_ENERGY:
			s_uwEnergy = 100;
			break;
		case AUTOPILOT_SKIP_TO_SECTOR_END:
			setDisplayBlank(1);
			s_ulCameraY = (ULONG)(ARENA_APPROACH_ROW + 24) * TUNNEL_TILE_SIZE << 8;
			s_lX = (LONG)START_X << 8;
			/* Move the module into the open part of the new place */
			while(worldIsCrash(s_pTiles, getModuleX(), getCameraY() + MODULE_SCREEN_Y)) {
				s_ulCameraY -= 16uL << 8;
			}
			shotsReset();
			enemiesReset(&s_sPlan, worldGetRock());
			redrawAll();
			s_isUnblankPending = 1;
			/* A jump of the test is not flown and earns nothing */
			s_ulReached = MAX(s_ulReached, getFlown());
			break;
		case AUTOPILOT_JUMP_TO_DENSE: {
			setDisplayBlank(1);
			s_ulCameraY = (ULONG)(CAMERA_START_Y - AUTOPILOT_DENSE_DISTANCE) << 8;
			s_lX = 0;
			/* The first open place in the middle of the screen */
			WORD wOffset = 0;
			do {
				wOffset = wOffset > 0 ? -wOffset : 8 - wOffset;
				s_lX = (LONG)(START_X + wOffset) << 8;
				if(wOffset < -130) {
					wOffset = 0;
					s_ulCameraY -= 16uL << 8;
				}
			} while(worldIsCrash(s_pTiles, getModuleX(), getCameraY() + MODULE_SCREEN_Y));
			shotsReset();
			enemiesReset(&s_sPlan, worldGetRock());
			redrawAll();
			s_isUnblankPending = 1;
			/* In the lost games it counts, to make one result a clear best */
			if(autopilotIsEndless()) {
				s_ulReached = MAX(s_ulReached, getFlown());
			}
			break;
		}
		case AUTOPILOT_NEAR_LOOP: {
			setDisplayBlank(1);
			LONG lCameraY = (ARENA_LOOP_ROW + 8) * TUNNEL_TILE_SIZE;
			LONG lJump = lCameraY - getCameraY();
			s_ulCameraY = (ULONG)lCameraY << 8;
			shotsShift(lJump);
			enemiesShift(lJump);
			redrawAll();
			s_isUnblankPending = 1;
			break;
		}
		case AUTOPILOT_SNAP: {
			/* The picture now on the screen stays until the host has it */
			char szName[40];
			sprintf(
				szName, "snap_%s",
				autopilotTurretIsOn() ? autopilotTurretSnapName() :
					autopilotAmikaSnapName() ? autopilotAmikaSnapName() :
					autopilotGateIsOn() ? autopilotGateSnapName() : autopilotBossSnapName()
			);
			tFile *pFile = diskFileOpen(szName, DISK_FILE_MODE_WRITE, 0);
			if(pFile) {
				fileClose(pFile);
			}
			for(UBYTE i = 0; i < 150; ++i) {
				vPortWaitForPos(s_pPlayVPort, PLAY_HEIGHT / 2, 1);
				vPortWaitForEnd(s_pPlayVPort);
			}
			s_ubSkipMeasure = 4;
			break;
		}
		case AUTOPILOT_JUMP: {
			LONG lCameraY;
			WORD wX;
			setDisplayBlank(1);
			if(autopilotTurretIsOn()) {
				autopilotTurretJump(&lCameraY, &wX, &s_ubLevel);
			}
			else {
				autopilotGateJump(&lCameraY, &wX, &s_ubLevel);
			}
			s_ulCameraY = (ULONG)lCameraY << 8;
			/* The nearest free place, the walls there may be elsewhere */
			WORD wOffset = 0;
			do {
				wOffset = wOffset > 0 ? -wOffset : 8 - wOffset;
				s_lX = (LONG)(wX + wOffset) << 8;
				if(wOffset < -130) {
					wOffset = 0;
					s_ulCameraY -= 16uL << 8;
				}
			} while(worldIsCrash(s_pTiles, getModuleX(), getCameraY() + MODULE_SCREEN_Y));
			s_uwEnergy = ENERGY_MAX;
			shotsReset();
			enemiesReset(&s_sPlan, worldGetRock());
			enemiesSkipTo(getCameraY() - RESTART_CALM);
			redrawAll();
			s_isUnblankPending = 1;
			s_ubSkipMeasure = 4;
			s_ulReached = MAX(s_ulReached, getFlown());
			break;
		}
		default:
			break;
	}
#endif

	UWORD uwCameraBefore = getCameraY();
	switch(s_eState) {
		case STATE_FLY:
			fly(sInput.isFire);
			break;
		case STATE_CRASH:
			/* Shots already fired fly on over the standing picture */
			shotsUpdate(
				s_pTiles, getModuleX(), getCameraY() + MODULE_SCREEN_Y, 0, 0, s_ubLevel
			);
			if(++s_uwCrashFrame >= CRASH_FRAMES) {
				if(!s_ubLives) {
					showGameOver();
					return;
				}
				restart();
				s_eState = STATE_FLY;
				amikaSay(AMIKA_LIFE);
#ifdef AUTOPILOT
				autopilotOnRestart((UWORD)(timerGet() - s_ulCrashStart));
#endif
			}
			break;
		default:
			break;
	}

	/* A jump of the camera, to a new sector or round the cavern, scrolls nothing */
	UWORD uwScrolled = uwCameraBefore - getCameraY();
	effectsUpdate(uwScrolled <= SPEED_MAX >> 8 ? uwScrolled : 0);
	amikaUpdate(bossIsBarShown());
	/* The boss first, while the beam is still above it */
	bossGfxBegin();
	updateModulePicture();
	hudUpdate(s_uwEnergy, scoreGet(), s_ubLives, s_ubLevel);

	cameraSetCoord(s_pTiles->pCamera, 0, getCameraY());
	tileBufferQueueProcess(s_pTiles);
	tileBufferProcess(s_pTiles);
	spreadTiles();
	drawChangedTiles();
	/* Lines of the frame so far, by the beam: cheaper than the timer */
	UWORD uwUsed = getRayPos().bfPosY + PAL_LINES - s_uwStartLine;
	enemyGfxDraw(getCameraY(), uwUsed >= PAL_LINES ? uwUsed - PAL_LINES : uwUsed);
	bossGfxEnd();
	layerShow();
	scrollBufferProcess(s_pTiles->pScroll);
	displayFixScroll(s_pTiles->pScroll);
	cameraProcess(s_pTiles->pCamera);
	++s_uwFrame;
	fireTurrets(ulStart);

#ifdef AUTOPILOT
	/* The frame's work includes the last blit */
	blitWait();
	/* timerGetPrec() counts 160 units per raster line */
	UWORD uwLines = (UWORD)(timerGetDelta(ulStart, timerGetPrec()) / 160);
	UBYTE isMeasured = s_eState == STATE_FLY && !s_ubSkipMeasure;
	if(s_ubSkipMeasure) {
		--s_ubSkipMeasure;
	}
	autopilotFrameDone(uwLines, ulStartVblank, isMeasured);

	tAutopilotView sAutoView = {
		.pBuffer = s_pTiles, .wX = getModuleX(), .lSideSpeed = s_lSideSpeed,
		.uwMapY = getCameraY() + MODULE_SCREEN_Y,
		.uwTravelled = (UWORD)(CAMERA_START_Y - getCameraY()),
		.isFlying = s_eState == STATE_FLY, .isCrashing = s_eState == STATE_CRASH,
		.uwSector = s_uwSector, .ulReached = s_ulReached, .ulScore = scoreGet(),
		.uwEnergy = s_uwEnergy, .ubLives = s_ubLives, .ubLevel = s_ubLevel
	};
	for(UBYTE i = 0; i < SHOT_PAIRS; ++i) {
		const tShotPair *pPair = shotsGetPair(i);
		sAutoView.ubShotPairs += (
			pPair->pSides[0].eState != SHOT_NONE || pPair->pSides[1].eState != SHOT_NONE
		);
	}
	s_eAutoAction = autopilotScoresIsOn() ?
		autopilotScoresFly(&sAutoView, &s_sAutoInput) :
		autopilotProcess(&sAutoView, &s_sAutoInput);
	if(autopilotStorySnap()) {
		/* Writing the file takes time of its own */
		s_ubSkipMeasure = 6;
	}
	if(autopilotAmikaProcess() && s_eAutoAction == AUTOPILOT_NONE) {
		s_eAutoAction = AUTOPILOT_SNAP;
	}

	if(!(s_uwFrame % 500)) {
		autopilotWriteLog();
		s_ubSkipMeasure = 6;
	}
#else
	(void)ulStart;
#endif
}

void gameDestroy(void) {
	viewLoad(0);
	sfxEnd();
	systemUse();
#ifdef AUTOPILOT
	autopilotWriteLog();
	autopilotPauseWrite();
#endif
	joyClose();
	keyDestroy();
	moduleDestroy();
	shotGfxDestroy();
	enemyGfxDestroy();
	bossGfxDestroy();
	amikaGfxDestroy();
	pauseGfxDestroy();
	displayDestroy();
	layerDestroy();
	hudDestroy();
	hiscoreDestroy();
	pictureDestroy(s_pTitle);
	gameOverDestroy();
	storyGfxDestroy();
	sfxDestroy();
	musicDestroy();
	viewDestroy(s_pView);
	for(UBYTE i = 0; i < g_ubWorldCount; ++i) {
		for(UBYTE j = 0; j < g_pWorlds[i]->ubLookCount; ++j) {
			bitmapDestroy(s_pTilesets[i][j]);
		}
	}
}

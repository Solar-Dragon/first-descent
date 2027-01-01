#include "enemygfx.h"
#include <ace/managers/blit.h>
#include <ace/managers/sprite.h>
#include <ace/utils/bitmap.h>
#include "capsule.h"
#include "config.h"
#include "data.h"
#include "effects.h"
#include "enemy.h"
#include "layer.h"
#include "pickup.h"
#include "spritepos.h"
#include "turret.h"

/* Frames of data/drones.bm, one below another, see tools/gen_art.py */
#define PICTURE_BYTES (LAYER_DRONE_WIDTH / 8)
#define PICTURE_TOP ((DRONE_SIZE - LAYER_DRONE_HEIGHT) / 2) /* within the drone */
#define FRAME_COLLECTOR 0 /* two, the lights alternate */
#define FRAME_COLLECTOR_HIT 2
#define FRAME_DARK 3
#define FRAME_DARK_CHARGE 4 /* two, pulsing */
#define FRAME_DARK_HIT 6
#define FRAME_BOOM 7 /* three */
#define FRAME_CAPSULE 10 /* two, pulsing */
#define FRAME_BONUS 12 /* the number, in its top BONUS_HEIGHT rows */
#define FRAME_CELL 13     /* the energy cell */
#define FRAME_SMALL_BOOM 14 /* three */
#define FRAME_CELL_BOOM 17  /* three */
#define FRAME_COUNT 20
/* data/boom.bm, the large explosion: three frames one below another */
#define BIG_WIDTH 64
#define BIG_HEIGHT 56
#define BIG_FRAMES 3
/*
 * Sparks take what the frame has to spare up to this line: what is still to be
 * drawn takes about SPARK_THING_LINES for every drone's worth of it, a spark
 * most of a line with its clearing.
 */
#define SPARK_END_LINES 200
#define SPARK_THING_LINES 11
/* The large explosion is left out of a frame which is later than this */
#define BIG_BOOM_LINES 170
/* The boss's shot, larger than the box which hits */
#define BOSS_SHOT_SIZE 16
#define BOSS_SHOT_OFFSET ((BOSS_SHOT_SIZE - ENEMY_SHOT_SIZE) / 2)

/* Sprite colours 13-15 of the palette: yellow, light blue, pale yellow */
#define SHOT_CHANNEL 6
#define SHOT_LINE_BYTES 8

/* Two pictures which alternate, so that a shot blinks: plane 0, plane 1 */
static const UWORD s_pShotRows[2][ENEMY_SHOT_SIZE][2] = {
	{
		{0x8040, 0x0000}, {0x5E80, 0x1E00}, {0x3F00, 0x0000}, {0x7F80, 0x3F00},
		{0x7F80, 0x3F00}, {0x7F80, 0x3F00}, {0x7F80, 0x3F00}, {0x3F00, 0x0000},
		{0x5E80, 0x1E00}, {0x8040, 0x0000},
	},
	{
		{0x0C00, 0x0000}, {0x1E00, 0x0000}, {0x3F00, 0x1E00}, {0x7F80, 0x1E00},
		{0xFFC0, 0x1E00}, {0xFFC0, 0x1E00}, {0x7F80, 0x1E00}, {0x3F00, 0x1E00},
		{0x1E00, 0x0000}, {0x0C00, 0x0000},
	},
};

static tBitMap *s_pFrames;
static tBitMap *s_pMasks;
static tBitMap *s_pBig, *s_pBigMask;
static UBYTE *s_pFrameData[FRAME_COUNT];
static UBYTE *s_pMaskData[FRAME_COUNT];
static const tView *s_pView;
static tBitMap *s_pShotBitmaps[ENEMY_SHOTS];
static BYTE s_pShotPicture[ENEMY_SHOTS]; /* -1: blank */
static UWORD s_pBossRows[2][BOSS_SHOT_SIZE][2];
static UBYTE s_isBossShot;
static UBYTE s_ubFrame;

/* Colour 0 is see-through: the mask has all planes set wherever any is */
static tBitMap *makeMask(const tBitMap *pFrames, UWORD uwWidth) {
	tBitMap *pMask = bitmapCreate(
		uwWidth, pFrames->Rows, PLAYFIELD_BPP, BMF_CLEAR | BMF_INTERLEAVED
	);
	for(UWORD y = 0; y < pFrames->Rows; ++y) {
		ULONG ulOffset = y * pFrames->BytesPerRow;
		for(UWORD x = 0; x < uwWidth / 8; ++x) {
			UBYTE ubAny = 0;
			for(UBYTE p = 0; p < PLAYFIELD_BPP; ++p) {
				ubAny |= pFrames->Planes[p][ulOffset + x];
			}
			for(UBYTE p = 0; p < PLAYFIELD_BPP; ++p) {
				pMask->Planes[p][ulOffset + x] = ubAny;
			}
		}
	}
	return pMask;
}

void enemyGfxCreate(const tView *pView) {
	s_pView = pView;
	s_pFrames = bitmapCreateFromFd(dataOpen("data/drones.bm"), 0);
	s_pMasks = makeMask(s_pFrames, LAYER_DRONE_WIDTH);
	s_pBig = bitmapCreateFromFd(dataOpen("data/boom.bm"), 0);
	s_pBigMask = makeMask(s_pBig, BIG_WIDTH);
	for(UBYTE i = 0; i < FRAME_COUNT; ++i) {
		ULONG ulOffset = (ULONG)i * LAYER_DRONE_HEIGHT * s_pFrames->BytesPerRow;
		s_pFrameData[i] = s_pFrames->Planes[0] + ulOffset;
		s_pMaskData[i] = s_pMasks->Planes[0] + ulOffset;
	}

	for(UBYTE i = 0; i < ENEMY_SHOTS; ++i) {
		/* One line before and after the picture for the control words */
		s_pShotBitmaps[i] = bitmapCreate(
			32, BOSS_SHOT_SIZE + 2, 2, BMF_CLEAR | BMF_INTERLEAVED
		);
		spriteAdd(SHOT_CHANNEL + i, s_pShotBitmaps[i]);
		s_pShotPicture[i] = -1;
	}
}

void enemyGfxDestroy(void) {
	bitmapDestroy(s_pFrames);
	bitmapDestroy(s_pMasks);
	bitmapDestroy(s_pBig);
	bitmapDestroy(s_pBigMask);
	for(UBYTE i = 0; i < ENEMY_SHOTS; ++i) {
		bitmapDestroy(s_pShotBitmaps[i]);
	}
}

static UBYTE chooseFrame(const tEnemy *pEnemy) {
	if(pEnemy->ubState == ENEMY_BOOM) {
		/* A Collector's is small, an energy cell's too and warm, any other medium */
		UBYTE ubFirst = pEnemy->ubType == ENEMY_COLLECTOR ? FRAME_SMALL_BOOM :
			pEnemy->ubType == ENEMY_CELL_BOOM ? FRAME_CELL_BOOM : FRAME_BOOM;
		return ubFirst + (BOOM_FRAMES - pEnemy->ubTimer) * 3 / BOOM_FRAMES;
	}
	if(pEnemy->ubType == ENEMY_COLLECTOR) {
		if(pEnemy->ubFlash) {
			return FRAME_COLLECTOR_HIT;
		}
		return FRAME_COLLECTOR + ((s_ubFrame >> 3) & 1);
	}
	if(pEnemy->ubFlash) {
		return FRAME_DARK_HIT;
	}
	if(pEnemy->ubPhase == DARK_CHARGE) {
		return FRAME_DARK_CHARGE + ((s_ubFrame >> 2) & 1);
	}
	return FRAME_DARK;
}

/*
 * The design's shot in the three colours of the sprite: its light colours
 * become colour 15, its dark ones 13, the rest, the outline, is left out.
 */
void enemyGfxSetBossShots(
	const tBitMap *pSheet, UWORD uwY, UWORD uwLight, UWORD uwDark
) {
	s_isBossShot = pSheet != 0;
	s_pShotPicture[0] = s_pShotPicture[1] = -2; /* draw anew */
	if(!pSheet) {
		return;
	}
	for(UBYTE i = 0; i < 2; ++i) {
		for(UBYTE y = 0; y < BOSS_SHOT_SIZE; ++y) {
			ULONG ulOffset = (ULONG)(uwY + y) * pSheet->BytesPerRow + 2 * i;
			UWORD uwPlane0 = 0, uwPlane1 = 0;
			for(UBYTE x = 0; x < BOSS_SHOT_SIZE; ++x) {
				UBYTE ubColor = 0;
				for(UBYTE p = 0; p < PLAYFIELD_BPP; ++p) {
					ubColor |= ((pSheet->Planes[p][ulOffset + x / 8] >> (7 - (x & 7))) & 1) << p;
				}
				if(uwLight & BV(ubColor)) {
					uwPlane0 |= 0x8000 >> x;
					uwPlane1 |= 0x8000 >> x;
				}
				else if(uwDark & BV(ubColor)) {
					uwPlane0 |= 0x8000 >> x;
				}
			}
			s_pBossRows[i][y][0] = uwPlane0;
			s_pBossRows[i][y][1] = uwPlane1;
		}
	}
}

/* Last, so that nothing hides it */
static void drawCapsule(UWORD uwCameraY) {
	const tCapsule *pCapsule = capsuleGet();
	if(!capsuleIsVisible()) {
		return;
	}
	LONG lScreenY = (pCapsule->lY >> 8) - LAYER_DRONE_HEIGHT / 2 - uwCameraY;
	if(lScreenY <= -LAYER_DRONE_HEIGHT || lScreenY >= PLAY_HEIGHT) {
		return;
	}
	UBYTE ubFrame = FRAME_CAPSULE + ((s_ubFrame >> 3) & 1);
	WORD wX = pCapsule->wX - LAYER_DRONE_WIDTH / 2;
	wX = MIN(MAX(wX, 0), 320 - LAYER_DRONE_WIDTH);
	layerDraw(
		s_pFrameData[ubFrame], s_pMaskData[ubFrame], wX, lScreenY, LAYER_DRONE_HEIGHT
	);
}

static void drawBonus(void) {
	const tBonus *pBonus = capsuleGetBonus();
	if(!pBonus->ubTimer) {
		return;
	}
	WORD wX = pBonus->wX - LAYER_DRONE_WIDTH / 2;
	wX = MIN(MAX(wX, 0), 320 - LAYER_DRONE_WIDTH);
	layerDraw(
		s_pFrameData[FRAME_BONUS], s_pMaskData[FRAME_BONUS], wX, pBonus->wY >> 8,
		BONUS_HEIGHT
	);
}

static void drawPickups(void) {
	for(UBYTE i = 0; i < PICKUP_MAX; ++i) {
		const tPickup *pPickup = pickupGet(i);
		if(!pPickup->isActive) {
			continue;
		}
		WORD wY = (WORD)(pPickup->lY >> 8) - LAYER_DRONE_HEIGHT / 2;
		WORD wX = pPickup->wX - LAYER_DRONE_WIDTH / 2;
		if(wY <= -LAYER_DRONE_HEIGHT || wY >= PLAY_HEIGHT) {
			continue;
		}
		layerDraw(
			s_pFrameData[FRAME_CELL], s_pMaskData[FRAME_CELL],
			MIN(MAX(wX, 0), 320 - LAYER_DRONE_WIDTH), wY, LAYER_DRONE_HEIGHT
		);
	}
}

/*
 * Before the drones, the capsule and the bonus: it covers none of them. At a
 * whole word, which makes it a quick blit where nothing is below it.
 */
static void drawBigBoom(UWORD uwLines) {
	const tBigBoom *pBig = effectsGetBigBoom();
	if(!pBig->ubTimer || uwLines > BIG_BOOM_LINES) {
		return;
	}
	WORD wX = (pBig->wX - BIG_WIDTH / 2 + 8) & ~15;
	wX = MIN(MAX(wX, 0), 320 - BIG_WIDTH);
	WORD wY = pBig->wY - BIG_HEIGHT / 2;
	/* The buffer's margins above and below the screen */
	WORD wCut = MAX(-LAYER_DRONE_HEIGHT - wY, 0);
	WORD wHeight = MIN(BIG_HEIGHT, PLAY_HEIGHT + LAYER_DRONE_HEIGHT - wY) - wCut;
	if(wHeight <= 0) {
		return;
	}
	UBYTE ubFrame = (BIG_BOOM_FRAMES - pBig->ubTimer) * BIG_FRAMES / BIG_BOOM_FRAMES;
	ULONG ulOffset = (ULONG)(ubFrame * BIG_HEIGHT + wCut) * s_pBig->BytesPerRow;
	layerDrawWide(
		s_pBig->Planes[0] + ulOffset, s_pBigMask->Planes[0] + ulOffset,
		BIG_WIDTH / 16, wX, wY + wCut, wHeight
	);
}

/* As many as there is time for; a drone drawn later covers them */
static void drawSparks(UWORD uwLines) {
	UBYTE ubThings = effectsGetBigBoom()->ubTimer && uwLines <= BIG_BOOM_LINES ? 2 : 0;
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		ubThings += enemiesGet(i)->ubState != ENEMY_FREE;
	}
	WORD wSpare = SPARK_END_LINES - (WORD)uwLines - ubThings * SPARK_THING_LINES;
	/* A turret fires only in a frame with time to spare: that one comes first */
	effectsLimit(wSpare <= 0 || turretsIsWaiting() ? 0 : MIN(wSpare, SPARK_MAX));
	UBYTE ubLeft = effectsGetSparkCount();
	if(!ubLeft) {
		return;
	}
	/* The blits under way may still write where a spark goes */
	blitWait();
	for(UBYTE i = 0; ubLeft; ++i) {
		const tSpark *pSpark = effectsGetSpark(i);
		if(pSpark->ubLife) {
			/* Smaller as it dies away */
			layerSpark(
				pSpark->lX >> 8, pSpark->lY >> 8, pSpark->ubColor, pSpark->ubLife < 6
			);
			--ubLeft;
		}
	}
}

void enemyGfxDraw(UWORD uwCameraY, UWORD uwLines) {
	++s_ubFrame;
	drawBigBoom(uwLines);
	drawSparks(uwLines);
	for(UBYTE i = 0; i < ENEMY_MAX; ++i) {
		const tEnemy *pEnemy = enemiesGet(i);
		if(pEnemy->ubState == ENEMY_FREE) {
			continue;
		}
		LONG lScreenY = pEnemy->lY + PICTURE_TOP - uwCameraY;
		if(lScreenY <= -LAYER_DRONE_HEIGHT || lScreenY >= PLAY_HEIGHT) {
			continue;
		}
		UBYTE ubFrame = chooseFrame(pEnemy);
		layerDraw(
			s_pFrameData[ubFrame], s_pMaskData[ubFrame], pEnemy->wX, lScreenY,
			LAYER_DRONE_HEIGHT
		);
	}
	drawPickups();
	drawCapsule(uwCameraY);
	drawBonus();
}

static void drawShot(UBYTE ubShot, BYTE bPicture) {
	/* The first line holds the control words */
	ULONG *pLine = (ULONG *)(s_pShotBitmaps[ubShot]->Planes[0] + SHOT_LINE_BYTES);
	for(UBYTE y = 0; y < BOSS_SHOT_SIZE; ++y, pLine += 2) {
		const UWORD *pRow = 0;
		if(bPicture >= 0) {
			pRow = s_isBossShot ? s_pBossRows[bPicture][y] :
				y < ENEMY_SHOT_SIZE ? s_pShotRows[bPicture][y] : 0;
		}
		pLine[0] = pRow ? (ULONG)pRow[0] << 16 : 0;
		pLine[1] = pRow ? (ULONG)pRow[1] << 16 : 0;
	}
	s_pShotPicture[ubShot] = bPicture;
}

void enemyGfxShowShots(void) {
	for(UBYTE i = 0; i < ENEMY_SHOTS; ++i) {
		const tEnemyShot *pShot = enemiesGetShot(i);
		spriteProcessChannel(SHOT_CHANNEL + i);
		BYTE bPicture = pShot->isActive ? (s_ubFrame >> 2) & 1 : -1;
		if(bPicture != s_pShotPicture[i]) {
			drawShot(i, bPicture);
		}
		/* A blank sprite stays where it was */
		if(pShot->isActive) {
			BYTE bOffset = s_isBossShot ? BOSS_SHOT_OFFSET : 0;
			spritePosition(
				s_pView, s_pShotBitmaps[i], (pShot->lX >> 8) - bOffset,
				HUD_HEIGHT + (pShot->lY >> 8) - bOffset,
				s_isBossShot ? BOSS_SHOT_SIZE : ENEMY_SHOT_SIZE
			);
		}
	}
}

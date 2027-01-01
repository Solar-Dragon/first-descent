#include "bossgfx.h"
#include <string.h>
#include <ace/managers/blit.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#include "amikagfx.h"
#include "boss.h"
#include "config.h"
#include "data.h"
#include "gate.h"
#include "layer.h"
#include "score.h"

/* The pictures of the frames and sheets, see tools/gen_art.py for the rest */
#define MARGIN 4
#define BODY_WIDTH 144
#define BODY_WORDS (BODY_WIDTH / 16)
#define BODY_ROWS (BOSS_HEIGHT + 2 * MARGIN)
#define FRAME_COUNT (2 * POSE_COUNT) /* intact, then damaged */
#define FLAME_WIDTH 48
#define FLAME_WORDS (FLAME_WIDTH / 16)
/* The health bar: full and empty, the name over the left of both */
#define UI_EMPTY_Y BOSS_BAR_HEIGHT
#define BAR_ROWS (2 * BOSS_BAR_HEIGHT)
#define LABEL_HEIGHT 10
#define ENGINES_MAX 2
#define ENGINE_WIDTH 32
#define SHOT_ROWS 16
/* In data/boss_ui.bm, below the bar without a name */
#define CHECK_Y_IN_UI BAR_ROWS
#define CHECK_WIDTH 144
#define CHECK_HEIGHT 18
/* Below the module, out of the way of everything ahead */
#define CHECK_Y (PLAY_HEIGHT - CHECK_HEIGHT - 1)
/* Beside it in the sheet, for a passage the large letters do not fit in */
#define CHECK_SMALL_WIDTH 80
#define CHECK_SMALL_HEIGHT 9

/*
 * The layout of a boss's sheet, a .lay file: the row below the lowest pixel of
 * every column of the body, the count of the pieces, for every pose the bits of
 * the pieces it lays over the body, those of the damaged poses in addition, and
 * the rectangles: the fixed ones below, then the pieces.
 */
typedef enum tBossRect {
	RECT_SHOT, /* two pictures of 16x16, at the left edge of the sheet */
	RECT_BODY,
	RECT_NAME, /* of the health bar */
	RECT_WARNING,
	RECT_LABELS, /* the two of the bonus */
	RECT_ENGINE, /* ENGINES_MAX, those not there of no width */
	RECT_FIXED = RECT_ENGINE + ENGINES_MAX
} tBossRect;

#define PIECES_MAX 16

typedef struct tRect {
	UBYTE ubX, ubYHigh, ubYLow; /* in the sheet */
	UBYTE ubDx, ubDy;           /* in the body */
	UBYTE ubWidth, ubHeight;
	UBYTE isMasked;             /* its colour 0 leaves what is below */
} tRect;

typedef struct tLayout {
	UBYTE pBottom[BOSS_WIDTH];
	UBYTE ubPieces;
	UBYTE pPoses[POSE_COUNT][2], pDamage[2]; /* high byte first */
	tRect pRects[RECT_FIXED + PIECES_MAX];
} tLayout;

#define PANEL_HEIGHT (2 * LABEL_HEIGHT)
#define PANEL_DIGITS 5
/* Right of the label: a column of space, the digits and two more */
#define PANEL_BESIDE 48
#define SHEET_DIGITS_Y 16 /* in data/hud.bm */

#define SCREEN_WORDS 20
#define WARNING_Y 84
#define PANEL_Y 96
/* The bar's first cell, and the pixels from one cell to the next */
#define CELL_X 86
#define CELL_PITCH 4

/* One boss's pictures */
typedef struct tBossGfx {
	const tBossDef *pDef;
	tBitMap *pFrames; /* put together from the sheet */
	tBitMap *pSheet, *pBar;
	tBitMap *pWarning, *pWarningMask;
	tBitMap *pEngine[ENGINES_MAX], *pEngineMask[ENGINES_MAX];
	tBitMap *pPanel, *pPanelMask;
	UBYTE ubEngines, ubEngineRows, pEngineX[ENGINES_MAX];
	UWORD uwWarningWidth, uwWarningHeight, uwLabelWidth;
	UWORD uwLabelX, uwLabelY, uwShotY;
	UBYTE pBottom[BOSS_WIDTH];
} tBossGfx;

static tBossGfx s_pLoaded[BOSS_GFX_MAX];
static UBYTE s_ubLoaded;
static tBossGfx *s_pGfx; /* that of the sector's boss */
/* What all bosses share: the flame, the bar without a name and the gates' text */
static tBitMap *s_pFlame, *s_pFlameMask, *s_pUi;
static tBitMap *s_pCheck, *s_pCheckMask;
static tBitMap *s_pCheckSmall, *s_pCheckSmallMask;
static UBYTE s_ubFrame;
/* What the bar in each buffer of the layer shows */
static struct {
	UBYTE isShown, ubCells;
} s_pBar[2];

/* Colour 0 is see-through: the mask has all planes set wherever any is */
static tBitMap *createMask(const tBitMap *pPicture) {
	UWORD uwBytes = bitmapGetByteWidth(pPicture);
	tBitMap *pMask = bitmapCreate(
		uwBytes * 8, pPicture->Rows, PLAYFIELD_BPP, BMF_CLEAR | BMF_INTERLEAVED
	);
	blitWait();
	for(UWORD y = 0; y < pPicture->Rows; ++y) {
		ULONG ulOffset = y * pPicture->BytesPerRow;
		for(UWORD x = 0; x < uwBytes; ++x) {
			UBYTE ubAny = 0;
			for(UBYTE p = 0; p < PLAYFIELD_BPP; ++p) {
				ubAny |= pPicture->Planes[p][ulOffset + x];
			}
			for(UBYTE p = 0; p < PLAYFIELD_BPP; ++p) {
				pMask->Planes[p][ulOffset + x] = ubAny;
			}
		}
	}
	return pMask;
}

/* A piece of the sheet of small pictures as a bitmap of its own */
static tBitMap *createPiece(
	const tBitMap *pUi, UWORD uwX, UWORD uwY, UWORD uwWidth, UWORD uwHeight
) {
	tBitMap *pPiece = bitmapCreate(
		uwWidth, uwHeight, PLAYFIELD_BPP, BMF_CLEAR | BMF_INTERLEAVED
	);
	blitCopyAligned(pUi, uwX, uwY, pPiece, 0, 0, uwWidth, uwHeight);
	blitWait();
	return pPiece;
}

static void loadShared(void) {
	s_pFlame = bitmapCreateFromFd(dataOpen("data/flame.bm"), 0);
	s_pFlameMask = createMask(s_pFlame);
	s_pUi = bitmapCreateFromFd(dataOpen("data/boss_ui.bm"), 0);
	s_pCheck = createPiece(s_pUi, 0, CHECK_Y_IN_UI, CHECK_WIDTH, CHECK_HEIGHT);
	s_pCheckMask = createMask(s_pCheck);
	s_pCheckSmall = createPiece(
		s_pUi, CHECK_WIDTH, CHECK_Y_IN_UI, CHECK_SMALL_WIDTH, CHECK_SMALL_HEIGHT
	);
	s_pCheckSmallMask = createMask(s_pCheckSmall);
}

static UWORD getRectY(const tRect *pRect) {
	return pRect->ubYHigh << 8 | pRect->ubYLow;
}

/* A rectangle of the sheet, over the body whose left top is at (MARGIN, uwY) */
static void layPiece(
	const tBitMap *pSheet, const tBitMap *pMask, const tRect *pRect,
	tBitMap *pFrames, UWORD uwY
) {
	if(pRect->isMasked) {
		blitCopyMask(
			pSheet, pRect->ubX, getRectY(pRect), pFrames, MARGIN + pRect->ubDx,
			uwY + pRect->ubDy, pRect->ubWidth, pRect->ubHeight, pMask->Planes[0]
		);
	}
	else {
		blitCopy(
			pSheet, pRect->ubX, getRectY(pRect), pFrames, MARGIN + pRect->ubDx,
			uwY + pRect->ubDy, pRect->ubWidth, pRect->ubHeight, MINTERM_COOKIE
		);
	}
}

/* Every pose, intact and damaged, one below another with empty margins */
static tBitMap *createFrames(const tBitMap *pSheet, const tLayout *pLayout) {
	tBitMap *pFrames = bitmapCreate(
		BODY_WIDTH, FRAME_COUNT * BODY_ROWS, PLAYFIELD_BPP,
		BMF_CLEAR | BMF_INTERLEAVED
	);
	tBitMap *pMask = createMask(pSheet);
	UWORD uwDamage = pLayout->pDamage[0] << 8 | pLayout->pDamage[1];
	for(UBYTE ubFrame = 0; ubFrame < FRAME_COUNT; ++ubFrame) {
		UBYTE ubPose = ubFrame % POSE_COUNT;
		UWORD uwPieces = pLayout->pPoses[ubPose][0] << 8 | pLayout->pPoses[ubPose][1];
		if(ubFrame >= POSE_COUNT) {
			uwPieces |= uwDamage;
		}
		UWORD uwY = ubFrame * BODY_ROWS + MARGIN;
		layPiece(pSheet, pMask, &pLayout->pRects[RECT_BODY], pFrames, uwY);
		for(UBYTE i = 0; i < pLayout->ubPieces; ++i) {
			if(uwPieces & BV(i)) {
				layPiece(pSheet, pMask, &pLayout->pRects[RECT_FIXED + i], pFrames, uwY);
			}
		}
	}
	blitWait();
	bitmapDestroy(pMask);
	return pFrames;
}

void bossGfxLoad(const tBossDef *pDef) {
	for(UBYTE i = 0; i < s_ubLoaded; ++i) {
		if(s_pLoaded[i].pDef == pDef) {
			return;
		}
	}
	if(s_ubLoaded >= BOSS_GFX_MAX) {
		return;
	}
	tFile *pFile = dataOpen(pDef->sGfx.szLayout);
	if(!pFile) {
		return;
	}
	static tLayout sLayout;
	fileReadBytes(pFile, (UBYTE *)&sLayout, sizeof(sLayout));
	fileClose(pFile);
	if(!s_ubLoaded) {
		loadShared();
	}
	tBossGfx *pGfx = &s_pLoaded[s_ubLoaded];
	pGfx->pDef = pDef;
	memcpy(pGfx->pBottom, sLayout.pBottom, sizeof(pGfx->pBottom));
	tBitMap *pSheet = bitmapCreateFromFd(dataOpen(pDef->sGfx.szParts), 0);
	pGfx->pSheet = pSheet;
	pGfx->pFrames = createFrames(pSheet, &sLayout);

	pGfx->pBar = createPiece(s_pUi, 0, 0, SCREEN_WORDS * 16, BAR_ROWS);
	const tRect *pName = &sLayout.pRects[RECT_NAME];
	for(UBYTE i = 0; i < 2; ++i) {
		blitCopyAligned(
			pSheet, pName->ubX, getRectY(pName), pGfx->pBar, 0, i * BOSS_BAR_HEIGHT,
			pName->ubWidth, pName->ubHeight
		);
	}
	blitWait();

	const tRect *pWarning = &sLayout.pRects[RECT_WARNING];
	pGfx->uwWarningWidth = pWarning->ubWidth;
	pGfx->uwWarningHeight = pWarning->ubHeight;
	pGfx->pWarning = createPiece(
		pSheet, pWarning->ubX, getRectY(pWarning), pWarning->ubWidth, pWarning->ubHeight
	);
	pGfx->pWarningMask = createMask(pGfx->pWarning);
	pGfx->uwShotY = getRectY(&sLayout.pRects[RECT_SHOT]);

	pGfx->ubEngines = 0;
	for(UBYTE i = 0; i < ENGINES_MAX; ++i) {
		const tRect *pRect = &sLayout.pRects[RECT_ENGINE + i];
		if(!pRect->ubWidth) {
			continue;
		}
		pGfx->pEngineX[i] = pRect->ubDx;
		pGfx->ubEngineRows = pRect->ubHeight;
		pGfx->pEngine[i] = createPiece(
			pSheet, pRect->ubX, getRectY(pRect), ENGINE_WIDTH, pRect->ubHeight
		);
		pGfx->pEngineMask[i] = createMask(pGfx->pEngine[i]);
		++pGfx->ubEngines;
	}

	/* The bonus is a black box: all of it is solid */
	const tRect *pLabels = &sLayout.pRects[RECT_LABELS];
	pGfx->uwLabelX = pLabels->ubX;
	pGfx->uwLabelY = getRectY(pLabels);
	pGfx->uwLabelWidth = pLabels->ubWidth;
	UWORD uwPanelWidth = pGfx->uwLabelWidth + PANEL_BESIDE;
	pGfx->pPanel = bitmapCreate(
		uwPanelWidth, PANEL_HEIGHT, PLAYFIELD_BPP, BMF_CLEAR | BMF_INTERLEAVED
	);
	pGfx->pPanelMask = bitmapCreate(
		uwPanelWidth, PANEL_HEIGHT, PLAYFIELD_BPP, BMF_CLEAR | BMF_INTERLEAVED
	);
	blitRect(pGfx->pPanelMask, 0, 0, uwPanelWidth, PANEL_HEIGHT, PLAYFIELD_COLORS - 1);
	blitWait();
	++s_ubLoaded;
}

void bossGfxDestroy(void) {
	for(UBYTE n = 0; n < s_ubLoaded; ++n) {
		tBossGfx *pGfx = &s_pLoaded[n];
		bitmapDestroy(pGfx->pFrames);
		bitmapDestroy(pGfx->pSheet);
		bitmapDestroy(pGfx->pBar);
		bitmapDestroy(pGfx->pWarning);
		bitmapDestroy(pGfx->pWarningMask);
		for(UBYTE i = 0; i < pGfx->ubEngines; ++i) {
			bitmapDestroy(pGfx->pEngine[i]);
			bitmapDestroy(pGfx->pEngineMask[i]);
		}
		bitmapDestroy(pGfx->pPanel);
		bitmapDestroy(pGfx->pPanelMask);
	}
	if(s_ubLoaded) {
		bitmapDestroy(s_pFlame);
		bitmapDestroy(s_pFlameMask);
		bitmapDestroy(s_pUi);
		bitmapDestroy(s_pCheck);
		bitmapDestroy(s_pCheckMask);
		bitmapDestroy(s_pCheckSmall);
		bitmapDestroy(s_pCheckSmallMask);
	}
	s_ubLoaded = 0;
}

void bossGfxSelect(const tBossDef *pDef) {
	for(UBYTE i = 0; i < s_ubLoaded; ++i) {
		if(s_pLoaded[i].pDef == pDef) {
			s_pGfx = &s_pLoaded[i];
		}
	}
}

const UBYTE *bossGfxGetBottom(void) {
	return s_pGfx->pBottom;
}

const tBitMap *bossGfxGetShotSheet(UWORD *pY) {
	*pY = s_pGfx->uwShotY;
	return s_pGfx->pSheet;
}

void bossGfxReset(void) {
	layerReset();
	amikaGfxReset();
	s_pBar[0].isShown = s_pBar[1].isShown = 0;
}

static void drawDigit(const tBitMap *pSheet, UWORD uwByteX, UWORD uwY, UBYTE ubDigit) {
	tBitMap *pPanel = s_pGfx->pPanel;
	for(UBYTE p = 0; p < PLAYFIELD_BPP; ++p) {
		const UBYTE *pFrom = (const UBYTE *)pSheet->Planes[p] +
			SHEET_DIGITS_Y * pSheet->BytesPerRow + ubDigit;
		UBYTE *pTo = (UBYTE *)pPanel->Planes[p] + uwY * pPanel->BytesPerRow + uwByteX;
		for(UBYTE y = 0; y < 8; ++y) {
			*pTo = *pFrom;
			pFrom += pSheet->BytesPerRow;
			pTo += pPanel->BytesPerRow;
		}
	}
}

void bossGfxSetBonus(const tBitMap *pHudSheet, ULONG ulVictory, ULONG ulEnergy) {
	const ULONG pValues[2] = {ulVictory, ulEnergy};
	UWORD uwLabelWidth = s_pGfx->uwLabelWidth;
	/* The HUD's black, colour 11 */
	blitRect(s_pGfx->pPanel, 0, 0, uwLabelWidth + PANEL_BESIDE, PANEL_HEIGHT, 11);
	for(UBYTE i = 0; i < 2; ++i) {
		blitCopyAligned(
			s_pGfx->pSheet, s_pGfx->uwLabelX, s_pGfx->uwLabelY + i * LABEL_HEIGHT,
			s_pGfx->pPanel, 0,
			i * LABEL_HEIGHT, uwLabelWidth, LABEL_HEIGHT
		);
	}
	blitWait();
	for(UBYTE i = 0; i < 2; ++i) {
		UBYTE pDigits[SCORE_DIGITS];
		scoreDigits(pValues[i], pDigits);
		UBYTE isStarted = 0;
		for(UBYTE n = 0; n < PANEL_DIGITS; ++n) {
			UBYTE ubDigit = pDigits[SCORE_DIGITS - PANEL_DIGITS + n];
			isStarted |= ubDigit || n == PANEL_DIGITS - 1;
			if(isStarted) {
				drawDigit(pHudSheet, uwLabelWidth / 8 + 1 + n, i * LABEL_HEIGHT + 1, ubDigit);
			}
		}
	}
}

static const UBYTE *getRow(const tBitMap *pBitmap, UWORD uwRow) {
	return pBitmap->Planes[0] + (ULONG)uwRow * pBitmap->BytesPerRow;
}

void bossGfxBegin(void) {
	tLayerCopy pCopies[2];
	UBYTE ubCount = 0;
	++s_ubFrame;
	WORD wX = bossGetX(), wY = bossGetY();
	UWORD uwFlame = bossGetFlameRows();
	const tBossGfx *pGfx = s_pGfx;
	const tBossDef *pDef = pGfx->pDef;
	WORD wFlameX = wX + pDef->ubCoreX - FLAME_WIDTH / 2;
	WORD wFlameY = wY + pDef->ubMouthY;
	UWORD uwPicture = (s_ubFrame >> 3) & 1 ? BOSS_FLAME_ROWS : 0;
	/* Rows of the flame over the body, then those below the body's picture */
	UWORD uwTop = wY - MARGIN + BODY_ROWS - wFlameY;

	if(bossIsVisible()) {
		UWORD uwFrame = bossGetPose() + (bossIsDamaged() ? POSE_COUNT : 0);
		pCopies[ubCount++] = (tLayerCopy){
			.pSrc = getRow(pGfx->pFrames, uwFrame * BODY_ROWS), .uwSrcWords = BODY_WORDS,
			.wX = wX - MARGIN, .wY = wY - MARGIN, .uwHeight = BODY_ROWS,
			.ubMargin = MARGIN
		};
	}
	if(uwFlame > uwTop) {
		WORD wRestY = wFlameY + uwTop;
		UWORD uwHeight = MIN(uwFlame - uwTop, (UWORD)(PLAY_HEIGHT - wRestY));
		pCopies[ubCount++] = (tLayerCopy){
			.pSrc = getRow(s_pFlame, uwPicture + uwTop), .uwSrcWords = FLAME_WORDS,
			.wX = wFlameX, .wY = wRestY, .uwHeight = uwHeight
		};
	}
	layerBegin(pCopies, ubCount);

	if(uwFlame) {
		layerDrawWide(
			getRow(s_pFlame, uwPicture), getRow(s_pFlameMask, uwPicture),
			FLAME_WORDS,
			wFlameX, wFlameY, MIN(uwFlame, uwTop)
		);
	}
	/* The nozzles flicker */
	if(bossIsVisible() && wY >= 0 && (s_ubFrame & 4)) {
		for(UBYTE i = 0; i < pGfx->ubEngines; ++i) {
			layerDraw(
				pGfx->pEngine[i]->Planes[0], pGfx->pEngineMask[i]->Planes[0],
				wX + pGfx->pEngineX[i], wY, pGfx->ubEngineRows
			);
		}
	}
}

/*
 * Draws the words uwFirst..uwLast of the bar with the cells left of pixel
 * uwEdge full
 */
static void drawBar(UWORD uwEdge, UWORD uwFirst, UWORD uwLast) {
	const UBYTE *pFull = getRow(s_pGfx->pBar, 0);
	const UBYTE *pEmpty = getRow(s_pGfx->pBar, UI_EMPTY_Y);
	UWORD uwEdgeWord = uwEdge >> 4;
	layerPanelCopy(
		pEmpty, SCREEN_WORDS, uwFirst, uwLast - uwFirst + 1, BOSS_BAR_HEIGHT,
		0xFFFF, 0xFFFF
	);
	if(uwEdgeWord > uwFirst) {
		layerPanelCopy(
			pFull, SCREEN_WORDS, uwFirst, MIN(uwEdgeWord, uwLast + 1) - uwFirst,
			BOSS_BAR_HEIGHT, 0xFFFF, 0xFFFF
		);
	}
	if((uwEdge & 15) && uwEdgeWord >= uwFirst && uwEdgeWord <= uwLast) {
		UWORD uwMask = 0xFFFF << (16 - (uwEdge & 15));
		layerPanelCopy(
			pFull, SCREEN_WORDS, uwEdgeWord, 1, BOSS_BAR_HEIGHT, uwMask, uwMask
		);
	}
}

static void updateBar(void) {
	UBYTE ubBuffer = layerGetBack();
	if(!bossIsBarShown()) {
		if(s_pBar[ubBuffer].isShown) {
			layerPanelCopy(0, 0, 0, SCREEN_WORDS, BOSS_BAR_HEIGHT, 0, 0);
			s_pBar[ubBuffer].isShown = 0;
		}
		return;
	}
	UBYTE ubCells = bossGetBarCells();
	UWORD uwEdge = CELL_X + CELL_PITCH * ubCells;
	if(!s_pBar[ubBuffer].isShown || layerIsTouched(BOSS_BAR_HEIGHT)) {
		drawBar(uwEdge, 0, SCREEN_WORDS - 1);
	}
	else if(ubCells != s_pBar[ubBuffer].ubCells) {
		/* Only the words between the old edge and the new one */
		UWORD uwOld = CELL_X + CELL_PITCH * s_pBar[ubBuffer].ubCells;
		drawBar(uwEdge, MIN(uwOld, uwEdge) >> 4, MAX(uwOld, uwEdge) >> 4);
	}
	s_pBar[ubBuffer].isShown = 1;
	s_pBar[ubBuffer].ubCells = ubCells;
}

/*
 * In the middle of the passage at the gate, which the flight has just been
 * through, so clear of the rock: in smaller letters where it is narrow
 */
static void drawCheckpoint(void) {
	const tGate *pGate = gatesGet(gatesCheckpoint());
	UWORD uwPassage = pGate->ubWidth * TUNNEL_TILE_SIZE;
	WORD wMiddle = pGate->ubLeft * TUNNEL_TILE_SIZE + uwPassage / 2;
	if(uwPassage >= CHECK_WIDTH) {
		layerDrawWide(
			s_pCheck->Planes[0], s_pCheckMask->Planes[0], CHECK_WIDTH / 16,
			wMiddle - CHECK_WIDTH / 2, CHECK_Y, CHECK_HEIGHT
		);
	}
	else {
		layerDrawWide(
			s_pCheckSmall->Planes[0], s_pCheckSmallMask->Planes[0],
			CHECK_SMALL_WIDTH / 16, wMiddle - CHECK_SMALL_WIDTH / 2,
			CHECK_Y + CHECK_HEIGHT - CHECK_SMALL_HEIGHT, CHECK_SMALL_HEIGHT
		);
	}
}

void bossGfxEnd(void) {
	tBossPhase ePhase = bossGetPhase();
	if(ePhase == BOSS_WARNING && bossGetTimer() % 28 < 20) {
		layerDrawWide(
			s_pGfx->pWarning->Planes[0], s_pGfx->pWarningMask->Planes[0],
			s_pGfx->uwWarningWidth / 16, 160 - s_pGfx->uwWarningWidth / 2, WARNING_Y,
			s_pGfx->uwWarningHeight
		);
	}
	/* A destroyed gate, in the letters of the warning */
	if(gatesCheckpointTimer()) {
		drawCheckpoint();
	}
	if(ePhase == BOSS_BONUS) {
		UWORD uwWidth = s_pGfx->uwLabelWidth + PANEL_BESIDE;
		layerDrawWide(
			s_pGfx->pPanel->Planes[0], s_pGfx->pPanelMask->Planes[0], uwWidth / 16,
			160 - uwWidth / 2, PANEL_Y, PANEL_HEIGHT
		);
	}
	updateBar();
	/*
	 * The strip under the HUD is the bar's while that is shown; after it, as the
	 * bar clears the strip once it has gone
	 */
	amikaGfxDraw(bossIsBarShown());
}

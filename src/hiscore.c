#include "hiscore.h"
#include <string.h>
#include <ace/managers/blit.h>
#include <ace/managers/key.h>
#include <ace/utils/bitmap.h>
#ifdef AUTOPILOT
#include <stdio.h>
#include <ace/managers/timer.h>
#include "autopilot_boss.h"
#endif
#include "nameentry.h"
#include "score.h"
#include "scorefile.h"
#include "scores.h"
#include "textgfx.h"

/* The panel, between the title's logo and PRESS FIRE; 24 characters wide */
#define PANEL_X 64
#define PANEL_Y 60
#define PANEL_WIDTH 192
#define PANEL_HEIGHT 162
/* Of one blit: interleaved, the height is that of all the bitplanes together */
#define BLIT_ROWS 64

#define PICTURE_FRAMES (8 * 50)
#define TABLE_FRAMES (6 * 50)

/* The question in place of PRESS FIRE; x and the width of the kept area in words */
#define PROMPT "ESC AGAIN TO QUIT"
#define PROMPT_WIDTH ((sizeof(PROMPT) - 1) * TEXT_CHAR_WIDTH)
#define PROMPT_X ((320 - PROMPT_WIDTH) / 2)
#define PROMPT_Y 228
/* Inside the patch of PRESS FIRE, which pictureShow() draws over it */
#define LOADING "LOADING"
#define LOADING_X ((320 - (sizeof(LOADING) - 1) * TEXT_CHAR_WIDTH) / 2)
#define PROMPT_AREA_X 80
#define PROMPT_AREA_WIDTH 160

#define ROW_PITCH 11
#define STATUS_Y 148 /* below the table */
#define FIRST_ROW_Y 32
#define COLUMN(x) ((x) * TEXT_CHAR_WIDTH)

typedef enum tColor {
	COLOR_BACK, COLOR_OUTLINE, COLOR_WHITE, COLOR_CYAN, COLOR_GOLD, COLOR_AMBER,
	COLOR_COUNT
} tColor;

static tScores s_sScores;
static tNameEntry s_sEntry;
static ULONG s_ulScore;
static UWORD s_uwSector;
static BYTE s_bMarked = -1; /* the place just entered */
static UBYTE s_isUnsaved;

static tPicture *s_pTitle;
static tBitMap *s_pPanel; /* drawn here unseen, then copied to the picture */
static tBitMap *s_pClean; /* the picture under the panel */
static tBitMap *s_pPromptClean, *s_pPrompt;
static UBYTE s_isPrompt;
static UBYTE s_isTable;
static UWORD s_uwFrame;
/* The nearest colours of the title's palette to those of the Game Over text */
static UBYTE s_pColors[COLOR_COUNT];

static UBYTE findColor(const ULONG *pPalette, ULONG ulRgb) {
	UBYTE ubBest = 0;
	ULONG ulBest = 0xFFFFFFFF;
	for(UWORD i = 0; i < 256; ++i) {
		ULONG ulDistance = 0;
		for(UBYTE ubShift = 0; ubShift < 24; ubShift += 8) {
			WORD wDelta = (WORD)((pPalette[i] >> ubShift) & 0xFF) -
				(WORD)((ulRgb >> ubShift) & 0xFF);
			ulDistance += (LONG)wDelta * wDelta;
		}
		if(ulDistance < ulBest) {
			ulBest = ulDistance;
			ubBest = i;
		}
	}
	return ubBest;
}

static void copyPanel(tBitMap *pSrc, UWORD uwSrcX, UWORD uwSrcY,
	tBitMap *pDst, UWORD uwDstX, UWORD uwDstY) {
	for(UWORD y = 0; y < PANEL_HEIGHT; y += BLIT_ROWS) {
		blitCopyAligned(
			pSrc, uwSrcX, uwSrcY + y, pDst, uwDstX, uwDstY + y,
			PANEL_WIDTH, MIN(BLIT_ROWS, PANEL_HEIGHT - y)
		);
	}
}

static void showPanel(void) {
	copyPanel(s_pPanel, 0, 0, s_pTitle->pBuffer->pBack, PANEL_X, PANEL_Y);
}

static void showPicture(void) {
	copyPanel(s_pClean, 0, 0, s_pTitle->pBuffer->pBack, PANEL_X, PANEL_Y);
}

static void print(UWORD uwX, UWORD uwY, const char *szText, tColor eColor) {
	textDraw(
		s_pPanel, uwX, uwY, szText, s_pColors[eColor], s_pColors[COLOR_OUTLINE]
	);
}

static void printCentred(UWORD uwY, const char *szText, tColor eColor) {
	UWORD uwX = (PANEL_WIDTH / TEXT_CHAR_WIDTH - strlen(szText)) / 2;
	print(COLUMN(uwX), uwY, szText, eColor);
}

/*
 * A number right aligned in iWidth characters, or as long as it is for 0. No
 * printf, which would take many blocks of the floppy.
 */
static char *addNumber(char *pOut, ULONG ulValue, UBYTE ubWidth) {
	UBYTE pDigits[SCORE_DIGITS];
	scoreDigits(ulValue, pDigits);
	UBYTE ubFirst = 0;
	while(ubFirst < SCORE_DIGITS - 1 && !pDigits[ubFirst]) {
		++ubFirst;
	}
	for(UBYTE i = SCORE_DIGITS - ubFirst; i < ubWidth; ++i) {
		*pOut++ = ' ';
	}
	while(ubFirst < SCORE_DIGITS) {
		*pOut++ = '0' + pDigits[ubFirst++];
	}
	*pOut = '\0';
	return pOut;
}

static char *addText(char *pOut, const char *szText) {
	while((*pOut = *szText++)) {
		++pOut;
	}
	return pOut;
}

/* A dark ground with a frame, over the whole panel */
static void clearPanel(void) {
	blitRect(s_pPanel, 0, 0, PANEL_WIDTH, PANEL_HEIGHT, s_pColors[COLOR_CYAN]);
	blitRect(
		s_pPanel, 1, 1, PANEL_WIDTH - 2, PANEL_HEIGHT - 2, s_pColors[COLOR_BACK]
	);
}

static void drawTable(void) {
	clearPanel();
	printCentred(6, "BEST SCORES", COLOR_GOLD);
	print(COLUMN(2), 20, "   NAME  SCORE SECTOR", COLOR_CYAN);
	for(UBYTE i = 0; i < SCORES_COUNT; ++i) {
		const tScoreEntry *pEntry = &s_sScores.pEntries[i];
		char szLine[32];
		char *pEnd = addNumber(szLine, i + 1, 2);
		pEnd = addText(pEnd, " ");
		pEnd = addText(pEnd, pEntry->szName);
		pEnd = addText(pEnd, "  ");
		pEnd = addNumber(pEnd, pEntry->ulScore, 6);
		pEnd = addText(pEnd, "  ");
		addNumber(pEnd, pEntry->uwSector, 3);
		tColor eColor = i == s_bMarked ? COLOR_GOLD : COLOR_WHITE;
		print(COLUMN(2), FIRST_ROW_Y + i * ROW_PITCH, szLine, eColor);
		if(i == s_bMarked) {
			print(COLUMN(1), FIRST_ROW_Y + i * ROW_PITCH, "-", COLOR_GOLD);
			print(COLUMN(22), FIRST_ROW_Y + i * ROW_PITCH, "-", COLOR_GOLD);
		}
	}
	if(s_isUnsaved) {
		printCentred(STATUS_Y, "NOT SAVED", COLOR_AMBER);
	}
}

/* The three letters, the one at the cursor between arrows */
#define ENTRY_X 9
#define ENTRY_Y 80

static void drawLetters(void) {
	for(UBYTE i = 0; i < SCORES_NAME_LENGTH; ++i) {
		UWORD uwX = COLUMN(ENTRY_X + 2 * i);
		UBYTE isCursor = i == s_sEntry.ubPos;
		blitRect(
			s_pPanel, uwX, ENTRY_Y - 12, TEXT_CHAR_WIDTH, TEXT_HEIGHT + 24,
			s_pColors[COLOR_BACK]
		);
		char szChar[2] = {s_sEntry.szName[i], '\0'};
		print(uwX, ENTRY_Y, szChar, isCursor ? COLOR_GOLD : COLOR_WHITE);
		if(isCursor) {
			print(uwX, ENTRY_Y - 12, TEXT_ARROW_UP, COLOR_CYAN);
			print(uwX, ENTRY_Y + 12, TEXT_ARROW_DOWN, COLOR_CYAN);
		}
		else {
			print(uwX, ENTRY_Y + 12, "-", COLOR_CYAN);
		}
	}
}

static void drawEntry(void) {
	clearPanel();
	printCentred(10, "A NEW BEST SCORE", COLOR_GOLD);
	char szLine[32];
	char *pEnd = addText(szLine, "SCORE ");
	pEnd = addNumber(pEnd, s_ulScore, 0);
	pEnd = addText(pEnd, "   SECTOR ");
	addNumber(pEnd, s_uwSector, 0);
	printCentred(28, szLine, COLOR_WHITE);
	printCentred(48, "ENTER YOUR NAME", COLOR_CYAN);
	drawLetters();
	printCentred(118, "UP/DOWN   LETTER", COLOR_CYAN);
	printCentred(132, "FIRE/RIGHT  NEXT", COLOR_CYAN);
	printCentred(146, "LEFT        BACK", COLOR_CYAN);
}

void hiscoreCreate(tPicture *pTitle) {
	s_pTitle = pTitle;
	UBYTE ubDepth = pTitle->pBuffer->pBack->Depth;
	s_pPanel = bitmapCreate(PANEL_WIDTH, PANEL_HEIGHT, ubDepth, BMF_INTERLEAVED);
	s_pClean = bitmapCreate(PANEL_WIDTH, PANEL_HEIGHT, ubDepth, BMF_INTERLEAVED);
	copyPanel(pTitle->pBuffer->pBack, PANEL_X, PANEL_Y, s_pClean, 0, 0);
	s_pPromptClean = bitmapCreate(
		PROMPT_AREA_WIDTH, TEXT_HEIGHT, ubDepth, BMF_INTERLEAVED
	);
	/* A bitmap is a whole number of words wide */
	s_pPrompt = bitmapCreate(
		(PROMPT_WIDTH + 15) & ~15, TEXT_HEIGHT, ubDepth, BMF_INTERLEAVED
	);
	/* Without PRESS FIRE */
	pictureHideBlink(pTitle);
	blitCopyAligned(
		pTitle->pBuffer->pBack, PROMPT_AREA_X, PROMPT_Y, s_pPromptClean, 0, 0,
		PROMPT_AREA_WIDTH, TEXT_HEIGHT
	);
	static const ULONG pWanted[COLOR_COUNT] = {
		[COLOR_BACK] = 0x060816, [COLOR_OUTLINE] = 0x000000,
		[COLOR_WHITE] = 0xFFFFFF, [COLOR_CYAN] = 0xAAE8FF,
		[COLOR_GOLD] = 0xFFD464, [COLOR_AMBER] = 0xD48A38
	};
	for(UBYTE i = 0; i < COLOR_COUNT; ++i) {
		s_pColors[i] = findColor((const ULONG *)pTitle->pVPort->pPalette, pWanted[i]);
	}
	scoreFileLoad(&s_sScores);
}

void hiscoreDestroy(void) {
	bitmapDestroy(s_pPanel);
	bitmapDestroy(s_pClean);
	bitmapDestroy(s_pPromptClean);
	bitmapDestroy(s_pPrompt);
}

UBYTE hiscoreQualifies(ULONG ulScore) {
	return scoresPlace(&s_sScores, ulScore) >= 0;
}

/* Characters typed since the last call; those of the game's keys are ignored */
static UBYTE typeKeys(void) {
	UBYTE isChanged = 0;
	/* Up to the space bar: letters, digits and the keypad */
	for(UBYTE ubKey = 0; ubKey < KEY_SPACE; ++ubKey) {
		if(keyUse(ubKey)) {
			isChanged |= nameEntryType(&s_sEntry, g_pToAscii[ubKey]);
		}
	}
	return isChanged;
}

void hiscoreEntryStart(ULONG ulScore, UWORD uwSector) {
	s_ulScore = ulScore;
	s_uwSector = uwSector;
	/* Keys pressed before do not count */
	typeKeys();
	nameEntryStart(&s_sEntry, s_sScores.szLast);
	drawEntry();
	showPanel();
	pictureShow(s_pTitle);
	pictureHideBlink(s_pTitle);
}

UBYTE hiscoreEntryProcess(const tInput *pInput, UBYTE isFinish) {
	UBYTE ubHeld = 0;
	if(pInput->isUp) {
		ubHeld |= NAME_UP;
	}
	if(pInput->isDown) {
		ubHeld |= NAME_DOWN;
	}
	if(pInput->isRight || pInput->isFire || keyCheck(KEY_RETURN) || keyCheck(KEY_NUMENTER)) {
		ubHeld |= NAME_NEXT;
	}
	if(pInput->isLeft || keyCheck(KEY_BACKSPACE)) {
		ubHeld |= NAME_BACK;
	}
	UBYTE isChanged = typeKeys();
	isChanged |= nameEntryProcess(&s_sEntry, ubHeld);
	if(s_sEntry.isDone || isFinish) {
		s_bMarked = scoresInsert(&s_sScores, s_sEntry.szName, s_ulScore, s_uwSector);
		drawTable();
		showPanel();
		return 1;
	}
	if(isChanged) {
		drawLetters();
		/* Only the letters' rows, quickly done behind the beam */
		blitCopyAligned(
			s_pPanel, 0, ENTRY_Y - 12, s_pTitle->pBuffer->pBack,
			PANEL_X, PANEL_Y + ENTRY_Y - 12, PANEL_WIDTH, TEXT_HEIGHT + 24
		);
	}
	return 0;
}

void hiscoreSave(void) {
	/* A floppy takes a few seconds, see scorefile.c */
	s_isUnsaved = 0;
	drawTable();
	printCentred(STATUS_Y, "SAVING", COLOR_CYAN);
	showPanel();
#ifdef AUTOPILOT
	ULONG ulStart = timerGet();
#endif
	UBYTE isSaved = scoreFileSave(&s_sScores);
#ifdef AUTOPILOT
	char szLine[48];
	sprintf(
		szLine, "scores: saved=%u in %lu vblanks", (UWORD)isSaved, timerGet() - ulStart
	);
	autopilotLog(szLine);
#endif
	s_isUnsaved = !isSaved;
	drawTable();
	showPanel();
}

/* Composed aside: the text is centred between two bytes */
static void drawPrompt(
	const char *szText, UWORD uwX, UWORD uwWidth, UBYTE ubColor
) {
	blitCopy(
		s_pPromptClean, uwX - PROMPT_AREA_X, 0, s_pPrompt, 0, 0,
		uwWidth, TEXT_HEIGHT, MINTERM_COOKIE
	);
	textDraw(s_pPrompt, 0, 0, szText, ubColor, s_pColors[COLOR_OUTLINE]);
	blitCopy(
		s_pPrompt, 0, 0, s_pTitle->pBuffer->pBack, uwX, PROMPT_Y,
		uwWidth, TEXT_HEIGHT, MINTERM_COOKIE
	);
}

void hiscoreLoading(void) {
	pictureHideBlink(s_pTitle);
	drawPrompt(
		LOADING, LOADING_X, (sizeof(LOADING) - 1) * TEXT_CHAR_WIDTH,
		s_pColors[COLOR_WHITE]
	);
}

ULONG hiscoreBest(ULONG ulResult) {
	return scoresBest(&s_sScores, ulResult);
}

void hiscoreQuitPrompt(UBYTE isShown) {
	tBitMap *pBack = s_pTitle->pBuffer->pBack;
	if(isShown) {
		pictureHideBlink(s_pTitle);
		drawPrompt(PROMPT, PROMPT_X, PROMPT_WIDTH, s_pColors[COLOR_GOLD]);
	}
	else if(s_isPrompt) {
		blitCopyAligned(
			s_pPromptClean, 0, 0, pBack, PROMPT_AREA_X, PROMPT_Y,
			PROMPT_AREA_WIDTH, TEXT_HEIGHT
		);
		pictureShowBlink(s_pTitle);
	}
	s_isPrompt = isShown;
}

void hiscoreTitleStart(UBYTE isTable) {
	s_isTable = isTable;
	s_uwFrame = 0;
	if(isTable) {
		drawTable();
		showPanel();
	}
	else {
		s_bMarked = -1;
		showPicture();
	}
}

void hiscoreTitleProcess(void) {
	if(++s_uwFrame < (s_isTable ? TABLE_FRAMES : PICTURE_FRAMES)) {
		return;
	}
	hiscoreTitleStart(!s_isTable);
}

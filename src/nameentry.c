#include "nameentry.h"
#include <string.h>

static const char s_szChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
#define CHAR_COUNT (sizeof(s_szChars) - 1)

uint8_t nameEntryIsChar(char c) {
	return c && strchr(s_szChars, c);
}

void nameEntryStart(tNameEntry *pEntry, const char *szDefault) {
	memcpy(pEntry->szName, szDefault, SCORES_NAME_LENGTH);
	pEntry->szName[SCORES_NAME_LENGTH] = '\0';
	pEntry->ubPos = 0;
	pEntry->isDone = 0;
	pEntry->ubHeld = 0xFF;
	pEntry->ubWait = 0;
}

static void changeChar(tNameEntry *pEntry, uint8_t ubStep) {
	char *pChar = &pEntry->szName[pEntry->ubPos];
	uint8_t ubIndex = strchr(s_szChars, *pChar) - s_szChars;
	ubIndex += ubStep;
	*pChar = s_szChars[ubIndex >= CHAR_COUNT ? ubIndex - CHAR_COUNT : ubIndex];
}

uint8_t nameEntryProcess(tNameEntry *pEntry, uint8_t ubHeld) {
	uint8_t ubNew = ubHeld & ~pEntry->ubHeld;
	pEntry->ubHeld = ubHeld;
	if(pEntry->isDone) {
		return 0;
	}
	uint8_t ubStep = 0;
	uint8_t ubTurn = ubHeld & (NAME_UP | NAME_DOWN);
	if(ubNew & (NAME_UP | NAME_DOWN)) {
		ubStep = ubNew;
		pEntry->ubWait = NAME_REPEAT_DELAY;
	}
	else if(ubTurn && pEntry->ubWait && !--pEntry->ubWait) {
		ubStep = ubTurn;
		pEntry->ubWait = NAME_REPEAT_PERIOD;
	}
	else if(!ubTurn) {
		pEntry->ubWait = 0;
	}
	if(ubStep & NAME_UP) {
		changeChar(pEntry, 1);
		return 1;
	}
	if(ubStep & NAME_DOWN) {
		changeChar(pEntry, CHAR_COUNT - 1);
		return 1;
	}
	if(ubNew & NAME_NEXT) {
		if(pEntry->ubPos < SCORES_NAME_LENGTH - 1) {
			++pEntry->ubPos;
		}
		else {
			pEntry->isDone = 1;
		}
		return 1;
	}
	if((ubNew & NAME_BACK) && pEntry->ubPos) {
		--pEntry->ubPos;
		return 1;
	}
	return 0;
}

uint8_t nameEntryType(tNameEntry *pEntry, char c) {
	if(c >= 'a' && c <= 'z') {
		c += 'A' - 'a';
	}
	/* The space key moves on instead, see NAME_NEXT */
	if(pEntry->isDone || c == ' ' || !nameEntryIsChar(c)) {
		return 0;
	}
	pEntry->szName[pEntry->ubPos] = c;
	if(pEntry->ubPos < SCORES_NAME_LENGTH - 1) {
		++pEntry->ubPos;
	}
	return 1;
}

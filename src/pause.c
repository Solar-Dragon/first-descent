#include "pause.h"

#define MENU_HELD (PAUSE_UP | PAUSE_DOWN | PAUSE_FIRE)

void pauseReset(tPause *pPause) {
	*pPause = (tPause){0};
}

tPauseEvent pauseUpdate(
	tPause *pPause, uint8_t ubInput, uint8_t isAllowed, uint32_t ulNow
) {
	uint8_t ubNew = ubInput & ~pPause->ubHeld;
	pPause->ubHeld = ubInput & (MENU_HELD | PAUSE_FIRE2);
	/*
	 * A second button which reads as pressed from the start, as it may with a
	 * joystick which has none, does nothing.
	 */
	uint8_t isFire2 = (ubInput & PAUSE_FIRE2) && pPause->isFire2Free;
	pPause->isFire2Free = !(ubInput & PAUSE_FIRE2);

	if(!pPause->isPaused) {
		if(
			!isAllowed ||
			!((ubInput & (PAUSE_ESCAPE | PAUSE_P | PAUSE_KEY)) || isFire2)
		) {
			return PAUSE_NOTHING;
		}
		pPause->isPaused = 1;
		pPause->isQuitChosen = 0;
		pPause->isEscaped = (ubInput & PAUSE_ESCAPE) != 0;
		pPause->ulEscape = ulNow;
		return PAUSE_BEGIN;
	}

	if(ubInput & PAUSE_ESCAPE) {
		/* The first of the pause never leaves it, however it began */
		uint8_t isQuit = pPause->isEscaped &&
			ulNow - pPause->ulEscape >= ESCAPE_GAP_VBLANKS;
		pPause->isEscaped = 1;
		pPause->ulEscape = ulNow;
		if(isQuit) {
			pPause->isPaused = 0;
			return PAUSE_QUIT;
		}
	}
	if((ubInput & PAUSE_P) || isFire2 || (ubNew & PAUSE_FIRE)) {
		uint8_t isQuit = pPause->isQuitChosen && !(ubInput & PAUSE_P) && !isFire2;
		pPause->isPaused = 0;
		pPause->ubBlocked = MENU_HELD;
		return isQuit ? PAUSE_QUIT : PAUSE_RESUME;
	}
	uint8_t isQuitChosen = pPause->isQuitChosen;
	if(ubNew & PAUSE_UP) {
		isQuitChosen = 0;
	}
	else if(ubNew & PAUSE_DOWN) {
		isQuitChosen = 1;
	}
	if(isQuitChosen == pPause->isQuitChosen) {
		return PAUSE_NOTHING;
	}
	pPause->isQuitChosen = isQuitChosen;
	return PAUSE_SELECT;
}

uint8_t pauseFilter(tPause *pPause, uint8_t ubInput) {
	pPause->ubBlocked &= ubInput;
	return ubInput & ~pPause->ubBlocked;
}

uint8_t escapeCounts(uint32_t *pLast, uint32_t ulNow) {
	uint8_t isCounted = ulNow - *pLast >= ESCAPE_GAP_VBLANKS;
	*pLast = ulNow;
	return isCounted;
}

tPromptEvent quitPromptUpdate(
	tQuitPrompt *pPrompt, uint8_t isEscape, uint32_t ulNow
) {
	uint8_t isAsking = pPrompt->isShown &&
		ulNow - pPrompt->ulShown < QUIT_PROMPT_VBLANKS;
	if(isEscape) {
		uint8_t isQuit = isAsking && ulNow - pPrompt->ulEscape >= ESCAPE_GAP_VBLANKS;
		pPrompt->ulEscape = ulNow;
		if(isAsking) {
			return isQuit ? PROMPT_QUIT : PROMPT_NOTHING;
		}
		pPrompt->isShown = 1;
		pPrompt->ulShown = ulNow;
		return PROMPT_SHOW;
	}
	if(pPrompt->isShown && !isAsking) {
		pPrompt->isShown = 0;
		return PROMPT_HIDE;
	}
	return PROMPT_NOTHING;
}

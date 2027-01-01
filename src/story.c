#include "story.h"
#include "pause.h"

static const char *const s_pLines[STORY_SCREENS][STORY_LINES] = {
	{"2347. KEPLER-186. THE MINES", "OF VERIDIA HAVE GONE SILENT."},
	{"SOMETHING IS MOVING BELOW.", "THEY CALL IT THE VOIDBORN."},
	{"ONE MECH. ONE WAY DOWN.", "THIS IS THE FIRST DESCENT."},
	{"THIS WAS ONLY THE GATE.", "GO DEEPER."}
};

const char *storyLine(uint8_t ubScreen, uint8_t ubLine) {
	return s_pLines[ubScreen][ubLine];
}

static void showScreen(tStory *pStory, uint8_t ubScreen) {
	pStory->ubScreen = ubScreen;
	pStory->uwFrames = 0;
	pStory->isFireFree = 0;
}

void storyStart(tStory *pStory, uint8_t ubFirst, uint8_t ubLast) {
	pStory->ubLast = ubLast;
	showScreen(pStory, ubFirst);
}

tStoryEvent storyUpdate(tStory *pStory, uint8_t ubInput) {
	if(ubInput & PAUSE_ESCAPE) {
		return STORY_END;
	}
	uint8_t isFire = (ubInput & PAUSE_FIRE) != 0;
	uint8_t isPress = (isFire && pStory->isFireFree) ||
		(ubInput & (PAUSE_P | PAUSE_KEY));
	pStory->isFireFree = !isFire;
	if(pStory->uwFrames < STORY_SCREEN_FRAMES) {
		++pStory->uwFrames;
	}
	if(
		pStory->uwFrames < STORY_SCREEN_FRAMES &&
		!(isPress && pStory->uwFrames > STORY_MIN_FRAMES)
	) {
		return STORY_NOTHING;
	}
	if(pStory->ubScreen >= pStory->ubLast) {
		return STORY_END;
	}
	showScreen(pStory, pStory->ubScreen + 1);
	return STORY_NEXT;
}

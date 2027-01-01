/*
 * Host test of the story's screens: the approved words, a press and the time
 * which advance them, fire held from before, and Escape.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/pause.h"
#include "../src/story.h"
#include "../src/unpack.h"

static tStory s_sStory;
static int s_iChecks;

static void check(int isTrue, const char *szWhat, int iValue) {
	++s_iChecks;
	if(!isTrue) {
		printf("FAIL: %s (%d)\n", szWhat, iValue);
		exit(1);
	}
}

/* So many frames of the same controls, none of which may do anything */
static void quiet(uint8_t ubInput, int iFrames) {
	for(int i = 0; i < iFrames; ++i) {
		check(storyUpdate(&s_sStory, ubInput) == STORY_NOTHING, "early event", i);
	}
}

static void testWords(void) {
	static const char *pApproved[STORY_SCREENS] = {
		"2347. KEPLER-186. THE MINES OF VERIDIA HAVE GONE SILENT.",
		"SOMETHING IS MOVING BELOW. THEY CALL IT THE VOIDBORN.",
		"ONE MECH. ONE WAY DOWN. THIS IS THE FIRST DESCENT.",
		"THIS WAS ONLY THE GATE. GO DEEPER."
	};
	for(int i = 0; i < STORY_SCREENS; ++i) {
		char szText[100];
		snprintf(szText, sizeof(szText), "%s %s", storyLine(i, 0), storyLine(i, 1));
		check(!strcmp(szText, pApproved[i]), "wording", i);
		for(int j = 0; j < STORY_LINES; ++j) {
			check(strlen(storyLine(i, j)) <= 320 / 8 - 2 /* textgfx.h cells */, "line too long", i);
		}
	}
}

/* Fire held from before, over whole screens, which go by their time alone */
static void testHeldFire(void) {
	storyStart(&s_sStory, 0, STORY_INTRO_LAST);
	for(int i = 0; i <= STORY_INTRO_LAST; ++i) {
		check(s_sStory.ubScreen == i, "screen", i);
		quiet(PAUSE_FIRE, STORY_SCREEN_FRAMES - 1);
		check(
			storyUpdate(&s_sStory, PAUSE_FIRE) ==
			(i < STORY_INTRO_LAST ? STORY_NEXT : STORY_END), "by time", i
		);
	}
}

static void testPress(void) {
	storyStart(&s_sStory, 0, STORY_INTRO_LAST);
	quiet(PAUSE_FIRE, 100);
	quiet(0, 1);
	check(storyUpdate(&s_sStory, PAUSE_FIRE) == STORY_NEXT, "released, pressed", 0);
	/* Still held: nothing on the next screen */
	quiet(PAUSE_FIRE, 100);
	quiet(0, 20);
	check(storyUpdate(&s_sStory, PAUSE_KEY) == STORY_NEXT, "a key", 1);
	/* Too soon after the screen appeared */
	quiet(0, 1);
	quiet(PAUSE_FIRE, 1);
	quiet(PAUSE_KEY, 1);
	quiet(0, STORY_MIN_FRAMES);
	check(storyUpdate(&s_sStory, PAUSE_P) == STORY_END, "P on the last", 2);
	/* Up, down and the second button do nothing */
	storyStart(&s_sStory, STORY_AFTER_BOSS, STORY_AFTER_BOSS);
	quiet(PAUSE_UP | PAUSE_DOWN | PAUSE_FIRE2, 50);
	check(storyUpdate(&s_sStory, PAUSE_FIRE) == STORY_END, "screen 4", 3);
}

static void testEscape(void) {
	for(int i = 0; i < STORY_SCREENS; ++i) {
		storyStart(&s_sStory, i, i < STORY_AFTER_BOSS ? STORY_INTRO_LAST : i);
		check(storyUpdate(&s_sStory, PAUSE_ESCAPE) == STORY_END, "Escape skips all", i);
	}
}

/* The packed pictures give a whole 320x144 in 5 planes, and use all of the file */
static void testPictures(void) {
	static uint8_t pPacked[40000], pOut[40 * 5 * 144 + 2];
	for(int i = 1; i <= STORY_SCREENS; ++i) {
		char szPath[32];
		snprintf(szPath, sizeof(szPath), "../res/story%d.pk", i);
		FILE *pFile = fopen(szPath, "rb");
		check(pFile != 0, "no picture", i);
		size_t uSize = fread(pPacked, 1, sizeof(pPacked), pFile);
		fclose(pFile);
		pOut[sizeof(pOut) - 2] = 0xA5;
		check(unpack(pPacked, pOut, sizeof(pOut) - 2) == uSize, "packed size", i);
		check(pOut[sizeof(pOut) - 2] == 0xA5, "written past the end", i);
	}
}

int main(void) {
	testWords();
	testHeldFire();
	testPress();
	testEscape();
	testPictures();
	printf("story: %d checks OK\n", s_iChecks);
	return 0;
}

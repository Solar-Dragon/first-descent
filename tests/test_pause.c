/*
 * Host test of the pause's and the title's decisions: the timing of the second
 * Escape, mashing and holding it, the menu with one button, the second button
 * and what of the held controls the flight gets back.
 */
#include <stdio.h>
#include <stdlib.h>
#include "../src/pause.h"

static tPause s_sPause;
static tQuitPrompt s_sPrompt;
static uint32_t s_ulNow;
static int s_iChecks;

static void check(int isTrue, const char *szWhat, int iValue) {
	++s_iChecks;
	if(!isTrue) {
		printf("FAIL: %s (%d)\n", szWhat, iValue);
		exit(1);
	}
}

/* One frame of the flight or the pause */
static tPauseEvent frame(uint8_t ubInput) {
	return pauseUpdate(&s_sPause, ubInput, 1, ++s_ulNow);
}

/* Frames with nothing new pressed, none of which may do anything */
static void idle(int iFrames) {
	while(iFrames--) {
		check(frame(0) == PAUSE_NOTHING, "idle frame did something", (int)s_ulNow);
	}
}

static void start(void) {
	pauseReset(&s_sPause);
	s_ulNow = 1000;
}

static void testEscape(void) {
	for(int iGap = 1; iGap <= 60; ++iGap) {
		start();
		check(frame(PAUSE_ESCAPE) == PAUSE_BEGIN, "Escape pauses", iGap);
		idle(iGap - 1);
		tPauseEvent eEvent = frame(PAUSE_ESCAPE);
		check(
			eEvent == (iGap >= ESCAPE_GAP_VBLANKS ? PAUSE_QUIT : PAUSE_NOTHING),
			"second Escape by its gap", iGap
		);
	}
	/* Mashing, however long, at any pace faster than the gap */
	for(int iGap = 1; iGap < ESCAPE_GAP_VBLANKS; ++iGap) {
		start();
		check(frame(PAUSE_ESCAPE) == PAUSE_BEGIN, "mashing pauses", iGap);
		for(int i = 0; i < 1000; ++i) {
			idle(iGap - 1);
			check(frame(PAUSE_ESCAPE) == PAUSE_NOTHING, "mashing leaves", iGap);
		}
		check(s_sPause.isPaused, "still paused", iGap);
		idle(ESCAPE_GAP_VBLANKS - 1);
		check(frame(PAUSE_ESCAPE) == PAUSE_QUIT, "then quits after a rest", iGap);
	}
	/* Held is one press: the input has it in one frame only */
	start();
	frame(PAUSE_ESCAPE);
	idle(100000);
	check(s_sPause.isPaused, "a long pause lasts", 0);
	/* Paused by another key, one Escape only arms */
	static const uint8_t pOthers[] = {PAUSE_P, PAUSE_KEY};
	for(int i = 0; i < 2; ++i) {
		start();
		check(frame(pOthers[i]) == PAUSE_BEGIN, "key pauses", i);
		idle(200);
		check(frame(PAUSE_ESCAPE) == PAUSE_NOTHING, "first Escape of the pause", i);
		idle(ESCAPE_GAP_VBLANKS);
		check(frame(PAUSE_ESCAPE) == PAUSE_QUIT, "second Escape of the pause", i);
	}
}

static void testMenu(void) {
	/* One button: down, fire quits; fire alone continues */
	start();
	frame(PAUSE_KEY);
	idle(3);
	check(frame(PAUSE_FIRE) == PAUSE_RESUME, "fire continues", 0);

	start();
	frame(PAUSE_KEY);
	check(frame(PAUSE_DOWN) == PAUSE_SELECT, "down selects quit", 0);
	check(frame(PAUSE_DOWN) == PAUSE_NOTHING, "held down", 0);
	check(frame(0) == PAUSE_NOTHING, "released", 0);
	check(frame(PAUSE_DOWN) == PAUSE_NOTHING, "no wrap", 0);
	check(frame(PAUSE_UP) == PAUSE_SELECT, "up selects continue", 0);
	frame(PAUSE_DOWN);
	check(frame(PAUSE_DOWN | PAUSE_FIRE) == PAUSE_QUIT, "fire quits", 0);

	/* Fire and down held when the pause begins do nothing */
	start();
	check(frame(PAUSE_FIRE | PAUSE_DOWN) == PAUSE_NOTHING, "flying", 0);
	check(frame(PAUSE_FIRE | PAUSE_DOWN | PAUSE_KEY) == PAUSE_BEGIN, "pause", 0);
	check(!s_sPause.isQuitChosen, "continue chosen at first", 0);
	for(int i = 0; i < 50; ++i) {
		check(frame(PAUSE_FIRE | PAUSE_DOWN) == PAUSE_NOTHING, "held from before", i);
	}
	check(!s_sPause.isQuitChosen, "held down does not select", 0);
	frame(0);
	check(frame(PAUSE_FIRE) == PAUSE_RESUME, "a new press", 0);

	/* P continues even with quit chosen */
	start();
	frame(PAUSE_P);
	frame(PAUSE_DOWN);
	check(frame(PAUSE_P) == PAUSE_RESUME, "P continues", 0);
}

static void testFire2(void) {
	/* Read as pressed from the start, as with a floating pin: never */
	start();
	for(int i = 0; i < 1000; ++i) {
		check(frame(PAUSE_FIRE2) == PAUSE_NOTHING, "stuck second button", i);
	}
	check(frame(0) == PAUSE_NOTHING, "released", 0);
	check(frame(PAUSE_FIRE2) == PAUSE_BEGIN, "second button pauses", 0);
	check(frame(PAUSE_FIRE2) == PAUSE_NOTHING, "held", 0);
	frame(0);
	check(frame(PAUSE_FIRE2) == PAUSE_RESUME, "second button continues", 0);
	check(frame(PAUSE_FIRE2) == PAUSE_NOTHING, "still held", 0);
}

static void testFilter(void) {
	start();
	frame(PAUSE_KEY);
	frame(PAUSE_FIRE);
	const uint8_t ubAll = PAUSE_FIRE | PAUSE_UP | PAUSE_DOWN;
	check(pauseFilter(&s_sPause, ubAll) == 0, "held after the menu", 0);
	check(pauseFilter(&s_sPause, PAUSE_UP) == 0, "up still held", 0);
	check(
		pauseFilter(&s_sPause, ubAll) == (PAUSE_FIRE | PAUSE_DOWN),
		"pressed anew", 0
	);
	check(pauseFilter(&s_sPause, 0) == 0, "all released", 0);
	check(pauseFilter(&s_sPause, ubAll) == ubAll, "all back", 0);
}

static void testNotAllowed(void) {
	start();
	static const uint8_t pKeys[] = {PAUSE_ESCAPE, PAUSE_P, PAUSE_KEY, 0, PAUSE_FIRE2};
	for(int i = 0; i < 5; ++i) {
		check(
			pauseUpdate(&s_sPause, pKeys[i], 0, ++s_ulNow) == PAUSE_NOTHING,
			"no pause in an explosion", i
		);
	}
	idle(100);
	check(!s_sPause.isPaused, "nor after it", 0);
}

/* From the pause to the initials: the mashing which may follow confirms nothing */
static void testEntry(void) {
	for(int iGap = 1; iGap <= 60; ++iGap) {
		start();
		frame(PAUSE_ESCAPE);
		idle(ESCAPE_GAP_VBLANKS);
		check(frame(PAUSE_ESCAPE) == PAUSE_QUIT, "quit by Escape", iGap);
		uint32_t ulLast = s_sPause.ulEscape;
		check(
			escapeCounts(&ulLast, s_ulNow + iGap) == (iGap >= ESCAPE_GAP_VBLANKS),
			"Escape on the initials by its gap", iGap
		);
	}
	for(int iGap = 1; iGap < ESCAPE_GAP_VBLANKS; ++iGap) {
		uint32_t ulLast = 1000;
		for(int i = 1; i <= 1000; ++i) {
			check(!escapeCounts(&ulLast, 1000 + i * iGap), "mashing confirms", iGap);
		}
		check(
			escapeCounts(&ulLast, ulLast + ESCAPE_GAP_VBLANKS), "then a rest does", iGap
		);
	}
	/* Left by fire, with no Escape for long: the first one counts */
	uint32_t ulLast = 0;
	check(escapeCounts(&ulLast, 5000), "no Escape before", 0);
}

static tPromptEvent title(uint8_t isEscape) {
	return quitPromptUpdate(&s_sPrompt, isEscape, ++s_ulNow);
}

static void testPrompt(void) {
	for(int iGap = 1; iGap <= 400; ++iGap) {
		s_sPrompt = (tQuitPrompt){0};
		s_ulNow = 0;
		check(title(1) == PROMPT_SHOW, "first Escape asks", iGap);
		int isHidden = 0;
		for(int i = 1; i < iGap; ++i) {
			tPromptEvent eEvent = title(0);
			check(
				eEvent == (i == QUIT_PROMPT_VBLANKS ? PROMPT_HIDE : PROMPT_NOTHING),
				"the question's time", i
			);
			isHidden |= eEvent == PROMPT_HIDE;
		}
		tPromptEvent eWanted = iGap >= QUIT_PROMPT_VBLANKS ? PROMPT_SHOW :
			iGap >= ESCAPE_GAP_VBLANKS ? PROMPT_QUIT : PROMPT_NOTHING;
		check(title(1) == eWanted, "second Escape by its gap", iGap);
		check(isHidden == (iGap > QUIT_PROMPT_VBLANKS), "hidden", iGap);
	}
	for(int iGap = 1; iGap < ESCAPE_GAP_VBLANKS; ++iGap) {
		s_sPrompt = (tQuitPrompt){0};
		for(int i = 0; i < 5000; ++i) {
			check(title(!(i % iGap)) != PROMPT_QUIT, "mashing quits the game", iGap);
		}
	}
}

int main(void) {
	testEscape();
	testMenu();
	testFire2();
	testFilter();
	testNotAllowed();
	testPrompt();
	testEntry();
	printf("pause: %d checks OK\n", s_iChecks);
	return 0;
}

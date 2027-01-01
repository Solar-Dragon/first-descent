/*
 * Host test of Amika's messages: every text fits and is translated, a message
 * never comes twice in a row, the priorities and the pauses, the warning of low
 * energy, and that the message about a boss is over before its health bar.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/amika.h"
#include "../src/boss.h"

#define ROUNDS 2000

static void fail(const char *szWhat, int iValue) {
	printf("FAIL: %s (%d)\n", szWhat, iValue);
	exit(1);
}

static void wait(int iFrames) {
	while(iFrames--) {
		amikaUpdate(0);
	}
}

/* Frames until the message shown is gone */
static int showsFor(void) {
	int iFrames = 0;
	while(amikaGet() != AMIKA_NONE) {
		amikaUpdate(0);
		if(++iFrames > 10000) {
			fail("a message stays", amikaGet());
		}
	}
	return iFrames - 1; /* the update which took it away showed nothing */
}

static void testTexts(void) {
	static char s_szDoc[20000];
	FILE *pFile = fopen("../Docs/amika-hlasky.md", "r");
	if(!pFile) {
		fail("no translation", 0);
	}
	s_szDoc[fread(s_szDoc, 1, sizeof(s_szDoc) - 1, pFile)] = 0;
	fclose(pFile);

	int pCount[AMIKA_OCCASIONS] = {0};
	for(int i = 0; i < amikaGetCount(); ++i) {
		const char *szText = amikaGetText(i);
		if(!*szText || strlen(szText) > AMIKA_TEXT_MAX) {
			fail("length of a text", i);
		}
		if(strspn(szText, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .,'!?-") != strlen(szText)) {
			fail("a character without a picture", i);
		}
		char szCell[AMIKA_TEXT_MAX + 8];
		sprintf(szCell, "| %s |", szText);
		if(!strstr(s_szDoc, szCell)) {
			fail("a text is not translated", i);
		}
		for(int j = 0; j < i; ++j) {
			if(!strcmp(szText, amikaGetText(j))) {
				fail("a text twice", i);
			}
		}
		++pCount[amikaGetOccasion(i)];
	}
	for(int i = 0; i < AMIKA_OCCASIONS; ++i) {
		if(pCount[i] < 3) {
			fail("fewer than three texts", i);
		}
	}
}

static void testNoRepeat(void) {
	for(int e = 0; e < AMIKA_OCCASIONS; ++e) {
		static uint8_t s_pSeen[256];
		memset(s_pSeen, 0, sizeof(s_pSeen));
		int8_t bLast = AMIKA_NONE;
		for(int i = 0; i < ROUNDS; ++i) {
			/* Across new games too */
			if(!(i % 7)) {
				amikaNewGame(i);
			}
			wait(AMIKA_PAUSE + AMIKA_FRAMES + 2);
			if(!amikaSay(e)) {
				fail("not said after a long silence", e);
			}
			if(amikaGet() == bLast || (int)amikaGetOccasion(amikaGet()) != e) {
				fail("the same text twice in a row", e);
			}
			bLast = amikaGet();
			s_pSeen[bLast] = 1;
		}
		for(int i = 0; i < amikaGetCount(); ++i) {
			if(((int)amikaGetOccasion(i) == e) != s_pSeen[i]) {
				fail("a text is never said", i);
			}
		}
	}
}

static void testPriorities(void) {
	for(int a = 0; a < AMIKA_OCCASIONS; ++a) {
		for(int b = 0; b < AMIKA_OCCASIONS; ++b) {
			amikaNewGame(a * 16 + b);
			amikaSay(a);
			wait(10);
			int8_t bFirst = amikaGet();
			if(amikaSay(b) != (b > a)) {
				fail("priority", a * 10 + b);
			}
			if(b <= a && amikaGet() != bFirst) {
				fail("a lower one took over", a * 10 + b);
			}
		}
	}
}

static void testPauses(void) {
	amikaNewGame(1);
	amikaSay(AMIKA_FORMATION);
	if(showsFor() != AMIKA_FRAMES) {
		fail("duration", 0);
	}
	wait(AMIKA_PAUSE - 2);
	if(amikaSay(AMIKA_FORMATION) || amikaSay(AMIKA_GATE)) {
		fail("ordinary message within the pause", 0);
	}
	/* Important ones do not wait */
	for(int e = AMIKA_ORDINARY_END; e < AMIKA_OCCASIONS; ++e) {
		amikaDrop();
		if(!amikaSay(e)) {
			fail("an important message waits", e);
		}
	}
	amikaDrop();
	wait(AMIKA_PAUSE);
	if(!amikaSay(AMIKA_FORMATION)) {
		fail("no message after the pause", 0);
	}
	/* A new game starts without a pause and without the last game's message */
	amikaNewGame(2);
	if(amikaGet() != AMIKA_NONE || !amikaSay(AMIKA_FORMATION)) {
		fail("new game", 0);
	}
}

static void testEnergy(void) {
	amikaNewGame(3);
	int iSaid = 0;
	for(int i = 0; i < 1000; ++i) {
		int8_t bBefore = amikaGet();
		amikaEnergy(1);
		iSaid += amikaGet() != bBefore;
		amikaUpdate(0);
	}
	if(iSaid != 1) {
		fail("low energy said once", iSaid);
	}
	/* Refilled and low again: after the pause of its own */
	amikaEnergy(0);
	amikaEnergy(1);
	if(amikaGet() == AMIKA_NONE) {
		fail("low energy again", 0);
	}
	wait(10);
	amikaDrop();
	amikaEnergy(0);
	amikaEnergy(1);
	if(amikaGet() != AMIKA_NONE) {
		fail("low energy too soon", 0);
	}
	wait(AMIKA_LOW_PAUSE);
	amikaEnergy(1);
	if(amikaGet() == AMIKA_NONE) {
		fail("low energy after its pause", 0);
	}
	/* Under a boss warning it comes once the warning is gone */
	amikaNewGame(4);
	amikaSay(AMIKA_BOSS);
	amikaEnergy(1);
	showsFor();
	amikaEnergy(1);
	if(amikaGet() == AMIKA_NONE || amikaGetOccasion(amikaGet()) != AMIKA_LOW) {
		fail("low energy lost under another message", 0);
	}
}

static void testBoss(void) {
	amikaNewGame(5);
	amikaSay(AMIKA_BOSS);
	int iFrames = showsFor();
	/* Frames to the health bar: the warning and the way in, at 1 or 2 px */
	int iFirst = BOSS_WARNING_FRAMES;
	int iRetry = BOSS_RETRY_WARNING_FRAMES + (BOSS_Y_REST - BOSS_Y_START) / 2;
	if(iFrames > iFirst || iFrames > iRetry) {
		fail("the boss message outlasts the warning", iFrames);
	}
	/* The bar takes any message away at once, for good */
	amikaSay(AMIKA_LIFE);
	amikaUpdate(1);
	if(amikaGet() != AMIKA_NONE) {
		fail("a message under the bar", 0);
	}
	amikaUpdate(0);
	if(amikaGet() != AMIKA_NONE) {
		fail("a message came back", 0);
	}
}

int main(void) {
	testTexts();
	testNoRepeat();
	testPriorities();
	testPauses();
	testEnergy();
	testBoss();
	printf("amika: %d texts, OK\n", amikaGetCount());
	return 0;
}

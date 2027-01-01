/*
 * Host test of the table of best results, its file and the entering of the
 * initials.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/nameentry.h"
#include "../src/score.h"
#include "../src/scores.h"

#define CHECK(isOk, ...) do { \
	if(!(isOk)) { \
		printf("FAIL line %d: ", __LINE__); \
		printf(__VA_ARGS__); \
		printf("\n"); \
		exit(1); \
	} \
} while(0)

static int isSame(const tScores *a, const tScores *b) {
	if(strcmp(a->szLast, b->szLast)) {
		return 0;
	}
	for(int i = 0; i < SCORES_COUNT; ++i) {
		const tScoreEntry *x = &a->pEntries[i], *y = &b->pEntries[i];
		if(strcmp(x->szName, y->szName) || x->ulScore != y->ulScore || x->uwSector != y->uwSector) {
			return 0;
		}
	}
	return 1;
}

static void checkSorted(const tScores *p) {
	for(int i = 1; i < SCORES_COUNT; ++i) {
		CHECK(p->pEntries[i - 1].ulScore >= p->pEntries[i].ulScore, "order at %d", i);
	}
}

static void testOrder(void) {
	tScores s;
	scoresReset(&s);
	checkSorted(&s);
	uint32_t ulWorst = s.pEntries[SCORES_COUNT - 1].ulScore;
	CHECK(scoresPlace(&s, 0) == -1, "zero in");
	CHECK(scoresPlace(&s, ulWorst) == -1, "equal to the last one in");
	CHECK(scoresPlace(&s, ulWorst + 1) == SCORES_COUNT - 1, "last place");
	CHECK(scoresPlace(&s, SCORE_MAX) == 0, "first place");
	tScores old = s;
	CHECK(scoresInsert(&s, "NEW", 1, 1) == -1 && isSame(&s, &old), "refused changed it");

	/* Equal to an old one goes below it */
	CHECK(scoresInsert(&s, "ONE", old.pEntries[2].ulScore, 3) == 3, "equal place");
	CHECK(!strcmp(s.pEntries[2].szName, old.pEntries[2].szName), "older moved");
	CHECK(!strcmp(s.pEntries[3].szName, "ONE") && s.pEntries[3].uwSector == 3, "not there");
	CHECK(!strcmp(s.pEntries[4].szName, old.pEntries[3].szName), "rest not shifted");
	CHECK(!strcmp(s.pEntries[9].szName, old.pEntries[8].szName), "end");
	CHECK(!strcmp(s.szLast, "ONE"), "last initials");
	CHECK(scoresInsert(&s, "TWO", old.pEntries[2].ulScore, 1) == 4, "second equal");

	srand(1);
	for(int i = 0; i < 10000; ++i) {
		scoresInsert(&s, "RND", rand() % (i + 100), 1);
		checkSorted(&s);
	}
}

static void reseal(uint8_t *pData) {
	uint32_t ulSum = 2166136261u;
	for(int i = 0; i < SCORES_FILE_SIZE - 4; ++i) {
		ulSum = (ulSum ^ pData[i]) * 16777619u;
	}
	for(int i = 0; i < 4; ++i) {
		pData[SCORES_FILE_SIZE - 4 + i] = ulSum >> (24 - 8 * i);
	}
}

static void testFile(void) {
	tScores s, read, other;
	uint8_t pData[SCORES_FILE_SIZE + 1], pBad[SCORES_FILE_SIZE + 1] = {0};
	scoresReset(&s);
	scoresInsert(&s, "A 9", SCORE_MAX, 65535);
	scoresPack(&s, pData);
	pData[SCORES_FILE_SIZE] = 0;
	scoresReset(&read);
	CHECK(scoresUnpack(&read, pData, SCORES_FILE_SIZE) && isSame(&s, &read), "round trip");

	scoresReset(&other);
	scoresInsert(&other, "XYZ", 7777, 2);
	read = other;
	for(int i = 0; i <= SCORES_FILE_SIZE + 1; ++i) {
		if(i != SCORES_FILE_SIZE) {
			CHECK(!scoresUnpack(&read, pData, i), "length %d taken", i);
		}
	}
	for(int i = 0; i < SCORES_FILE_SIZE; ++i) {
		for(int bit = 0; bit < 8; ++bit) {
			memcpy(pBad, pData, SCORES_FILE_SIZE);
			pBad[i] ^= 1 << bit;
			CHECK(!scoresUnpack(&read, pBad, SCORES_FILE_SIZE), "flip %d.%d taken", i, bit);
		}
	}
	memset(pBad, 0, sizeof(pBad));
	CHECK(!scoresUnpack(&read, pBad, SCORES_FILE_SIZE), "zeros taken");

	/* A right checksum does not save wrong contents */
	static const struct { int offset, value; } pWrong[] = {
		{0, 'X'}, {4, 2}, {5, '!'}, {8, 0}, {8, 'a'},
		{11, 0x7F},        /* score above the maximum */
		{17 + 3, 0x0F},    /* second better than the first */
		{8 + 7, 0}, {8 + 8, 0} /* sector */
	};
	scoresReset(&s);
	scoresPack(&s, pData);
	for(unsigned i = 0; i < sizeof(pWrong) / sizeof(*pWrong); ++i) {
		memcpy(pBad, pData, SCORES_FILE_SIZE);
		pBad[pWrong[i].offset] = pWrong[i].value;
		if(pWrong[i].offset == 8 + 7) {
			pBad[8 + 8] = 0;
		}
		if(pWrong[i].offset == 8 + 8 && !pWrong[i].value) {
			pBad[8 + 7] = 0;
		}
		reseal(pBad);
		CHECK(!scoresUnpack(&read, pBad, SCORES_FILE_SIZE), "wrong value %u taken", i);
	}
	CHECK(isSame(&read, &other), "a refused file changed the table");
}

/* Press and release */
static void press(tNameEntry *p, uint8_t ubControl) {
	nameEntryProcess(p, ubControl);
	nameEntryProcess(p, 0);
}

static void testEntry(void) {
	tNameEntry e;
	nameEntryStart(&e, "AZ9");
	/* Held on arrival: nothing until released */
	for(int i = 0; i < 100; ++i) {
		CHECK(!nameEntryProcess(&e, NAME_NEXT | NAME_UP), "held on arrival acted");
	}
	CHECK(!strcmp(e.szName, "AZ9") && !e.ubPos, "changed");
	nameEntryProcess(&e, 0);
	press(&e, NAME_BACK);
	CHECK(!e.ubPos, "back before the first");
	press(&e, NAME_DOWN);
	CHECK(e.szName[0] == ' ', "below A is the space, got %c", e.szName[0]);
	press(&e, NAME_UP);
	CHECK(e.szName[0] == 'A', "above the space is A");
	press(&e, NAME_NEXT);
	press(&e, NAME_UP);
	CHECK(e.szName[1] == '0', "above Z is 0");
	press(&e, NAME_BACK);
	CHECK(e.ubPos == 0, "back");

	/* A held direction repeats, after a delay */
	int iChanges = 0;
	for(int i = 0; i <= NAME_REPEAT_DELAY + 2 * NAME_REPEAT_PERIOD; ++i) {
		iChanges += nameEntryProcess(&e, NAME_UP);
	}
	CHECK(iChanges == 4 && e.szName[0] == 'E', "repeat: %d %c", iChanges, e.szName[0]);
	nameEntryProcess(&e, 0);

	/* A held fire moves one place only */
	for(int i = 0; i < 100; ++i) {
		nameEntryProcess(&e, NAME_NEXT);
	}
	CHECK(e.ubPos == 1 && !e.isDone, "held next");
	nameEntryProcess(&e, 0);
	press(&e, NAME_NEXT);
	CHECK(e.ubPos == 2 && !e.isDone, "third");
	press(&e, NAME_NEXT);
	CHECK(e.isDone && e.ubPos == 2, "done");
	press(&e, NAME_UP);
	CHECK(!nameEntryType(&e, 'Q') && !strcmp(e.szName, "E09"), "changed when done: %s", e.szName);

	nameEntryStart(&e, "AAA");
	CHECK(nameEntryType(&e, 'k') && nameEntryType(&e, '7'), "typing");
	CHECK(!nameEntryType(&e, ' ') && !nameEntryType(&e, '.') && !nameEntryType(&e, 0), "bad typed");
	CHECK(nameEntryType(&e, 'm') && nameEntryType(&e, 'x'), "third place");
	CHECK(!strcmp(e.szName, "K7X") && e.ubPos == 2 && !e.isDone, "typed %s", e.szName);
}

/* BEST of Game Over agrees with the table's first place */
static void testBest(void) {
	tScores sScores;
	scoresReset(&sScores);
	uint32_t ulFirst = sScores.pEntries[0].ulScore;
	CHECK(scoresBest(&sScores, 0) == ulFirst, "fresh table");
	CHECK(scoresBest(&sScores, ulFirst - 1) == ulFirst, "lower result");
	CHECK(scoresBest(&sScores, ulFirst) == ulFirst, "equal result");
	CHECK(scoresBest(&sScores, ulFirst + 10) == ulFirst + 10, "higher result");
	scoresInsert(&sScores, "ABC", ulFirst + 20, 3);
	CHECK(scoresBest(&sScores, ulFirst + 10) == ulFirst + 20, "after insert");
	CHECK(scoresBest(&sScores, 0) == sScores.pEntries[0].ulScore, "first place");
}

int main(void) {
	testOrder();
	testBest();
	testFile();
	testEntry();
	printf("scores: OK (file %d bytes)\n", SCORES_FILE_SIZE);
	return 0;
}

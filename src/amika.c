#include "amika.h"

typedef struct tMessage {
	uint8_t ubOccasion;
	const char *szText;
} tMessage;

/*
 * All of Amika's texts, those of one occasion together. Capitals, digits and
 * ". , ' ! ? -" only, AMIKA_TEXT_MAX characters at most. Their Czech
 * translation is in Docs/amika-hlasky.md, the test compares the two.
 */
static const tMessage s_pMessages[] = {
	{AMIKA_START, "SAVING PLANETS IS OVERRATED."},
	{AMIKA_START, "TRY NOT TO SCRATCH THE MECH."},
	{AMIKA_START, "I CHECKED THE ODDS. DON'T ASK."},
	{AMIKA_START, "CRYSTAL TUNNELS. HOW SHINY."},
	{AMIKA_START, "THE WALLS WON'T MOVE. YOU CAN."},

	{AMIKA_LOW, "LOW ENERGY. GRAB A CELL."},
	{AMIKA_LOW, "ENERGY LOW. CELLS. NOW."},
	{AMIKA_LOW, "LOW ENERGY. WALKING IS WORSE."},
	{AMIKA_LOW, "ENERGY CRITICAL. FIND A CELL."},

	{AMIKA_GATE, "GATE DOWN. CHECKPOINT SAVED."},
	{AMIKA_GATE, "THAT GATE HAD IT COMING."},
	{AMIKA_GATE, "THEY WILL NEED A NEW DOOR."},
	{AMIKA_GATE, "CHECKPOINT. EVEN I'M PLEASED."},
	{AMIKA_GATE, "DOOR PROBLEM SOLVED."},

	{AMIKA_FORMATION, "ALL DOWN. SHOW-OFF."},
	{AMIKA_FORMATION, "A FULL SET. VERY TIDY."},
	{AMIKA_FORMATION, "THEY HAD A PLAN. HAD."},
	{AMIKA_FORMATION, "NICE SHOOTING. I'M SURPRISED."},
	{AMIKA_FORMATION, "NONE MISSED. SUSPICIOUS."},
	{AMIKA_FORMATION, "SQUAD DELETED."},
	{AMIKA_FORMATION, "CLEAN SWEEP. STAY HUMBLE."},
	{AMIKA_FORMATION, "ALL GONE. TAKE THE CAPSULE."},

	{AMIKA_LIFE, "THAT LOOKED EXPENSIVE."},
	{AMIKA_LIFE, "MECH REBUILT. YOU'RE WELCOME."},
	{AMIKA_LIFE, "WE WILL NOT SPEAK OF THAT."},
	{AMIKA_LIFE, "ONE LIFE LESS. NO PANIC."},
	{AMIKA_LIFE, "NOTED. PLEASE DON'T REPEAT IT."},

	{AMIKA_BOSS, "BOSS INCOMING. NO PRESSURE."},
	{AMIKA_BOSS, "BOSS AHEAD. A BIG ONE."},
	{AMIKA_BOSS, "BOSS INCOMING. STAY SHARP."},
	{AMIKA_BOSS, "BOSS! I'LL WATCH FROM HERE."},

	{AMIKA_VICTORY, "BOSS DOWN. I HELPED. MOSTLY."},
	{AMIKA_VICTORY, "WELL. THAT ACTUALLY WORKED."},
	{AMIKA_VICTORY, "BOSS DESTROYED. DON'T GLOAT."},
	{AMIKA_VICTORY, "BOSS DOWN. I'M ALMOST AWED."},
};

#define MESSAGE_COUNT (sizeof(s_pMessages) / sizeof(s_pMessages[0]))

static int8_t s_bShown = AMIKA_NONE;
static uint16_t s_uwLeft;  /* frames of the message shown */
static uint16_t s_uwQuiet; /* frames since the last one, up to AMIKA_PAUSE */
static uint16_t s_uwLowWait;
static uint8_t s_isLowSaid;
/* 1 + the message last said of each occasion, 0 for none */
static uint8_t s_pLast[AMIKA_OCCASIONS];
static uint32_t s_ulRandom;

void amikaNewGame(uint32_t ulSeed) {
	s_ulRandom = ulSeed;
	s_bShown = AMIKA_NONE;
	s_uwQuiet = AMIKA_PAUSE;
	s_uwLowWait = 0;
	s_isLowSaid = 0;
}

void amikaDrop(void) {
	if(s_bShown != AMIKA_NONE) {
		s_bShown = AMIKA_NONE;
		s_uwQuiet = 0;
	}
	s_isLowSaid = 0;
}

/* Any of the occasion's messages but the one said last */
static uint8_t choose(tAmikaOccasion eOccasion) {
	uint8_t ubFirst = 0, ubCount = 0;
	for(uint8_t i = 0; i < MESSAGE_COUNT; ++i) {
		if(s_pMessages[i].ubOccasion == eOccasion) {
			if(!ubCount) {
				ubFirst = i;
			}
			++ubCount;
		}
	}
	int16_t wLast = s_pLast[eOccasion] - 1 - ubFirst;
	uint8_t isAgain = s_pLast[eOccasion] != 0;
	s_ulRandom = s_ulRandom * 1103515245u + 12345;
	uint8_t ubPick = (s_ulRandom >> 16) % (ubCount - isAgain);
	ubPick += isAgain && ubPick >= wLast;
	s_pLast[eOccasion] = ubFirst + ubPick + 1;
	return ubFirst + ubPick;
}

uint8_t amikaSay(tAmikaOccasion eOccasion) {
	if(s_bShown != AMIKA_NONE) {
		if(eOccasion <= s_pMessages[s_bShown].ubOccasion) {
			return 0;
		}
	}
	else if(eOccasion < AMIKA_ORDINARY_END && s_uwQuiet < AMIKA_PAUSE) {
		return 0;
	}
	s_bShown = choose(eOccasion);
	s_uwLeft = eOccasion == AMIKA_BOSS ? AMIKA_BOSS_FRAMES : AMIKA_FRAMES;
	return 1;
}

void amikaEnergy(uint8_t isLow) {
	if(!isLow) {
		s_isLowSaid = 0;
	}
	else if(!s_isLowSaid && !s_uwLowWait && amikaSay(AMIKA_LOW)) {
		s_isLowSaid = 1;
		s_uwLowWait = AMIKA_LOW_PAUSE;
	}
}

void amikaUpdate(uint8_t isBlocked) {
	if(s_uwLowWait) {
		--s_uwLowWait;
	}
	if(s_bShown != AMIKA_NONE) {
		if(isBlocked || !s_uwLeft) {
			s_bShown = AMIKA_NONE;
			s_uwQuiet = 0;
		}
		else {
			--s_uwLeft;
		}
	}
	else if(s_uwQuiet < AMIKA_PAUSE) {
		++s_uwQuiet;
	}
}

int8_t amikaGet(void) {
	return s_bShown;
}

uint8_t amikaGetCount(void) {
	return MESSAGE_COUNT;
}

const char *amikaGetText(uint8_t ubMessage) {
	return s_pMessages[ubMessage].szText;
}

tAmikaOccasion amikaGetOccasion(uint8_t ubMessage) {
	return s_pMessages[ubMessage].ubOccasion;
}

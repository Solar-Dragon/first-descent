#ifdef AUTOPILOT
#include "autopilot_amika.h"
#include <stdio.h>
#include <ace/macros.h>
#include <ace/utils/disk_file.h>
#include <ace/utils/file.h>
#include "amika.h"
#include "amikagfx.h"
#include "boss.h"

#define SNAP_FRAME 30 /* of a message */

static UWORD s_pCount[AMIKA_OCCASIONS];
static UWORD s_uwBarOverlaps, s_uwRepeats, s_uwAge;
static int8_t s_bPrev = AMIKA_NONE, s_bPrevNew = AMIKA_NONE;
static UBYTE s_ubSnapped, s_isAsked, s_isOn, s_isBarBefore;
static const char *s_szSnap;

UBYTE autopilotAmikaProcess(void) {
	static const char *s_pNames[AMIKA_OCCASIONS] = {
		"say_formation", "say_gate", "say_start", "say_victory", "say_life",
		"say_low", "say_boss"
	};
	if(!s_isAsked) {
		s_isAsked = 1;
		tFile *pFile = diskFileOpen("amika.txt", DISK_FILE_MODE_READ, 0);
		if(pFile) {
			s_isOn = 1;
			fileClose(pFile);
		}
	}
	s_szSnap = 0;
	int8_t bMessage = amikaGet();
	if(bMessage != s_bPrev) {
		s_bPrev = bMessage;
		s_uwAge = 0;
		if(bMessage != AMIKA_NONE) {
			++s_pCount[amikaGetOccasion(bMessage)];
			s_uwRepeats += bMessage == s_bPrevNew;
			s_bPrevNew = bMessage;
		}
	}
	/*
	 * Once the bar has been up for a frame, neither buffer may hold a message:
	 * the hidden one is that of the frame before.
	 */
	s_uwBarOverlaps += s_isBarBefore && bossIsBarShown() && amikaGfxGetRows();
	s_isBarBefore = bossIsBarShown();
	if(s_isOn && bMessage != AMIKA_NONE && ++s_uwAge == SNAP_FRAME) {
		tAmikaOccasion eOccasion = amikaGetOccasion(bMessage);
		if(!(s_ubSnapped & BV(eOccasion))) {
			s_ubSnapped |= BV(eOccasion);
			s_szSnap = s_pNames[eOccasion];
		}
	}
	return s_szSnap != 0;
}

const char *autopilotAmikaSnapName(void) {
	return s_szSnap;
}

void autopilotAmikaStats(char *szLine) {
	sprintf(
		szLine,
		"amika: formation=%u gate=%u start=%u victory=%u life=%u low=%u boss=%u "
		"repeats=%u with_bar=%u\n",
		s_pCount[AMIKA_FORMATION], s_pCount[AMIKA_GATE], s_pCount[AMIKA_START],
		s_pCount[AMIKA_VICTORY], s_pCount[AMIKA_LIFE], s_pCount[AMIKA_LOW],
		s_pCount[AMIKA_BOSS], s_uwRepeats, s_uwBarOverlaps
	);
}

#endif /* AUTOPILOT */

#include "score.h"
#include "config.h"

#define TILE_SHIFT 4 /* distance points are per 16 px */

static uint32_t s_ulScore;
static uint16_t s_uwPart; /* of a distance point, in 1/16 */

void scoreReset(void) {
	s_ulScore = 0;
	s_uwPart = 0;
}

void scoreAdd(uint32_t ulPoints) {
	s_ulScore += ulPoints;
	if(s_ulScore > SCORE_MAX) {
		s_ulScore = SCORE_MAX;
	}
}

uint16_t scoreFly(uint16_t uwPixels, uint16_t uwSpeed) {
	s_uwPart += uwPixels * (uwSpeed >> 8) * SCORE_DISTANCE;
	uint16_t uwPoints = s_uwPart >> TILE_SHIFT;
	s_uwPart &= (1 << TILE_SHIFT) - 1;
	scoreAdd(uwPoints);
	return uwPoints;
}

uint32_t scoreGet(void) {
	return s_ulScore;
}

void scoreDigits(uint32_t ulScore, uint8_t *pDigits) {
	static const uint32_t pPowers[SCORE_DIGITS] = {100000, 10000, 1000, 100, 10, 1};
	for(uint8_t i = 0; i < SCORE_DIGITS; ++i) {
		uint8_t ubDigit = 0;
		while(ulScore >= pPowers[i]) {
			ulScore -= pPowers[i];
			++ubDigit;
		}
		pDigits[i] = ubDigit;
	}
}

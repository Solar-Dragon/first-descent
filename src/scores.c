#include "scores.h"
#include <string.h>
#include "nameentry.h"
#include "score.h"

#define VERSION 1

static const uint8_t s_pMagic[4] = {'F', 'D', 'H', 'S'};

void scoresReset(tScores *pScores) {
	static const tScoreEntry pDefaults[SCORES_COUNT] = {
		{"AAA", 8000, 2}, {"BBB", 6500, 2}, {"CCC", 5000, 1}, {"DDD", 4000, 1},
		{"EEE", 3000, 1}, {"FFF", 2500, 1}, {"GGG", 2000, 1}, {"HHH", 1500, 1},
		{"III", 1000, 1}, {"JJJ", 500, 1}
	};
	memcpy(pScores->pEntries, pDefaults, sizeof(pDefaults));
	strcpy(pScores->szLast, "AAA");
}

int8_t scoresPlace(const tScores *pScores, uint32_t ulScore) {
	for(int8_t i = 0; i < SCORES_COUNT; ++i) {
		if(ulScore > pScores->pEntries[i].ulScore) {
			return i;
		}
	}
	return -1;
}

uint32_t scoresBest(const tScores *pScores, uint32_t ulResult) {
	uint32_t ulFirst = pScores->pEntries[0].ulScore;
	return ulResult > ulFirst ? ulResult : ulFirst;
}

int8_t scoresInsert(
	tScores *pScores, const char *szName, uint32_t ulScore, uint16_t uwSector
) {
	int8_t bPlace = scoresPlace(pScores, ulScore);
	if(bPlace < 0) {
		return bPlace;
	}
	for(int8_t i = SCORES_COUNT - 1; i > bPlace; --i) {
		pScores->pEntries[i] = pScores->pEntries[i - 1];
	}
	tScoreEntry *pEntry = &pScores->pEntries[bPlace];
	memcpy(pEntry->szName, szName, SCORES_NAME_LENGTH);
	pEntry->szName[SCORES_NAME_LENGTH] = '\0';
	pEntry->ulScore = ulScore;
	pEntry->uwSector = uwSector;
	memcpy(pScores->szLast, pEntry->szName, sizeof(pScores->szLast));
	return bPlace;
}

static void packNumber(uint8_t **pData, uint32_t ulValue, uint8_t ubBytes) {
	while(ubBytes--) {
		*(*pData)++ = ulValue >> (8 * ubBytes);
	}
}

static uint32_t unpackNumber(const uint8_t **pData, uint8_t ubBytes) {
	uint32_t ulValue = 0;
	while(ubBytes--) {
		ulValue = (ulValue << 8) | *(*pData)++;
	}
	return ulValue;
}

/* FNV-1a */
static uint32_t checksum(const uint8_t *pData, uint32_t ulSize) {
	uint32_t ulSum = 2166136261u;
	while(ulSize--) {
		ulSum = (ulSum ^ *pData++) * 16777619u;
	}
	return ulSum;
}

void scoresPack(const tScores *pScores, uint8_t *pData) {
	uint8_t *pOut = pData;
	memcpy(pOut, s_pMagic, sizeof(s_pMagic));
	pOut += sizeof(s_pMagic);
	*pOut++ = VERSION;
	memcpy(pOut, pScores->szLast, SCORES_NAME_LENGTH);
	pOut += SCORES_NAME_LENGTH;
	for(uint8_t i = 0; i < SCORES_COUNT; ++i) {
		const tScoreEntry *pEntry = &pScores->pEntries[i];
		memcpy(pOut, pEntry->szName, SCORES_NAME_LENGTH);
		pOut += SCORES_NAME_LENGTH;
		packNumber(&pOut, pEntry->ulScore, 4);
		packNumber(&pOut, pEntry->uwSector, 2);
	}
	packNumber(&pOut, checksum(pData, pOut - pData), 4);
}

static uint8_t unpackName(const uint8_t **pData, char *szName) {
	for(uint8_t i = 0; i < SCORES_NAME_LENGTH; ++i) {
		szName[i] = *(*pData)++;
		if(!nameEntryIsChar(szName[i])) {
			return 0;
		}
	}
	szName[SCORES_NAME_LENGTH] = '\0';
	return 1;
}

uint8_t scoresUnpack(tScores *pScores, const uint8_t *pData, uint32_t ulSize) {
	if(
		ulSize != SCORES_FILE_SIZE || memcmp(pData, s_pMagic, sizeof(s_pMagic)) ||
		pData[sizeof(s_pMagic)] != VERSION
	) {
		return 0;
	}
	const uint8_t *pSum = pData + SCORES_FILE_SIZE - 4;
	if(unpackNumber(&pSum, 4) != checksum(pData, SCORES_FILE_SIZE - 4)) {
		return 0;
	}
	tScores sRead;
	const uint8_t *pIn = pData + sizeof(s_pMagic) + 1;
	if(!unpackName(&pIn, sRead.szLast)) {
		return 0;
	}
	uint32_t ulAbove = SCORE_MAX;
	for(uint8_t i = 0; i < SCORES_COUNT; ++i) {
		tScoreEntry *pEntry = &sRead.pEntries[i];
		if(!unpackName(&pIn, pEntry->szName)) {
			return 0;
		}
		pEntry->ulScore = unpackNumber(&pIn, 4);
		pEntry->uwSector = unpackNumber(&pIn, 2);
		if(pEntry->ulScore > ulAbove || !pEntry->uwSector) {
			return 0;
		}
		ulAbove = pEntry->ulScore;
	}
	*pScores = sRead;
	return 1;
}

/*
 * The table of the best results and its file format. Plain C with no Amiga
 * dependencies.
 */
#ifndef SCORES_H
#define SCORES_H

#include <stdint.h>

#define SCORES_COUNT 10
#define SCORES_NAME_LENGTH 3
/* Magic, version, last initials, the entries, checksum; see scoresPack() */
#define SCORES_FILE_SIZE (8 + SCORES_COUNT * (SCORES_NAME_LENGTH + 6) + 4)

typedef struct tScoreEntry {
	char szName[SCORES_NAME_LENGTH + 1];
	uint32_t ulScore;
	uint16_t uwSector; /* reached, from 1 */
} tScoreEntry;

typedef struct tScores {
	tScoreEntry pEntries[SCORES_COUNT]; /* best first */
	char szLast[SCORES_NAME_LENGTH + 1]; /* the initials entered last */
} tScores;

/* The table of a disk which has none */
void scoresReset(tScores *pScores);

/* The place a result would take, -1 if none. An equal older one stays above. */
int8_t scoresPlace(const tScores *pScores, uint32_t ulScore);

/* The first place, or the given result if that is higher */
uint32_t scoresBest(const tScores *pScores, uint32_t ulResult);

/* Puts the result into the table and returns its place or -1 */
int8_t scoresInsert(
	tScores *pScores, const char *szName, uint32_t ulScore, uint16_t uwSector
);

/* Writes SCORES_FILE_SIZE bytes, numbers big endian */
void scoresPack(const tScores *pScores, uint8_t *pData);

/*
 * Reads a file. Returns 0 and leaves the table alone if the length, magic,
 * version, checksum or any value is wrong.
 */
uint8_t scoresUnpack(tScores *pScores, const uint8_t *pData, uint32_t ulSize);

#endif

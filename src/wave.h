/*
 * The enemies of a sector: formation shapes, the pacing table and the wave plan
 * made from the seed. Plain C with no Amiga dependencies, like the tunnel, so
 * that it can be tested on the host.
 *
 * Positions are in map pixels (y grows down). A formation descends at its own
 * speed while the camera flies up, and its movement depends only on the frames
 * since it appeared, never on the flight speed. So it stays within a band of
 * map rows known in advance. In that band it follows the tunnel: sideways
 * positions are relative to a centre line stored with the formation, and the
 * plan checks that no member ever touches rock.
 */
#ifndef WAVE_H
#define WAVE_H

#include <stdint.h>

#define WAVE_MAX_SPAWNS 256
#define FORMATION_MAX_MEMBERS 5
#define DRONE_SIZE 32
#define BAND_ROWS 28 /* map rows of a formation's centre line */

typedef enum tEnemyType {
	ENEMY_COLLECTOR, /* 1 hit, does not shoot */
	ENEMY_DARK       /* 3 hits, hovers and shoots */
} tEnemyType;

typedef enum tFormationId {
	FORMATION_COLUMN,
	FORMATION_WEDGE,
	FORMATION_SNAKE,
	FORMATION_CROSSER,
	FORMATION_DARK,
	FORMATION_COUNT
} tFormationId;

/* Place of one member relative to the formation */
typedef struct tMember {
	int8_t bSide;    /* sideways, in units of the formation's spread */
	uint8_t ubLag;   /* pixels behind the leader, i.e. further up */
} tMember;

/* A formation is data: add a line in wave.c and use its id. */
typedef struct tFormation {
	uint8_t ubType;        /* tEnemyType */
	uint8_t ubCount;       /* full size... */
	uint8_t ubCountMin;    /* ...reduced down to this where there is no room, */
	uint8_t ubCountStep;   /* by this many of the last members at a time */
	uint16_t uwSpeed;      /* descent in the map, 8.8 pixels per frame */
	uint16_t uwSweep;      /* 8.8 sideways; bounces between the walls if set */
	uint8_t ubSpread;      /* pixels per bSide unit... */
	uint8_t ubSpreadMin;   /* ...shrunk down to this in a narrow tunnel */
	uint8_t ubAmp;         /* shared sine path, pixels to each side... */
	uint8_t ubAmpMin;      /* ...shrunk down to this in a narrow tunnel */
	uint8_t ubWaveShift;   /* one sine period is 64 << shift pixels of descent */
	tMember pMembers[FORMATION_MAX_MEMBERS];
} tFormation;

/* One formation of the plan */
typedef struct tSpawn {
	uint16_t uwTriggerY;   /* camera y at which it appears above the screen */
	uint16_t uwBandRow;    /* first map row of the centre line */
	/* Left edges, relative to the centre line: */
	int16_t wX;            /* of a member with bSide 0 */
	int16_t wMin, wMax;    /* sweeping: bounds */
	uint8_t ubFormation;
	uint8_t ubWave;        /* number of the wave within the sector */
	uint8_t ubSpread;
	uint8_t ubCount;       /* members, the first ones of the formation */
	int8_t bAmp;           /* sign mirrors the path */
	uint8_t pCentre[BAND_ROWS]; /* x / 2 at the top of each row */
} tSpawn;

/* Pacing from a distance flown in the sector on, see waveLevel in a world */
typedef struct tWaveLevel {
	uint16_t uwFrom;
	uint16_t uwGap;     /* between the formations of a wave */
	uint16_t uwWave;    /* shortest wave, up to 200 px more */
	uint16_t uwRest;    /* from the last enemy gone to the next wave */
	uint8_t ubMaxAlive;
	uint8_t ubMaxDark;  /* Dark Drones at once and per wave */
} tWaveLevel;

/*
 * A world's waves. Distances are pixels of flight: at cruise speed 100 px take
 * one second.
 */
typedef struct tWaveDef {
	const tWaveLevel *pLevels; /* in the order of uwFrom, the first from 0 */
	const uint8_t *pMix;       /* tFormationId, more often listed, more often */
	uint8_t ubLevelCount, ubMixCount;
	uint16_t uwQuietStart;     /* of the first sector */
	uint16_t uwSectorStart;    /* quiet start of later sectors */
	uint16_t uwSectorEnd;      /* no enemies this close to the tunnel's end */
	/*
	 * Every sector after the second one is tighter still: less between formations
	 * and between waves, down to these
	 */
	uint16_t uwGapStep, uwGapLeast, uwRestStep, uwRestLeast;
	uint16_t uwWaveLongest;
} tWaveDef;

typedef struct tWavePlan {
	uint16_t uwCount;
	tSpawn pSpawns[WAVE_MAX_SPAWNS];
} tWavePlan;

extern const tFormation g_pFormations[FORMATION_COUNT];

#define SPAWN_NO_CENTRE 0xFFFF /* uwBandRow: wX is a screen column */

/*
 * pRock holds one bit mask of rock columns per map row (top row first), uwRows
 * of them, of which the top uwEndRows are the boss's cavern. uwSector counts the sectors already flown: only the first one
 * introduces the types one by one, later ones stay dense. pWaves is the world's
 * pacing.
 */
void wavePlan(
	tWavePlan *pPlan, uint32_t ulSeed, uint16_t uwSector,
	const uint32_t *pRock, uint16_t uwRows, uint16_t uwEndRows,
	const tWaveDef *pWaves
);

/* Left top corner of member ubMember, uwT frames after the formation appeared */
void waveMemberPos(
	const tSpawn *pSpawn, uint8_t ubMember, uint16_t uwT, int16_t *pX, int32_t *pY
);

#endif

/*
 * What makes up one world: its looks (pictures and colours), flight song, the
 * numbers of its tunnel, waves and gates, and its bosses. The game only reads it. The worlds
 * of the game are listed in worlds.c, the data of one is in a file of its own
 * (veridie.c). Plain C with no Amiga dependencies.
 *
 * A new world is a new such file and a line in worlds.c, its pictures in
 * tools/gen_art.py and CMakeLists.txt. Its tile sets are laid out like those of
 * Veridie (PICTURE_ALL pictures), its song uses the samples of the others.
 */
#ifndef WORLDDEF_H
#define WORLDDEF_H

#include <stdint.h>
#include "boss.h"
#include "config.h"
#include "tunnel.h"
#include "wave.h"

/* Outer, middle and core colour of the glow of the tunnel's edges */
#define GLOW_KEYS 3

/*
 * How the tunnel of a world looks. A world goes through its looks sector by
 * sector; nothing but the picture differs, see worldDefLook().
 */
typedef struct tLookDef {
	const char *szTiles;   /* tile set of the tunnel and the gates */
	const char *szPalette; /* its 16 colours, colour 0 is the floor */
	uint32_t pGlow[2][GLOW_KEYS]; /* 0xRRGGBB, both ends of the pulse */
	/* The floor in the first and second half of a flash: crash and boss blast */
	uint32_t pFlash[2];
	/* The same for the faint tint when something is picked up */
	uint32_t pTint[2];
} tLookDef;

typedef struct tWorldDef {
	const tLookDef *pLooks; /* at most LOOK_MAX */
	uint8_t ubLookCount;
	const char *szSong;    /* of the flight, channels 0 and 1 */
	uint8_t ubSongVolume;  /* 0..64 */
	tTunnelShape sTunnel;
	tWaveDef sWaves;
	uint8_t pGateHp[GATE_HP_STEPS]; /* see gate.h */
	/* See turret.h */
	uint8_t pTurretCount[TURRET_COUNT_STEPS];
	uint8_t pTurretHp[GATE_HP_STEPS];
	const tBossDef *const *ppBosses; /* at the end of sectors, in turn */
	uint8_t ubBossCount;
} tWorldDef;

extern const tWorldDef g_sVeridie;

/* The worlds in the order of the sectors, repeated; at most WORLD_MAX */
extern const tWorldDef *const g_pWorlds[];
extern const uint8_t g_ubWorldCount;

/* The place in the list of the world of sector uwSector, counted from 0 */
static inline uint8_t worldDefIndex(uint8_t ubCount, uint16_t uwSector) {
	return uwSector % ubCount;
}

/* The place of the look of sector uwSector among those of its world */
static inline uint8_t worldDefLook(const tWorldDef *pWorld, uint16_t uwSector) {
	return uwSector % pWorld->ubLookCount;
}

/*
 * The boss at the end of sector uwSector: a world's next one each time the
 * flight comes to that world again
 */
static inline const tBossDef *worldDefBoss(
	const tWorldDef *const *ppWorlds, uint8_t ubCount, uint16_t uwSector
) {
	const tWorldDef *pWorld = ppWorlds[worldDefIndex(ubCount, uwSector)];
	return pWorld->ppBosses[(uwSector / ubCount) % pWorld->ubBossCount];
}

#endif

/*
 * Host test of the worlds: the data of every world within the engine's limits,
 * the order of the worlds and bosses by sector, and a second world of nothing
 * but other numbers, run through the game's own code. That world is only here,
 * it is not part of the game.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/arena.h"
#include "../src/capsule.h"
#include "../src/enemy.h"
#include "../src/gate.h"
#include "../src/world.h"
#include "../src/worlddef.h"

#define SEEDS 40

#define CHECK(isOk, ...) do { \
	if(!(isOk)) { \
		printf("FAIL (world): "); \
		printf(__VA_ARGS__); \
		printf("\n"); \
		exit(1); \
	} \
} while(0)

/*---------------------------------------------------------- The trial world */

/* Closed and open in turn, and no flame */
static const tBossState s_pTrialStates[] = {
	{60, 50, POSE_CLOSED, MOVE_DRIFT, ATTACK_RELEASE, 0},
	{90, 70, POSE_OPEN, MOVE_DRIFT, ATTACK_FIRE, 1},
};

static const tBossDef s_sTrialBoss = {
	.szName = "TRIAL",
	.sGfx = {
		.szParts = "data/bulwark.bm", .szLayout = "data/bulwark.lay",
		.uwShotLight = 1 << 12, .uwShotDark = 1 << 6,
	},
	.pStates = s_pTrialStates,
	.ubStateCount = 2,
	.uwHp = 40, .uwHpRound = 5,
	.ubCoreX = 64, .ubCoreHalf = 20,
	.ubMouthY = 58,
	.pGunX = {20, 108}, .ubGunY = 68,
	.pHatchX = {40, 88}, .ubHatchY = 32,
	.ubXMin = 48, .ubXMax = 144, .uwDrift = 0x80, .uwStalk = 0x100,
	.pReleaseAt = {15, 40, 65}, .ubGroupFirst = 2, .ubGroup = 3, .uwMinionFall = 0x160,
};

static const tLookDef s_sTrialLook = {
	.szTiles = "data/tiles.bm", .szPalette = "data/tiles.plt",
	.pGlow = {{0x964620, 0xE4783E, 0xFFE8D8}, {0xC06A2E, 0xFFA06C, 0xFFF4EE}},
	.pFlash = {0xDDBB99, 0x775533}, .pTint = {0x442808, 0x331A06},
};

static const tBossDef *const s_pTrialBosses[] = {&s_sTrialBoss, &g_sBulwark};

static const tWaveLevel s_pTrialLevels[] = {{0, 260, 600, 280, 5, 1}};
/* No crossers and no Dark Drones */
static const uint8_t s_pTrialMix[] = {
	FORMATION_COLUMN, FORMATION_WEDGE, FORMATION_SNAKE
};

static const tWorldDef s_sTrial = {
	.pLooks = &s_sTrialLook, .ubLookCount = 1,
	.szSong = "data/music/flight.mod", .ubSongVolume = 24,
	.sTunnel = {
		.ubStartRows = 30,
		.ubWidthMax = 12,
		.ubNarrowStart = 10, .ubNarrowSteps = 2, .ubNarrowShift = 8,
		.ubTargetMin = 6, .ubTargetRange = 10,
		.ubIslandMinWidth = 11, .ubIslandWidth = 3, .ubIslandChance = 2,
		.ubIslandMin = 3, .ubIslandRange = 4,
		.ubIslandFirst = 20, .ubIslandCooldown = 40,
		.ubCellGapMin = 30, .ubCellGapRange = 9,
	},
	.sWaves = {
		.pLevels = s_pTrialLevels, .ubLevelCount = 1,
		.pMix = s_pTrialMix, .ubMixCount = 3,
		.uwQuietStart = 1200, .uwSectorStart = 500, .uwSectorEnd = 1200,
		.uwGapStep = 4, .uwGapLeast = 120, .uwRestStep = 10, .uwRestLeast = 180,
		.uwWaveLongest = 900,
	},
	.pGateHp = {4, 5, 6},
	.ppBosses = s_pTrialBosses, .ubBossCount = 2,
};

/*------------------------------------------------------------------- Checks */

/* The hit area follows what is seen: the body is there across the whole core */
static void checkBoss(const tBossDef *pDef) {
	const tBossGfxDef *pGfx = &pDef->sGfx;
	CHECK(pDef->szName && pGfx->szParts && pGfx->szLayout, "files");
	CHECK(pDef->ubStateCount && pDef->uwHp, "%s: no states or health", pDef->szName);
	CHECK(pDef->ubXMin <= pDef->ubXMax, "%s: bounds", pDef->szName);
	/* data/x.lay is built from res/x.lay */
	char szPath[64];
	snprintf(szPath, sizeof(szPath), "../res/%s", pGfx->szLayout + 5);
	FILE *pFile = fopen(szPath, "rb");
	uint8_t pBottom[BOSS_WIDTH];
	CHECK(pFile && fread(pBottom, 1, sizeof(pBottom), pFile) == sizeof(pBottom), "%s", szPath);
	fclose(pFile);
	for(int x = pDef->ubCoreX - pDef->ubCoreHalf; x <= pDef->ubCoreX + pDef->ubCoreHalf; ++x) {
		CHECK(pBottom[x], "%s: nothing to hit at %d", pDef->szName, x);
	}
}

static void checkWorld(const tWorldDef *pWorld) {
	const tTunnelShape *pShape = &pWorld->sTunnel;
	CHECK(pWorld->ubLookCount && pWorld->ubLookCount <= LOOK_MAX, "looks");
	for(int i = 0; i < pWorld->ubLookCount; ++i) {
		const tLookDef *pLook = &pWorld->pLooks[i];
		CHECK(pLook->szTiles && pLook->szPalette, "look %d: files", i);
		CHECK(pLook->pGlow[0][2] && pLook->pGlow[1][2] && pLook->pFlash[0] && pLook->pTint[0], "look %d: colours", i);
	}
	CHECK(pWorld->szSong, "files");
	CHECK(pWorld->ubSongVolume <= 64, "song volume");
	CHECK(pShape->ubWidthMax <= TUNNEL_COLS - 2, "tunnel too wide");
	CHECK(
		pShape->ubNarrowStart <= pShape->ubWidthMax &&
		pShape->ubNarrowStart - pShape->ubNarrowSteps >= TUNNEL_MIN_SPAN, "tunnel too narrow"
	);
	CHECK(pShape->ubIslandWidth >= 3 && pShape->ubIslandMinWidth >= pShape->ubIslandWidth + 4, "island");
	CHECK(pShape->ubTargetRange && pShape->ubIslandChance && pShape->ubIslandRange && pShape->ubCellGapRange, "empty range");
	CHECK(pWorld->sWaves.ubLevelCount && !pWorld->sWaves.pLevels[0].uwFrom, "waves from 0");
	CHECK(pWorld->sWaves.ubMixCount, "no mix");
	for(int i = 0; i < pWorld->sWaves.ubMixCount; ++i) {
		CHECK(pWorld->sWaves.pMix[i] < FORMATION_COUNT, "unknown formation");
	}
	for(int i = 0; i < GATE_HP_STEPS; ++i) {
		CHECK(pWorld->pGateHp[i], "gate without health");
	}
	CHECK(pWorld->ubBossCount, "no boss");
	for(int i = 0; i < pWorld->ubBossCount; ++i) {
		checkBoss(pWorld->ppBosses[i]);
	}
}

/*------------------------------------------------------------ The game code */

static tTileBufferTileIndex s_pTiles[TUNNEL_COLS][MAP_ROWS];
static tTileBufferTileIndex *s_pColumns[TUNNEL_COLS];
static tTileBufferManager s_sMap = {s_pColumns};
static tWavePlan s_sPlan;

typedef struct tSector {
	uint32_t pRock[MAP_ROWS];
	tTileBufferTileIndex pTiles[TUNNEL_COLS][MAP_ROWS];
	tWavePlan sPlan;
} tSector;

static tSector s_sOne, s_sAgain;

/* What generateSector() of game.c does */
static void makeSector(
	const tWorldDef *pWorld, uint32_t ulSeed, uint16_t uwSector, tSector *pOut
) {
	worldGenerate(&s_sMap, ulSeed, &pWorld->sTunnel);
	gatesReset(worldGetRock(), uwSector, s_pColumns, pWorld->pGateHp);
	memset(&s_sPlan, 0, sizeof(s_sPlan));
	wavePlan(
		&s_sPlan, ulSeed, uwSector, worldGetRock(), MAP_ROWS, ARENA_APPROACH_ROW,
		&pWorld->sWaves
	);
	memcpy(pOut->pRock, worldGetRock(), sizeof(pOut->pRock));
	memcpy(pOut->pTiles, s_pTiles, sizeof(pOut->pTiles));
	pOut->sPlan = s_sPlan;
}

static int isFree(uint32_t ulRock, int32_t lX) {
	return !((ulRock >> (lX / TUNNEL_TILE_SIZE)) & 1);
}

static void checkTrialSector(const tSector *pSector, uint32_t ulSeed, uint16_t uwSector) {
	const tTunnelShape *pShape = &s_sTrial.sTunnel;
	for(int i = 0; i <= SECTOR_ROWS; ++i) {
		uint32_t ulOpen = ~pSector->pRock[MAP_ROWS - 1 - i] & ((1u << TUNNEL_COLS) - 1);
		int iFirst = __builtin_ctz(ulOpen), iLast = 31 - __builtin_clz(ulOpen);
		int iSpan = iLast - iFirst + 1;
		/* The walls move on their own and may be further apart than any chosen */
		CHECK(iSpan >= TUNNEL_MIN_SPAN && iSpan <= TUNNEL_COLS - 2, "seed %u row %d: %d wide", ulSeed, i, iSpan);
		if(i < pShape->ubStartRows) {
			CHECK(iFirst == 5 && iLast == 14, "seed %u row %d: start not straight", ulSeed, i);
		}
	}
	for(int i = 0; i < GATE_COUNT; ++i) {
		CHECK(gatesGet(i)->ubHp == s_sTrial.pGateHp[uwSector], "seed %u: gate health", ulSeed);
	}
	const tWavePlan *pPlan = &pSector->sPlan;
	CHECK(pPlan->uwCount > 10, "seed %u: %u formations", ulSeed, pPlan->uwCount);
	for(int i = 0; i < pPlan->uwCount; ++i) {
		const tSpawn *pSpawn = &pPlan->pSpawns[i];
		/* The first sector of a run brings every type once, whatever the mix */
		if(uwSector) {
			CHECK(
				pSpawn->ubFormation != FORMATION_CROSSER && pSpawn->ubFormation != FORMATION_DARK,
				"seed %u: a formation outside the mix", ulSeed
			);
		}
		if(pSpawn->ubFormation == FORMATION_DARK) {
			continue;
		}
		/* No member in rock while on the screen at the slowest flight */
		for(uint16_t t = 0; t < 600; t += 4) {
			for(uint8_t m = 0; m < pSpawn->ubCount; ++m) {
				int16_t wX;
				int32_t lY;
				waveMemberPos(pSpawn, m, t, &wX, &lY);
				int32_t lScreen = lY - (pSpawn->uwTriggerY - (int32_t)t);
				if(lScreen <= -DRONE_SIZE || lScreen >= PLAY_HEIGHT || lY < 0) {
					continue;
				}
				for(int32_t y = lY + 7; y < lY + 25; y += 8) {
					CHECK(
						isFree(pSector->pRock[y / TUNNEL_TILE_SIZE], wX + 5) &&
						isFree(pSector->pRock[y / TUNNEL_TILE_SIZE], wX + 26),
						"seed %u: formation %d in rock", ulSeed, i
					);
				}
			}
		}
	}
}

/* A fight of the trial boss with a player who stays under its core */
static void checkTrialFight(void) {
	static uint32_t pRock[MAP_ROWS];
	static tWavePlan sEmpty;
	uint8_t pBottom[BOSS_WIDTH];
	memset(pBottom, 60, sizeof(pBottom));
	for(int y = 0; y < MAP_ROWS; ++y) {
		pRock[y] = arenaCavernRow(y);
	}
	enemiesReset(&sEmpty, pRock);
	bossReset();
	bossStart(&s_sTrialBoss, 1, 0, pBottom);
	CHECK(bossGetDef() == &s_sTrialBoss, "another boss");
	CHECK(bossGetHp() == 45, "health %u", bossGetHp());
	unsigned uStates = 0;
	for(int i = 0; i < 20000 && bossGetPhase() != BOSS_DONE; ++i) {
		int32_t lCamera = ARENA_RESTART_ROW * TUNNEL_TILE_SIZE;
		enemiesUpdate(lCamera, 0, 144);
		bossUpdate(144, lCamera);
		CHECK(!bossGetFlameRows(), "a flame it does not have");
		if(bossGetPhase() == BOSS_FIGHT) {
			uStates |= 1u << bossGetState();
			int16_t wImpact;
			if(!(i % 10)) {
				bossHitByShot(bossGetX() + s_sTrialBoss.ubCoreX, 40, 1, &wImpact);
			}
		}
	}
	CHECK(uStates == 3 && bossGetPhase() == BOSS_DONE, "fight: states %u phase %d", uStates, bossGetPhase());
}

int main(void) {
	for(int x = 0; x < TUNNEL_COLS; ++x) {
		s_pColumns[x] = s_pTiles[x];
	}
	for(int i = 0; i < g_ubWorldCount; ++i) {
		checkWorld(g_pWorlds[i]);
	}
	CHECK(g_ubWorldCount <= WORLD_MAX, "too many worlds");
	CHECK(g_ubWorldCount == 1 && g_pWorlds[0] == &g_sVeridie, "the trial world is in the game");
	for(uint16_t s = 0; s < 10; ++s) {
		const tBossDef *const pInTurn[] = {&g_sBulwark, &g_sMatriarch, &g_sMantis};
		CHECK(worldDefBoss(g_pWorlds, g_ubWorldCount, s) == pInTurn[s % 3], "boss of sector %u", s);
	}
	/* Crystals, mines, hive and round again; the bosses keep their own turn */
	for(uint16_t s = 0; s < 10; ++s) {
		CHECK(worldDefLook(&g_sVeridie, s) == s % 3, "look of sector %u", s);
		CHECK(worldDefLook(&s_sTrial, s) == 0, "look of the trial world, sector %u", s);
	}
	checkWorld(&s_sTrial);

	/* Two worlds in turn, each with its own bosses in turn */
	const tWorldDef *const pWorlds[] = {&g_sVeridie, &s_sTrial};
	const tBossDef *const pWanted[] = {
		&g_sBulwark, &s_sTrialBoss, &g_sMatriarch, &g_sBulwark, &g_sMantis, &s_sTrialBoss
	};
	for(uint16_t s = 0; s < 6; ++s) {
		CHECK(worldDefIndex(2, s) == s % 2, "world of sector %u", s);
		CHECK(worldDefBoss(pWorlds, 2, s) == pWanted[s], "boss of sector %u", s);
	}

	unsigned uDiffer = 0;
	for(uint32_t ulSeed = 1; ulSeed <= SEEDS; ++ulSeed) {
		uint16_t uwSector = ulSeed % 3;
		makeSector(&g_sVeridie, ulSeed, uwSector, &s_sOne);
		makeSector(&s_sTrial, ulSeed, uwSector, &s_sAgain);
		checkTrialSector(&s_sAgain, ulSeed, uwSector);
		uDiffer += memcmp(s_sOne.pRock, s_sAgain.pRock, sizeof(s_sOne.pRock)) != 0;
		/* Nothing of the other world is left behind */
		makeSector(&g_sVeridie, ulSeed, uwSector, &s_sAgain);
		CHECK(
			!memcmp(s_sOne.pRock, s_sAgain.pRock, sizeof(s_sOne.pRock)) &&
			!memcmp(s_sOne.pTiles, s_sAgain.pTiles, sizeof(s_sOne.pTiles)) &&
			!memcmp(&s_sOne.sPlan, &s_sAgain.sPlan, sizeof(s_sOne.sPlan)),
			"seed %u: the first world is not the same after the second", ulSeed
		);
	}
	CHECK(uDiffer == SEEDS, "the trial world makes the same tunnels");
	checkTrialFight();
	printf("OK: worlds; a trial world of other numbers only, %d sectors and its boss\n", SEEDS);
	return 0;
}

/*
 * Veridie, the first world, and its bosses BULWARK, MATRIARCH and MANTIS. See
 * worlddef.h for the world, boss.h for the bosses.
 */
#include "worlddef.h"

/*
 * BULWARK, one round of its states:
 *   closed, releasing minions - opening - guns lit - two aimed shots -
 *   flame warning - flame - open and quiet - closing
 */
static const tBossState s_pBulwarkStates[] = {
	/* frames, enraged, pose, move, attack, open */
	{170, 130, POSE_CLOSED, MOVE_DRIFT, ATTACK_RELEASE, 0},
	{16, 16, POSE_HALF, MOVE_DRIFT, ATTACK_NONE, 0},
	{24, 20, POSE_AIM, MOVE_DRIFT, ATTACK_NONE, 1},
	{50, 40, POSE_OPEN, MOVE_DRIFT, ATTACK_FIRE, 1},
	{45, 40, POSE_WARN, MOVE_STALK, ATTACK_WARN, 1},
	{70, 70, POSE_OPEN, MOVE_SLOW, ATTACK_FLAME, 1},
	{80, 55, POSE_OPEN, MOVE_DRIFT, ATTACK_NONE, 1},
	{16, 16, POSE_HALF, MOVE_DRIFT, ATTACK_NONE, 0},
};

const tBossDef g_sBulwark = {
	.szName = "BULWARK",
	.sGfx = {
		.szParts = "data/bulwark.bm", .szLayout = "data/bulwark.lay",
		/* White, yellow and ivory; red and orange, see design/boss/src/lib.py */
		.uwShotLight = 1 << 4 | 1 << 10 | 1 << 12,
		.uwShotDark = 1 << 9 | 1 << 15,
	},
	.pStates = s_pBulwarkStates,
	.ubStateCount = sizeof(s_pBulwarkStates) / sizeof(s_pBulwarkStates[0]),
	.uwHp = 175, .uwHpRound = 20,
	.ubCoreX = 64, .ubCoreHalf = 13,
	.ubMouthY = 58,
	.pGunX = {8, 120}, .ubGunY = 68,
	.pHatchX = {28, 100}, .ubHatchY = 32,
	.ubXMin = 48, .ubXMax = 144,
	.uwDrift = 0x80, .uwStalk = 0x100,
	.pReleaseAt = {15, 40, 65},
	.ubGroupFirst = 2, .ubGroup = 3,
	.uwMinionFall = 0x160,
};

/*
 * MATRIARCH, narrow and restless: two short releases a round, two aimed shots
 * one after the other, each where the module is by then, and a short flame:
 *   closed, releasing - opening - open - guns lit - left shot - right shot -
 *   closing - closed, releasing - opening - open - flame warning - flame -
 *   closing
 */
static const tBossState s_pMatriarchStates[] = {
	{115, 105, POSE_CLOSED, MOVE_DRIFT, ATTACK_RELEASE, 0},
	{14, 14, POSE_HALF, MOVE_DRIFT, ATTACK_NONE, 0},
	{40, 38, POSE_OPEN, MOVE_DRIFT, ATTACK_NONE, 1},
	{20, 20, POSE_AIM, MOVE_DRIFT, ATTACK_NONE, 1},
	{22, 18, POSE_OPEN, MOVE_DRIFT, ATTACK_FIRE_LEFT, 1},
	{40, 30, POSE_OPEN, MOVE_DRIFT, ATTACK_FIRE_RIGHT, 1},
	{14, 14, POSE_HALF, MOVE_DRIFT, ATTACK_NONE, 0},
	{115, 105, POSE_CLOSED, MOVE_DRIFT, ATTACK_RELEASE, 0},
	{14, 14, POSE_HALF, MOVE_DRIFT, ATTACK_NONE, 0},
	{60, 54, POSE_OPEN, MOVE_DRIFT, ATTACK_NONE, 1},
	{40, 36, POSE_WARN, MOVE_STALK, ATTACK_WARN, 1},
	{28, 28, POSE_OPEN, MOVE_SLOW, ATTACK_FLAME, 1},
	{14, 14, POSE_HALF, MOVE_DRIFT, ATTACK_NONE, 0},
};

const tBossDef g_sMatriarch = {
	.szName = "MATRIARCH",
	.sGfx = {
		.szParts = "data/matriarch.bm", .szLayout = "data/matriarch.lay",
		/* White, ivory and pink; wine */
		.uwShotLight = 1 << 4 | 1 << 12 | 1 << 7,
		.uwShotDark = 1 << 6,
	},
	.pStates = s_pMatriarchStates,
	.ubStateCount = sizeof(s_pMatriarchStates) / sizeof(s_pMatriarchStates[0]),
	.uwHp = 90, .uwHpRound = 14,
	.ubCoreX = 64, .ubCoreHalf = 14,
	.ubMouthY = 65,
	.pGunX = {22, 106}, .ubGunY = 68,
	.pHatchX = {44, 84}, .ubHatchY = 17,
	.ubXMin = 32, .ubXMax = 160,
	.uwDrift = 0xE0, .uwStalk = 0x140,
	.pReleaseAt = {8, 55, 100},
	.ubGroupFirst = 2, .ubGroup = 2,
	.uwMinionFall = 0x160,
};

/*
 * MANTIS, slow while covered: announces its lunge, throws itself towards the
 * module as the wing cases open, and breathes fire twice:
 *   closed, releasing - claws flashing - lunge - two aimed shots -
 *   flame warning - flame - second warning - flame - open and quiet - closing
 */
static const tBossState s_pMantisStates[] = {
	{150, 120, POSE_CLOSED, MOVE_DRIFT, ATTACK_RELEASE, 0},
	{36, 30, POSE_AIM, MOVE_BRACE, ATTACK_ANNOUNCE, 0},
	{40, 36, POSE_OPEN, MOVE_LUNGE, ATTACK_NONE, 1},
	{40, 32, POSE_OPEN, MOVE_DRIFT, ATTACK_FIRE, 1},
	{40, 36, POSE_WARN, MOVE_STALK, ATTACK_WARN, 1},
	{30, 30, POSE_OPEN, MOVE_SLOW, ATTACK_FLAME, 1},
	{38, 36, POSE_WARN, MOVE_STALK, ATTACK_WARN, 1},
	{30, 30, POSE_OPEN, MOVE_SLOW, ATTACK_FLAME, 1},
	{50, 36, POSE_OPEN, MOVE_DRIFT, ATTACK_NONE, 1},
	{16, 16, POSE_HALF, MOVE_DRIFT, ATTACK_NONE, 0},
};

const tBossDef g_sMantis = {
	.szName = "MANTIS",
	.sGfx = {
		.szParts = "data/mantis.bm", .szLayout = "data/mantis.lay",
		/* White, yellow and light green; dark green */
		.uwShotLight = 1 << 4 | 1 << 10 | 1 << 3,
		.uwShotDark = 1 << 1,
	},
	.pStates = s_pMantisStates,
	.ubStateCount = sizeof(s_pMantisStates) / sizeof(s_pMantisStates[0]),
	.uwHp = 175, .uwHpRound = 20,
	.ubCoreX = 64, .ubCoreHalf = 12,
	.ubMouthY = 67,
	.pGunX = {36, 92}, .ubGunY = 68,
	.pHatchX = {49, 79}, .ubHatchY = 46,
	.ubXMin = 48, .ubXMax = 144,
	.uwDrift = 0x40, .uwStalk = 0x100,
	.pReleaseAt = {15, 40, 65},
	.ubGroupFirst = 2, .ubGroup = 3,
	.uwMinionFall = 0x120,
};

static const tBossDef *const s_pBosses[] = {
	&g_sBulwark, &g_sMatriarch, &g_sMantis
};

/* Pacing: the longer the sector, the denser */
static const tWaveLevel s_pLevels[] = {
	/* from, gap, wave, rest, alive, dark */
	{    0, 210,  650, 230, 6, 1},
	{ 3000, 170,  700, 220, 7, 1},
	{ 6000, 130,  750, 210, 8, 2},
	{10000, 100,  800, 200, 8, 2},
};

/* Formations are the point: crossers and Dark Drones are rarer */
static const uint8_t s_pMix[] = {
	FORMATION_COLUMN, FORMATION_COLUMN, FORMATION_WEDGE, FORMATION_WEDGE,
	FORMATION_WEDGE, FORMATION_SNAKE, FORMATION_SNAKE, FORMATION_SNAKE,
	FORMATION_CROSSER, FORMATION_DARK, FORMATION_DARK
};

/*
 * The crystal cave, the abandoned mines and the Voidborn hive (#31). The glow
 * of the last two is repeated in design/looks/src/tiles.py for its pictures; in
 * the mines its dimmest colour is also the light round the lamps.
 */
static const tLookDef s_pLooks[] = {
	{
		.szTiles = "data/tiles.bm",
		.szPalette = "data/tiles.plt",
		.pGlow = {
			{0x1B4696, 0x3E9BE4, 0xDDF8FF},
			{0x2E6CC0, 0x6CC6FF, 0xF4FFFF},
		},
		.pFlash = {0x99BBDD, 0x335577},
		.pTint = {0x0A2844, 0x061A33},
	},
	{
		.szTiles = "data/mines.bm",
		.szPalette = "data/mines.plt",
		.pGlow = {
			{0x643410, 0xA49C86, 0xF6F2E0},
			{0x7C4414, 0xC8C0A8, 0xFFFFF4},
		},
		.pFlash = {0xC0B098, 0x554838},
		.pTint = {0x2A2018, 0x1A140F},
	},
	{
		.szTiles = "data/hive.bm",
		.szPalette = "data/hive.plt",
		.pGlow = {
			{0x304808, 0x8CCC14, 0xF4FFC4},
			{0x446410, 0xACEC28, 0xFCFFE8},
		},
		.pFlash = {0xB890D0, 0x482858},
		.pTint = {0x24103A, 0x180A28},
	},
};

const tWorldDef g_sVeridie = {
	.pLooks = s_pLooks,
	.ubLookCount = sizeof(s_pLooks) / sizeof(s_pLooks[0]),
	.szSong = "data/music/flight.mod",
	.ubSongVolume = 32,
	.sTunnel = {
		.ubStartRows = 20,
		.ubWidthMax = 14,
		/* 8 tiles down to 5, a tile every 512 rows */
		.ubNarrowStart = 8, .ubNarrowSteps = 3, .ubNarrowShift = 9,
		.ubTargetMin = 10, .ubTargetRange = 16,
		.ubIslandMinWidth = 12, .ubIslandWidth = 4, .ubIslandChance = 4,
		.ubIslandMin = 4, .ubIslandRange = 7,
		.ubIslandFirst = 30, .ubIslandCooldown = 24,
		.ubCellGapMin = 24, .ubCellGapRange = 17,
	},
	.sWaves = {
		.pLevels = s_pLevels,
		.ubLevelCount = sizeof(s_pLevels) / sizeof(s_pLevels[0]),
		.pMix = s_pMix,
		.ubMixCount = sizeof(s_pMix),
		.uwQuietStart = 1000, /* 10 seconds */
		.uwSectorStart = 300,
		.uwSectorEnd = 1000,
		.uwGapStep = 8, .uwGapLeast = 80, .uwRestStep = 20, .uwRestLeast = 140,
		.uwWaveLongest = 1000,
	},
	/*
	 * 5 salvos at shot level 1 and 3 above it in the first sector; what can still
	 * be done in time is proven in tests/test_gate.c
	 */
	.pGateHp = {9, 10, 11},
	/* One to learn on in the first sector, then more up to the ceiling */
	.pTurretCount = {1, 4, 6, 8},
	/* 3 hits of the weakest shots, 2 of the others */
	.pTurretHp = {3, 4, 4},
	.ppBosses = s_pBosses,
	.ubBossCount = sizeof(s_pBosses) / sizeof(s_pBosses[0]),
};

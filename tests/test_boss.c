/*
 * Host test of one boss's fight (argument: 0 BULWARK, 1 MATRIARCH, 2 MANTIS)
 * and, with BULWARK, of the cavern: the table of states, damage only
 * to the open core, health over a lost life, movement, the endless loop, a
 * proof that every attack can be avoided, and a simulated player for the length
 * of the fight and the energy.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/arena.h"
#include "../src/boss.h"
#include "../src/capsule.h"
#include "../src/config.h"
#include "../src/enemy.h"
#include "../src/pickup.h"
#include "../src/score.h"
#include "../src/steer.h"
#include "../src/worlddef.h"

/* Frames the player needs before an attack is answered, during which any key */
#define REACTION 10
/* The module's left edge between walls three tiles wide */
#define X_LEFT (3 * TUNNEL_TILE_SIZE - HIT_LEFT)
#define X_RIGHT (320 - 3 * TUNNEL_TILE_SIZE - 1 - HIT_RIGHT)
#define QUARTERS ((X_RIGHT - X_LEFT) * 4 + 1)
#define WORDS ((QUARTERS + 63) / 64)
#define SPEEDS (2 * SIDE_MAX / 0x40 + 1)
#define CAMERA_Y (ARENA_RESTART_ROW * TUNNEL_TILE_SIZE)

#define CHECK(isOk, ...) do { \
	if(!(isOk)) { \
		printf("FAIL (boss): "); \
		printf(__VA_ARGS__); \
		printf("\n"); \
		exit(1); \
	} \
} while(0)

static const tBossDef *s_pDef;

/* The rows of the body's lowest pixels do not matter here, only that it is solid */
static uint8_t s_pBottom[BOSS_WIDTH];
static uint32_t s_pRock[MAP_ROWS];
static tWavePlan s_sPlan;

static void initMap(void) {
	for(int y = 0; y < MAP_ROWS; ++y) {
		s_pRock[y] = arenaCavernRow(y);
	}
	memset(s_pBottom, 60, sizeof(s_pBottom));
}

static void reset(uint8_t ubRound) {
	enemiesReset(&s_sPlan, s_pRock);
	pickupReset();
	bossReset();
	bossStart(s_pDef, ubRound, 0, s_pBottom);
}

static void step(int16_t wPlayerX) {
	/* The game's order */
	enemiesUpdate(CAMERA_Y, 0, wPlayerX);
	bossUpdate(wPlayerX, CAMERA_Y);
}

static void runTo(tBossPhase ePhase, int16_t wPlayerX) {
	for(int i = 0; i < 1000 && bossGetPhase() != ePhase; ++i) {
		step(wPlayerX);
	}
	CHECK(bossGetPhase() == ePhase, "phase %d never comes", ePhase);
}

static void checkTable(void) {
	const tBossDef *pDef = s_pDef;
	int iFlames = 0;
	for(int i = 0; i < pDef->ubStateCount; ++i) {
		const tBossState *pState = &pDef->pStates[i];
		CHECK(pState->uwFrames && pState->uwEnragedFrames <= pState->uwFrames, "state %d", i);
		if(pState->ubAttack == ATTACK_FLAME) {
			const tBossState *pWarn = &pDef->pStates[i - 1];
			CHECK(
				pWarn->ubAttack == ATTACK_WARN && pWarn->uwFrames >= 35 &&
				pWarn->uwEnragedFrames >= 35, "flame without 0.7 s of warning"
			);
			++iFlames;
		}
		if(pState->ubPose == POSE_CLOSED || pState->ubPose == POSE_HALF) {
			CHECK(!pState->isOpen, "closed jaw takes damage in state %d", i);
		}
	}
	CHECK(iFlames == (s_pDef == &g_sMantis ? 2 : 1), "flames %d", iFlames);
}

/* Shots at the core and beside it, in every state */
static void checkDamage(void) {
	reset(0);
	runTo(BOSS_FIGHT, 40);
	uint32_t ulSeen = 0;
	for(int t = 0; t < 600; ++t) {
		int16_t wImpact;
		uint16_t uwHp = bossGetHp();
		uint8_t isOpen = s_pDef->pStates[bossGetState()].isOpen;
		int16_t wCore = bossGetX() + s_pDef->ubCoreX;
		int16_t wTop = bossGetY() + 50;
		CHECK(
			bossHitByShot(wCore + s_pDef->ubCoreHalf + 1, wTop, 1, &wImpact) == BOSS_BOUNCE &&
			bossGetHp() == uwHp, "damage beside the core"
		);
		CHECK(bossHitByShot(bossGetX() - 1, wTop, 1, &wImpact) == BOSS_MISS, "hit beside the boss");
		CHECK(bossHitByShot(wCore, bossGetY() + 60, 1, &wImpact) == BOSS_MISS, "hit below the boss");
		if(!(t % 8)) {
			tBossHit eHit = bossHitByShot(wCore, wTop, 1, &wImpact);
			CHECK(eHit == (isOpen ? BOSS_DAMAGE : BOSS_BOUNCE), "state %d", bossGetState());
			CHECK(bossGetHp() == uwHp - (isOpen ? 1 : 0), "health in state %d", bossGetState());
			ulSeen |= 1uL << bossGetState();
		}
		step(40);
	}
	CHECK(ulSeen == (1uL << s_pDef->ubStateCount) - 1, "states missed: %x", ulSeen);
}

static void checkLives(void) {
	for(uint8_t ubRound = 0; ubRound <= BOSS_ROUND_MAX + 2; ++ubRound) {
		int16_t wImpact;
		int iRound = ubRound > BOSS_ROUND_MAX ? BOSS_ROUND_MAX : ubRound;
		reset(ubRound);
		CHECK(bossGetHp() == s_pDef->uwHp + iRound * s_pDef->uwHpRound, "health");
		runTo(BOSS_FIGHT, 40);
		while(!s_pDef->pStates[bossGetState()].isOpen) {
			step(40);
		}
		bossHitByShot(bossGetX() + 64, bossGetY() + 50, 50, &wImpact);
		uint16_t uwHp = bossGetHp();
		bossStart(s_pDef, ubRound, 1, s_pBottom);
		CHECK(bossGetHp() == uwHp && bossGetPhase() == BOSS_WARNING, "health lost over a life");
		runTo(BOSS_FIGHT, 40);
		CHECK(bossGetState() == 0, "a fight does not start at its first state");
		/* To the end: the death sequence runs to BOSS_DONE */
		while(!s_pDef->pStates[bossGetState()].isOpen) {
			step(40);
		}
		bossHitByShot(bossGetX() + 64, bossGetY() + 50, 255, &wImpact);
		bossHitByShot(bossGetX() + 64, bossGetY() + 50, 255, &wImpact);
		bossHitByShot(bossGetX() + 64, bossGetY() + 50, 255, &wImpact);
		CHECK(!bossGetHp() && bossGetPhase() == BOSS_DYING, "not dying");
		int iBlasts = 0;
		for(int t = 0; t < BOSS_DYING_FRAMES + BOSS_BONUS_FRAMES; ++t) {
			iBlasts += (bossUpdate(40, CAMERA_Y) & BOSS_EVENT_BLAST) != 0;
			enemiesUpdate(CAMERA_Y, 0, 40);
			CHECK(!bossIsBurning(40) && enemiesCheckCrash(40, CAMERA_Y) == CRASH_NONE, "hurt while dying");
		}
		CHECK(bossGetPhase() == BOSS_DONE && iBlasts == 1, "death sequence");
	}
}

/* At most two pixels a frame, or the body would leave ghosts in the layer */
static void checkMovement(void) {
	for(uint8_t ubRound = 0; ubRound <= BOSS_ROUND_MAX; ubRound += BOSS_ROUND_MAX) {
		for(int isRetry = 0; isRetry < 2; ++isRetry) {
			int16_t wImpact;
			reset(ubRound);
			if(isRetry) {
				bossStart(s_pDef, ubRound, 1, s_pBottom);
			}
			int16_t wX = bossGetX(), wY = bossGetY();
			srand(ubRound + 1);
			int16_t wPlayerX = 100;
			for(int t = 0; t < 4000; ++t) {
				if(!(t % 20)) {
					wPlayerX = X_LEFT + rand() % (X_RIGHT - X_LEFT);
				}
				if(t == 2000 && bossGetPhase() == BOSS_FIGHT) {
					/* Enraged from here on */
					while(!s_pDef->pStates[bossGetState()].isOpen) {
						step(wPlayerX);
					}
					bossHitByShot(bossGetX() + 64, bossGetY() + 50, bossGetHpMax() / 2 + 1, &wImpact);
					wX = bossGetX();
					wY = bossGetY();
					CHECK(bossIsDamaged(), "not damaged below half");
				}
				step(wPlayerX);
				CHECK(abs(bossGetX() - wX) <= 2 && abs(bossGetY() - wY) <= 2, "jump at %d", t);
				wX = bossGetX();
				wY = bossGetY();
				CHECK(wX >= s_pDef->ubXMin && wX <= s_pDef->ubXMax, "x %d", wX);
				CHECK(wY <= BOSS_Y_REST + BOSS_Y_BOB, "y %d", wY);
				CHECK(enemiesMinionsAlive() <= BOSS_MINIONS_ALIVE, "too many minions");
				if(bossGetFlameRows()) {
					int16_t wCore = wX + s_pDef->ubCoreX;
					CHECK(
						!bossIsBurning(X_LEFT) && !bossIsBurning(X_RIGHT) &&
						wCore - BOSS_FLAME_HALF > X_LEFT + HIT_RIGHT + 8 &&
						wCore + BOSS_FLAME_HALF < X_RIGHT + HIT_LEFT - 8,
						"no room beside the flame at boss x %d", wX
					);
				}
			}
		}
	}
}

static void checkLoop(void) {
	/* The scroll buffer is 19 tiles high and the rock texture has 20 rows */
	CHECK(!(ARENA_PERIOD % 19) && !(ARENA_PERIOD % TUNNEL_PHASES), "period");
	CHECK(!arenaLoop(ARENA_LOOP_ROW * 16) && !arenaLoop(100000), "jumps too early");
	for(int32_t y = 0; y < ARENA_LOOP_ROW * 16; y += 1) {
		int32_t lJump = arenaLoop(y);
		CHECK(lJump == ARENA_PERIOD * 16, "no jump at %d", y);
		CHECK((y + lJump) / 16 <= ARENA_FIGHT_ROW, "jumps out of the cavern at %d", y);
		/* The screen and the margins look the same after the jump */
		for(int r = -3; r < ARENA_VIEW_ROWS; ++r) {
			int a = y / 16 + r, b = (y + lJump) / 16 + r;
			if(a < 0) {
				continue;
			}
			CHECK(b < ARENA_CAVERN_END, "cavern ends at row %d", b);
			CHECK(
				arenaCavernRow(a) == arenaCavernRow(b) && arenaTextureRow(a) == arenaTextureRow(b),
				"seam at rows %d, %d", a, b
			);
		}
	}
	/* Narrow walls, moving a tile at a time; texture in step with the flight */
	for(int y = 1; y < ARENA_CAVERN_END; ++y) {
		uint32_t ulRock = arenaCavernRow(y), ulBelow = arenaCavernRow(y - 1);
		CHECK((ulRock & 0x80001) == 0x80001 && !(ulRock & 0x1FFF8), "wide wall at %d", y);
		CHECK(__builtin_popcount(ulRock ^ ulBelow) <= 2, "jagged wall at %d", y);
		CHECK(!((arenaTextureRow(y) - (MAP_ROWS - 1 - y)) % 20), "texture at %d", y);
	}
	/* From the narrowest corridor to the cavern and back to the start corridor */
	for(int iLeft = 1; iLeft + 4 < 20; ++iLeft) {
		uint32_t ulRock = 0xFFFFF & ~(((2uL << (iLeft + 3)) - 1) & ~((1uL << iLeft) - 1));
		for(int y = ARENA_APPROACH_ROW - 1; y >= ARENA_CAVERN_END; --y) {
			uint32_t ulNext = arenaWidenRow(ulRock, ulRock, y);
			CHECK(__builtin_popcount(~ulNext & ~ulRock & 0xFFFFF) >= 3, "widening closes");
			ulRock = ulNext;
		}
		CHECK(ulRock == arenaCavernRow(ARENA_CAVERN_END), "not widened from %d: %x", iLeft, ulRock);
	}
	for(int y = 0; y < ARENA_PERIOD; ++y) {
		uint32_t ulRock = arenaCavernRow(y);
		for(int i = 0; i < ARENA_EXIT_NARROW; ++i) {
			ulRock = arenaNarrowRow(ulRock, ulRock, i);
		}
		CHECK(ulRock == (0xFFFFF & ~0x7FE0), "exit corridor %x", ulRock);
	}
}

/*
 * A tile unlike both the one below and the one above it: a square stub of rock
 * or a notch of floor, a single row high
 */
static void checkStubRows(
	const uint32_t *pRock, int iTop, int iBottom, const char *szWhat, uint32_t ulSeed
) {
	for(int y = iTop + 1; y < iBottom; ++y) {
		uint32_t ulStubs = (pRock[y] ^ pRock[y - 1]) & (pRock[y] ^ pRock[y + 1]) & 0xFFFFF;
		CHECK(!ulStubs, "%s: stub at row %d columns %05x, seed %u", szWhat, y, ulStubs, ulSeed);
	}
}

#define STUB_SEEDS 2000

static void checkStubs(void) {
	static uint32_t pMap[MAP_ROWS];
	/* Whole sectors as the game makes them, then the way out of the cavern */
	for(uint32_t ulSeed = 0; ulSeed < STUB_SEEDS; ++ulSeed) {
		tTunnel sTunnel;
		int8_t bCell;
		tunnelInit(&sTunnel, ulSeed, &g_sVeridie.sTunnel);
		uint32_t ulBelow = 0, ulPrevious = 0;
		for(int i = 0; i < MAP_ROWS; ++i) {
			uint32_t ulRock = arenaFlightRow(&sTunnel, i, ulBelow, ulPrevious, &bCell);
			pMap[MAP_ROWS - 1 - i] = ulRock;
			ulBelow = ulPrevious;
			ulPrevious = ulRock;
		}
		checkStubRows(pMap, 0, MAP_ROWS - 1, "sector", ulSeed);
	}
	/* The cavern's rows go over the loop's jump, see checkLoop() */
	for(int iCamera = ARENA_LOOP_ROW - 1; iCamera <= ARENA_LOOP_ROW + ARENA_PERIOD; ++iCamera) {
		for(int y = 0; y < ARENA_CAVERN_END; ++y) {
			pMap[y] = arenaCavernRow(y);
		}
		int iLast = arenaCloseRows(pMap, iCamera);
		checkStubRows(pMap, iLast - 1, ARENA_CAVERN_END - 1, "way out", iCamera);
		for(int y = iLast; y <= iLast + ARENA_EXIT_ROWS - ARENA_EXIT_NARROW; ++y) {
			CHECK(pMap[y] == (0xFFFFF & ~0x7FE0), "exit from row %d not closed", iCamera);
		}
	}
}

/*---------------------------------------------------------------- Safety */

/*
 * Sources of harm, one bit each: the flame, the two shots and the minions by
 * their place among the enemies.
 */
#define HAZARD_FLAME 1
#define HAZARD_SHOT(i) (2 << (i))
#define HAZARD_MINION(i) (8 << (i))

#define TIMELINE 2000
#define HORIZON 128
/* For each frame and whole pixel of the module: what burns or hits there */
static uint16_t s_pHit[TIMELINE][X_RIGHT - X_LEFT + 1];

typedef struct tSet {
	uint64_t pBits[WORDS];
} tSet;

typedef struct tSpeeds {
	tSet pSets[SPEEDS];
} tSpeeds;

/* The speed after one frame of each input, from the game's own code */
static int s_pNextSpeed[SPEEDS][3];

static void initSpeeds(void) {
	for(int v = 0; v < SPEEDS; ++v) {
		for(int i = 0; i < 3; ++i) {
			int32_t lX = 0, lSpeed = v * 0x40 - SIDE_MAX;
			steerSideways(&lX, &lSpeed, i - 1);
			CHECK(!(lSpeed % 0x40) && lX == lSpeed, "steering");
			s_pNextSpeed[v][i] = (lSpeed + SIDE_MAX) / 0x40;
		}
	}
}

/* pOut bit q = pIn bit q + iBy */
static void shiftDown(tSet *pOut, const tSet *pIn, int iBy) {
	for(int w = 0; w < WORDS; ++w) {
		int iFrom = w * 64 + iBy;
		int iWord = iFrom >= 0 ? iFrom / 64 : -((-iFrom + 63) / 64);
		int iBit = iFrom - iWord * 64;
		uint64_t ulLow = iWord >= 0 && iWord < WORDS ? pIn->pBits[iWord] : 0;
		uint64_t ulHigh = iWord + 1 >= 0 && iWord + 1 < WORDS ? pIn->pBits[iWord + 1] : 0;
		pOut->pBits[w] = iBit ? (ulLow >> iBit) | (ulHigh << (64 - iBit)) : ulLow;
	}
}

/*
 * From the states of frame t + 1 which are good: for every input, from which
 * places and speeds of frame t it leads to one, not being harmed on the way.
 */
static void lead(const tSpeeds *pNext, int t, uint16_t uwMask, tSpeeds *pAfter) {
	tSet sFree = {{0}};
	for(int q = 0; q < QUARTERS; ++q) {
		if(!(s_pHit[t + 1][q / 4] & uwMask)) {
			sFree.pBits[q / 64] |= 1uLL << (q % 64);
		}
	}
	/* By the speed it arrives with: the new place is the old one plus it */
	for(int v = 0; v < SPEEDS; ++v) {
		tSet sGood;
		for(int w = 0; w < WORDS; ++w) {
			sGood.pBits[w] = pNext->pSets[v].pBits[w] & sFree.pBits[w];
		}
		shiftDown(&pAfter->pSets[v], &sGood, (v * 0x40 - SIDE_MAX) / 0x40);
	}
}

static void fill(tSpeeds *pSpeeds) {
	for(int v = 0; v < SPEEDS; ++v) {
		memset(&pSpeeds->pSets[v], 0, sizeof(tSet));
		for(int q = 0; q < QUARTERS; ++q) {
			pSpeeds->pSets[v].pBits[q / 64] |= 1uLL << (q % 64);
		}
	}
}

/*
 * The proof for one attack. A is where the module can stay clear, to the end of
 * the attack, of the walls and of the attacks already decided before. During the
 * first REACTION frames the player does not yet answer the new one: any input
 * which keeps him clear of the old ones must keep him able to escape it too.
 */
static void prove(
	int iFrom, int iTo, uint16_t uwOld, uint16_t uwNew, const char *szWhat,
	int iBot, int iRound
) {
	static tSpeeds pOld[HORIZON + 1], sBoth, sNext, sAfterOld, sAfterBoth;
	int iLength = iTo - iFrom;
	CHECK(iLength <= HORIZON, "horizon");
	fill(&pOld[iLength]);
	for(int i = iLength - 1; i >= 0; --i) {
		lead(&pOld[i + 1], iFrom + i, uwOld, &sAfterOld);
		for(int v = 0; v < SPEEDS; ++v) {
			for(int w = 0; w < WORDS; ++w) {
				pOld[i].pSets[v].pBits[w] =
					sAfterOld.pSets[s_pNextSpeed[v][0]].pBits[w] |
					sAfterOld.pSets[s_pNextSpeed[v][1]].pBits[w] |
					sAfterOld.pSets[s_pNextSpeed[v][2]].pBits[w];
			}
		}
	}
	fill(&sBoth);
	for(int i = iLength - 1; i >= 0; --i) {
		lead(&sBoth, iFrom + i, uwOld | uwNew, &sAfterBoth);
		if(i < REACTION) {
			lead(&pOld[i + 1], iFrom + i, uwOld, &sAfterOld);
		}
		for(int v = 0; v < SPEEDS; ++v) {
			for(int w = 0; w < WORDS; ++w) {
				uint64_t ulAny = 0, ulAll = ~0uLL, ulCan = 0;
				for(int u = 0; u < 3; ++u) {
					int n = s_pNextSpeed[v][u];
					ulAny |= sAfterBoth.pSets[n].pBits[w];
					if(i < REACTION) {
						ulCan |= sAfterOld.pSets[n].pBits[w];
						ulAll &= ~sAfterOld.pSets[n].pBits[w] | sAfterBoth.pSets[n].pBits[w];
					}
				}
				sNext.pSets[v].pBits[w] = i < REACTION ? ulAll & ulCan : ulAny;
			}
		}
		sBoth = sNext;
	}
	for(int v = 0; v < SPEEDS; ++v) {
		for(int q = 0; q < QUARTERS; ++q) {
			uint64_t ulBit = 1uLL << (q % 64);
			if((pOld[0].pSets[v].pBits[q / 64] & ulBit) && !(s_pHit[iFrom][q / 4] & (uwOld | uwNew))) {
				CHECK(
					sBoth.pSets[v].pBits[q / 64] & ulBit,
					"%s cannot be avoided: bot %d round %d frame %d x %d speed %d",
					szWhat, iBot, iRound, iFrom, X_LEFT + q / 4, v * 0x40 - SIDE_MAX
				);
			}
		}
	}
}

typedef struct tCommit {
	int iFrame, iLength;
	uint16_t uwOld, uwNew;
	const char *szWhat;
} tCommit;

static int s_iProofs[3];

/*
 * The fight with players who stand, chase the core or wander, and at every
 * point where an attack is decided the proof for every place and speed.
 */
static void checkSafety(void) {
	static tCommit pCommits[200];
	initSpeeds();
	for(int iRound = 0; iRound <= BOSS_ROUND_MAX; ++iRound) {
		for(int iBot = 0; iBot < 7; ++iBot) {
			int16_t wImpact;
			int isEnraged = (iBot + iRound / 2) & 1;
			reset(iRound);
			runTo(BOSS_FIGHT, 144);
			if(isEnraged) {
				while(!s_pDef->pStates[bossGetState()].isOpen) {
					step(144);
				}
				bossHitByShot(bossGetX() + 64, bossGetY() + 50, bossGetHpMax() / 2 + 1, &wImpact);
			}
			/* Two whole rounds of the table */
			int iFrames = isEnraged ? 1000 : 1200;
			int iCommits = 0, iState = -1;
			uint8_t pLocked[ENEMY_MAX] = {0}, pShot[ENEMY_SHOTS] = {0};
			uint16_t uwDecided = 0; /* attacks known and still under way */
			int iFlameEnd = 0;
			int16_t wPlayerX = 144;
			srand(iBot * 31 + iRound);
			/* What the enraging left under way was decided before the record */
			for(int i = 0; i < ENEMY_MAX; ++i) {
				const tEnemy *pEnemy = enemiesGet(i);
				if(pEnemy->ubState == ENEMY_ALIVE && (pEnemy->lMinionY >> 8) >= MINION_LOCK_Y) {
					pLocked[i] = 1;
					uwDecided |= HAZARD_MINION(i);
				}
			}
			for(int i = 0; i < ENEMY_SHOTS; ++i) {
				pShot[i] = enemiesGetShot(i)->isActive;
				uwDecided |= pShot[i] ? HAZARD_SHOT(i) : 0;
			}
			memset(s_pHit, 0, sizeof(s_pHit));
			for(int t = 0; t < iFrames + HORIZON; ++t) {
				int16_t wCore = bossGetX() + 64 - MODULE_SIZE / 2;
				if(iBot < 3) {
					wPlayerX = iBot == 0 ? X_LEFT : iBot == 1 ? 144 : X_RIGHT;
				}
				else if(iBot == 3) {
					wPlayerX += wPlayerX < wCore - 2 ? 3 : wPlayerX > wCore + 2 ? -3 : 0;
				}
				else {
					static int iWay;
					if(!(t % 25)) {
						iWay = rand() % 3 - 1;
					}
					wPlayerX += iWay * 3;
					wPlayerX = wPlayerX < X_LEFT ? X_LEFT : wPlayerX > X_RIGHT ? X_RIGHT : wPlayerX;
				}
				step(wPlayerX);

				/* What harms where, by its source */
				for(int x = X_LEFT; x <= X_RIGHT; ++x) {
					uint16_t uwHit = bossIsBurning(x) ? HAZARD_FLAME : 0;
					for(int i = 0; i < ENEMY_SHOTS; ++i) {
						const tEnemyShot *pShot = enemiesGetShot(i);
						int wX = pShot->lX >> 8, wY = pShot->lY >> 8;
						/* The boxes of enemiesCheckCrash() */
						if(
							pShot->isActive && x + HIT_RIGHT >= wX + 2 && x + HIT_LEFT < wX + 8 &&
							MODULE_SCREEN_Y + HIT_BOTTOM >= wY + 2 && MODULE_SCREEN_Y + HIT_TOP < wY + 8
						) {
							uwHit |= HAZARD_SHOT(i);
						}
					}
					for(int i = 0; i < ENEMY_MAX; ++i) {
						const tEnemy *pEnemy = enemiesGet(i);
						int wY = pEnemy->lY - CAMERA_Y;
						if(
							pEnemy->ubState == ENEMY_ALIVE && x + HIT_RIGHT >= pEnemy->wX + 5 &&
							x + HIT_LEFT < pEnemy->wX + 27 &&
							MODULE_SCREEN_Y + HIT_BOTTOM >= wY + 7 && MODULE_SCREEN_Y + HIT_TOP < wY + 25
						) {
							uwHit |= HAZARD_MINION(i);
						}
					}
					CHECK(
						!!uwHit == (bossIsBurning(x) || enemiesCheckCrash(x, CAMERA_Y) != CRASH_NONE),
						"the test's boxes differ from the game's"
					);
					s_pHit[t][x - X_LEFT] = uwHit;
				}

				if(t >= iFlameEnd) {
					uwDecided &= ~HAZARD_FLAME;
				}
				for(int i = 0; i < ENEMY_SHOTS; ++i) {
					if(!enemiesGetShot(i)->isActive) {
						uwDecided &= ~HAZARD_SHOT(i);
					}
				}
				for(int i = 0; i < ENEMY_MAX; ++i) {
					if(enemiesGet(i)->ubState != ENEMY_ALIVE) {
						uwDecided &= ~HAZARD_MINION(i);
					}
				}
				const tBossState *pState = &s_pDef->pStates[bossGetState()];
				if(bossGetState() != iState) {
					iState = bossGetState();
					if(pState->ubAttack == ATTACK_WARN && t < iFrames) {
						/* The flame's way is fixed from here to its end */
						int iLength = pState->uwFrames + pState[1].uwFrames + 2;
						pCommits[iCommits++] = (tCommit){t, iLength, uwDecided, HAZARD_FLAME, "flame"};
						uwDecided |= HAZARD_FLAME;
						iFlameEnd = t + iLength;
						for(int i = 0; i < ENEMY_MAX; ++i) {
							const tEnemy *pEnemy = enemiesGet(i);
							CHECK(
								pEnemy->ubState != ENEMY_ALIVE || (pEnemy->lMinionY >> 8) >= MINION_LOCK_Y,
								"a minion still turns as the flame is aimed"
							);
						}
					}
				}
				/* The shots fired in this frame are decided together */
				uint16_t uwFired = 0;
				for(int i = 0; i < ENEMY_SHOTS; ++i) {
					uint8_t isNowShot = enemiesGetShot(i)->isActive;
					if(isNowShot && !pShot[i]) {
						uwFired |= HAZARD_SHOT(i);
					}
					pShot[i] = isNowShot;
				}
				if(uwFired && t < iFrames) {
					pCommits[iCommits++] = (tCommit){t, 90, uwDecided, uwFired, "aimed shot"};
					uwDecided |= uwFired;
				}
				for(int i = 0; i < ENEMY_MAX; ++i) {
					const tEnemy *pEnemy = enemiesGet(i);
					uint8_t isLocked = pEnemy->ubState == ENEMY_ALIVE &&
						(pEnemy->lMinionY >> 8) >= MINION_LOCK_Y;
					if(isLocked && !pLocked[i] && t < iFrames) {
						pCommits[iCommits++] = (tCommit){t, 90, uwDecided, HAZARD_MINION(i), "minion"};
						uwDecided |= HAZARD_MINION(i);
					}
					pLocked[i] = isLocked;
				}
			}
			for(int i = 0; i < iCommits; ++i) {
				const tCommit *pCommit = &pCommits[i];
				prove(
					pCommit->iFrame, pCommit->iFrame + pCommit->iLength, pCommit->uwOld,
					pCommit->uwNew, pCommit->szWhat, iBot, iRound
				);
				++s_iProofs[pCommit->szWhat[0] == 'f' ? 0 : pCommit->szWhat[0] == 'a' ? 1 : 2];
			}
		}
	}
	CHECK(s_iProofs[0] > 20 && s_iProofs[1] > 20 && s_iProofs[2] > 60, "too little checked");
}

/*------------------------------------------------------ A simulated player */

typedef struct tResult {
	int iFrames, iHits, iMinEnergy, iKills, iCells, isWon;
} tResult;

/*
 * Holds fire, goes under the core while it is open and under minions, leaves
 * the flame, fetches what falls. It looks only every iThink frames, and a hit
 * costs no life, it is counted.
 */
static tResult play(uint8_t ubRound, uint8_t ubLevel, int iThink, int isPassive) {
	static const uint8_t pPower[SHOT_LEVELS] = {1, 2, 2};
	struct { int isOn, x, y; } pShots[SHOT_PAIRS][2];
	tResult sResult = {0, 0, ENERGY_MAX / 2, 0, 0, 0};
	int32_t lX = 144 << 8, lSpeed = 0;
	/* Arrives with half: nothing drains it on the way into the fight */
	int iEnergy = ENERGY_MAX / 2, iCooldown = 0, iTarget = 144, iShield = 0;
	int32_t lCameraY = CAMERA_Y + 5000;
	memset(pShots, 0, sizeof(pShots));
	reset(ubRound);
	runTo(BOSS_FIGHT, 144);
	for(int t = 0; t < 50 * 600; ++t) {
		int16_t wX = lX >> 8;
		--lCameraY;
		enemiesUpdate(lCameraY, 1, wX);
		bossUpdate(wX, lCameraY);
		capsuleUpdate(lCameraY, 1);
		pickupUpdate();
		if(bossGetPhase() != BOSS_FIGHT) {
			sResult.iFrames = t;
			sResult.isWon = bossGetPhase() == BOSS_DYING;
			return sResult;
		}

		if(!(t % iThink) && !isPassive) {
			int iCore = bossGetX() + 64;
			int iAttack = s_pDef->pStates[bossGetState()].ubAttack;
			/* Under the core with the nearer barrel */
			iTarget = abs(iCore - 4 - wX) < abs(iCore - 28 - wX) ? iCore - 4 : iCore - 28;
			for(int i = 0; i < ENEMY_MAX; ++i) {
				const tEnemy *pEnemy = enemiesGet(i);
				if(pEnemy->ubState == ENEMY_ALIVE && (pEnemy->lMinionY >> 8) < 170) {
					int iMinion = pEnemy->wX + 16;
					iTarget = abs(iMinion - 4 - wX) < abs(iMinion - 28 - wX) ? iMinion - 4 : iMinion - 28;
				}
			}
			for(int i = 0; i < PICKUP_MAX; ++i) {
				const tPickup *pPickup = pickupGet(i);
				if(pPickup->isActive && (pPickup->lY >> 8) > 110) {
					iTarget = pPickup->wX - 16;
				}
			}
			if(capsuleGet()->ubTimer && ubLevel < SHOT_LEVELS - 1) {
				iTarget = capsuleGet()->wX - 16;
			}
			if(iAttack == ATTACK_WARN || iAttack == ATTACK_FLAME) {
				iTarget = wX + 16 < iCore ? iCore - 60 : iCore + 30;
			}
			iTarget = iTarget < X_LEFT ? X_LEFT : iTarget > X_RIGHT ? X_RIGHT : iTarget;
		}
		int iAim = wX + (lSpeed >> 6);
		steerSideways(&lX, &lSpeed, iAim > iTarget + 3 ? -1 : iAim < iTarget - 3 ? 1 : 0);
		wX = lX >> 8;

		if(iCooldown) {
			--iCooldown;
		}
		if(!isPassive && !iCooldown) {
			for(int i = 0; i < SHOT_PAIRS; ++i) {
				if(!pShots[i][0].isOn && !pShots[i][1].isOn) {
					for(int s = 0; s < 2; ++s) {
						pShots[i][s].isOn = 1;
						pShots[i][s].x = wX + (s ? SHOT_RIGHT_X : SHOT_LEFT_X);
						pShots[i][s].y = MODULE_SCREEN_Y + SHOT_MUZZLE_Y - SHOT_LENGTH;
						enemiesForgetShot(i * 2 + s);
					}
					iCooldown = SHOT_PERIOD;
					break;
				}
			}
		}
		for(int i = 0; i < SHOT_PAIRS; ++i) {
			for(int s = 0; s < 2; ++s) {
				int16_t wImpact;
				if(!pShots[i][s].isOn) {
					continue;
				}
				pShots[i][s].y -= SHOT_SPEED + 1;
				int x = pShots[i][s].x, y = pShots[i][s].y;
				if(y + SHOT_LENGTH <= 0) {
					pShots[i][s].isOn = 0;
				}
				else if(enemiesHitByShot(
					x, SHOT_WIDTH, lCameraY + y, lCameraY + y + SHOT_LENGTH + SHOT_SPEED,
					lCameraY, i * 2 + s, ubLevel
				) >= 0) {
					pShots[i][s].isOn = 0;
				}
				else if(bossHitByShot(x + SHOT_WIDTH / 2, y, pPower[ubLevel], &wImpact) != BOSS_MISS) {
					pShots[i][s].isOn = 0;
				}
			}
		}
		iShield -= iShield > 0;
		if(!iShield && (bossIsBurning(wX) || enemiesCheckCrash(wX, lCameraY) != CRASH_NONE)) {
			++sResult.iHits;
			iShield = 60;
		}
		uint8_t ubCells = pickupCollect(wX);
		sResult.iCells += ubCells;
		iEnergy += ubCells * PICKUP_ENERGY;
		iEnergy = iEnergy > ENERGY_MAX ? ENERGY_MAX : iEnergy;
		if(capsuleCollect(wX, lCameraY)) {
			uint16_t uwEnergy = iEnergy;
			capsuleTake(&ubLevel, &uwEnergy);
			iEnergy = uwEnergy;
		}
		--iEnergy;
		sResult.iMinEnergy = iEnergy < sResult.iMinEnergy ? iEnergy : sResult.iMinEnergy;
		sResult.iKills = enemiesKillCount();
		if(iEnergy <= 0) {
			sResult.iFrames = t;
			return sResult;
		}
	}
	sResult.iFrames = 50 * 600;
	return sResult;
}

static void checkBalance(void) {
	for(uint8_t ubRound = 0; ubRound <= BOSS_ROUND_MAX; ++ubRound) {
		for(uint8_t ubLevel = 0; ubLevel < SHOT_LEVELS; ++ubLevel) {
			tResult sResult = play(ubRound, ubLevel, 10, 0);
			printf(
				"%s, simulated player, round %d level %d: %s after %.0f s, hit %d times, "
				"%d minions, %d cells, energy at least %d, boss left %d\n",
				s_pDef->szName, ubRound, ubLevel + 1, sResult.isWon ? "won" : "OUT OF ENERGY",
				sResult.iFrames / 50.0, sResult.iHits, sResult.iKills, sResult.iCells,
				sResult.iMinEnergy, bossGetHp()
			);
			CHECK(sResult.isWon, "a decent player does not win");
			if(!ubRound) {
				CHECK(sResult.iFrames >= 40 * 50 && sResult.iFrames <= 100 * 50, "length of the fight");
			}
		}
	}
	tResult sResult = play(0, 0, 10, 1);
	printf("%s, passive player: out of energy after %.0f s\n", s_pDef->szName, sResult.iFrames / 50.0);
	CHECK(!sResult.isWon && sResult.iFrames < 30 * 50, "a passive player lasts too long");
}

int main(int argc, char **argv) {
	static const tBossDef *const pBosses[] = {&g_sBulwark, &g_sMatriarch, &g_sMantis};
	int iBoss = argc > 1 ? atoi(argv[1]) : 0;
	s_pDef = pBosses[iBoss];
	initMap();
	checkTable();
	checkDamage();
	checkLives();
	checkMovement();
	if(!iBoss) {
		checkLoop();
		checkStubs();
	}
	checkSafety();
	checkBalance();
	printf(
		"OK: boss %s; safe way proven %d times for flames, %d for shots, %d for minions, "
		"rounds 0-%d, from every place and speed, %d frames to react\n",
		s_pDef->szName, s_iProofs[0], s_iProofs[1], s_iProofs[2], BOSS_ROUND_MAX, REACTION
	);
	return 0;
}

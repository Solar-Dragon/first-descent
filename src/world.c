#include "world.h"
#include "arena.h"
#include "config.h"
#include "gate.h"
#include "score.h"

/* Hitbox sample points, spaced less than a tile apart */
static const UBYTE s_pProbeX[] = {HIT_LEFT, (HIT_LEFT + HIT_RIGHT) / 2, HIT_RIGHT};
static const UBYTE s_pProbeY[] = {HIT_TOP, 13, 20, HIT_BOTTOM};

static uint32_t s_pRock[MAP_ROWS];

/*
 * The pipes of Veridie, decoration within the rock: pieces of a few tiles. The
 * rock texture under a tile depends on its place, so each tile of a piece was
 * drawn over one phase of it (tools/gen_art.py, PIPES, in the same order) and a
 * piece is laid only where the rock has those phases.
 */
#define PIPE_TILES 4

typedef struct tPipeTile {
	UBYTE ubX, ubY, ubPhase;
} tPipeTile;

static const struct {
	UBYTE ubCount;
	tPipeTile pTiles[PIPE_TILES];
} s_pPipes[] = {
	{4, {{0, 0, 1}, {1, 0, 2}, {2, 0, 3}, {3, 0, 4}}}, /* a long one */
	{3, {{0, 0, 16}, {1, 0, 17}, {2, 0, 18}}},         /* a thin pair */
	{3, {{0, 0, 12}, {1, 0, 13}, {1, 1, 9}}},          /* a bend */
	{3, {{0, 0, 6}, {0, 1, 16}, {0, 2, 2}}},           /* an upright one */
};
#define PIPE_PIECES (sizeof(s_pPipes) / sizeof(s_pPipes[0]))

/* Rock with no edge on any side, of the given phase: with or without a crystal */
static UBYTE isInnerRock(UWORD uwPicture, UBYTE ubPhase) {
	return uwPicture == PICTURE_ROCK + ubPhase || uwPicture == PICTURE_DECOR + ubPhase;
}

/* In the tunnel only: the cavern has to look the same after its loop */
static void layPipes(tTileBufferManager *pBuffer) {
	/* The piece which starts on a phase, if any */
	BYTE pByPhase[TUNNEL_PHASES];
	UWORD pFirst[PIPE_PIECES];
	UWORD uwPicture = PICTURE_PIPE;
	for(UBYTE i = 0; i < TUNNEL_PHASES; ++i) {
		pByPhase[i] = -1;
	}
	for(UBYTE i = 0; i < PIPE_PIECES; ++i) {
		pByPhase[s_pPipes[i].pTiles[0].ubPhase] = i;
		pFirst[i] = uwPicture;
		uwPicture += s_pPipes[i].ubCount;
	}

	for(UBYTE x = 0; x < TUNNEL_COLS; ++x) {
		const tTileBufferTileIndex *pColumn = pBuffer->pTileData[x];
		/* Only some places, spread over the map: most are passed over unread */
		UWORD uwHash = (UWORD)(ARENA_CAVERN_END * 29 + x * 53);
		for(UWORD y = ARENA_CAVERN_END; y < MAP_ROWS - PIPE_TILES; ++y, uwHash += 29) {
			if(uwHash & 0x18) {
				continue;
			}
			UWORD uwPhase = pColumn[y] - PICTURE_ROCK;
			if(uwPhase >= 2 * TUNNEL_PHASES) {
				continue;
			}
			if(uwPhase >= TUNNEL_PHASES) {
				uwPhase -= TUNNEL_PHASES;
			}
			BYTE bPiece = pByPhase[uwPhase];
			if(bPiece < 0) {
				continue;
			}
			const tPipeTile *pTiles = s_pPipes[bPiece].pTiles;
			UBYTE ubCount = s_pPipes[bPiece].ubCount;
			UBYTE ubFits = 0;
			while(
				ubFits < ubCount && x + pTiles[ubFits].ubX < TUNNEL_COLS &&
				isInnerRock(
					pBuffer->pTileData[x + pTiles[ubFits].ubX][y + pTiles[ubFits].ubY],
					pTiles[ubFits].ubPhase
				)
			) {
				++ubFits;
			}
			if(ubFits < ubCount) {
				continue;
			}
			for(UBYTE i = 0; i < ubCount; ++i) {
				pBuffer->pTileData[x + pTiles[i].ubX][y + pTiles[i].ubY] = pFirst[bPiece] + i;
			}
		}
	}
}

const uint32_t *worldGetRock(void) {
	return s_pRock;
}

void worldGenerate(
	tTileBufferManager *pBuffer, ULONG ulSeed, const tTunnelShape *pShape
) {
	tTunnel sTunnel;
	uint8_t pTiles[TUNNEL_COLS];
	int8_t bCellCur, bCellNext;

	tunnelInit(&sTunnel, ulSeed, pShape);
	tunnelAddGates(&sTunnel);
	ULONG ulCur = arenaFlightRow(&sTunnel, 0, 0, 0, &bCellCur);
	ULONG ulBelow = ulCur;

	for(UWORD uwRow = 0; uwRow < MAP_ROWS; ++uwRow) {
		ULONG ulAbove = arenaFlightRow(
			&sTunnel, uwRow + 1, ulBelow, ulCur, &bCellNext
		);
		/* Flight goes up, so row 0 is at the bottom of the map. */
		UWORD uwY = MAP_ROWS - 1 - uwRow;
		tunnelBuildPictures(
			ulBelow, ulCur, ulAbove,
			uwY < ARENA_CAVERN_END ? arenaTextureRow(uwY) : uwRow, pTiles
		);
		if(bCellCur >= 0) {
			pTiles[bCellCur] = TILE_CELL;
		}
		s_pRock[uwY] = ulCur;
		for(UBYTE x = 0; x < TUNNEL_COLS; ++x) {
			pBuffer->pTileData[x][uwY] = pTiles[x];
		}
		ulBelow = ulCur;
		ulCur = ulAbove;
		bCellCur = bCellNext;
	}
	layPipes(pBuffer);
}

UWORD worldCloseCavern(tTileBufferManager *pBuffer, UWORD uwCameraRow) {
	UWORD uwFirst = uwCameraRow - ARENA_EXIT_GAP;
	UWORD uwLast = arenaCloseRows(s_pRock, uwCameraRow);
	/* The row below the first one changes its shape too, it is not drawn yet */
	for(UWORD y = uwFirst + 1; y >= uwLast; --y) {
		uint8_t pTiles[TUNNEL_COLS];
		tunnelBuildPictures(
			s_pRock[y + 1], s_pRock[y], s_pRock[y - 1], MAP_ROWS - 1 - y, pTiles
		);
		for(UBYTE x = 0; x < TUNNEL_COLS; ++x) {
			pBuffer->pTileData[x][y] = pTiles[x];
		}
	}
	return uwLast;
}

void worldRestoreCells(tTileBufferManager *pBuffer, UWORD uwRows) {
	for(UBYTE x = 0; x < TUNNEL_COLS; ++x) {
		tTileBufferTileIndex *pColumn = pBuffer->pTileData[x];
		for(UWORD y = 0; y < uwRows; ++y) {
			/* Collected, shot down or only cracked */
			if(pColumn[y] == TILE_CELL_USED || mapPictureIsCell(pColumn[y])) {
				pColumn[y] = TILE_CELL;
			}
		}
	}
}

UBYTE worldIsCrash(const tTileBufferManager *pBuffer, WORD wX, UWORD uwY) {
	for(UBYTE j = 0; j < sizeof(s_pProbeY); ++j) {
		UWORD uwPointY = uwY + s_pProbeY[j];
		for(UBYTE i = 0; i < sizeof(s_pProbeX); ++i) {
			UWORD uwPointX = wX + s_pProbeX[i];
			UWORD uwTile = pBuffer->pTileData[uwPointX >> 4][uwPointY >> 4];
			if(mapPictureIsSolid(uwTile, uwPointX & 15, uwPointY & 15)) {
				return 1;
			}
		}
	}
	return 0;
}

/*
 * Is this pixel of a tile part of an energy cell? Rarely asked: kept out of the
 * loop which every flying shot runs through each frame.
 */
static __attribute__((noinline)) UBYTE isCellPixel(UWORD uwPicture, UBYTE ubX, UBYTE ubY) {
	return ubX >= CELL_LEFT && ubX <= CELL_RIGHT && ubY >= CELL_TOP &&
		ubY <= CELL_BOTTOM && mapPictureIsCell(uwPicture);
}

/* Whether a picture may be a cell: whole, or cracked among the last pictures */
static inline UBYTE isMaybeCell(UWORD uwPicture) {
	return uwPicture == TILE_CELL || uwPicture >= PICTURE_CELL_HIT;
}

LONG worldFindStop(
	const tTileBufferManager *pBuffer, UWORD uwX, LONG lFrom, LONG lTo, LONG lCellTop
) {
	const tTileBufferTileIndex *pLeft = pBuffer->pTileData[uwX >> 4];
	const tTileBufferTileIndex *pRight = pBuffer->pTileData[(uwX + 1) >> 4];
	UBYTE ubLeftX = uwX & 15, ubRightX = (uwX + 1) & 15;
	lTo = MAX(lTo, 0);
	LONG lY = lFrom;
	while(lY >= lTo) {
		UWORD uwRow = lY >> 4;
		UWORD uwLeft = pLeft[uwRow], uwRight = pRight[uwRow];
		/* Floor and the two cell pictures come before the rock */
		if(uwLeft < PICTURE_ROCK && uwRight < PICTURE_ROCK) {
			/* Nothing solid in these tiles, maybe a cell */
			if(uwLeft == TILE_CELL || uwRight == TILE_CELL) {
				LONG lEnd = MAX(MAX(lY & ~15, lTo), lCellTop);
				for(LONG l = lY; l >= lEnd; --l) {
					if(
						isCellPixel(uwLeft, ubLeftX, l & 15) ||
						isCellPixel(uwRight, ubRightX, l & 15)
					) {
						return l;
					}
				}
			}
			lY = (lY & ~15) - 1;
		}
		else if(
			mapPictureIsSolid(uwLeft, ubLeftX, lY & 15) ||
			mapPictureIsSolid(uwRight, ubRightX, lY & 15) || (
				(isMaybeCell(uwLeft) || isMaybeCell(uwRight)) && lY >= lCellTop && (
					isCellPixel(uwLeft, ubLeftX, lY & 15) ||
					isCellPixel(uwRight, ubRightX, lY & 15)
				)
			)
		) {
			return lY;
		}
		else {
			--lY;
		}
	}
	return -1;
}

tCellHit worldHitCell(
	tTileBufferManager *pBuffer, UWORD uwX, LONG lY, WORD *pX, LONG *pY
) {
	UWORD uwRow = lY >> 4;
	for(UBYTE i = 0; i < 2; ++i, ++uwX) {
		UWORD uwCol = uwX >> 4;
		UWORD uwPicture = pBuffer->pTileData[uwCol][uwRow];
		if(!isCellPixel(uwPicture, uwX & 15, lY & 15)) {
			continue;
		}
		*pX = uwCol * TUNNEL_TILE_SIZE + TUNNEL_TILE_SIZE / 2;
		*pY = (LONG)uwRow * TUNNEL_TILE_SIZE + TUNNEL_TILE_SIZE / 2;
		/* The picture holds the number of hits */
		UBYTE ubHits = uwPicture == TILE_CELL ? 1 : uwPicture - PICTURE_CELL_HIT + 2;
		tileBufferSetTile(
			pBuffer, uwCol, uwRow,
			ubHits < CELL_HITS ? PICTURE_CELL_HIT + ubHits - 1 : TILE_CELL_USED
		);
		if(ubHits < CELL_HITS) {
			return CELL_DAMAGE;
		}
		scoreAdd(SCORE_CELL);
		return CELL_DESTROYED;
	}
	return CELL_MISS;
}

UBYTE worldCollectCells(tTileBufferManager *pBuffer, WORD wX, UWORD uwY) {
	UBYTE ubCount = 0;
	UWORD uwEndX = (wX + HIT_RIGHT) >> 4;
	UWORD uwEndY = (uwY + HIT_BOTTOM) >> 4;

	for(UWORD x = (wX + HIT_LEFT) >> 4; x <= uwEndX; ++x) {
		for(UWORD y = (uwY + HIT_TOP) >> 4; y <= uwEndY; ++y) {
			if(mapPictureIsCell(pBuffer->pTileData[x][y])) {
				tileBufferSetTile(pBuffer, x, y, TILE_CELL_USED);
				++ubCount;
			}
		}
	}
	return ubCount;
}

#include "display.h"
#include <ace/managers/copper.h>
#include <ace/utils/custom.h>
#include <ace/utils/fetchmode.h>
#include "config.h"

/* BPLCON0: composite colour, dual playfield, 8 bitplanes (BPU3) */
#define BPLCON0_DUAL (BV(9) | BV(10) | BV(4))
/* BPLCON2: sprites in front of both playfields... */
#define BPLCON2_HUD ((4 << 3) | 4)
/* ...and PF2PRI, the drones in front of the tunnel, not in front of the HUD */
#define BPLCON2_PLAY (BV(6) | BPLCON2_HUD)
/* The same with PF2P 0: the drones' playfield in front of the sprites too */
#define BPLCON2_MENU (BV(6) | 4)
/* BPLCON4: the sprites' palette bank, low byte */
#define BPLCON4_SPRITES ((SPRITE_COLOR_BASE >> 4) * 0x11)
/*
 * BPLAM, high byte, XORs the bitplane colour index: the HUD is drawn with the
 * colours 16-31, which the pulsing glow of the tunnel never touches.
 */
#define BPLCON4_HUD ((DISPLAY_DRONE_COLOR_BASE << 8) | BPLCON4_SPRITES)

#define BPP 4
#define LINE_BYTES 40 /* one bitplane line */
/* Position of the first pointer move within ACE's copper blocks */
#define HUD_FIRST_PTR 5    /* after DDFSTOP, DDFSTRT, both modulos, BPLCON1 */
#define SCROLL_FIRST_PTR 1 /* after BPLCON1 */

static tCopList *s_pCopList;
static tCopBlock *s_pTop, *s_pPlay;

void displaySetLayer(const tBitMap *pLayer) {
	/*
	 * The layer's fetch runs on from the HUD into the playfield: under the HUD it
	 * reads the last rows of the margin, which the opaque HUD hides.
	 */
	ULONG ulBase = (ULONG)pLayer->Planes[0] +
		(DISPLAY_LAYER_MARGIN - HUD_HEIGHT) * (BPP * LINE_BYTES);
	s_pTop->uwCurrCount = 0;
	copMove(s_pCopList, s_pTop, &g_pCustom->bplcon0, BPLCON0_DUAL);
	copMove(s_pCopList, s_pTop, &g_pCustom->bplcon2, BPLCON2_HUD);
	copMove(s_pCopList, s_pTop, &g_pCustom->bplcon4, BPLCON4_HUD);
	for(UBYTE i = 0; i < BPP; ++i) {
		/* The even bitplanes are playfield 2 */
		ULONG ulPlane = ulBase + i * LINE_BYTES;
		copMove(s_pCopList, s_pTop, &g_pBplFetch[2 * i + 1].uwHi, ulPlane >> 16);
		copMove(s_pCopList, s_pTop, &g_pBplFetch[2 * i + 1].uwLo, ulPlane & 0xFFFF);
	}
}

/*
 * Rewrites BPP pairs of pointer moves to the odd bitplanes, ubBytes further on.
 * ubFirstPlane and bStep give the order in which ACE has written the planes.
 */
static void movePointers(
	tCopCmd *pCmds, UBYTE ubFirstPlane, BYTE bStep, UBYTE ubBytes
) {
	UBYTE ubPlane = ubFirstPlane;
	for(UBYTE i = 0; i < BPP; ++i, ubPlane += bStep) {
		tCopCmd *pHigh = &pCmds[2 * i], *pLow = pHigh + 1;
		ULONG ulAddr = ((ULONG)pHigh->sMove.bfValue << 16) | pLow->sMove.bfValue;
		ulAddr += ubBytes;
		copSetMove(&pHigh->sMove, &g_pBplFetch[2 * ubPlane].uwHi, ulAddr >> 16);
		copSetMove(&pLow->sMove, &g_pBplFetch[2 * ubPlane].uwLo, ulAddr & 0xFFFF);
	}
}

void displaySetMenu(UBYTE isMenu) {
	s_pPlay->uwCurrCount = 0;
	copMove(
		s_pCopList, s_pPlay, &g_pCustom->bplcon2,
		isMenu ? BPLCON2_MENU : BPLCON2_PLAY
	);
	copMove(s_pCopList, s_pPlay, &g_pCustom->bplcon4, BPLCON4_SPRITES);
}

void displayCreate(
	const tView *pView, const tSimpleBufferManager *pHud, const tBitMap *pLayer
) {
	s_pCopList = pView->pCopList;
	/* The top of the frame, and the first line of the playfield */
	s_pTop = copBlockCreate(s_pCopList, 3 + 2 * BPP, 0, 0);
	s_pPlay = copBlockCreate(s_pCopList, 2, 0, pView->ubPosY + HUD_HEIGHT);
	copMove(s_pCopList, s_pPlay, &g_pCustom->bplcon2, BPLCON2_PLAY);
	copMove(s_pCopList, s_pPlay, &g_pCustom->bplcon4, BPLCON4_SPRITES);
	displaySetLayer(pLayer);
	/* ACE writes these once, planes in rising order */
	movePointers(&pHud->pCopBlock->pCmds[HUD_FIRST_PTR], 0, 1, 0);
}

void displayDestroy(void) {
	copBlockDestroy(s_pCopList, s_pTop);
	copBlockDestroy(s_pCopList, s_pPlay);
}

/*
 * ACE's scroll buffer starts the bitplane fetch one block early to scroll
 * sideways, also when X scrolling is disabled. With 64-bit fetch that early
 * start takes the DMA slots of sprites 1 and up, so it is undone here, and the
 * pointers are moved to the odd bitplanes on the way.
 */
void displayFixScroll(tScrollBufferManager *pScroll) {
	const tVPort *pVPort = pScroll->sCommon.pVPort;
	UBYTE ubBytes = fetchModeGetScrollPrefetchBytes(pVPort);

	/* BPLCON1, the pointers, then DDFSTRT, both modulos and DDFSTOP */
	tCopCmd *pCmds = &pScroll->pStartBlock->pCmds[SCROLL_FIRST_PTR];
	/* ACE's scroll buffer writes the planes from the last one */
	movePointers(pCmds, BPP - 1, -1, ubBytes);
	copSetMoveVal(&pCmds[2 * BPP].sMove, fetchModeGetDDfStrt(pVPort));
	UWORD uwModulo = pScroll->pBack->BytesPerRow - (pVPort->uwWidth >> 3);
	copSetMoveVal(&pCmds[2 * BPP + 1].sMove, uwModulo);
	copSetMoveVal(&pCmds[2 * BPP + 2].sMove, uwModulo);

	/* The second block exists while the buffer wraps within the screen */
	if(!pScroll->pBreakBlock->ubDisabled) {
		movePointers(pScroll->pBreakBlock->pCmds, BPP - 1, -1, ubBytes);
	}
}

void displayPrepare(const tView *pView) {
	tCopList *pCopList = pView->pCopList;
	tCopList *pShown = g_sCopManager.pCopList;
	g_sCopManager.pCopList = pCopList;
	/*
	 * copProcessBlocks() twice, once a buffer, but without copSwapBuffers(): it
	 * gives the copper the list, and an allocation waits for a vertical blank,
	 * which would put it on the screen.
	 */
	for(UBYTE i = 0; i < 2; ++i) {
		UBYTE ubStatus = 0;
		if(pCopList->ubStatus & STATUS_REALLOC) {
			ubStatus = copBfrRealloc();
		}
		if(pCopList->ubStatus & STATUS_REORDER) {
			copReorderBlocks();
		}
		if(pCopList->ubStatus & STATUS_UPDATE) {
			ubStatus |= copUpdateFromBlocks();
		}
		pCopList->ubStatus = ubStatus;
		tCopBfr *pBuilt = pCopList->pBackBfr;
		pCopList->pBackBfr = pCopList->pFrontBfr;
		pCopList->pFrontBfr = pBuilt;
	}
	g_sCopManager.pCopList = pShown;
}

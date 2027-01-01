/*
 * The screen: AGA dual playfield of 4+4 bitplanes. Playfield 1 holds the HUD and
 * the scrolled tunnel, playfield 2 the screen-fixed layer of the drones.
 *
 * ACE knows neither dual playfield nor 64-bit fetch without X scrolling, so this
 * module adds copper blocks of its own and rewrites ACE's. Everything which
 * depends on the layout of ACE's copper blocks is in display.c.
 */
#ifndef DISPLAY_H
#define DISPLAY_H

#include <ace/managers/viewport/scrollbuffer.h>
#include <ace/managers/viewport/simplebuffer.h>
#include <ace/utils/extview.h>

/* BPLCON3 bits to keep on every colour write: PF2OF, drones use colours 16-31 */
#define DISPLAY_BPLCON3 (4 << 10)
#define DISPLAY_DRONE_COLOR_BASE 16

/*
 * pHud is the buffer of the first viewport, HUD_HEIGHT lines of 4 bitplanes.
 * pLayer is the first bitmap of the drones' layer to show, see displaySetLayer().
 */
void displayCreate(
	const tView *pView, const tSimpleBufferManager *pHud, const tBitMap *pLayer
);

void displayDestroy(void);

/*
 * Shows another layer bitmap with the next copProcessBlocks(). It is 320 px
 * wide, interleaved, and its row DISPLAY_LAYER_MARGIN is the top of the playfield.
 */
void displaySetLayer(const tBitMap *pLayer);

#define DISPLAY_LAYER_MARGIN 28

/*
 * For a menu drawn into the layer: the sprites of the playfield go behind it,
 * still before the tunnel. Takes effect with the next copProcessBlocks().
 */
void displaySetMenu(UBYTE isMenu);

/*
 * Builds both copper buffers of a view without showing it, whatever is on the
 * screen stays. For any view before its first viewLoad(): ACE allocates them
 * only then, and an allocation in play would forget the keys held.
 */
void displayPrepare(const tView *pView);

/*
 * Call after every scrollBufferProcess() which gets published, including the
 * ones done by tileBufferRedrawAll().
 */
void displayFixScroll(tScrollBufferManager *pScroll);

#endif

/*
 * A full screen picture, 320x256 in 256 colours with its own palette, in a view
 * of its own, and a patch of it blinking over it (PRESS FIRE). Created once and
 * kept, so showing it needs neither the disk nor the system.
 */
#ifndef PICTURE_H
#define PICTURE_H

#include <ace/managers/viewport/simplebuffer.h>
#include <ace/utils/extview.h>

#define PICTURE_BLINK_FRAMES 25 /* half a period */

typedef struct tPictureDef {
	const char *szBitmap;  /* 320x256, 8 bitplanes, interleaved */
	const char *szPalette; /* its 256 colours */
	/* The patch twice, hidden above and shown below, see tools/gen_art.py */
	const char *szBlink;
	UWORD uwBlinkX, uwBlinkY; /* x in whole words */
	UWORD uwBlinkWidth, uwBlinkHeight;
} tPictureDef;

typedef struct tPicture {
	const tPictureDef *pDef;
	tView *pView;
	tVPort *pVPort;
	tSimpleBufferManager *pBuffer; /* pBuffer->pBack is the picture itself */
	tBitMap *pBlink;
	UBYTE ubFrame;
	UBYTE isBlinking;
} tPicture;

tPicture *pictureCreate(const tPictureDef *pDef);
void pictureDestroy(tPicture *pPicture);

/*
 * Loads the picture's view. Switches the sprites off, whoever loads another view
 * afterwards switches them on again.
 */
void pictureShow(tPicture *pPicture);
/* The same as it is drawn now, after pictureHideBlink() */
void pictureShowStill(tPicture *pPicture);

/* Call once a frame while shown: waits for the end of the frame and blinks. */
void pictureProcess(tPicture *pPicture);

/* Removes the patch until the next pictureShow() or pictureShowBlink() */
void pictureHideBlink(tPicture *pPicture);
/* The patch blinks again, shown first */
void pictureShowBlink(tPicture *pPicture);

#endif

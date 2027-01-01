/*
 * The screens of the story on the display: a picture of 320x144 in 32 colours
 * with its words below, in a view of its own. All is loaded at the start. The
 * intro's pictures are freed after it; the last one stays drawn in the view.
 */
#ifndef STORYGFX_H
#define STORYGFX_H

#include <ace/types.h>

/* Call with the system in use */
void storyGfxCreate(void);
void storyGfxDestroy(void);
/* Draws the first screen and calls displayPrepare() */
void storyGfxPrepare(void);

/*
 * Draws a screen and loads the view. Switches the sprites off, whoever loads
 * another view afterwards switches them on again.
 */
void storyGfxShow(UBYTE ubScreen);

/* Call once a frame while shown: waits for the end of the frame */
void storyGfxProcess(void);

/*
 * After the intro, with another view loaded: draws screen 4 ahead and frees the
 * pictures. From then on only screen 4 can be shown.
 */
void storyGfxRelease(void);

#endif

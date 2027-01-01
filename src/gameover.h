/*
 * The Game Over screen: its picture, the result of the game and the best one,
 * which is the first of the table of best results, or this one if higher.
 */
#ifndef GAMEOVER_H
#define GAMEOVER_H

#include <ace/types.h>

void gameOverCreate(void);
/* Call once with the system unused, before the first gameOverShow() */
void gameOverPrepare(void);
void gameOverDestroy(void);

/*
 * Shows the screen and returns whether the result beats the table, which is to
 * be loaded by then
 */
UBYTE gameOverShow(ULONG ulResult);
/* Call once a frame while shown */
void gameOverProcess(void);
/* Removes PRESS FIRE, the screen stays until another view is loaded */
void gameOverHide(void);

#endif

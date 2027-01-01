/*
 * The songs, made by tools/music/gen_music.py and played by ACE's ptplayer in
 * its interrupts: that of the title and each world's flight song, all with the
 * same samples. The title song uses all four channels, a flight song only 0 and
 * 1, which leaves 2 and 3 to the sound effects.
 */
#ifndef MUSIC_H
#define MUSIC_H

#include <ace/types.h>
#include "config.h"

/* A song is its number: the title's, then one for each world of worlds.c */
typedef UBYTE tSong;
#define SONG_TITLE 0
#define SONG_FLIGHT(ubWorld) ((tSong)(1 + (ubWorld)))
#define SONG_MAX (1 + WORLD_MAX)

/* Loads all songs into memory; call while the system is in use */
void musicCreate(void);
/* Frees them; call after sfxEnd() and while the system is in use */
void musicDestroy(void);

/*
 * Starts a song from its beginning. Cuts every sound effect, so ask for those
 * of the same moment afterwards.
 */
void musicPlay(tSong eSong);
/* Fades the song out within half a second; silence until the next musicPlay() */
void musicFadeOut(void);
/* Switches the music, not the effects, off or on again */
void musicToggle(void);

/*
 * Holds the music where it is, silent, or lets it go on from there. Effects are
 * stopped with sfxStop(). musicPlay() ends the pause too.
 */
void musicPause(UBYTE isPaused);

/* Once a frame */
void musicProcess(void);

#endif

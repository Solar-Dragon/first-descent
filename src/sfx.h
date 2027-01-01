/* Sound effects, made by tools/gen_sfx.py and played by ACE's ptplayer. */
#ifndef SFX_H
#define SFX_H

#include <ace/types.h>

typedef enum tSfxId {
	SFX_SHOT_1, /* the three shot levels follow each other */
	SFX_SHOT_2,
	SFX_SHOT_3,
	SFX_HIT,
	SFX_BOOM_1,
	SFX_BOOM_2,
	SFX_MECH_BOOM,
	SFX_CELL,
	SFX_CAPSULE,
	SFX_BONUS,
	SFX_CHARGE,
	SFX_DARK_SHOT,
	SFX_LOW_ENERGY,
	SFX_START,
	SFX_GAME_OVER,
	SFX_BOSS_WARNING,
	SFX_BOUNCE,
	SFX_CORE_HIT,
	SFX_FLAME,
	SFX_BOSS_BOOM,
	SFX_CHECKPOINT,
	SFX_COUNT
} tSfxId;

/* Loads all samples into chip memory; call while the system is in use */
void sfxCreate(void);
/* Takes over the audio hardware and CIA-B; call after systemUnuse() */
void sfxStart(void);
/* Silences and gives them back; call before systemUse() */
void sfxEnd(void);
/* Frees the samples; call while the system is in use */
void sfxDestroy(void);

/* Once a frame */
void sfxProcess(void);

/*
 * Plays a sound unless both voices are busy with more important ones. wX is the
 * screen column it comes from, which picks the side of the positional sounds.
 */
void sfxPlay(tSfxId eSfx, WORD wX);

void sfxStop(void);

#ifdef AUTOPILOT
/* What the music does, noted in the log of the sounds */
#define SFX_LOG_RESUME 247
#define SFX_LOG_PAUSE 248
#define SFX_LOG_POSITION 249 /* with the song's position in ticks */
#define SFX_LOG_MUSIC_ON 250
#define SFX_LOG_MUSIC_OFF 251
#define SFX_LOG_FADE 252
#define SFX_LOG_FLIGHT_SONG 253
#define SFX_LOG_TITLE_SONG 254
void sfxLog(UBYTE ubEvent, UWORD uwValue);
#endif

#endif

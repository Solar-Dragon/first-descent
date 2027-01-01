/*
 * Off and faded out are a master volume of zero, which ptplayer does not apply
 * to sound effects. A song switched off goes on unheard, so it comes back where
 * it would be by now; a faded one is stopped.
 */
#include "music.h"
#include <ace/managers/ptplayer.h>
#include <ace/utils/custom.h>
#include "data.h"
#include "sfx.h"
#include "worlddef.h"

#define FADE_FRAMES 25
/* Master volume of the title song, 0..64; those of the flight are a world's */
#define TITLE_VOLUME 48

static UBYTE s_pVolumes[SONG_MAX];
static tPtplayerMod *s_pMods[SONG_MAX];
static tPtplayerSamplePack *s_pSamples; /* shared by all */
static tSong s_eSong;
static UBYTE s_isOff;
static UBYTE s_ubFade; /* frames of the fade still to go */
static UBYTE s_isStopped;
static UBYTE s_isPaused;

static void applyVolume(void) {
	UWORD uwVolume = 0;
	if(!s_isOff && !s_isStopped && !s_isPaused) {
		uwVolume = s_pVolumes[s_eSong];
		if(s_ubFade) {
			uwVolume = uwVolume * s_ubFade / FADE_FRAMES;
		}
	}
	ptplayerSetMasterVolume(uwVolume);
}

void musicCreate(void) {
	s_pSamples = ptplayerSampleDataCreateFromFd(
		dataOpen("data/music/music.samplepack")
	);
	s_pVolumes[SONG_TITLE] = TITLE_VOLUME;
	s_pMods[SONG_TITLE] = ptplayerModCreateFromFd(dataOpen("data/music/title.mod"));
	for(UBYTE i = 0; i < g_ubWorldCount; ++i) {
		s_pVolumes[SONG_FLIGHT(i)] = g_pWorlds[i]->ubSongVolume;
		s_pMods[SONG_FLIGHT(i)] = ptplayerModCreateFromFd(dataOpen(g_pWorlds[i]->szSong));
	}
}

void musicDestroy(void) {
	for(UBYTE i = 0; i < SONG_MAX; ++i) {
		if(s_pMods[i]) {
			ptplayerModDestroy(s_pMods[i]);
		}
	}
	if(s_pSamples) {
		ptplayerSamplePackDestroy(s_pSamples);
	}
}

void musicPlay(tSong eSong) {
	if(!s_pSamples || !s_pMods[eSong]) {
		return;
	}
	/*
	 * Silent while switching: a DMA start which the old song has still pending
	 * must not be heard, on channels the new one may never touch.
	 */
	ptplayerSetMasterVolume(0);
	ptplayerEnableMusic(0);
	ptplayerLoadMod(s_pMods[eSong], s_pSamples, 0);
	for(UBYTE i = 0; i < 4; ++i) {
		g_pCustom->aud[i].ac_vol = 0;
	}
	s_eSong = eSong;
	s_ubFade = 0;
	s_isStopped = 0;
	s_isPaused = 0;
	applyVolume();
	ptplayerEnableMusic(1);
#ifdef AUTOPILOT
	sfxLog(eSong == SONG_TITLE ? SFX_LOG_TITLE_SONG : SFX_LOG_FLIGHT_SONG, 0);
#endif
}

void musicFadeOut(void) {
	s_ubFade = FADE_FRAMES;
#ifdef AUTOPILOT
	sfxLog(SFX_LOG_FADE, 0);
#endif
}

void musicToggle(void) {
	s_isOff = !s_isOff;
	applyVolume();
#ifdef AUTOPILOT
	sfxLog(s_isOff ? SFX_LOG_MUSIC_OFF : SFX_LOG_MUSIC_ON, 0);
#endif
}

void musicPause(UBYTE isPaused) {
	s_isPaused = isPaused;
	/* The player keeps its place; its looped notes go on at volume zero */
	ptplayerEnableMusic(!isPaused && !s_isStopped);
	applyVolume();
#ifdef AUTOPILOT
	sfxLog(isPaused ? SFX_LOG_PAUSE : SFX_LOG_RESUME, 0);
#endif
}

#ifdef AUTOPILOT
/*
 * Where the song is, twice a second, for the test of its tempo: rows played
 * times six, plus the tick within the row. ACE's header does not declare these.
 */
const struct _tModVoice *ptplayerGetCurrentVoices(void);
void ptplayerGetVoiceProgress(UWORD *pCurr, UWORD *pMax);

static void logPosition(void) {
	static UBYTE s_ubWait;
	if(s_isStopped || ++s_ubWait < 25) {
		return;
	}
	s_ubWait = 0;
	UWORD uwRow = (
		(const UBYTE *)ptplayerGetCurrentVoices() - s_pMods[s_eSong]->pPatterns
	) / 16;
	UWORD uwTick, uwSpeed;
	ptplayerGetVoiceProgress(&uwTick, &uwSpeed);
	sfxLog(SFX_LOG_POSITION, uwRow * uwSpeed + uwTick);
}
#endif

void musicProcess(void) {
#ifdef AUTOPILOT
	logPosition();
#endif
	if(!s_ubFade) {
		return;
	}
	if(!--s_ubFade) {
		/* Its looped notes go on at volume zero, the effects without it */
		s_isStopped = 1;
		ptplayerEnableMusic(0);
	}
	applyVolume();
}

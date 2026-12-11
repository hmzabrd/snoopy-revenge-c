/**
 * @file audio.h
 * @brief Two-channel Win32 waveOut software chiptune synthesizer mixing looping
 *        background music with non-blocking sound effects.
 */

#ifndef AUDIO_H
#define AUDIO_H

/**
 * @enum SoundEffect
 * @brief Non-blocking retro chiptune sound effects mixed over background music.
 */
typedef enum {
    SND_BIRD = 0,
    SND_BREAK,
    SND_SLIDE,
    SND_PUSH,
    SND_POWERUP,
    SND_MALUS,
    SND_PORTAL,
    SND_FIRE,
    SND_HIT_BOSS,
    SND_HURT,
    SND_VICTORY,
    SND_GAMEOVER,
    SND_MENU_MOVE,
    SND_MENU_SELECT
} SoundEffect;

/**
 * @enum MusicTrack
 * @brief Background chiptune tracks selected by current game state.
 */
typedef enum {
    MUSIC_NONE = 0,
    MUSIC_MENU,
    MUSIC_LEVEL,
    MUSIC_BOSS
} MusicTrack;

/**
 * @brief Initializes the Win32 waveOut device and background audio mixer thread.
 *        Safe to call even if no audio hardware is present.
 */
void audio_init(void);

/**
 * @brief Cleanly stops playback and releases waveOut buffers and handles.
 */
void audio_shutdown(void);

/**
 * @brief Switches the active looping background music track.
 * @param track [IN] MusicTrack to loop (or MUSIC_NONE for silence).
 */
void audio_set_music(MusicTrack track);

/**
 * @brief Pauses or resumes background music playback (SFX continue to play).
 * @param paused [IN] Non-zero to pause music, 0 to resume.
 */
void audio_set_paused(int paused);

/**
 * @brief Enables or mutes all audio output (music and sound effects).
 * @param muted [IN] Non-zero to mute, 0 to unmute.
 */
void audio_set_muted(int muted);

/**
 * @brief Triggers a retro chiptune sound effect on the SFX mixer channel.
 * @param effect [IN] SoundEffect identifier to play.
 */
void audio_play_sfx(SoundEffect effect);

#endif /* AUDIO_H */

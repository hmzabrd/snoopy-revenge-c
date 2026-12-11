/**
 * @file audio.c
 * @brief 16-bit 22050 Hz mono 2-channel software synthesizer (Pulse Lead +
 *        Triangle Bass looping tracks + Frequency-Sweep/Noise SFX) via waveOut.
 */

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <string.h>
#include <stdlib.h>
#include <windows.h>
#include <mmsystem.h>
#include "audio.h"

#define MIX_SAMPLE_RATE  22050
#define AUDIO_BUF_COUNT  3
#define AUDIO_BUF_LEN    1024

typedef struct {
    int leadHz;
    int bassHz;
    int durMs;
} MusicNote;

typedef struct {
    int startHz;
    int endHz;
    int durMs;
    int noiseMix; /* 0..100 percentage of retro white noise */
} SfxSegment;

typedef struct {
    const SfxSegment *segs;
    int segCount;
    int segIdx;
    int sampleInSeg;
    int totalSegSamples;
    unsigned int phase;
    unsigned int lfsr;
    int active;
} SfxPlayer;

/* ============================================================================
 * Chiptune Music Compositions
 * ============================================================================ */

static const MusicNote TRACK_MENU[] = {
    { 523, 131, 220 }, { 659, 131, 220 }, { 784, 165, 220 }, { 659, 196, 220 },
    { 698, 175, 220 }, { 880, 175, 220 }, { 784, 196, 440 },
    { 659, 165, 220 }, { 587, 147, 220 }, { 523, 131, 220 }, { 587, 147, 220 },
    { 659, 196, 440 }, {   0, 196, 440 },
    { 523, 131, 220 }, { 659, 131, 220 }, { 784, 165, 220 }, { 1046, 196, 220 },
    { 880, 175, 220 }, { 784, 175, 220 }, { 698, 175, 220 }, { 659, 165, 220 },
    { 587, 147, 220 }, { 698, 175, 220 }, { 659, 196, 220 }, { 587, 196, 220 },
    { 523, 131, 660 }, {   0,   0, 220 }
};

static const MusicNote TRACK_LEVEL[] = {
    { 659, 165, 180 }, { 784, 196, 180 }, { 880, 220, 180 }, { 784, 196, 180 },
    { 659, 165, 180 }, { 523, 131, 180 }, { 587, 147, 360 },
    { 659, 165, 180 }, { 587, 147, 180 }, { 523, 131, 180 }, { 494, 123, 180 },
    { 440, 110, 360 }, { 523, 131, 180 }, { 587, 147, 180 },
    { 659, 165, 180 }, { 784, 196, 180 }, { 880, 220, 180 }, { 1046, 262, 180 },
    { 988, 247, 180 }, { 880, 220, 180 }, { 784, 196, 360 },
    { 698, 175, 180 }, { 659, 165, 180 }, { 587, 147, 180 }, { 659, 165, 180 },
    { 523, 131, 540 }, {   0, 131, 180 },
    { 587, 147, 180 }, { 659, 147, 180 }, { 698, 175, 180 }, { 880, 175, 180 },
    { 784, 196, 180 }, { 659, 196, 180 }, { 587, 147, 360 },
    { 698, 175, 180 }, { 784, 196, 180 }, { 880, 220, 180 }, { 988, 247, 180 },
    { 1046, 262, 360 }, { 784, 196, 180 }, { 659, 165, 180 },
    { 587, 147, 180 }, { 523, 131, 180 }, { 587, 147, 180 }, { 659, 165, 180 },
    { 523, 131, 540 }, {   0,   0, 180 }
};

static const MusicNote TRACK_BOSS[] = {
    { 440, 110, 140 }, { 523, 110, 140 }, { 659, 131, 140 }, { 523, 110, 140 },
    { 440, 110, 140 }, { 659, 131, 140 }, { 698, 147, 140 }, { 659, 131, 140 },
    { 587, 147, 140 }, { 523, 131, 140 }, { 494, 123, 140 }, { 523, 131, 140 },
    { 440, 110, 280 }, {   0, 110, 140 }, { 392,  98, 140 },
    { 440, 110, 140 }, { 523, 110, 140 }, { 659, 131, 140 }, { 880, 165, 140 },
    { 831, 165, 140 }, { 784, 147, 140 }, { 698, 147, 140 }, { 659, 131, 140 },
    { 587, 147, 140 }, { 659, 165, 140 }, { 494, 123, 140 }, { 392,  98, 140 },
    { 440, 110, 420 }, {   0, 110, 140 }
};

/* ============================================================================
 * Sound Effect Definitions
 * ============================================================================ */

static const SfxSegment SFX_BIRD[] = {
    { 523, 659, 85, 0 }, { 659, 784, 85, 0 },
    { 784, 1046, 95, 0 }, { 1046, 1318, 125, 0 }
};
static const SfxSegment SFX_BREAK[] = {
    { 240, 95, 110, 55 }, { 110, 65, 110, 40 }
};
static const SfxSegment SFX_SLIDE[] = {
    { 420, 1050, 210, 15 }
};
static const SfxSegment SFX_PUSH[] = {
    { 170, 80, 160, 25 }
};
static const SfxSegment SFX_POWERUP[] = {
    { 523, 523, 85, 0 }, { 659, 659, 85, 0 }, { 784, 784, 85, 0 },
    { 1046, 1046, 95, 0 }, { 1318, 1568, 170, 0 }
};
static const SfxSegment SFX_MALUS[] = {
    { 440, 320, 140, 10 }, { 320, 140, 280, 20 }
};
static const SfxSegment SFX_PORTAL[] = {
    { 320, 980, 160, 0 }, { 640, 1480, 200, 0 }
};
static const SfxSegment SFX_FIRE[] = {
    { 980, 260, 210, 12 }
};
static const SfxSegment SFX_HIT_BOSS[] = {
    { 260, 85, 160, 60 }, { 523, 784, 170, 0 }
};
static const SfxSegment SFX_HURT[] = {
    { 460, 280, 160, 20 }, { 280, 105, 340, 30 }
};
static const SfxSegment SFX_VICTORY[] = {
    { 523, 523, 120, 0 }, { 659, 659, 120, 0 }, { 784, 784, 120, 0 },
    { 1046, 1046, 220, 0 }, { 784, 784, 120, 0 }, { 1046, 1046, 380, 0 }
};
static const SfxSegment SFX_GAMEOVER[] = {
    { 392, 370, 260, 0 }, { 349, 330, 260, 0 },
    { 311, 294, 260, 0 }, { 262, 196, 450, 0 }
};
static const SfxSegment SFX_MENU_MOVE[] = {
    { 640, 720, 55, 0 }
};
static const SfxSegment SFX_MENU_SELECT[] = {
    { 523, 523, 70, 0 }, { 784, 880, 110, 0 }
};

/* ============================================================================
 * Mixer State & Synthesis
 * ============================================================================ */

static HWAVEOUT         g_hWaveOut = NULL;
static WAVEHDR          g_hdrs[AUDIO_BUF_COUNT];
static int              g_hdrPrepared[AUDIO_BUF_COUNT];
static short            g_pcmBufs[AUDIO_BUF_COUNT][AUDIO_BUF_LEN];
static HANDLE           g_audioEvent = NULL;
static HANDLE           g_audioThread = NULL;
static CRITICAL_SECTION g_audioLock;
static volatile LONG    g_stopping = 0;
static volatile LONG    g_audioReady = 0;

static MusicTrack       g_track = MUSIC_NONE;
static int              g_musicIdx = 0;
static int              g_musicSample = 0;
static unsigned int     g_leadPhase = 0;
static unsigned int     g_bassPhase = 0;
static int              g_paused = 0;
static int              g_muted = 0;
static SfxPlayer        g_sfx;

/**
 * @brief Looks up the note array and length for the requested MusicTrack.
 * @param t      [IN]  MusicTrack enum identifier.
 * @param outLen [OUT] Number of MusicNote entries returned.
 * @return Pointer to static MusicNote array, or NULL for MUSIC_NONE.
 */
static const MusicNote *get_track_data(MusicTrack t, int *outLen)
{
    switch (t) {
    case MUSIC_MENU:
        *outLen = (int)(sizeof(TRACK_MENU) / sizeof(TRACK_MENU[0]));
        return TRACK_MENU;
    case MUSIC_LEVEL:
        *outLen = (int)(sizeof(TRACK_LEVEL) / sizeof(TRACK_LEVEL[0]));
        return TRACK_LEVEL;
    case MUSIC_BOSS:
        *outLen = (int)(sizeof(TRACK_BOSS) / sizeof(TRACK_BOSS[0]));
        return TRACK_BOSS;
    default:
        *outLen = 0;
        return NULL;
    }
}

/**
 * @brief Synthesizes and mixes Music + SFX into a 16-bit PCM output buffer.
 * @param out   [OUT] Destination sample array.
 * @param count [IN]  Number of samples to generate.
 */
static void fill_audio_buffer(short *out, int count)
{
    int i;
    int trackLen = 0;
    const MusicNote *notes;

    EnterCriticalSection(&g_audioLock);
    notes = get_track_data(g_track, &trackLen);

    for (i = 0; i < count; i++) {
        int mixed = 0;

        if (!g_muted) {
            /* Channel 1: Looping 2-voice chiptune music */
            if (notes && trackLen > 0 && !g_paused) {
                const MusicNote *n = &notes[g_musicIdx % trackLen];
                int noteSamples = (MIX_SAMPLE_RATE * n->durMs) / 1000;
                if (noteSamples < 1) noteSamples = 1;

                if (n->leadHz > 0) {
                    unsigned int inc = (unsigned int)(((unsigned long long)n->leadHz << 32) / MIX_SAMPLE_RATE);
                    int env = 2800 - (1400 * g_musicSample) / noteSamples;
                    int pulse = (g_leadPhase < 0x40000000u) ? env : -env;
                    g_leadPhase += inc;
                    mixed += pulse;
                }
                if (n->bassHz > 0) {
                    unsigned int inc = (unsigned int)(((unsigned long long)n->bassHz << 32) / MIX_SAMPLE_RATE);
                    unsigned int p = g_bassPhase >> 16;
                    int tri = (p < 32768u) ? ((int)p - 16384) : (49152 - (int)p);
                    g_bassPhase += inc;
                    mixed += (tri * 2200) / 16384;
                }

                g_musicSample++;
                if (g_musicSample >= noteSamples) {
                    g_musicSample = 0;
                    g_musicIdx = (g_musicIdx + 1) % trackLen;
                }
            }

            /* Channel 2: Sound effects with pitch sweep & optional noise */
            if (g_sfx.active && g_sfx.segIdx < g_sfx.segCount) {
                const SfxSegment *seg = &g_sfx.segs[g_sfx.segIdx];
                int total = g_sfx.totalSegSamples;
                int hz = seg->startHz +
                         ((seg->endHz - seg->startHz) * g_sfx.sampleInSeg) / (total > 0 ? total : 1);
                int env = 12000 - (9000 * g_sfx.sampleInSeg) / (total > 0 ? total : 1);
                int sq = 0;

                if (hz > 0) {
                    unsigned int inc = (unsigned int)(((unsigned long long)hz << 32) / MIX_SAMPLE_RATE);
                    sq = (g_sfx.phase < 0x80000000u) ? env : -env;
                    g_sfx.phase += inc;
                }
                if (seg->noiseMix > 0) {
                    unsigned int x = g_sfx.lfsr;
                    int noise;
                    x ^= x << 13;
                    x ^= x >> 17;
                    x ^= x << 5;
                    g_sfx.lfsr = x;
                    noise = ((int)(x & 0xFFFFu) - 32768) * env / 32768;
                    sq = (sq * (100 - seg->noiseMix) + noise * seg->noiseMix) / 100;
                }
                mixed += sq;

                g_sfx.sampleInSeg++;
                if (g_sfx.sampleInSeg >= g_sfx.totalSegSamples) {
                    g_sfx.segIdx++;
                    g_sfx.sampleInSeg = 0;
                    if (g_sfx.segIdx < g_sfx.segCount) {
                        g_sfx.totalSegSamples =
                            (MIX_SAMPLE_RATE * g_sfx.segs[g_sfx.segIdx].durMs) / 1000;
                        if (g_sfx.totalSegSamples < 1) g_sfx.totalSegSamples = 1;
                    } else {
                        g_sfx.active = 0;
                    }
                }
            }
        }

        if (mixed > 32000) mixed = 32000;
        if (mixed < -32000) mixed = -32000;
        out[i] = (short)mixed;
    }

    LeaveCriticalSection(&g_audioLock);
}

/**
 * @brief Background Win32 thread refilling completed waveOut ping-pong buffers.
 * @param param [IN] Unused thread parameter.
 * @return 0 on shutdown.
 */
static DWORD WINAPI audio_worker_thread(LPVOID param)
{
    int i;
    (void)param;

    while (InterlockedCompareExchange(&g_stopping, 0, 0) == 0) {
        WaitForSingleObject(g_audioEvent, 60);
        if (InterlockedCompareExchange(&g_stopping, 0, 0) != 0) {
            break;
        }
        for (i = 0; i < AUDIO_BUF_COUNT; i++) {
            if ((g_hdrs[i].dwFlags & WHDR_DONE) &&
                InterlockedCompareExchange(&g_stopping, 0, 0) == 0) {
                fill_audio_buffer(g_pcmBufs[i], AUDIO_BUF_LEN);
                if (waveOutWrite(g_hWaveOut, &g_hdrs[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
                    break;
                }
            }
        }
    }
    return 0;
}

/**
 * @brief Releases partially or fully initialized waveOut resources.
 */
static void cleanup_waveout_resources(void)
{
    int i;
    if (g_hWaveOut) {
        waveOutReset(g_hWaveOut);
        for (i = 0; i < AUDIO_BUF_COUNT; i++) {
            if (g_hdrPrepared[i]) {
                waveOutUnprepareHeader(g_hWaveOut, &g_hdrs[i], sizeof(WAVEHDR));
                g_hdrPrepared[i] = 0;
            }
        }
        waveOutClose(g_hWaveOut);
        g_hWaveOut = NULL;
    }
    if (g_audioEvent) {
        CloseHandle(g_audioEvent);
        g_audioEvent = NULL;
    }
    DeleteCriticalSection(&g_audioLock);
}

void audio_init(void)
{
    WAVEFORMATEX wfx;
    int i;

    if (InterlockedCompareExchange(&g_audioReady, 0, 0) != 0) {
        return;
    }

    /* Reset all global mixer state cleanly so re-init after shutdown is fresh. */
    g_track = MUSIC_NONE;
    g_musicIdx = 0;
    g_musicSample = 0;
    g_leadPhase = 0;
    g_bassPhase = 0;
    g_paused = 0;
    g_muted = 0;
    InterlockedExchange(&g_stopping, 0);
    memset(&g_sfx, 0, sizeof(g_sfx));
    g_sfx.lfsr = 0xACE1u;
    memset(g_hdrPrepared, 0, sizeof(g_hdrPrepared));

    InitializeCriticalSection(&g_audioLock);

    memset(&wfx, 0, sizeof(wfx));
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = MIX_SAMPLE_RATE;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = 2;
    wfx.nAvgBytesPerSec = MIX_SAMPLE_RATE * 2;

    g_audioEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    if (!g_audioEvent) {
        DeleteCriticalSection(&g_audioLock);
        return;
    }

    if (waveOutOpen(&g_hWaveOut, WAVE_MAPPER, &wfx,
                    (DWORD_PTR)g_audioEvent, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        CloseHandle(g_audioEvent);
        g_audioEvent = NULL;
        DeleteCriticalSection(&g_audioLock);
        return;
    }

    for (i = 0; i < AUDIO_BUF_COUNT; i++) {
        memset(&g_hdrs[i], 0, sizeof(WAVEHDR));
        memset(g_pcmBufs[i], 0, sizeof(g_pcmBufs[i]));
        g_hdrs[i].lpData = (LPSTR)g_pcmBufs[i];
        g_hdrs[i].dwBufferLength = sizeof(g_pcmBufs[i]);
        if (waveOutPrepareHeader(g_hWaveOut, &g_hdrs[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
            cleanup_waveout_resources();
            return;
        }
        g_hdrPrepared[i] = 1;
        if (waveOutWrite(g_hWaveOut, &g_hdrs[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
            cleanup_waveout_resources();
            return;
        }
    }

    g_audioThread = CreateThread(NULL, 0, audio_worker_thread, NULL, 0, NULL);
    if (!g_audioThread) {
        cleanup_waveout_resources();
        return;
    }

    InterlockedExchange(&g_audioReady, 1);
}

void audio_shutdown(void)
{
    if (InterlockedExchange(&g_audioReady, 0) == 0) {
        return;
    }

    InterlockedExchange(&g_stopping, 1);
    if (g_audioEvent) {
        SetEvent(g_audioEvent);
    }
    if (g_audioThread) {
        /* Worker wakes every <= 60ms on g_audioEvent; wait safely until exited. */
        WaitForSingleObject(g_audioThread, INFINITE);
        CloseHandle(g_audioThread);
        g_audioThread = NULL;
    }

    cleanup_waveout_resources();
}

void audio_set_music(MusicTrack track)
{
    if (InterlockedCompareExchange(&g_audioReady, 0, 0) == 0) {
        return;
    }
    EnterCriticalSection(&g_audioLock);
    if (g_track != track) {
        g_track = track;
        g_musicIdx = 0;
        g_musicSample = 0;
        g_leadPhase = 0;
        g_bassPhase = 0;
    }
    LeaveCriticalSection(&g_audioLock);
}

void audio_set_paused(int paused)
{
    if (InterlockedCompareExchange(&g_audioReady, 0, 0) == 0) {
        return;
    }
    EnterCriticalSection(&g_audioLock);
    g_paused = paused ? 1 : 0;
    LeaveCriticalSection(&g_audioLock);
}

void audio_set_muted(int muted)
{
    if (InterlockedCompareExchange(&g_audioReady, 0, 0) == 0) {
        return;
    }
    EnterCriticalSection(&g_audioLock);
    g_muted = muted ? 1 : 0;
    if (g_muted) {
        g_sfx.active = 0;
    }
    LeaveCriticalSection(&g_audioLock);
}

void audio_play_sfx(SoundEffect effect)
{
    const SfxSegment *segs = NULL;
    int count = 0;

    if (InterlockedCompareExchange(&g_audioReady, 0, 0) == 0) {
        return;
    }

    switch (effect) {
    case SND_BIRD:        segs = SFX_BIRD;        count = 4; break;
    case SND_BREAK:       segs = SFX_BREAK;       count = 2; break;
    case SND_SLIDE:       segs = SFX_SLIDE;       count = 1; break;
    case SND_PUSH:        segs = SFX_PUSH;        count = 1; break;
    case SND_POWERUP:     segs = SFX_POWERUP;     count = 5; break;
    case SND_MALUS:       segs = SFX_MALUS;       count = 2; break;
    case SND_PORTAL:      segs = SFX_PORTAL;      count = 2; break;
    case SND_FIRE:        segs = SFX_FIRE;        count = 1; break;
    case SND_HIT_BOSS:    segs = SFX_HIT_BOSS;    count = 2; break;
    case SND_HURT:        segs = SFX_HURT;        count = 2; break;
    case SND_VICTORY:     segs = SFX_VICTORY;     count = 6; break;
    case SND_GAMEOVER:    segs = SFX_GAMEOVER;    count = 4; break;
    case SND_MENU_MOVE:   segs = SFX_MENU_MOVE;   count = 1; break;
    case SND_MENU_SELECT: segs = SFX_MENU_SELECT; count = 2; break;
    default:
        return;
    }

    if (!segs || count <= 0) {
        return;
    }

    EnterCriticalSection(&g_audioLock);
    if (!g_muted) {
        g_sfx.segs = segs;
        g_sfx.segCount = count;
        g_sfx.segIdx = 0;
        g_sfx.sampleInSeg = 0;
        g_sfx.totalSegSamples = (MIX_SAMPLE_RATE * segs[0].durMs) / 1000;
        if (g_sfx.totalSegSamples < 1) g_sfx.totalSegSamples = 1;
        g_sfx.phase = 0;
        g_sfx.active = 1;
    }
    LeaveCriticalSection(&g_audioLock);
}

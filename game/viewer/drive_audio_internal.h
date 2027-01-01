/* What drive_audio.c (the device, the sounds, the weather), drive_audio_music.c (the music) and drive_audio_dump.c (TNFS_AUDIO_DUMP) share;
 * nothing else includes it. */
#ifndef TNFS_DRIVE_AUDIO_INTERNAL_H
#define TNFS_DRIVE_AUDIO_INTERNAL_H

#include "game/audio/sound_driver.h"
#include "game/race/race_music.h"
#include "platform/platform.h"

enum {
    MIX_RATE = 0x5622,      /* 0049212c's */
    TICKS_PER_SECOND = 100, /* 0048c290's thread runs 004a4ac0 at 100 Hz */
    STEPS_PER_SECOND = 30,  /* the race's steps (drive_clock.h) */
    TICK_FRAMES = MIX_RATE / TICKS_PER_SECOND,  /* at most this many frames mixed between two ticks (00497cb2 takes 0x400) */
    SOUND_VOLUME = 0x7f,    /* 00524e69 */
    MUSIC_VOLUME = 100,     /* 00524e65 */
    RAND_SEED = 1,          /* the C library's rand() before any srand */
    TICK_MS = 1000 / TICKS_PER_SECOND,
    MUSIC_RING_BASE = 0x10000000,  /* the ring's first address (the stream's links are 32-bit) */
    MUSIC_READER = 1        /* 00524830: the one reader */
};

extern SoundDriver driver;
extern const char *root;   /* the game data folder drive_audio_open was given */
extern int open_;   /* the device is open */
extern int held;   /* The game's hold on the driver (platform_audio_lock, recursive), counted so a wait can let the device's thread run (music_service) */
static inline void lock(void) { platform_audio_lock(), held++; }
static inline void unlock(void) { held--, platform_audio_unlock(); }

/* the music's, in drive_audio_music.c, that drive_audio.c's open and close use */
extern RaceMusic music;
extern const RaceMusicStreamOps music_ops;
extern char music_asked[32];
void music_stop(void *ctx, int32_t handle);
void music_close(void *ctx, uint32_t id);
void music_late_start(void);

/* drive_audio_dump.c: nothing without TNFS_AUDIO_DUMP */
void drive_audio_dump_frames(const int16_t *frames, uint32_t count);
void drive_audio_voice_stats(uint32_t count);

#endif

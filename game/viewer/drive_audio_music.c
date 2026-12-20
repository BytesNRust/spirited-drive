/* The drive's music: the race's words, the reader, its ring and the file (drive_audio.c's device and sound; drive_audio_internal.h is what they share).
 * Split out of drive_audio.c; no behaviour change. */
#include "game/viewer/drive_audio.h"
#include "game/viewer/drive_audio_internal.h"
#include "game/sys/port_log.h"
#include "game/sys/mod_set.h"
#include "game/audio/music_reader.h"
#include "game/audio/hush.h"
#include "game/audio/rain_bus.h"
#include "game/audio/sound_bank.h"
#include "game/audio/sound_driver.h"
#include "game/audio/sound_queue.h"
#include "game/audio/splash.h"
#include "game/audio/thunder.h"
#include "formats/car_piece.h"
#include "formats/engine_wav.h"
#include "game/race/car_registry.h"
#include "game/audio/wet_roll.h"
#include "game/sys/data_path.h"
#include "game/race/race_music.h"
#include "game/race/rain_cars.h"
#include "platform/platform.h"
#include <ctype.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* The music: the race's words, the reader, its ring and the file */
RaceMusic music;
static MusicReader reader;
static uint8_t *music_ring;
static uint8_t *music_file;
static char music_path[512];
static uint32_t music_ticks_ms;
static int music_lost_told;  /* music_lost_check's: once a play */
static uint32_t music_starved_told;  /* the stream's starved count already logged */

/* 00475c14(0): the sound kept going - the lock let go meanwhile, so the device's thread mixes and ticks (00464568
 * waits here for a fade to stop the music's voice) */
static void music_service(void *ctx)
{
    (void)ctx;
    const int depth = held;
    for (int i = 0; i < depth; i++) unlock();
    platform_sleep_ms(1);
    for (int i = 0; i < depth; i++) lock();
}

/* 00473334: the 100 Hz ticks since its last call */
static int32_t music_ticks(void *ctx)
{
    (void)ctx;
    const uint32_t now = platform_ticks_ms(), ticks = (now - music_ticks_ms) / TICK_MS;
    music_ticks_ms += ticks * TICK_MS;
    return (int32_t)ticks;
}

static uint32_t music_next(void *ctx, uint32_t id) { (void)ctx, (void)id; return music_ring != NULL ? music_reader_next(&reader) : 0; }
static int32_t music_queued(void *ctx) { (void)ctx; return sound_stream_queued(&driver.stream, SOUND_STREAM_BYTES); }
static void music_block(void *ctx, uint32_t block) { (void)ctx, sound_stream_block(&driver, block); }
static int32_t music_start(void *ctx) { (void)ctx; return sound_stream_start(&driver); }
static void music_set_volume(void *ctx, int32_t handle, int32_t volume) { (void)ctx, sound_set_volume(&driver, handle, volume); }
static void music_ramp(void *ctx, int32_t handle, int32_t steps, int32_t volume) { (void)ctx, sound_volume_ramp(&driver, handle, steps, volume); }
void music_stop(void *ctx, int32_t handle) { (void)ctx, sound_stop(&driver, handle); }
static int32_t music_stopped(void *ctx, int32_t handle) { (void)ctx; return sound_handle_stopped(&driver.channels, handle); }

void music_close(void *ctx, uint32_t id)
{
    (void)ctx, (void)id;
    platform_free_file(music_file);
    free(music_ring);
    music_file = NULL, music_ring = NULL;
    reader = (MusicReader){ 0 };
}

static void music_settle(void *ctx) { (void)ctx; }

/* 00473d43: 005242d8's folder and the name; the CD's names are upper case */
static void music_name(void *ctx, const char *name)
{
    (void)ctx;
    int n = snprintf(music_path, sizeof music_path, "%s/FRONTEND/MUSIC/", root);  /* resource.h's PATH_MUSIC */
    for (const char *c = name; *c != '\0' && n < (int)sizeof music_path - 1; c++) music_path[n++] = (char)toupper((unsigned char)*c);
    music_path[n] = '\0';
}

/* 0048a674: the ring */
static uint32_t music_open(void *ctx, int32_t ring)
{
    (void)ctx;
    music_close(NULL, MUSIC_READER);
    music_ring = calloc((size_t)ring + SOUND_RING_PAD, 1);
    reader.ring = (SoundRing){ music_ring, MUSIC_RING_BASE, music_ring != NULL ? (uint32_t)ring : 0 };
    return MUSIC_READER;
}

/* 0048aa78: the file read whole, the reader over it from its start */
static void music_request(void *ctx, uint32_t id)
{
    (void)ctx, (void)id;
    size_t size = 0;
    music_file = music_ring != NULL ? platform_read_file(music_path, &size) : NULL;
    if (music_file == NULL) {
        port_log("drive_audio: music %s not loaded\n", music_path);
        music.sound_on = 0;
        return;
    }
    music_reader_open(&reader, reader.ring, music_file, size);
}

/* 0048ab4c: the loop's seek */
static void music_loop(void *ctx, uint32_t file, uint32_t offset) { (void)ctx, (void)file, music_reader_seek(&reader, offset); }

static void music_reset(void *ctx, uint32_t id)
{
    (void)ctx;
    driver.stream.ring = reader.ring;
    driver.stream.loop = music_loop;
    driver.stream.loop_ctx = NULL;
    sound_stream_reset(&driver.stream, id);
}

const RaceMusicStreamOps music_ops = { NULL, music_service, music_ticks, music_next, music_queued, music_block, music_start,
                                              music_set_volume, music_ramp, music_stop, music_stopped, music_close, music_settle,
                                              music_name, music_open, music_request, music_reset };

void drive_audio_music_set(int16_t setting, int16_t volume, int16_t small)
{
    music.setting = setting, music.volume = volume, music.small = small, music.sound_on = (int16_t)open_;
    music_ticks_ms = platform_ticks_ms();
}

char music_asked[32];   /* the track asked for last and not stopped since: with no device, what one that appears later starts */
void drive_audio_music_play(const char *name)
{
    if (name != music_asked) snprintf(music_asked, sizeof music_asked, "%s", name);
    port_log("mark:music play=%s\n", name), lock(), music_lost_told = 0, race_music_play(&music_ops, &music, name), unlock();
    /* port (diagnostic): what could leave this one unheard (our menu music, 2026-11-30) */
    port_log("music: asked with setting=%d volume=%d sound=%d open=%d\n", (int)music.setting, (int)music.volume, (int)music.sound_on, (int)music.open);
}
/* the track asked for while there was no device (its play did nothing then), now that there is one */
void music_late_start(void)
{
    if (music_asked[0] == '\0') return;
    music.sound_on = 1;
    drive_audio_music_play(music_asked);
}
void drive_audio_music_fill(void) { lock(), race_music_fill(&music_ops, &music), unlock(); }
/* port (diagnostic): the music went quiet with no call that stops it (our menus, 2026-11-13, not seen headless): logged once a play,
 * with the stream's state, its channel and the bytes queued, so the next log shows what took it */
static void music_lost_check(void)
{
    if (music_lost_told || !music.open || !music.started || !sound_handle_stopped(&driver.channels, music.handle)) return;
    music_lost_told = 1;
    const SoundChannel *c = driver.stream.channel >= 0 ? &driver.channels.channel[driver.stream.channel] : NULL;
    port_log("mark:music lost handle=%d state=%d channel=%d busy=%d kind=%d queued=%d\n", (int)music.handle, driver.stream.state, driver.stream.channel, c != NULL ? c->busy : -1,
             c != NULL ? c->kind : -1, sound_stream_queued(&driver.stream, SOUND_STREAM_BYTES));
}
void drive_audio_music_pump(void)
{
    lock();
    const int was = music.started;
    if (music.started && driver.stream.starved != music_starved_told) port_log("mark:music starved times=%u\n", (unsigned)(driver.stream.starved - music_starved_told));
    music_starved_told = driver.stream.starved;
    race_music_pump(&music_ops, &music), music_lost_check();
    const int now = music.started, volume = music.volume;
    unlock();
    if (now && !was) port_log("music: started at volume=%d\n", volume);   /* port (diagnostic): a track asked for with no such line never played */
}
void drive_audio_music_volume(int16_t volume) { port_log("mark:music volume=%d\n", volume), lock(), race_music_volume(&music_ops, &music, volume), unlock(); }
void drive_audio_music_volume_now(int16_t volume)
{
    lock(), race_music_volume_now(&music_ops, &music, volume), unlock();
}
int16_t drive_audio_music_setting(void) { return music.setting; }
void drive_audio_music_small(int16_t small) { music.small = small; }

enum { MUSIC_FADE_STEPS = 100, MUSIC_FADE_TO_STOP = -1 };  /* 004644f0: 00473b00(handle, 100, -1) */

static int music_playing(void) { return music.unknown_52b31e == 0 && music.setting != 0 && music.sound_on != 0 && music.open != 0; }

void drive_audio_music_cut(void)
{
    port_log("mark:music cut\n");
    music_asked[0] = '\0';
    lock();
    if (music_playing()) music_stop(NULL, music.handle);
    unlock();
}

void drive_audio_music_fade(void)
{
    port_log("mark:music fade\n");
    music_asked[0] = '\0';
    lock();
    if (music_playing()) music_ramp(NULL, music.handle, MUSIC_FADE_STEPS, MUSIC_FADE_TO_STOP);
    unlock();
}

void drive_audio_music_stop(void) { music_asked[0] = '\0', port_log("mark:music stop\n"), lock(), race_music_stop(&music_ops, &music), unlock(); }

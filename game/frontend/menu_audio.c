/* The menus' sound and music over drive_audio (menu_audio.h) */
#include "game/frontend/menu_audio.h"
#include "game/audio/lunar_speech.h"

#include "game/frontend/config.h"
#include "game/frontend/menu_sound.h"
#include "game/race/race_sound.h"
#include "game/sys/pointer.h"
#include "game/sys/port_log.h"
#include "game/sys/resource.h"
#include "game/sys/timer.h"
#include "game/viewer/drive_audio.h"
#include "platform/platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MUSIC_SETTING = 0x73, MUSIC_VOLUME = 0x77, MUSIC_TRACKS = 12 };  /* 00524e63, 00524e67 in config.dat */

static MenuSound sound;       /* sound_on, the voices */
static RaceSoundBanks banks;  /* front_mw.bnk */
static int16_t small;         /* 004c5cca */
static int16_t silent;        /* 004c5cbe: sound.track_silent's word, the screens' */
static int16_t kept[4];       /* 0052b322..0052b329 */

static int16_t config_short(int at)
{
    int16_t v;
    memcpy(&v, config_current()->image + at, sizeof v);
    return v;
}

/* the music's words from config.dat as they are now (Options changes them) */
static void music_words(void) { drive_audio_music_set(config_short(MUSIC_SETTING), config_short(MUSIC_VOLUME), small); }

/* a device appeared after the screen started with none (drive_audio_retry): the screens' sound is on, its bank is read and the music's words are given */
static void reopened(void *user)
{
    (void)user;
    sound.sound_on = 1;
    menu_audio_bank_load();
    music_words();
}

void menu_audio_open(void)
{
    sound.sound_on = drive_audio_device_open(resource_root());
    drive_audio_on_reopen(reopened, NULL);
    music_words();
}

void menu_audio_close(void)
{
    port_log("menu_audio: close\n");
    menu_audio_track_free();
    drive_audio_close();
    banks = (RaceSoundBanks){ 0 };
    sound.sound_on = 0;
}

void menu_audio_race_menu(int open)
{
    if (!open) menu_audio_bank_free();
    sound.sound_on = open;
    if (open) menu_audio_bank_load();
}

void menu_audio_bank_load(void)
{
    if (sound.sound_on && banks.count == 0) drive_audio_load(&banks, "front_mw.bnk");
}

int menu_audio_bank_loaded(void) { return banks.count != 0; }

/* the voices stopped first: 0048edfc leaves them playing from the file freed after it, which the original's heap
 * kept readable */
void menu_audio_bank_free(void)
{
    if (banks.count == 0) return;
    drive_audio_voice_stop(sound.voice), drive_audio_voice_stop(sound.voice_4a);
    const RaceSoundBankOps *ops = drive_audio_bank_ops();
    for (int32_t i = banks.count - 1; i >= 0; i--) ops->unregister(ops->ctx, banks.registered[i]), ops->free(ops->ctx, banks.file[i]);
    banks.count = 0;
}

static int32_t voice_start(void *ctx, int32_t s, int32_t pan, int32_t volume, int32_t pitch)
{
    (void)ctx;
    const int32_t voice = drive_audio_sound(s, pan, volume, pitch);
    port_log("mark:menu_voice=%x %s\n", (unsigned)s, voice < 0 ? "silent" : "played");
    return voice;
}

void menu_audio_sound(int32_t s)
{
    const MenuSoundOps ops = { .voice_start = voice_start };
    menu_sound_play(&sound, config_current(), s, &ops);
    port_log("mark:menu_sound=%x\n", (unsigned)s);   /* for the walks: which menu sound was asked for */
    drive_audio_pump();
}

static void voice_stop(void *ctx, int32_t voice) { (void)ctx, drive_audio_voice_stop(voice); }
static void voice_volume(void *ctx, int32_t voice, int32_t volume) { (void)ctx, drive_audio_voice_volume(voice, volume); }
static int32_t voice_stopped(void *ctx, int32_t voice) { (void)ctx; return drive_audio_voice_stopped(voice); }
static const MenuSoundOps VOICE_OPS = { .voice_stop = voice_stop, .voice_volume = voice_volume,
                                        .voice_stopped = voice_stopped };

void menu_audio_stop_4a(void) { menu_sound_stop_4a(&sound, &VOICE_OPS); }
int32_t menu_audio_4a_done(void) { return menu_sound_4a_done(&sound, &VOICE_OPS); }
void menu_audio_effects_volume(int32_t volume) { menu_sound_effects_volume(&sound, volume, &VOICE_OPS); }
void menu_audio_voice_volume(int32_t voice, int32_t volume) { drive_audio_voice_volume(voice, volume); }

void menu_audio_music_start(const char *name)
{
    port_log("menu_audio: music %s\n", name);
    music_words();
    drive_audio_music_play(name);
}

/* 004640d0 fills the stream until it holds 0x64000 bytes, which the original's mixing thread drains meanwhile; here
 * nothing drains it inside that loop and some tracks' blocks stop short of it in the ring (rock tracks after a race:
 * 363771 queued, the reader at 0), so the menus feed it a block at a time as 00464240 does */
void menu_audio_music_feed(void) { drive_audio_music_pump(), drive_audio_pump(); }
void menu_audio_music_service(void) { drive_audio_music_pump(), drive_audio_pump(); }
void menu_audio_music_fade_out(void) { port_log("menu_audio: music fade\n"), drive_audio_music_fade(); }
void menu_audio_music_end(void) { port_log("menu_audio: music stop\n"), drive_audio_music_stop(); }
void menu_audio_music_cut(void) { port_log("menu_audio: music cut\n"), drive_audio_music_cut(); }
void menu_audio_music_fade_to(int32_t volume) { drive_audio_music_volume((int16_t)volume); }

/* 004c55ac */
static const char *const NAMES[MUSIC_TRACKS] = {
    "rock1.as4", "rock2.as4", "rock3.as4", "rock4.as4", "rock5.as4", "rock6.as4",
    "techno1.as4", "techno2.as4", "techno3.as4", "techno4.as4", "techno5.as4", "techno6.as4"
};
static int32_t pick_rand(void *ctx, int32_t n) { (void)ctx; return (int32_t)(timer_ticks() % (uint32_t)n); }
static void pick_play(void *ctx, int32_t track)
{
    (void)ctx;
    if (track >= 0 && track < MUSIC_TRACKS) menu_audio_music_start(NAMES[track]);
}

/* port: the chosen song plays in the menus, not a random one of its half (race_music_menu_pick); 0 the exe's */
enum { PORT_MENU_SONG = 1 };

/* 00443730 here the clock's ticks, not the C library's rand: the menus have no race seed to keep */
void menu_audio_music_pick(void)
{
    const RaceMusicOps ops = { NULL, pick_rand, pick_play };
    race_music_menu_pick(&ops, config_short(MUSIC_SETTING), &small, PORT_MENU_SONG);
}

/* 00456244 on config.dat's song as it is now (the audio menu's song item) */
void menu_audio_music_track(void)
{
    const RaceMusicOps ops = { NULL, pick_rand, pick_play };
    race_music_start(&ops, config_short(MUSIC_SETTING));
}

void menu_audio_music_by_idle(void)
{
    const RaceMusicOps ops = { NULL, pick_rand, pick_play };
    race_music_menu_by_idle(&ops, config_short(MUSIC_SETTING), (int32_t)timer_ticks(), PORT_MENU_SONG);
}

/* The track music's file, 00483e80's block: one at a time (00524828), handle 1 */
enum { TRACK_BLOCK = 1 };
static void toggle_deadline(void *ctx, int32_t ticks) { (void)ctx, timer_set_deadline(ticks); }
static int32_t toggle_passed(void *ctx) { (void)ctx; return timer_deadline_passed(); }
static void toggle_service(void *ctx) { (void)ctx, menu_audio_music_service(); }
static void toggle_poll(void *ctx) { (void)ctx, pointer_sync_from_os(); }

void menu_audio_sound_toggle(void)
{
    static const MenuSoundWaitOps WAIT = { toggle_deadline, toggle_passed, toggle_service, toggle_poll, NULL };
    int16_t three[3] = { kept[0], kept[2], kept[3] };
    sound.track_silent = silent;
    menu_sound_toggle(&sound, config_current(), three, pointer_active_word(), &VOICE_OPS, &WAIT);
    silent = (int16_t)sound.track_silent;
    kept[0] = three[0], kept[2] = three[1], kept[3] = three[2];
    music_words();  /* the music is drive_audio's stream, not a voice: 00473b4c on 0052480c's place */
    port_log("audio: F5 in the menus, sound %s\n", silent != 0 ? "off" : "on");
}

static uint8_t *track_file;
static size_t track_size;
static int track_joined;   /* port (dep59, Lunar Springs): track_file is lunar_speech_join's (malloc), not a file read (SDL's) */

static void track_release(void)
{
    if (track_joined) free(track_file);
    else platform_free_file(track_file);
    track_file = NULL, track_size = 0, track_joined = 0;
}

/* port (dep59, Lunar Springs' entry): LUNAR_SPEECH_NAME is no file: the CD's two moon lines in its folder, joined with their pause
 * (lunar_speech.h); NULL when either is missing or not a plain sample */
static uint8_t *lunar_line(const char *path, size_t *size)
{
    const char *slash = strrchr(path, '/');
    const int dir = slash != NULL ? (int)(slash - path + 1) : 0;
    char welcome[1024], golf[1024];
    snprintf(welcome, sizeof welcome, "%s/%.*s%s", resource_root(), dir, path, LUNAR_SPEECH_WELCOME);
    snprintf(golf, sizeof golf, "%s/%.*s%s", resource_root(), dir, path, LUNAR_SPEECH_GOLF);
    size_t wn = 0, gn = 0;
    uint8_t *w = platform_read_file(welcome, &wn), *g = platform_read_file(golf, &gn);
    const size_t n = lunar_speech_join(w, wn, g, gn, LUNAR_SPEECH_GAP_MS, NULL, 0);
    uint8_t *line = n > 0 ? malloc(n) : NULL;
    if (line != NULL && lunar_speech_join(w, wn, g, gn, LUNAR_SPEECH_GAP_MS, line, n) != n) free(line), line = NULL;
    if (line == NULL) port_log("menu_audio: the Lunar Springs line is not made (%s, %s)\n", welcome, golf);
    platform_free_file(w), platform_free_file(g);
    *size = line != NULL ? n : 0;
    return line;
}

static void track_wait(void *ctx) { (void)ctx, menu_audio_music_feed(); }  /* 004640d0's place: the menus' feed */

static int32_t track_load(void *ctx, const char *path, int32_t flags)
{
    (void)ctx, (void)flags;
    const size_t len = strlen(path), name = strlen(LUNAR_SPEECH_NAME);
    const int joined = len >= name && strcmp(path + len - name, LUNAR_SPEECH_NAME) == 0;
    char full[1024];
    snprintf(full, sizeof full, "%s/%s", resource_root(), path);
    size_t size = 0;
    uint8_t *file = joined ? lunar_line(path, &size) : platform_read_file(full, &size);
    if (file == NULL) return 0;
    drive_audio_speech_stop();  /* nothing left playing from the file it replaces */
    track_release();
    track_file = file, track_size = size, track_joined = joined;
    return TRACK_BLOCK;
}

static void track_block_free(void *ctx, int32_t block)
{
    (void)ctx;
    if (block != TRACK_BLOCK || track_file == NULL) return;
    drive_audio_speech_stop();
    track_release();
}

static void track_volume(void *ctx, int32_t a, int32_t b, int32_t volume) { (void)ctx, drive_audio_speech_setup(a, b, (uint32_t)volume); }
static void track_begin(void *ctx, int32_t music, int32_t percent)
{
    (void)ctx;
    if (music == TRACK_BLOCK && track_file != NULL && drive_audio_speech_add(track_file, track_size, (uint32_t)percent) != 0)
        port_log("menu_audio: the track music is not a sample the driver plays\n");
}
static void track_play(void *ctx) { (void)ctx, drive_audio_speech_play(); }
static void track_stop(void *ctx) { (void)ctx, drive_audio_speech_stop(); }

static const MenuSoundOps TRACK_OPS = { .wait = track_wait, .file_load = track_load, .block_free = track_block_free,
                                        .track_volume = track_volume, .track_begin = track_begin,
                                        .track_play = track_play, .track_stop = track_stop };

static const char *speech_dir(void) { return resource_german() ? "frontend/gspeech/" : "frontend/speech/"; }

void menu_audio_track_music(const char *name)
{
    sound.track_silent = silent;
    menu_sound_track_music_start(&sound, config_current(), speech_dir(), name, &TRACK_OPS);
}

int16_t *menu_audio_silent(void) { return &silent; }
int16_t *menu_audio_kept(void) { return kept; }
void menu_audio_track_play(void) { menu_sound_track_music_play(&sound, config_current(), &TRACK_OPS); }
void menu_audio_track_stop(void) { menu_sound_track_music_stop(&sound, config_current(), &TRACK_OPS); }
void menu_audio_track_free(void) { menu_sound_track_music_free(&sound, config_current(), &TRACK_OPS); }

/* A movie's sound (004423d4's sound channel, glue): the EACS sample on the speech queue's channels 4 and 4 at
 * 00441e3c's level, 00464698's (the menus' volume 00524e67 x 12 / 10, at most 0x7f) */
int menu_audio_movie_sound(const uint8_t *eacs, size_t size)
{
    enum { CHANNEL = 4 };
    if (!sound.sound_on) return 0;
    drive_audio_speech_setup(CHANNEL, CHANNEL, (uint32_t)config_dat_level_e67(config_current()));
    if (drive_audio_speech_add(eacs, size, 0) != 0) return 0;
    drive_audio_speech_play();
    return 1;
}

void menu_audio_movie_sound_stop(void) { drive_audio_speech_stop(); }

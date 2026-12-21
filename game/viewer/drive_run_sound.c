/* SPDX-License-Identifier: GPL-3.0-or-later */
/* --drive's loop's calls into the music, the sounds and the controls' forces. Split from drive_run.c. */
#include "viewer/drive_run_private.h"

#include "game/race/race_camera.h"
#include "viewer/drive_audio.h"

/* 00464604: the music's volume ramped to */
void run_music_volume(void *user, int16_t volume) { (void)user, drive_audio_music_volume(volume); }

enum { DRIVE_MUSIC_TRACKS = 12 };
static const char *const drive_music_names[DRIVE_MUSIC_TRACKS] = {  /* 004c55ac */
    "rock1.as4", "rock2.as4", "rock3.as4", "rock4.as4", "rock5.as4", "rock6.as4",
    "techno1.as4", "techno2.as4", "techno3.as4", "techno4.as4", "techno5.as4", "techno6.as4"
};
int32_t run_music_rand(void *ctx, int32_t n) { (void)ctx; return race_rand_below(&drive_sim.race, n); }
void run_music_play(void *ctx, int32_t track)
{
    (void)ctx;
    if (track >= 0 && track < DRIVE_MUSIC_TRACKS) drive_audio_music_play(drive_music_names[track]);
}
void run_music_fill(void *ctx) { (void)ctx, drive_audio_music_fill(); }  /* 004640d0 */

void run_sound_setup(void *ctx) { (void)ctx, race_sound_setup(&drive_sim.race, drive_keys.state.f5, run_music_volume, NULL); }  /* 00443b64 */
/* 00443be0: --drive loads no sound banks (audio output waits, option B), so only the channels stop */
RaceSoundBanks drive_banks;

void run_sound_end(void *ctx) { (void)ctx, race_sound_end(&drive_sim.race, &drive_banks, drive_audio_bank_ops()); }
void run_sound_banks(void *ctx) { (void)ctx, race_sound_load_banks(&drive_sim.race, drive_audio_load, &drive_banks); }  /* 00443924 */
/* 004275f8's words for the followed slot */
void run_followed_sound_words(void)
{
    if (!drive_menus_on) return;
    RaceEntry *followed = &drive_sim.race.entries[race_slot(drive_sim.race.player)];
    followed->sound_volume = drive_menus.sound_volume, followed->music_volume = drive_menus.music_volume;
    followed->sound_mode = drive_menus.sound_mode;
}

/* the race began with no sound device and one has appeared (drive_audio_retry): the followed slot's sound is on as the start would have had it, the banks are read and the voices and the engine start */
void run_audio_reopened(void *ctx)
{
    (void)ctx;
    drive_audio_refresh_race(&drive_sim.race);
    run_followed_sound_words();
    if (drive_banks.count == 0) race_sound_load_banks(&drive_sim.race, drive_audio_load, &drive_banks);   /* loading appends: once */
    race_sound_start_engine(&drive_sim.race);
}
void run_start_voices(void *ctx) { (void)ctx, race_sound_start_voices(&drive_sim.race); }  /* 00443820 */
void run_engines_start(void *ctx) { (void)ctx, race_sound_start_engine(&drive_sim.race); }  /* 00444394 */
/* 0043cbe0 / 0043cbf4 / 0043cbcc: the controls' forces (no force hooks in --drive) */
void run_forces_on(void *ctx) { (void)ctx, race_forces_enable(&drive_sim.race); }
void run_forces_clear(void *ctx) { (void)ctx, race_forces_clear(&drive_sim.race); }
void run_forces_off(void *ctx) { (void)ctx, race_forces_disable(&drive_sim.race); }

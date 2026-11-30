/* A replay silences the race's sound while it is paused or wound (00443768), and leaving it there puts nothing back. The word it
 * sets outlives the race (race_sim.c keeps it), so every later race started its music and played its effects at volume 0 (the
 * owner, 2026-11-30). A race's start leaves the sound as F5 left it: off only when F5 turned it off. */
#include "game/race/race_replay_seek.h"
#include "game/race/race_sound.h"
#include "test.h"

#include <string.h>

enum { LOUD = 0x7f, MUSIC = 100, ENGINE = 0, ENGINE_SOUND = 1, CENTRE = 0x40, REPLAY_STOPPED = 4, REQUEST_STOP = 6,
       END_CLOCK = 4000 };

static int started_volume;

static int32_t voice_start(void *user, int32_t sound, int32_t pan, uint8_t volume, uint8_t pitch)
{
    (void)user, (void)sound, (void)pan, (void)pitch;
    started_volume = volume;
    return 0;
}
static void voice_volume(void *user, int32_t voice, int32_t volume) { (void)user, (void)voice, (void)volume; }
static void music_volume(void *user, int16_t volume) { (void)user, (void)volume; }
static void mute(void *ctx) { race_sound_mute(ctx, music_volume, NULL); }
static void unmute(void *ctx) { race_sound_unmute(ctx, music_volume, NULL); }
static void jump(void *ctx, int32_t clock, int32_t until) { (void)ctx, (void)clock, (void)until; }
static void nothing(void *ctx) { (void)ctx; }

static RaceState race;
static RaceReplayDirector director;

/* the next race's start, then its engine: the volume the driver is asked for */
static int next_race_engine(int f5_off)
{
    race.entries[0].sound_volume = LOUD, race.entries[0].music_volume = MUSIC;
    race.sounds.voice_start = voice_start, race.sounds.voice_volume = voice_volume;
    race.phase = 0;
    started_volume = -1;
    race_sound_setup(&race, f5_off, music_volume, NULL);
    race_sound_channel(&race, ENGINE, ENGINE_SOUND, CENTRE, LOUD, CENTRE);
    return started_volume;
}

static void leave_replay(void)
{
    const RaceReplayKeysOps ops = { .ctx = &race, .panel_draw = nothing, .panel_input = nothing };
    director.request = REQUEST_STOP;
    race_replay_keys(&race, &director, &ops);
}

static void paused_replay_left(void)
{
    memset(&race, 0, sizeof race), memset(&director, 0, sizeof director);
    CHECK_EQ_INT(next_race_engine(0), LOUD);
    race.phase = REPLAY_STOPPED;
    const RaceReplayButtonOps buttons = { &race, mute, unmute, jump };
    race_replay_button(&race, &director, &buttons, REPLAY_PAUSE, 0);
    CHECK_EQ_INT(race.sound_silent, 1);   /* silent while the replay stands */
    leave_replay();
    CHECK_EQ_INT(next_race_engine(0), LOUD);
}

static void wound_replay_left(void)
{
    memset(&race, 0, sizeof race), memset(&director, 0, sizeof director);
    race.phase = REPLAY_STOPPED, director.end_clock = END_CLOCK;
    const RaceReplayScrubOps wind = { &race, nothing, mute };
    race_replay_scrub(&race, &director, &wind, REPLAY_BACK, 0);
    CHECK_EQ_INT(race.sound_silent, 1);
    leave_replay();
    CHECK_EQ_INT(next_race_engine(0), LOUD);
}

static void f5_off_stays_off(void)
{
    memset(&race, 0, sizeof race);
    race.sounds.voice_volume = voice_volume;
    mute(&race);   /* F5 in a race */
    CHECK_EQ_INT(next_race_engine(1), 0);
    CHECK_EQ_INT(next_race_engine(1), 0);
}

int main(void)
{
    paused_replay_left();
    wound_replay_left();
    f5_off_stays_off();
    return TEST_REPORT();
}

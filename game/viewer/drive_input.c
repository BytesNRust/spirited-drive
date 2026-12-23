/* --drive's controls through the race's input path (drive_input.h). */
#include <stdlib.h>
#include "viewer/drive_input.h"

#include "platform/platform.h"
#include "game/sys/key_latch.h"
#include "game/sys/port_log.h"
#include "game/frontend/config.h"
#include "game/race/input_read.h"
#include "game/race/input_tick.h"
#include "game/race/race_link.h"
#include "game/race/race_keys.h"
#include "game/sys/control_map.h"
#include "game/sys/port_controls.h"
#include "game/sys/resource.h"
#include "viewer/drive_autopilot.h"
#include "viewer/drive_joy.h"
#include "viewer/track_viewer.h"

#include <string.h>

/* config.dat's defaults for 0052ad26 (game/frontend/config_dat.c): keys for
 * all three devices; left, right, up, down; A, Z, space, C, H, M. */
static const int16_t DEFAULT_CONFIG[INPUT_CONFIG_WORDS] = { 0, 0, 0, 0x4b00, 0x4d00, 0x4800, 0x5000,
                                                            0x41, 0x5a, 0x20, 0x43, 0x48, 0x4d };

enum { WAIT_LIMIT = 4000, KEY_CODES = 0x5e };  /* set-1 codes up to F12, then the pad's View, Nitro, Look back, Next car and Previous car (RACE_KEYS_PAD_*) */  /* a stand-in for 004397f4's idle count: the queue is filled before each take */

typedef struct {
    DriveInput *in;
    RaceState *race;
    InputWords words;
    int32_t waits;
    int16_t *dropped;
    InputTickWords *tick;
    uint32_t wait_ms;           /* when the wait for this player's word began */
    int32_t idle;               /* the idle count last written (004397f4 sets 0 for each player) */
} DriveCtx;

static void no_range(void *ctx, int32_t l, int32_t t, int32_t r, int32_t b) { (void)ctx, (void)l, (void)t, (void)r, (void)b; }
static int32_t no_buttons(void *ctx) { (void)ctx; return 0; }
static int32_t pointer_x(void *ctx) { (void)ctx; return 0; }
static void pad_read(void *ctx, int32_t player, int16_t stand_in) { (void)player, (void)stand_in; drive_joy_pad_read(ctx); }
static void no_send(void *ctx, int32_t to, const int16_t *words, int32_t size) { (void)ctx, (void)to, (void)words, (void)size; }
static void no_call(void *ctx) { (void)ctx; }
static void no_drop(void *ctx, int16_t player) { (void)ctx, (void)player; }

/* port (wheel fine steering, test harness only): TNFS_FINE_TEST=n gives every word the wheel value n (-32767..32767), as a wheel would, so a headless race can be recorded with a fine block */
static int32_t fine_test(void)
{
    const char *v = getenv("TNFS_FINE_TEST");
    if (v == NULL || *v == 0) return FINE_NONE;
    const long n = strtol(v, NULL, 10);
    return n < -32767 ? -32767 : n > 32767 ? 32767 : (int32_t)n;
}

static uint32_t read_word(void *ctx)
{
    DriveCtx *c = ctx;
    const Car *own = c->race->cars[c->race->player];
    c->in->fine_read = FINE_NONE;
    if (drive_autopilot_on() && own != NULL) {   /* port: test harness only */
        c->in->fine_read = fine_test();
        return drive_autopilot_word(own, c->race, c->in->own_specs);
    }
    InputPad pad = { 0, 0, 0 };
    const InputReadOps ops = { &pad, pad_read, { NULL, no_range, no_buttons, pointer_x } };
    MouseSteerWords mouse = { c->race->replay, c->race->viewed, 0, c->race->unknown_513e6c, c->race->mirrored, 0, 0x20 };
    const InputReadInputs inputs = { c->in->keys, c->in->codes, c->in->stand_in_block + 1, c->race->controls,
                                     c->race->entries, 0, c->race->mirrored, drive_joy_state()->present,
                                     c->race->port_pad_and_keys };
    control_map_set_speed(own != NULL ? own->local_velocity_z : 0);   /* port (speed steering): the pad is read for this car */
    const uint32_t word = input_read(&ops, &pad, &mouse, &inputs);
    control_map_set_speed(0);
    if (input_read_pad_steers(&inputs)) c->in->fine_read = drive_joy_fine();   /* port (wheel fine steering): only a wheel has a value (-32768 for a pad or keys); travels with this word */
    c->in->pad_buttons = pad.buttons;
    return word;
}

static void put_word(void *ctx, int32_t player, int32_t word)
{
    DriveCtx *c = ctx;
    const int was = c->words.dropped != 0;
    fine_queue_put(&c->in->fine, player, &c->in->queues[player], c->in->fine_read, c->race->mirrored);
    input_put(&c->in->queues[player], (int16_t)word, &c->words);
    if (!was && c->words.dropped != 0)   /* port: why a link race was given up, for a test run's failure report (tools/link_loopback.sh) */
        port_log("net: race given up: player %d's input queue overran at clock %d\n", (int)player, (int)c->in->queues[player].clock);
}

static int take_word(void *ctx, int32_t player, uint32_t *control, int32_t slot)
{
    DriveCtx *c = ctx;
    const int taken = input_take(&c->in->queues[player], control, slot, &c->words);
    if (taken != 0 && c->race->replay == 0) fine_queue_apply(c->race, player, fine_queue_take(&c->in->fine, player, slot));   /* port (wheel fine steering) */
    return taken;
}

/* 00475c14's place in the wait: never reached while the queue keeps up;
 * gives the player up rather than spin. */
static void wait_service(void *ctx)
{
    DriveCtx *c = ctx;
    if (++c->waits > WAIT_LIMIT) *c->dropped = 1;
}

/* --- a link race (game/race/race_link.c) --- */

static uint32_t link_read_word(void *ctx) { return read_word(ctx); }

/* port (wheel fine steering): the value read_word just took, as the queue's words are (mirrored with the track) */
static int32_t link_read_fine(void *ctx)
{
    const DriveCtx *c = ctx;
    const int32_t value = c->in->fine_read;
    return value != FINE_NONE && c->race->mirrored ? -value : value;
}

static uint32_t link_tick(DriveInput *in, RaceState *race)
{
    DriveCtx c = { in, race, { 0, 0, 0, 0, 0, 0 }, 0, NULL, NULL, 0, 0 };   /* read_word's */
    const RaceLinkTick t = { in->queues, in->stand_in_block, in->link, &in->ticks, in->store_clock, in->late, in->timer,
                             in->hud, &in->notice_on, &in->notice_until, &c, link_read_word, link_read_fine, platform_ticks_ms,
                             platform_sleep_ms };
    return race_link_tick(&t, race);
}

void drive_input_start(DriveInput *in, RaceState *race)
{
    uint8_t w4fb788;
    memset(in, 0, sizeof *in);
    /* 0052ad26 as the controls screen (00413cb0) left it; config.dat's defaults when none was loaded */
    int16_t config[INPUT_CONFIG_WORDS];
    const ConfigDat *loaded = config_loaded();
    for (int i = 0; i < INPUT_CONFIG_WORDS; i++) {
        const uint8_t *w = loaded != NULL ? loaded->image + CONFIG_DAT_CONTROLS + 2 * i : NULL;
        config[i] = w != NULL ? (int16_t)(uint16_t)(w[0] | w[1] << 8) : DEFAULT_CONFIG[i];
    }
    input_setup(config, (int16_t)resource_german(), 0, race->controls, in->codes, &w4fb788);
    const PortControls port = port_controls_load();
    in->look_back_key = port_controls_look_back_key(&port);   /* port: the 360 camera's look back (race_follow.h) */
    in->nitro_key = port_controls_nitro_key(&port);   /* port: the NITRO start's key (start_keys.h) */
    port_controls_apply_keys(&port, in->codes);   /* port: the player's keyboard keys (controls.cfg) over config.dat's */
    platform_virtual_key(ACT_HORN, in->codes[INPUT_KEY_HORN]);   /* port: a pad's horn button presses the horn's key */
    platform_virtual_key(ACT_NITRO, RACE_KEYS_PAD_NITRO);        /* port: and its Nitro button, the NITRO start's key */
    platform_virtual_key(ACT_LOOK_BACK, RACE_KEYS_PAD_LOOK_BACK);   /* port: and its Look back button */
    in->stand_in_block = in->own_stand_ins;
    in->queues[0].active = 1;
    fine_queue_clear(&in->fine);   /* port (wheel fine steering) */
}

void drive_input_read_keys(DriveInput *in)
{
    memset(in->keys, 0, sizeof in->keys);
    for (int code = 1; code < KEY_CODES; code++) in->keys[code] = platform_key_down(code);
    key_latch_step();   /* port: a tapped key has been read by one more step */
}

uint32_t drive_input_tick(DriveInput *in, RaceState *race)
{
    if (in->link != NULL) return link_tick(in, race);
    DriveCtx c = { in, race, { race->playback, 0, 1, 0, 0, 0 }, 0, NULL, NULL, 0, 0 };
    const InputPollOps poll = { &c, read_word, no_send, put_word, no_call, NULL, NULL };
    InputPollWords pw = { race->replay, race->playback, 0, 1, 0, 0 };
    input_poll(&poll, &pw);
    InputTickWords tw = { 1, 0, 0, in->ticks, 0, 0, 0, race->playback, 0, 0, 1, 0, 0 };
    c.dropped = &tw.dropped;
    const InputTickOps tick = { &c, take_word, no_call, wait_service, no_call, no_call, no_call, no_drop };
    uint32_t inputs[RACE_PLAYERS] = { 0 };
    input_tick(&tick, &tw, in->ticks, in->queues, inputs, in->stand_in_block + 1, race->players, race->launch_ready);
    in->ticks += 2;
    return inputs[0];
}

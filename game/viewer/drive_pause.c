/* --drive's deferred calls (drive_pause.h). */
#include "viewer/drive_pause.h"

#include "viewer/drive_audio.h"
#include "viewer/drive_joy.h"
#include "viewer/track_viewer.h"
#include "game/platform/platform.h"
#include "game/race/car_held.h"
#include "game/race/fine_queue.h"
#include "game/race/race_camera.h"
#include "game/race/race_chase.h"
#include "game/race/race_detail.h"
#include "game/race/race_sound.h"
#include "game/sys/close_ask.h"
#include "game/sys/port_log.h"

#include <string.h>

enum {
    KEY_ESC = 1, KEY_PAUSE = 0x19, KEY_LSHIFT = 0x2a, KEY_RSHIFT = 0x36,
    PAUSE_IDLE_MS = 1, PHASE_RACING = 1  /* 004c5390 */
};

typedef struct {
    DrivePause *p;
    DriveInput *in;
    RaceState *race;
    DriveHud *hud;
    RacePauseInputs pause;
} PauseCtx;

static void none(void *ctx) { (void)ctx; }
static void none_i(void *ctx, int32_t a) { (void)ctx, (void)a; }
static int32_t none_wait(void *ctx, int32_t kind) { (void)ctx, (void)kind; return 1; }

/* 00475c14(0) while paused: the window's events and the P key; a closed
 * window flips the key so every wait ends. */
static void serve(void *ctx)
{
    PauseCtx *c = ctx;
    if (!platform_poll_events()) c->p->quit = 1;
    else if (platform_close_asked() && input_close_ask_now()) c->p->quit = 1;   /* port: the window closed while paused: the Exit question over the pause */
    if (c->p->quit) {
        c->pause.pause = c->pause.pause == 0;
        return;
    }
    c->pause.pause = platform_key_down(KEY_PAUSE);
    c->pause.esc = platform_key_down(KEY_ESC);
    platform_sleep_ms(PAUSE_IDLE_MS);
}

static void hud_clear(void *ctx) { drive_hud_clear(((PauseCtx *)ctx)->hud); }

static void forces_off(void *ctx) { race_forces_disable(((PauseCtx *)ctx)->race); }
static void forces_on(void *ctx) { race_forces_enable(((PauseCtx *)ctx)->race); }

static void take(void *ctx, int32_t kind)
{
    PauseCtx *c = ctx;
    race_chase_take(c->race, &c->race->chase, kind);
}

/* 004437c8 / 004437f0: the voices and the music to 0 at once, the music
 * ramped back (unless F5 silenced it) */
static void music_now(void *user, int16_t volume) { (void)user, drive_audio_music_volume_now(volume); }
static void music_ramped(void *user, int16_t volume) { (void)user, drive_audio_music_volume(volume); }
static void voices_off(void *ctx) { race_sound_voices_off(((PauseCtx *)ctx)->race, music_now, NULL); }
static void music_back(void *ctx) { race_sound_music_back(((PauseCtx *)ctx)->race, music_ramped, NULL); }

/* 00464240 while paused (00524e63 set): the stream fed and, the original's
 * mixer running on its own, the sound mixed (at volume 0) and its 100 Hz
 * service run, so the music fades back in where the song has got to */
static void serve_music(void *ctx)
{
    serve(ctx);
    drive_audio_pump();
    drive_audio_music_pump();
}

/* 00455600. 0041eba4 (the screen's, not a sound call) is not ported;
 * 0043cbcc / 0043cbe0 turn the controls' forces off and on (with 0052b320;
 * no force hooks here); 004fb7d4 is 0 (no network). */
static void pause(PauseCtx *c)
{
    c->pause = (RacePauseInputs){ c->in->keys[KEY_PAUSE], drive_audio_music_setting(), c->race->chase.kind, 0, 0, c->race->tick,
                                    1, 0 };
    const RacePauseOps ops = { c, none, voices_off, forces_off, serve_music, serve, hud_clear, take, none, none_i, none_wait, music_back,
                               forces_on };
    const uint32_t start = platform_ticks_ms();
    race_pause(&ops, &c->pause, &c->p->keys, &c->hud->police.loading);
    c->p->paused_ms += platform_ticks_ms() - start;
    if (c->in->link == NULL && c->race->replay == 0) {   /* port (wheel fine steering): the words queued before the pause hold the wheel as it was; the wheel may have turned since, so they take its angle now and the car follows the physical wheel at once */
        InputPad unused = { 0, 0, 0 };
        drive_joy_pad_read(&unused);
        fine_queue_refresh(&c->in->fine, c->race->player, drive_joy_fine(), c->race->mirrored);
    }
}

/* 004b90dc: the in-race menu (00447564, drive_menu) or the pause; the timer stands still through either */
static void call(void *ctx, int which)
{
    PauseCtx *c = ctx;
    if (which == RACE_SCHEDULE_PAUSE || (which == RACE_SCHEDULE_MENU && c->p->menu != NULL)) drive_audio_weather_hush((int32_t)c->race->tick);   /* port (rain_tyre_roll) */
    if (which == RACE_SCHEDULE_PAUSE) pause(c);
    if (which == RACE_SCHEDULE_MENU && c->p->menu != NULL) {
        const uint32_t start = platform_ticks_ms();
        c->p->menu(c->p->menu_user);
        c->p->paused_ms += platform_ticks_ms() - start;
    }
}

static int32_t notice_up(void *ctx) { return race_stop_notice_up(((PauseCtx *)ctx)->race); }

static void no_send(void *ctx, int32_t to, const int16_t *words, int32_t size)
{
    (void)ctx, (void)to, (void)words, (void)size;
}

/* 00445e00 in a link race */
static void link_send(void *ctx, int32_t to, const int16_t *words, int32_t size)
{
    const PauseCtx *c = ctx;
    c->in->link->send(to, words, size);
}

static void set(void *ctx, int16_t frame, int32_t which, int16_t arg)
{
    PauseCtx *c = ctx;
    const struct TrackViewerLink *l = c->in->link;
    const InputSendOps send = { c, l != NULL ? link_send : no_send };
    /* 004fbb0c taken as 1 in a local game, as drive_input does; a link race sends the entry (004fb7d4 1) */
    const RaceScheduleWords w = { l != NULL, l != NULL ? l->host : 1, c->race->playback };
    race_schedule_set(&send, c->p->sched, &w, frame, which, arg);
}

static void detail(void *ctx, int32_t segments) { race_detail_request(segments, &((PauseCtx *)ctx)->p->detail_pending); }

void drive_pause_start(DrivePause *p)
{
    memset(p, 0, sizeof *p);
    p->detail_pending = -1;
    p->port_resume_keys = 1;
}

void drive_pause_frame(DrivePause *p, DriveInput *in, RaceState *race, DriveHud *hud, int16_t frame)
{
    PauseCtx c = { p, in, race, hud, { 0 } };
    const RaceScheduleOps sched = { &c, call };
    race_schedule_run(&sched, p->sched, frame);
    const RaceMenuKeysOps keys = { &c, notice_up, set, detail };
    const RaceMenuKeysInputs inputs = { race->tick, race->phase, in->keys[KEY_ESC], in->keys[KEY_PAUSE],
                                        in->keys[KEY_LSHIFT], in->keys[KEY_RSHIFT], race->playback, race->replay,
                                        p->detail };
    race_menu_keys_phase(&p->keys, race->phase == PHASE_RACING, race->tick, p->port_resume_keys);
    p->keys.dropped = race->dropped, p->keys.w509d70 = race->end_state;
    if (!p->port_keys_marked && race_menu_keys_open(&p->keys, race->phase == PHASE_RACING, race->tick, race->replay))
        port_log("mark:race_keys\n"), p->port_keys_marked = 1;   /* port (test harness): a script waits for it before its ESC; once a race */
    race_menu_keys(&keys, &inputs, &p->keys, frame);
    race->dropped = p->keys.dropped, race->end_state = p->keys.w509d70;
}

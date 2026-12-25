/* The race's loop (race_run.h). */
#include "game/race/race_run.h"

#include <stdio.h>

static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) failures++, printf("%s:%d: %s\n", __FILE__, __LINE__, #x); } while (0)

enum { PHASE_RACING = 1, PHASE_CATCHING_UP = 3, STUCK_AFTER = 1000 };

/* a replay's «Done» clicked: the race catches up for as long as the button reads down, and it reads down until the window's messages
 * have brought its release */
typedef struct {
    RaceState race;
    RaceRunWords words;
    int clicked, released, seeking_frames, stuck;
} Rig;

static void frame(void *ctx, int32_t n)
{
    Rig *r = ctx;
    (void)n;
    if (!r->clicked) {
        r->clicked = 1;
        r->race.phase = PHASE_CATCHING_UP;
    } else if (r->race.phase == PHASE_CATCHING_UP) {
        if (r->released) r->race.phase = PHASE_RACING;
        else if (++r->seeking_frames > STUCK_AFTER) r->stuck = 1, r->race.phase = PHASE_RACING;
    } else {
        r->race.end_state = 1;
    }
}
static void events(void *ctx) { ((Rig *)ctx)->released = 1; }
static void service(void *ctx) { Rig *r = ctx; if (!r->clicked) r->words.timer = r->words.done + 1; else r->words.timer++; }

static void nop(void *ctx) { (void)ctx; }
static void nop_i(void *ctx, int32_t a) { (void)ctx, (void)a; }
static void nop_ii(void *ctx, int32_t a, int32_t b) { (void)ctx, (void)a, (void)b; }
static void nop_iii(void *ctx, int32_t a, int32_t b, int32_t c) { (void)ctx, (void)a, (void)b, (void)c; }
static void nop_iiii(void *ctx, int32_t a, int32_t b, int32_t c, int32_t d) { (void)ctx, (void)a, (void)b, (void)c, (void)d; }
static void nop_queue(void *ctx, InputQueue *q) { (void)ctx, (void)q; }
static int32_t nop_wait(void *ctx, int32_t kind) { (void)ctx, (void)kind; return 1; }

/* port: the original's window thread runs beside the loop, so a release is seen while it seeks; here the loop asks for the messages */
static void test_a_click_is_let_go_while_the_replay_catches_up(void)
{
    static Rig r;
    r.race.race_type = 1;
    const RaceRunOps ops = {
        .ctx = &r, .service = service, .screen_mode = nop_iii, .load_pick = nop_i, .setup_43cbe0 = nop, .force_43cbf4 = nop,
        .setup_443b64 = nop, .setup_443924 = nop, .start_voices = nop, .engines_start = nop, .detail_setup = nop_i, .track_info = nop,
        .setup_457594 = nop, .setup_44edd8 = nop, .cars_enter = nop, .trail_bank = nop, .manager_start = nop, .net_send = nop_i,
        .net_wait = nop_wait, .setup_44d2c4 = nop, .ai_setup = nop, .palette_cars = nop, .setup_446a0c = nop, .pointer_load = nop_i,
        .dash_colours = nop, .dash_load = nop, .setup_48f8e0 = nop, .setup_473578 = nop, .palette_writes = nop, .cockpit_colours = nop,
        .setup_4574ec = nop, .hud_colours = nop, .setup_446aec = nop, .palette_banks = nop, .setup_446918 = nop, .setup_4470dc = nop,
        .setup_446af0 = nop, .music_setup = nop, .music = nop, .select_front = nop, .clip = nop_iiii, .queue_reset = nop_queue,
        .queue_prime = nop_queue, .show_loading = nop, .video_flip = nop, .wait_screen = nop, .laps_start = nop_ii, .tick = nop,
        .setup_461f54 = nop, .setup_410250 = nop, .frame = frame, .draw = nop, .end_43cbcc = nop, .end_hook = nop, .end_446acc = nop,
        .end_44d2e4 = nop, .end_450a68 = nop, .cockpit_teardown = nop, .end_45106c = nop, .end_40d6f4 = nop, .end_44eef8 = nop,
        .end_440968 = nop, .trail_free = nop, .results_45aa34 = nop, .end_443be0 = nop, .events = events };
    race_run(&ops, &r.race, &r.words);
    CHECK(r.clicked);
    CHECK(!r.stuck);
    CHECK(r.seeking_frames == 0);
}

int main(void)
{
    test_a_click_is_let_go_while_the_replay_catches_up();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}

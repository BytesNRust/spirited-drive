/* The Multiplayer screen's three tiles: where the keys and the pointer go, what chooses, and what leaves. */
#include "game/frontend/net_tiles.h"
#include "game/frontend/ui_kit_metrics.h"
#include "test.h"

#include <stddef.h>
#include <string.h>

enum { ENTER = 0x0d, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, DOWN = 0x5000, LEFT = 0x4b00, RIGHT = 0x4d00 };
enum { REST = 0 };

/* one step a loop: the key held, the buttons held, and the pointer's place when the mouse moved (x < 0: not moved) */
typedef struct Step { int key; int buttons; int x, y; } Step;
#define KEY(k) { (k), 0, -1, -1 }
#define MOUSE(b, x, y) { 0, (b), (x), (y) }
#define NONE KEY(REST)

typedef struct Script {
    const Step *steps;
    int count, at;
    int x, y;                 /* the pointer */
    NetTile focus;            /* the last drawn */
    NetTile chosen[8];
    int journeys, race_on;    /* the journey (counting from 1) that goes to the race; 0 none */
    int started_held;         /* journeys started with a key or a button still down */
    int forgets, forgot_after[8];   /* presses forgotten, and the journeys done at each */
} Script;

static Step now(const Script *s) { return s->at < s->count ? s->steps[s->at] : (Step)KEY(s->at % 2 ? ESCAPE : REST); }
static void move_to(void *ctx, int32_t x, int32_t y) { Script *const s = ctx; s->x = x, s->y = y; }
static int32_t in_rect(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1)
{
    const Script *const s = ctx;
    return s->x >= x0 && s->x < x1 && s->y >= y0 && s->y < y1;
}
static int32_t key(void *ctx) { return now(ctx).key; }
static int32_t buttons(void *ctx) { return now(ctx).buttons; }
static void draw(void *ctx, NetTile focus) { ((Script *)ctx)->focus = focus; }
static void sound(void *ctx, int32_t n) { (void)ctx, (void)n; }
static void idle(void *ctx)
{
    Script *const s = ctx;
    s->at++;
    const Step n = now(s);
    if (n.x >= 0) s->x = n.x, s->y = n.y;
}
static int32_t journey(void *ctx, NetTile tile)
{
    Script *const s = ctx;
    s->started_held += now(s).key != 0 || now(s).buttons != 0;
    if (s->journeys < 8) s->chosen[s->journeys] = tile;
    s->journeys++;
    return s->journeys == s->race_on;
}

static void forget(void *ctx)
{
    Script *const s = ctx;
    if (s->forgets < 8) s->forgot_after[s->forgets] = s->journeys;
    s->forgets++;
}

static int32_t run(Script *s)
{
    const NetTilesOps ops = { move_to, in_rect, key, buttons, draw, sound, idle, journey, forget, s };
    if (s->count > 0 && s->steps[0].x >= 0) s->x = s->steps[0].x, s->y = s->steps[0].y;
    return net_tiles_menu(&ops);
}

#define SCRIPT(...) \
    static const Step STEPS[] = { __VA_ARGS__ }; \
    Script s = { .steps = STEPS, .count = (int)(sizeof STEPS / sizeof STEPS[0]), .focus = NET_TILE_COUNT }

static void test_the_layout(void)
{
    const NetTileRect host = net_tile_rect(NET_TILE_HOST), join = net_tile_rect(NET_TILE_JOIN), watch = net_tile_rect(NET_TILE_WATCH);
    CHECK_EQ_INT(host.x, 28);   /* the pair, 583 wide, centred */
    CHECK_EQ_INT(host.y, 112);
    CHECK_EQ_INT(host.w, 288);
    CHECK_EQ_INT(host.h, 130);
    CHECK_EQ_INT(join.x, 323);
    CHECK_EQ_INT(join.y, 112);
    CHECK_EQ_INT(join.w, 288);
    CHECK_EQ_INT(join.h, 130);
    CHECK_EQ_INT(watch.x, (640 - 288) / 2);
    CHECK_EQ_INT(watch.y, 254);
    /* the tiles stand as Control Central's: 7 free pixels sideways and 12 stacked between frames (ui_kit_metrics.h; the CD's: 331 to 339 and 240 to 253) */
    CHECK_EQ_INT(join.x - (host.x + host.w), UI_TILE_GAP_CENTRAL_SIDE);
    CHECK_EQ_INT(watch.y - (host.y + host.h), UI_TILE_GAP_CENTRAL_STACK);
    CHECK_EQ_INT(host.x, (640 - (2 * 288 + UI_TILE_GAP_CENTRAL_SIDE)) / 2);   /* the pair centred (57 pixels over: one more on the right) */
    CHECK_EQ_INT(watch.w, 288);
    CHECK_EQ_INT(watch.h, 130);
}

static void test_opens_on_host_and_enter_chooses_it(void)
{
    SCRIPT(NONE, KEY(ENTER));
    s.race_on = 1;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.focus, NET_TILE_HOST);
    CHECK_EQ_INT(s.journeys, 1);
    CHECK_EQ_INT(s.chosen[0], NET_TILE_HOST);
}

static void test_right_is_join_and_left_is_host(void)
{
    SCRIPT(NONE, KEY(RIGHT), NONE, KEY(LEFT), NONE, KEY(RIGHT), NONE, KEY(SPACE));
    s.race_on = 1;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.chosen[0], NET_TILE_JOIN);
}

static void test_down_to_watch(void)
{
    SCRIPT(NONE, KEY(DOWN), NONE, KEY(ENTER));
    s.race_on = 1;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.chosen[0], NET_TILE_WATCH);
}

static void test_down_twice_is_cancel(void)
{
    SCRIPT(NONE, KEY(DOWN), NONE, KEY(DOWN), NONE, KEY(ENTER));
    CHECK_EQ_INT(run(&s), NET_TILES_LEAVE);
    CHECK_EQ_INT(s.focus, NET_TILE_CANCEL);
    CHECK_EQ_INT(s.journeys, 0);
}

/* Up from CANCEL is Watch, Up from Watch the tile Down was pressed on */
static void test_up_comes_back_the_way_it_went(void)
{
    SCRIPT(NONE, KEY(RIGHT), NONE, KEY(DOWN), NONE, KEY(DOWN), NONE, KEY(UP), NONE, KEY(UP), NONE, KEY(ENTER));
    s.race_on = 1;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.chosen[0], NET_TILE_JOIN);
}

static void test_sideways_does_nothing_below(void)
{
    SCRIPT(NONE, KEY(DOWN), NONE, KEY(RIGHT), NONE, KEY(LEFT), NONE, KEY(ENTER));
    s.race_on = 1;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.chosen[0], NET_TILE_WATCH);
}

/* owner 2026-12-05: Down on Cancel goes back to the tile Down first left; Up on Host or Join goes to Cancel */
static void test_down_on_cancel_wraps_to_the_tile_it_left(void)
{
    SCRIPT(NONE, KEY(RIGHT), NONE, KEY(DOWN), NONE, KEY(DOWN), NONE, KEY(DOWN), NONE, KEY(ENTER));
    s.race_on = 1;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.chosen[0], NET_TILE_JOIN);
}

static void test_down_on_cancel_wraps_to_host_from_host(void)
{
    SCRIPT(NONE, KEY(DOWN), NONE, KEY(DOWN), NONE, KEY(DOWN), NONE, KEY(ENTER));
    s.race_on = 1;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.chosen[0], NET_TILE_HOST);
}

static void test_up_on_the_top_row_is_cancel(void)
{
    SCRIPT(NONE, KEY(UP), NONE, KEY(ENTER));
    CHECK_EQ_INT(run(&s), NET_TILES_LEAVE);
    CHECK_EQ_INT(s.focus, NET_TILE_CANCEL);
    CHECK_EQ_INT(s.journeys, 0);
}

/* the wrap is reversible: Up to Cancel, Down again is the tile Up left (Join here) */
static void test_up_to_cancel_and_down_is_the_same_tile(void)
{
    SCRIPT(NONE, KEY(RIGHT), NONE, KEY(UP), NONE, KEY(DOWN), NONE, KEY(ENTER));
    s.race_on = 1;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.chosen[0], NET_TILE_JOIN);
}

/* no sideways change: Host and Join as before, and Cancel and Watch do not swap */
static void test_cancel_has_no_sideways_step(void)
{
    SCRIPT(NONE, KEY(DOWN), NONE, KEY(DOWN), NONE, KEY(RIGHT), NONE, KEY(LEFT), NONE, KEY(ENTER));
    CHECK_EQ_INT(run(&s), NET_TILES_LEAVE);
    CHECK_EQ_INT(s.focus, NET_TILE_CANCEL);
}

static void test_escape_leaves(void)
{
    SCRIPT(NONE, KEY(ESCAPE));
    CHECK_EQ_INT(run(&s), NET_TILES_LEAVE);
    CHECK_EQ_INT(s.journeys, 0);
}

static void test_the_pointer_lights_and_a_click_chooses(void)
{
    SCRIPT(NONE, MOUSE(0, 470, 150), NONE, MOUSE(1, 470, 150));
    s.race_on = 1;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.focus, NET_TILE_JOIN);
    CHECK_EQ_INT(s.chosen[0], NET_TILE_JOIN);
}

static void test_a_click_off_every_tile_chooses_nothing(void)
{
    SCRIPT(NONE, MOUSE(0, 320, 60), MOUSE(1, 320, 60), NONE, KEY(ESCAPE));
    CHECK_EQ_INT(run(&s), NET_TILES_LEAVE);
    CHECK_EQ_INT(s.journeys, 0);
}

static void test_the_right_button_leaves(void)
{
    SCRIPT(NONE, MOUSE(2, 470, 150));
    CHECK_EQ_INT(run(&s), NET_TILES_LEAVE);
    CHECK_EQ_INT(s.journeys, 0);
}

/* the key or button that opened the screen is still down: nothing until it is let go */
static void test_held_at_the_open(void)
{
    SCRIPT({ ENTER, 1, 470, 150 }, { ENTER, 1, -1, -1 }, { 0, 1, -1, -1 }, NONE, KEY(ESCAPE));
    CHECK_EQ_INT(run(&s), NET_TILES_LEAVE);
    CHECK_EQ_INT(s.journeys, 0);
}

/* a journey that does not race comes back to the three tiles, on its own tile; the key that ended it does nothing while held */
static void test_a_journey_comes_back(void)
{
    SCRIPT(NONE, KEY(DOWN), NONE, KEY(ENTER), NONE, KEY(ESCAPE), KEY(ESCAPE), NONE, KEY(ENTER), NONE);
    s.race_on = 2;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.journeys, 2);
    CHECK_EQ_INT(s.chosen[0], NET_TILE_WATCH);
    CHECK_EQ_INT(s.chosen[1], NET_TILE_WATCH);
}

/* the CD's screen ran out after 120 s and went to the race: here nothing runs out */
static void test_no_time_runs_out(void)
{
    static Step steps[20001];
    steps[20000] = (Step)KEY(ENTER);
    for (int i = 0; i < 20000; i++) steps[i] = (Step)NONE;
    Script s = { .steps = steps, .count = 20001, .focus = NET_TILE_COUNT, .race_on = 1 };
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.journeys, 1);
}

/* the journey's first banner closes on any key or button: it starts once the one that chose it is let go */
static void test_the_journey_starts_once_let_go(void)
{
    {
        SCRIPT(NONE, KEY(ENTER), KEY(ENTER), KEY(ENTER), NONE);
        s.race_on = 1;
        CHECK_EQ_INT(run(&s), NET_TILES_RACE);
        CHECK_EQ_INT(s.journeys, 1);
        CHECK_EQ_INT(s.started_held, 0);
        CHECK_EQ_INT(s.at, 4);
    }
    {
        SCRIPT(NONE, MOUSE(1, 470, 150), { 0, 1, -1, -1 }, NONE);
        s.race_on = 1;
        CHECK_EQ_INT(run(&s), NET_TILES_RACE);
        CHECK_EQ_INT(s.journeys, 1);
        CHECK_EQ_INT(s.started_held, 0);
        CHECK_EQ_INT(s.at, 3);
    }
}

/* no press made before the screen was up reaches it, and none made during a journey reaches what comes next */
static void test_presses_are_forgotten_at_each_change(void)
{
    SCRIPT(NONE, KEY(ENTER), NONE, NONE, KEY(ENTER));
    s.race_on = 2;
    CHECK_EQ_INT(run(&s), NET_TILES_RACE);
    CHECK_EQ_INT(s.forgets, 3);
    CHECK_EQ_INT(s.forgot_after[0], 0);   /* as the screen opens */
    CHECK_EQ_INT(s.forgot_after[1], 1);   /* back from a journey */
    CHECK_EQ_INT(s.forgot_after[2], 2);   /* on the way to the race */
}

/* CANCEL lit is the same word in the same place, lit ("Canl"); "Cacl" is the games box's own, upright */
static void test_cancel_lit_is_the_bottom_one(void)
{
    CHECK(strcmp(net_tiles_cancel_shape(NET_TILE_CANCEL, NET_TILE_COUNT), "Canl") == 0);
    CHECK(strcmp(net_tiles_cancel_shape(NET_TILE_HOST, NET_TILE_COUNT), "Cand") == 0);
    CHECK(strcmp(net_tiles_cancel_shape(NET_TILE_CANCEL, NET_TILE_JOIN), "Cand") == 0);   /* a tile's journey: the box has its own */
}

int main(void)
{
    test_cancel_lit_is_the_bottom_one();
    test_presses_are_forgotten_at_each_change();
    test_the_journey_starts_once_let_go();
    test_the_layout();
    test_opens_on_host_and_enter_chooses_it();
    test_right_is_join_and_left_is_host();
    test_down_to_watch();
    test_down_twice_is_cancel();
    test_down_on_cancel_wraps_to_the_tile_it_left();
    test_down_on_cancel_wraps_to_host_from_host();
    test_up_on_the_top_row_is_cancel();
    test_up_to_cancel_and_down_is_the_same_tile();
    test_cancel_has_no_sideways_step();
    test_up_comes_back_the_way_it_went();
    test_sideways_does_nothing_below();
    test_escape_leaves();
    test_the_pointer_lights_and_a_click_chooses();
    test_a_click_off_every_tile_chooses_nothing();
    test_the_right_button_leaves();
    test_held_at_the_open();
    test_a_journey_comes_back();
    test_no_time_runs_out();
    return TEST_REPORT();
}

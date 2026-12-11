/* Control Central's INVITE... button (game/frontend/central_invite.c): where it stands (the panel's last box until an eighth player
 * takes it, then beside the title), when it shows (a link game whose host has an invitation), what the pointer finds, what a click opens. */
#include "game/frontend/central_invite.h"
#include "game/frontend/central_run.h"

#include "tests/test.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>


/* the library's settings read files through the platform; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { (void)data; }
bool platform_user_file_exists(const char *name) { (void)name; return false; }
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path, (void)size; return NULL; }
uint8_t *platform_user_read_file_at(const char *rel, size_t *size) { (void)rel, (void)size; return NULL; }

static struct {
    int inviting, shown_again, px, py, frames, lit_style;
    char word[32];
} fk;

static int32_t f_invite(void *ctx, int32_t show)
{
    (void)ctx;
    if (show) fk.shown_again++;
    return fk.inviting;
}
static int32_t f_in_rect(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1)
{
    (void)ctx;
    return fk.px >= x0 && fk.px <= x1 && fk.py >= y0 && fk.py <= y1;
}
static int32_t f_text_width(void *ctx, const char *text) { (void)ctx; return (int32_t)strlen(text) * 10; }
static void f_text_select(void *ctx, int32_t style) { (void)ctx; fk.lit_style = style; }
static void f_text_shadowed(void *ctx, const char *text, int32_t x, int32_t y)
{
    (void)ctx, (void)x, (void)y;
    snprintf(fk.word, sizeof fk.word, "%s", text);
}
static void f_frame(void *ctx, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t c) { (void)ctx, (void)x0, (void)y0, (void)x1, (void)y1, (void)c; fk.frames++; }

static ControlCentralOps ops_with(int32_t (*invite)(void *, int32_t))
{
    ControlCentralOps o;
    memset(&o, 0, sizeof o);
    o.in_rect = f_in_rect, o.text_width = f_text_width, o.text_select = f_text_select, o.text_shadowed = f_text_shadowed;
    o.frame_rect = f_frame, o.invite = invite;
    return o;
}

static void test_the_last_box_until_eight_players(void)
{
    for (int players = 1; players < 8; players++) {
        const CentralInviteBox b = central_invite_box(players);
        CHECK_EQ_INT(b.x0, 482);
        CHECK_EQ_INT(b.x1, 639);
        CHECK_EQ_INT(b.y0, 0x1d);
        CHECK_EQ_INT(b.y1, 0x1d + 0x1a);
    }
    const CentralInviteBox title = central_invite_box(8);
    CHECK(title.y0 >= 0x38);   /* below the panel */
    CHECK(title.x0 > 320 && title.x1 < 640);   /* right of the title */
}

static void test_shown_only_to_an_inviting_host(void)
{
    ControlCentralState st;
    memset(&st, 0, sizeof st);
    ControlCentralOps o = ops_with(f_invite);
    CentralRun r;
    memset(&r, 0, sizeof r);
    r.st = &st, r.ops = &o;
    memset(&fk, 0, sizeof fk);
    st.lost = 1, st.players = 2;
    CHECK_EQ_INT(central_invite_shown(&r), 0);   /* no internet race hosted */
    fk.inviting = 1;
    CHECK_EQ_INT(central_invite_shown(&r), 1);
    st.lost = 0;
    CHECK_EQ_INT(central_invite_shown(&r), 0);   /* not a link game */
    st.lost = 1;
    o.invite = NULL;
    CHECK_EQ_INT(central_invite_shown(&r), 0);   /* no op: the exe's screen */
}

static void test_the_pointer_finds_it_where_it_stands(void)
{
    ControlCentralState st;
    memset(&st, 0, sizeof st);
    ControlCentralOps o = ops_with(f_invite);
    CentralRun r;
    memset(&r, 0, sizeof r);
    r.st = &st, r.ops = &o;
    memset(&fk, 0, sizeof fk);
    fk.inviting = 1, st.lost = 1, st.players = 3;
    fk.px = 560, fk.py = 42;
    CHECK_EQ_INT(central_invite_hit(&r), 1);
    fk.px = 100;
    CHECK_EQ_INT(central_invite_hit(&r), 0);   /* the first box: a player's */
    st.players = 8, fk.px = 560, fk.py = 42;
    CHECK_EQ_INT(central_invite_hit(&r), 0);   /* the eighth player's box now */
    fk.py = 77;
    CHECK_EQ_INT(central_invite_hit(&r), 1);   /* beside the title */
    fk.inviting = 0;
    CHECK_EQ_INT(central_invite_hit(&r), 0);
}

static void test_drawn_lit_and_opened(void)
{
    ControlCentralState st;
    memset(&st, 0, sizeof st);
    ControlCentralOps o = ops_with(f_invite);
    CentralRun r;
    memset(&r, 0, sizeof r);
    r.st = &st, r.ops = &o;
    memset(&fk, 0, sizeof fk);
    fk.inviting = 1, st.lost = 1, st.players = 2, r.item = CC_NONE;
    central_invite_draw(&r);
    CHECK(strcmp(fk.word, "INVITE...") == 0);
    CHECK_EQ_INT(fk.frames, 0);
    r.item = CC_INVITE;
    central_invite_draw(&r);
    CHECK(fk.frames > 0);   /* lit: framed */
    central_invite_open(&r);
    CHECK_EQ_INT(fk.shown_again, 1);
    CHECK_EQ_INT(r.redraw, 1);
    fk.inviting = 0, fk.word[0] = 0;
    central_invite_draw(&r);
    CHECK_EQ_INT(fk.word[0], 0);   /* nothing drawn without an invitation */
}

static void k_nothing(void *ctx) { (void)ctx; }
static void k_sound(void *ctx, int32_t s) { (void)ctx, (void)s; }
static void k_select(void *ctx, int32_t picture) { (void)ctx, (void)picture; }
static void k_deadline(void *ctx, int32_t time) { (void)ctx, (void)time; }
static int32_t k_ticks(void *ctx) { return (void)ctx, 0; }
static void k_move_to(void *ctx, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; }

/* the keys' (and the pad's, which sends them) way to it: Up from the top of the right column, Down back, Enter opens it */
static void test_the_keys_reach_it(void)
{
    enum { UP = 0x4800, DOWN = 0x5000 };
    int16_t race_type = 0, net_second = 0, net_self = 0, net_player = 0, opponent = 0, other_car[8] = { 0 };
    int32_t screen = 0;
    ControlCentralState st;
    memset(&st, 0, sizeof st);
    st.lost = 1, st.players = 2;
    st.race_type = &race_type, st.net_second = &net_second, st.net_self = &net_self, st.net_player = &net_player, st.opponent = &opponent;
    st.other_car = other_car, st.screen = &screen;
    ControlCentralOps o = ops_with(f_invite);
    o.pointer_off = k_nothing, o.pointer_click = k_nothing, o.pointer_move_to = k_move_to, o.sound = k_sound, o.select = k_select;
    o.deadline_set = k_deadline, o.ticks = k_ticks, o.drain = k_nothing;
    CentralRun r;
    memset(&fk, 0, sizeof fk);
    fk.inviting = 1;
    memset(&r, 0, sizeof r);
    r.st = &st, r.ops = &o, r.keys_armed = 1, r.item = CC_OPPONENT;
    central_keys(&r, UP);
    CHECK_EQ_INT(r.item, CC_INVITE);   /* above the opponent's card */
    r.keys_armed = 1;
    CHECK_EQ_INT(central_select(&r), 0);   /* Enter (or the pad's A) on it: the invitation is shown, the screen goes on */
    CHECK_EQ_INT(fk.shown_again, 1);
    CHECK_EQ_INT(r.item, CC_INVITE);
    r.keys_armed = 1;
    central_keys(&r, DOWN);
    CHECK_EQ_INT(r.item, CC_OPPONENT);   /* and back */
    r.keys_armed = 1, r.item = CC_INVITE;
    central_keys(&r, UP);
    CHECK(r.item != CC_INVITE && r.item != CC_OPPONENT);   /* on up, round to the bottom row, as the top item's Up went */
    fk.inviting = 0;   /* no invitation: Up from the top goes round as before */
    r.keys_armed = 1, r.item = CC_OPPONENT;
    central_keys(&r, UP);
    CHECK(r.item != CC_INVITE);
}

/* every state a host can sit in: Up and Down alone must reach the button from the item the screen opens on */
static int reaches_invite(int race, int self, int host, int players, int view_only, int e7b, int start)
{
    enum { UP = 0x4800, DOWN = 0x5000 };
    int16_t race_type = (int16_t)race, net_second = 0, net_self = (int16_t)self, net_player = 0, opponent = 0, other_car[8] = { 0 };
    int32_t screen = 0;
    ControlCentralState st;
    memset(&st, 0, sizeof st);
    st.lost = 1, st.players = (int16_t)players, st.net_host = host, st.view_only = (int16_t)view_only, st.e7b = (int16_t)e7b;
    st.race_type = &race_type, st.net_second = &net_second, st.net_self = &net_self, st.net_player = &net_player, st.opponent = &opponent;
    st.other_car = other_car, st.screen = &screen;
    ControlCentralOps o = ops_with(f_invite);
    o.pointer_off = k_nothing, o.pointer_click = k_nothing, o.pointer_move_to = k_move_to, o.sound = k_sound, o.select = k_select;
    o.deadline_set = k_deadline, o.ticks = k_ticks, o.drain = k_nothing;
    fk.inviting = 1;
    int seen[64] = { 0 }, queue[64], head = 0, tail = 0;
    queue[tail++] = start, seen[start] = 1;
    while (head < tail) {
        const int from = queue[head++];
        if (from == CC_INVITE) return 1;
        for (int k = 0; k < 2; k++) {
            CentralRun r;
            memset(&r, 0, sizeof r);
            r.st = &st, r.ops = &o, r.keys_armed = 1, r.item = (int16_t)from;
            central_keys(&r, k ? DOWN : UP);
            if (r.item >= 0 && r.item < 64 && !seen[r.item]) seen[r.item] = 1, queue[tail++] = r.item;
        }
    }
    return 0;
}

static void test_the_keys_reach_it_in_every_host_state(void)
{
    for (int race = 0; race < 4; race++)
        for (int self = 0; self < 2; self++)
            for (int players = 1; players <= 8; players++)
                for (int view_only = 0; view_only < 2; view_only++)
                    for (int e7b = 0; e7b < 2; e7b++) {
                        const int ok = reaches_invite(race, self, 1, players, view_only, e7b, CC_RACE);
                        if (!ok) printf("no way: race %d self %d players %d view_only %d e7b %d\n", race, self, players, view_only, e7b);
                        CHECK_EQ_INT(ok, 1);
                    }
}

int main(void)
{
    test_the_last_box_until_eight_players();
    test_shown_only_to_an_inviting_host();
    test_the_pointer_finds_it_where_it_stands();
    test_drawn_lit_and_opened();
    test_the_keys_reach_it();
    test_the_keys_reach_it_in_every_host_state();
    return TEST_REPORT();
}

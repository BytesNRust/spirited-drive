/* Control Central's INVITE... button (game/frontend/central_invite.c): where it stands (the panel's last box until an eighth player
 * takes it, then beside the title), when it shows (a link game whose host has an invitation), what the pointer finds, what a click opens. */
#include "game/frontend/central_invite.h"

#include "tests/test.h"

#include <stdio.h>
#include <string.h>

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

int main(void)
{
    test_the_last_box_until_eight_players();
    test_shown_only_to_an_inviting_host();
    test_the_pointer_finds_it_where_it_stands();
    test_drawn_lit_and_opened();
    return TEST_REPORT();
}

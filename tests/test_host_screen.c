/* The Host a race screen (game/frontend/host_screen.c): the Join screen's rows under the tile (type, this machine's IP, port), HOST RACE in
 * the foot at the left, CANCEL at the right, the keys and the pointer, and what each item runs: the type switched, the port's dialog, HOST RACE, CANCEL and
 * Escape. */
#include "game/frontend/host_screen.h"

#include "tests/test.h"

#include <string.h>

enum { ENTER = 0x0d, ESCAPE = 0x1b, UP = 0x4800, DOWN = 0x5000, LEFT = 0x4b00, RIGHT = 0x4d00 };

/* each key is held for one pass in four, let go for the others (a key held as the screen opens, or a dialog closes, does nothing) */
typedef struct Fake {
    const int *keys;
    int key_count, key_at, pass;
    int click_x, click_y, click_pass, right_click_pass;   /* a left click at (x, y) on that pass; a right click */
    int px, py;
    int typed[8], typed_count, edits, edit_internet, starts, start_internet, start_races;
    int drawn_internet;
    HostItem drawn_focus;
} Fake;

static Fake F;

static void move_to(void *c, int32_t x, int32_t y) { (void)c; F.px = x, F.py = y; }
static int32_t in_rect(void *c, int32_t x0, int32_t x1, int32_t y0, int32_t y1) { (void)c; return F.px >= x0 && F.px < x1 && F.py >= y0 && F.py < y1; }

static int32_t key(void *c)
{
    (void)c;
    if (F.pass % 4 != 3 || F.key_at >= F.key_count) return 0;
    return F.keys[F.key_at];
}

static int32_t buttons(void *c)
{
    (void)c;
    if (F.click_pass != 0 && F.pass == F.click_pass) return 1;
    return F.right_click_pass != 0 && F.pass == F.right_click_pass ? 2 : 0;
}

static void draw(void *c, HostItem focus, int internet) { (void)c; F.drawn_focus = focus, F.drawn_internet = internet; }
static void sound(void *c, int32_t s) { (void)c, (void)s; }

static void idle(void *c)
{
    (void)c;
    if (F.pass % 4 == 3 && F.key_at < F.key_count) F.key_at++;
    F.pass++;
    if (F.click_pass != 0 && F.pass == F.click_pass - 2) F.px = F.click_x, F.py = F.click_y;   /* the pointer moved onto it, then pressed */
    if (F.pass == 400) F.key_at = F.key_count, F.right_click_pass = 402;   /* a stuck walk leaves */
}

static void forget(void *c) { (void)c; }
static void type(void *c, int internet) { (void)c; F.typed[F.typed_count++ & 7] = internet; }
static void edit(void *c, int internet) { (void)c; F.edits++, F.edit_internet = internet; }
static int32_t start(void *c, int internet) { (void)c; F.starts++, F.start_internet = internet; return F.start_races; }

static const HostScreenOps OPS = { move_to, in_rect, key, buttons, draw, sound, idle, forget, type, edit, start, NULL };

static int32_t run(int internet, const int *keys, int n)
{
    memset(&F, 0, sizeof F);
    F.keys = keys, F.key_count = n;
    return host_screen_run(internet, &OPS);
}

static int32_t click_on(int internet, HostItem item, int races)
{
    memset(&F, 0, sizeof F);
    const JoinRect r = host_screen_rect(item);
    F.click_x = r.x + 2, F.click_y = r.y + 2, F.click_pass = 10, F.start_races = races;
    return host_screen_run(internet, &OPS);
}

static void test_rows_are_the_join_screens(void)
{
    const JoinRect t = host_screen_rect(HOST_ITEM_TYPE), jt = join_screen_rect(JOIN_ITEM_TYPE);
    const JoinRect p = host_screen_rect(HOST_ITEM_PORT), jp = join_screen_rect(JOIN_ITEM_PORT);
    const JoinRect c = host_screen_rect(HOST_ITEM_CANCEL), jc = join_screen_rect(JOIN_ITEM_CANCEL);
    CHECK(t.x == jt.x && t.y == jt.y && t.w == jt.w && t.h == jt.h);
    CHECK(p.x == jp.x && p.y == jp.y && p.w == jp.w && p.h == jp.h);   /* PORT on the Join screen's PORT row: the IP's row between */
    CHECK(c.x == jc.x && c.y == jc.y && c.w == jc.w && c.h == jc.h);
    const JoinRect s = host_screen_rect(HOST_ITEM_START), js = join_screen_rect(JOIN_ITEM_CONNECT);
    CHECK(s.x == js.x && s.y == js.y && s.w == js.w && s.h == js.h);   /* HOST RACE where Join's CONNECT is: the foot's left, CANCEL's size */
    CHECK_EQ_INT(s.x, 0);
    CHECK(s.y == c.y && s.w == c.w && s.h == c.h);
}

static void test_step(void)
{
    CHECK_EQ_INT(host_screen_step(HOST_ITEM_TYPE, 1), HOST_ITEM_PORT);
    CHECK_EQ_INT(host_screen_step(HOST_ITEM_PORT, 1), HOST_ITEM_START);
    CHECK_EQ_INT(host_screen_step(HOST_ITEM_START, 1), HOST_ITEM_CANCEL);
    CHECK_EQ_INT(host_screen_step(HOST_ITEM_CANCEL, 1), HOST_ITEM_TYPE);
    CHECK_EQ_INT(host_screen_step(HOST_ITEM_TYPE, 0), HOST_ITEM_CANCEL);
}

static void test_type_flips_with_left_right_and_enter(void)
{
    static const int keys[] = { RIGHT, LEFT, ENTER, ESCAPE };
    CHECK_EQ_INT(run(0, keys, 4), HOST_SCREEN_BACK);
    CHECK_EQ_INT(F.typed_count, 3);
    CHECK(F.typed[0] == 1 && F.typed[1] == 0 && F.typed[2] == 1);
    CHECK_EQ_INT(F.starts, 0);
}

static void test_port_opens_its_dialog_for_the_type(void)
{
    static const int keys[] = { RIGHT, DOWN, ENTER, ESCAPE };
    CHECK_EQ_INT(run(0, keys, 4), HOST_SCREEN_BACK);
    CHECK_EQ_INT(F.edits, 1);
    CHECK_EQ_INT(F.edit_internet, 1);
}

static void test_host_race_runs_and_opens(void)
{
    static const int keys[] = { DOWN, DOWN, ENTER };
    memset(&F, 0, sizeof F);
    F.keys = keys, F.key_count = 3, F.start_races = 1;
    CHECK_EQ_INT(host_screen_run(1, &OPS), HOST_SCREEN_RACE);
    CHECK_EQ_INT(F.starts, 1);
    CHECK_EQ_INT(F.start_internet, 1);
}

static void test_host_race_refused_stays(void)
{
    static const int keys[] = { DOWN, DOWN, ENTER, ESCAPE };
    CHECK_EQ_INT(run(0, keys, 4), HOST_SCREEN_BACK);   /* back here after it, then Escape */
    CHECK_EQ_INT(F.starts, 1);
    CHECK_EQ_INT(F.start_internet, 0);
}

static void test_foot_left_right(void)
{
    static const int keys[] = { DOWN, DOWN, RIGHT, LEFT, ENTER, ESCAPE };
    CHECK_EQ_INT(run(0, keys, 6), HOST_SCREEN_BACK);
    CHECK_EQ_INT(F.starts, 1);   /* Right to CANCEL, Left back to HOST RACE */
    CHECK_EQ_INT(F.typed_count, 0);
    static const int cancel[] = { DOWN, DOWN, RIGHT, ENTER };
    CHECK_EQ_INT(run(0, cancel, 4), HOST_SCREEN_BACK);   /* Right from HOST RACE: CANCEL */
    CHECK_EQ_INT(F.starts, 0);
    static const int down[] = { DOWN, DOWN, DOWN, ENTER };
    CHECK_EQ_INT(run(0, down, 4), HOST_SCREEN_BACK);   /* Down from HOST RACE: CANCEL too */
    CHECK_EQ_INT(F.starts, 0);
}

static void test_clicks(void)
{
    CHECK_EQ_INT(click_on(0, HOST_ITEM_START, 1), HOST_SCREEN_RACE);
    CHECK_EQ_INT(F.starts, 1);
    CHECK_EQ_INT(click_on(1, HOST_ITEM_CANCEL, 1), HOST_SCREEN_BACK);
    CHECK_EQ_INT(F.starts, 0);
}

static void test_escape_and_right_button_leave(void)
{
    static const int keys[] = { ESCAPE };
    CHECK_EQ_INT(run(1, keys, 1), HOST_SCREEN_BACK);
    CHECK_EQ_INT(F.drawn_internet, 1);
    CHECK_EQ_INT(F.drawn_focus, HOST_ITEM_TYPE);   /* it opens on the type */
    memset(&F, 0, sizeof F);
    F.right_click_pass = 6;
    CHECK_EQ_INT(host_screen_run(0, &OPS), HOST_SCREEN_BACK);
    CHECK_EQ_INT(F.starts, 0);
}

int main(void)
{
    test_rows_are_the_join_screens();
    test_step();
    test_type_flips_with_left_right_and_enter();
    test_port_opens_its_dialog_for_the_type();
    test_host_race_runs_and_opens();
    test_host_race_refused_stays();
    test_foot_left_right();
    test_clicks();
    test_escape_and_right_button_leave();
    return TEST_REPORT();
}

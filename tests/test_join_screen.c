/* The Join a race and Watch a race screen (game/frontend/join_screen.c): the rows under the tile, the keys and the pointer, and what each
 * item runs: the type switched, a field's dialog, SEARCH RACES and CONNECT, CANCEL and Escape. */
#include "game/frontend/join_screen.h"

#include "tests/test.h"

#include <string.h>

enum { ENTER = 0x0d, ESCAPE = 0x1b, UP = 0x4800, DOWN = 0x5000, LEFT = 0x4b00, RIGHT = 0x4d00 };

/* each key is held for one pass in four, let go for the others (a key held as the screen opens, or a dialog closes, does nothing) */
typedef struct Fake {
    const int *keys;
    int key_count, key_at, pass;
    int click_x, click_y, click_pass, right_click_pass;   /* a left click at (x, y) on that pass; a right click */
    int px, py;
    int typed[8], typed_count, edits[8], edit_count, searches, connects, connect_internet;
    int search_races, connect_races;
    int edit_turns_internet;   /* the dialog took a pasted invite line: the type is INTERNET after it */
    int drawn_internet;
    JoinItem drawn_focus;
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

static void draw(void *c, JoinItem focus, int internet) { (void)c; F.drawn_focus = focus, F.drawn_internet = internet; }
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
static int edit(void *c, JoinItem field, int internet)
{
    (void)c;
    F.edits[F.edit_count++ & 7] = field;
    return F.edit_turns_internet ? 1 : internet;
}
static int32_t search(void *c) { (void)c; F.searches++; return F.search_races; }
static int32_t connect(void *c, int internet) { (void)c; F.connects++, F.connect_internet = internet; return F.connect_races; }

static const JoinScreenOps OPS = { move_to, in_rect, key, buttons, draw, sound, idle, forget, type, edit, search, connect, NULL };

static int32_t run(int internet, const int *keys, int n)
{
    memset(&F, 0, sizeof F);
    F.keys = keys, F.key_count = n;
    return join_screen_run(internet, &OPS);
}

static void test_shown(void)
{
    CHECK(!join_screen_shown(JOIN_ITEM_KEY, 0));
    CHECK(join_screen_shown(JOIN_ITEM_KEY, 1));
    CHECK(join_screen_shown(JOIN_ITEM_SEARCH, 0));
    CHECK(!join_screen_shown(JOIN_ITEM_SEARCH, 1));
    CHECK(join_screen_shown(JOIN_ITEM_CONNECT, 0) && join_screen_shown(JOIN_ITEM_CONNECT, 1));   /* LAN too joins by address */
}

static void test_step(void)
{
    /* LAN: type, IP, port, search, connect, cancel, round */
    CHECK_EQ_INT(join_screen_step(JOIN_ITEM_PORT, 0, 1), JOIN_ITEM_SEARCH);
    CHECK_EQ_INT(join_screen_step(JOIN_ITEM_SEARCH, 0, 1), JOIN_ITEM_CONNECT);
    CHECK_EQ_INT(join_screen_step(JOIN_ITEM_CANCEL, 0, 1), JOIN_ITEM_TYPE);
    CHECK_EQ_INT(join_screen_step(JOIN_ITEM_TYPE, 0, 0), JOIN_ITEM_CANCEL);
    /* INTERNET: the key between the port and connect, no search */
    CHECK_EQ_INT(join_screen_step(JOIN_ITEM_PORT, 1, 1), JOIN_ITEM_KEY);
    CHECK_EQ_INT(join_screen_step(JOIN_ITEM_KEY, 1, 1), JOIN_ITEM_CONNECT);
    CHECK_EQ_INT(join_screen_step(JOIN_ITEM_CONNECT, 1, 0), JOIN_ITEM_KEY);
}

static void test_layout(void)
{
    /* fixed step; SEARCH RACES on the row after KEY's; CONNECT in the foot at the left, CANCEL's size, as DONE stands; nothing else reaches the
     * message column (x 345 on) or the foot */
    CHECK_EQ_INT(join_screen_rect(JOIN_ITEM_PORT).y - join_screen_rect(JOIN_ITEM_IP).y, JOIN_ROW_STEP);
    CHECK_EQ_INT(join_screen_rect(JOIN_ITEM_SEARCH).y, join_screen_rect(JOIN_ITEM_KEY).y + JOIN_ROW_STEP);
    const JoinRect c = join_screen_rect(JOIN_ITEM_CONNECT), x = join_screen_rect(JOIN_ITEM_CANCEL);
    CHECK_EQ_INT(c.x, 0);
    CHECK(c.y == x.y && c.w == x.w && c.h == x.h);
    CHECK_EQ_INT(x.x + x.w, 640);   /* CANCEL at the right edge: the two mirror each other */
    for (JoinItem i = JOIN_ITEM_TYPE; i < JOIN_ITEM_CONNECT; i++) {
        const JoinRect r = join_screen_rect(i);
        CHECK(r.x + r.w <= 345);
        CHECK(r.y + r.h <= c.y);   /* above the foot */
    }
}

/* the foot: Left and Right walk CONNECT and CANCEL; SEARCH RACES has nothing beside it */
static void test_foot_left_right(void)
{
    static const int keys[] = { UP, LEFT, ENTER };   /* CANCEL, then CONNECT */
    memset(&F, 0, sizeof F);
    F.keys = keys, F.key_count = 3, F.connect_races = 1;
    CHECK_EQ_INT(join_screen_run(0, &OPS), JOIN_SCREEN_RACE);
    CHECK_EQ_INT(F.connects, 1);
    static const int back[] = { UP, UP, RIGHT, ENTER };   /* CONNECT, then CANCEL */
    CHECK_EQ_INT(run(1, back, 4), JOIN_SCREEN_BACK);
    CHECK_EQ_INT(F.connects, 0);
    static const int search[] = { DOWN, DOWN, DOWN, RIGHT, LEFT, ENTER, ESCAPE };   /* on SEARCH RACES: it stays */
    run(0, search, 7);
    CHECK_EQ_INT(F.searches, 1);
    CHECK_EQ_INT(F.connects, 0);
}

static void test_escape_leaves(void)
{
    static const int keys[] = { ESCAPE };
    CHECK_EQ_INT(run(0, keys, 1), JOIN_SCREEN_BACK);
    CHECK_EQ_INT(F.searches + F.connects + F.edit_count, 0);   /* nothing searched on the way in or out */
}

static void test_type_switch(void)
{
    static const int keys[] = { RIGHT, ENTER, LEFT, ESCAPE };
    CHECK_EQ_INT(run(0, keys, 4), JOIN_SCREEN_BACK);
    CHECK_EQ_INT(F.typed_count, 3);
    CHECK_EQ_INT(F.typed[0], 1);
    CHECK_EQ_INT(F.typed[1], 0);
    CHECK_EQ_INT(F.typed[2], 1);
    CHECK_EQ_INT(F.drawn_internet, 1);
}

static void test_fields_open_dialogs(void)
{
    static const int keys[] = { RIGHT, DOWN, ENTER, DOWN, ENTER, DOWN, ENTER, ESCAPE };
    run(0, keys, 8);
    CHECK_EQ_INT(F.edit_count, 3);
    CHECK_EQ_INT(F.edits[0], JOIN_ITEM_IP);
    CHECK_EQ_INT(F.edits[1], JOIN_ITEM_PORT);
    CHECK_EQ_INT(F.edits[2], JOIN_ITEM_KEY);
}

static void test_lan_search_and_connect(void)
{
    static const int keys[] = { DOWN, DOWN, DOWN, ENTER, DOWN, ENTER, UP, ENTER, ESCAPE };
    run(0, keys, 9);
    CHECK_EQ_INT(F.searches, 2);
    CHECK_EQ_INT(F.connects, 1);
    CHECK_EQ_INT(F.connect_internet, 0);
}

static void test_internet_connect_races(void)
{
    static const int keys[] = { UP, UP, ENTER };   /* round the bottom: cancel, then connect */
    memset(&F, 0, sizeof F);
    F.keys = keys, F.key_count = 3, F.connect_races = 1;
    CHECK_EQ_INT(join_screen_run(1, &OPS), JOIN_SCREEN_RACE);
    CHECK_EQ_INT(F.connects, 1);
    CHECK_EQ_INT(F.connect_internet, 1);
}

static void test_search_races(void)
{
    static const int keys[] = { DOWN, DOWN, DOWN, ENTER };
    memset(&F, 0, sizeof F);
    F.keys = keys, F.key_count = 4, F.search_races = 1;
    CHECK_EQ_INT(join_screen_run(0, &OPS), JOIN_SCREEN_RACE);
}

static void test_cancel_and_right_button(void)
{
    static const int keys[] = { UP, ENTER };
    CHECK_EQ_INT(run(1, keys, 2), JOIN_SCREEN_BACK);
    CHECK_EQ_INT(F.connects, 0);
    memset(&F, 0, sizeof F);
    F.right_click_pass = 5;
    CHECK_EQ_INT(join_screen_run(0, &OPS), JOIN_SCREEN_BACK);
}

static void test_click_field(void)
{
    memset(&F, 0, sizeof F);
    const JoinRect r = join_screen_rect(JOIN_ITEM_PORT);
    F.click_x = r.x + 5, F.click_y = r.y + 5, F.click_pass = 6, F.right_click_pass = 20;
    join_screen_run(0, &OPS);
    CHECK_EQ_INT(F.edit_count, 1);
    CHECK_EQ_INT(F.edits[0], JOIN_ITEM_PORT);
}

/* a pasted IP:PORT#KEY in a LAN field: the type is INTERNET after the dialog, KEY shown, CONNECT runs on INTERNET */
static void test_paste_turns_internet(void)
{
    static const int keys[] = { DOWN, ENTER, DOWN, DOWN, DOWN, ENTER };   /* HOST IP's dialog; then PORT, KEY, CONNECT */
    memset(&F, 0, sizeof F);
    F.keys = keys, F.key_count = 6, F.edit_turns_internet = 1, F.connect_races = 1;
    CHECK_EQ_INT(join_screen_run(0, &OPS), JOIN_SCREEN_RACE);
    CHECK_EQ_INT(F.edit_count, 1);
    CHECK_EQ_INT(F.connects, 1);
    CHECK_EQ_INT(F.connect_internet, 1);
    CHECK_EQ_INT(F.searches, 0);
}

int main(void)
{
    test_paste_turns_internet();
    test_shown();
    test_step();
    test_layout();
    test_foot_left_right();
    test_escape_leaves();
    test_type_switch();
    test_fields_open_dialogs();
    test_lan_search_and_connect();
    test_internet_connect_races();
    test_search_races();
    test_cancel_and_right_button();
    test_click_field();
    return TEST_REPORT();
}

/* The join box (game/frontend/net_host.c) with a race of another network protocol number: listed, said to be another version under the
 * tile, and not joined by Enter. A race with this number, or with none (the releases before it), is joined as before. */
#include "game/frontend/net_host.h"
#include "game/net/net_protocol.h"

#include "tests/test.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { ENTER = 0xd, ESCAPE = 0x1b, LEFT = 0x4b00 };

static uint8_t list[RACE_NET_GAME_SIZE];
static RaceNetGames found = { .list = list, .count = 1 };
static int asked_keys, entered, other_shown, racers_shown;
static int address_calls, address_lines, address_lit, address_saves;   /* the address line drawn, lit, and the dialog asked */
static int use_address, pointer_on_line;
static int32_t moved_x, moved_y;   /* the pointer's last spot the box set */
static const int32_t *script;   /* keys the test gives instead of the Enter above, then Escape */
static int script_len;
static const uint8_t shape_bytes[4];

static int32_t new_picture(void *c, int32_t w, int32_t h, int32_t f) { (void)c, (void)w, (void)h, (void)f; return 1; }
static void one_int(void *c, int32_t a) { (void)c, (void)a; }
static int32_t same_int(void *c, int32_t a) { (void)c; return a; }
static void three_int(void *c, int32_t a, int32_t b, int32_t d) { (void)c, (void)a, (void)b, (void)d; }
static void four_int(void *c, int32_t a, int32_t b, int32_t d, int32_t e) { (void)c, (void)a, (void)b, (void)d, (void)e; }
static RaceNetGames *games(void *c, int32_t t) { (void)c, (void)t; return &found; }
static int32_t ticks(void *c) { (void)c; return 20; }
static int32_t outside(void *c, int32_t a, int32_t b, int32_t d, int32_t e) { (void)c, (void)a, (void)b, (void)d, (void)e; return 0; }
static const uint8_t *shape(void *c, int32_t bank, const char *tag) { (void)c, (void)bank, (void)tag; return shape_bytes; }
static void blit(void *c, const uint8_t *s) { (void)c, (void)s; }
static int32_t width(void *c, const char *t) { (void)c, (void)t; return 10; }
static void fit(void *c, const char *t, int32_t x, int32_t y, int32_t w) { (void)c, (void)t, (void)x, (void)y, (void)w; }
static void players_draw(void *c, const uint8_t *a) { (void)c, (void)a; }
static void none(void *c) { (void)c; }
static int32_t yes(void *c) { (void)c; return 1; }
static int32_t no(void *c) { (void)c; return 0; }
static void status(void *c, int n) { (void)c, (void)n; }
static void fetch(void *c, const uint8_t *a) { (void)c, (void)a; }
static void info(void *c, NetBoxInfo what)
{
    (void)c;
    if (what == NET_BOX_OTHER_VERSION) other_shown++;
    if (what == NET_BOX_RACERS) racers_shown++;
}
static uint32_t now(void *c) { (void)c; return 0; }
static int32_t on_line(void *c, int32_t x0, int32_t x1, int32_t y0, int32_t y1)
{
    (void)c;
    return pointer_on_line && x0 == 356 && x1 == 560 && y0 == 114 && y1 == 136;   /* above the games list, right of the tile */
}
static void moved(void *c, int32_t x, int32_t y) { (void)c; moved_x = x, moved_y = y; }
static void address_line(void *c, int lit) { (void)c; address_lines++; address_lit += lit; }
static int address(void *c) { (void)c; address_calls++; return address_saves; }

/* nothing, Enter, nothing, then Escape: a box that took Enter is gone before the Escape */
static int32_t key(void *c)
{
    (void)c;
    const int n = asked_keys++;
    CHECK(n < 100);
    if (script != NULL) return n < script_len ? script[n] : ESCAPE;
    if (n == 2) return entered = 1, ENTER;
    return n >= 5 || n >= 100 ? ESCAPE : 0;
}

static int32_t run(int number, int ours, NetPick *pick)
{
    memset(list, 0, sizeof list);
    strcpy((char *)list, "EDGAR");
    if (number != 0) net_protocol_put(list + NET_PROTOCOL_IN_GAME, number);
    asked_keys = entered = other_shown = racers_shown = 0;
    address_calls = address_lines = address_lit = 0;
    const NetHostOps ops = {
        .picture_new = new_picture, .select = one_int, .picture_shape = same_int, .save = three_int, .games = games,
        .clip = four_int, .pointer_move_to = moved, .ticks = ticks, .pointer_in_rect = pointer_on_line ? on_line : outside, .sound = one_int,
        .deadline_set = one_int, .shape = shape, .blit_own = blit, .text_select = one_int, .text_width = width, .text_fit = fit,
        .blit_masked = blit, .restore = three_int, .players_draw = players_draw, .select_default = none, .lock = none,
        .unlock = none, .flip = none, .pointer_show = none, .deadline_passed = yes, .pointer_buttons = no,
        .pointer_activate_if_moved = none, .music = none, .key = key, .pointer_click = none, .pointer_off = none,
        .picture_free = one_int, .cover_new = none, .status = status, .players_fetch = fetch, .info = info, .now = now, .forget = none,
        .address_line = use_address ? address_line : NULL, .address = use_address ? address : NULL };
    NetHostState st = { .name = "R", .join_only = 1, .pick = pick, .protocol = (int16_t)ours };
    return net_host_join(&st, &ops);
}

/* the address line under the tile: drawn each pass, taken by the key A or by Left and Enter, and never a way to host */
static void test_address(void)
{
    NetPick pick;
    static const int32_t by_key[] = { 0, 'a', 0, ESCAPE };
    static const int32_t by_left[] = { 0, LEFT, 0, ENTER, 0, ESCAPE };
    static const int32_t capital[] = { 0, 'A', 0, ESCAPE };
    use_address = 1;
    script = by_key, script_len = 4;
    CHECK_EQ_INT(run(0, 1, &pick), 0);
    CHECK_EQ_INT(address_calls, 1);
    CHECK(address_lines > 0 && address_lit == 0);
    script = capital, script_len = 4;
    CHECK_EQ_INT(run(0, 1, &pick), 0);
    CHECK_EQ_INT(address_calls, 1);
    script = by_left, script_len = 6;
    address_saves = 1;
    CHECK_EQ_INT(run(0, 1, &pick), 0);   /* Enter on the line asks for the address, it does not host or join */
    CHECK_EQ_INT(address_calls, 1);
    CHECK(address_lit > 0);
    address_saves = 0;
    pointer_on_line = 1;   /* the pointer over the line above the list lights it and the pointer rests on it */
    script = by_key, script_len = 4;
    address_lit = 0;
    CHECK_EQ_INT(run(0, 1, &pick), 0);
    CHECK(address_lit > 0);
    pointer_on_line = 0;
    script = NULL;
    static const int32_t just_left[] = { 0, LEFT, 0, ESCAPE };
    script = just_left, script_len = 4;
    CHECK_EQ_INT(run(0, 1, &pick), 0);
    CHECK(moved_x >= 356 && moved_x < 560 && moved_y >= 114 && moved_y < 136);
    use_address = 0;
    script = by_key, script_len = 4;   /* with no line (the box of another screen) the key and Left do nothing */
    CHECK_EQ_INT(run(0, 1, &pick), 0);
    CHECK_EQ_INT(address_calls, 0);
    script = by_left, script_len = 6;
    CHECK_EQ_INT(run(0, 1, &pick), 1);   /* Left stays on the race: Enter joins it */
    CHECK_EQ_INT(address_calls, 0);
    script = NULL;
}

int main(void)
{
    NetPick pick;
    CHECK_EQ_INT(run(0, 1, &pick), 1);   /* no number: a release before it */
    CHECK(entered != 0 && racers_shown > 0 && other_shown == 0);
    CHECK(strcmp(pick.name, "EDGAR") == 0);
    CHECK_EQ_INT(run(2, 2, &pick), 1);
    CHECK_EQ_INT(other_shown, 0);
    CHECK_EQ_INT(run(2, 1, &pick), 0);   /* a newer race */
    CHECK(entered != 0 && other_shown > 0 && racers_shown == 0);
    CHECK_EQ_INT(run(0, 2, &pick), 0);   /* an older one */
    CHECK(other_shown > 0);
    test_address();
    return TEST_REPORT();
}

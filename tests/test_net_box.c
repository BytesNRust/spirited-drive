/* The CD's games box as the Multiplayer screen uses it (net_host.c with join_only): no New, a race picked is given back and not joined,
 * who is in it shown at once, and with nothing found what to check after 10 s. Its Cancel is the screen's CANCEL, and Up / Down walk the
 * address line, the races and CANCEL round. */
#include "game/frontend/net_host.h"
#include "game/net/net_protocol.h"

#include "tests/test.h"

#include <stdio.h>
#include <string.h>

enum { ENTER = 0x0d, ESCAPE = 0x1b, UP = 0x4800, DOWN = 0x5000, LEFT = 0x4b00 };

/* each key is given on every 40th pass (or every `every`th), between passes with none */
typedef struct Fake {
    const int *keys;
    int key_count, key_at, pass, every;
    uint32_t clock;
    int games_after;          /* the clock at which the races appear */
    RaceNetGames games;
    uint8_t list[RACE_NET_GAMES_BYTES];
    int fetched, hosted, connected, covered, searching, none;
    char fetched_name[32], rows[8][64];
    NetBoxInfo info;
    int checked_at;           /* the clock when the check list first showed */
    int32_t x, y;             /* the pointer */
    int pointed_at;           /* the clock at which the player moves it onto Cancel (0 never) */
    int queued;               /* a press made before the box was up, kept until forgotten */
    uint32_t down_from, down_to;   /* the button held in [from, to) */
    int32_t point_x, point_y;      /* where pointed_at puts it (the screen's CANCEL when 0) */
    int cancel_draws, cancel_lit;  /* the screen's CANCEL drawn, and lit at the last draw */
    int box_cancel_lit;            /* the box's own Cancel drawn lit */
    int with_address, address_asked, address_lit;
    int with_internet, internet_asked, internet_lit;
    int address_saves, internet_saves;   /* what the dialogs answer: 1 a host taken */
    int saved_host;                      /* the first address byte of the race at the saved host (0: no such op) */
    int more_after;                      /* the clock at which a second race, SAVED, shows up (0 never) */
} Fake;

static Fake F;

static void add_game(const char *name)
{
    uint8_t *const e = F.list + F.games.count * RACE_NET_GAME_SIZE;
    snprintf((char *)e, 32, "%s", name);
    e[RACE_NET_GAME_ADDRESS] = (uint8_t)(F.games.count + 1);
    net_protocol_put(e + NET_PROTOCOL_IN_GAME, NET_PROTOCOL);   /* a game of this build's protocol: an untagged entry counts as 1 */
    F.games.count++;
}

static int32_t picture_new(void *c, int32_t w, int32_t h, int32_t f) { (void)c, (void)w, (void)h, (void)f; return 100; }
static void one(void *c, int32_t a) { (void)c, (void)a; }
static int32_t picture_shape(void *c, int32_t p) { (void)c; return p; }
static void save(void *c, int32_t s, int32_t x, int32_t y) { (void)c, (void)s, (void)x, (void)y; }
static RaceNetGames *games(void *c, int32_t t) { (void)c, (void)t; return &F.games; }
static void clip(void *c, int32_t a, int32_t b, int32_t d, int32_t e) { (void)c, (void)a, (void)b, (void)d, (void)e; }
static void xy(void *c, int32_t x, int32_t y) { (void)c; F.x = x, F.y = y; }
static int32_t ticks(void *c) { (void)c; static uint32_t seen; const uint32_t d = F.clock - seen; seen = F.clock; return (int32_t)d; }
static int32_t in_rect(void *c, int32_t a, int32_t b, int32_t d, int32_t e) { (void)c; return F.x >= a && F.x < b && F.y >= d && F.y < e; }
static const uint8_t *shape(void *c, int32_t bank, const char *tag)
{
    (void)c, (void)bank;
    if (strcmp(tag, "Cacl") == 0) F.box_cancel_lit++;
    return F.list;
}
static void blit(void *c, const uint8_t *s) { (void)c, (void)s; }
static int32_t width(void *c, const char *text) { (void)c; return (int32_t)strlen(text) * 10; }
static void fit(void *c, const char *text, int32_t x, int32_t y, int32_t w)
{
    (void)c, (void)x, (void)w;
    const int row = (y - 0xb3) / 0x15;
    if (row >= 0 && row < 8) snprintf(F.rows[row], sizeof F.rows[row], "%s", text);
}
static void players_draw(void *c, const uint8_t *a) { (void)c, (void)a; CHECK(0 && "the original's players are not used here"); }
static void none_(void *c) { (void)c; }
static int32_t passed(void *c) { (void)c; return 1; }
static int32_t buttons(void *c) { (void)c; return F.queued || (F.clock >= F.down_from && F.clock < F.down_to) ? 1 : 0; }
static void forget(void *c) { (void)c; F.queued = 0; }
static void music(void *c)
{
    (void)c;
    F.clock += 2;
    F.pass++;
    if (F.pointed_at != 0 && F.clock == (uint32_t)F.pointed_at)   /* on the screen's CANCEL, not where the box put it */
        F.x = F.point_x != 0 ? F.point_x : 600, F.y = F.point_y != 0 ? F.point_y : 470;
}
static int32_t key(void *c)
{
    (void)c;
    if (F.key_at >= F.key_count && F.pass > 20000) return ESCAPE;   /* the keys all given and the box still up: a test that fails ends */
    if (F.pass == 0 || F.pass % (F.every != 0 ? F.every : 40) != 0 || F.key_at >= F.key_count) return 0;
    F.pass++;
    return F.keys[F.key_at++];
}
static int32_t host(void *c, const char *n) { (void)c, (void)n; F.hosted++; return 1; }
static int32_t connect_to(void *c, const uint8_t *a) { (void)c, (void)a; F.connected++; return 1; }
static void cover_new(void *c) { (void)c; F.covered++; }
static void cancel(void *c, int lit) { (void)c; F.cancel_draws++, F.cancel_lit = lit; }
static void address_line(void *c, int lit) { (void)c; F.address_lit = lit; }
static int address(void *c) { (void)c; F.address_asked++; return F.address_saves; }
static void internet_line(void *c, int lit) { (void)c; F.internet_lit = lit; }
static int internet(void *c) { (void)c; F.internet_asked++; return F.internet_saves; }
static int saved_host(void *c, const uint8_t *a) { (void)c; return a[0] == F.saved_host; }
static void status(void *c, int none) { (void)c; if (none) F.none++; else F.searching++; }
static void players_fetch(void *c, const uint8_t *a)
{
    (void)c;
    F.fetched++;
    snprintf(F.fetched_name, sizeof F.fetched_name, "%u", a[0]);
}
static void info_draw(void *c, NetBoxInfo info)
{
    (void)c;
    F.info = info;
    if (info == NET_BOX_CHECK && F.checked_at == 0) F.checked_at = (int)F.clock;
}
static uint32_t now(void *c)
{
    (void)c;
    if (F.games_after != 0 && F.clock >= (uint32_t)F.games_after && F.games.count == 0) add_game("EDGAR");
    if (F.more_after != 0 && F.clock >= (uint32_t)F.more_after && F.games.count == 1) add_game("SAVED");
    return F.clock;
}

static int32_t run(const int *keys, int count, NetPick *pick, int join_only)
{
    NetHostOps ops = { picture_new, one, picture_shape, save, games, clip, xy, ticks, in_rect, one, one, shape, blit, one, width, fit,
                       blit, (void (*)(void *, int32_t, int32_t, int32_t))save, players_draw, none_, none_, none_, none_, none_, passed,
                       buttons, none_, music, key, none_, none_, one, host, connect_to, cover_new, status, players_fetch, info_draw,
                       now, forget, NULL, NULL, cancel, NULL, NULL, NULL, NULL };
    if (F.with_address) ops.address_line = address_line, ops.address = address;
    if (F.with_internet) ops.internet_line = internet_line, ops.internet = internet;
    if (F.saved_host != 0) ops.saved_host = saved_host;
    NetHostState st = { .name = "R", .pointer_active = 1, .join_only = (int16_t)join_only, .pick = pick, .protocol = NET_PROTOCOL };
    F.keys = keys, F.key_count = count;
    return net_host_join(&st, &ops);
}

static void reset(void)
{
    memset(&F, 0, sizeof F);
    F.games.list = F.list;
}

static void test_a_pick_is_given_back(void)
{
    reset();
    add_game("EDGAR"), add_game("MARTA");
    static const int KEYS[] = { DOWN, ENTER };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 2, &pick, 1), 1);
    CHECK(strcmp(pick.name, "MARTA") == 0);
    CHECK_EQ_INT(pick.address[0], 2);
    CHECK_EQ_INT(F.connected, 0);
    CHECK_EQ_INT(F.hosted, 0);
    CHECK(F.covered > 0);
}

static void test_who_is_in_the_picked_one_at_once(void)
{
    reset();
    add_game("EDGAR"), add_game("MARTA");
    static const int KEYS[] = { DOWN, ESCAPE };
    NetPick pick;
    CHECK_EQ_INT(run(KEYS, 2, &pick, 1), 0);
    CHECK_EQ_INT(F.fetched, 2);   /* the first as the box opened, the second as soon as Down picked it */
    CHECK(strcmp(F.fetched_name, "2") == 0);
    CHECK_EQ_INT(F.info, NET_BOX_RACERS);
    CHECK(F.clock < 200);          /* well before the box asks for the games again */
}

static void test_nothing_found(void)
{
    reset();
    static int keys[40];   /* Up does nothing on Cancel: time goes by */
    for (int i = 0; i < 39; i++) keys[i] = UP;
    keys[39] = ESCAPE;
    NetPick pick;
    CHECK_EQ_INT(run(keys, 40, &pick, 1), 0);
    CHECK(F.searching > 0);
    CHECK(F.none > 0);
    CHECK_EQ_INT(F.info, NET_BOX_CHECK);
    CHECK(F.checked_at >= 1000);
}

/* a race that shows up while the box waits is the one picked: Enter joins it */
static void test_a_race_that_appears(void)
{
    reset();
    F.games_after = 100;
    F.every = 300;   /* 600 ticks with no key: the box has asked again */
    static const int KEYS[] = { ENTER };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 1, &pick, 1), 1);
    CHECK(strcmp(pick.name, "EDGAR") == 0);
}

/* with the pointer moved onto CANCEL, a race that shows up does not take it: a click or Enter meant for Cancel stays one */
static void test_a_race_does_not_take_the_pointer_away(void)
{
    reset();
    F.games_after = 100;
    F.pointed_at = 50;
    F.every = 300;
    static const int KEYS[] = { ENTER };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 1, &pick, 1), 0);
    CHECK_EQ_INT(F.x, 600);
}

static void test_a_long_name_is_cut(void)
{
    reset();
    add_game("A VERY LONG PLAYER NAME");
    static const int KEYS[] = { ESCAPE };
    NetPick pick;
    run(KEYS, 1, &pick, 1);
    CHECK(strcmp(F.rows[0], "a very long...") == 0);   /* 145 pixels at the fake's 10 a letter */
}

/* the click that opened the box, or a second one made while it was opening, picks nothing in it */
static void test_a_press_from_before_picks_nothing(void)
{
    reset();
    add_game("EDGAR");
    F.queued = 1;
    static const int KEYS[] = { ESCAPE };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 1, &pick, 1), 0);
}

/* a button held while the box opens never becomes a click, however long it is held */
static void test_a_held_button_picks_nothing(void)
{
    reset();
    add_game("EDGAR");
    F.down_to = 400;
    F.every = 300;
    static const int KEYS[] = { ESCAPE };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 1, &pick, 1), 0);
}

/* a click made on the open box picks */
static void test_a_click_on_the_open_box_picks(void)
{
    reset();
    add_game("EDGAR");
    F.down_from = 300, F.down_to = 320;
    F.every = 600;
    static const int KEYS[] = { ESCAPE };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 1, &pick, 1), 1);
    CHECK(strcmp(pick.name, "EDGAR") == 0);
}

/* the screen's CANCEL at the bottom right is the box's: the box's own is covered, never lit, and the keys and the pointer take the
 * screen's */
static void test_cancel_is_the_screens(void)
{
    reset();
    static const int KEYS[] = { ESCAPE };
    NetPick pick;
    CHECK_EQ_INT(run(KEYS, 1, &pick, 1), 0);   /* none listed: it opens on CANCEL */
    CHECK(F.cancel_draws > 0);
    CHECK_EQ_INT(F.cancel_lit, 0);             /* the box closed: drawn out again */
    CHECK_EQ_INT(F.box_cancel_lit, 0);
    CHECK_EQ_INT(F.x, 560);                     /* the pointer on the screen's CANCEL */
    CHECK_EQ_INT(F.y, 448);
}

static void test_cancel_lit_while_on_it(void)
{
    reset();
    add_game("EDGAR");
    F.every = 300;
    static const int KEYS[] = { 0x4d00, ESCAPE };   /* Right: to CANCEL */
    NetPick pick;
    run(KEYS, 2, &pick, 1);
    CHECK_EQ_INT(F.box_cancel_lit, 0);
    CHECK_EQ_INT(F.x, 560);
    CHECK_EQ_INT(F.y, 448);
}

/* Down from CANCEL goes to the first race, Up to the last */
static void test_down_from_cancel_reaches_a_race(void)
{
    reset();
    add_game("EDGAR"), add_game("MARTA");
    static const int KEYS[] = { 0x4d00, DOWN, ENTER };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 3, &pick, 1), 1);
    CHECK(strcmp(pick.name, "EDGAR") == 0);
}

static void test_up_from_cancel_reaches_the_last_race(void)
{
    reset();
    for (int i = 0; i < 10; i++) {
        char name[8];
        snprintf(name, sizeof name, "R%d", i);
        add_game(name);
    }
    static const int KEYS[] = { 0x4d00, UP, ENTER };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 3, &pick, 1), 1);
    CHECK(strcmp(pick.name, "R9") == 0);     /* the list scrolled to it */
}

/* a race that appears while the player is on CANCEL is reached with Down */
static void test_a_race_that_appears_is_reached_with_the_keys(void)
{
    reset();
    F.games_after = 700;
    F.every = 300;
    static const int KEYS[] = { UP, DOWN, ENTER };   /* Up first: the player moved, so the race does not take the selection */
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 3, &pick, 1), 1);
    CHECK(strcmp(pick.name, "EDGAR") == 0);
}

/* Down past the last race, or Up past the first, goes to CANCEL */
static void test_down_past_the_last_race_reaches_cancel(void)
{
    reset();
    add_game("EDGAR"), add_game("MARTA");
    static const int KEYS[] = { DOWN, DOWN, ENTER };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 3, &pick, 1), 0);
    CHECK_EQ_INT(F.x, 560);
}

static void test_down_through_a_long_list(void)
{
    reset();
    for (int i = 0; i < 10; i++) {
        char name[8];
        snprintf(name, sizeof name, "R%d", i);
        add_game(name);
    }
    static int keys[10];
    for (int i = 0; i < 9; i++) keys[i] = DOWN;
    keys[9] = ENTER;
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(keys, 10, &pick, 1), 1);
    CHECK(strcmp(pick.name, "R9") == 0);
}

static void test_up_from_the_first_race_reaches_cancel(void)
{
    reset();
    add_game("EDGAR");
    static const int KEYS[] = { UP, ENTER };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 2, &pick, 1), 0);
}

/* with the address line: it is between CANCEL and the races */
static void test_the_address_line_is_on_the_way(void)
{
    reset();
    F.with_address = 1;
    static const int KEYS[] = { DOWN, ENTER, ESCAPE };   /* none listed: CANCEL, then Down to the line */
    NetPick pick;
    CHECK_EQ_INT(run(KEYS, 3, &pick, 1), 0);
    CHECK_EQ_INT(F.address_asked, 1);

    reset();
    F.with_address = 1;
    add_game("EDGAR");
    static const int UP_KEYS[] = { UP, ENTER, ESCAPE };   /* from the first race Up to the line */
    CHECK_EQ_INT(run(UP_KEYS, 3, &pick, 1), 0);
    CHECK_EQ_INT(F.address_asked, 1);

    reset();
    F.with_address = 1;
    add_game("EDGAR");
    static const int ROUND[] = { UP, DOWN, ENTER };   /* and Down from it to the first race */
    NetPick got = { { 0 }, "" };
    CHECK_EQ_INT(run(ROUND, 3, &got, 1), 1);
    CHECK(strcmp(got.name, "EDGAR") == 0);
}

/* with the internet line too: it is under the address line, between it and the races */
static void test_the_internet_line_is_under_the_address_line(void)
{
    reset();
    F.with_address = F.with_internet = 1;
    static const int KEYS[] = { DOWN, DOWN, ENTER, ESCAPE };   /* none listed: CANCEL, the address line, then the internet line */
    NetPick pick;
    CHECK_EQ_INT(run(KEYS, 4, &pick, 1), 0);
    CHECK_EQ_INT(F.internet_asked, 1);
    CHECK_EQ_INT(F.address_asked, 0);

    reset();
    F.with_address = F.with_internet = 1;
    add_game("EDGAR");
    static const int UP_KEYS[] = { UP, ENTER, UP, ENTER, ESCAPE };   /* from the first race Up to it, then Up to the address line */
    CHECK_EQ_INT(run(UP_KEYS, 5, &pick, 1), 0);
    CHECK_EQ_INT(F.internet_asked, 1);
    CHECK_EQ_INT(F.address_asked, 1);

    reset();
    F.with_address = F.with_internet = 1;
    add_game("EDGAR");
    static const int ROUND[] = { UP, DOWN, ENTER };   /* and Down from it to the first race */
    NetPick got = { { 0 }, "" };
    CHECK_EQ_INT(run(ROUND, 3, &got, 1), 1);
    CHECK(strcmp(got.name, "EDGAR") == 0);
}

/* the internet line is drawn lit while it is the picked item, and with no address line it is not there */
static void test_the_internet_line_lit_and_only_with_the_address_line(void)
{
    reset();
    F.with_address = F.with_internet = 1;
    static const int KEYS[] = { DOWN, DOWN, ESCAPE };
    NetPick pick;
    CHECK_EQ_INT(run(KEYS, 3, &pick, 1), 0);
    CHECK_EQ_INT(F.internet_lit, 1);

    reset();
    F.with_internet = 1;
    static const int ALONE[] = { DOWN, DOWN, ENTER, ESCAPE };
    CHECK_EQ_INT(run(ALONE, 4, &pick, 1), 0);
    CHECK_EQ_INT(F.internet_asked, 0);
}

/* a click on the internet line opens its dialog */
static void test_a_click_on_the_internet_line(void)
{
    reset();
    F.with_address = F.with_internet = 1;
    F.pointed_at = 250, F.point_x = 400, F.point_y = 147;
    F.down_from = 300, F.down_to = 320;
    F.every = 600;
    static const int KEYS[] = { ESCAPE };
    NetPick pick;
    CHECK_EQ_INT(run(KEYS, 1, &pick, 1), 0);
    CHECK_EQ_INT(F.internet_asked, 1);
    CHECK_EQ_INT(F.address_asked, 0);
}

/* a host taken in the address dialog: when its race shows up, the cursor goes to it, and Enter joins it */
static void test_the_saved_hosts_race_is_picked(void)
{
    reset();
    F.with_address = 1, F.address_saves = 1, F.saved_host = 1;
    F.games_after = 1300;   /* after the dialog (the second key, at 1200) */
    F.every = 300;
    static const int KEYS[] = { DOWN, ENTER, ENTER, ESCAPE };   /* CANCEL, Down to the line, the dialog; Enter on what the cursor is on */
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 4, &pick, 1), 1);
    CHECK(strcmp(pick.name, "EDGAR") == 0);
    CHECK_EQ_INT(F.address_asked, 1);
}

/* a LAN race already listed is not the one: the cursor waits for the saved host's */
static void test_the_saved_host_not_another_race(void)
{
    reset();
    F.with_address = 1, F.address_saves = 1, F.saved_host = 2;
    add_game("LAN");
    F.more_after = 1300;
    F.every = 300;
    static const int KEYS[] = { UP, ENTER, ENTER, ESCAPE };   /* from the race Up to the line, the dialog */
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 4, &pick, 1), 1);
    CHECK(strcmp(pick.name, "SAVED") == 0);
}

/* the internet dialog's host the same */
static void test_the_internet_hosts_race_is_picked(void)
{
    reset();
    F.with_address = F.with_internet = 1, F.internet_saves = 1, F.saved_host = 1;
    F.games_after = 1900;   /* after the dialog (the third key, at 1800) */
    F.every = 300;
    static const int KEYS[] = { DOWN, DOWN, ENTER, ENTER, ESCAPE };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 5, &pick, 1), 1);
    CHECK(strcmp(pick.name, "EDGAR") == 0);
    CHECK_EQ_INT(F.internet_asked, 1);
}

/* a player who moved after the dialog keeps the cursor: back on the line, Enter opens the dialog again */
static void test_a_move_after_the_dialog_keeps_the_cursor(void)
{
    reset();
    F.with_address = F.with_internet = 1, F.address_saves = 1, F.saved_host = 1;
    F.games_after = 2500;   /* after Down and Up */
    F.every = 300;
    static const int KEYS[] = { DOWN, ENTER, DOWN, UP, ENTER, ESCAPE };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 6, &pick, 1), 0);
    CHECK_EQ_INT(F.address_asked, 2);
}

/* a dialog left with nothing taken: no race is waited for */
static void test_nothing_taken_waits_for_nothing(void)
{
    reset();
    F.with_address = 1, F.saved_host = 1;
    F.games_after = 1300;
    F.every = 300;
    static const int KEYS[] = { DOWN, ENTER, ENTER, ESCAPE };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 4, &pick, 1), 0);
    CHECK_EQ_INT(F.address_asked, 2);
}

/* a click on the screen's CANCEL leaves */
static void test_a_click_on_the_screens_cancel_leaves(void)
{
    reset();
    add_game("EDGAR");
    F.pointed_at = 250;
    F.down_from = 300, F.down_to = 320;
    F.every = 600;
    static const int KEYS[] = { ENTER };
    NetPick pick = { { 0 }, "" };
    CHECK_EQ_INT(run(KEYS, 1, &pick, 1), 0);
}

int main(void)
{
    test_a_press_from_before_picks_nothing();
    test_a_held_button_picks_nothing();
    test_a_click_on_the_open_box_picks();
    test_a_pick_is_given_back();
    test_who_is_in_the_picked_one_at_once();
    test_nothing_found();
    test_a_race_that_appears();
    test_a_race_does_not_take_the_pointer_away();
    test_a_long_name_is_cut();
    test_cancel_is_the_screens();
    test_cancel_lit_while_on_it();
    test_down_from_cancel_reaches_a_race();
    test_up_from_cancel_reaches_the_last_race();
    test_a_race_that_appears_is_reached_with_the_keys();
    test_down_past_the_last_race_reaches_cancel();
    test_down_through_a_long_list();
    test_up_from_the_first_race_reaches_cancel();
    test_the_address_line_is_on_the_way();
    test_the_internet_line_is_under_the_address_line();
    test_the_internet_line_lit_and_only_with_the_address_line();
    test_a_click_on_the_internet_line();
    test_the_saved_hosts_race_is_picked();
    test_the_saved_host_not_another_race();
    test_the_internet_hosts_race_is_picked();
    test_a_move_after_the_dialog_keeps_the_cursor();
    test_nothing_taken_waits_for_nothing();
    test_a_click_on_the_screens_cancel_leaves();
    return TEST_REPORT();
}

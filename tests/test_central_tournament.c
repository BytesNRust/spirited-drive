/* Control Central under Tournament in Restomod (central_select.c, central_follow.c): the rival card's arrows step the tournament card, and
 * the track and the car stay the entry's. Stock, Restored and a link game stay the original's. */
#include "game/frontend/central_run.h"
#include "game/sys/tournament_file.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int16_t race_type = 3, opponent = 10, track = 1, player_car = 4, warrior, laps, restomod = 1, net_self;
static int32_t lost_vegas;
static TournamentCards cards;
static int flags_read, forwards;
static int16_t was[8];
static int32_t art[8];

static void no_flags(void *ctx) { (void)ctx, flags_read++; }
static void forward(void *ctx) { (void)ctx, forwards++; }
static int32_t none(void *ctx) { (void)ctx; return 0; }

static char drawn[64];
static int32_t art_ids;
static int32_t load_bank(void *ctx, const char *path, int32_t flags) { (void)ctx, (void)path, (void)flags; return ++art_ids; }
static const uint8_t *shape(void *ctx, int32_t bank, const char *tag)
{
    static const uint8_t pixels[64];
    (void)ctx, (void)bank, (void)tag;
    return pixels;
}
static void blit(void *ctx, const uint8_t *s) { (void)ctx, (void)s; }
static void free_bank(void *ctx, int32_t bank) { (void)ctx, (void)bank; }
static int32_t width(void *ctx, const char *text) { (void)ctx; return (int32_t)strlen(text) * 8; }
static void select_style(void *ctx, int32_t s) { (void)ctx, (void)s; }
static void shadowed(void *ctx, const char *text, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; snprintf(drawn, sizeof drawn, "%s", text); }

static const ControlCentralOps OPS = { .load_bank = load_bank, .shape = shape, .blit = blit, .blit_masked = blit, .free = free_bank,
                                       .text_width = width, .text_select = select_style, .text_shadowed = shadowed, .car_flags = no_flags, .type_changed = no_flags, .track_forward = forward,
                                       .track_backward = forward, .ticks = none, .chat_waiting = none };
static ControlCentralState st;
static CentralRun r;

static void start(int track_now, int16_t lost)
{
    memset(&st, 0, sizeof st);
    st.race_type = &race_type, st.opponent = &opponent, st.track = &track, st.player_car = &player_car, st.warrior = &warrior;
    st.laps = &laps, st.restomod = &restomod, st.net_self = &net_self, st.lost_vegas = &lost_vegas, st.lost = lost, st.cups = &cards, st.was = was, st.art = art, st.paths = "";
    memset(&r, 0, sizeof r);
    r.st = &st, r.ops = &OPS;
    race_type = 3, track = (int16_t)track_now, player_car = 4, restomod = 1;
    memset(&cards, 0, sizeof cards);
    if (central_cups_on(&st)) tournament_cards_open(&cards, NULL, track);
}

static void test_classes(void)
{
    start(1, 0);
    CHECK(central_cups_on(&st));
    central_opponent_up(&r, 1);   /* class B to class C: its tracks and cars */
    CHECK_EQ_INT(cards.at, 2);
    CHECK_EQ_INT(track, 0);
    CHECK(player_car >= 0 && player_car <= 2);
    CHECK_EQ_INT(opponent, 10);
    const int car = player_car;
    central_car_up(&r);
    CHECK_EQ_INT(player_car, (car + 1) % 3);
    central_car_down(&r);
    CHECK_EQ_INT(player_car, car);
    central_track_step(&r, 1);
    CHECK_EQ_INT(track, 3);
    central_track_step(&r, 1);
    CHECK_EQ_INT(track, 0);
    CHECK_EQ_INT(forwards, 0);
    central_opponent_down(&r, 1);
    CHECK_EQ_INT(cards.at, 1);
    CHECK_EQ_INT(track, 1);

    /* the track screen left another class's track: back into the entry's */
    r.track_was = track, r.race_was = race_type;
    track = 7;
    central_after_follow(&r);
    CHECK_EQ_INT(track, 1);
}

static void test_a_cup(void)
{
    start(1, 0);
    central_opponent_up(&r, 0);
    central_opponent_up(&r, 0);
    CHECK(tournament_cards_cup(&cards));
    CHECK_EQ_INT(track, 3);   /* rusty */
    central_car_up(&r);   /* every CD car may enter */
    central_car_up(&r);
    CHECK(player_car >= 0 && player_car <= 7);
    central_track_step(&r, -1);
    CHECK_EQ_INT(track, 7);
}

/* the card: the entry's name at its foot; none on the original's screen */
static void test_the_card(void)
{
    start(1, 0);
    drawn[0] = 0;
    central_opponent_art(&r);
    CHECK(strcmp(drawn, "Class B") == 0);
    central_opponent_up(&r, 0);
    central_opponent_up(&r, 0);
    central_opponent_art(&r);
    CHECK(strcmp(drawn, "Circuit Cup") == 0);
    restomod = 0, race_type = 1, opponent = 0, drawn[0] = 0;
    central_opponent_art(&r);
    CHECK(drawn[0] == 0);
}

/* Time Trial to Tournament: the card's entry takes the track and the car */
static void test_entering(void)
{
    start(1, 0);
    r.track_was = track, r.race_was = 0;
    player_car = 0;
    central_after_follow(&r);
    CHECK(player_car >= 3 && player_car <= 5);
}

static void test_the_original(void)
{
    start(1, 0);
    restomod = 0;
    CHECK(!central_cups_on(&st));
    opponent = 3;
    central_opponent_up(&r, 0);
    CHECK_EQ_INT(opponent, 4);
    forwards = 0;
    central_track_step(&r, 1);
    CHECK_EQ_INT(forwards, 1);
    restomod = 1, st.lost = 1;
    CHECK(!central_cups_on(&st));
    restomod = 1, st.lost = 0, race_type = 1;
    CHECK(!central_cups_on(&st));
}

int main(void)
{
    char base[256], cmd[400];
    snprintf(base, sizeof base, "%s/tnfs_central_tournament_test_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    mkdir(base, 0777);
    setenv("TNFS_PREF_DIR", base, 1);
    test_classes();
    test_a_cup();
    test_entering();
    test_the_card();
    test_the_original();
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}

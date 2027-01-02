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
static int16_t was[8], hover, nomercy, pointer_active, net_second;
static uint32_t flags;
static int32_t screen;
static int32_t art[8];

static void no_flags(void *ctx) { (void)ctx, flags_read++; }
static void forward(void *ctx) { (void)ctx, forwards++; }
/* the original's carousel, its eight stock tracks */
static void carousel_on(void *ctx) { forward(ctx), track = (int16_t)((track + 1) % 8); }
static void carousel_back(void *ctx) { forward(ctx), track = (int16_t)((track + 7) % 8); }
static int32_t none(void *ctx) { (void)ctx; return 0; }

static char drawn[64];
static int32_t drawn_y;
static int32_t art_ids;
static int32_t load_bank(void *ctx, const char *path, int32_t flags) { (void)ctx, (void)path, (void)flags; return ++art_ids; }
static const uint8_t *shape(void *ctx, int32_t bank, const char *tag)
{
    static const uint8_t pixels[64];
    (void)ctx, (void)bank, (void)tag;
    return pixels;
}
static char card_asked[64];
static char card_name[64];
static int no_picture;   /* a tournament of the player's own has none */
static int32_t load_cup_card(void *ctx, const char *id, const char *name, const uint8_t palette[768])
{
    (void)ctx, (void)palette;
    snprintf(card_asked, sizeof card_asked, "%s", id);
    snprintf(card_name, sizeof card_name, "%s", name);
    return no_picture ? 0 : ++art_ids;
}
static int race_cards, race_series = -1;
static int32_t load_race_card(void *ctx, const uint8_t *card, int series, const uint8_t palette[768])
{
    (void)ctx, (void)card, (void)palette;
    race_cards++, race_series = series;
    return ++art_ids;
}
static void blit(void *ctx, const uint8_t *s) { (void)ctx, (void)s; }
static void free_bank(void *ctx, int32_t bank) { (void)ctx, (void)bank; }
static int32_t width(void *ctx, const char *text) { (void)ctx; return (int32_t)strlen(text) * 8; }
static void select_style(void *ctx, int32_t s) { (void)ctx, (void)s; }
static void shadowed(void *ctx, const char *text, int32_t x, int32_t y) { (void)ctx, (void)x; drawn_y = y; snprintf(drawn, sizeof drawn, "%s", text); }

static int marks, marks_left, marks_right, marks_bottom, strips, badges = 1;
static void cup_marks(void *ctx, int32_t left, int32_t right, int32_t bottom)
{
    (void)ctx, marks++, marks_left = left, marks_right = right, marks_bottom = bottom;
}
static int32_t card_overlay(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h, int32_t kind, int32_t id)
{
    (void)ctx, (void)x, (void)w, (void)id;
    strips += kind == CARD_OF_CUP;
    return y + h - 20;
}
static int32_t card_badges(void *ctx) { (void)ctx; return badges; }
/* RACE: the answer, and what it leaves behind as tournament_cards_enter does */
static int entered, races_begun, enter_answer;
static int32_t cup_enter(void *ctx)
{
    (void)ctx, entered++;
    if (!enter_answer) cards.progress.done = 0, cards.progress.car = -1;
    return enter_answer;
}
static void pre_race(void *ctx) { (void)ctx, races_begun++; }

static int shown_type;
static void showcase(void *ctx) { (void)ctx; shown_type = race_type, player_car = 1; }
static void palette_put(void *ctx, uint8_t *rgb, int32_t first, int32_t count, const uint8_t *src, int32_t mode)
{
    (void)ctx, (void)rgb, (void)first, (void)count, (void)src, (void)mode;
}
static void showcase_music(void *ctx, const char *name) { (void)ctx, (void)name; }
static void fade(void *ctx, int32_t first, int32_t count) { (void)ctx, (void)first, (void)count; }

static int32_t px, py;
static int32_t in_rect(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1) { (void)ctx; return px >= x0 && px <= x1 && py >= y0 && py <= y1; }
static void quiet(void *ctx) { (void)ctx; }
static void move_to(void *ctx, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; }
static void play(void *ctx, int32_t s) { (void)ctx, (void)s; }

static const ControlCentralOps OPS = { .select = play, .in_rect = in_rect, .pointer_off = quiet, .pointer_move_to = move_to, .sound = play, .deadline_set = play, .load_bank = load_bank, .load_cup_card = load_cup_card, .load_race_card = load_race_card, .shape = shape, .blit = blit, .blit_masked = blit, .free = free_bank,
                                       .text_width = width, .text_select = select_style, .text_shadowed = shadowed, .car_flags = no_flags, .type_changed = no_flags, .track_forward = carousel_on,
                                       .track_backward = carousel_back, .ticks = none, .chat_waiting = none, .cup_marks = cup_marks, .card_overlay = card_overlay, .card_badges = card_badges,
                                       .cup_enter = cup_enter, .pre_race = pre_race, .pointer_click = quiet,
                                       .showcase = showcase, .showcase_after = quiet, .music_start = showcase_music, .music_end = quiet,
                                       .music_fade_out = quiet, .fade_out = fade, .palette_put = palette_put };
static ControlCentralState st;
static CentralRun r;

static void start(int track_now, int16_t lost)
{
    memset(&st, 0, sizeof st);
    st.race_type = &race_type, st.opponent = &opponent, st.track = &track, st.player_car = &player_car, st.warrior = &warrior;
    st.laps = &laps, st.restomod = &restomod, st.net_self = &net_self, st.lost_vegas = &lost_vegas, st.lost = lost, st.cups = &cards, st.was = was, st.art = art, st.paths = "", st.net_hover = &hover, st.nomercy = &nomercy, st.track_flags = &flags, st.pointer_active = &pointer_active, st.screen = &screen;
    st.net_second = &net_second;
    memset(&r, 0, sizeof r);
    static const uint8_t pal[16 + 768];
    r.st = &st, r.ops = &OPS, r.pal = pal;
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
    central_opponent_down(&r, 1);   /* the arrows of the card still step the class, and the track goes with it */
    CHECK_EQ_INT(cards.at, 1);
    CHECK_EQ_INT(track, 1);
}

/* '96 Tournament (BYTES-1290): the arrows go round the whole carousel, and the card takes each track's class, with a car of it */
static void test_the_original_carousel(void)
{
    static const int CLASS[8] = { 2, 1, 0, 2, 1, 1, 0, 0 };
    start(1, 0);
    r.track_was = track, r.race_was = race_type;
    forwards = 0;
    for (int i = 1; i <= 8; i++) {
        opponent = 3;
        central_track_step(&r, 1);
        central_after_follow(&r);
        CHECK_EQ_INT(track, (1 + i) % 8);
        CHECK_EQ_INT(cards.at, CLASS[track]);
        CHECK(player_car >= CLASS[track] * -3 + 6 && player_car <= CLASS[track] * -3 + 8);
        CHECK_EQ_INT(opponent, 10);
    }
    CHECK_EQ_INT(forwards, 8);
    central_track_step(&r, -1);
    central_after_follow(&r);
    CHECK_EQ_INT(track, 0);
    CHECK_EQ_INT(cards.at, 2);

    /* the track screen left another class's track: the card follows it */
    r.track_was = track, r.race_was = race_type;
    track = 6;
    central_after_follow(&r);
    CHECK_EQ_INT(track, 6);
    CHECK_EQ_INT(cards.at, 0);
    CHECK(player_car >= 6);

    /* back on Tournament with another track picked meanwhile: the track stays */
    r.race_was = 0, track = 1;
    central_after_follow(&r);
    CHECK_EQ_INT(track, 1);
    CHECK_EQ_INT(cards.at, 1);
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
    CHECK_EQ_INT(track, 3);   /* a fixed order: the next race only */
    central_opponent_up(&r, 0);   /* the next one, in free order */
    central_track_step(&r, -1);
    CHECK_EQ_INT(track, 7);
}

/* the card: the original's classes and our pictured tournaments carry their names in the art; only one with no picture has its name painted */
static void test_the_card(void)
{
    start(1, 0);
    drawn[0] = 0;
    central_opponent_art(&r);
    CHECK(drawn[0] == 0);        /* the CD's card says which class at its foot */
    CHECK(card_asked[0] == 0);   /* a class of the original's keeps the CD's card */
    central_opponent_up(&r, 0);
    central_opponent_up(&r, 0);
    drawn[0] = 0;
    central_opponent_art(&r);
    CHECK(strcmp(card_asked, "circuit-masters") == 0);   /* ours have a picture of their own */
    CHECK(strcmp(card_name, "Circuit Masters") == 0);    /* with the name in it, where the CD's cards carry theirs */
    CHECK(drawn[0] == 0);                                /* so nothing is painted at its head */
    no_picture = 1, drawn[0] = 0;
    central_opponent_up(&r, 0);
    central_opponent_art(&r);
    CHECK(strcmp(drawn, tournament_cards_name(&cards)) == 0);
    CHECK(drawn_y < 130);   /* at the card's head: its foot has the original's label */
    no_picture = 0;
    restomod = 0, race_type = 1, opponent = 0, drawn[0] = 0;
    central_opponent_art(&r);
    CHECK(drawn[0] == 0);
}

/* the card's foot: the marks of one of our tournaments, on a strip, inside the card; none on a class of the original's nor with the badges off */
static void test_the_marks(void)
{
    start(1, 0);
    marks = strips = 0;
    central_opponent_art(&r);
    CHECK_EQ_INT(marks + strips, 0);
    central_opponent_up(&r, 0);
    central_opponent_up(&r, 0);
    central_opponent_art(&r);
    CHECK_EQ_INT(marks, 1);
    CHECK_EQ_INT(strips, 1);
    CHECK(marks_left > 341 && marks_right < 341 + 284 && marks_bottom > 99 && marks_bottom < 99 + 117);
    no_picture = 1;   /* one of the player's own, on the CD's card */
    st.was[WAS_OPPONENT] = CENTRAL_NO_ART;
    central_opponent_art(&r);
    CHECK_EQ_INT(marks, 2);
    no_picture = 0, badges = 0;
    central_opponent_art(&r);
    CHECK_EQ_INT(marks, 2);
    badges = 1;
}

/* RACE left alone or started again: no race; the card shows the tournament's first race */
static void test_race_asks(void)
{
    start(1, 0);
    central_opponent_up(&r, 0);
    central_opponent_up(&r, 0);
    cards.progress.done = 2;
    track = 5;   /* a later race's */
    r.item = CC_RACE, r.keys_armed = 1, r.redraw = 0;
    entered = races_begun = enter_answer = 0;
    CHECK_EQ_INT(central_select(&r), 0);
    CHECK_EQ_INT(entered, 1);
    CHECK_EQ_INT(races_begun, 0);
    CHECK_EQ_INT(track, 3);
    CHECK(r.redraw != 0);
}

/* a race already run stays in the selector, marked and locked: the card comes up on one still to run, and the player may step back to it */
static void test_a_run_race_stays_listed(void)
{
    start(1, 0);
    central_opponent_up(&r, 0);
    central_opponent_up(&r, 0);
    cards.progress.done = 1;
    snprintf(cards.progress.track[0], sizeof cards.progress.track[0], "rusty");
    r.track_was = -1, r.race_was = race_type, track = 3;
    central_after_follow(&r);
    const int next = track;
    CHECK(next != 3);   /* not on the race already run */
    central_track_step(&r, -1);
    CHECK_EQ_INT(track, 3);
    central_after_follow(&r);
    CHECK_EQ_INT(track, 3);   /* stays: it is listed */
    CHECK(tournament_cards_ran(&cards, track));
    CHECK_EQ_INT(tournament_cards_number(&cards, track), 1);   /* it was race 1, not the one coming */
    CHECK_EQ_INT(tournament_cards_number(&cards, next), 2);
}

/* another listed race picked on the track screen, which writes the original's car for it: the card's car rule still holds */
static void test_another_listed_race_keeps_the_locked_car(void)
{
    start(1, 0);
    central_opponent_up(&r, 0);
    central_opponent_up(&r, 0);
    cards.ini.car_locked = 1, cards.progress.done = 1, cards.progress.car = 4;
    snprintf(cards.progress.track[0], sizeof cards.progress.track[0], "rusty");
    player_car = 4, track = 4;
    r.track_was = track, r.race_was = race_type;
    track = 3, player_car = 0;   /* rusty, run and listed, from the track screen */
    central_after_follow(&r);
    CHECK_EQ_INT(track, 3);
    CHECK_EQ_INT(player_car, 4);
}

/* the car page from a tournament steps all eight cars, as outside one; the card then takes one the tournament allows */
static void test_the_showcase_steps_every_car(void)
{
    start(1, 0);
    central_opponent_up(&r, 0);
    central_opponent_up(&r, 0);
    cards.ini.car_locked = 1, cards.progress.done = 1, cards.progress.car = 4;
    player_car = 4, shown_type = -1;
    r.item = CC_CAR, r.keys_armed = 1;
    central_select(&r);
    CHECK_EQ_INT(shown_type, 0);      /* the page steps as in a single race */
    CHECK_EQ_INT(race_type, 3);       /* and the tournament is back */
    CHECK_EQ_INT(player_car, 4);      /* the locked car, not the one left on the page */
}

/* BYTES-1291: the race type card is composed only while the '26 Series is shown, as '96 Tournament or '26 Series */
static void test_the_race_card(void)
{
    start(1, 0);
    race_cards = 0;
    central_race_art(&r);
    CHECK_EQ_INT(race_cards, 0);   /* no series: the CD's card */
    cards.kind = TOURNAMENT_CARDS_CLASSES;
    central_race_art(&r);
    CHECK_EQ_INT(race_cards, 1);
    CHECK_EQ_INT(race_series, 0);
    central_race_art(&r);
    CHECK_EQ_INT(race_cards, 1);   /* kept */
    cards.kind = TOURNAMENT_CARDS_CUPS;
    central_race_art(&r);
    CHECK_EQ_INT(race_cards, 2);
    CHECK_EQ_INT(race_series, 1);
    restomod = 0;
    central_race_art(&r);
    CHECK_EQ_INT(race_cards, 2);
}

/* each of the game's own tournaments ships its picture, the rival card's size */
static void test_the_pictures(void)
{
    static const char *const IDS[] = { "circuit-masters", "dust-devil-rally", "midnight-cup" };
    for (int i = 0; i < 3; i++) {
        char path[512];
        snprintf(path, sizeof path, "%s/data/tournament_cards/%s.png", TNFS_SOURCE_DIR, IDS[i]);
        uint8_t head[24] = { 0 };
        FILE *const f = fopen(path, "rb");
        CHECK(f != NULL);
        if (f == NULL) continue;
        CHECK_EQ_INT((int)fread(head, 1, sizeof head, f), 24);
        fclose(f);
        CHECK_EQ_INT(head[18] << 8 | head[19], 284);
        CHECK_EQ_INT(head[22] << 8 | head[23], 117);
    }
}

static void press(int16_t key)
{
    r.keys_armed = 1;
    central_keys(&r, key);
}

/* the pointer and the keys reach the card, whose arrows step it: the original's never lets the tournament's card be picked */
static void test_reaching_the_card(void)
{
    start(1, 0);
    r.item = CC_CAR;
    px = 615, py = 156;
    central_follow(&r);
    CHECK_EQ_INT(r.item, CC_OPPONENT);
    CHECK_EQ_INT(r.sub, 2);
    r.item = CC_CAR;
    press(0x4800);   /* up from the car */
    CHECK_EQ_INT(r.item, CC_OPPONENT);
    press(0x4d00);   /* right */
    CHECK_EQ_INT(cards.at, 2);
    r.item = CC_RACE;
    press(0x5000);   /* down from the bottom row, round to the top */
    CHECK_EQ_INT(r.item, CC_OPPONENT);

    restomod = 0, r.item = CC_CAR;
    central_follow(&r);
    CHECK(r.item != CC_OPPONENT);
    r.item = CC_CAR;
    press(0x4800);
    CHECK_EQ_INT(r.item, CC_RACE);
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
    test_the_original_carousel();
    test_a_cup();
    test_entering();
    test_the_card();
    test_the_race_card();
    test_the_pictures();
    test_the_marks();
    test_race_asks();
    test_a_run_race_stays_listed();
    test_the_showcase_steps_every_car();
    test_another_listed_race_keeps_the_locked_car();
    test_reaching_the_card();
    test_the_original();
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}

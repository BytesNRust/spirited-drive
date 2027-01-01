/* A click on the rival's card in Control Central (central_select.c): the gallery opens on the rival's car, the field
 * (8) showing car 0 as the original does. The gallery has only the 8 cars (showcase.c), so a rival past them, the
 * Warrior (11) the port's Warrior-as-a-rival extra offers or a race type's 9 and 10, leaves the card doing nothing,
 * as the player's own card does with the Warrior. */
#include "game/frontend/central_run.h"
#include "formats/edition_ini.h"
#include "game/frontend/showcase.h"
#include "game/race/car_registry.h"
#include "game/race/lobby_rules.h"
#include "game/race/lunar_springs.h"
#include "game/sys/track_registry.h"

#include <stdio.h>
#include <string.h>
#include "test.h"

#include "game/platform/platform.h"

/* central_draw.c reaches variant_rule.c, which reads extras.cfg through the platform; the test has no file */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { (void)data; }
bool platform_user_file_exists(const char *name)
{
    size_t size = 0;
    uint8_t *data = platform_read_user_file(name, &size);
    if (data != NULL) platform_free_file(data);
    return data != NULL;
}
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path; (void)size; return NULL; }

/* the gallery's own names (showcase.c CARS), read by the car the gallery is opened on */
static const char *const CARS[SHOWCASE_CARS] = { "rx7", "nsx", "supra", "911", "vette", "viper", "512tr", "diablo" };

static int16_t player_car, opponent, race_type = 1, net_second, was[6];
static int shown;
static const char *shown_name;

static void nothing(void *ctx) { (void)ctx; }
static int flag_calls;   /* 00465ec8, which puts the car's own ABS and traction control back: a car change's, never a page's closing */
static void car_flags_count(void *ctx) { (void)ctx, flag_calls++; }
static void sound(void *ctx, int32_t s) { (void)ctx, (void)s; }
static void fade_out(void *ctx, int32_t a, int32_t b) { (void)ctx, (void)a, (void)b; }
static void music_start(void *ctx, const char *name) { (void)ctx, (void)name; }
static int music_ends, music_starts;   /* the music's ends and starts, where counted */
static void count_end(void *ctx) { (void)ctx, music_ends++; }
static void count_start(void *ctx, const char *name) { (void)ctx, (void)name, music_starts++; }
static void move_to(void *ctx, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; }
static void palette_put(void *ctx, uint8_t *rgb, int32_t first, int32_t count, const uint8_t *src, int32_t mode)
{
    (void)ctx, (void)rgb, (void)first, (void)count, (void)src, (void)mode;
}
static int32_t outside(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1)
{
    (void)ctx, (void)x0, (void)x1, (void)y0, (void)y1;
    return 0;
}
static void gallery(void *ctx)
{
    (void)ctx;
    shown++;
    shown_name = CARS[player_car];
}

/* the card clicked with this rival; returns the times the gallery opened */
static int click(int16_t rival)
{
    static const uint8_t pal[0x20];
    ControlCentralOps o = { 0 };
    o.pointer_click = nothing, o.sound = sound, o.in_rect = outside, o.music_fade_out = nothing, o.fade_out = fade_out;
    o.music_end = nothing, o.music_start = music_start, o.showcase = gallery, o.showcase_after = nothing;
    o.palette_put = palette_put, o.pointer_move_to = move_to;
    ControlCentralState st = { 0 };
    st.player_car = &player_car, st.opponent = &opponent, st.race_type = &race_type, st.net_second = &net_second, st.was = was;
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o, r.pal = pal, r.item = CC_OPPONENT, r.keys_armed = 1;
    player_car = 3, opponent = rival, shown = 0, shown_name = NULL;
    central_select(&r);
    return shown;
}

/* port (dep59): the opponent's "no art shown" mark (what a click on the card leaves, so the card is loaded again) is no car's number: in
 * the exe it was 0x14, and car 20 is an added car now, whose card would never be loaded again (Review Focus 1) */
static void test_no_art_is_no_car(void)
{
    was[WAS_OPPONENT] = 5;
    click(5);
    CHECK(was[WAS_OPPONENT] != 20);
    CHECK(was[WAS_OPPONENT] < 0 || was[WAS_OPPONENT] >= CAR_ADDED_FIRST + CAR_ADDED_MAX);
}

/* dep59 step 3, Task 9: the player's own card with an added car picked opens its own gallery (added_gallery), never the 8 cars' read past
 * their names; when its Previous / Next go to an original, that car's gallery opens; the Warrior's (none) leaves to Control Central */
static void add(const char *id, const char *stem);
static int added_shown, added_to;
static int32_t added_gallery(void *ctx, int16_t *car, int warrior, int rival, const uint8_t palette[768], int entry)
{
    (void)ctx, (void)warrior, (void)rival, (void)palette, (void)entry;
    added_shown++;
    if (added_to < 0) return 0;
    *car = (int16_t)added_to;
    return 1;
}

static void test_an_added_car_card_opens_nothing(void)
{
    static const uint8_t pal[0x20];
    ControlCentralOps o = { 0 };
    o.pointer_click = nothing, o.sound = sound, o.in_rect = outside, o.music_fade_out = nothing, o.fade_out = fade_out;
    o.music_end = nothing, o.music_start = music_start, o.showcase = gallery, o.showcase_after = nothing;
    o.palette_put = palette_put, o.pointer_move_to = move_to, o.car_flags = car_flags_count;
    ControlCentralState st = { 0 };
    static int16_t warrior;
    st.player_car = &player_car, st.opponent = &opponent, st.race_type = &race_type, st.net_second = &net_second, st.was = was;
    st.warrior = &warrior;
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o, r.pal = pal, r.item = CC_CAR, r.keys_armed = 1;
    car_registry_clear();
    add("a", "A1");   /* 16 */
    player_car = 16, opponent = 3, shown = 0, added_shown = 0, added_to = -1, flag_calls = 0;
    central_select(&r);   /* no op: nothing opens */
    CHECK_EQ_INT(shown, 0);
    CHECK_EQ_INT(player_car, 16);
    o.added_gallery = added_gallery;
    o.music_end = count_end;
    music_ends = 0;
    central_select(&r);   /* its own page, left with Done */
    CHECK(added_shown == 1 && shown == 0 && player_car == 16);
    CHECK_EQ_INT(flag_calls, 0);   /* the car is the same: what the SETUP panel set stays (it was reset on returning to Control Central) */
    CHECK_EQ_INT(music_ends, 2);   /* Control Central's ended on opening; the page leaves the showcase's playing: ended after it */
    added_to = 2;          /* Next went round to an original: that car's gallery */
    music_ends = 0;
    central_select(&r);
    CHECK(added_shown == 2 && shown == 1 && player_car == 2);
    CHECK(flag_calls > 0);   /* another car: its own flags, as a car change gives them */
    CHECK_EQ_INT(music_ends, 1);   /* the original's showcase ends it itself */
    player_car = 16, added_to = 11;   /* to the Warrior: back to Control Central, the Warrior picked */
    music_ends = 0;
    central_select(&r);
    CHECK(added_shown == 3 && shown == 1 && player_car == 11);
    CHECK_EQ_INT(music_ends, 2);
    player_car = 4;
    central_select(&r);
    CHECK_EQ_INT(shown, 2);   /* an original's still opens the 8 cars' */
    CHECK_EQ_INT(added_shown, 3);
    car_registry_clear();
}

/* dep59 step 3, Task 8: an added car's card and rival card come from its pictures (load_added_card), never from a bank of the CD's;
 * Review Focus 1: the fifth added car (20) is loaded again after the no-art mark, as any other */
static int loads, added_loads, added_car, added_rival, blits, frees;
static int32_t load_bank(void *ctx, const char *path, int32_t flags) { (void)ctx, (void)path, (void)flags; return loads++, 5; }
static int32_t load_added(void *ctx, int car, int rival, const uint8_t palette[768])
{
    (void)ctx, (void)palette;
    added_loads++, added_car = car, added_rival = rival;
    return 9;
}
static const uint8_t *shape(void *ctx, int32_t bank, const char *tag) { (void)ctx, (void)bank, (void)tag; static const uint8_t s[16]; return s; }
static void blit(void *ctx, const uint8_t *s) { (void)ctx, (void)s; blits++; }
static void art_free(void *ctx, int32_t handle) { (void)ctx, (void)handle; frees++; }

static int16_t cards_restomod;   /* the profile: Restomod when non-zero */
static void cards(int16_t player, int16_t rival, int16_t was_car, int16_t was_rival)
{
    static int32_t art[8];
    static const uint8_t pal[0x20];
    static int16_t net_self, net_car;
    ControlCentralOps o = { 0 };
    o.load_bank = load_bank, o.load_added_card = load_added, o.shape = shape, o.blit = blit, o.free = art_free;
    ControlCentralState st = { 0 };
    st.player_car = &player_car, st.opponent = &opponent, st.race_type = &race_type, st.net_self = &net_self, st.net_car = &net_car;
    st.was = was, st.art = art, st.paths = "", st.restomod = &cards_restomod;
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o, r.pal = pal;
    player_car = player, opponent = rival, was[WAS_CAR] = was_car, was[WAS_OPPONENT] = was_rival;
    loads = added_loads = blits = frees = 0, added_car = added_rival = -1;
    central_car_art(&r);
    central_opponent_art(&r);
}

static void add(const char *id, const char *stem)
{
    CarPiece p;
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "%s", id);
    snprintf(p.stem, sizeof p.stem, "%s", stem);
    p.dash_model = -1;
    CHECK(car_registry_add(&p, NULL, 0) >= CAR_ADDED_FIRST);
}

/* the CD's Warrior cards (CONTROL/WAR1.QFS, WAR2.QFS) carry no car name, as every other card does: in Restomod the card is made with "Warrior PTO E/2" drawn over it, as an added
 * car's is (load_added_card); Stock and Restored keep the CD's card as it is */
static void test_the_warrior_card_has_its_name(void)
{
    car_registry_clear();
    race_type = 1;
    cards_restomod = 1;
    cards(11, 3, CENTRAL_NO_ART, CENTRAL_NO_ART);
    CHECK_EQ_INT(added_loads, 1);
    CHECK(added_car == 11 && added_rival == 0);
    CHECK_EQ_INT(loads, 1);   /* the rival's, an original's */
    cards(3, 11, CENTRAL_NO_ART, CENTRAL_NO_ART);
    CHECK_EQ_INT(added_loads, 1);
    CHECK(added_car == 11 && added_rival == 1);
    cards(11, 11, 11, 11);   /* nothing changed: nothing loaded */
    CHECK_EQ_INT(added_loads + loads, 0);
    race_type = 2;   /* Single Race: its opponent's card is the Warrior's with the name too, as Head to Head's */
    cards(3, 11, CENTRAL_NO_ART, CENTRAL_NO_ART);
    CHECK_EQ_INT(added_loads, 1);
    CHECK(added_car == 11 && added_rival == 1);
    race_type = 0;   /* a time trial has no rival card */
    cards_restomod = 0;   /* Stock and Restored: the CD's cards */
    cards(11, 11, CENTRAL_NO_ART, CENTRAL_NO_ART);
    CHECK_EQ_INT(added_loads, 0);
    CHECK_EQ_INT(loads, 2);
    race_type = 0;
}

static void test_added_cards(void)
{
    car_registry_clear();
    add("a", "A1"), add("b", "B1"), add("c", "C1"), add("d", "D1"), add("e", "E1");   /* 16..20 */
    race_type = 1;
    cards(16, 3, CENTRAL_NO_ART, CENTRAL_NO_ART);
    CHECK_EQ_INT(added_loads, 1);
    CHECK(added_car == 16 && added_rival == 0);
    CHECK_EQ_INT(loads, 1);   /* the rival's, an original's */
    CHECK_EQ_INT(blits, 2);
    cards(3, 17, CENTRAL_NO_ART, CENTRAL_NO_ART);
    CHECK_EQ_INT(added_loads, 1);
    CHECK(added_car == 17 && added_rival == 1);
    cards(3, 20, 3, CENTRAL_NO_ART);   /* Review Focus 1: the fifth added car, its card loaded again */
    CHECK_EQ_INT(added_loads, 1);
    CHECK(added_car == 20 && added_rival == 1);
    CHECK_EQ_INT(loads, 0);   /* the player's card was there already */
    cards(3, 20, 3, 20);      /* nothing changed: nothing loaded */
    CHECK_EQ_INT(added_loads + loads, 0);
    cards(40, 3, CENTRAL_NO_ART, 3);   /* a number not registered: no card, nothing read past a table; the rival's as it was */
    CHECK_EQ_INT(added_loads + loads, 0);
    CHECK_EQ_INT(blits, 1);
    car_registry_clear();
}

/* the player's car card's badges (car_marks) are asked in Restomod only, for the player's car, whichever kind of card it is */
static int marks_asked, marks_car, marks_left, marks_right, marks_y;
static void car_marks(void *ctx, int car, int32_t left, int32_t right, int32_t y) { (void)ctx, marks_asked++, marks_car = car, marks_left = left, marks_right = right, marks_y = y; }

static int16_t restomod_on;
static int32_t badges_switch = 1;
static int32_t card_badges_op(void *ctx) { (void)ctx; return badges_switch; }
static void marked_card(int16_t player, int16_t restomod)
{
    restomod_on = restomod;
    static int32_t art[8];
    static const uint8_t pal[0x20];
    static int16_t net_self, net_car;
    ControlCentralOps o = { 0 };
    o.load_bank = load_bank, o.load_added_card = load_added, o.shape = shape, o.blit = blit, o.free = art_free, o.car_marks = car_marks, o.card_badges = card_badges_op;
    ControlCentralState st = { 0 };
    st.player_car = &player_car, st.opponent = &opponent, st.race_type = &race_type, st.net_self = &net_self, st.net_car = &net_car;
    st.was = was, st.art = art, st.paths = "", st.restomod = &restomod_on;
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o, r.pal = pal;
    player_car = player, opponent = 3, was[WAS_CAR] = CENTRAL_NO_ART, was[WAS_OPPONENT] = CENTRAL_NO_ART;
    marks_asked = 0, marks_car = -1;
    central_car_art(&r);
    central_opponent_art(&r);
}

static void test_car_card_marks(void)
{
    car_registry_clear();
    add("a", "A1");
    race_type = 1;
    marked_card(2, 1);
    CHECK_EQ_INT(marks_asked, 1);   /* an original's card, once: the rival's card has none */
    CHECK_EQ_INT(marks_car, 2);
    CHECK(marks_left > 21 && marks_left < 21 + 309 && marks_y > 114 && marks_y < 114 + 166);   /* inside the player's card (21,114 309x166) */
    CHECK(marks_right > marks_left + 100 && marks_right < 21 + 309);   /* the colour's box on the left, ABS and TC's column ending on the right */
    marked_card(16, 1);
    CHECK(marks_asked == 1 && marks_car == 16);   /* an added car's card too */
    marked_card(2, 0);
    CHECK_EQ_INT(marks_asked, 0);   /* Stock and Restored keep the exe's card */
    badges_switch = 0;
    marked_card(2, 1);
    CHECK_EQ_INT(marks_asked, 0);   /* Customize Spirited Drive's Card badges off: none on the car card */
    badges_switch = 1;
    car_registry_clear();
}

/* dep59 step 5, T7c: an added track's card comes from load_track_card (never a bank of the CD's, never TRACK_NAMES past its table), made
 * once and again only when the track changed; a track no card could be made for draws none */
static int track_loads, track_asked;
static int32_t load_track(void *ctx, int track, const uint8_t palette[768])
{
    (void)ctx, (void)palette;
    track_loads++, track_asked = track;
    return track == 17 ? 0 : 9;
}

static int track_marks_asked;
static void track_marks_op(void *ctx, int32_t left, int32_t right, int32_t y) { (void)ctx, (void)left, (void)right, (void)y; track_marks_asked++; }

static void track_card(int16_t track, int16_t was_track)
{
    static int32_t art[8];
    static const uint8_t pal[0x20];
    static int32_t variant_m, variant_r;
    int16_t track_word = track;
    ControlCentralOps o = { 0 };
    o.load_bank = load_bank, o.load_track_card = load_track, o.shape = shape, o.blit = blit, o.free = art_free;
    o.card_marks = track_marks_op, o.card_badges = card_badges_op;
    ControlCentralState st = { 0 };
    st.track = &track_word, st.variant_m = &variant_m, st.variant_r = &variant_r, st.was = was, st.art = art, st.paths = "";
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o, r.pal = pal;
    was[WAS_TRACK] = was_track;
    loads = blits = frees = track_loads = 0, track_asked = -1;
    central_track_art(&r);
}

static void piece(const char *id, const char *stem)
{
    TrackPiece p;
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "%s", id), snprintf(p.name, sizeof p.name, "%s", id), snprintf(p.stem, sizeof p.stem, "%s", stem);
    p.spec.kind = TRACK_KIND_STAGE, p.spec.segments = 1, p.spec.times = TRACK_TIME_DAY, p.fingerprint = 7;
    CHECK(track_registry_add(&p, NULL, 0) >= TRACK_ADDED_FIRST);
}

/* Customize Spirited Drive's Card badges: the track card's words are asked when it is on and not when it is off */
static void test_track_card_marks_follow_the_switch(void)
{
    track_registry_clear();
    piece("dune", "ZZA");   /* 16 */
    badges_switch = 1, track_marks_asked = 0;
    track_card(16, CENTRAL_NO_ART);
    CHECK(track_marks_asked > 0);
    badges_switch = 0, track_marks_asked = 0;
    track_card(16, CENTRAL_NO_ART);
    CHECK_EQ_INT(track_marks_asked, 0);
    badges_switch = 1;
    track_registry_clear();
}

static void test_an_added_track_card(void)
{
    track_registry_clear();
    piece("dune", "ZZA"), piece("alp", "ZZB");   /* 16, 17 */
    track_card(16, CENTRAL_NO_ART);
    CHECK_EQ_INT(track_loads, 1);
    CHECK_EQ_INT(track_asked, 16);
    CHECK_EQ_INT(loads, 0);   /* nothing of the CD's read for it */
    CHECK_EQ_INT(blits, 1);
    track_card(16, 16);       /* nothing changed: kept */
    CHECK_EQ_INT(track_loads + loads, 0);
    CHECK_EQ_INT(blits, 1);
    track_card(17, 16);       /* the next: its card made, the old freed; none could be made: none drawn */
    CHECK_EQ_INT(track_loads, 1);
    CHECK_EQ_INT(frees, 1);
    CHECK_EQ_INT(blits, 0);
    track_registry_clear();
}

/* no load_track_card (a build or a test that has none): an added track draws no card and reads nothing of the CD's */
static void test_no_track_card_loader(void)
{
    static int32_t art[8];
    static const uint8_t pal[0x20];
    static int32_t variant_m, variant_r;
    int16_t track_word = 16;
    track_registry_clear();
    piece("dune", "ZZA");
    ControlCentralOps o = { 0 };
    o.load_bank = load_bank, o.shape = shape, o.blit = blit, o.free = art_free;
    ControlCentralState st = { 0 };
    st.track = &track_word, st.variant_m = &variant_m, st.variant_r = &variant_r, st.was = was, st.art = art, st.paths = "";
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o, r.pal = pal;
    was[WAS_TRACK] = CENTRAL_NO_ART;
    loads = blits = 0;
    central_track_art(&r);
    CHECK_EQ_INT(loads + blits, 0);
    track_registry_clear();
}

/* a link game's guest takes the card's picture from the host's lobby rules (lobby_rules.h): the host's Lunar Springs is the moon's picture, whatever the
 * guest's own pick; outside a link game, rules left over from one change nothing */
static char moon_path[96];
static int moon_loads;
static int32_t load_moon(void *ctx, const char *path, int32_t flags)
{
    (void)ctx, (void)flags;
    if (strstr(path, "moon") != NULL) moon_loads++, snprintf(moon_path, sizeof moon_path, "%s", path);
    return 0;
}
static int restomods_card(void *ctx) { (void)ctx; return 1; }

static int rusty_rally_draws_the_moon(int link_game)
{
    static int32_t art[8];
    static const uint8_t pal[0x400];
    static int32_t variant_m, variant_r = 1;
    int16_t track_word = LUNAR_TRACK_RUSTY, race_word = 0;
    ControlCentralOps o = { 0 };
    o.load_bank = load_moon, o.shape = shape, o.blit = blit, o.free = art_free, o.card_plain = restomods_card;
    ControlCentralState st = { 0 };
    st.track = &track_word, st.race_type = &race_word, st.variant_m = &variant_m, st.variant_r = &variant_r, st.was = was, st.art = art, st.paths = "";
    st.lost = (int16_t)link_game;
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o, r.pal = pal;
    was[WAS_TRACK] = CENTRAL_NO_ART;
    art[ART_TRACK] = 0;
    moon_loads = 0;
    central_track_art(&r);
    return moon_loads > 0;
}

static void test_a_guests_card_picture_is_the_hosts_moon(void)
{
    uint8_t settings[RACE_NET_SETTINGS] = { RACE_NET_SETTINGS_KIND }, message[LOBBY_SETTINGS_MAX];
    SessionRules host;
    memset(&host, 0, sizeof host);
    host.lunar_springs = 1;
    lobby_rules_forget();
    CHECK(!rusty_rally_draws_the_moon(1));
    const int32_t size = lobby_rules_append(settings, &host, message);
    lobby_rules_take(message, size);
    CHECK(rusty_rally_draws_the_moon(1));
    CHECK(!rusty_rally_draws_the_moon(0));
    lobby_rules_forget();
}

#include "central_rival_card_carousel.h"

int main(void)
{
    test_the_rival_card_and_the_warrior();
    test_the_rival_round_leaves_out_a_warrior_it_cannot_keep();
    test_the_rival_stays_a_car_the_race_can_use();
    test_the_carousel();
    test_the_warriors_page_with_no_edition();
    test_no_art_is_no_car();
    test_added_cards();
    test_the_warrior_card_has_its_name();
    test_car_card_marks();
    test_track_card_marks_follow_the_switch();
    test_an_added_track_card();
    test_a_guests_card_picture_is_the_hosts_moon();
    test_no_track_card_loader();
    test_an_added_car_card_opens_nothing();
    test_the_overlay_is_drawn_in_the_cards_own_draw();
    CHECK_EQ_INT(click(5), 1);
    CHECK(shown_name != NULL && shown_name == CARS[5]);
    CHECK_EQ_INT(player_car, 3);
    CHECK_EQ_INT(opponent, 5);
    CHECK_EQ_INT(click(8), 1);            /* the field: car 0, as the original */
    CHECK(shown_name == CARS[0]);
    CHECK_EQ_INT(opponent, 0);
    for (int16_t rival = 9; rival <= 11; rival++) {
        CHECK_EQ_INT(click(rival), 0);
        CHECK_EQ_INT(player_car, 3);
        CHECK_EQ_INT(opponent, rival);
    }
    return TEST_REPORT();
}

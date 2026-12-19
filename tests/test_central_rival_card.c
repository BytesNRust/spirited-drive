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

/* dep59 section 4 (our carousel): in Restomod outside a tournament the player's card opens one carousel over the edition's lineup.
 * An original's showcase leaves on its Next / Previous (showcase_carousel), an added car's page hands back on an original (added_gallery),
 * and the next car in the edition's order (wrapping, the Warrior passed over: no page yet) opens; Done ends on the car shown, picked. In
 * a tournament, with no edition, or lost, the original's showcase as it was */
static int carousel_calls, plain_calls, seen_count;
static int16_t seen[16];
static const int *steps;      /* the showcases' answers in turn: 1 Next, -1 Previous, 0 Done */
static const int16_t *hands;  /* the added pages' in turn: the original they hand back on, or -1 for Done */
static int step_at, hand_at;
static void see(char kind, int16_t car)
{
    if (seen_count < 16) seen[seen_count++] = (int16_t)(kind == 'S' ? car : 100 + car);
}
static int entries[16], entry_count;   /* the step each page was entered by */
static void entered(int entry)
{
    if (entry_count < 16) entries[entry_count++] = entry;
}
static int rival_flags;   /* bit k: the k-th page or showcase shown was asked for as a rival's (no SETUP tile) */
static int shown_pages;
static void flagged(int rival) { rival_flags |= (rival != 0) << shown_pages++; }
static int32_t carousel_show(void *ctx, int rival, int entry) { (void)ctx, carousel_calls++, see('S', player_car), entered(entry), flagged(rival); return steps[step_at++]; }
static void plain_show(void *ctx) { (void)ctx, plain_calls++, see('S', player_car), flagged(0); }
static void rival_show(void *ctx) { (void)ctx, plain_calls++, see('S', player_car), flagged(1); }
static int32_t page(void *ctx, int16_t *car, int warrior, int rival, const uint8_t palette[768], int entry)
{
    (void)ctx, (void)warrior, (void)palette;
    see('A', *car), entered(entry), flagged(rival);
    const int16_t to = hands[hand_at++];
    if (to < 0) return 0;
    *car = to;
    return 1;
}

static int16_t restomod, unlocked = 1, warrior_on = 1;   /* the Warrior as a rival is on offer */
   /* Restomod, and the Warrior unlocked: what carousel() hands Control Central */
static int item_in = CC_CAR;             /* the card clicked: the player's (CC_CAR) or the rival's (CC_OPPONENT) */
static int16_t rival_in = 3, opponent_out;   /* the rival the card shows, and the one it shows after */
static void carousel(const char *cars, int16_t type, int16_t from, const int *s, const int16_t *h)
{
    static const uint8_t pal[0x20];
    static int16_t warrior = 1, rival, kind;
    static Edition e;
    char text[256], why[64];
    snprintf(text, sizeof text, "name=Walk\ncars=%s\ntracks=city\n", cars);
    CHECK(edition_parse((const uint8_t *)text, strlen(text), &e, why, sizeof why));
    ControlCentralOps o = { 0 };
    o.pointer_click = nothing, o.sound = sound, o.in_rect = outside, o.music_fade_out = nothing, o.fade_out = fade_out;
    o.music_end = nothing, o.music_start = music_start, o.showcase = plain_show, o.showcase_after = nothing;
    o.palette_put = palette_put, o.pointer_move_to = move_to, o.car_flags = car_flags_count;
    o.added_gallery = page, o.showcase_carousel = carousel_show, o.showcase_rival = rival_show;
    o.music_end = count_end, o.music_start = count_start;
    ControlCentralState st = { 0 };
    kind = type, rival = rival_in;
    st.player_car = &player_car, st.opponent = &rival, st.race_type = &kind, st.net_second = &net_second, st.was = was;
    warrior = unlocked;
    st.warrior = &warrior, st.edition = cars[0] != 0 ? &e : NULL, st.restomod = &restomod, st.warrior_rival = &warrior_on;
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o, r.pal = pal, r.item = item_in, r.keys_armed = 1;
    player_car = from, steps = s, hands = h, step_at = hand_at = carousel_calls = plain_calls = seen_count = 0;
    music_ends = music_starts = entry_count = rival_flags = shown_pages = flag_calls = 0;
    central_select(&r);
    opponent_out = rival;
}

/* port (dep120, 2026-11-30): in Restomod the Warrior's card opens its page with the standard edition too, and Next / Previous from the
 * originals' showcases reach it once it is unlocked; Stock and Restored stay as they were */
static void test_the_warriors_page_with_no_edition(void)
{
    car_registry_clear();
    restomod = 1, unlocked = 1;
    {   /* its card: its page */
        static const int16_t h[] = { -1 };
        carousel("", 1, 11, NULL, h);
        CHECK(seen_count == 1 && seen[0] == 111);
        CHECK_EQ_INT(player_car, 11);
        CHECK_EQ_INT(plain_calls, 0);
    }
    {   /* Next from the RX-7 (7) is the Warrior, Done there picks it */
        static const int s[] = { 1 };
        static const int16_t h[] = { -1 };
        carousel("", 1, 7, s, h);
        CHECK(seen_count == 2 && seen[0] == 7 && seen[1] == 111);
        CHECK_EQ_INT(player_car, 11);
    }
    {   /* Previous from the first original too; the page hands back on the RX-7 */
        static const int s[] = { -1, 0 };
        static const int16_t h[] = { 7 };
        carousel("", 1, 0, s, h);
        CHECK(seen_count == 3 && seen[0] == 0 && seen[1] == 111 && seen[2] == 7);
        CHECK_EQ_INT(player_car, 7);
    }
    {   /* locked: the originals' showcase as it was */
        unlocked = 0;
        carousel("", 1, 7, NULL, NULL);
        CHECK(plain_calls == 1 && carousel_calls == 0);
    }
    {   /* locked while selected (its switch turned off in Options): its card still opens its page */
        static const int16_t h[] = { -1 };
        carousel("", 1, 11, NULL, h);
        CHECK(seen_count == 1 && seen[0] == 111);
        unlocked = 1;
    }
    {   /* Stock and Restored: nothing on the Warrior's card, the originals' showcase on an original's */
        restomod = 0;
        carousel("", 1, 11, NULL, NULL);
        CHECK(seen_count == 0 && plain_calls == 0 && carousel_calls == 0);
        carousel("", 1, 7, NULL, NULL);
        CHECK(plain_calls == 1 && carousel_calls == 0);
    }
}

static void test_the_carousel(void)
{
    car_registry_clear();
    add("a", "A1");   /* 16 */
    {   /* the Diablo, Next to the added car, whose Next hands back on the RX-7, Previous from it to the added car again, Done there */
        static const int s[] = { 1, -1 };
        static const int16_t h[] = { 0, -1 };
        carousel("diablo,a,rx7", 1, 7, s, h);
        static const int16_t want[] = { 7, 116, 0, 116 };
        CHECK_EQ_INT(seen_count, 4);
        CHECK(memcmp(seen, want, sizeof want) == 0);
        CHECK_EQ_INT(player_car, 16);
        CHECK_EQ_INT(plain_calls, 0);
        CHECK(flag_calls > 0);   /* the car changed on the way: its own flags */
        /* 2026-11-17: Control Central's music ended and the showcase's started once, on opening; the pages leave it playing (a
         * stock page after a stock or an added page is not silent) and the carousel ends it once, on Done */
        CHECK_EQ_INT(music_starts, 1);
        CHECK_EQ_INT(music_ends, 2);
        /* 2026-11-17: each page entered by the step that led to it (its Next / Previous lit, the pointer not moved); the first as it was */
        static const int want_entries[] = { 0, 1, 1, -1 };
        CHECK_EQ_INT(entry_count, 4);
        CHECK(memcmp(entries, want_entries, sizeof want_entries) == 0);
    }
    {   /* Previous from the first wraps round to the last; Done there */
        static const int s[] = { -1, 0 };
        carousel("diablo,a,rx7", 1, 7, s, NULL);
        CHECK(seen_count == 2 && seen[0] == 7 && seen[1] == 0);
        CHECK_EQ_INT(player_car, 0);
    }
    {   /* dep59 section 8: the Warrior's page (as an added car's: the added_gallery op), Done there picks it */
        static const int s[] = { 1 };
        static const int16_t h[] = { -1 };
        carousel("diablo,warrior,rx7", 1, 7, s, h);
        CHECK(seen_count == 2 && seen[0] == 7 && seen[1] == 111);
        CHECK_EQ_INT(player_car, 11);
    }
    {   /* the Warrior's own card opens the carousel at its page */
        static const int16_t h[] = { -1 };
        carousel("diablo,warrior,rx7", 1, 11, NULL, h);
        CHECK(seen_count == 1 && seen[0] == 111);
        CHECK_EQ_INT(plain_calls, 0);
    }
    {   /* the added car's own card opens the carousel too: its page hands back on an original, Done there */
        static const int s[] = { 0 };
        static const int16_t h[] = { 7 };
        carousel("diablo,a,rx7", 1, 16, s, h);
        CHECK(seen_count == 2 && seen[0] == 116 && seen[1] == 7);
        CHECK_EQ_INT(player_car, 7);
        CHECK_EQ_INT(plain_calls, 0);
    }
    {   /* the SETUP panel's ABS and traction control stay when the pages close on the same car (Done on the first page, or on one reached and left) */
        static const int s[] = { 0 };
        carousel("diablo,a,rx7", 1, 7, s, NULL);
        CHECK(seen_count == 1 && player_car == 7);
        CHECK_EQ_INT(flag_calls, 0);
        static const int16_t h[] = { -1 };
        carousel("diablo,a,rx7", 1, 16, NULL, h);   /* an added car's own card, Done there */
        CHECK(seen_count == 1 && player_car == 16);
        CHECK_EQ_INT(flag_calls, 0);
    }
    {   /* a tournament: the original's showcase as it was */
        carousel("diablo,a,rx7", 3, 7, NULL, NULL);
        CHECK(plain_calls == 1 && carousel_calls == 0);
    }
    {   /* no edition (Stock, Restored): the original's showcase as it was */
        carousel("", 1, 7, NULL, NULL);
        CHECK(plain_calls == 1 && carousel_calls == 0);
    }
    car_registry_clear();
}

/* (Warrior bugs, Restomod): the rival's card is the same as the player's, without SETUP. 1) The player's Warrior no longer shuts the rival's
 * card; 2) a Warrior rival opens the Warrior's page; 3) Next / Previous from the rival's card go round the same lineup, the Warrior in it. Every
 * page and showcase asked for there is a rival's; the player's car and the rival's end as the pages leave them */
static void rival_card(const char *cars, int16_t type, int16_t mine, int16_t theirs, const int *s, const int16_t *h)
{
    item_in = CC_OPPONENT, rival_in = theirs;
    carousel(cars, type, mine, s, h);
    item_in = CC_CAR, rival_in = 3;
}

static void test_the_rival_card_and_the_warrior(void)
{
    car_registry_clear();
    restomod = 1, unlocked = 1;
    {   /* 1) the player's Warrior, the rival an original: its showcase opens (a rival's), the player's car stays the Warrior */
        static const int s[] = { 0 };
        rival_card("", 1, 11, 3, s, NULL);
        CHECK(seen_count == 1 && seen[0] == 3);
        CHECK_EQ_INT(rival_flags, 1);
        CHECK_EQ_INT(player_car, 11);
        CHECK_EQ_INT(opponent_out, 3);
    }
    {   /* 2) the rival the Warrior: its page, a rival's; Done there leaves it the rival */
        static const int16_t h[] = { -1 };
        rival_card("", 1, 3, 11, NULL, h);
        CHECK(seen_count == 1 && seen[0] == 111);
        CHECK_EQ_INT(rival_flags, 1);
        CHECK_EQ_INT(player_car, 3);
        CHECK_EQ_INT(opponent_out, 11);
    }
    {   /* the Warrior against the Warrior: its page too */
        static const int16_t h[] = { -1 };
        rival_card("", 1, 11, 11, NULL, h);
        CHECK(seen_count == 1 && seen[0] == 111);
        CHECK_EQ_INT(player_car, 11);
        CHECK_EQ_INT(opponent_out, 11);
    }
    {   /* 3) Next from the RX-7 (7) reaches the Warrior from the rival's card, as from the player's; Done there picks it as the rival */
        static const int s[] = { 1 };
        static const int16_t h[] = { -1 };
        rival_card("", 1, 3, 7, s, h);
        CHECK(seen_count == 2 && seen[0] == 7 && seen[1] == 111);
        CHECK_EQ_INT(rival_flags, 3);
        CHECK_EQ_INT(player_car, 3);
        CHECK_EQ_INT(opponent_out, 11);
    }
    {   /* Previous from the Warrior's page hands back on the RX-7, whose showcase Previous goes on from: both ways, both entries */
        static const int s[] = { -1, 0 };
        static const int16_t h[] = { 7 };
        rival_card("", 1, 3, 0, s, h);   /* from the first original, Previous: the Warrior; then its Previous: the RX-7 */
        CHECK(seen_count == 3 && seen[0] == 0 && seen[1] == 111 && seen[2] == 7);
        CHECK_EQ_INT(rival_flags, 7);
        CHECK_EQ_INT(opponent_out, 7);
        CHECK_EQ_INT(player_car, 3);
    }
    {   /* the field (8) shows car 0, as the original */
        static const int s[] = { 0 };
        rival_card("", 1, 3, 8, s, NULL);
        CHECK(seen_count == 1 && seen[0] == 0);
        CHECK_EQ_INT(opponent_out, 0);
    }
    {   /* a tournament: no carousel; the Warrior rival still opens its page, an original rival its (rival) showcase */
        static const int16_t h[] = { -1 };
        rival_card("", 3, 3, 11, NULL, h);
        CHECK(seen_count == 1 && seen[0] == 111);
        CHECK_EQ_INT(rival_flags, 1);
        rival_card("", 3, 11, 5, NULL, NULL);
        CHECK(plain_calls == 1 && seen[0] == 5);
        CHECK_EQ_INT(rival_flags, 1);
        CHECK_EQ_INT(player_car, 11);
    }
    {   /* Stock and Restored: as they were: an original's showcase (a rival's), nothing for the Warrior as a rival, nothing the player's Warrior stops */
        restomod = 0;
        rival_card("", 1, 3, 11, NULL, NULL);
        CHECK(seen_count == 0 && plain_calls == 0);
        CHECK_EQ_INT(opponent_out, 11);
        rival_card("", 1, 3, 5, NULL, NULL);
        CHECK(plain_calls == 1 && seen[0] == 5 && rival_flags == 1);
    }
    restomod = 0;   /* as the tests after it expect */
    car_registry_clear();
}

/* the rival is a car the race type can use (central_select.c rival_allowed): the carousel goes round the whole lineup, the card keeps the old rival
 * when the pages end on a car it cannot hold; and what the first test left unsaid: Stock's Warrior, a locked Warrior, a hand back outside the carousel */
static void test_the_rival_stays_a_car_the_race_can_use(void)
{
    car_registry_clear();
    add("a", "A1");   /* 16 */
    restomod = 1, unlocked = 1, warrior_on = 1;
    {   /* a single race (2), no edition, the Warrior Rival Car switch On: the rival's round has the Warrior: Next from the RX-7 (7) goes on to it and Done there keeps it */
        static const int s[] = { 1, 0 };
        static const int16_t h[] = { -1 };
        rival_card("", 2, 3, 7, s, h);
        CHECK(seen_count == 2 && seen[0] == 7 && seen[1] == 111);
        CHECK_EQ_INT(opponent_out, 11);
        CHECK_EQ_INT(player_car, 3);
    }
    {   /* a single race with an edition that lists an added car: Next from the Diablo (7) to it, Done there: the rival stays the Diablo (a single race's 0..8) */
        static const int s[] = { 1 };
        static const int16_t h[] = { -1 };
        rival_card("diablo,a,rx7", 2, 3, 7, s, h);
        CHECK(seen_count == 2 && seen[0] == 7 && seen[1] == 116);
        CHECK_EQ_INT(opponent_out, 7);
    }
    {   /* the same in a head to head (1): the edition's list holds the added car, so it is the rival */
        static const int s[] = { 1 };
        static const int16_t h[] = { -1 };
        rival_card("diablo,a,rx7", 1, 3, 7, s, h);
        CHECK_EQ_INT(opponent_out, 16);
    }
    {   /* a head to head with the Warrior as a rival not on offer: the rival's round leaves the Warrior out, Next from the RX-7 goes on to the Diablo */
        warrior_on = 0;
        static const int s[] = { 1, 0 };
        static const int16_t h[] = { -1 };   /* (a Warrior page would answer Done) */
        rival_card("", 1, 3, 7, s, h);
        CHECK(seen_count == 2 && seen[0] == 7 && seen[1] == 0);
        CHECK_EQ_INT(opponent_out, 0);
        warrior_on = 1;
    }
    {   /* the Warrior locked: the rival Warrior's card still opens its page, and stays the rival */
        unlocked = 0;
        static const int16_t h[] = { -1 };
        rival_card("", 1, 3, 11, NULL, h);
        CHECK(seen_count == 1 && seen[0] == 111);
        CHECK_EQ_INT(rival_flags, 1);
        CHECK_EQ_INT(opponent_out, 11);
        unlocked = 1;
    }
    {   /* outside the carousel (a tournament): the Warrior's page handing back on an original opens that original's showcase, a rival's, and it is the rival */
        static const int16_t h[] = { 2 };
        rival_card("", 3, 3, 11, NULL, h);
        CHECK(seen_count == 2 && seen[0] == 111 && seen[1] == 2 && plain_calls == 1);
        CHECK_EQ_INT(rival_flags, 3);
        CHECK_EQ_INT(opponent_out, 2);
    }
    {   /* ... and a hand back past the eight (an added car) shows no showcase and leaves the rival as it was */
        static const int16_t h[] = { 16 };
        rival_card("", 3, 3, 11, NULL, h);
        CHECK(seen_count == 1 && seen[0] == 111 && plain_calls == 0);
        CHECK_EQ_INT(opponent_out, 11);
    }
    {   /* Stock and Restored: the Warrior as the player's car has no rival page, whatever the rival (the original screen) */
        restomod = 0;
        rival_card("", 1, 11, 5, NULL, NULL);
        CHECK(seen_count == 0 && plain_calls == 0 && carousel_calls == 0);
        CHECK_EQ_INT(opponent_out, 5);
        CHECK_EQ_INT(player_car, 11);
    }
    restomod = 0;
    car_registry_clear();
}

/* 2026-12-05 (Warrior rival, option A): the rival's Next / Previous round leaves the Warrior out whenever the rival cannot be the Warrior (the
 * Warrior Rival Car switch Off, a single race), so Done never silently drops a car stepped to; with the switch On it is in the round. The player's
 * card's round is unchanged: the Warrior is in it whatever the switch says */
static void test_the_rival_round_leaves_out_a_warrior_it_cannot_keep(void)
{
    car_registry_clear();
    restomod = 1, unlocked = 1;
    static const int next_done[] = { 1, 0 }, prev_done[] = { -1, 0 };
    static const int16_t done[] = { -1 };
    warrior_on = 0;
    rival_card("", 1, 3, 7, next_done, done);   /* the switch Off: Next from the RX-7 (7) goes round to car 0 */
    CHECK(seen_count == 2 && seen[0] == 7 && seen[1] == 0);
    CHECK_EQ_INT(opponent_out, 0);
    rival_card("", 1, 3, 0, prev_done, done);   /* and Previous from car 0 is the RX-7, not the Warrior */
    CHECK(seen_count == 2 && seen[0] == 0 && seen[1] == 7);
    CHECK_EQ_INT(opponent_out, 7);
    rival_card("", 2, 3, 7, next_done, done);   /* a single race, the switch Off: no Warrior either */
    CHECK(seen_count == 2 && seen[1] == 0);
    warrior_on = 1;
    rival_card("", 2, 3, 7, next_done, done);   /* the switch On: a single race holds the Warrior as a head to head does */
    CHECK(seen_count == 2 && seen[1] == 111);
    CHECK_EQ_INT(opponent_out, 11);
    rival_card("", 1, 3, 7, next_done, done);   /* the switch On, a head to head: the Warrior is in the round and is kept */
    CHECK(seen_count == 2 && seen[1] == 111);
    CHECK_EQ_INT(opponent_out, 11);
    warrior_on = 0;
    carousel("", 1, 7, next_done, done);   /* the player's card, the switch Off: Next from the RX-7 still reaches the Warrior */
    CHECK(seen_count == 2 && seen[0] == 7 && seen[1] == 111);
    warrior_on = 1;
}

/* 2026-12-06: the overlay (the badges' gradient strip) and the badges are part of the card's own draw: in each call that blits a card, the
 * blit comes first, then the overlay once, then the badges, nothing else between and nothing drawn when the card was not (so no frame shows
 * a card without them, or them without it) */
static char log_ev[32];
static int log_n;
static void ev(char c) { if (log_n < (int)sizeof log_ev - 1) log_ev[log_n++] = c, log_ev[log_n] = 0; }
static void ev_blit(void *ctx, const uint8_t *s) { (void)ctx, (void)s; ev('B'); }
static int32_t ev_kind, ev_id;
static int32_t ev_overlay(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h, int32_t kind, int32_t id)
{
    (void)ctx, (void)x, (void)y, (void)w, (void)h;
    ev('O'), ev_kind = kind, ev_id = id;
    return -1;
}
static void ev_car_marks(void *ctx, int car, int32_t left, int32_t right, int32_t y) { (void)ctx, (void)car, (void)left, (void)right, (void)y; ev('M'); }
static void ev_track_marks(void *ctx, int32_t l, int32_t r, int32_t y) { (void)ctx, (void)l, (void)r, (void)y; ev('M'); }

static void ev_ops(ControlCentralOps *o)
{
    memset(o, 0, sizeof *o);
    o->load_bank = load_bank, o->load_track_card = load_track, o->shape = shape, o->blit = ev_blit, o->free = art_free;
    o->car_marks = ev_car_marks, o->card_marks = ev_track_marks, o->card_badges = card_badges_op, o->card_overlay = ev_overlay;
}

static void test_the_overlay_is_drawn_in_the_cards_own_draw(void)
{
    static int32_t art[8];
    static const uint8_t pal[0x20];
    static int16_t net_self, net_car, track_word = 1;
    static int32_t variant_m, variant_r;
    ControlCentralOps o;
    ev_ops(&o);
    ControlCentralState st = { 0 };
    st.player_car = &player_car, st.opponent = &opponent, st.race_type = &race_type, st.net_self = &net_self, st.net_car = &net_car;
    st.track = &track_word, st.variant_m = &variant_m, st.variant_r = &variant_r;
    st.was = was, st.art = art, st.paths = "", st.restomod = &restomod_on;
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o, r.pal = pal;
    restomod_on = 1, badges_switch = 1, race_type = 2, player_car = 2;
    for (int round = 0; round < 3; round++) {   /* a new card, then the same card drawn again, then another: every draw is whole */
        opponent = (int16_t)(round == 1 ? 3 : 4);
        if (round != 1) was[WAS_CAR] = was[WAS_OPPONENT] = was[WAS_TRACK] = CENTRAL_NO_ART;
        log_n = 0, log_ev[0] = 0;
        central_car_art(&r);
        CHECK(strcmp(log_ev, "BOM") == 0);   /* the card, the overlay, the badges */
        CHECK(ev_kind == CARD_OF_CAR && ev_id == player_car);
        log_n = 0, log_ev[0] = 0;
        central_opponent_art(&r);
        CHECK(strcmp(log_ev, "B") == 0);     /* the rival's card: as the CD has it, no gradient and no badges (round 5) */
        log_n = 0, log_ev[0] = 0;
        central_track_art(&r);
        CHECK(strcmp(log_ev, "BOM") == 0);
        CHECK_EQ_INT(ev_kind, CARD_OF_TRACK);
    }
    /* the cards that are no car's, and the race type's tile: nothing over them either */
    opponent = 8, was[WAS_OPPONENT] = CENTRAL_NO_ART, log_n = 0, log_ev[0] = 0;
    central_opponent_art(&r);
    CHECK(strcmp(log_ev, "B") == 0);
    race_type = 3, opponent = 10, player_car = 4, was[WAS_OPPONENT] = CENTRAL_NO_ART, log_n = 0, log_ev[0] = 0;
    central_opponent_art(&r);
    CHECK(strcmp(log_ev, "B") == 0);
    race_type = 2, badges_switch = 0, log_n = 0, log_ev[0] = 0;   /* Card badges off: the cards as Stock has them, no overlay and no badges */
    was[WAS_CAR] = was[WAS_OPPONENT] = was[WAS_TRACK] = CENTRAL_NO_ART;
    central_car_art(&r), central_opponent_art(&r), central_track_art(&r);
    CHECK(strcmp(log_ev, "BBB") == 0);
    badges_switch = 1;
    restomod_on = 0, log_n = 0, log_ev[0] = 0;   /* Stock and Restored: the CD's cards as they are */
    was[WAS_CAR] = CENTRAL_NO_ART;
    central_car_art(&r);
    CHECK(strchr(log_ev, 'O') == NULL);
}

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

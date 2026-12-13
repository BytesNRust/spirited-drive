/* dep56, Restomod's variants as switches inside one track: Control Central's arrows step the tracks alone and keep the switches
 * (race_settings_track_step), where Stock and Restored step base -> mirror -> rally (race_settings_track_forward, unchanged); and
 * Restomod's track card's words (card_words_of), dep64. */
#include "game/frontend/card_marks.h"
#include "game/frontend/race_settings.h"
#include "game/sys/track_registry.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static RaceSettings at(int track, int m, int r)
{
    RaceSettings s;
    memset(&s, 0, sizeof s);
    s.track = track, s.variant_m = m, s.variant_r = r;
    return s;
}

static void test_the_arrows_step_the_tracks_alone(void)
{
    const Unlocks u = { .variant_m = 1, .variant_r = 1, .warrior = 1, .lost_vegas = 1 };
    RaceSettings s = at(3, 1, 1);
    race_settings_track_step(&s, &u, NULL, 1);
    CHECK_EQ_INT(s.track, 4);
    CHECK_EQ_INT(s.variant_m, 1);
    CHECK_EQ_INT(s.variant_r, 1);
    race_settings_track_step(&s, &u, NULL, -1);
    race_settings_track_step(&s, &u, NULL, -1);
    CHECK_EQ_INT(s.track, 2);
    CHECK_EQ_INT(s.variant_m + s.variant_r, 2);
    s = at(7, 1, 0);
    race_settings_track_step(&s, &u, NULL, 1);   /* onto Lost Vegas: it has neither */
    CHECK_EQ_INT(s.track, TRACK_LOST_VEGAS);
    CHECK_EQ_INT(s.variant_m + s.variant_r, 0);
    race_settings_track_step(&s, &u, NULL, 1);   /* the wrap, as 00432cd4 */
    CHECK_EQ_INT(s.track, 0);
    race_settings_track_step(&s, &u, NULL, -1);
    CHECK_EQ_INT(s.track, TRACK_LOST_VEGAS);
    const Unlocks level1 = { .variant_m = 1, .warrior = 1, .lost_vegas = 1 };
    s = at(3, 1, 1);   /* a rally left on with no unlock (a lower level): not kept */
    race_settings_track_step(&s, &level1, NULL, 1);
    CHECK_EQ_INT(s.variant_m, 1);
    CHECK_EQ_INT(s.variant_r, 0);
    const Unlocks none = { 0 };
    s = at(7, 0, 0);
    race_settings_track_step(&s, &none, NULL, 1);   /* no Lost Vegas: 7 wraps to 0 */
    CHECK_EQ_INT(s.track, 0);
}

/* Stock and Restored keep the exe's order: base, mirror, rally, the next track */
static void test_the_exe_order_is_kept(void)
{
    const Unlocks u = { .variant_m = 1, .variant_r = 1, .warrior = 1, .lost_vegas = 1 };
    RaceSettings s = at(3, 0, 0);
    race_settings_track_forward(&s, &u, NULL);
    CHECK(s.track == 3 && s.variant_m == 1 && s.variant_r == 0);
    race_settings_track_forward(&s, &u, NULL);
    CHECK(s.track == 3 && s.variant_m == 0 && s.variant_r == 1);
    race_settings_track_forward(&s, &u, NULL);
    CHECK(s.track == 4 && s.variant_m == 0 && s.variant_r == 0);
}

/* port (dep59 step 4): an edition's tracks in its order (track_list.h): with city,vegas the next of City is Lost Vegas and so is the one
 * before it, the switches kept where the track has them; Stock's order (the variants first) walks the same list */
static void test_an_edition_walks_its_tracks(void)
{
    Edition e;
    memset(&e, 0, sizeof e);
    e.tracks = 2;
    snprintf(e.track[0], sizeof e.track[0], "city"), snprintf(e.track[1], sizeof e.track[1], "vegas");
    TrackList l;
    track_list_build(&l, &e, 0, TRACK_LIST_LUNAR_OFF);
    const Unlocks u = { .variant_m = 1, .variant_r = 1, .warrior = 1, .lost_vegas = 0 };   /* Lost Vegas listed: there whatever the level */
    RaceSettings s = at(0, 1, 0);
    race_settings_track_step(&s, &u, &l, 1);
    CHECK(s.track == TRACK_LOST_VEGAS && s.variant_m == 0 && s.variant_r == 0);
    race_settings_track_step(&s, &u, &l, 1);
    CHECK_EQ_INT(s.track, 0);
    race_settings_track_step(&s, &u, &l, -1);
    CHECK_EQ_INT(s.track, TRACK_LOST_VEGAS);
    s = at(0, 0, 0);
    race_settings_track_forward(&s, &u, &l);
    CHECK(s.track == 0 && s.variant_m == 1);
    race_settings_track_forward(&s, &u, &l);
    CHECK(s.track == 0 && s.variant_r == 1);
    race_settings_track_forward(&s, &u, &l);
    CHECK(s.track == TRACK_LOST_VEGAS && s.variant_m + s.variant_r == 0);
    s = at(0, 0, 0);
    race_settings_track_backward(&s, &u, &l);
    CHECK_EQ_INT(s.track, TRACK_LOST_VEGAS);
    snprintf(e.track[1], sizeof e.track[1], "hidden");   /* never listed: City alone */
    track_list_build(&l, &e, 0, TRACK_LIST_LUNAR_OFF);
    const Unlocks hidden = { .hidden = 1 };
    s = at(0, 0, 0);
    race_settings_track_step(&s, &hidden, &l, 1);
    CHECK_EQ_INT(s.track, 0);
    race_settings_next_track(&s, &hidden, &l);
    CHECK_EQ_INT(s.track, 0);
}

/* M9: an added circuit's card says its laps and REVERSE, an added stage's neither */
static void test_an_added_circuits_card_words(void)
{
    TrackPiece piece;
    memset(&piece, 0, sizeof piece);
    snprintf(piece.id, sizeof piece.id, "oval"), snprintf(piece.name, sizeof piece.name, "oval"), snprintf(piece.stem, sizeof piece.stem, "ZZC");
    piece.spec.kind = TRACK_KIND_CIRCUIT, piece.spec.segments = 1, piece.spec.times = TRACK_TIME_DAY, piece.fingerprint = 9;
    track_registry_clear();
    CHECK(track_registry_add(&piece, NULL, 0) == 16);
    CardWords w = card_words_of(16, 0, 0, 0, 0, 0, 8);
    CHECK(w.right_count == 1 && strcmp(w.right[0], "8 LAPS") == 0);
    track_registry_clear();
}

static void test_the_card_words(void)
{
    CardWords w = card_words_of(3, 1, 1, 1, 2, 3, 8);   /* Rusty Springs, every variant, rain, night */
    CHECK_EQ_INT(w.left_count, 3);
    CHECK(strcmp(w.left[0], "MIRROR") == 0 && strcmp(w.left[1], "REVERSE") == 0 && strcmp(w.left[2], "RALLY") == 0);
    CHECK_EQ_INT(w.right_count, 3);
    CHECK(strcmp(w.right[0], "8 LAPS") == 0 && strcmp(w.right[1], "NIGHT") == 0 && strcmp(w.right[2], "RAIN") == 0);
    w = card_words_of(4, 0, 0, 0, 0, 0, 4);   /* none, clear, midday: the laps alone */
    CHECK_EQ_INT(w.left_count, 0);
    CHECK_EQ_INT(w.right_count, 1);
    CHECK(strcmp(w.right[0], "4 LAPS") == 0);
    w = card_words_of(5, 0, 1, 0, 1, 1, 1);
    CHECK(w.left_count == 1 && strcmp(w.left[0], "REVERSE") == 0);
    CHECK(w.right_count == 3 && strcmp(w.right[0], "1 LAP") == 0 && strcmp(w.right[1], "MORNING") == 0 && strcmp(w.right[2], "FOG") == 0);
    w = card_words_of(7, 0, 0, 1, 3, 2, 99);
    CHECK(w.left_count == 1 && strcmp(w.left[0], "RALLY") == 0);
    CHECK(w.right_count == 3 && strcmp(w.right[0], "99 LAPS") == 0 && strcmp(w.right[1], "EVENING") == 0 && strcmp(w.right[2], "STORM") == 0);
    w = card_words_of(1, 1, 0, 0, 3, -1, 0);   /* a stage, no light effects: no laps, no time */
    CHECK(w.left_count == 1 && strcmp(w.left[0], "MIRROR") == 0);
    CHECK(w.right_count == 1 && strcmp(w.right[0], "STORM") == 0);
    w = card_words_of(0, 0, 0, 0, 0, -1, 0);   /* nothing to say */
    CHECK_EQ_INT(w.left_count + w.right_count, 0);
}

/* dep64: a card says what its track will run, not what was picked: what the track does not take is left out */
static void test_the_card_words_are_the_tracks(void)
{
    CardWords w = card_words_of(8, 1, 1, 1, 0, 1, 8);   /* Lost Vegas with the mirror, reverse, rally and the morning picked */
    CHECK(w.left_count == 1 && strcmp(w.left[0], "REVERSE") == 0);
    CHECK(w.right_count == 2 && strcmp(w.right[0], "8 LAPS") == 0 && strcmp(w.right[1], "NIGHT") == 0);
    w = card_words_of(8, 0, 0, 0, 2, -1, 3);   /* no light effects: still its night */
    CHECK(w.right_count == 3 && strcmp(w.right[1], "NIGHT") == 0 && strcmp(w.right[2], "RAIN") == 0);
    w = card_words_of(9, 1, 0, 1, 0, 0, 2);   /* the hidden track: no variants */
    CHECK_EQ_INT(w.left_count, 0);
    w = card_words_of(2, 1, 1, 1, 0, 1, 8);   /* a stage: no reverse, no laps */
    CHECK(w.left_count == 2 && strcmp(w.left[0], "MIRROR") == 0 && strcmp(w.left[1], "RALLY") == 0);
    CHECK(w.right_count == 1 && strcmp(w.right[0], "MORNING") == 0);
}

enum { PIC_W = 2 * CARD_WORD_W + 4, PIC_H = CARD_WORD_Y1 + 3 };

/* a bitmap entry PIC_W x PIC_H at (341, y), its texels from `texel` */
static void picture(uint8_t *shape, int y, uint8_t (*texel)(int i, int j))
{
    memset(shape, 0, 16);
    shape[0] = 0x7b, shape[4] = PIC_W, shape[6] = PIC_H, shape[12] = 341 & 0xff, shape[13] = 341 >> 8, shape[14] = (uint8_t)y;
    for (int j = 0; j < PIC_H; j++)
        for (int i = 0; i < PIC_W; i++) shape[16 + j * PIC_W + i] = texel(i, j);
}

static uint8_t mirror_texel(int i, int j) { return (uint8_t)(i < CARD_WORD_W ? 0xfe : j); }   /* the word's white; a sky per row */
static uint8_t normal_texel(int i, int j) { return (uint8_t)(i * 3 + j * 7); }

static int in_box(int i, int j) { return i <= CARD_WORD_X1 && j >= CARD_WORD_Y0 && j <= CARD_WORD_Y1; }

/* outside the box the mirror picture as it was */
static int changed_outside(const uint8_t *out, const uint8_t *mirror)
{
    int n = memcmp(out, mirror, 16) != 0;
    for (int j = 0; j < PIC_H; j++)
        for (int i = 0; i < PIC_W; i++) n += !in_box(i, j) && out[16 + j * PIC_W + i] != mirror[16 + j * PIC_W + i];
    return n;
}

/* the word takes the normal picture's texels, turned and lined up by the pictures' places on the screen */
static void test_the_mirror_word_takes_the_normal_picture(void)
{
    static uint8_t mirror[16 + PIC_W * PIC_H], normal[16 + PIC_W * PIC_H];
    picture(mirror, 254, mirror_texel);
    picture(normal, 255, normal_texel);   /* a row lower on the screen, as Vertigo Ridge's */
    uint8_t *out = card_word_wiped(mirror, normal);
    CHECK(out != NULL);
    if (out != NULL) {
        int wrong = 0;
        for (int j = CARD_WORD_Y0; j <= CARD_WORD_Y1; j++)
            for (int i = 0; i <= CARD_WORD_X1; i++) wrong += out[16 + j * PIC_W + i] != normal_texel(PIC_W - 1 - i, j - 1);
        CHECK_EQ_INT(wrong, 0);
        CHECK_EQ_INT(changed_outside(out, mirror), 0);
        free(out);
    }
    CHECK_EQ_INT(mirror[16 + CARD_WORD_Y0 * PIC_W], 0xfe);   /* the bank's own entry is left as it was */
}

/* no normal picture that lines up (none, another width): the sky beside the word, as the Night label */
static void test_the_mirror_word_takes_the_sky_without_it(void)
{
    static uint8_t mirror[16 + PIC_W * PIC_H], normal[16 + PIC_W * PIC_H];
    picture(mirror, 255, mirror_texel);
    picture(normal, 255, normal_texel);
    normal[4] = PIC_W - 1;
    const uint8_t *const others[2] = { NULL, normal };
    for (int n = 0; n < 2; n++) {
        uint8_t *out = card_word_wiped(mirror, others[n]);
        CHECK(out != NULL);
        if (out == NULL) continue;
        int white_left = 0;
        for (int j = CARD_WORD_Y0; j <= CARD_WORD_Y1; j++)
            for (int i = 0; i <= CARD_WORD_X1; i++) white_left += out[16 + j * PIC_W + i] != j;
        CHECK_EQ_INT(white_left, 0);
        CHECK_EQ_INT(changed_outside(out, mirror), 0);
        free(out);
    }
    mirror[0] = 0x7d;
    CHECK(card_word_wiped(mirror, NULL) == NULL);
    mirror[0] = 0x7b, mirror[4] = CARD_WORD_W;   /* too narrow to have sky beside the word */
    CHECK(card_word_wiped(mirror, NULL) == NULL);
    CHECK(card_word_wiped(NULL, normal) == NULL);
}

/* dep65: what a track runs from the player's choice, which itself is never cleared */
static void test_the_choice_on_each_track(void)
{
    VariantPair v = variant_choice_on_track(4, 1, 1, 1, 1);
    CHECK(v.mirror == 1 && v.rally == 1);
    v = variant_choice_on_track(8, 1, 1, 1, 1);   /* Lost Vegas: neither */
    CHECK(v.mirror == 0 && v.rally == 0);
    v = variant_choice_on_track(9, 1, 1, 1, 1);   /* the hidden track: neither */
    CHECK(v.mirror == 0 && v.rally == 0);
    v = variant_choice_on_track(0, 1, 1, 1, 0);   /* the rally not unlocked */
    CHECK(v.mirror == 1 && v.rally == 0);
    CHECK(variant_choice_takes(7) && !variant_choice_takes(8) && !variant_choice_takes(9));
}

/* T7 "8 LAPS": an added track is a stage (A-to-B) like Coastal and Alpine: its card has no laps, no reverse, whatever the settings say */
static void test_an_added_tracks_card_is_a_stages(void)
{
    TrackPiece p;
    char why[160] = "";
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "dune");
    snprintf(p.name, sizeof p.name, "Dune");
    snprintf(p.stem, sizeof p.stem, "DUNE");
    p.spec.kind = TRACK_KIND_STAGE, p.spec.segments = 1, p.spec.times = TRACK_TIME_DAY;
    p.fingerprint = 5;
    track_registry_clear();
    const int n = track_registry_add(&p, why, sizeof why);
    CHECK_EQ_INT(n, TRACK_ADDED_FIRST);
    CardWords w = card_words_of(n, 1, 1, 1, 2, 3, 8);
    CHECK_EQ_INT(w.left_count, 2);
    CHECK(strcmp(w.left[0], "MIRROR") == 0 && strcmp(w.left[1], "RALLY") == 0);
    CHECK_EQ_INT(w.right_count, 2);
    CHECK(strcmp(w.right[0], "NIGHT") == 0 && strcmp(w.right[1], "RAIN") == 0);
    track_registry_clear();
}

/* a link game's card: the race's laps, and on a guest the host's way round, weather, time and moon, whatever its own settings say */
static void test_a_link_games_card_shows_what_will_be_raced(void)
{
    const CardConditions own = { 0, 2, 0, 0, 12 };   /* the guest's: forward, rain, midday, 12 laps of its own */
    SessionRules host;
    memset(&host, 0, sizeof host);
    host.reverse = 1, host.weather = 1, host.light_time = 3, host.lunar_springs = 1;
    CardConditions c = card_conditions_of(own, 0, 4, NULL);   /* no link game: its own, its custom laps */
    CHECK(c.reverse == 0 && c.weather == 2 && c.light_time == 0 && c.lunar == 0 && c.laps == 12);
    c = card_conditions_of((CardConditions){ 1, 0, 2, 1, 0 }, 0, 4, NULL);
    CHECK(c.reverse == 1 && c.light_time == 2 && c.lunar == 1 && c.laps == 4);
    c = card_conditions_of(own, 1, 4, &host);
    CHECK(c.reverse == 1 && c.weather == 1 && c.light_time == 3 && c.lunar == 1 && c.laps == 4);
    c = card_conditions_of(own, 1, 8, NULL);   /* the host, or a guest of an older one: its own, the race's laps */
    CHECK(c.reverse == 0 && c.weather == 2 && c.light_time == 0 && c.lunar == 0 && c.laps == 8);
}

/* owner 2026-12-09: the player car card always has both badges, "ABS: ON|OFF|N/A" and "TC: ON|OFF|N/A" (cg_setup_get_for's 0 on, 1 off, 2 not offered),
 * ABS first */
static void test_the_car_card_words(void)
{
    char w[2][CARD_WORD_SIZE];
    CHECK_EQ_INT(car_card_words(0, 1, w), 2);
    CHECK(strcmp(w[0], "ABS: ON") == 0 && strcmp(w[1], "TC: OFF") == 0);   /* the defaults */
    CHECK_EQ_INT(car_card_words(1, 0, w), 2);
    CHECK(strcmp(w[0], "ABS: OFF") == 0 && strcmp(w[1], "TC: ON") == 0);
    CHECK_EQ_INT(car_card_words(2, 2, w), 2);   /* not offered: still said */
    CHECK(strcmp(w[0], "ABS: N/A") == 0 && strcmp(w[1], "TC: N/A") == 0);
    CHECK_EQ_INT(car_card_words(2, 0, w), 2);
    CHECK(strcmp(w[0], "ABS: N/A") == 0 && strcmp(w[1], "TC: ON") == 0);
}

static int six_a_letter(const char *s) { return (int)strlen(s) * 6; }

/* the colour's name next to the box: whole when it fits the room, else cut as short as the room needs with a full stop after */
static void test_the_car_card_colour_name(void)
{
    char out[CARD_WORD_SIZE + 8];
    car_card_colour_name("Competition Yellow", 6 * 18, six_a_letter, out, sizeof out);
    CHECK(strcmp(out, "Competition Yellow") == 0);
    car_card_colour_name("Competition Yellow", 6 * 15, six_a_letter, out, sizeof out);
    CHECK(strcmp(out, "Competition Ye.") == 0);
    car_card_colour_name("Nero", 6 * 15, six_a_letter, out, sizeof out);
    CHECK(strcmp(out, "Nero") == 0);
    car_card_colour_name("Aaaaaaaaaaaaaa Bbbbbbb", 6 * 15, six_a_letter, out, sizeof out);   /* a cut that ends on a space drops the space */
    CHECK(strcmp(out, "Aaaaaaaaaaaaaa.") == 0);
    car_card_colour_name("Grand Prix White", 6 * 3, six_a_letter, out, sizeof out);
    CHECK(strcmp(out, "Gr.") == 0);
}

int main(void)
{
    test_the_car_card_words();
    test_the_car_card_colour_name();
    test_a_link_games_card_shows_what_will_be_raced();
    test_the_arrows_step_the_tracks_alone();
    test_the_exe_order_is_kept();
    test_an_edition_walks_its_tracks();
    test_the_card_words();
    test_an_added_circuits_card_words();
    test_the_choice_on_each_track();
    test_the_card_words_are_the_tracks();
    test_an_added_tracks_card_is_a_stages();
    test_the_mirror_word_takes_the_normal_picture();
    test_the_mirror_word_takes_the_sky_without_it();
    return TEST_REPORT();
}

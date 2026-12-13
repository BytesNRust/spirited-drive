/* The best times screen (best_times.c) with fake ops: without a plus the exe's screen; with one (Restomod's records) the strip of
 * the table shown and its page, the keys through the strip's fields and the footer, the rows with their cheats and conditions.
 * The screen runs its loop on a key script; once the script is spent the deadline ends it. */
#include "game/frontend/best_times.h"
#include "game/frontend/track_select.h"
#include "game/frontend/yes_no_box.h"
#include "game/frontend/best_times_pages.h"
#include "game/frontend/track_list.h"
#include "game/race/weather.h"
#include "game/sys/extras_marks.h"
#include "game/sys/port_settings.h"
#include "game/sys/race_records.h"
#include "game/sys/race_records_tracks.h"
#include "game/sys/track_registry.h"
#include "test.h"

#include "game/platform/platform.h"

#include <stdio.h>
#include <string.h>

/* the records' tables are kept in memory here: no file is read or written */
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

enum { ENTER = 0xd, ESCAPE = 0x1b, LEFT = 0x4b00, RIGHT = 0x4d00, UP = 0x4800, DOWN = 0x5000, TAB = 9, PAGE_UP = 0x4900, SHIFT_NOTHING = 0 };
enum { STYLE_CREAM = 0, STYLE_YELLOW = 1, STYLE_RED = 2 };
enum { DRAWN_MAX = 256, TEXT_MAX = 40 };

typedef struct Fake {
    const int *keys;
    int key_count, key_next;
    int calls;
    char labels[DRAWN_MAX][TEXT_MAX];
    int32_t label_style[DRAWN_MAX];
    int32_t label_x[DRAWN_MAX], label_y[DRAWN_MAX], label_num[DRAWN_MAX], label_den[DRAWN_MAX];
    int label_count;
    int char_w;              /* a letter's width at 1/1 (8 when 0) */
    char shadowed[DRAWN_MAX][TEXT_MAX];
    int32_t shadowed_style[DRAWN_MAX];   /* the style selected when each was drawn (text_shadowed draws in the selected one) */
    int shadowed_count;
    int32_t style;           /* the selected style: text_select and every plus_* draw set it, as the game's glue does */
    char fitted[DRAWN_MAX][TEXT_MAX];   /* the names the screen fits (the rows' first words) */
    int fitted_count;
    int32_t pointer_x, pointer_y;
    int pointer_on;
    int active;              /* the pointer is the player's (DialogPointer.active) */
    int sounds;
    int real_hover;          /* the pointer lights what it is over whether it is shown or not (pointer_state_in_rect looks at its place only) */
    char lit[DRAWN_MAX][8];  /* the lit pictures asked for, in order ("donl" is DONE) */
    int lit_count;
    int keys_wanted;         /* the keys that matter: what is asked for after them counts as `after` */
    int lit_after_keys;      /* the lit pictures asked for after the keys that matter were read */
} Fake;

static Fake fk;

/* the pointer goes where the screen moves it, and is off the footer after pointer_off (step's arrows) */
static void f_move_to(void *ctx, int32_t x, int32_t y)
{
    (void)ctx;
    fk.pointer_on = 1, fk.pointer_x = x, fk.pointer_y = y;
}
static void f_pointer_off(void *ctx)
{
    (void)ctx;
    fk.pointer_on = 0;
}
static char art_loaded[64], bank_loaded[64];   /* dep59 Lunar L5: the names the screen asked for, last */
static int32_t f_load_art(void *ctx, const char *name) { (void)ctx, snprintf(art_loaded, sizeof art_loaded, "%s", name); return 1; }
static int32_t f_load_inverse(void *ctx, const char *name) { (void)ctx, (void)name; return 1; }
static void f_nothing(void *ctx) { (void)ctx; }
/* a picture as the bank gives it, big enough for the palette read from "!pal" (a count byte, then 0x10 header bytes) */
static const uint8_t *f_shape(void *ctx, int32_t bank, const char *tag)
{
    static uint8_t shape[0x400];
    (void)ctx, (void)bank;
    if (strlen(tag) == 4 && tag[3] == 'l' && fk.lit_count < DRAWN_MAX) strcpy(fk.lit[fk.lit_count++], tag), fk.lit_after_keys += fk.key_next > fk.keys_wanted;
    return shape;
}
static void f_palette_set(void *ctx, int32_t first, int32_t count, const uint8_t *rgb)
{
    (void)ctx, (void)first, (void)count, (void)rgb;
}
static void f_pointer_mark(void *ctx, DialogPointer *p) { (void)ctx, (void)p; }
static int32_t f_pointer_in_rect(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1)
{
    (void)ctx;
    return (fk.pointer_on || fk.real_hover) && fk.pointer_x >= x0 && fk.pointer_x < x1 && fk.pointer_y >= y0 && fk.pointer_y < y1;
}
static void f_select(void *ctx, int32_t picture) { (void)ctx, (void)picture; }
static void f_blit(void *ctx, const uint8_t *shape) { (void)ctx, (void)shape; }
static void f_blit_word(void *ctx, int32_t shape) { (void)ctx, (void)shape; }
static void f_text_select(void *ctx, int32_t style) { (void)ctx, fk.style = style; }
static void f_text_fit(void *ctx, const char *text, int32_t x, int32_t y, int32_t width)
{
    (void)ctx, (void)x, (void)y, (void)width;
    if (fk.fitted_count < DRAWN_MAX) snprintf(fk.fitted[fk.fitted_count++], TEXT_MAX, "%s", text);
}
static void f_time_text(void *ctx, char *out, int32_t time) { (void)ctx, (void)time; strcpy(out, "0"); }
static void f_speed_text(void *ctx, char *out, int32_t speed) { (void)ctx, (void)speed; strcpy(out, "0"); }
static void f_text_shadowed(void *ctx, const char *text, int32_t x, int32_t y)
{
    (void)ctx, (void)x, (void)y;
    if (fk.shadowed_count < DRAWN_MAX) fk.shadowed_style[fk.shadowed_count] = fk.style, snprintf(fk.shadowed[fk.shadowed_count++], TEXT_MAX, "%s", text);
}
static int32_t f_pointer_buttons(void *ctx) { (void)ctx; return 0; }
static void f_fade_in(void *ctx, int32_t first, int32_t count, const uint8_t *rgb)
{
    (void)ctx, (void)first, (void)count, (void)rgb;
}
static void f_deadline_set(void *ctx, int32_t time) { (void)ctx, (void)time; }
static void f_sound(void *ctx, int32_t sound) { (void)ctx, (void)sound; fk.sounds++; }
static int32_t f_ticks(void *ctx) { (void)ctx; return 100; }
static int32_t f_key(void *ctx)
{
    (void)ctx;
    fk.calls++;
    if (fk.key_next < fk.key_count) return fk.keys[fk.key_next++];
    return 0;
}
static void f_pointer_click(void *ctx) { (void)ctx; }
static void f_car_flags(void *ctx) { (void)ctx; }
static void f_fade_out(void *ctx, int32_t first, int32_t count) { (void)ctx, (void)first, (void)count; }
static void f_free(void *ctx, int32_t bank) { (void)ctx, (void)bank; }
static int32_t f_load_bank(void *ctx, const char *path, int32_t flags)
{
    (void)ctx, (void)flags;
    snprintf(bank_loaded, sizeof bank_loaded, "%s", path);
    return 1;
}
static int32_t f_deadline_passed(void *ctx)
{
    (void)ctx;
    return fk.key_next >= fk.key_count && fk.calls > 0;
}
static void f_plus_text(void *ctx, int32_t style, const char *text, int32_t x, int32_t y)
{
    (void)ctx;
    fk.style = style;   /* the glue selects it (glue_plus_text_scaled) */
    if (fk.label_count >= DRAWN_MAX) return;
    snprintf(fk.labels[fk.label_count], TEXT_MAX, "%s", text);
    fk.label_style[fk.label_count] = style;
    fk.label_x[fk.label_count] = x, fk.label_y[fk.label_count] = y;
    fk.label_num[fk.label_count] = 1, fk.label_den[fk.label_count] = 1;
    fk.label_count++;
}
static int32_t f_plus_text_width(void *ctx, const char *text)
{
    (void)ctx;
    return (int32_t)strlen(text) * (fk.char_w ? fk.char_w : 8);
}
static void f_plus_scaled(void *ctx, int32_t style, const char *text, int32_t x, int32_t y, int32_t num, int32_t den)
{
    f_plus_text(ctx, style, text, x, y);
    if (fk.label_count > 0) fk.label_num[fk.label_count - 1] = num, fk.label_den[fk.label_count - 1] = den;
}
static int32_t f_plus_scaled_width(void *ctx, const char *text, int32_t num, int32_t den)
{
    (void)ctx;
    return (int32_t)strlen(text) * (fk.char_w ? fk.char_w : 8) * num / den;
}
static void f_plus_ink(void *ctx, const char *text, int32_t num, int32_t den, int32_t *top, int32_t *bottom)
{
    (void)ctx, (void)text;
    *top = 4 * num / den, *bottom = 18 * num / den;
}
static const BestTimesOps OPS = {
    .pointer_move_to = f_move_to,
    .load_art = f_load_art,
    .load_inverse = f_load_inverse,
    .music_feed = f_nothing,
    .shape = f_shape,
    .flush = f_nothing,
    .palette_set = f_palette_set,
    .inverse_build = f_nothing,
    .text_styles = f_nothing,
    .pointer_poll = f_nothing,
    .pointer_mark = f_pointer_mark,
    .pointer_in_rect = f_pointer_in_rect,
    .select = f_select,
    .blit = f_blit,
    .blit_masked = f_blit,
    .blit_word = f_blit_word,
    .text_select = f_text_select,
    .text_fit = f_text_fit,
    .time_text = f_time_text,
    .speed_text = f_speed_text,
    .text_shadowed = f_text_shadowed,
    .select_default = f_nothing,
    .pointer_hide = f_nothing,
    .lock = f_nothing,
    .unlock = f_nothing,
    .flip = f_nothing,
    .pointer_show = f_nothing,
    .pointer_buttons = f_pointer_buttons,
    .fade_in = f_fade_in,
    .deadline_set = f_deadline_set,
    .sound = f_sound,
    .ticks = f_ticks,
    .pointer_activate_if_moved = f_nothing,
    .key = f_key,
    .pointer_click = f_pointer_click,
    .car_flags = f_car_flags,
    .fade_out = f_fade_out,
    .free_inverse = f_nothing,
    .free = f_free,
    .load_bank = f_load_bank,
    .pointer_off = f_pointer_off,
    .music = f_nothing,
    .deadline_passed = f_deadline_passed,
    .music_fade_out = f_nothing,
    .music_end = f_nothing,
    .plus_text = f_plus_text,
    .plus_text_width = f_plus_text_width,
    .plus_scaled = f_plus_scaled,
    .plus_scaled_width = f_plus_scaled_width,
    .plus_ink = f_plus_ink,
};

enum { STAGE = 1, CIRCUIT = 3 };   /* Coastal; Rusty Springs (4, 8, 16 laps) */

static void reset(const int *keys, int count)
{
    memset(&fk, 0, sizeof fk);
    fk.keys = keys, fk.key_count = count;
}

static uint8_t run_config[TRACK_SELECT_CONFIG];

static int *run_lunar;   /* dep59 Lunar L5: BestTimesInputs.lunar; NULL none */
static int *run_added;   /* dep59 step 5, T7e2: BestTimesInputs.added; NULL none */

/* the screen on `track`, the menu's laps choice 1, its arrows walking `tracks` (NULL the original's walk), Lost Vegas `lost_vegas` */
static int32_t run_walk(BestTimesPlus *plus, int track, const TrackList *tracks, int lost_vegas)
{
    uint8_t *const config = run_config;
    static uint8_t screen_palette[0x300];
    static uint8_t records[BEST_TIMES_RECORDS];
    const BestTimesInputs in = { "", 0, lost_vegas, 0, 0, records, tracks, run_lunar, run_added };
    BestTimesState st = { config, 0, screen_palette, plus };
    DialogPointer p = { 0 };
    p.active = fk.active;
    memset(config, 0, sizeof run_config);
    config[TRACK_SELECT_TRACK] = (uint8_t)track;
    config[TRACK_SELECT_LAPS_CHOICE] = 1;
    return best_times_screen(&in, &st, &p, &OPS);
}

static int32_t run(BestTimesPlus *plus, int track) { return run_walk(plus, track, NULL, 0); }

/* the track the screen ends on after `steps` presses of an arrow from `track` (Right from Back: Done, then the track before, then after) */
static int arrow_from(int track, int next, int steps, const TrackList *tracks, int lost_vegas)
{
    int keys[2 + 3 * 8];
    int n = 0;
    keys[n++] = RIGHT, keys[n++] = RIGHT;
    if (next) keys[n++] = RIGHT;
    for (int i = 0; i < steps; i++) keys[n++] = ENTER;
    reset(keys, n);
    run_walk(NULL, track, tracks, lost_vegas);
    return run_config[TRACK_SELECT_TRACK];
}

/* port (dep59 step 4): without an edition's tracks the arrows walk the original's 0..7, and Lost Vegas when it is unlocked */
static void test_the_standard_arrows_walk_the_original(void)
{
    CHECK_EQ_INT(arrow_from(7, 1, 1, NULL, 0), 0);
    CHECK_EQ_INT(arrow_from(0, 0, 1, NULL, 0), 7);
    CHECK_EQ_INT(arrow_from(7, 1, 1, NULL, 1), 8);
    CHECK_EQ_INT(arrow_from(8, 1, 1, NULL, 1), 0);
    CHECK_EQ_INT(arrow_from(0, 0, 1, NULL, 1), 8);
    CHECK_EQ_INT(arrow_from(CIRCUIT, 1, 1, NULL, 0), CIRCUIT + 1);
}

/* dep59 step 5, T7a: a track word of an added track (16..79, a byte in config.dat's image) reads no table of nine: the screen opens on the first track's */
static void test_a_track_past_the_nine_reads_no_table(void)
{
    static const int TRACKS[] = { 9, 16, 79, 255 };
    for (size_t k = 0; k < sizeof TRACKS / sizeof TRACKS[0]; k++) {
        reset((int[]){ ESCAPE }, 1);
        run_walk(NULL, TRACKS[k], NULL, 0);
        CHECK(strcmp(art_loaded, "tracksel/citybst.qfs") == 0);
    }
}

/* dep59 Lunar L5: opened on Lunar's entry (Rusty with the pick) the screen shows the moon's art; an arrow off it drops the pick and shows
 * the next track's own */
static void test_lunar_shows_the_moon(void)
{
    int lunar = 1;
    run_lunar = &lunar;
    reset((int[]){ ESCAPE }, 1);
    run_walk(NULL, CIRCUIT, NULL, 0);
    CHECK(strcmp(art_loaded, "tracksel/lunarbst.qfs") == 0);
    CHECK_EQ_INT(lunar, 1);
    CHECK_EQ_INT(arrow_from(CIRCUIT, 1, 1, NULL, 0), CIRCUIT + 1);
    CHECK_EQ_INT(lunar, 0);
    CHECK(strcmp(bank_loaded, "tracksel/autbst.qfs") == 0);
    lunar = 0;
    reset((int[]){ ESCAPE }, 1);
    run_walk(NULL, CIRCUIT, NULL, 0);   /* Rusty's rally without the pick: the desert's */
    CHECK(strcmp(art_loaded, "tracksel/rustbst.qfs") == 0);
    lunar = 1;
    reset((int[]){ ESCAPE }, 1);
    run_walk(NULL, CIRCUIT + 1, NULL, 0);   /* the pick off Rusty: nothing */
    CHECK(strcmp(art_loaded, "tracksel/autbst.qfs") == 0);
    run_lunar = NULL;
}

/* port (dep59 step 4): an own edition's arrows walk its tracks in its order, round the list both ways */
static void test_an_editions_arrows_walk_its_tracks(void)
{
    const TrackList city_vegas = { { 5, 8 }, 2 };
    CHECK_EQ_INT(arrow_from(5, 1, 1, &city_vegas, 0), 8);
    CHECK_EQ_INT(arrow_from(5, 0, 1, &city_vegas, 0), 8);
    CHECK_EQ_INT(arrow_from(8, 1, 1, &city_vegas, 0), 5);
    CHECK_EQ_INT(arrow_from(5, 1, 2, &city_vegas, 0), 5);
    const TrackList three = { { 3, 0, 6 }, 3 };
    CHECK_EQ_INT(arrow_from(3, 1, 1, &three, 0), 0);
    CHECK_EQ_INT(arrow_from(3, 0, 1, &three, 0), 6);
    CHECK_EQ_INT(arrow_from(6, 1, 1, &three, 1), 3);
}

static int was_drawn(const char *text)
{
    for (int i = 0; i < fk.label_count; i++)
        if (strcmp(fk.labels[i], text) == 0) return 1;
    for (int i = 0; i < fk.shadowed_count; i++)
        if (strcmp(fk.shadowed[i], text) == 0) return 1;
    for (int i = 0; i < fk.fitted_count; i++)
        if (strcmp(fk.fitted[i], text) == 0) return 1;
    return 0;
}

/* without a plus the screen is the original: no words of the port's, and Right from Back goes to Done as before */
static void test_no_plus_is_original(void)
{
    static const int keys[] = { RIGHT, ENTER };
    reset(keys, 2);
    CHECK_EQ_INT(run(NULL, CIRCUIT), 1);
    CHECK_EQ_INT(fk.label_count, 0);
}

/* dep59 L6: on Lunar's entry the pages draw Lunar's records (race_records_tracks2.dat's, joined over the cars), on Rusty's rally race_records.dat's:
 * the screen says which entry it is on (BestTimesPlus.own) as it draws, and an arrow off Lunar goes back to the stock tables */
static RecordRow named_row(const char *name, int32_t time)
{
    RecordRow r;
    memset(&r, 0, sizeof r);
    snprintf((char *)r.row, RECORD_ROW_NAME_MAX, "%s", name);
    const int32_t set = 1;
    memcpy(r.row + RECORD_ROW_TIME, &time, 4), memcpy(r.row + RECORD_ROW_SET, &set, 4);
    return r;
}

/* E7 (owner): a row's car is in the same yellow as its name and time, also when the conditions' words (drawn in cream between them) were drawn */
static void test_the_car_is_as_yellow_as_the_row_after_the_conditions_words(void)
{
    race_records_reset(), race_records_tracks_reset();
    RecordRow row = named_row("SPEEDY", 90000);
    row.marks.weather = RECORD_MARK_KNOWN | 1, row.marks.time = RECORD_MARK_KNOWN | 1, row.marks.difficulty = 0x15;   /* conditions to say in words */
    race_records_make(CIRCUIT, LAYOUT_NORMAL, 0, 8)->totals[0] = row;
    BestTimesPlus plus;
    best_times_pages_open(&plus, CIRCUIT, LAYOUT_NORMAL, 0, 0, 1);
    reset((int[]){ SHIFT_NOTHING }, 1);
    (void)run(&plus, CIRCUIT);
    int found = 0;
    for (int i = 0; i < fk.shadowed_count; i++)
        if (strcmp(fk.shadowed[i], "RX-7") == 0) {
            found = 1;
            CHECK_EQ_INT(fk.shadowed_style[i], 1);   /* 1: the yellow the name is in */
        }
        else if (strcmp(fk.shadowed[i], "t.t.") == 0) CHECK_EQ_INT(fk.shadowed_style[i], 1);   /* the gearbox mark too: the exe draws the whole row in the one style (best_times.c:150-159) */
    CHECK(found);
}

static void test_lunar_draws_its_own_records(void)
{
    race_records_reset(), race_records_tracks_reset();
    race_records_make(CIRCUIT, LAYOUT_RALLY, 0, 8)->totals[0] = named_row("DESERT", 90000);
    race_records_tracks_make("lunar", LAYOUT_RALLY, 0, 8, "viper", NULL)->totals[0] = named_row("ZEROG", 95000);
    race_records_tracks_make("lunar", LAYOUT_RALLY, 0, 8, "rx7", NULL)->totals[0] = named_row("APOLLO", 97000);
    int lunar = 1;
    run_lunar = &lunar;
    BestTimesPlus plus;
    best_times_pages_open(&plus, CIRCUIT, LAYOUT_RALLY, 0, 0, 1);
    reset((int[]){ SHIFT_NOTHING }, 1);
    (void)run(&plus, CIRCUIT);
    CHECK(was_drawn("ZEROG") && was_drawn("APOLLO"));   /* both cars' rows */
    CHECK(!was_drawn("DESERT"));
    CHECK(plus.own != NULL && strcmp(plus.own, "lunar") == 0);
    lunar = 0;   /* Rusty's rally without the pick: race_records.dat's */
    best_times_pages_open(&plus, CIRCUIT, LAYOUT_RALLY, 0, 0, 1);
    reset((int[]){ SHIFT_NOTHING }, 1);
    (void)run(&plus, CIRCUIT);
    CHECK(was_drawn("DESERT") && !was_drawn("ZEROG"));
    CHECK(plus.own == NULL);
    lunar = 1;   /* an arrow off Lunar: the next track's own, no Lunar */
    best_times_pages_open(&plus, CIRCUIT, 0, 0, 0, 1);
    static const int next[] = { RIGHT, RIGHT, RIGHT, ENTER };
    reset(next, 4);
    (void)run(&plus, CIRCUIT);
    CHECK_EQ_INT(lunar, 0);
    CHECK(plus.own == NULL);
    CHECK(!was_drawn("ZEROG"));
    run_lunar = NULL;
    race_records_reset(), race_records_tracks_reset();
}

/* dep59 step 5, T7e2: an added track's Best Times opens on Coastal's stage layout with the track's made art and its name, and shows its
 * records by id (race_records_tracks2.dat); an arrow off it drops it */
static void test_an_added_track_shows_its_own(void)
{
    TrackPiece piece;
    memset(&piece, 0, sizeof piece);
    snprintf(piece.id, sizeof piece.id, "dune"), snprintf(piece.name, sizeof piece.name, "Dune Run"), snprintf(piece.stem, sizeof piece.stem, "ZZA");
    piece.spec.kind = TRACK_KIND_STAGE, piece.spec.segments = 1, piece.spec.times = TRACK_TIME_DAY, piece.fingerprint = 7;
    track_registry_clear();
    CHECK(track_registry_add(&piece, NULL, 0) == 16);
    race_records_reset(), race_records_tracks_reset();
    race_records_make(1, 0, 0, 0)->totals[0] = named_row("COAST", 80000);
    race_records_tracks_make("dune", 0, 0, 0, "viper", NULL)->totals[0] = named_row("DUNER", 61000);
    int added = 16;
    run_added = &added;
    BestTimesPlus plus;
    best_times_pages_open(&plus, 1, 0, 0, 0, 1);
    reset((int[]){ SHIFT_NOTHING }, 1);
    (void)run(&plus, 1);
    CHECK(strcmp(art_loaded, "tracksel/addedbst.qfs") == 0);
    CHECK(was_drawn("Dune Run"));                        /* its name, where the art has none */
    CHECK(was_drawn("DUNER") && !was_drawn("COAST"));   /* its own records */
    CHECK(plus.own != NULL && strcmp(plus.own, "dune") == 0);
    added = 0;                                           /* no pick: Coastal as it was */
    best_times_pages_open(&plus, 1, 0, 0, 0, 1);
    reset((int[]){ SHIFT_NOTHING }, 1);
    (void)run(&plus, 1);
    CHECK(strcmp(art_loaded, "tracksel/coastbst.qfs") == 0 && !was_drawn("Dune Run") && was_drawn("COAST") && plus.own == NULL);
    added = 16;                                          /* an arrow off the track drops it */
    best_times_pages_open(&plus, 1, 0, 0, 0, 1);
    static const int next[] = { RIGHT, RIGHT, RIGHT, ENTER };
    reset(next, 4);
    (void)run(&plus, 1);
    CHECK_EQ_INT(added, 0);
    CHECK(plus.own == NULL && strcmp(bank_loaded, "tracksel/alpbst.qfs") == 0);   /* the next track's own art */
    added = 16;                                          /* a pick left over on another track: nothing */
    best_times_pages_open(&plus, 0, 0, 0, 0, 1);
    reset((int[]){ SHIFT_NOTHING }, 1);
    (void)run(&plus, 0);
    CHECK(strcmp(art_loaded, "tracksel/citybst.qfs") == 0 && !was_drawn("Dune Run"));
    run_added = NULL;
    race_records_reset(), race_records_tracks_reset();
    track_registry_clear();
}

/* M9: an added circuit's Best Times are a circuit's: the lap set of its card, its totals by laps and its best lap, not segments */
static void test_an_added_circuit_shows_its_laps(void)
{
    TrackPiece piece;
    memset(&piece, 0, sizeof piece);
    snprintf(piece.id, sizeof piece.id, "oval"), snprintf(piece.name, sizeof piece.name, "Oval"), snprintf(piece.stem, sizeof piece.stem, "ZZC");
    piece.spec.kind = TRACK_KIND_CIRCUIT, piece.spec.segments = 1, piece.spec.times = TRACK_TIME_DAY, piece.spec.laps = TRACK_LAPS_SHORT, piece.fingerprint = 9;
    track_registry_clear();
    CHECK(track_registry_add(&piece, NULL, 0) == 16);
    race_records_reset(), race_records_tracks_reset();
    race_records_tracks_make("oval", 0, 0, 6, "viper", NULL)->totals[0] = named_row("OVALER", 61000);
    *race_records_tracks_lap_make("oval", 0, 0, "viper", NULL) = named_row("LAPPER", 20000);
    int added = 16;
    run_added = &added;
    BestTimesPlus plus;
    best_times_pages_open(&plus, 1, 0, 0, 0, 1);
    reset((int[]){ SHIFT_NOTHING }, 1);
    (void)run(&plus, 1);
    CHECK_EQ_INT(plus.laps, 6);
    CHECK(was_drawn("OVALER"));
    plus.page = 1;
    reset((int[]){ SHIFT_NOTHING }, 1);
    (void)run(&plus, 1);
    CHECK(was_drawn("LAPPER"));
    run_added = NULL;
    race_records_reset(), race_records_tracks_reset();
    track_registry_clear();
}

/* the strip names the table shown and the page; an empty table says so, the top speed's row too */
static void test_the_strip_names_the_table(void)
{
    race_records_reset();
    BestTimesPlus plus;
    best_times_pages_open(&plus, CIRCUIT, LAYOUT_MIRROR | LAYOUT_RALLY, 0, 0, 1);
    static const int keys[] = { SHIFT_NOTHING };
    reset(keys, 1);
    (void)run(&plus, CIRCUIT);
    CHECK(was_drawn("MIRROR + RALLY"));
    CHECK(was_drawn("NO CHEATS"));
    CHECK(was_drawn("8 LAPS"));
    CHECK(was_drawn("TOP 10"));
    CHECK(was_drawn("NO RECORDS"));
    CHECK(!was_drawn("PAGE 1/2:"));
    /* a stage: open road, no laps */
    best_times_pages_open(&plus, STAGE, 0, 1, 0, 1);
    reset(keys, 1);
    (void)run(&plus, STAGE);
    CHECK(was_drawn("NORMAL"));
    CHECK(was_drawn("CHEATS"));
    CHECK(was_drawn("OPEN ROAD"));
    CHECK(!was_drawn("8 LAPS"));
}

/* Tab and Page Down turn the page on, Page Up back, round both ways: a circuit's best lap, a stage's segments */
static void test_tab_turns_the_page(void)
{
    race_records_reset();
    BestTimesPlus plus;
    best_times_pages_open(&plus, CIRCUIT, 0, 0, 0, 1);
    static const int one[] = { TAB, SHIFT_NOTHING };
    reset(one, 2);
    (void)run(&plus, CIRCUIT);
    CHECK_EQ_INT(plus.page, 1);
    CHECK(was_drawn("BEST LAP"));
    static const int back[] = { PAGE_UP, PAGE_UP, SHIFT_NOTHING };
    reset(back, 3);
    (void)run(&plus, CIRCUIT);
    CHECK_EQ_INT(plus.page, 1);   /* 1 -> 0 -> 1 round */
    best_times_pages_open(&plus, STAGE, 0, 0, 0, 1);
    reset(one, 2);
    (void)run(&plus, STAGE);
    CHECK(was_drawn("SEGMENTS"));
    CHECK(was_drawn("SEGMENT 3"));
}

/* Up from the footer climbs the strip (page, laps, cheats, layout); Left and Right step the field the keys are on; Enter steps it on */
static void test_the_keys_step_the_fields(void)
{
    race_records_reset();
    BestTimesPlus plus;
    best_times_pages_open(&plus, CIRCUIT, 0, 0, 0, 1);
    static const int keys[] = { UP, RIGHT, UP, LEFT, UP, RIGHT, UP, LEFT, SHIFT_NOTHING };
    reset(keys, sizeof keys / sizeof keys[0]);
    (void)run(&plus, CIRCUIT);
    CHECK_EQ_INT(plus.page, 1);
    CHECK_EQ_INT(plus.laps, 4);
    CHECK_EQ_INT(plus.cheats, 1);
    CHECK_EQ_INT(plus.layout, RACE_RECORDS_LAYOUTS - 1);   /* round from NORMAL */
    CHECK_EQ_INT(plus.focus, BEST_FOCUS_LAYOUT);
    static const int enter[] = { DOWN, ENTER, SHIFT_NOTHING };   /* down to the cheats: Enter turns them over */
    reset(enter, 3);
    (void)run(&plus, CIRCUIT);
    CHECK_EQ_INT(plus.cheats, 0);
}

/* the keys' row goes from the footer into the strip and back: DONE is lit while the focus is on it only. The pointer goes to DONE with the focus; it
 * must not be left there when the focus goes up into the strip, or the screen lights DONE under it again beside the strip's lit field */
static void test_done_is_not_lit_again_once_the_focus_is_in_the_strip(void)
{
    race_records_reset();
    BestTimesPlus plus;
    best_times_pages_open(&plus, CIRCUIT, 0, 0, 0, 1);
    static const int keys[] = { UP, DOWN, DOWN, SHIFT_NOTHING, SHIFT_NOTHING, SHIFT_NOTHING };   /* up to the page switch, down to DONE, down to the layout, a few frames */
    reset(keys, sizeof keys / sizeof keys[0]);
    fk.real_hover = 1, fk.keys_wanted = 3;
    (void)run(&plus, CIRCUIT);
    CHECK_EQ_INT(plus.focus, BEST_FOCUS_LAYOUT);
    CHECK_EQ_INT(fk.lit_after_keys, 0);   /* no footer button is lit once the focus is in the strip */
    CHECK(fk.pointer_y < 0x1b3);  /* and the pointer is not on the footer */
}

/* on the footer Left and Right are the exe's: Right from Back to Done, Enter leaves; the strip as it was */
static void test_the_footer_keeps_the_exes_keys(void)
{
    race_records_reset();
    BestTimesPlus plus;
    best_times_pages_open(&plus, CIRCUIT, 0, 0, 0, 1);
    const BestTimesPlus before = plus;
    static const int keys[] = { RIGHT, ENTER };
    reset(keys, 2);
    CHECK_EQ_INT(run(&plus, CIRCUIT), 1);
    CHECK(memcmp(&plus, &before, sizeof plus) == 0);
}

/* a row: its name, its cheats as words (port, owner 2026-11-16: LUNAR; the Warrior's never, its car says it), its conditions' words, its
 * car */
static void test_a_row_shows_its_marks(void)
{
    race_records_reset();
    RecordTable *t = race_records_make(CIRCUIT, 0, 1, 8);
    CHECK(t != NULL);
    if (t == NULL) return;
    RecordRow *r = &t->totals[0];
    race_records_row_empty(r);
    snprintf((char *)r->row, RECORD_ROW_NAME_MAX, "%s", "ACE");
    const int32_t car = 11, set = 1, time = 9000;
    memcpy(r->row + RECORD_ROW_CAR, &car, 4);
    memcpy(r->row + RECORD_ROW_SET, &set, 4);
    memcpy(r->row + RECORD_ROW_TIME, &time, 4);
    r->marks = race_records_conditions_of(WEATHER_RAIN, 0, 0, LIGHT_TIME_DUSK, 2, 2, 2);
    r->marks.cheats = EXTRAS_MARK_WARRIOR | EXTRAS_MARK_LUNAR;
    BestTimesPlus plus;
    best_times_pages_open(&plus, CIRCUIT, 0, 1, 0, 1);
    static const int keys[] = { SHIFT_NOTHING };
    reset(keys, 1);
    (void)run(&plus, CIRCUIT);
    CHECK(was_drawn("ACE"));
    CHECK(was_drawn("LUNAR"));
    CHECK(!was_drawn("WL") && !was_drawn("L"));
    CHECK(was_drawn("RAIN DUSK"));
    CHECK(was_drawn("HARD"));
    CHECK(was_drawn("WARRIOR"));
    race_records_reset();
}

/* the strip drawn on its own, as the screen draws it over the art: `lit` the pointer's item */
static void draw_strip(BestTimesPlus *plus, int track, int lit, BestPagesHits *hits, const BestTimesOps *ops)
{
    static uint8_t config[TRACK_SELECT_CONFIG];
    static uint8_t screen_palette[0x300];
    static uint8_t records[BEST_TIMES_RECORDS];
    const BestTimesInputs in = { "", 0, 0, 0, 0, records, NULL, NULL, NULL };
    const BestTimesState st = { config, 0, screen_palette, plus };
    memset(config, 0, sizeof config);
    config[TRACK_SELECT_TRACK] = (uint8_t)track;
    best_times_pages_draw(&in, &st, lit, hits, ops);
}

/* the style `text` was last drawn in, -1 when it was not */
static int last_style(const char *text)
{
    for (int i = fk.label_count - 1; i >= 0; i--)
        if (strcmp(fk.labels[i], text) == 0) return fk.label_style[i];
    return -1;
}
static int label_at(const char *text)
{
    for (int i = 0; i < fk.label_count; i++)
        if (strcmp(fk.labels[i], text) == 0) return i;
    return -1;
}

enum { TITLE_BASE = 90, TITLE_END = 125 };
/* the footer's items' rects (best_times.c's follow): Done, the track before, the track after, Description */
static const int16_t FOOTER[4][4] = { { 0, 0x82, 0x1b3, 0x1e0 }, { 0xc8, 0xfa, 0x1b3, 0x1e0 }, { 0x172, 0x1a4, 0x1b3, 0x1e0 },
                                      { 0x1e0, 0x280, 0x1b3, 0x1df } };

static int has_rect(const BestPagesHits *h, int i) { return h->x1[i] > h->x0[i]; }

/* no two items' rects (inclusive) share a pixel, nor one the footer's items'; a stage's laps have none, everything else one */
static void check_rects_apart(const BestPagesHits *h, int stage)
{
    for (int i = 0; i < BEST_PAGES_ITEMS; i++) {
        const int laps = i == BEST_PAGES_LAPS || i == BEST_PAGES_LAPS_DOWN || i == BEST_PAGES_LAPS_UP;
        CHECK_EQ_INT(has_rect(h, i), !(stage && laps));
        if (!has_rect(h, i)) continue;
        for (int f = 0; f < 4; f++) {
            const int apart = h->x1[i] < FOOTER[f][0] || FOOTER[f][1] < h->x0[i] || h->y1[i] < FOOTER[f][2] || FOOTER[f][3] < h->y0[i];
            if (!apart) printf("rect %d meets the footer's %d\n", i, f);
            CHECK(apart);
        }
        for (int j = i + 1; j < BEST_PAGES_ITEMS; j++) {
            if (!has_rect(h, j)) continue;
            const int apart = h->x1[i] < h->x0[j] || h->x1[j] < h->x0[i] || h->y1[i] < h->y0[j] || h->y1[j] < h->y0[i];
            if (!apart) printf("rects %d and %d overlap\n", i, j);
            CHECK(apart);
        }
    }
}

/* every item's rect apart from the others' and the footer's, on a circuit and a stage, every layout, at the font's width and narrower */
static void test_the_hit_rects_stay_apart(void)
{
    race_records_reset();
    BestTimesPlus plus;
    BestPagesHits h;
    for (int stage = 0; stage < 2; stage++)
        for (int layout = 0; layout < RACE_RECORDS_LAYOUTS; layout++)
            for (int page = 0; page < 2; page++)
                for (int char_w = 8; char_w <= 14; char_w += 6) {
                    reset(NULL, 0);
                    fk.char_w = char_w;
                    best_times_pages_open(&plus, stage ? STAGE : CIRCUIT, layout, 0, 0, 1);
                    plus.page = page;
                    draw_strip(&plus, stage ? STAGE : CIRCUIT, -1, &h, &OPS);
                    check_rects_apart(&h, stage);
                }
}

/* the page's selector is the table's line's small words, under it: a secondary line */
static void test_the_page_selector_is_small(void)
{
    race_records_reset();
    BestTimesPlus plus;
    BestPagesHits h;
    reset(NULL, 0);
    best_times_pages_open(&plus, CIRCUIT, 0, 0, 0, 1);
    draw_strip(&plus, CIRCUIT, -1, &h, &OPS);
    const int i = label_at("TOP 10");
    CHECK(i >= 0 && fk.label_num[i] == 3 && fk.label_den[i] == 4);
}

/* a stage's segments page: each "SEGMENT N" in the column titles' red, its rows under it as the others */
static void test_the_segments_headers_are_red(void)
{
    race_records_reset();
    BestTimesPlus plus;
    BestPagesHits h;
    reset(NULL, 0);
    best_times_pages_open(&plus, STAGE, 0, 0, 0, 1);
    plus.page = 1;
    draw_strip(&plus, STAGE, -1, &h, &OPS);
    CHECK_EQ_INT(last_style("SEGMENT 1"), STYLE_RED);
    CHECK_EQ_INT(last_style("SEGMENT 3"), STYLE_RED);
}

/* the table's line: its capitals' last row the title's at three quarters and at three fifths, past the title with room between */
static void test_the_header_sits_on_the_titles_line(void)
{
    race_records_reset();
    BestTimesPlus plus;
    BestPagesHits h;
    for (int long_line = 0; long_line < 2; long_line++) {
        reset(NULL, 0);
        fk.char_w = 12;   /* the font's width: all three layouts do not fit at three quarters */
        best_times_pages_open(&plus, CIRCUIT, long_line ? RACE_RECORDS_LAYOUTS - 1 : 0, 0, 0, 1);
        draw_strip(&plus, CIRCUIT, -1, &h, &OPS);
        const int i = label_at("NO CHEATS");
        CHECK(i >= 0);
        if (i < 0) continue;
        CHECK_EQ_INT(fk.label_den[i], long_line ? 5 : 4);
        CHECK_EQ_INT(fk.label_y[i] + 16 * fk.label_num[i] / fk.label_den[i], TITLE_BASE);
        CHECK(fk.label_x[0] >= TITLE_END + 16);   /* the first word, its "<" */
    }
}

/* the pointer on a field's word lights that word (and nothing else of the strip); on the page's name, the name */
static void test_the_pointer_lights_each_word(void)
{
    race_records_reset();
    BestTimesPlus plus;
    BestPagesHits h;
    static const struct { int item; const char *text; } WORDS[] = {
        { BEST_PAGES_LAYOUT, "NORMAL" }, { BEST_PAGES_CHEATS, "NO CHEATS" }, { BEST_PAGES_LAPS, "8 LAPS" }, { BEST_PAGES_PAGE, "TOP 10" }
    };
    for (int w = 0; w < 4; w++) {
        reset(NULL, 0);
        best_times_pages_open(&plus, CIRCUIT, 0, 0, 0, 1);
        draw_strip(&plus, CIRCUIT, WORDS[w].item, &h, &OPS);
        for (int k = 0; k < 4; k++) CHECK_EQ_INT(last_style(WORDS[k].text), k == w ? STYLE_YELLOW : STYLE_CREAM);
        CHECK_EQ_INT(last_style("<"), STYLE_CREAM);
    }
}

/* the screen: the pointer on a word lights it; a click there steps the field on (as its right arrow); the arrows step as before */
static void test_a_click_on_a_word_steps_it_on(void)
{
    static const struct { int item; int laps, layout, page; } CLICKS[] = {
        { BEST_PAGES_LAPS, 16, 0, 0 }, { BEST_PAGES_LAYOUT, 8, 1, 0 }, { BEST_PAGES_PAGE, 8, 0, 1 }, { BEST_PAGES_LAPS_DOWN, 4, 0, 0 }
    };
    static const int keys[] = { SHIFT_NOTHING, ENTER };
    for (int c = 0; c < 4; c++) {
        race_records_reset();
        BestTimesPlus plus;
        BestPagesHits h;
        best_times_pages_open(&plus, CIRCUIT, 0, 0, 0, 1);
        reset(NULL, 0);
        draw_strip(&plus, CIRCUIT, -1, &h, &OPS);
        const int i = CLICKS[c].item;
        reset(keys, 2);
        fk.active = 1, fk.pointer_on = 1;
        fk.pointer_x = (h.x0[i] + h.x1[i]) / 2, fk.pointer_y = (h.y0[i] + h.y1[i]) / 2;
        (void)run(&plus, CIRCUIT);
        CHECK_EQ_INT(plus.laps, CLICKS[c].laps);
        CHECK_EQ_INT(plus.layout, CLICKS[c].layout);
        CHECK_EQ_INT(plus.page, CLICKS[c].page);
    }
    race_records_reset();
    BestTimesPlus plus;
    BestPagesHits h;
    best_times_pages_open(&plus, CIRCUIT, 0, 0, 0, 1);
    reset(NULL, 0);
    draw_strip(&plus, CIRCUIT, -1, &h, &OPS);
    static const int still[] = { SHIFT_NOTHING, SHIFT_NOTHING, SHIFT_NOTHING };   /* drawn, the pointer seen, drawn again */
    reset(still, 3);
    fk.active = 1, fk.pointer_on = 1;
    fk.pointer_x = (h.x0[BEST_PAGES_LAYOUT] + h.x1[BEST_PAGES_LAYOUT]) / 2, fk.pointer_y = (h.y0[BEST_PAGES_LAYOUT] + h.y1[BEST_PAGES_LAYOUT]) / 2;
    (void)run(&plus, CIRCUIT);
    CHECK_EQ_INT(last_style("NORMAL"), STYLE_YELLOW);
    CHECK_EQ_INT(last_style("NO CHEATS"), STYLE_CREAM);
}

int main(void)
{
    test_a_track_past_the_nine_reads_no_table();
    test_no_plus_is_original();
    test_the_standard_arrows_walk_the_original();
    test_lunar_shows_the_moon();
    test_the_car_is_as_yellow_as_the_row_after_the_conditions_words();
    test_lunar_draws_its_own_records();
    test_an_added_track_shows_its_own();
    test_an_added_circuit_shows_its_laps();
    test_an_editions_arrows_walk_its_tracks();
    test_the_strip_names_the_table();
    test_tab_turns_the_page();
    test_the_keys_step_the_fields();
    test_the_footer_keeps_the_exes_keys();
    test_done_is_not_lit_again_once_the_focus_is_in_the_strip();
    test_a_row_shows_its_marks();
    test_the_hit_rects_stay_apart();
    test_the_page_selector_is_small();
    test_the_segments_headers_are_red();
    test_the_header_sits_on_the_titles_line();
    test_the_pointer_lights_each_word();
    test_a_click_on_a_word_steps_it_on();
    return TEST_REPORT();
}

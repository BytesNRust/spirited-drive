/* The results screens with fake ops: the table with cheats is marked (the "Best Time" header, each record row's letters
 * after the car) and the table without is drawn as before (nothing extra). */
#include "game/frontend/best_totals_screen.h"
#include "game/frontend/circuit_results.h"
#include "game/frontend/results_screen.h"
#include "game/frontend/track_results.h"
#include "game/frontend/lap_times.h"
#include "game/frontend/record_conditions.h"
#include "game/frontend/records_route.h"
#include "game/sys/extras_marks.h"
#include "game/sys/race_records_tracks.h"
#include "game/sys/track_registry.h"
#include "test.h"

#include "game/platform/platform.h"

#include <stdio.h>
#include <string.h>

/* the records and the extras are kept in memory here: no file is read or written */
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path, (void)size; return NULL; }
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

enum { DRAWN_MAX = 512, TEXT_MAX = 40, X_MARKS = 0xd7, Y_SEGMENT = 0x136, Y_TOP = 0x17c, Y_BEST = 0x6e };
enum { TITLE_X = 232, TITLE_BEST_Y = 283, TITLE_TOP_Y = 354 };   /* where a suffix on the segment screen's art titles would go */
enum { Y_BEST_ROW = 0x11d, Y_TRACK_TOP = 0x177, Y_HEAD = 0x5a, BEST_LEFT = 0x1d6, ROW_Y = 0x82, ROW_STEP = 0x15, LEFT_TIME = 0x131 };

typedef struct Drawn {
    char text[DRAWN_MAX][TEXT_MAX];
    int32_t x[DRAWN_MAX], y[DRAWN_MAX];
    int count;
} Drawn;

static Drawn drawn;
static uint8_t screen_palette[0x300];

static void f_nothing(void *ctx) { (void)ctx; }
static int32_t f_zero(void *ctx) { (void)ctx; return 0; }
static int cur_style, red_drawn;   /* the text style selected; a word other than the title drawn while it is red */
static void f_text_at(void *ctx, const char *text, int32_t x, int32_t y)
{
    (void)ctx;
    if (cur_style == 2 && strcmp(text, "Lunar Springs Raceway") != 0) red_drawn = 1;
    if (drawn.count >= DRAWN_MAX) return;
    snprintf(drawn.text[drawn.count], TEXT_MAX, "%s", text);
    drawn.x[drawn.count] = x, drawn.y[drawn.count] = y;
    drawn.count++;
}
/* the band's words (ResultsOps.band_text), recorded as text at (x, y_mid) with the room they were given */
static int band_on;
static int32_t band_room;
static void f_band_text(void *ctx, const char *text, int32_t x, int32_t y_mid, int32_t room)
{
    band_room = room;
    f_text_at(ctx, text, x, y_mid);
}
/* the records' conditions (ResultsOps.small_text), recorded as text at (x, y) with their size */
static void f_small_text(void *ctx, const char *text, int32_t x, int32_t y, int32_t num, int32_t den)
{
    (void)num, (void)den;
    f_text_at(ctx, text, x, y);
}
static int32_t f_small_width(void *ctx, const char *text, int32_t num, int32_t den)
{
    (void)ctx;
    return (int32_t)strlen(text) * 16 * num / den;
}
static void f_small_ink(void *ctx, const char *text, int32_t num, int32_t den, int32_t *top, int32_t *bottom)
{
    (void)ctx, (void)text;
    *top = 4 * num / den, *bottom = 18 * num / den;
}
static void f_text_fit(void *ctx, const char *text, int32_t x, int32_t y, int32_t width)
{
    (void)width;
    f_text_at(ctx, text, x, y);
}
static void f_time_text(void *ctx, char *out, int32_t time) { (void)ctx; (void)time; snprintf(out, 0x5c, "t"); }
static void f_average_text(void *ctx, char *out, int32_t time, int32_t distance)
{
    (void)ctx, (void)time, (void)distance;
    snprintf(out, 0x5c, "a");
}
static void f_speed_text(void *ctx, char *out, int32_t speed) { (void)ctx; (void)speed; snprintf(out, 0x5c, "s"); }
static int rust_tag_asked;   /* Rusty Springs' name art asked for since the last reset */
static const uint8_t *f_shape(void *ctx, int32_t bank, const char *tag)
{
    static const uint8_t blank[0x400] = { 0 };
    (void)ctx, (void)bank;
    if (strcmp(tag, "rust") == 0) rust_tag_asked = 1;
    return blank;
}
/* the port's title line (ResultsOps.title_text), recorded as text at the title's place */
static void f_title_text(void *ctx, const char *text)
{
    f_text_at(ctx, text, 8, 0x38);
    cur_style = 2;   /* the port's title is drawn in red and leaves it selected */
}
static int32_t f_load(void *ctx, const char *name) { (void)ctx; (void)name; return 0; }
static int32_t f_key(void *ctx) { (void)ctx; return 0; }
static void f_sound(void *ctx, int32_t sound) { (void)ctx, (void)sound; }
static void f_move_to(void *ctx, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; }
static void f_fade_in(void *ctx, int32_t first, int32_t count, const uint8_t *rgb)
{
    (void)ctx, (void)first, (void)count, (void)rgb;
}
static void f_fade_out(void *ctx, int32_t first, int32_t count) { (void)ctx, (void)first, (void)count; }
static void f_free(void *ctx, int32_t bank) { (void)ctx, (void)bank; }
static void f_blit(void *ctx, const uint8_t *shape) { (void)ctx, (void)shape; }
static void f_select(void *ctx, int32_t picture) { (void)ctx, (void)picture; }
static void f_text_select(void *ctx, int32_t style) { (void)ctx; cur_style = style; }
static void f_palette_write(void *ctx, int32_t first, int32_t count, const uint8_t *rgb)
{
    (void)ctx, (void)first, (void)count, (void)rgb;
}
static int32_t f_in_rect(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1)
{
    (void)ctx, (void)x0, (void)x1, (void)y0, (void)y1;
    return 0;
}
static void f_pointer_mark(void *ctx, DialogPointer *p) { (void)ctx, (void)p; }
static void f_track_music(void *ctx, const char *name) { (void)ctx, (void)name; }
static void f_best_totals(void *ctx, int32_t row, int32_t top) { (void)ctx, (void)row, (void)top; }
static void f_blit_word(void *ctx, int32_t shape) { (void)ctx, (void)shape; }
static void f_results_order(void *ctx) { (void)ctx; }
static int32_t f_lap_times(void *ctx, int32_t record, int32_t tune) { (void)ctx, (void)record, (void)tune; return 0; }
static int32_t f_deadline(void *ctx) { (void)ctx; return 1; }

/* the screens' ops: nothing but the text is recorded; the deadline ends each screen after its first draw */
static ResultsOps fake_ops(void)
{
    ResultsOps ops;
    memset(&ops, 0, sizeof ops);
    ops.title_text = f_title_text;
    ops.records = (int32_t (*)(void *))f_zero;
    ops.flush = (void (*)(void *))f_nothing;
    ops.pointer_move_to = f_move_to;
    ops.load_art = f_load;
    ops.load_inverse = f_load;
    ops.music_feed = (void (*)(void *))f_nothing;
    ops.shape = f_shape;
    ops.fade_in = f_fade_in;
    ops.text_styles = (void (*)(void *))f_nothing;
    ops.pointer_poll = (void (*)(void *))f_nothing;
    ops.pointer_in_rect = f_in_rect;
    ops.select = f_select;
    ops.blit = f_blit;
    ops.text_select = f_text_select;
    ops.text_at = f_text_at;
    ops.text_fit = f_text_fit;
    ops.band_text = band_on ? f_band_text : NULL;
    ops.small_text = f_small_text;
    ops.small_width = f_small_width;
    ops.small_ink = f_small_ink;
    ops.time_text = f_time_text;
    ops.average_text = f_average_text;
    ops.speed_text = f_speed_text;
    ops.palette_write = f_palette_write;
    ops.pointer_draw = (void (*)(void *))f_nothing;
    ops.select_default = (void (*)(void *))f_nothing;
    ops.pointer_hide = (void (*)(void *))f_nothing;
    ops.lock = (void (*)(void *))f_nothing;
    ops.blit_word = f_blit_word;
    ops.unlock = (void (*)(void *))f_nothing;
    ops.flip = (void (*)(void *))f_nothing;
    ops.pointer_show = (void (*)(void *))f_nothing;
    ops.pointer_mark = f_pointer_mark;
    ops.pointer_buttons = f_zero;
    ops.track_music = f_track_music;
    ops.track_play = (void (*)(void *))f_nothing;
    ops.delay = f_sound;
    ops.sound = f_sound;
    ops.ticks = f_zero;
    ops.pointer_activate_if_moved = (void (*)(void *))f_nothing;
    ops.key = f_key;
    ops.pointer_click = (void (*)(void *))f_nothing;
    ops.pointer_off = (void (*)(void *))f_nothing;
    ops.music_service = (void (*)(void *))f_nothing;
    ops.deadline_passed = f_deadline;
    ops.track_stop = (void (*)(void *))f_nothing;
    ops.music_free = (void (*)(void *))f_nothing;
    ops.fade_out = f_fade_out;
    ops.free = f_free;
    ops.free_inverse = (void (*)(void *))f_nothing;
    ops.blit_masked = f_blit;
    ops.totals = f_zero;
    ops.top_record = f_zero;
    ops.leads = f_zero;
    ops.best_totals = f_best_totals;
    ops.lap_record = f_zero;
    ops.results_order = f_results_order;
    ops.lap_times = f_lap_times;
    return ops;
}

static const char *const CAR_NAMES[RESULTS_CARS] = { "RX-7", "NSX", "SUPRA", "911", "ZR-1", "VIPER",
                                                     "512TR", "DIABLO", "PACK", "CLOCK", "CLASS", "WARRIOR" };

/* a time trial on City's first segment, the segment's record and top speed set by a cheats race (the marks in slots
 * the records route writes), the best row on the table (laps choice 0) */
enum { TRACK_WORD = 0x95, SEGMENT_WORD = 0x93, DIFFICULTY_WORD = 0xb3, GAME_RACED = 0x5ba };

static void setup_inputs(ResultsInputs *in, uint8_t *game, uint8_t *image, const ResultsMarks *marks)
{
    static const int16_t dropped[2] = { 0, 0 };
    memset(in, 0, sizeof *in);
    memset(game, 0, RESULTS_GAME);
    memset(image, 0, RESULTS_IMAGE);
    game[GAME_RACED] = 1;
    image[SEGMENT_WORD] = 1;
    in->game = game, in->image = image, in->dropped = dropped, in->player = 0, in->car_names = CAR_NAMES;
    in->screen = 0, in->screen_shape = 0, in->marks = marks;
    in->place = 0, in->rival_place = 1, in->rival = 1;
    in->finish = NULL;
}

static void reset(void)
{
    memset(&drawn, 0, sizeof drawn);
    rust_tag_asked = 0;
}

static int found(const char *text, int32_t x, int32_t y)
{
    for (int i = 0; i < drawn.count; i++)
        if (strcmp(drawn.text[i], text) == 0 && drawn.x[i] == x && drawn.y[i] == y) return 1;
    return 0;
}

static int any_text(const char *text)
{
    for (int i = 0; i < drawn.count; i++)
        if (strcmp(drawn.text[i], text) == 0) return 1;
    return 0;
}

static int any_with_suffix(const char *suffix)
{
    for (int i = 0; i < drawn.count; i++) {
        const size_t n = strlen(drawn.text[i]), m = strlen(suffix);
        if (n >= m && strcmp(drawn.text[i] + n - m, suffix) == 0) return 1;
    }
    return 0;
}

static void run_segment(const ResultsMarks *marks)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    setup_inputs(&in, game, image, marks);
    memset(&p, 0, sizeof p);
    reset();
    results_screen(0, &in, &st, &p, &ops);
}

static void test_segment_normal_table_is_unchanged(void)
{
    run_segment(NULL);
    CHECK(any_text("Best Time"));
    CHECK(!any_with_suffix("(cheats)"));
    CHECK(!found(" (cheats)", TITLE_X, TITLE_BEST_Y));
    CHECK(!found("N", X_MARKS, Y_SEGMENT));
    CHECK(!any_text("(CHEATS)"));
}

/* the "(CHEATS)" mark sits in the header band, right of the Road & Track logo, on every segment screen of a race with
 * cheats (the table's marks or not) */
static void test_segment_cheats_banner_on_any_cheats_race(void)
{
    static uint8_t slots[RECORDS_MARK_SLOTS];
    ResultsMarks marks = { slots, 0, NULL, NULL };
    memset(slots, 0, sizeof slots);
    run_segment(&marks);
    CHECK(found("(CHEATS)", CHEATS_BANNER_X, CHEATS_BANNER_Y));
}

/* the segment's top speed row is the segment's own record (SLOT_SPEED_SEGMENT), not the circuit's top (SLOT_TOP) */
static void test_segment_speed_row_marks_come_from_its_own_slot(void)
{
    static uint8_t slots[RECORDS_MARK_SLOTS];
    ResultsMarks marks = { slots, 0, NULL, NULL };
    memset(slots, 0, sizeof slots);
    slots[SLOT_TOP] = EXTRAS_MARK_TURBO;
    run_segment(&marks);
    CHECK(!found("T", X_MARKS, Y_TOP));
    memset(slots, 0, sizeof slots);
    slots[SLOT_SPEED_SEGMENT + 0] = EXTRAS_MARK_TURBO;
    run_segment(&marks);
    CHECK(found("T", X_MARKS, Y_TOP));
}

static void test_segment_cheats_title_and_marks(void)
{
    static uint8_t slots[RECORDS_MARK_SLOTS];
    ResultsMarks marks = { slots, 0, NULL, NULL };
    memset(slots, 0, sizeof slots);
    slots[SLOT_SEGMENT + 0] = EXTRAS_MARK_NITRO;
    slots[SLOT_SPEED_SEGMENT + 0] = EXTRAS_MARK_TURBO | EXTRAS_MARK_WARRIOR;
    slots[records_slot_totals(0, 0, 0)] = EXTRAS_MARK_EXPLODE;
    run_segment(&marks);
    CHECK(any_text("Best Time (c)"));
    CHECK(found("Best Time (c)", BEST_LEFT, Y_HEAD));
    CHECK(!found(" (cheats)", TITLE_X, TITLE_BEST_Y));   /* the header and the rows mark the table, not the art titles */
    CHECK(!found(" (cheats)", TITLE_X, TITLE_TOP_Y));
    CHECK(found("N", X_MARKS, Y_SEGMENT));
    CHECK(found("TW", X_MARKS, Y_TOP));
    CHECK(found("(CHEATS)", CHEATS_BANNER_X, CHEATS_BANNER_Y));
}

static void test_segment_no_mark_when_slot_is_clear(void)
{
    static uint8_t slots[RECORDS_MARK_SLOTS];
    ResultsMarks marks = { slots, 0, NULL, NULL };
    memset(slots, 0, sizeof slots);
    run_segment(&marks);
    CHECK(any_text("Best Time (c)"));
    CHECK(!found("N", X_MARKS, Y_SEGMENT));
    CHECK(!found("TW", X_MARKS, Y_TOP));
}

static void test_best_totals_marks_each_row(void)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    static uint8_t slots[RECORDS_MARK_SLOTS];
    ResultsMarks marks = { slots, 0, NULL, NULL };
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    memset(slots, 0, sizeof slots);
    slots[records_slot_totals(0, 0, 3)] = EXTRAS_MARK_NITRO;
    slots[SLOT_TOP] = EXTRAS_MARK_TURBO;
    setup_inputs(&in, game, image, &marks);
    memset(&p, 0, sizeof p);
    reset();
    best_totals_screen(0, 0, &in, &st, &p, &ops);
    CHECK(!any_with_suffix("(cheats)"));
    CHECK(found("N", X_MARKS, ROW_STEP * 3 + ROW_Y));
    CHECK(found("T", X_MARKS, Y_TRACK_TOP));
    CHECK(!found("E", X_MARKS, ROW_Y));
}

static void test_best_totals_normal_table_has_no_marks(void)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    setup_inputs(&in, game, image, NULL);
    memset(&p, 0, sizeof p);
    reset();
    best_totals_screen(0, 0, &in, &st, &p, &ops);
    CHECK(!any_with_suffix("(cheats)"));
    CHECK(!found("N", X_MARKS, ROW_Y));
}

static void test_track_results_header_and_best_row(void)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    static uint8_t slots[RECORDS_MARK_SLOTS];
    ResultsMarks marks = { slots, 0, NULL, NULL };
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    memset(slots, 0, sizeof slots);
    slots[records_slot_totals(0, 0, 0)] = EXTRAS_MARK_WARRIOR;
    setup_inputs(&in, game, image, &marks);
    memset(&p, 0, sizeof p);
    reset();
    track_results_screen(0, &in, &st, &p, &ops);
    CHECK(any_text("Best Time (c)"));
    CHECK(found("W", X_MARKS, Y_BEST_ROW));
    CHECK(found("(CHEATS)", CHEATS_BANNER_X, CHEATS_BANNER_Y));
}

static void test_track_results_normal_table_has_no_marks(void)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    setup_inputs(&in, game, image, NULL);
    memset(&p, 0, sizeof p);
    reset();
    track_results_screen(0, &in, &st, &p, &ops);
    CHECK(any_text("Best Time"));
    CHECK(!any_with_suffix("(cheats)"));
    CHECK(!any_text("(CHEATS)"));
}

static void test_circuit_results_header_and_best_row(void)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    static uint8_t slots[RECORDS_MARK_SLOTS];
    ResultsMarks marks = { slots, 1, NULL, NULL };
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    memset(slots, 0, sizeof slots);
    slots[records_slot_totals(3, 1, 0)] = EXTRAS_MARK_NITRO | EXTRAS_MARK_EXPLODE;
    setup_inputs(&in, game, image, &marks);
    image[TRACK_WORD] = 3, image[DIFFICULTY_WORD] = 1;
    memset(&p, 0, sizeof p);
    reset();
    circuit_results_screen(0, &in, &st, &p, &ops);
    CHECK(any_text("Best Time (c)"));
    CHECK(found("NE", X_MARKS, Y_BEST_ROW));
    CHECK(found("(CHEATS)", CHEATS_BANNER_X, CHEATS_BANNER_Y));
}

static void test_circuit_results_normal_table_has_no_banner(void)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    setup_inputs(&in, game, image, NULL);
    image[TRACK_WORD] = 3;
    memset(&p, 0, sizeof p);
    reset();
    circuit_results_screen(0, &in, &st, &p, &ops);
    CHECK(!any_text("(CHEATS)"));
}

static void test_best_totals_banner_on_cheats_race(void)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    static uint8_t slots[RECORDS_MARK_SLOTS];
    ResultsMarks marks = { slots, 0, NULL, NULL };
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    memset(slots, 0, sizeof slots);
    setup_inputs(&in, game, image, &marks);
    memset(&p, 0, sizeof p);
    reset();
    best_totals_screen(0, 0, &in, &st, &p, &ops);
    CHECK(found("(CHEATS)", CHEATS_BANNER_X, CHEATS_BANNER_Y));
    setup_inputs(&in, game, image, NULL);
    reset();
    best_totals_screen(0, 0, &in, &st, &p, &ops);
    CHECK(!any_text("(CHEATS)"));
}

/* the lap times page of a race with cheats has the banner too; the page of a normal race has none */
static void test_lap_times_banner_follows_cheats(void)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    static uint8_t slots[RECORDS_MARK_SLOTS];
    ResultsMarks marks = { slots, 0, NULL, NULL };
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    memset(slots, 0, sizeof slots);
    setup_inputs(&in, game, image, &marks);
    memset(&p, 0, sizeof p);
    reset();
    lap_times_screen(0, 0, &in, &st, &p, &ops);
    CHECK(found("(CHEATS)", CHEATS_BANNER_X, CHEATS_BANNER_Y));
    setup_inputs(&in, game, image, NULL);
    reset();
    lap_times_screen(0, 0, &in, &st, &p, &ops);
    CHECK(!any_text("(CHEATS)"));
}

/* Restomod's results name the race's table under the header; without a line (Stock, Restored) nothing is there */
static void test_the_table_line(void)
{
    static uint8_t slots[RECORDS_MARK_SLOTS];
    memset(slots, 0, sizeof slots);
    ResultsMarks marks = { slots, 0, "MIRROR - NO CHEATS - 6 LAPS", NULL };
    run_segment(&marks);
    CHECK(found("MIRROR - NO CHEATS - 6 LAPS", RESULTS_LINE_X, RESULTS_LINE_Y));
    marks.line = NULL;
    run_segment(&marks);
    CHECK(!any_text("MIRROR - NO CHEATS - 6 LAPS"));
}

/* the band right of the logo: the line alone with its middle on the band's, never wider than its room to the right margin; the lap
 * times page as the segment's. port (2026-11-16): a cheats table's line says CHEATS, so no "(CHEATS)" over it */
static void test_the_line_is_in_the_logo_band(void)
{
    static uint8_t slots[RECORDS_MARK_SLOTS];
    memset(slots, 0, sizeof slots);
    band_on = 1;
    ResultsMarks marks = { NULL, 0, "NORMAL - NO CHEATS - 1 LAP", NULL };
    run_segment(&marks);
    CHECK(found("NORMAL - NO CHEATS - 1 LAP", RESULTS_BAND_X, RESULTS_BAND_MID));
    CHECK(!any_text("(CHEATS)"));
    CHECK(RESULTS_BAND_X + band_room <= 640 - 6);
    slots[0] = 1;
    marks.slots = slots, marks.line = "MIRROR - CHEATS - 8 LAPS";
    run_segment(&marks);
    CHECK(!any_text("(CHEATS)"));
    CHECK(found("MIRROR - CHEATS - 8 LAPS", RESULTS_BAND_X, RESULTS_BAND_MID));
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    setup_inputs(&in, game, image, &marks);
    memset(&p, 0, sizeof p);
    reset();
    lap_times_screen(0, 0, &in, &st, &p, &ops);
    CHECK(found("MIRROR - CHEATS - 8 LAPS", RESULTS_BAND_X, RESULTS_BAND_MID));
    CHECK(!any_text("(CHEATS)"));
    band_on = 0;
    /* without the band op, the same: the line, no banner */
    run_segment(&marks);
    CHECK(found("MIRROR - CHEATS - 8 LAPS", RESULTS_LINE_X, RESULTS_LINE_Y));
    CHECK(!any_text("(CHEATS)"));
}


/* Restomod's empty rows (race_records_row_empty: no name, the longest time, car 0, gearbox 0, the set word 0) are not drawn on
 * any screen: no time, no car, no marks; a row with a record is. Stock and Restored (no table line) draw every row as before. */
enum { ROW_SET = 0x17, BLOCK_BYTES = 0xa6b, BEST_AT = 0x19f, TOP_AT = 0x631, SEG_TIME_AT = 0xb5, SEG_SPEED_AT = 0x12a,
       Y_LAP_RECORD = 0x144, Y_RIGHT_CAR = 0x6e, Y_RIGHT_TOTAL = 0x9d, MARK_COLUMN = 0x23f };
static const char *const LINE = "REVERSE - NO CHEATS - 2 LAPS";

static void row_set(uint8_t *image, int at) { image[at + ROW_SET] = 1; }

static int drawn_at_y(int32_t y)
{
    for (int i = 0; i < drawn.count; i++)
        if (drawn.y[i] == y) return 1;
    return 0;
}

typedef void (*Screen)(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops);
static void s_circuit(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops) { circuit_results_screen(0, in, st, p, ops); }
static void s_track(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops) { track_results_screen(0, in, st, p, ops); }
static void s_segment(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops) { results_screen(0, in, st, p, ops); }
static void s_totals(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops) { best_totals_screen(0, 0, in, st, p, ops); }
static void s_laps(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops) { lap_times_screen(0, 0, in, st, p, ops); }

/* the screen run on `track` with an empty table (the set words in `set`, NULL none), a DNF when `dnf` */
static const RecordMarks *row_conds;   /* the marks' conditions run_rows gives (NULL none) */
static void run_rows(Screen screen, int track, const char *line, const int *set, int n, int dnf)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    static ResultsMarks marks;
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    marks.slots = NULL, marks.choice = 0, marks.line = line, marks.conds = row_conds;
    setup_inputs(&in, game, image, &marks);
    image[TRACK_WORD] = (uint8_t)track;
    if (dnf) game[GAME_RACED] = 0;
    for (int i = 0; i < n; i++) row_set(image, BLOCK_BYTES * track + set[i]);
    memset(&p, 0, sizeof p);
    reset();
    cur_style = 0, red_drawn = 0;
    screen(&in, &st, &p, &ops);
}

static void test_restomod_empty_rows_are_blank_after_a_dnf(void)
{
    run_rows(s_circuit, 3, LINE, NULL, 0, 1);
    CHECK(any_text("DNF"));
    CHECK(!drawn_at_y(Y_BEST_ROW));      /* BEST TIME: no 596523:14.1, RX-7, t.t. */
    CHECK(!drawn_at_y(Y_TRACK_TOP));     /* TOP SPEED: no N/A, RX-7, t.t. */
    CHECK(!found("RX-7", BEST_LEFT, Y_RIGHT_CAR));   /* the Best Time column: no car, no time */
    CHECK(!found("t", BEST_LEFT, Y_RIGHT_TOTAL));
    CHECK(any_text("Best Time"));
    run_rows(s_track, 0, LINE, NULL, 0, 1);
    CHECK(!drawn_at_y(Y_BEST_ROW));
    CHECK(!drawn_at_y(Y_TRACK_TOP));
    CHECK(!found("RX-7", BEST_LEFT, Y_RIGHT_CAR));
    CHECK(!found("t", BEST_LEFT, Y_RIGHT_TOTAL));
    run_rows(s_segment, 0, LINE, NULL, 0, 1);
    CHECK(!drawn_at_y(Y_SEGMENT));
    CHECK(!drawn_at_y(Y_TOP));
    run_rows(s_laps, 3, LINE, NULL, 0, 1);
    CHECK(!drawn_at_y(Y_LAP_RECORD));
}

static void test_restomod_set_rows_are_drawn(void)
{
    const int circuit[2] = { BEST_AT, TOP_AT }, segment[2] = { SEG_TIME_AT, SEG_SPEED_AT }, lap[1] = { SEG_TIME_AT };
    run_rows(s_circuit, 3, LINE, circuit, 2, 0);
    CHECK(found("t", LEFT_TIME, Y_BEST_ROW) && found("RX-7", BEST_LEFT, Y_BEST_ROW) && found("t.t.", MARK_COLUMN, Y_BEST_ROW));
    CHECK(found("s", LEFT_TIME, Y_TRACK_TOP) && found("RX-7", BEST_LEFT, Y_TRACK_TOP));
    CHECK(found("RX-7", BEST_LEFT, Y_RIGHT_CAR) && found("t", BEST_LEFT, Y_RIGHT_TOTAL));
    run_rows(s_track, 0, LINE, circuit, 2, 0);
    CHECK(found("t", LEFT_TIME, Y_BEST_ROW) && found("s", LEFT_TIME, Y_TRACK_TOP));
    CHECK(found("RX-7", BEST_LEFT, Y_RIGHT_CAR));
    run_rows(s_segment, 0, LINE, segment, 2, 0);
    CHECK(found("t", LEFT_TIME, Y_SEGMENT) && found("s", LEFT_TIME, Y_TOP));
    run_rows(s_laps, 3, LINE, lap, 1, 0);
    CHECK(found("t", LEFT_TIME, Y_LAP_RECORD) && found("RX-7", BEST_LEFT, Y_LAP_RECORD));
}

/* Best Times after a finish: the one record's row is drawn, the nine empty ones are not, nor the empty top speed */
static void test_restomod_best_totals_draw_only_records(void)
{
    const int first[1] = { BEST_AT };
    run_rows(s_totals, 3, LINE, first, 1, 0);
    CHECK(found("t", LEFT_TIME, ROW_Y) && found("RX-7", BEST_LEFT, ROW_Y) && found("t.t.", MARK_COLUMN, ROW_Y));
    for (int i = 1; i < 10; i++) CHECK(!drawn_at_y(ROW_STEP * i + ROW_Y));
    CHECK(!drawn_at_y(Y_TRACK_TOP));
}

/* Stock and Restored: the original's rows are all drawn, set word or not */
static void test_original_rows_are_all_drawn(void)
{
    run_rows(s_totals, 3, NULL, NULL, 0, 0);
    for (int i = 0; i < 10; i++) CHECK(found("t", LEFT_TIME, ROW_STEP * i + ROW_Y) && found("RX-7", BEST_LEFT, ROW_STEP * i + ROW_Y));
    CHECK(found("s", LEFT_TIME, Y_TRACK_TOP));
    run_rows(s_circuit, 3, NULL, NULL, 0, 1);
    CHECK(found("t", LEFT_TIME, Y_BEST_ROW) && found("s", LEFT_TIME, Y_TRACK_TOP) && found("RX-7", BEST_LEFT, Y_RIGHT_CAR));
    run_rows(s_track, 0, NULL, NULL, 0, 1);
    CHECK(found("t", LEFT_TIME, Y_BEST_ROW) && found("s", LEFT_TIME, Y_TRACK_TOP));
    run_rows(s_segment, 0, NULL, NULL, 0, 1);
    CHECK(found("t", LEFT_TIME, Y_SEGMENT) && found("s", LEFT_TIME, Y_TOP));
    run_rows(s_laps, 3, NULL, NULL, 0, 1);
    CHECK(found("t", LEFT_TIME, Y_LAP_RECORD));
}

/* Restomod's results show each record's conditions as Best Times does (record_conditions_draw): a small block of two lines, the weather and
 * time over the difficulty's word, ending just left of the car's column and within the row's line; the speed's smaller. Empty rows show
 * none, nor do Stock and Restored. */
enum { COND_END_X = 0x1d6 - 6 };
static RecordMarks conds[RECORDS_MARK_SLOTS];

static int drawn_index(const char *text)
{
    for (int i = 0; i < drawn.count; i++)
        if (strcmp(drawn.text[i], text) == 0) return i;
    return -1;
}

/* the block `first` over `second` on the row at row_y, at num/den: its wider line ends on COND_END_X, the other centred on it, the two
 * RECORD_CONDITIONS_GAP rows apart (the fake font's capitals fill rows 4..18 at full size) */
static int found_block(const char *first, const char *second, int32_t row_y, int num, int den)
{
    const int a = drawn_index(first), b = drawn_index(second);
    if (a < 0 || b < 0) return 0;
    const int32_t w1 = (int32_t)strlen(first) * 16 * num / den, w2 = (int32_t)strlen(second) * 16 * num / den, wide = w1 > w2 ? w1 : w2;
    const int32_t top = 4 * num / den, bottom = 18 * num / den;
    const int32_t middle = ((drawn.y[a] + top) + (drawn.y[b] + bottom)) / 2;
    return drawn.x[a] == COND_END_X - wide + (wide - w1) / 2 && drawn.x[b] == COND_END_X - wide + (wide - w2) / 2 &&
           (drawn.y[b] + top) - (drawn.y[a] + bottom) == RECORD_CONDITIONS_GAP && middle >= row_y + 10 && middle <= row_y + 12;
}

static void set_conds(void)
{
    memset(conds, 0, sizeof conds);
    conds[records_slot_totals(3, 0, 0)] = race_records_conditions_of(2, 0, 0, 2, 1, 1, 1);   /* RAIN DUSK / EASY (a stage's first total
                                                                                              * is the same slot: FOG DAY below) */
    conds[SLOT_TOP] = race_records_conditions_of(0, 1, 0, 3, 2, 2, 2);                       /* SNOW NGT / HARD */
    conds[SLOT_SEGMENT] = race_records_conditions_of(3, 0, 0, 2, 0, 0, 0);                   /* STRM DUSK / ORIGINAL */
    conds[SLOT_SPEED_SEGMENT] = race_records_conditions_of(0, 0, 1, 0, 0, 1, 2);             /* WET DAY / MIXED */
    row_conds = conds;
}

static void test_restomod_results_show_record_conditions(void)
{
    const int circuit[2] = { BEST_AT, TOP_AT }, segment[2] = { SEG_TIME_AT, SEG_SPEED_AT };
    set_conds();
    run_rows(s_circuit, 3, LINE, circuit, 2, 0);
    CHECK(found_block("RAIN DUSK", "EASY", Y_BEST_ROW, 1, 2));
    CHECK(found_block("SNOW NGT", "HARD", Y_TRACK_TOP, 2, 5));
    conds[records_slot_totals(0, 0, 0)] = race_records_conditions_of(1, 0, 0, 0, 0, 0, 0);   /* FOG DAY / ORIGINAL */
    run_rows(s_track, 0, LINE, circuit, 2, 0);
    CHECK(found_block("FOG DAY", "ORIGINAL", Y_BEST_ROW, 1, 2));
    CHECK(found_block("SNOW NGT", "HARD", Y_TRACK_TOP, 2, 5));
    set_conds();
    run_rows(s_segment, 0, LINE, segment, 2, 0);
    CHECK(found_block("STRM DUSK", "ORIGINAL", Y_SEGMENT, 1, 2));
    CHECK(found_block("WET DAY", "MIXED", Y_TOP, 2, 5));
    run_rows(s_circuit, 3, LINE, NULL, 0, 1);   /* empty rows: nothing */
    CHECK(drawn_index("RAIN DUSK") < 0 && drawn_index("SNOW NGT") < 0 && drawn_index("-") < 0);
    run_rows(s_circuit, 3, NULL, circuit, 2, 0);   /* Stock, Restored: no conditions */
    CHECK(drawn_index("RAIN DUSK") < 0 && drawn_index("SNOW NGT") < 0);
    run_rows(s_segment, 0, NULL, segment, 2, 0);
    CHECK(drawn_index("STRM DUSK") < 0 && drawn_index("WET DAY") < 0);
    row_conds = NULL;
}

/* port (2026-11-16): with the table line (Restomod) a row's cheats are words in the conditions' style, centred in the gap
 * between the name and the time, not the letters; the Warrior's never. Without the line (Stock, Restored) the letters as before */
static void test_the_cheats_are_words_with_the_line(void)
{
    static uint8_t slots[RECORDS_MARK_SLOTS];
    memset(slots, 0, sizeof slots);
    slots[SLOT_SEGMENT + 0] = EXTRAS_MARK_LUNAR;
    slots[SLOT_SPEED_SEGMENT + 0] = EXTRAS_MARK_TURBO | EXTRAS_MARK_WARRIOR;
    slots[records_slot_totals(0, 0, 0)] = EXTRAS_MARK_WARRIOR;
    static ResultsMarks marks;
    marks.slots = slots, marks.choice = 0, marks.line = "NORMAL - CHEATS", marks.conds = NULL;
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    setup_inputs(&in, game, image, &marks);
    row_set(image, SEG_TIME_AT), row_set(image, SEG_SPEED_AT);   /* track 0's segment 1: rows with records */
    memset(&p, 0, sizeof p);
    reset();
    results_screen(0, &in, &st, &p, &ops);
    CHECK(any_text("LUNAR") && any_text("TURBO"));
    CHECK(!any_text("L") && !any_text("TW") && !any_text("W"));
    CHECK(!any_text("WARRIOR"));
    for (int i = 0; i < drawn.count; i++)
        if (strcmp(drawn.text[i], "LUNAR") == 0 || strcmp(drawn.text[i], "TURBO") == 0) {
            const int32_t width = f_small_width(NULL, drawn.text[i], 1, 2);
            CHECK(drawn.x[i] == RESULTS_TAGS_CENTRE - width / 2);
            CHECK(drawn.x[i] >= 207 + 4 && drawn.x[i] + width <= 305 - 4);   /* clear of the name and of the time */
        }
    marks.line = NULL;
    reset();
    results_screen(0, &in, &st, &p, &ops);
    CHECK(found("L", X_MARKS, Y_SEGMENT));
    CHECK(!any_text("LUNAR"));
}

/* port (2026-12-23): what the settings changed in the race's field is words in the same place, beside the cheats' when both */
static void test_the_field_is_words_with_the_line(void)
{
    static uint8_t slots[RECORDS_MARK_SLOTS];
    static RecordMarks noted[RECORDS_MARK_SLOTS];
    memset(slots, 0, sizeof slots), memset(noted, 0, sizeof noted);
    const RecordMarks plain = race_records_conditions_of(0, 0, 0, 0, 1, 1, 1);
    noted[SLOT_SEGMENT + 0] = race_records_field_noted(plain, RECORD_POLICE_PURSUIT, RECORD_TRAFFIC_ORIGINAL);
    noted[SLOT_SPEED_SEGMENT + 0] = race_records_field_noted(plain, RECORD_POLICE_OFF, RECORD_TRAFFIC_NONE);
    slots[SLOT_SPEED_SEGMENT + 0] = EXTRAS_MARK_LUNAR;
    static ResultsMarks marks;
    marks.slots = slots, marks.choice = 0, marks.line = "NORMAL", marks.conds = noted;
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    setup_inputs(&in, game, image, &marks);
    row_set(image, SEG_TIME_AT), row_set(image, SEG_SPEED_AT);
    memset(&p, 0, sizeof p);
    reset();
    results_screen(0, &in, &st, &p, &ops);
    const int alone = drawn_index("PURSUIT"), lunar = drawn_index("LUNAR"), police = drawn_index("NO COPS"), cars = drawn_index("NO CARS");
    CHECK(alone >= 0 && lunar >= 0 && police >= 0 && cars >= 0);
    if (alone < 0 || lunar < 0 || police < 0 || cars < 0) return;
    CHECK(drawn.x[alone] == RESULTS_TAGS_CENTRE - f_small_width(NULL, "PURSUIT", 1, 2) / 2);
    CHECK(drawn.x[police] == drawn.x[cars] && drawn.x[police] > drawn.x[lunar]);
    CHECK(drawn.x[lunar] >= 207 + 4);
    CHECK(drawn.x[police] + f_small_width(NULL, "NO COPS", 2, 5) <= 305 - 4);
}

/* an added track (menu number 16..79) has no block in the original's image: every screen draws on an empty one and reads nothing past it */
static void test_added_track_reads_no_block(void)
{
    static const int TRACKS[] = { 9, 16, 79 };
    static const Screen SCREENS[] = { s_circuit, s_track, s_segment, s_totals, s_laps };
    for (size_t t = 0; t < sizeof TRACKS / sizeof TRACKS[0]; t++)
        for (size_t k = 0; k < sizeof SCREENS / sizeof SCREENS[0]; k++) run_rows(SCREENS[k], TRACKS[t], NULL, NULL, 0, 0);
}

/* dep59 step 5, T7e: an added track has no tag art: the screens put its name where the tag is (under the logo, left), the stock tracks' none */
static void test_added_track_shows_its_name(void)
{
    TrackPiece piece;
    memset(&piece, 0, sizeof piece);
    snprintf(piece.id, sizeof piece.id, "dune"), snprintf(piece.name, sizeof piece.name, "Dune Run"), snprintf(piece.stem, sizeof piece.stem, "ZZA");
    piece.spec.kind = TRACK_KIND_STAGE, piece.spec.segments = 1, piece.spec.times = TRACK_TIME_DAY, piece.fingerprint = 7;
    track_registry_clear();
    CHECK(track_registry_add(&piece, NULL, 0) == 16);
    static const Screen SCREENS[] = { s_track, s_segment, s_totals };
    for (size_t k = 0; k < sizeof SCREENS / sizeof SCREENS[0]; k++) {
        run_rows(SCREENS[k], 16, NULL, NULL, 0, 0);
        CHECK(found("Dune Run", 8, 0x46));
        run_rows(SCREENS[k], 0, NULL, NULL, 0, 0);
        CHECK(!any_text("Dune Run"));
    }
    run_rows(s_segment, 79, NULL, NULL, 0, 0);   /* no piece: no name, nothing read */
    CHECK(!any_text("Dune Run"));
    track_registry_clear();
}

/* dep59 Lunar (the port's title font): while the race's records are Lunar's, the circuit's results, Best Times and lap times say
 * "Lunar Springs Raceway" and do not draw Rusty's name art; any other race keeps the art and draws no title */
static void test_lunar_springs_has_its_own_title(void)
{
    static const Screen SCREENS[] = { s_circuit, s_totals, s_laps };
    for (size_t k = 0; k < sizeof SCREENS / sizeof SCREENS[0]; k++) {
        race_records_tracks_race_set(NULL);
        run_rows(SCREENS[k], 3, NULL, NULL, 0, 0);
        CHECK(!any_text("Lunar Springs Raceway"));
        CHECK(rust_tag_asked);
        race_records_tracks_race_set("lunar");
        run_rows(SCREENS[k], 3, NULL, NULL, 0, 0);
        CHECK(found("Lunar Springs Raceway", 8, 0x38));
        CHECK(!rust_tag_asked);
        run_rows(SCREENS[k], 3, LINE, NULL, 0, 0);   /* the line under the title is the other tracks' yellow, not the title's red */
        CHECK(!red_drawn);
        run_rows(SCREENS[k], 4, NULL, NULL, 0, 0);   /* another circuit under a stale id: its own art */
        CHECK(!any_text("Lunar Springs Raceway"));
        race_records_tracks_race_set(NULL);
    }
}

/* a race without cheats: the glue gives no slots (no table with cheats), only the table line and each row's conditions; the field's words are still drawn, and no "(CHEATS)" */
static void test_field_words_without_cheats(void)
{
    static RecordMarks conds[RECORDS_MARK_SLOTS];
    const int rows[2] = { SEG_TIME_AT, SEG_SPEED_AT };
    const int total[1] = { BEST_AT };
    memset(conds, 0, sizeof conds);
    conds[SLOT_SEGMENT + 0].weather = RECORD_MARK_KNOWN | (RECORD_POLICE_OFF << RECORD_WEATHER_POLICE_SHIFT);
    row_conds = conds;
    run_rows(s_segment, 0, LINE, rows, 2, 0);
    CHECK(any_text("NO COPS"));
    CHECK(!any_text("(CHEATS)"));
    /* the track's totals too (results_mark_total) */
    memset(conds, 0, sizeof conds);
    conds[records_slot_totals(0, 0, 0)].weather = RECORD_MARK_KNOWN;
    conds[records_slot_totals(0, 0, 0)].time = RECORD_TRAFFIC_NONE << RECORD_TIME_TRAFFIC_SHIFT;
    run_rows(s_totals, 0, LINE, total, 1, 0);
    CHECK(any_text("NO CARS"));
    row_conds = NULL;
}

int main(void)
{
    test_lunar_springs_has_its_own_title();
    test_added_track_shows_its_name();
    test_added_track_reads_no_block();
    test_restomod_results_show_record_conditions();
    test_restomod_empty_rows_are_blank_after_a_dnf();
    test_restomod_set_rows_are_drawn();
    test_restomod_best_totals_draw_only_records();
    test_original_rows_are_all_drawn();
    test_the_line_is_in_the_logo_band();
    test_the_cheats_are_words_with_the_line();
    test_the_field_is_words_with_the_line();
    test_the_table_line();
    test_segment_normal_table_is_unchanged();
    test_segment_cheats_title_and_marks();
    test_segment_no_mark_when_slot_is_clear();
    test_segment_cheats_banner_on_any_cheats_race();
    test_field_words_without_cheats();
    test_segment_speed_row_marks_come_from_its_own_slot();
    test_best_totals_marks_each_row();
    test_best_totals_normal_table_has_no_marks();
    test_track_results_header_and_best_row();
    test_track_results_normal_table_has_no_marks();
    test_circuit_results_header_and_best_row();
    test_circuit_results_normal_table_has_no_banner();
    test_best_totals_banner_on_cheats_race();
    test_lap_times_banner_follows_cheats();
    return TEST_REPORT();
}

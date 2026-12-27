/* Best Times' pages with Restomod's records (best_times_pages.c): every field a carousel (past its last value the first, before its
 * first the last), the keys' row through the strip and the footer (a stage has no laps), a new track's laps and page, and the short
 * words of a row's conditions. */
#include "game/frontend/best_times_pages.h"
#include "game/frontend/record_conditions.h"
#include "game/race/weather.h"
#include "game/sys/port_settings.h"
#include "game/sys/race_records.h"
#include "game/sys/race_records_tracks.h"
#include "game/sys/extras_marks.h"
#include "test.h"

#include "game/platform/platform.h"

#include <string.h>

uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return true;
}
void platform_free_file(uint8_t *data) { (void)data; }
bool platform_user_file_exists(const char *name)
{
    size_t size = 0;
    uint8_t *data = platform_read_user_file(name, &size);
    if (data != NULL) platform_free_file(data);
    return data != NULL;
}

enum { STAGE = 1, CIRCUIT = 3 };   /* Coastal (open road); Rusty Springs: its counts 4, 8, 16 */

/* the layout goes round all eight both ways */
static void test_the_layout_is_a_carousel(void)
{
    BestTimesPlus p;
    best_times_pages_open(&p, CIRCUIT, 0, 0, 0, 1);
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAYOUT_DOWN);
    CHECK_EQ_INT(p.layout, RACE_RECORDS_LAYOUTS - 1);
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAYOUT_UP);
    CHECK_EQ_INT(p.layout, 0);
    for (int i = 0; i < RACE_RECORDS_LAYOUTS; i++) best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAYOUT_UP);
    CHECK_EQ_INT(p.layout, 0);
}

/* the cheats: its word and both its arrows turn it over */
static void test_the_cheats_turn_over_from_every_item(void)
{
    BestTimesPlus p;
    best_times_pages_open(&p, CIRCUIT, 0, 0, 0, 1);
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_CHEATS_DOWN);
    CHECK_EQ_INT(p.cheats, 1);
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_CHEATS_DOWN);
    CHECK_EQ_INT(p.cheats, 0);
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_CHEATS_UP);
    CHECK_EQ_INT(p.cheats, 1);
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_CHEATS);
    CHECK_EQ_INT(p.cheats, 0);
}

/* the laps step through the track's own counts and those with a table, and wrap round both ends */
static void test_the_laps_are_a_carousel_of_the_counts_there_are(void)
{
    race_records_reset();
    (void)race_records_make(CIRCUIT, 0, 0, 7);
    (void)race_records_make(CIRCUIT, 0, 0, 30);
    BestTimesPlus p;
    best_times_pages_open(&p, CIRCUIT, 0, 0, 0, 0);
    CHECK_EQ_INT(p.laps, 4);   /* the menu's choice 0 */
    static const int UP[] = { 7, 8, 16, 30, 4 };
    for (int i = 0; i < 5; i++) {
        best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAPS_UP);
        CHECK_EQ_INT(p.laps, UP[i]);
    }
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAPS_DOWN);
    CHECK_EQ_INT(p.laps, 30);
    best_times_pages_open(&p, CIRCUIT, 0, 1, 0, 0);   /* the cheats tables have none of those: the track's own */
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAPS_DOWN);
    CHECK_EQ_INT(p.laps, 16);
    best_times_pages_open(&p, CIRCUIT, 0, 0, 12, 0);   /* laps=12 shown though no table has it */
    CHECK_EQ_INT(p.laps, 12);
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAPS_UP);
    CHECK_EQ_INT(p.laps, 16);
    race_records_reset();
}

/* dep59 L6: on Lunar's entry (`own` "lunar") the laps field steps through the counts of race_records_tracks2.dat's tables, not race_records.dat's */
static void test_lunars_laps_are_its_own(void)
{
    race_records_reset(), race_records_tracks_reset();
    (void)race_records_make(CIRCUIT, 0, 0, 30);                          /* Rusty rally's old Lunar times: not Lunar's now */
    (void)race_records_tracks_make("lunar", 0, 0, 7, "viper", NULL);
    (void)race_records_tracks_make("lunar", 0, 0, 12, "rx7", NULL);      /* another car's: joined */
    BestTimesPlus p;
    best_times_pages_open(&p, CIRCUIT, 0, 0, 0, 0);
    CHECK(p.own == NULL);                                                /* opened as the stock track: the screen says when it is Lunar's */
    p.own = "lunar";
    static const int UP[] = { 7, 8, 12, 16, 4 };
    for (int i = 0; i < 5; i++) {
        best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAPS_UP);
        CHECK_EQ_INT(p.laps, UP[i]);
    }
    p.own = NULL;
    best_times_pages_open(&p, CIRCUIT, 0, 0, 0, 0);
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAPS_UP);               /* Rusty's: its table 30, no Lunar's */
    CHECK_EQ_INT(p.laps, 8);
    best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAPS_UP), best_times_pages_act(&p, CIRCUIT, BEST_PAGES_LAPS_UP);
    CHECK_EQ_INT(p.laps, 30);
    race_records_reset(), race_records_tracks_reset();
}

/* the page wraps both ways, two a track */
static void test_the_page_is_a_carousel(void)
{
    BestTimesPlus p;
    CHECK_EQ_INT(best_times_pages_count(STAGE), 2);
    CHECK_EQ_INT(best_times_pages_count(CIRCUIT), 2);
    best_times_pages_open(&p, STAGE, 0, 0, 0, 0);
    best_times_pages_act(&p, STAGE, BEST_PAGES_PAGE_DOWN);
    CHECK_EQ_INT(p.page, 1);
    best_times_pages_act(&p, STAGE, BEST_PAGES_PAGE_UP);
    CHECK_EQ_INT(p.page, 0);
    best_times_pages_act(&p, STAGE, BEST_PAGES_PAGE_UP);
    best_times_pages_act(&p, STAGE, BEST_PAGES_PAGE_UP);
    CHECK_EQ_INT(p.page, 0);
}

/* the keys' row: down from the footer round to the layout, up from the layout round to the footer; a stage's skips the laps; Left and
 * Right step the row's field, nothing on the footer */
static void test_the_keys_row(void)
{
    BestTimesPlus p;
    best_times_pages_open(&p, CIRCUIT, 0, 0, 0, 1);
    CHECK_EQ_INT(p.focus, BEST_FOCUS_FOOTER);
    best_times_pages_focus(&p, CIRCUIT, 1);
    CHECK_EQ_INT(p.focus, BEST_FOCUS_LAYOUT);
    best_times_pages_focus(&p, CIRCUIT, -1);
    CHECK_EQ_INT(p.focus, BEST_FOCUS_FOOTER);
    best_times_pages_focus(&p, CIRCUIT, -1);
    CHECK_EQ_INT(p.focus, BEST_FOCUS_PAGE);
    best_times_pages_focus(&p, CIRCUIT, -1);
    CHECK_EQ_INT(p.focus, BEST_FOCUS_LAPS);
    best_times_pages_step(&p, CIRCUIT, 1);
    CHECK_EQ_INT(p.laps, 16);
    best_times_pages_focus(&p, CIRCUIT, -1);
    best_times_pages_step(&p, CIRCUIT, -1);
    CHECK_EQ_INT(p.cheats, 1);
    best_times_pages_focus(&p, CIRCUIT, -1);
    best_times_pages_step(&p, CIRCUIT, -1);
    CHECK_EQ_INT(p.layout, RACE_RECORDS_LAYOUTS - 1);
    best_times_pages_open(&p, STAGE, 0, 0, 0, 1);
    best_times_pages_focus(&p, STAGE, -1);
    best_times_pages_focus(&p, STAGE, -1);
    CHECK_EQ_INT(p.focus, BEST_FOCUS_CHEATS);   /* over the laps */
    CHECK_EQ_INT(p.laps, 0);
    p.focus = BEST_FOCUS_FOOTER;
    const BestTimesPlus before = p;
    best_times_pages_step(&p, STAGE, 1);
    CHECK(memcmp(&p, &before, sizeof p) == 0);
}

/* another track: a stage has no laps, a circuit takes the menu's (or laps=N's); the keys leave a laps row a stage lacks */
static void test_another_track(void)
{
    BestTimesPlus p;
    best_times_pages_open(&p, CIRCUIT, 0, 0, 0, 2);
    CHECK_EQ_INT(p.laps, 16);
    p.focus = BEST_FOCUS_LAPS;
    best_times_pages_track(&p, STAGE, 0, 2);
    CHECK_EQ_INT(p.laps, 0);
    CHECK_EQ_INT(p.focus, BEST_FOCUS_PAGE);
    best_times_pages_track(&p, CIRCUIT, 9, 2);
    CHECK_EQ_INT(p.laps, 9);
}

/* the block's words: weather (snow and the wet grip over the sky) and time on the first line, the difficulty's word on the second (MIXED
 * when the axes differ), "-" and nothing for an imported row */
static void check_lines(RecordMarks m, const char *first, const char *second)
{
    char a[16], b[16];
    record_conditions_lines(m, a, b, sizeof a);
    CHECK(strcmp(a, first) == 0);
    CHECK(strcmp(b, second) == 0);
}

static void test_the_conditions_words(void)
{
    check_lines(race_records_conditions_of(WEATHER_RAIN, 0, 0, LIGHT_TIME_DUSK, 2, 2, 2), "RAIN DUSK", "HARD");
    check_lines(race_records_conditions_of(WEATHER_CLEAR, 0, 0, LIGHT_TIME_DAY, 0, 0, 0), "CLR DAY", "ORIGINAL");
    check_lines(race_records_conditions_of(WEATHER_CLEAR, 1, 0, LIGHT_TIME_NIGHT, 1, 1, 1), "SNOW NGT", "EASY");
    check_lines(race_records_conditions_of(WEATHER_FOG, 0, 1, LIGHT_TIME_DAWN, 0, 1, 2), "WET DAWN", "MIXED");
    check_lines(race_records_conditions_of(WEATHER_STORM, 0, 0, LIGHT_TIME_DUSK, 0, 0, 0), "STRM DUSK", "ORIGINAL");
    const RecordMarks old = { 0 };
    check_lines(old, "-", "");
}

/* the block drawn: right edge on `right`, the second line centred under the first and RECORD_CONDITIONS_GAP rows under its letters at
 * every size, the block's letters centred on the row's capitals; a fake font whose capitals fill rows 4..18 at full size */
static struct { char text[4][24]; int32_t x[4], y[4], num[4], den[4]; int n; } pen_drawn;
static void pen_text(void *ctx, const char *text, int32_t x, int32_t y, int32_t num, int32_t den)
{
    (void)ctx;
    if (pen_drawn.n >= 4) return;
    snprintf(pen_drawn.text[pen_drawn.n], sizeof pen_drawn.text[0], "%s", text);
    pen_drawn.x[pen_drawn.n] = x, pen_drawn.y[pen_drawn.n] = y, pen_drawn.num[pen_drawn.n] = num, pen_drawn.den[pen_drawn.n] = den;
    pen_drawn.n++;
}
static int32_t pen_width(void *ctx, const char *text, int32_t num, int32_t den) { (void)ctx; return (int32_t)strlen(text) * 16 * num / den; }
static void pen_ink(void *ctx, const char *text, int32_t num, int32_t den, int32_t *top, int32_t *bottom)
{
    (void)ctx;
    const int dash = strcmp(text, "-") == 0;   /* the dash sits mid-line */
    *top = (dash ? 10 : 4) * num / den, *bottom = (dash ? 12 : 18) * num / den;
}
enum { ROW = 100, ROW_MIDDLE = ROW + (4 + 18) / 2 };

/* the rows between line 1's letters and line 2's, and the middle of the block's letters */
static void block_rows(int32_t *gap, int32_t *middle)
{
    int32_t t1, b1, t2, b2;
    pen_ink(NULL, pen_drawn.text[0], pen_drawn.num[0], pen_drawn.den[0], &t1, &b1);
    pen_ink(NULL, pen_drawn.text[1], pen_drawn.num[1], pen_drawn.den[1], &t2, &b2);
    *gap = (pen_drawn.y[1] + t2) - (pen_drawn.y[0] + b1);
    *middle = ((pen_drawn.y[0] + t1) + (pen_drawn.y[1] + b2)) / 2;
}

static void test_the_conditions_block(void)
{
    const ConditionsPen pen = { NULL, pen_text, pen_width, pen_ink };
    int32_t gap, middle;
    memset(&pen_drawn, 0, sizeof pen_drawn);
    record_conditions_draw(race_records_conditions_of(WEATHER_STORM, 0, 0, LIGHT_TIME_DUSK, 0, 0, 0), 400, ROW, 1, 2, &pen);
    CHECK_EQ_INT(pen_drawn.n, 2);
    CHECK(strcmp(pen_drawn.text[0], "STRM DUSK") == 0 && strcmp(pen_drawn.text[1], "ORIGINAL") == 0);
    CHECK_EQ_INT(pen_drawn.x[0], 400 - 72);                  /* the wider line ends on `right` */
    CHECK_EQ_INT(pen_drawn.x[1], 400 - 72 + (72 - 64) / 2);  /* the second centred under it */
    block_rows(&gap, &middle);
    CHECK_EQ_INT(gap, RECORD_CONDITIONS_GAP);
    CHECK(middle >= ROW_MIDDLE - 1 && middle <= ROW_MIDDLE + 1);
    CHECK(pen_drawn.num[1] == 1 && pen_drawn.den[1] == 2);
    /* the speed's smaller block: the same rows between its lines */
    memset(&pen_drawn, 0, sizeof pen_drawn);
    record_conditions_draw(race_records_conditions_of(WEATHER_CLEAR, 0, 0, LIGHT_TIME_DAY, 1, 1, 1), 400, ROW, 2, 5, &pen);
    CHECK_EQ_INT(pen_drawn.x[0], 400 - 44);                  /* "CLR DAY" at 2/5 is the wider: "EASY" centred under it */
    CHECK_EQ_INT(pen_drawn.x[1], 400 - 44 + (44 - 25) / 2);
    block_rows(&gap, &middle);
    CHECK_EQ_INT(gap, RECORD_CONDITIONS_GAP);
    CHECK(middle >= ROW_MIDDLE - 1 && middle <= ROW_MIDDLE + 1);
    /* an imported row: the dash alone, on the row's middle */
    memset(&pen_drawn, 0, sizeof pen_drawn);
    const RecordMarks old = { 0 };
    record_conditions_draw(old, 400, ROW, 1, 2, &pen);
    CHECK_EQ_INT(pen_drawn.n, 1);
    CHECK(strcmp(pen_drawn.text[0], "-") == 0 && pen_drawn.x[0] == 400 - 8);
    CHECK(pen_drawn.y[0] + 5 >= ROW_MIDDLE - 1 && pen_drawn.y[0] + 6 <= ROW_MIDDLE + 1);
}

/* port (2026-11-16): a record's cheats as words, the Warrior never, two to a line */
static void cheat_lines(int cheats, int words, const char *first, const char *second)
{
    char a[24], b[24];
    CHECK_EQ_INT(record_cheat_lines(cheats, a, b, sizeof a), words);
    if (strcmp(a, first) != 0 || strcmp(b, second) != 0) fprintf(stderr, "cheats %d: \"%s\" / \"%s\"\n", cheats, a, b);
    CHECK(strcmp(a, first) == 0 && strcmp(b, second) == 0);
}

static void test_the_cheat_words(void)
{
    cheat_lines(EXTRAS_MARK_NITRO, 1, "NITRO", "");
    cheat_lines(EXTRAS_MARK_EXPLODE, 1, "EXPLODE", "");
    cheat_lines(EXTRAS_MARK_TURBO, 1, "TURBO", "");
    cheat_lines(EXTRAS_MARK_LUNAR, 1, "LUNAR", "");
    cheat_lines(EXTRAS_MARK_WARRIOR, 0, "", "");
    cheat_lines(0, 0, "", "");
    cheat_lines(EXTRAS_MARK_NITRO | EXTRAS_MARK_WARRIOR | EXTRAS_MARK_LUNAR, 2, "NITRO LUNAR", "");
    cheat_lines(EXTRAS_MARK_LUNAR | EXTRAS_MARK_TURBO | EXTRAS_MARK_NITRO, 3, "NITRO TURBO", "LUNAR");
    cheat_lines(EXTRAS_MARK_NITRO | EXTRAS_MARK_EXPLODE | EXTRAS_MARK_TURBO | EXTRAS_MARK_LUNAR | EXTRAS_MARK_WARRIOR, 4, "NITRO EXPLODE",
                "TURBO LUNAR");
    cheat_lines(EXTRAS_MARK_NO_TUMBLE, 1, "NO FLIP", "");
    cheat_lines(EXTRAS_MARK_NITRO | EXTRAS_MARK_EXPLODE | EXTRAS_MARK_TURBO | EXTRAS_MARK_LUNAR | EXTRAS_MARK_NO_TUMBLE, 5, "NITRO EXPLODE",
                "TURBO LUNAR NO FLIP");
}

/* the words' block: centred on `centre`, its lines on each other, at the largest of 1/2, 2/5 and 1/3 that fits the room, on the row's
 * middle as the conditions' block; nothing for none (the Warrior alone) */
static void test_the_cheat_block(void)
{
    const ConditionsPen pen = { NULL, pen_text, pen_width, pen_ink };
    int32_t gap, middle;
    memset(&pen_drawn, 0, sizeof pen_drawn);
    record_cheat_draw(EXTRAS_MARK_LUNAR, 250, 52, ROW, &pen);   /* "LUNAR" at 1/2: 40 wide */
    CHECK_EQ_INT(pen_drawn.n, 1);
    CHECK(strcmp(pen_drawn.text[0], "LUNAR") == 0 && pen_drawn.x[0] == 250 - 20);
    CHECK(pen_drawn.num[0] == 1 && pen_drawn.den[0] == 2);
    memset(&pen_drawn, 0, sizeof pen_drawn);
    record_cheat_draw(EXTRAS_MARK_NITRO | EXTRAS_MARK_EXPLODE | EXTRAS_MARK_TURBO | EXTRAS_MARK_LUNAR, 250, 90, ROW, &pen);
    CHECK_EQ_INT(pen_drawn.n, 2);   /* "NITRO EXPLODE" is 104 at 1/2, 83 at 2/5: 2/5 */
    CHECK(pen_drawn.num[0] == 2 && pen_drawn.den[0] == 5 && pen_drawn.num[1] == 2 && pen_drawn.den[1] == 5);
    CHECK_EQ_INT(pen_drawn.x[0], 250 - 83 / 2);
    CHECK_EQ_INT(pen_drawn.x[1], 250 - 83 / 2 + (83 - 70) / 2);   /* "TURBO LUNAR", 70, centred under it */
    block_rows(&gap, &middle);
    CHECK_EQ_INT(gap, RECORD_CONDITIONS_GAP);
    CHECK(middle >= ROW_MIDDLE - 1 && middle <= ROW_MIDDLE + 1);
    memset(&pen_drawn, 0, sizeof pen_drawn);
    record_cheat_draw(EXTRAS_MARK_NITRO | EXTRAS_MARK_EXPLODE, 250, 52, ROW, &pen);   /* 69 at 1/3, still past 52: the smallest */
    CHECK(pen_drawn.n == 1 && pen_drawn.num[0] == 1 && pen_drawn.den[0] == 3);
    memset(&pen_drawn, 0, sizeof pen_drawn);
    record_cheat_draw(EXTRAS_MARK_WARRIOR, 250, 52, ROW, &pen);
    CHECK_EQ_INT(pen_drawn.n, 0);
}

/* Best Times: the words' block ends on `right` at the size asked, its left edge returned (where the name has to end); none: `right` */
static void test_the_cheat_block_before(void)
{
    const ConditionsPen pen = { NULL, pen_text, pen_width, pen_ink };
    int32_t gap, middle;
    memset(&pen_drawn, 0, sizeof pen_drawn);
    const int all = EXTRAS_MARK_NITRO | EXTRAS_MARK_EXPLODE | EXTRAS_MARK_TURBO | EXTRAS_MARK_LUNAR;
    CHECK_EQ_INT(record_cheat_draw_before(all, 274, ROW, 1, 2, &pen), 274 - 104);   /* "NITRO EXPLODE" at 1/2: 104 */
    CHECK_EQ_INT(pen_drawn.n, 2);
    CHECK(pen_drawn.num[0] == 1 && pen_drawn.den[0] == 2 && pen_drawn.num[1] == 1 && pen_drawn.den[1] == 2);
    CHECK_EQ_INT(pen_drawn.x[0], 274 - 104);
    CHECK_EQ_INT(pen_drawn.x[1], 274 - 104 + (104 - 88) / 2);   /* "TURBO LUNAR", 88, centred under it */
    block_rows(&gap, &middle);
    CHECK_EQ_INT(gap, RECORD_CONDITIONS_GAP);
    CHECK(middle >= ROW_MIDDLE - 1 && middle <= ROW_MIDDLE + 1);
    memset(&pen_drawn, 0, sizeof pen_drawn);
    CHECK_EQ_INT(record_cheat_draw_before(EXTRAS_MARK_WARRIOR, 274, ROW, 1, 2, &pen), 274);
    CHECK_EQ_INT(pen_drawn.n, 0);
}

/* port: what the settings changed in the race's field, police over traffic; the marks keep the conditions they had */
static void field_lines(int police, int traffic, int count, const char *first, const char *second)
{
    char a[16], b[16];
    const RecordMarks plain = race_records_conditions_of(1, 0, 1, 3, 1, 1, 1);
    const RecordMarks m = race_records_field_noted(plain, police, traffic);
    CHECK_EQ_INT(record_field_lines(m, a, b, sizeof a), count);
    CHECK(strcmp(a, first) == 0 && strcmp(b, second) == 0);
    char c[16], d[16], e[16], f[16];
    record_conditions_lines(plain, c, d, sizeof c);
    record_conditions_lines(m, e, f, sizeof e);
    CHECK(strcmp(c, e) == 0 && strcmp(d, f) == 0);
}

static void test_the_field_words(void)
{
    field_lines(RECORD_POLICE_ORIGINAL, RECORD_TRAFFIC_ORIGINAL, 0, "", "");
    field_lines(RECORD_POLICE_OFF, RECORD_TRAFFIC_ORIGINAL, 1, "NO COPS", "");
    field_lines(RECORD_POLICE_PURSUIT, RECORD_TRAFFIC_ORIGINAL, 1, "PURSUIT", "");
    field_lines(RECORD_POLICE_ORIGINAL, RECORD_TRAFFIC_LESS, 1, "LESS CARS", "");
    field_lines(RECORD_POLICE_ORIGINAL, RECORD_TRAFFIC_MORE, 1, "MORE CARS", "");
    field_lines(RECORD_POLICE_OFF, RECORD_TRAFFIC_NONE, 2, "NO COPS", "NO CARS");
    RecordMarks unknown = { 0, 0, 0, 0 };
    char a[16], b[16];
    CHECK_EQ_INT(record_field_lines(unknown, a, b, sizeof a), 0);
}

/* Best Times: what one row says, ending on `right` at the row's size, its left edge returned (where the name ends) */
static int32_t row_tags(int cheats, int police, int traffic, const char *first, const char *second, int num, int den)
{
    const ConditionsPen pen = { NULL, pen_text, pen_width, pen_ink };
    const RecordMarks m = race_records_field_noted(race_records_conditions_of(0, 0, 0, 0, 1, 1, 1), police, traffic);
    memset(&pen_drawn, 0, sizeof pen_drawn);
    const int32_t left = record_row_tags_before(cheats, m, 274, ROW, &pen);
    const int lines = (first[0] != '\0') + (second[0] != '\0');
    CHECK_EQ_INT(pen_drawn.n, lines);
    if (lines > 0 && strcmp(pen_drawn.text[0], first) != 0) fprintf(stderr, "first line \"%s\"\n", pen_drawn.text[0]);
    if (lines > 0) CHECK(strcmp(pen_drawn.text[0], first) == 0 && pen_drawn.num[0] == num && pen_drawn.den[0] == den);
    if (lines > 1 && strcmp(pen_drawn.text[1], second) != 0) fprintf(stderr, "second line \"%s\"\n", pen_drawn.text[1]);
    if (lines > 1) CHECK(strcmp(pen_drawn.text[1], second) == 0 && pen_drawn.num[1] == num && pen_drawn.den[1] == den);
    return left;
}

/* one block of four places, the police and the traffic before the cheats; with no room for all, the last says how many are left.
 * It is never wider than the widest block of cheats alone ("NITRO EXPLODE" at 1/2): smaller lettering instead. */
static void test_the_row_tags(void)
{
    const int all = EXTRAS_MARK_NITRO | EXTRAS_MARK_EXPLODE | EXTRAS_MARK_TURBO | EXTRAS_MARK_LUNAR;
    CHECK_EQ_INT(row_tags(0, RECORD_POLICE_ORIGINAL, RECORD_TRAFFIC_ORIGINAL, "", "", 0, 0), 274);
    CHECK_EQ_INT(row_tags(all, RECORD_POLICE_ORIGINAL, RECORD_TRAFFIC_ORIGINAL, "NITRO EXPLODE", "TURBO LUNAR", 1, 2), 274 - 104);
    CHECK_EQ_INT(row_tags(0, RECORD_POLICE_OFF, RECORD_TRAFFIC_NONE, "NO COPS", "NO CARS", 1, 2), 274 - 56);
    CHECK_EQ_INT(row_tags(EXTRAS_MARK_NITRO, RECORD_POLICE_OFF, RECORD_TRAFFIC_ORIGINAL, "NO COPS NITRO", "", 1, 2), 274 - 104);
    CHECK_EQ_INT(row_tags(EXTRAS_MARK_NITRO | EXTRAS_MARK_LUNAR, RECORD_POLICE_OFF, RECORD_TRAFFIC_NONE, "NO COPS NO CARS", "NITRO LUNAR", 2, 5), 274 - 96);
    row_tags(all, RECORD_POLICE_OFF, RECORD_TRAFFIC_ORIGINAL, "NO COPS NITRO", "EXPLODE +2", 1, 2);
    row_tags(all, RECORD_POLICE_OFF, RECORD_TRAFFIC_NONE, "NO COPS NO CARS", "NITRO +3", 2, 5);
    row_tags(all, RECORD_POLICE_PURSUIT, RECORD_TRAFFIC_LESS, "PURSUIT LESS CARS", "NITRO +3", 1, 3);
}

/* a name beside the words is cut to what is left, whole letters, never past it (the exe's text_fit keeps seven and one over) */
static void test_a_name_beside_the_words_is_cut_to_its_room(void)
{
    const ConditionsPen pen = { NULL, pen_text, pen_width, pen_ink };
    char out[16];
    record_name_cut("CHRISTOPHER", 176, &pen, out, sizeof out);   /* 16 a letter */
    CHECK(strcmp(out, "CHRISTOPHER") == 0);
    record_name_cut("CHRISTOPHER", 100, &pen, out, sizeof out);
    CHECK(strcmp(out, "CHRIST") == 0);
    record_name_cut("MAX", 0, &pen, out, sizeof out);
    CHECK(strcmp(out, "") == 0);
}

int main(void)
{
    test_the_conditions_block();
    test_the_layout_is_a_carousel();
    test_the_cheats_turn_over_from_every_item();
    test_the_laps_are_a_carousel_of_the_counts_there_are();
    test_lunars_laps_are_its_own();
    test_the_page_is_a_carousel();
    test_the_keys_row();
    test_another_track();
    test_the_conditions_words();
    test_the_cheat_words();
    test_the_cheat_block();
    test_the_cheat_block_before();
    test_the_field_words();
    test_the_row_tags();
    test_a_name_beside_the_words_is_cut_to_its_room();
    return TEST_REPORT();
}

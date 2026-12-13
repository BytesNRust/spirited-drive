/* owner 2026-11-18: the RECORDS screen's table (car_records_view.h): one row for each track of the list with the car's record there, a few rows
 * to a page, the pages going round, the pager's halves. */
#include "game/frontend/car_records_view.h"
#include "game/platform/platform.h"
#include "game/sys/race_records_added.h"
#include "game/sys/race_records_tracks.h"
#include "game/sys/text.h"
#include "game/sys/text_label.h"
#include "game/sys/video.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size) { (void)name, (void)data, (void)size; return true; }
void platform_free_file(uint8_t *data) { free(data); }
bool platform_user_file_exists(const char *name) { (void)name; return false; }

/* the table's drawing is the screens' (the walks'): the text calls it makes are not the test's */
void text_select(TextStyle style) { (void)style; }
int text_width_scaled(const char *text, int num, int den) { (void)text, (void)num, (void)den; return 0; }
int text_width(const char *text) { (void)text; return 0; }
void text_draw_shadowed(const char *text, int x, int y) { (void)text, (void)x, (void)y; }
int text_mask_rows(const char *text, int num, int den) { (void)text, (void)num, (void)den; return 0; }
int text_mask_scaled(const char *text, int num, int den, uint8_t *mask, int mw, int mh) { (void)text, (void)num, (void)den, (void)mask, (void)mw, (void)mh; return 0; }
static uint8_t canvas[64];
static int use_canvas;   /* a test that looks at the labels asks for a screen to draw on: the others have none and draw nothing */
uint8_t *video_target(int *w, int *h)
{
    *w = use_canvas ? 8 : 0, *h = use_canvas ? 8 : 0;
    return use_canvas ? canvas : NULL;
}
static struct { char text[16]; int shadow, shadow_px; } labels[16];
static int label_count;
int text_label_draw(uint8_t *to, int tw, int th, const uint8_t palette[768], const char *text, int x, int y, int num, int den, const TextLabelLook *look)
{
    (void)to, (void)tw, (void)th, (void)palette, (void)x, (void)y, (void)num, (void)den;
    if (label_count < 16) {
        snprintf(labels[label_count].text, sizeof labels[label_count].text, "%s", text);
        labels[label_count].shadow = look->shadow, labels[label_count].shadow_px = look->shadow_px;
        label_count++;
    }
    return 0;
}
void text_draw_smooth(const char *text, int x, int y, int num, int den) { (void)text, (void)x, (void)y, (void)num, (void)den; }
void text_ink_scaled(const char *text, int num, int den, int *top, int *bottom) { (void)text, (void)num, (void)den, *top = 0, *bottom = 0; }

static void test_rows_and_pages(void)
{
    race_records_added_reset(), race_records_tracks_reset();
    TrackList l;
    track_list_build(&l, NULL, 1, TRACK_LIST_LUNAR_NEVER);   /* the eight stock tracks and Lost Vegas */
    CarRecordsView *v = malloc(sizeof *v);
    CHECK(v != NULL);
    car_records_view_make(v, "f40", &l);
    CHECK_EQ_INT(v->count, l.count);
    CHECK(v->count >= 1);
    CHECK_EQ_INT(car_records_view_pages(v), (v->count + CAR_RECORDS_ROWS - 1) / CAR_RECORDS_ROWS);
    for (int i = 0; i < v->count; i++) CHECK(v->row[i].name[0] != 0 && !v->row[i].record.found);
    free(v);
}

/* owner 2026-12-13: Lunar Springs is written as the other tracks, not all in capitals (the font's lower case is its small capitals) */
static void test_lunar_springs_is_written_as_the_other_tracks(void)
{
    race_records_added_reset(), race_records_tracks_reset();
    TrackList l;
    track_list_build(&l, NULL, 1, TRACK_LIST_LUNAR_ON);
    CarRecordsView *v = malloc(sizeof *v);
    CHECK(v != NULL);
    car_records_view_make(v, "f40", &l);
    int found = 0;
    for (int i = 0; i < v->count; i++) {
        CHECK(strcmp(v->row[i].name, "LUNAR SPRINGS") != 0);
        if (strcmp(v->row[i].name, "Lunar Springs") == 0) found = 1;
    }
    CHECK(found);
    free(v);
}

static void test_pages_go_round(void)
{
    CarRecordsView v;
    memset(&v, 0, sizeof v);
    CHECK_EQ_INT(car_records_view_pages(&v), 1);   /* no rows: still a page */
    v.count = 2 * CAR_RECORDS_ROWS + 1;
    CHECK_EQ_INT(car_records_view_pages(&v), 3);
    car_records_view_step(&v, -1);
    CHECK_EQ_INT(v.page, 2);
    car_records_view_step(&v, 1);
    CHECK_EQ_INT(v.page, 0);
    car_records_view_step(&v, 1);
    CHECK_EQ_INT(v.page, 1);
}

/* owner 2026-11-20 (dep83 F1): the red column heads always carry their shadow, on any page */
static void test_the_column_heads_always_have_their_shadow(void)
{
    static const uint8_t palette[768] = { 0 };
    const CarRecordsInk ink = { .cream = 1, .yellow = 2, .red = 3, .shadow = 4, .palette = palette };
    CarRecordsView v;
    memset(&v, 0, sizeof v);
    use_canvas = 1, label_count = 0;
    car_records_view_draw(&v, 0, &ink);
    use_canvas = 0;
    static const char *const HEADS[] = { "TRACK", "BEST TIME", "TOP SPEED" };
    for (int h = 0; h < 3; h++) {
        int found = 0;
        for (int i = 0; i < label_count; i++)
            if (strcmp(labels[i].text, HEADS[h]) == 0) {
                found = 1;
                CHECK_EQ_INT(labels[i].shadow, 4);                              /* the shadow's colour is there */
                CHECK_EQ_INT(labels[i].shadow_px, CAR_RECORDS_HEAD_SHADOW);     /* +2, +2, as the track names' */
            }
        CHECK(found);
    }
}

static int max_of(const uint8_t *p) { return p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]); }
static int min_of(const uint8_t *p) { return p[0] < p[1] ? (p[0] < p[2] ? p[0] : p[2]) : (p[1] < p[2] ? p[1] : p[2]); }

static void test_the_tint_is_limited(void)
{
    enum { N = 64 };
    uint8_t loud[3 * N], dull[3 * N];
    for (int i = 0; i < N; i++) {   /* a loud red page, and a dark muted one */
        loud[3 * i] = (uint8_t)(200 + i / 2), loud[3 * i + 1] = 10, loud[3 * i + 2] = 15;
        dull[3 * i] = 60, dull[3 * i + 1] = 55, dull[3 * i + 2] = 50;
    }
    const uint8_t dull0[3] = { 60, 55, 50 };
    car_records_limit_tint(dull, N);
    CHECK(memcmp(dull, dull0, 3) == 0);   /* under both limits: as it was */
    car_records_limit_tint(loud, N);
    long sum = 0;
    for (int i = 0; i < N; i++) {
        const uint8_t *p = loud + 3 * i;
        sum += max_of(p);
        CHECK((max_of(p) - min_of(p)) * 100 <= (CAR_RECORDS_S_MAX + 1) * max_of(p));   /* no pixel above the saturation limit (rounding) */
        CHECK(p[0] >= p[1] && p[0] >= p[2]);   /* still red */
    }
    CHECK(sum / N <= 255 * CAR_RECORDS_V_MAX / 100 + 1);   /* the mean brightness at the limit */
    car_records_limit_tint(NULL, 0);
}

int main(void)
{
    test_rows_and_pages();
    test_lunar_springs_is_written_as_the_other_tracks();
    test_pages_go_round();
    test_the_column_heads_always_have_their_shadow();
    test_the_tint_is_limited();
    return TEST_REPORT();
}

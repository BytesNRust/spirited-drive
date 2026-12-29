/*
 * The light brush (editor/light_brush.c): a stroke over the cells of the light band, and the `paint` lines it writes in the track's file (light_track_set_paint).
 */
#include "light_brush.h"
#include "light_band.h"
#include "light_clip.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { NODES = 40, ROW_CITY = 2 /* point 8 in the band's row order 10 9 8 7 6 C 1 2 3 4 5 */, ROW_C = 5 };

static unsigned char made[NODES * LT_POINTS];

static void parse(LightTrack *f, const char *text)
{
    char why[LT_WHY] = "";
    CHECK(light_track_parse(text, strlen(text), NODES, f, why, sizeof why));
}

/* the offsets the stroke leaves at `node`, point `point` */
static int off(const LightStroke *s, unsigned node, int point)
{
    int v[LT_POINTS];
    light_stroke_offsets(s, node, v);
    return v[point];
}

static void flatten_one_column(void)   /* the case seen: point 8 from 0 to 255 over dozens of nodes, one drag */
{
    LightTrack f;
    parse(&f, "track CY1\ntime B\n");
    memset(made, 0, sizeof made);
    const LightBrush b = { LIGHT_BRUSH_FLATTEN, 0, 255, 0, 0, 0 };
    LightStroke s;
    CHECK(light_stroke_begin(&s, &b, &f, LT_TIME_B, made, NODES));
    unsigned lo = 99, hi = 0;
    CHECK(light_stroke_to(&s, 2, ROW_CITY, &lo, &hi));
    CHECK_EQ_INT(lo, 2);
    CHECK_EQ_INT(hi, 2);
    CHECK(light_stroke_to(&s, 30, ROW_CITY, &lo, &hi));   /* a fast drag skips no node */
    CHECK_EQ_INT(lo, 3);   /* node 2 had it already */
    CHECK_EQ_INT(hi, 30);
    for (unsigned n = 2; n <= 30; n++) CHECK_EQ_INT(off(&s, n, 8), 255);
    CHECK_EQ_INT(off(&s, 31, 8), 0);
    CHECK_EQ_INT(off(&s, 10, 7), 0);
    CHECK_EQ_INT(off(&s, 10, 9), 0);
    CHECK(!light_stroke_to(&s, 30, ROW_CITY, &lo, &hi));   /* held still: nothing more */
    light_stroke_end(&s);
    light_track_free(&f);
}

static void flatten_counts_what_is_under(void)
{
    LightTrack f;
    parse(&f, "track CY1\ntime B\n  brightness 5 5 50\n  paint 6 0 0 0 0 0 0 0 0 30 0 0\n");
    memset(made, 90, sizeof made);
    const LightBrush b = { LIGHT_BRUSH_FLATTEN, 0, 100, 1, 0, 0 };
    LightStroke s;
    unsigned lo, hi;
    CHECK(light_stroke_begin(&s, &b, &f, LT_TIME_B, made, NODES));
    CHECK(light_stroke_to(&s, 5, ROW_CITY, &lo, &hi));
    CHECK_EQ_INT(off(&s, 4, 8), 10);
    CHECK_EQ_INT(off(&s, 5, 8), 55);   /* 100 - 90 / 2 */
    CHECK_EQ_INT(off(&s, 6, 8), 10);   /* 100 - 90, over the 30 it had */
    CHECK_EQ_INT(off(&s, 7, 8), 0);
    light_stroke_end(&s);
    light_track_free(&f);
}

/* Smooth: a step in the light (a tunnel's mouth) is blurred along the road: each cell goes towards the mean of its stretch of nodes, as it was when the stroke began */
static void smooth_blurs_a_step(void)
{
    LightTrack f;
    parse(&f, "track CY1\ntime B\n");
    for (unsigned n = 0; n < NODES; n++) memset(made + n * LT_POINTS, n < 20 ? 0 : 200, LT_POINTS);   /* dark to node 19, light from 20 */
    const LightBrush b = { LIGHT_BRUSH_SMOOTH, 0, 0, 3, 5, 0 };   /* three nodes each way, every row, hard */
    LightStroke s;
    unsigned lo = 99, hi = 0;
    CHECK(light_stroke_begin(&s, &b, &f, LT_TIME_B, made, NODES));
    CHECK(light_stroke_to(&s, 20, ROW_C, &lo, &hi));
    CHECK_EQ_INT(lo, 17);
    CHECK_EQ_INT(hi, 23);
    CHECK_EQ_INT(off(&s, 19, 8), 86);   /* nodes 16..22: four dark, three light: the mean 85.7 over 0 */
    CHECK_EQ_INT(off(&s, 20, 8), -86);   /* nodes 17..23: three dark, four light: 114.3 under 200 */
    CHECK_EQ_INT(off(&s, 17, 0), 29);   /* nodes 14..20: one light of seven: 28.6 over 0 */
    CHECK_EQ_INT(off(&s, 22, 0), -29);
    CHECK_EQ_INT(off(&s, 23, 0), 0);   /* its stretch 20..26 is all light */
    CHECK_EQ_INT(off(&s, 16, 0), 0);   /* outside the brush: untouched */
    CHECK_EQ_INT(off(&s, 24, 5), 0);
    CHECK(!light_stroke_to(&s, 20, ROW_C, &lo, &hi));   /* held still: nothing more */
    CHECK(light_stroke_to(&s, 21, ROW_C, &lo, &hi));   /* dragging on does not blur what it has blurred again */
    CHECK_EQ_INT(off(&s, 19, 8), 86);
    CHECK_EQ_INT(off(&s, 20, 8), -86);
    light_stroke_end(&s);
    light_track_free(&f);
}

/* a level stretch is left as it is, the track's ends are not blurred with what is not there, and Smooth over paint starts from the light shown (made + paint) */
static void smooth_keeps_level_and_ends(void)
{
    LightTrack f;
    parse(&f, "track CY1\ntime B\n  paint 1 0 0 0 0 0 0 0 0 100 0 0\n");
    memset(made, 50, sizeof made);
    const LightBrush b = { LIGHT_BRUSH_SMOOTH, 0, 0, 1, 5, 0 };
    LightStroke s;
    unsigned lo, hi;
    CHECK(light_stroke_begin(&s, &b, &f, LT_TIME_B, made, NODES));
    CHECK(light_stroke_to(&s, 10, ROW_C, &lo, &hi));
    CHECK_EQ_INT(off(&s, 10, 8), 0);   /* level: nothing to blur */
    CHECK(light_stroke_to(&s, 0, ROW_C, &lo, &hi));   /* the drag runs over nodes 9..0 */
    CHECK_EQ_INT(off(&s, 0, 8), 50);   /* the end: its stretch is nodes 0..1 only, 50 and 150: the mean 100 over the 50 it shows */
    CHECK_EQ_INT(off(&s, 1, 8), 33);   /* 150 shown, the mean of 50 150 50 is 83: 100 less 67 */
    CHECK_EQ_INT(off(&s, 2, 8), 33);   /* 50 shown, the mean of 150 50 50 is 83 */
    light_stroke_end(&s);
    light_track_free(&f);
}

static void lighten_and_darken(void)
{
    LightTrack f;
    parse(&f, "track CY1\ntime B\n  paint 10 0 0 0 0 0 0 0 0 20 0 0\n");
    memset(made, 90, sizeof made);
    made[10 * LT_POINTS + 0] = 250;
    const LightBrush up = { LIGHT_BRUSH_LIGHTEN, 40, 0, 2, 0, 0 };
    LightStroke s;
    unsigned lo, hi;
    CHECK(light_stroke_begin(&s, &up, &f, LT_TIME_B, made, NODES));
    CHECK(light_stroke_to(&s, 10, ROW_C, &lo, &hi));
    light_stroke_to(&s, 11, ROW_C, &lo, &hi);
    light_stroke_to(&s, 10, ROW_C, &lo, &hi);   /* over the same cells again: a stroke gives its strength once */
    CHECK_EQ_INT(off(&s, 10, 0), 5);    /* 250 + 5 is all the way up */
    CHECK_EQ_INT(off(&s, 9, 0), 40);
    CHECK_EQ_INT(off(&s, 10, 8), 20);   /* a row the brush did not cover keeps its paint */
    light_stroke_end(&s);

    const LightBrush down = { LIGHT_BRUSH_DARKEN, 200, 0, 0, 0, 0 };
    CHECK(light_stroke_begin(&s, &down, &f, LT_TIME_B, made, NODES));
    CHECK(light_stroke_to(&s, 10, ROW_CITY, &lo, &hi));
    CHECK_EQ_INT(off(&s, 10, 8), -90);   /* 90 made: no further down than black */
    light_stroke_end(&s);
    light_track_free(&f);
}

static void soft_edge_and_points(void)
{
    LightTrack f;
    parse(&f, "track CY1\ntime B\n");
    memset(made, 90, sizeof made);
    const LightBrush b = { LIGHT_BRUSH_LIGHTEN, 90, 0, 2, 1, 1 };
    LightStroke s;
    unsigned lo, hi;
    CHECK(light_stroke_begin(&s, &b, &f, LT_TIME_B, made, NODES));
    CHECK(light_stroke_to(&s, 20, ROW_CITY, &lo, &hi));
    CHECK_EQ_INT(lo, 18);
    CHECK_EQ_INT(hi, 22);
    CHECK_EQ_INT(off(&s, 20, 8), 90);
    CHECK_EQ_INT(off(&s, 21, 8), 60);
    CHECK_EQ_INT(off(&s, 22, 8), 30);
    CHECK_EQ_INT(off(&s, 23, 8), 0);
    CHECK_EQ_INT(off(&s, 20, 9), 45);   /* the rows beside: points 9 and 7 */
    CHECK_EQ_INT(off(&s, 20, 7), 45);
    CHECK_EQ_INT(off(&s, 20, 6), 0);
    light_stroke_end(&s);
    CHECK(light_stroke_begin(&s, &b, &f, LT_TIME_B, made, NODES));
    CHECK(light_stroke_to(&s, 0, 0, &lo, &hi));   /* the first node and the first row: the edge of the band */
    CHECK_EQ_INT(lo, 0);
    CHECK_EQ_INT(hi, 2);
    light_stroke_end(&s);
    light_track_free(&f);
}

static void erase(void)
{
    LightTrack f;
    parse(&f, "track CY1\ntime B\n  paint 7 10 0 0 0 0 0 0 0 -50 0 0\n");
    memset(made, 90, sizeof made);
    const LightBrush b = { LIGHT_BRUSH_ERASE, 0, 0, 0, 0, 0 };
    LightStroke s;
    unsigned lo, hi;
    CHECK(light_stroke_begin(&s, &b, &f, LT_TIME_B, made, NODES));
    CHECK(light_stroke_to(&s, 7, ROW_CITY, &lo, &hi));
    CHECK_EQ_INT(off(&s, 7, 8), 0);
    CHECK_EQ_INT(off(&s, 7, 0), 10);
    light_stroke_end(&s);
    light_track_free(&f);
}

static void paint_lines_written(void)
{
    LightTrack f;
    parse(&f, "# tnfs track light 2\ntrack CY1\n\ntime B\n  paint 7 10 0 0 0 0 0 0 0 0 0 0   # by hand\n  paint 7 11 0 0 0 0 0 0 0 0 0 0\n  paint 9 1 1 1 1 1 1 1 1 1 1 1\n\ntime N\n  paint 7 1 0 0 0 0 0 0 0 0 0 0\n");
    const LightTrackPaint v[] = {
        { 7, { 0, 0, 0, 0, 0, 0, 0, 0, 255, 0, 0 } },   /* a node with two lines: one is left */
        { 9, { 0 } },                                   /* nothing painted: its line goes */
        { 3, { -4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },    /* a node with no line: a new one */
        { 4, { 0 } },                                   /* nothing to remove, nothing added */
    };
    char why[LT_WHY] = "";
    CHECK(light_track_set_paint(&f, LT_TIME_B, v, 4, why, sizeof why));
    size_t len = 0;
    char *text = light_track_format(&f, &len);
    CHECK(text != NULL);
    CHECK(text != NULL && strcmp(text, "# tnfs track light 2\ntrack CY1\n\ntime B\n  paint 7 0 0 0 0 0 0 0 0 255 0 0\n  paint 3 -4 0 0 0 0 0 0 0 0 0 0\n\ntime N\n  paint 7 1 0 0 0 0 0 0 0 0 0 0\n") == 0);
    free(text);
    const LightTrackPaint dusk = { 2, { 5 } };
    CHECK(light_track_set_paint(&f, LT_TIME_A, &dusk, 1, why, sizeof why));   /* a moment with no block yet */
    CHECK_EQ_INT(light_track_count(&f, LT_TIME_A, LT_PAINT), 1);
    const LightTrackPaint bad = { NODES, { 5 } };
    CHECK(!light_track_set_paint(&f, LT_TIME_B, &bad, 1, why, sizeof why));
    CHECK(why[0] != '\0');
    light_track_free(&f);
}

static void footprint_is_what_a_dab_reaches(void)
{
    const LightBrush b = { LIGHT_BRUSH_LIGHTEN, 40, 0, 2, 1, 1 };
    unsigned n0, n1;
    int r0, r1;
    light_brush_footprint(&b, 10, ROW_C, NODES, &n0, &n1, &r0, &r1);
    CHECK(n0 == 8 && n1 == 12 && r0 == ROW_C - 1 && r1 == ROW_C + 1);
    light_brush_footprint(&b, 1, 0, NODES, &n0, &n1, &r0, &r1);   /* clipped at the road's start and the first row */
    CHECK(n0 == 0 && n1 == 3 && r0 == 0 && r1 == 1);
    light_brush_footprint(&b, NODES - 1, LT_POINTS - 1, NODES, &n0, &n1, &r0, &r1);
    CHECK(n0 == NODES - 3 && n1 == NODES - 1 && r0 == LT_POINTS - 2 && r1 == LT_POINTS - 1);
}

static char *bytes_of(const LightTrack *f)
{
    size_t n = 0;
    return light_track_format(f, &n);
}

/* a whole stroke from `node0` to `node1` along the row C, written to the file and kept for undo, as the panel does it */
static void stroke(LightTrack *f, LightUndo *u, const LightBrush *b, unsigned node0, unsigned node1)
{
    size_t size = 0;
    char *before = light_track_format(f, &size);
    LightStroke s;
    CHECK(before != NULL && light_stroke_begin(&s, b, f, LT_TIME_B, made, NODES));
    unsigned lo, hi;
    for (unsigned n = node0; n <= node1; n++) {
        if (!light_stroke_to(&s, n, ROW_C, &lo, &hi)) continue;
        for (unsigned k = lo; k <= hi; k++) {
            LightTrackPaint v = { k, { 0 } };
            char why[LT_WHY];
            light_stroke_offsets(&s, k, v.value);
            CHECK(light_track_set_paint(f, LT_TIME_B, &v, 1, why, sizeof why));
        }
    }
    light_undo_push(u, &s, LT_TIME_B, before, size, f);
    light_stroke_end(&s);
}

/* a change of the lists, written to the file and kept for undo, as the session records it */
static void list_edit(LightTrack *f, LightUndo *u, unsigned node, int percent)
{
    size_t size = 0;
    char *before = light_track_format(f, &size);
    const LightTrackBrightness line = { node, node, percent, LT_ALL_POINTS };
    char why[LT_WHY];
    CHECK(light_track_set_brightness(f, LT_TIME_B, -1, &line, why, sizeof why));
    light_undo_keep(u, before, size, f, 0);
}

/* the file as it is now, byte for byte, is `text` */
static int is(const LightTrack *f, const char *text)
{
    char *const now = bytes_of(f);
    const int same = strcmp(now, text) == 0;
    free(now);
    return same;
}

static void redo_in_the_order_made(void)
{
    LightTrack f;
    parse(&f, "track CY1\ntime B\n  paint 5 0 0 0 0 0 0 0 0 30 0 0   # by hand\n");
    memset(made, 90, sizeof made);
    LightUndo u;
    memset(&u, 0, sizeof u);
    const LightBrush up = { LIGHT_BRUSH_LIGHTEN, 40, 0, 0, 0, 0 };
    char why[LT_WHY];
    CHECK(!light_undo_redo(&u, &f, why, sizeof why));   /* nothing was undone */
    char *made_at[4];
    made_at[0] = bytes_of(&f);
    list_edit(&f, &u, 3, 50);
    made_at[1] = bytes_of(&f);
    stroke(&f, &u, &up, 10, 12);
    made_at[2] = bytes_of(&f);
    list_edit(&f, &u, 7, 60);
    made_at[3] = bytes_of(&f);
    for (int i = 2; i >= 0; i--) {
        CHECK(light_undo_pop(&u, &f, why, sizeof why));
        CHECK(is(&f, made_at[i]));
    }
    CHECK_EQ_INT(u.redo, 3);
    for (int i = 1; i <= 3; i++) {
        CHECK(light_undo_redo(&u, &f, why, sizeof why));
        CHECK(is(&f, made_at[i]));
    }
    CHECK_EQ_INT(u.count, 3);
    CHECK_EQ_INT(u.redo, 0);
    CHECK(!light_undo_redo(&u, &f, why, sizeof why));

    CHECK(light_undo_pop(&u, &f, why, sizeof why));
    CHECK(light_undo_pop(&u, &f, why, sizeof why));
    stroke(&f, &u, &up, 20, 20);   /* a new change: what was undone is gone */
    CHECK_EQ_INT(u.redo, 0);
    CHECK_EQ_INT(u.count, 2);
    CHECK(!light_undo_redo(&u, &f, why, sizeof why));

    CHECK(light_undo_pop(&u, &f, why, sizeof why));
    list_edit(&f, &u, 9, 70);
    CHECK_EQ_INT(u.redo, 0);
    light_undo_clear(&u);
    for (int i = 0; i < 4; i++) free(made_at[i]);
    light_track_free(&f);
}

static void undo_gives_the_file_back(void)
{
    LightTrack f;
    parse(&f, "track CY1\ntime B\n  paint 5 0 0 0 0 0 0 0 0 30 0 0   # by hand\n  paint 6 9 0 0 0 0 0 0 0 0 0 0\n");
    memset(made, 90, sizeof made);
    char *const start = bytes_of(&f);
    LightUndo u;
    memset(&u, 0, sizeof u);
    const LightBrush erase = { LIGHT_BRUSH_ERASE, 0, 0, 0, 5, 0 }, up = { LIGHT_BRUSH_LIGHTEN, 40, 0, 0, 0, 0 };
    stroke(&f, &u, &erase, 20, 21);   /* nothing to erase there */
    CHECK_EQ_INT(u.count, 0);
    stroke(&f, &u, &erase, 5, 6);
    char *const erased = bytes_of(&f);
    stroke(&f, &u, &up, 10, 12);
    CHECK_EQ_INT(u.count, 2);
    char why[LT_WHY];
    CHECK(light_undo_pop(&u, &f, why, sizeof why));   /* the newest first */
    char *now = bytes_of(&f);
    CHECK(strcmp(now, erased) == 0);
    free(now);
    CHECK(light_undo_pop(&u, &f, why, sizeof why));
    now = bytes_of(&f);
    CHECK(strcmp(now, start) == 0);   /* the comment and the order of the lines too */
    free(now);
    CHECK(!light_undo_pop(&u, &f, why, sizeof why));

    /* a line edited after the stroke stays */
    stroke(&f, &u, &up, 10, 12);
    const LightTrackBrightness other = { 0, 3, 50, LT_ALL_POINTS };
    CHECK(light_track_set_brightness(&f, LT_TIME_B, -1, &other, why, sizeof why));
    CHECK(light_undo_pop(&u, &f, why, sizeof why));
    CHECK_EQ_INT(light_track_count(&f, LT_TIME_B, LT_BRIGHTNESS), 1);
    CHECK_EQ_INT(light_track_count(&f, LT_TIME_B, LT_PAINT), 2);

    for (int i = 0; i < LIGHT_UNDO_MAX + 3; i++) stroke(&f, &u, i % 2 == 0 ? &up : &erase, 30, 30);   /* each changes the node */
    CHECK_EQ_INT(u.count, LIGHT_UNDO_MAX);   /* the oldest go */
    light_undo_clear(&u);
    CHECK_EQ_INT(u.count, 0);
    free(start), free(erased);
    light_track_free(&f);
}

/* ---- the band's selection (editor/light_clip.c) ---- */
enum { R_ALL = LT_POINTS - 1 };

/* node n's point p is made as 2 n + p: a made light that changes along the road */
static void made_slope(void)
{
    for (unsigned n = 0; n < NODES; n++)
        for (int p = 0; p < LT_POINTS; p++) made[n * LT_POINTS + p] = (unsigned char)(2 * n + (unsigned)p);
}

/* the light the file leaves at a node's point */
static int cell(const LightTrack *f, int time, unsigned node, int point)
{
    static unsigned char out[NODES * LT_POINTS], marks[NODES * LT_POINTS];
    light_band_cells(f, time, made, NODES, out, marks);
    return out[node * LT_POINTS + (unsigned)point];
}

static void pasted_cells_equal_the_copied_ones(void)   /* from cells nobody painted too: the owner's case */
{
    LightTrack f;
    char why[LT_WHY] = "";
    parse(&f, "track CY1\ntime B\n  brightness 0 9 50\n  rows 4 6 200 200 200 200 200 200 200 200 200 200 200\ntime A\n");
    made_slope();
    const LightSel s = { 3, 7, ROW_CITY, ROW_C };
    LightClip c = { 0 };
    CHECK(light_clip_copy(&c, &f, LT_TIME_B, made, NODES, &s));
    CHECK_EQ_INT(c.nodes, 5);
    CHECK(light_clip_paste(&f, LT_TIME_A, made, NODES, &c, 20, 0, why, sizeof why));
    for (unsigned k = 0; k < 5; k++)
        for (int r = ROW_CITY; r <= ROW_C; r++) CHECK_EQ_INT(cell(&f, LT_TIME_A, 20 + k, light_band_row_point[r]), cell(&f, LT_TIME_B, 3 + k, light_band_row_point[r]));
    CHECK_EQ_INT(cell(&f, LT_TIME_A, 20, light_band_row_point[0]), 2 * 20 + light_band_row_point[0]);   /* a row not copied */
    CHECK_EQ_INT(cell(&f, LT_TIME_A, 25, 0), 50);   /* past the stretch */
    light_clip_free(&c);
    light_track_free(&f);
}

static void paste_goes_on_across_node_0_or_stops_at_the_end(void)
{
    LightTrack f;
    char why[LT_WHY] = "";
    parse(&f, "track CY1\ntime B\n  rows 0 3 9 9 9 9 9 9 9 9 9 9 9\n");
    made_slope();
    const LightSel s = { 0, 3, 0, R_ALL };
    LightClip c = { 0 };
    CHECK(light_clip_copy(&c, &f, LT_TIME_B, made, NODES, &s));
    CHECK_EQ_INT(light_clip_lands(&c, NODES - 2, NODES, 0), 2);
    CHECK_EQ_INT(light_clip_lands(&c, NODES - 2, NODES, 1), 4);
    CHECK(light_clip_paste(&f, LT_TIME_B, made, NODES, &c, NODES - 2, 0, why, sizeof why));
    CHECK_EQ_INT(cell(&f, LT_TIME_B, NODES - 1, 0), 9);
    CHECK_EQ_INT(cell(&f, LT_TIME_B, 4, 0), 8);
    light_track_free(&f);
    parse(&f, "track TR1\ntime B\n");
    CHECK(light_clip_paste(&f, LT_TIME_B, made, NODES, &c, NODES - 2, 1, why, sizeof why));
    CHECK_EQ_INT(cell(&f, LT_TIME_B, NODES - 2, 0), 9);
    CHECK_EQ_INT(cell(&f, LT_TIME_B, 1, 0), 9);
    CHECK_EQ_INT(cell(&f, LT_TIME_B, 2, 0), 4);
    light_clip_free(&c);
    light_track_free(&f);
}

static void delete_brings_the_light_back_without_the_retouches(void)
{
    LightTrack f;
    char why[LT_WHY] = "";
    parse(&f, "track CY1\ntime B\n  brightness 0 39 50\n  rows 4 20 200 200 200 200 200 200 200 200 200 200 200\n  rows 8 9 60 60 60 60 60 60 60 60 60 60 60\n  paint 11 7 0 0 0 0 0 0 0 0 0 0\n");
    made_slope();
    const LightSel s = { 8, 12, 0, R_ALL };
    CHECK(light_clip_delete(&f, LT_TIME_B, made, NODES, &s, why, sizeof why));
    for (unsigned n = 8; n <= 12; n++) CHECK_EQ_INT(cell(&f, LT_TIME_B, n, 0), (2 * n + 1) / 2);   /* made under its brightness */
    CHECK_EQ_INT(cell(&f, LT_TIME_B, 7, 0), 100);
    CHECK_EQ_INT(cell(&f, LT_TIME_B, 13, 0), 100);
    CHECK_EQ_INT(light_track_count(&f, LT_TIME_B, LT_PAINT), 0);
    CHECK_EQ_INT(light_track_count(&f, LT_TIME_B, LT_ROWS), 2);   /* 4..7 and 13..20; the second line was inside */
    CHECK_EQ_INT(light_track_count(&f, LT_TIME_B, LT_BRIGHTNESS), 1);
    light_track_free(&f);
}

static void delete_of_some_points_keeps_the_others(void)
{
    LightTrack f;
    char why[LT_WHY] = "";
    parse(&f, "track CY1\ntime B\n  rows 4 20 200 200 200 200 200 200 200 200 200 200 200\n  rows 9 9 60 60 60 60 60 60 60 60 60 60 60\n");
    made_slope();
    const LightSel s = { 8, 10, ROW_C, ROW_C };
    CHECK(light_clip_delete(&f, LT_TIME_B, made, NODES, &s, why, sizeof why));
    for (unsigned n = 8; n <= 10; n++) CHECK_EQ_INT(cell(&f, LT_TIME_B, n, 0), 2 * n);
    CHECK_EQ_INT(cell(&f, LT_TIME_B, 8, 1), 200);
    CHECK_EQ_INT(cell(&f, LT_TIME_B, 9, 1), 60);   /* the later line still wins */
    CHECK_EQ_INT(cell(&f, LT_TIME_B, 10, 1), 200);
    CHECK_EQ_INT(cell(&f, LT_TIME_B, 11, 0), 200);
    light_track_free(&f);
}

int main(void)
{
    pasted_cells_equal_the_copied_ones();
    paste_goes_on_across_node_0_or_stops_at_the_end();
    delete_brings_the_light_back_without_the_retouches();
    delete_of_some_points_keeps_the_others();
    footprint_is_what_a_dab_reaches();
    undo_gives_the_file_back();
    redo_in_the_order_made();
    flatten_one_column();
    flatten_counts_what_is_under();
    smooth_blurs_a_step();
    smooth_keeps_level_and_ends();
    lighten_and_darken();
    soft_edge_and_points();
    erase();
    paint_lines_written();
    return TEST_REPORT();
}

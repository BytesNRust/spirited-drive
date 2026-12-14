/*
 * The light brush (editor/light_brush.c): a stroke over the cells of the light band, and the `paint` lines it writes in the track's file (light_track_set_paint).
 */
#include "light_brush.h"
#include "light_band.h"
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

static void flatten_one_column(void)   /* the owner's case: point 8 from 0 to 255 over dozens of nodes, one drag */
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

int main(void)
{
    flatten_one_column();
    flatten_counts_what_is_under();
    lighten_and_darken();
    soft_edge_and_points();
    erase();
    paint_lines_written();
    return TEST_REPORT();
}

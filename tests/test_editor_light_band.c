/*
 * The light band's model (editor/light_band.c): the made rows with the file's `rows` lines and then its `brightness` lines over them, in file order, as the game applies them; and the view's
 * zoom and pan over the road.
 */
#include "light_band.h"
#include "test.h"

#include <string.h>

enum { NODES = 40 };

static const char FILE_TEXT[] =
    "track CY1\n"
    "time B\n"
    "  brightness 0 9 50\n"                                             /* first brightness, after every rows line */
    "  rows 4 6 100 101 102 103 104 105 106 107 108 109 110\n"
    "  rows 5 5 200 200 200 200 200 200 200 200 200 200 200\n"         /* the later rows line wins */
    "  brightness 5 7 300 right\n"                                      /* over the first one: p1..p5, clamped to 255 */
    "  brightness 30 30 0 p0\n"
    "time N\n"
    "  brightness 0 39 10\n";

static unsigned char made[NODES * LT_POINTS], out[NODES * LT_POINTS], marks[NODES * LT_POINTS];

static int at(unsigned node, int point) { return out[node * LT_POINTS + (unsigned)point]; }
static int mark(unsigned node, int point) { return marks[node * LT_POINTS + (unsigned)point]; }

static void cells(void)
{
    LightTrack f;
    char why[LT_WHY] = "";
    CHECK(light_track_parse(FILE_TEXT, sizeof FILE_TEXT - 1, NODES, &f, why, sizeof why));
    for (int i = 0; i < NODES * LT_POINTS; i++) made[i] = 90;
    light_band_cells(&f, LT_TIME_B, made, NODES, out, marks);
    CHECK_EQ_INT(at(20, 0), 90);
    CHECK_EQ_INT(mark(20, 0), 0);
    CHECK_EQ_INT(at(0, 0), 45);
    CHECK_EQ_INT(mark(0, 0), LIGHT_BAND_BRIGHTNESS);
    CHECK_EQ_INT(at(4, 2), 51);   /* 102 * 50 / 100 */
    CHECK_EQ_INT(mark(4, 2), LIGHT_BAND_ROWS | LIGHT_BAND_BRIGHTNESS);
    CHECK_EQ_INT(at(6, 0), 50);
    CHECK_EQ_INT(at(5, 0), 100);  /* the later rows line */
    CHECK_EQ_INT(at(5, 1), 255);  /* 200 * 50 / 100 * 3 = 300 */
    CHECK_EQ_INT(at(5, 6), 100);  /* not the right strip */
    CHECK_EQ_INT(at(7, 5), 135);  /* 90 / 2 * 3 */
    CHECK_EQ_INT(at(30, 0), 0);
    CHECK_EQ_INT(at(30, 1), 90);
    CHECK_EQ_INT(mark(30, 1), 0);
    light_band_cells(&f, LT_TIME_A, made, NODES, out, marks);   /* a time with no block: the made rows */
    CHECK(memcmp(out, made, sizeof out) == 0);
    light_track_free(&f);
}

static void view(void)
{
    LightBandView v;
    light_band_whole(&v, 200, 400);
    CHECK(v.first == 0.0 && v.px == 2.0);
    CHECK_EQ_INT((int)light_band_node_at(&v, 0, 200), 0);
    CHECK_EQ_INT((int)light_band_node_at(&v, 399.9, 200), 199);
    CHECK_EQ_INT((int)light_band_node_at(&v, 1000, 200), 199);
    CHECK_EQ_INT((int)light_band_node_at(&v, -5, 200), 0);

    light_band_zoom(&v, 100, 4.0, 200, 400);   /* node 50 was at pixel 100: it stays */
    CHECK(v.px == 8.0);
    CHECK_EQ_INT((int)light_band_node_at(&v, 100.5, 200), 50);
    light_band_pan(&v, 80, 200, 400);   /* dragged right: the left edge goes back ten nodes */
    CHECK(v.first == 27.5);
    light_band_pan(&v, 1e6, 200, 400);
    CHECK(v.first == 0.0);
    light_band_pan(&v, -1e6, 200, 400);
    CHECK(v.first == 150.0);   /* 400 px show 50 nodes */
    light_band_zoom(&v, 0, 1000.0, 200, 400);
    CHECK(v.px == LIGHT_BAND_MAX_PX);
    light_band_zoom(&v, 0, 1e-6, 200, 400);
    CHECK(v.px == 2.0 && v.first == 0.0);
    v.px = 8.0, v.first = 180.0;
    light_band_fit(&v, 200, 400);
    CHECK(v.first == 150.0);

    CHECK_EQ_INT((int)light_band_step(48, 40), 1);
    CHECK_EQ_INT((int)light_band_step(8, 40), 5);
    CHECK_EQ_INT((int)light_band_step(4, 40), 10);
    CHECK_EQ_INT((int)light_band_step(0.4, 40), 100);
    CHECK_EQ_INT((int)light_band_step(0.01, 40), 1000);
}

int main(void)
{
    cells();
    view();
    return TEST_REPORT();
}

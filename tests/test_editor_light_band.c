/*
 * The light band's model (editor/light_band.c): the made rows with the file's `rows` lines and then its `brightness` lines over them, in file order, as the game applies them; and the view's
 * zoom and pan over the road.
 */
#include "light_band.h"
#include "light_track_copy.h"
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
    "  paint 30 0 0 -200 0 0 0 0 0 0 0 0\n"
    "  paint 8 50 0 0 0 0 0 0 0 0 0 0\n"
    "  paint 8 0 0 0 0 0 0 0 0 0 0 0\n"                               /* the later line of a node replaces it, a 0 too */                           /* the painted layer: added after the brightness lines, clamped */
    "  paint 0 10 0 0 0 0 0 0 0 0 0 0\n"
    "  paint 5 0 7 0 0 0 0 0 0 0 0 255\n"
    "  paint 40 0 0 0 0 0 0 0 0 0 0 0\n"                              /* a node past the track: a bad line, not painted */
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
    CHECK_EQ_INT(at(0, 0), 55);
    CHECK_EQ_INT(mark(0, 0), LIGHT_BAND_BRIGHTNESS | LIGHT_BAND_PAINT);
    CHECK_EQ_INT(mark(0, 1), LIGHT_BAND_BRIGHTNESS);   /* a 0 offset paints nothing */
    CHECK_EQ_INT(at(4, 2), 51);   /* 102 * 50 / 100 */
    CHECK_EQ_INT(mark(4, 2), LIGHT_BAND_ROWS | LIGHT_BAND_BRIGHTNESS);
    CHECK_EQ_INT(at(6, 0), 50);
    CHECK_EQ_INT(at(5, 0), 100);  /* the later rows line */
    CHECK_EQ_INT(at(5, 1), 255);  /* 200 * 50 / 100 * 3 = 300 */
    CHECK_EQ_INT(at(5, 6), 100);  /* not the right strip */
    CHECK_EQ_INT(at(7, 5), 135);  /* 90 / 2 * 3 */
    CHECK_EQ_INT(at(30, 0), 0);
    CHECK_EQ_INT(at(30, 1), 90);
    CHECK_EQ_INT(at(30, 2), 0);    /* 90 - 200 */
    CHECK_EQ_INT(mark(30, 2), LIGHT_BAND_PAINT);
    CHECK_EQ_INT(at(5, 10), 255);  /* + 255 */
    CHECK_EQ_INT(light_track_count(&f, LT_TIME_B, LT_PAINT), 5);
    CHECK_EQ_INT(at(8, 0), 45);
    CHECK_EQ_INT(mark(8, 0), LIGHT_BAND_BRIGHTNESS);
    CHECK_EQ_INT(light_track_count(&f, LT_TIME_B, LT_BAD), 1);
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

// a brush of a few nodes on the whole of a long track is under a pixel wide: its frame is widened to be seen, inside the band
static void test_footprint_frame(void)
{
    double a, b;
    light_band_frame(100.0, 140.0, 5.0, 0.0, 383.0, &a, &b);
    CHECK_EQ_INT((int)a, 100); CHECK_EQ_INT((int)b, 140);
    light_band_frame(200.0, 200.5, 5.0, 0.0, 383.0, &a, &b);
    CHECK_EQ_INT((int)(b - a + 0.5), 5);
    CHECK_EQ_INT((int)(a + 0.5 * (b - a)), 200);
    light_band_frame(-8.0, 0.2, 5.0, 0.0, 383.0, &a, &b);
    CHECK_EQ_INT((int)a, 0); CHECK_EQ_INT((int)b, 5);
    light_band_frame(382.8, 390.0, 5.0, 0.0, 383.0, &a, &b);
    CHECK_EQ_INT((int)a, 378); CHECK_EQ_INT((int)b, 383);
}

/* a tunnel's cells show what the game draws there: the row x the zone's light, in its colour, a gradient's steps between the road's and the tunnel's */
static void tunnels(void)
{
    static const char TEXT[] =
        "track CY1\n"
        "tunnel 2 9 gradient 0\n"
        "tunnel 12 19 gradient 0\n"
        "tunnel 22 29 gradient 3\n"
        "tunnel 32 35 lit\n"
        "time B\n"
        "  tunnel_look 70\n"
        "  tunnel_look 12 19 150 ff0000\n"
        "  tunnel_look 14 15 200\n"
        "time C\n"
        "  brightness 0 39 100\n";
    LightTrack f;
    char why[LT_WHY] = "";
    CHECK(light_track_parse(TEXT, sizeof TEXT - 1, NODES, &f, why, sizeof why));
    static LightBandTunnel t[NODES];
    light_band_tunnels(&f, LT_TIME_B, NODES, t);
    CHECK(!t[1].inside && !t[10].inside && !t[21].inside && !t[30].inside);
    CHECK(!t[32].inside && !t[35].inside);   /* a lit hall with no look of its own */
    CHECK(t[2].inside && t[9].inside);
    CHECK_EQ_INT(light_band_lit(&t[2], 255), 179);   /* the time's default look: 255 x 70 % */
    CHECK_EQ_INT(light_band_lit(&t[2], 100), 70);
    CHECK_EQ_INT(light_band_lit(&t[13], 100), 150);
    CHECK_EQ_INT(light_band_lit(&t[13], 200), 255);   /* capped */
    CHECK(t[13].cast[0] == 1.0f && t[13].cast[1] == 0.0f && t[13].cast[2] == 0.0f);
    CHECK_EQ_INT(light_band_lit(&t[14], 100), 200);   /* a stretch of its own inside the tunnel */
    CHECK(t[2].cast[0] == 1.0f && t[2].cast[2] == 1.0f);
    CHECK_EQ_INT(light_band_lit(&t[22], 200), 185);   /* a quarter of the way: 92.5 % */
    CHECK_EQ_INT(light_band_lit(&t[23], 200), 170);
    CHECK_EQ_INT(light_band_lit(&t[29], 200), 185);
    CHECK_EQ_INT(light_band_lit(&t[25], 200), 140);
    light_band_tunnels(&f, LT_TIME_C, NODES, t);
    CHECK(t[2].inside && t[2].percent > 3.9 && t[2].percent < 3.95);   /* no tunnel_look at all: the dark default */

    /* the Tunnels table's row of a node: a stretch's own row before its tunnel's */
    LightTrackLookRow rows[2 * LT_MAX_PER_TIME];
    const int n = light_track_look_rows(&f, rows, 2 * LT_MAX_PER_TIME);
    int r = light_band_row_of(&f, 3);
    CHECK(r >= 0 && r < n && rows[r].from == 2 && rows[r].to == 9);
    r = light_band_row_of(&f, 13);
    CHECK(r >= 0 && rows[r].from == 12 && rows[r].to == 19);
    r = light_band_row_of(&f, 15);
    CHECK(r >= 0 && rows[r].from == 14 && rows[r].to == 15);
    CHECK_EQ_INT(light_band_row_of(&f, 10), -1);
    light_track_free(&f);
}

/* a tunnel node's walls written 0 beyond a lit foot are no data: the game draws them lit, so the band shows that, not 0 */
static void no_data(void)
{
    static const char TEXT[] = "track CY1\ntunnel 2 9 gradient 0\ntunnel 32 35 lit\ntime B\n  tunnel_look 70\n";
    static const char NONE[] = "track CY1\ntime B\n  brightness 0 39 100\n";
    static LightBandTunnel t[NODES];
    static unsigned char c[NODES * LT_POINTS];
    memset(c, 0, sizeof c);
    c[3 * LT_POINTS + 2] = 100;    /* a lit foot on the right only */
    c[4 * LT_POINTS + 2] = 63;     /* a foot under 64: a real 0 */
    c[10 * LT_POINTS + 2] = 100;   /* outside every tunnel */
    c[33 * LT_POINTS + 7] = 100;   /* a lit hall, the left foot: no tunnel to the game */
    LightTrack f;
    char why[LT_WHY] = "";
    CHECK(light_track_parse(TEXT, sizeof TEXT - 1, NODES, &f, why, sizeof why));
    light_band_tunnels(&f, LT_TIME_B, NODES, t);
    int none = 0;
    CHECK_EQ_INT(light_band_drawn(t, c, 3, 4, &none), 179);   /* 255 x the tunnel's 70 % */
    CHECK(none);
    CHECK_EQ_INT(light_band_drawn(t, c, 3, 8, &none), 0);     /* the other wall's foot is 0 */
    CHECK(!none);
    CHECK_EQ_INT(light_band_drawn(t, c, 3, 0, &none), 0);     /* the road */
    CHECK_EQ_INT(light_band_drawn(t, c, 3, 2, &none), 70);    /* the foot itself */
    CHECK_EQ_INT(light_band_drawn(t, c, 4, 4, &none), 0);
    CHECK_EQ_INT(light_band_drawn(t, c, 10, 4, &none), 0);
    CHECK(!none);
    CHECK_EQ_INT(light_band_drawn(t, c, 33, 9, &none), 0);
    CHECK(!none);
    light_track_free(&f);

    /* a file with no tunnel lines: the rows say where the tunnels are, as in the game */
    CHECK(light_track_parse(NONE, sizeof NONE - 1, NODES, &f, why, sizeof why));
    light_band_tunnels(&f, LT_TIME_B, NODES, t);
    CHECK_EQ_INT(light_band_drawn(t, c, 3, 4, &none), 255);
    CHECK(none);
    CHECK_EQ_INT(light_band_drawn(t, c, 4, 4, &none), 0);
    CHECK(!none);
    light_track_free(&f);
}

int main(void)
{
    test_footprint_frame();
    cells();
    view();
    tunnels();
    no_data();
    return TEST_REPORT();
}

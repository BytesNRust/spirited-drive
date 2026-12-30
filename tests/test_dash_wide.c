/* The wide dash art over the wide frame: where each pixel lands, its alpha and the palette. */
#include "game/race/dash_mask.h"
#include "game/sys/palette.h"
#include "game/viewer/dash_wide.h"
#include "game/viewer/screen_layout.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { KEY = 0xff, BLACK = 0, WHITE = 1, GREY = 2, RED = 3 };

static DashWide art;

static void put(uint8_t *rgba, int x, int y, int r, int g, int b, int a)
{
    uint8_t *p = rgba + 4 * ((size_t)y * DASH_WIDE_W + x);
    p[0] = (uint8_t)r, p[1] = (uint8_t)g, p[2] = (uint8_t)b, p[3] = (uint8_t)a;
}

static const float DEG = 3.14159265f / 180.0f;

/* the blade: where its pivot is read, what a picture of it measures, which key stands for a place of the sweep and how it
 * lands on the frame */
static void hide(void)
{
    DashWidePoly box[DASH_WIDE_HIDES];
    const char text[] = "mirror=985 120\nhide=185 368 388 368 388 478\nwiper=467 400\nhide=1316 338 1344 338 1344 442 1316 442\nhide=1 2 3 4\nhide=1 2 3 4 5\n";
    CHECK_EQ_INT(dash_wide_hide_read(text, sizeof text - 1, box, DASH_WIDE_HIDES), 2);   /* three corners or more, in pairs */
    CHECK_EQ_INT(box[0].count, 3);
    CHECK_EQ_INT(box[0].x[0], 185);
    CHECK_EQ_INT(box[0].y[2], 478);
    CHECK_EQ_INT(box[1].count, 4);
    CHECK_EQ_INT(dash_wide_hide_read("mirror=1 2 3\n", 13, box, DASH_WIDE_HIDES), 0);
    CHECK_EQ_INT(dash_wide_hide_read(text, sizeof text - 1, box, 1), 1);   /* only as many as there is room for */
    const char far[] = "hide=-2000000000 -2000000000 2000000000 -2000000000 2000000000 2000000000\n";
    CHECK_EQ_INT(dash_wide_hide_read(far, sizeof far - 1, box, DASH_WIDE_HIDES), 1);   /* held inside the art */
    CHECK_EQ_INT(box[0].x[0], 0);
    CHECK_EQ_INT(box[0].y[0], 0);
    CHECK_EQ_INT(box[0].x[1], DASH_WIDE_W);
    CHECK_EQ_INT(box[0].y[2], DASH_WIDE_H);
    /* a slanted edge: the pixel is in when its middle is */
    const DashWidePoly tri = { 3, { 0, 10, 0 }, { 0, 0, 10 } };
    CHECK(dash_wide_inside(&tri, 0, 0));
    CHECK(dash_wide_inside(&tri, 8, 0));
    CHECK(!dash_wide_inside(&tri, 9, 9));
    CHECK(!dash_wide_inside(&tri, 10, 0));
}

/* a door mirror's picture laid on the art: its own pixels, blended by their alpha, and the art's everywhere else */
static void over(void)
{
    uint8_t *const a = calloc(DASH_WIDE_W * DASH_WIDE_H, 4), *const o = calloc(DASH_WIDE_W * DASH_WIDE_H, 4);
    put(a, 0, 0, 10, 20, 30, 255);
    put(a, 1, 0, 10, 20, 30, 255);
    put(o, 1, 0, 200, 100, 50, 255);   /* solid: the picture's */
    put(o, 2, 0, 200, 100, 50, 255);   /* on a clear pixel */
    put(a, 3, 0, 0, 0, 0, 255);
    put(o, 3, 0, 200, 100, 50, 128);   /* half: half way */
    put(o, 4, 0, 200, 100, 50, 128);   /* a soft edge over nothing keeps its colour and alpha */
    dash_wide_over(a, o);
    CHECK_EQ_INT(a[0], 10); CHECK_EQ_INT(a[3], 255);
    CHECK_EQ_INT(a[4], 200); CHECK_EQ_INT(a[5], 100);
    CHECK_EQ_INT(a[8], 200); CHECK_EQ_INT(a[11], 255);
    CHECK_EQ_INT(a[12], 100); CHECK_EQ_INT(a[13], 50); CHECK_EQ_INT(a[15], 255);
    CHECK_EQ_INT(a[16], 200); CHECK_EQ_INT(a[19], 128);
    free(a);
    free(o);
}

static void blade(const uint8_t *palette, const uint8_t *usable)
{
    int x = -1, y = -1;
    const char text[] = "mirror=985 120\nwiper=467 400\n";
    CHECK(dash_wide_pivot_read(text, sizeof text - 1, &x, &y));
    CHECK_EQ_INT(x, 467);
    CHECK_EQ_INT(y, 400);
    CHECK(!dash_wide_pivot_read("mirror=985 120\n", 15, &x, &y));

    uint8_t *rgba = calloc((size_t)DASH_WIDE_W * DASH_WIDE_H, 4);
    uint8_t *frame = malloc((size_t)1120 * 480);
    if (rgba == NULL || frame == NULL) exit(1);
    DashBladeShape shape = { 0 };
    CHECK(!dash_wide_blade_measure(rgba, 500, 300, &shape));
    for (int i = 560; i <= 600; i++) put(rgba, i, 300, 255, 255, 255, 255);   /* right of the pivot (500, 300) */
    CHECK(dash_wide_blade_measure(rgba, 500, 300, &shape));
    CHECK(fabsf(shape.angle) < 0.001f);
    CHECK(shape.plane == shape.angle);   /* with no angle on the glass given, the screen's */
    CHECK(fabsf(shape.len - 100.0f) < 0.5f);
    CHECK(dash_wide_blade_measure(rgba, 580, 400, &shape));   /* from below: straight up */
    CHECK(fabsf(shape.angle - 90.0f * DEG) < 0.001f);

    /* parked, then three keys: the screen's angle, the reach, the angle on the glass the sweep goes by */
    const DashBladeShape s[4] = { { 10 * DEG, 500, 0 }, { 20 * DEG, 400, 34 * DEG }, { 60 * DEG, 260, 74 * DEG }, { 110 * DEG, 300, 97 * DEG } };
    float turn = 9, scale = 9;
    CHECK_EQ_INT(dash_wide_blade_pick(s, 4, 0.0f, &turn, &scale), 0);   /* at rest: the original's blade as it is */
    CHECK(turn == 0.0f && scale == 1.0f);
    CHECK_EQ_INT(dash_wide_blade_pick(s, 4, 1.0f, &turn, &scale), 3);   /* the top: the last key, unturned */
    CHECK(fabsf(turn) < 0.001f && fabsf(scale - 1.0f) < 0.001f);
    CHECK_EQ_INT(dash_wide_blade_pick(s, 4, 0.5f, &turn, &scale), 1);   /* 48.5 on the glass: the 34 key, on towards the 74 one */
    CHECK(fabsf(turn - 14.5f * DEG) < 0.001f);                          /* the screen's angle there, between the two keys' */
    CHECK(fabsf(scale - 349.25f / 400.0f) < 0.001f);                    /* and their reach */
    CHECK_EQ_INT(dash_wide_blade_pick(s, 4, 0.1f, &turn, &scale), 1);   /* 9.7: still under the lowest key, above the parked one */
    CHECK(fabsf(turn + (10.0f - 100.0f / 34.0f * 0.97f) * DEG) < 0.001f);
    CHECK(fabsf(scale - (500.0f - 100.0f * 9.7f / 34.0f) / 400.0f) < 0.001f);
    CHECK_EQ_INT(dash_wide_blade_pick(s, 1, 0.5f, &turn, &scale), 0);   /* no keys: it stays parked */
    CHECK(turn == 0.0f && scale == 1.0f);

    float on_glass[DASH_WIDE_BLADES] = { 0 };
    const char lines[] = "wiper=675 346\r\nwiper_angles=0 34 74 97 115\r\n";
    CHECK_EQ_INT(dash_wide_angles_read(lines, sizeof lines - 1, on_glass, DASH_WIDE_BLADES), 5);
    CHECK(fabsf(on_glass[4] - 115 * DEG) < 0.001f && fabsf(on_glass[1] - 34 * DEG) < 0.001f);
    CHECK(dash_wide_pivot_read(lines, sizeof lines - 1, &x, &y) && x == 675 && y == 346);
    CHECK_EQ_INT(dash_wide_angles_read("wiper=1 2\n", 10, on_glass, DASH_WIDE_BLADES), 0);

    DashWide d = { 0 };
    CHECK(dash_wide_take(&d, rgba));
    dash_wide_colours(&d, palette, usable);
    const int width = 1120, drop = 25;   /* frame (x, y) shows art (x + 112, y + 71) */
    DashBladePose pose = { 500, 300, 90 * DEG, 1 };
    memset(frame, KEY, (size_t)width * 480);
    dash_wide_blade_rows(&d, frame, width, drop, &pose, KEY, -1, 0, 480);
    CHECK_EQ_INT(frame[(size_t)(220 - 71) * width + 500 - 112], WHITE);   /* turned up: 80 px over the pivot */
    CHECK_EQ_INT(frame[(size_t)(300 - 71) * width + 580 - 112], KEY);
    pose.scale = 2;
    memset(frame, KEY, (size_t)width * 480);
    dash_wide_blade_rows(&d, frame, width, drop, &pose, KEY, -1, 0, 480);
    CHECK_EQ_INT(frame[(size_t)(140 - 71) * width + 500 - 112], WHITE);   /* twice the reach */
    memset(frame, GREY, (size_t)width * 480);
    dash_wide_blade_rows(&d, frame, width, drop, &pose, KEY, -1, 0, 480);
    CHECK_EQ_INT(frame[(size_t)(140 - 71) * width + 500 - 112], GREY);    /* the dash hides it */
    dash_wide_blade_rows(&d, frame, width, drop, &pose, -1, 7, 0, 480);
    CHECK_EQ_INT(frame[(size_t)(140 - 71) * width + 500 - 112], 7);
    CHECK_EQ_INT(frame[(size_t)(300 - 71) * width + 580 - 112], GREY);
    dash_wide_free(&d);
    free(rgba);
    free(frame);
}

static int alpha_at(const uint8_t *rgba, int x, int y) { return rgba[4 * ((size_t)y * DASH_WIDE_W + x) + 3]; }
static int red_at(const uint8_t *rgba, int x, int y) { return rgba[4 * ((size_t)y * DASH_WIDE_W + x)]; }

/* the body the art shows takes the car's paint: what the mask marks, nothing else */
static void paint(void)
{
    uint8_t *rgba = calloc(1, 4 * (size_t)DASH_WIDE_W * DASH_WIDE_H), *mask = calloc(1, 4 * (size_t)DASH_WIDE_W * DASH_WIDE_H);
    put(rgba, 10, 400, 164, 24, 24, 255), put(mask, 10, 400, 255, 255, 255, 255);
    put(rgba, 20, 400, 164, 24, 24, 255);
    put(mask, 30, 400, 255, 255, 255, 255);   /* marked, and clear in the art */
    const uint8_t blue[3] = { 20, 40, 160 };
    dash_wide_paint(rgba, mask, blue);
    const uint8_t *const body = rgba + 4 * ((size_t)400 * DASH_WIDE_W + 10);
    CHECK(body[2] > 100 && body[0] < 80 && body[3] == 255);
    CHECK_EQ_INT(red_at(rgba, 20, 400), 164);
    CHECK_EQ_INT(alpha_at(rgba, 30, 400), 0);
    /* a grey mask pixel is painted as that lightness, not its own: a dark band of the art takes the paint as the CD's does; white keeps its own */
    put(rgba, 40, 400, 0, 0, 0, 255), put(mask, 40, 400, 90, 90, 90, 255);
    put(rgba, 50, 400, 0, 0, 0, 255), put(mask, 50, 400, 255, 255, 255, 255);
    for (int x = 10; x < 30; x++) put(rgba, x, 401, 164, 24, 24, 255), put(mask, x, 401, 255, 255, 255, 255);   /* the body's main tone: red */
    put(rgba, 10, 400, 164, 24, 24, 255);
    dash_wide_paint(rgba, mask, blue);
    CHECK(rgba[4 * ((size_t)400 * DASH_WIDE_W + 40) + 2] > 100);
    CHECK(rgba[4 * ((size_t)400 * DASH_WIDE_W + 50) + 2] < 80);
    free(rgba), free(mask);
}

/* the frame zoomed about its bottom middle (screen_dash_zoom, the field of view's): each pixel takes the art's from where it was at no zoom, the art's first row
 * going on above it, and the blade with it */
static void zoomed(const uint8_t *palette, const uint8_t *usable)
{
    uint8_t *rgba = calloc((size_t)DASH_WIDE_W * DASH_WIDE_H, 4), *frame = malloc((size_t)1120 * 480);
    if (rgba == NULL || frame == NULL) return;
    const int width = 1120, drop = 25;
    put(rgba, 722, 501, 255, 255, 255, 255);   /* frame (660, 380) at twice: 100.5 / 2 right of the middle, 99.5 / 2 over the bottom */
    put(rgba, 673, 0, 255, 255, 255, 255);     /* frame (560, 0) at half: over the art's top */
    DashWide d = { 0 };
    CHECK(dash_wide_take(&d, rgba));
    dash_wide_colours(&d, palette, usable);
    screen_dash_zoom(2.0);
    memset(frame, GREY, (size_t)width * 480);
    dash_wide_rows(&d, frame, width, drop, KEY, 0, 480);
    CHECK_EQ_INT(frame[(size_t)380 * width + 660], WHITE);
    CHECK_EQ_INT(frame[(size_t)(501 - 96 + drop) * width + 722 - 112], GREY);   /* not where it is at no zoom */
    uint8_t box[1];
    box[0] = GREY;
    dash_wide_grab(&d, box, 660, 380, 1, 1, width, drop);
    CHECK_EQ_INT(box[0], WHITE);
    memset(frame, 0, (size_t)width * 480);
    dash_wide_class_rows(&d, frame, width, drop, 7, -1, NULL, 0, 480);
    CHECK_EQ_INT(frame[(size_t)380 * width + 660], 7);
    const DashBladePose pose = { 700, 500, 0, 1 };
    memset(frame, GREY, (size_t)width * 480);
    dash_wide_blade_rows(&d, frame, width, drop, &pose, -1, 7, 0, 480);
    CHECK_EQ_INT(frame[(size_t)380 * width + 660], 7);
    screen_dash_zoom(0.5);
    memset(frame, GREY, (size_t)width * 480);
    dash_wide_rows(&d, frame, width, drop, KEY, 0, 480);
    CHECK_EQ_INT(frame[560], WHITE);
    /* the mirror hangs where the zoomed dash puts its place; no higher than under the HUD bars */
    int mx = 0, my = 0;
    screen_dash_zoom(1.0);
    dash_wide_mirror_at(500, 130, width, drop, 100, &mx, &my);
    CHECK_EQ_INT(mx, 338);
    CHECK_EQ_INT(my, 59);
    screen_dash_zoom(0.8);
    dash_wide_mirror_at(500, 130, width, drop, 100, &mx, &my);
    CHECK_EQ_INT(mx, 372);
    CHECK_EQ_INT(my, 143);
    screen_dash_zoom(1.24);
    dash_wide_mirror_at(500, 130, width, drop, 100, &mx, &my);
    CHECK_EQ_INT(my, HUD_BAR_HEIGHT);
    screen_dash_zoom(1.0);
    dash_wide_free(&d);
    free(rgba);
    free(frame);
}

/* the race gives some entries to the cars' colours (palette_world_hide): the art of the dash takes none of them, though one has its very colour */
static void fit_keeps_off_the_cars_entries(void)
{
    uint8_t palette[768] = { 0 }, hidden[256] = { 0 };
    for (int i = 0; i < 256; i++) palette[3 * i] = palette[3 * i + 1] = palette[3 * i + 2] = 200;
    palette[3 * 10] = palette[3 * 10 + 1] = palette[3 * 10 + 2] = 0;   /* a car's black */
    palette[3 * 20] = palette[3 * 20 + 1] = palette[3 * 20 + 2] = 9;   /* the world's near black */
    hidden[10] = 1;
    palette_world_hide(hidden);
    DashWide d = { 0 };
    uint8_t *rgba = calloc((size_t)DASH_WIDE_W * DASH_WIDE_H, 4);
    CHECK(rgba != NULL && dash_wide_take(&d, rgba));
    if (rgba != NULL && d.index != NULL) {
        dash_wide_fit(&d, palette);
        CHECK_EQ_INT(d.index[0], 20);
    }
    palette_world_hide(NULL);
    dash_wide_free(&d);
    free(rgba);
}

static int bright(uint8_t entry) { return entry == WHITE; }

/* <car>_mask.png: the classes the art's pixels take at night, the dash mask's (dash_mask.h) */
static void class_mask(const uint8_t *palette, const uint8_t *usable)
{
    enum { DASH = 7, LIT = 9 };
    const int width = 1120, drop = 25;   /* frame (x, y) shows art (x + 112, y + 71) */
    uint8_t *rgba = calloc((size_t)DASH_WIDE_W * DASH_WIDE_H, 4), *mask = calloc((size_t)DASH_WIDE_W * DASH_WIDE_H, 1), *frame = malloc((size_t)width * 480);
    if (rgba == NULL || mask == NULL || frame == NULL) return;
    for (int x = 0; x < 6; x++) put(rgba, 112 + x, 71, 255, 255, 255, 255);
    put(rgba, 112 + 4, 71, 128, 128, 128, 255);   /* a dial's dark face */
    put(rgba, 112 + 6, 71, 255, 255, 255, 60);    /* under half: not the art's */
    mask[71 * DASH_WIDE_W + 112 + 0] = DASH_MASK_AUTO;
    mask[71 * DASH_WIDE_W + 112 + 1] = DASH_MASK_DASH;
    mask[71 * DASH_WIDE_W + 112 + 2] = DASH_MASK_LIT;
    mask[71 * DASH_WIDE_W + 112 + 3] = DASH_MASK_DIAL;
    mask[71 * DASH_WIDE_W + 112 + 4] = DASH_MASK_DIAL;
    mask[71 * DASH_WIDE_W + 112 + 5] = DASH_MASK_BLADE;
    mask[71 * DASH_WIDE_W + 112 + 6] = DASH_MASK_LIT;
    DashWide d = { 0 };
    CHECK(dash_wide_take(&d, rgba));
    CHECK(dash_wide_take_mask(&d, mask));
    dash_wide_colours(&d, palette, usable);
    memset(frame, 0, (size_t)width * 480);
    dash_wide_class_rows(&d, frame, width, drop, DASH, LIT, bright, 0, 480);
    const int want[7] = { DASH, DASH, LIT, LIT, DASH, DASH, 0 };
    for (int x = 0; x < 7; x++) CHECK_EQ_INT(frame[x], want[x]);
    memset(frame, 0, (size_t)width * 480);
    dash_wide_class_rows(&d, frame, width, drop, DASH, -1, NULL, 0, 480);   /* by day, or the gauges not lit: the mask changes nothing */
    for (int x = 0; x < 6; x++) CHECK_EQ_INT(frame[x], DASH);
    dash_wide_free(&d);
    free(rgba), free(mask), free(frame);
}

int main(void)
{
    uint8_t palette[768] = { 0, 0, 0, 255, 255, 255, 128, 128, 128, 255, 0, 0 };
    uint8_t usable[256] = { 0 };
    usable[BLACK] = usable[WHITE] = usable[GREY] = usable[RED] = 1;
    uint8_t *rgba = calloc((size_t)DASH_WIDE_W * DASH_WIDE_H, 4);
    uint8_t *frame = malloc((size_t)1120 * 480);
    if (rgba == NULL || frame == NULL) return 1;
    const int drop = 25, width = 1120;
    /* frame (x, y) shows art (x + (1344 - width) / 2, y + 96 - drop) */
    const int ax = 112, ay = 71;
    put(rgba, ax + 0, ay + 0, 255, 255, 255, 255);   /* frame (0, 0): opaque white */
    put(rgba, ax + 1, ay + 0, 250, 10, 10, 255);     /* (1, 0): nearly red, the palette's red */
    put(rgba, ax + 2, ay + 0, 255, 255, 255, 128);   /* (2, 0): half white over black */
    put(rgba, ax + 3, ay + 0, 255, 255, 255, 200);   /* (3, 0): over the glass, more than half */
    put(rgba, ax + 4, ay + 0, 255, 255, 255, 60);    /* (4, 0): over the glass, less than half */
    put(rgba, ax + 0, ay + 479, 255, 0, 0, 255);     /* the frame's last row */
    put(rgba, ax + 1119, ay + 0, 255, 0, 0, 255);    /* the frame's last column */

    CHECK(dash_wide_take(&art, rgba));
    dash_wide_colours(&art, palette, usable);
    memset(frame, BLACK, (size_t)width * 480);
    frame[3] = frame[4] = KEY;
    frame[5] = GREY;
    dash_wide_rows(&art, frame, width, drop, KEY, 0, 480);
    CHECK_EQ_INT(frame[0], WHITE);
    CHECK_EQ_INT(frame[1], RED);
    CHECK_EQ_INT(frame[2], GREY);
    CHECK_EQ_INT(frame[3], WHITE);
    CHECK_EQ_INT(frame[4], KEY);
    CHECK_EQ_INT(frame[5], GREY);   /* no art there: as it was */
    CHECK_EQ_INT(frame[(size_t)479 * width], RED);
    CHECK_EQ_INT(frame[1119], RED);

    memset(frame, BLACK, (size_t)width * 480);
    dash_wide_rows(&art, frame, width, drop, KEY, 1, 479);   /* a band writes its rows only */
    CHECK_EQ_INT(frame[0], BLACK);
    CHECK_EQ_INT(frame[(size_t)479 * width], BLACK);

    memset(frame, 0, (size_t)width * 480);
    dash_wide_class_rows(&art, frame, width, drop, 7, -1, NULL, 0, 480);
    CHECK_EQ_INT(frame[0], 7);
    CHECK_EQ_INT(frame[2], 7);
    CHECK_EQ_INT(frame[4], 0);
    CHECK_EQ_INT(frame[5], 0);

    /* another palette: the art is remade for it */
    uint8_t other[768] = { 255, 0, 0, 0, 0, 0, 128, 128, 128, 255, 255, 255 };
    dash_wide_colours(&art, other, usable);
    memset(frame, 1, (size_t)width * 480);
    dash_wide_rows(&art, frame, width, drop, KEY, 0, 1);
    CHECK_EQ_INT(frame[0], 3);
    CHECK_EQ_INT(frame[1], 0);

    /* a box of the frame (the map's back): the art over what the box holds, at the box's place */
    dash_wide_colours(&art, palette, usable);
    uint8_t box[4 * 2];
    memset(box, GREY, sizeof box);
    dash_wide_grab(&art, box, 1, 0, 4, 2, width, drop);
    CHECK_EQ_INT(box[0], RED);     /* frame (1, 0) */
    CHECK_EQ_INT(box[3], GREY);    /* (4, 0): a soft white over grey, still grey */
    CHECK_EQ_INT(box[4], GREY);    /* (1, 1): no art */
    memset(box, KEY, sizeof box);  /* BYTES-816: over a window the soft edge does not blend with the key's colour */
    dash_wide_grab(&art, box, 1, 0, 4, 2, width, drop);
    CHECK_EQ_INT(box[2], WHITE);   /* (3, 0): more than half */
    CHECK_EQ_INT(box[3], KEY);     /* (4, 0): less than half, still the window */

    /* the mirror's place, from the car's text file: centre x and top y in the art's pixels */
    int x = -1, y = -1, w = -1;
    const char text[] = "# visors\r\nmirror=985 120\r\n";
    CHECK(dash_wide_mirror_read(text, sizeof text - 1, &x, &y, &w));
    CHECK_EQ_INT(x, 985);
    CHECK_EQ_INT(y, 120);
    CHECK_EQ_INT(w, 0);   /* no width: today's size */
    CHECK(dash_wide_mirror_read("mirror=985 120 180", 18, &x, &y, &w));
    CHECK_EQ_INT(w, 180);
    CHECK(!dash_wide_mirror_read("mirror=985\n", 11, &x, &y, &w));
    CHECK(!dash_wide_mirror_read("", 0, &x, &y, &w));
    dash_wide_mirror_at(985, 120, width, drop, 210, &x, &y);
    CHECK_EQ_INT(x, 985 - 112 - 105);
    CHECK_EQ_INT(y, 120 - 96 + 25);
    dash_wide_mirror_at(1340, 0, width, drop, 210, &x, &y);   /* kept on the frame */
    CHECK_EQ_INT(x, width - 210);
    CHECK_EQ_INT(y, 0);

    hide();
    paint();
    class_mask(palette, usable);
    blade(palette, usable);

    dash_wide_free(&art);
    free(rgba);
    free(frame);
    zoomed(palette, usable);
    fit_keeps_off_the_cars_entries();
    over();
    return TEST_REPORT();
}

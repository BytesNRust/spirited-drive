/* The wide dash art over the wide frame: where each pixel lands, its alpha and the palette. */
#include "game/viewer/dash_wide.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { KEY = 0xff, BLACK = 0, WHITE = 1, GREY = 2, RED = 3 };

static DashWide art;

static void put(uint8_t *rgba, int x, int y, int r, int g, int b, int a)
{
    uint8_t *p = rgba + 4 * ((size_t)y * DASH_WIDE_W + x);
    p[0] = (uint8_t)r, p[1] = (uint8_t)g, p[2] = (uint8_t)b, p[3] = (uint8_t)a;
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
    dash_wide_class_rows(&art, frame, width, drop, 7, 0, 480);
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

    dash_wide_free(&art);
    free(rgba);
    free(frame);
    return TEST_REPORT();
}

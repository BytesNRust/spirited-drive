/* SPDX-License-Identifier: GPL-3.0-or-later */
/* dash.ini (core/formats/dash_spec.c): the dials, wheel, mirror and lever of a dashboard of the player's own art. */
#include "formats/dash_spec.h"
#include "formats/png.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SPEEDO "speedo = 200 300 160 300 240 300 200 mph\n"
#define TACH "tach = 440 300 410 330 470 330 8000\n"
#define WHEEL "wheel = 320 420\n"

static int read_text(const char *text, DashSpec *out, ExchangeError *err)
{
    memset(err, 0, sizeof *err);
    return dash_spec_read(text, strlen(text), out, err);
}

static void the_dials_are_read_from_their_painted_points(void)
{
    DashSpec s;
    ExchangeError err;
    CHECK_EQ_INT(read_text("# mine\r\n\r\n" SPEEDO TACH WHEEL, &s, &err), 1);
    CHECK_EQ_INT(s.speedo.x, 200);
    CHECK_EQ_INT(s.speedo.y, 300);
    CHECK_EQ_INT(s.speedo.radius, 40);                       /* to the painted 0 */
    CHECK(fabs(s.speedo.zero - 180) < 0.01);                 /* left of the centre */
    CHECK(fabs(s.speedo.sweep - 180) < 0.01);                /* over the top to the right */
    CHECK(fabs(s.speedo.per_100 - 180.0 / 200 * 100 / 1.609344) < 0.01);   /* degrees per 100 km/h */
    CHECK(fabs(s.tach.zero - 135) < 0.01);
    CHECK(fabs(s.tach.sweep - 270) < 0.01);                  /* the long way round, clockwise */
    CHECK(fabs(s.tach.per_100 - 270.0 / 8) < 0.01);          /* degrees per 1000 rpm */
    CHECK_EQ_INT(s.wheel_x, 320);
    CHECK_EQ_INT(s.wheel_y, 420);
    CHECK_EQ_INT(s.has_mirror, 0);
    CHECK_EQ_INT(s.donor_lever, 0);
}

static void the_mirror_the_lever_and_kmh_are_taken(void)
{
    DashSpec s;
    ExchangeError err;
    CHECK_EQ_INT(read_text("speedo=200 300 160 300 240 300 200 kmh\n" TACH WHEEL "mirror = 500 40 600 80\nlever = donor", &s, &err), 1);
    CHECK(fabs(s.speedo.per_100 - 90.0) < 0.01);
    CHECK_EQ_INT(s.has_mirror, 1);
    CHECK_EQ_INT(s.mirror[0], 500);
    CHECK_EQ_INT(s.mirror[3], 80);
    CHECK_EQ_INT(s.donor_lever, 1);
}

static void what_cannot_be_built_is_refused_with_its_line(void)
{
    static const struct { const char *text, *says; } BAD[] = {
        { TACH WHEEL, "speedo" },
        { SPEEDO WHEEL, "tach" },
        { SPEEDO TACH, "wheel" },
        { SPEEDO TACH WHEEL "horn = 1 2\n", "line 4" },
        { "speedo = 200 300 160 300 240 300 mph\n" TACH WHEEL, "line 1" },
        { "speedo = 200 300 160 300 240 300 200 knots\n" TACH WHEEL, "line 1" },
        { "speedo = 200 300 160 300 240 300 0 mph\n" TACH WHEEL, "line 1" },
        { "speedo = 200 300 200 300 240 300 200 mph\n" TACH WHEEL, "line 1" },   /* the 0 on the centre */
        { SPEEDO "tach = 440 300 410 330 470 330 8000 rpm\n" WHEEL, "line 2" },
        { SPEEDO TACH "wheel = 320\n", "line 3" },
        { SPEEDO TACH WHEEL "lever = mine\n", "line 4" },
        { SPEEDO TACH WHEEL "mirror = 1 2 3\n", "line 4" },
        { SPEEDO TACH WHEEL "figures = 300 360 10 18 12 00ff00\n", "line 4" },
        { SPEEDO TACH WHEEL "figures = 300 360 10 18 0 00ff00 002000\n", "line 4" },
        { SPEEDO TACH WHEEL "figures = 300 360 10 18 65 00ff00 002000\n", "line 4" },
        { SPEEDO TACH WHEEL "figures = 620 360 10 18 12 00ff00 002000\n", "line 4" },
        { SPEEDO TACH WHEEL "figures = 0 360 10 18 12 00ff00 002000\n", "line 4" },   /* too near the edge for the box the game redraws */
        { SPEEDO TACH WHEEL "figures = 300 360 10 18 12 00ff00 00200g\n", "line 4" },
        { SPEEDO TACH WHEEL "revbar = 600 300 100 10 ffcc00 ff0000 202020\n", "line 4" },
        { SPEEDO TACH WHEEL "revbar = 200 300 0 10 ffcc00 ff0000 202020\n", "line 4" },
        { SPEEDO TACH WHEEL "revbar = 200 300 100 10 ffcc00 ff0000\n", "line 4" },
    };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        DashSpec s;
        ExchangeError err;
        CHECK_EQ_INT(read_text(BAD[i].text, &s, &err), 0);
        CHECK(strstr(err.message, BAD[i].says) != NULL);
    }
}

/* figures and a rev bar: read, and the dials they stand in for are moved over them, so the game redraws them and the wheel passes in front */
static void figures_and_a_rev_bar_are_read(void)
{
    DashSpec s;
    ExchangeError err;
    CHECK_EQ_INT(read_text(SPEEDO TACH WHEEL, &s, &err), 1);
    CHECK_EQ_INT(s.figure_w, 0);
    CHECK_EQ_INT(s.bar_w, 0);
    CHECK_EQ_INT(read_text(SPEEDO TACH WHEEL "figures = 300 360 10 18 12 00ff00 002000\nrevbar = 200 300 100 10 ffcc00 ff0000 202020\n", &s, &err), 1);
    CHECK(s.figure_x == 300 && s.figure_y == 360 && s.figure_w == 10 && s.figure_h == 18 && s.figure_step == 12);
    CHECK(s.figure_lit[1] == 255 && s.figure_lit[0] == 0 && s.figure_dark[1] == 32);
    CHECK(s.speedo.x == 317 && s.speedo.y == 369 && s.speedo.radius == 18);
    CHECK(s.bar_x == 200 && s.bar_y == 300 && s.bar_w == 100 && s.bar_h == 10);
    CHECK(s.bar_lit[0] == 255 && s.bar_lit[1] == 0xcc && s.bar_red[0] == 255 && s.bar_red[1] == 0 && s.bar_dark[2] == 32);
    CHECK(s.tach.x == 250 && s.tach.y == 305 && s.tach.radius == 51);
    /* a bar whose box would leave the screen keeps the tach's place for its patch */
    CHECK_EQ_INT(read_text(SPEEDO TACH WHEEL "revbar = 200 440 240 10 ffcc00 ff0000 202020\n", &s, &err), 1);
    CHECK(s.tach.x == 440 && s.bar_w == 240);
}

static void the_points_are_written_as_they_are_read(void)
{
    DashPoints p, again;
    ExchangeError err;
    char text[512];
    dash_points_default(&p);
    size_t n = dash_points_write(&p, text, sizeof text);
    CHECK(n > 0 && n < sizeof text);
    CHECK_EQ_INT(dash_points_read(text, n, &again, &err), 1);
    CHECK(memcmp(&p, &again, sizeof p) == 0);
    p.kmh = 1, p.speed = 260, p.rpm = 9000, p.has_mirror = 0, p.donor_lever = 1, p.speedo[2] = 7;
    n = dash_points_write(&p, text, sizeof text);
    CHECK_EQ_INT(dash_points_read(text, n, &again, &err), 1);
    CHECK_EQ_INT(again.speedo[2], 7);
    CHECK_EQ_INT(again.speed, 260);
    CHECK_EQ_INT(again.kmh, 1);
    CHECK_EQ_INT(again.rpm, 9000);
    CHECK_EQ_INT(again.has_mirror, 0);
    CHECK_EQ_INT(again.donor_lever, 1);
    p.has_figures = 1, p.has_revbar = 1, p.figures[0] = 250, p.revbar[2] = 120, p.revbar_rgb[1][2] = 9;
    n = dash_points_write(&p, text, sizeof text);
    CHECK_EQ_INT(dash_points_read(text, n, &again, &err), 1);
    CHECK(again.has_figures && again.has_revbar && again.figures[0] == 250 && again.revbar[2] == 120 && again.revbar_rgb[1][2] == 9);
    CHECK(memcmp(p.figures_rgb, again.figures_rgb, sizeof p.figures_rgb) == 0);
    CHECK_EQ_INT((int)dash_points_write(&p, text, 8), 0);   /* it does not fit */
}

/* what the window starts from builds: inside the picture, with a mirror */
static void the_start_is_a_dashboard(void)
{
    DashPoints p;
    DashSpec s;
    ExchangeError err;
    char text[512];
    dash_points_default(&p);
    const size_t n = dash_points_write(&p, text, sizeof text);
    CHECK_EQ_INT(dash_spec_read(text, n, &s, &err), 1);
    CHECK_EQ_INT(s.has_mirror, 1);
    CHECK(s.speedo.radius > 0 && s.speedo.x - s.speedo.radius > 0 && s.speedo.y + s.speedo.radius < 480);
    CHECK(s.tach.radius > 0 && s.tach.x + s.tach.radius < 640);
}

static int file_write(const char *dir, const char *name, const void *bytes, size_t len)
{
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    const int ok = f != NULL && fwrite(bytes, 1, len, f) == len;
    return f != NULL && fclose(f) == 0 && ok;
}

static int picture_write(const char *dir, const char *name, const uint8_t *rgba, int w, int h)
{
    uint8_t *png = NULL;
    size_t len = 0;
    const int ok = png_write_rgba(rgba, (uint32_t)w, (uint32_t)h, &png, &len) == PNG_OK && file_write(dir, name, png, len);
    free(png);
    return ok;
}

/* what tests/studio_dash_new.sh builds from: a dashboard under a see-through windscreen, a square ring of a wheel and their dash.ini */
static int write_art(const char *dir)
{
    enum { W = 640, H = 480, SIDE = 160 };
    static uint8_t dash[4 * W * H], wheel[4 * SIDE * SIDE];
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = dash + 4 * (y * W + x);
            p[0] = p[1] = p[2] = 60, p[3] = y < 240 ? 0 : 255;
        }
    for (int y = 0; y < SIDE; y++)
        for (int x = 0; x < SIDE; x++) {
            const int rim = x < 12 || y < 12 || x >= SIDE - 12 || y >= SIDE - 12;
            uint8_t *p = wheel + 4 * (y * SIDE + x);
            p[0] = 20, p[1] = 20, p[2] = 20, p[3] = rim ? 255 : 0;
        }
    static const char INI[] = SPEEDO TACH WHEEL;
    return picture_write(dir, "dash.png", dash, W, H) && picture_write(dir, "wheel.png", wheel, SIDE, SIDE) && file_write(dir, "dash.ini", INI, sizeof INI - 1);
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "write") == 0) return write_art(argv[2]) ? 0 : 1;
    the_dials_are_read_from_their_painted_points();
    the_mirror_the_lever_and_kmh_are_taken();
    what_cannot_be_built_is_refused_with_its_line();
    figures_and_a_rev_bar_are_read();
    the_points_are_written_as_they_are_read();
    the_start_is_a_dashboard();
    return TEST_REPORT();
}

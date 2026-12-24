/* port: a car's own radar detector place (formats/radar_box.h) through the dashboard's load: `X,Y` moves the six lights there and draws a box
 * behind them with them, `off` draws no lights, and without it nothing changes. A made-up bank. */
#include "formats/radar_box.h"
#include "game/gfx/quad.h"
#include "game/race/car_struct.h"
#include "game/race/cockpit.h"

#include "test.h"

#include <stdint.h>
#include <string.h>

enum { SHAPES = 32, HEAD = 16, RECORD = 8 + 8 * COCKPIT_DASH_POINTS, POINTS_TYPE = 0x7c, PICTURE_TYPE = 0x7b, W = 640, H = 480,
       DASH = 1, SMLT = 4, SMDK = 5, BGLT = 6, BGDK = 7, BIG_W = 40, BIG_H = 10, SMALL_W = 8, SMALL_H = 8,
       ART = 7, DARK = 11, EDGE = 12, LIT = 9 };

static const char *const names[SHAPES] = { "!pal", "dash", "tach", "sped", "smlt", "smdk", "bglt", "bgdk", "gate", "gbak", "wstr", "wl06",
    "wl14", "wl22", "wl32", "wl45", "wr06", "wr14", "wr22", "wr32", "wr45", "num0", "num1", "num2", "num3", "num4", "num5", "num6",
    "num7", "num8", "num9", "numb" };

static uint8_t bank[0x10 + SHAPES * (8 + HEAD + RECORD) + 0x300 + W * H + 4 * BIG_W * BIG_H];
static size_t shape_at[SHAPES];

static void put32(uint8_t *p, int32_t v)
{
    const uint32_t u = (uint32_t)v;
    p[0] = (uint8_t)u, p[1] = (uint8_t)(u >> 8), p[2] = (uint8_t)(u >> 16), p[3] = (uint8_t)(u >> 24);
}

static size_t shape_bytes(int i)
{
    if (i == 0) return HEAD + 0x300;
    if (i == DASH) return HEAD + (size_t)W * H;
    if (i == BGLT || i == BGDK) return HEAD + BIG_W * BIG_H;
    if (i == SMLT || i == SMDK) return HEAD + SMALL_W * SMALL_H;
    return HEAD;
}

static const int light_x[6] = { 100, 150, 160, 170, 180, 190 };   /* the big one, then the five small: together x 100..198, y 300..310 */

static void make_bank(void)
{
    memset(bank, 0, sizeof bank);
    bank[8] = SHAPES;
    size_t at = 0x10 + 8 * SHAPES;
    for (int i = 0; i < SHAPES; i++) {
        const size_t n = shape_bytes(i);
        uint8_t *shape = bank + at;
        shape_at[i] = at;
        memcpy(bank + 0x10 + 8 * i, names[i], 4);
        put32(bank + 0x10 + 8 * i + 4, (int32_t)at);
        put32(shape, (int32_t)(n << 8));   /* its points record follows */
        shape[n] = POINTS_TYPE;
        const int w = i == DASH ? W : i == BGLT || i == BGDK ? BIG_W : i == SMLT || i == SMDK ? SMALL_W : 0;
        const int h = i == DASH ? H : i == BGLT || i == BGDK ? BIG_H : i == SMLT || i == SMDK ? SMALL_H : 0;
        if (w != 0) {
            shape[0] = PICTURE_TYPE;
            put32(shape + 4, w | h << 16);
            memset(shape + HEAD, i == DASH ? ART : LIT, (size_t)w * h);
        }
        at += n + RECORD;
    }
    uint8_t *pal = bank + shape_at[0] + HEAD;
    memset(pal, 63, 0x300);
    for (int k = 0; k < COCKPIT_DASH_POINTS; k++) {
        uint8_t *p = bank + shape_at[DASH] + shape_bytes(DASH) + 8 + 8 * k;
        const int light = k >= 2 && k <= 7;
        put32(p, light ? light_x[k - 2] : k == 1 ? 400 : 200), put32(p + 4, light ? 300 : k == 1 ? 60 : 20);
    }
}

static Cockpit c;

static int load(int full)
{
    static Car car;
    static CockpitWorld world;
    static HudState hud;
    static RaceState race;
    static uint8_t fmm[0x100];
    static int32_t camera;
    race.cars[race_slot(race.player)] = &car;
    return cockpit_load(&c, &world, &hud, &race, &camera, bank, sizeof bank, fmm, "X", 1, full);
}

static int load_as(RadarBox radar)
{
    make_bank();
    memset(&c, 0, sizeof c);
    c.radar = radar;
    return load(1);
}

static int art_untouched(void)
{
    for (size_t i = 0; i < (size_t)W * H; i++)
        if (bank[shape_at[DASH] + HEAD + i] != ART) return 0;
    return 1;
}

static void test_the_value(void)
{
    RadarBox r = { RADAR_DASH, -1, -1 };
    CHECK(radar_box_parse("off", &r) && r.kind == RADAR_OFF);
    CHECK(radar_box_parse("500,400", &r) && r.kind == RADAR_AT && r.x == 500 && r.y == 400);
    CHECK(radar_box_parse("0,479", &r) && r.x == 0 && r.y == 479);
    CHECK(radar_box_parse("visor", &r) && r.kind == RADAR_VISOR);
    static const char *const bad[] = { "", "on", "Visor", "500", "500,", ",400", "640,10", "10,480", "-1,5", "5,5,5", "5, 5", "99999999999,1" };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        r = (RadarBox){ RADAR_OFF, 3, 4 };
        CHECK(!radar_box_parse(bad[i], &r) && r.kind == RADAR_OFF && r.x == 3 && r.y == 4);
    }
}

static void test_without_it(void)
{
    CHECK_EQ_INT(load_as((RadarBox){ RADAR_DASH, 0, 0 }), 0);
    for (int k = 2; k <= 7; k++) CHECK_EQ_INT(c.dash_points[k].x, light_x[k - 2]);
    CHECK(art_untouched());
}

static uint8_t screen[W * H];

/* one frame's lights on an empty surface unless `keep`: how many lit pixels */
static int frame(int32_t count, int32_t *shown, int keep)
{
    if (!keep) memset(screen, 0, sizeof screen);
    const QuadTarget t = { screen, W, 0, 0, W, H };
    cockpit_lights(&t, &c, count, 1, shown);
    CHECK_EQ_INT(*shown, count);
    int n = 0;
    for (size_t i = 0; i < sizeof screen; i++) n += screen[i] == LIT;
    return n;
}

static int at(int x, int y) { return screen[(size_t)y * W + x]; }

static void test_moved(void)
{
    CHECK_EQ_INT(load_as((RadarBox){ RADAR_AT, 500, 400 }), 0);
    for (int k = 2; k <= 7; k++) {   /* the lights' middle (149, 305) goes to (500, 400) */
        CHECK_EQ_INT(c.dash_points[k].x, light_x[k - 2] + 351);
        CHECK_EQ_INT(c.dash_points[k].y, 395);
    }
    CHECK(art_untouched());   /* the dash art is shown only off the windshield: the box is drawn with the lights */
    c.radar_fill = DARK, c.radar_edge = EDGE;
    int32_t shown = -100;
    const int lit = frame(3, &shown, 0);
    CHECK(lit > 0);
    CHECK_EQ_INT(at(500, 406), DARK);
    CHECK_EQ_INT(at(451 - 4, 395 - 4), EDGE);   /* the box: the lights' 98 x 10 and 4 round them */
    CHECK_EQ_INT(at(451 + 98 + 3, 395 + 10 + 3), EDGE);
    CHECK_EQ_INT(at(451 - 5, 400), 0);
    CHECK_EQ_INT(at(500, 395 + 10 + 4), 0);
    CHECK_EQ_INT(frame(3, &shown, 0), lit);   /* every frame, the count unchanged too: the view redraws under it */
    CHECK_EQ_INT(at(500, 406), DARK);
    CHECK_EQ_INT(frame(3, &shown, 1), lit);
    CHECK(frame(0, &shown, 1) > 0);
    CHECK_EQ_INT(at(500, 406), DARK);
    /* the bank read again (the police screen over): not moved again */
    make_bank();
    CHECK_EQ_INT(load(0), 0);
    CHECK_EQ_INT(c.dash_points[2].x, 451);
    CHECK_EQ_INT(c.dash_points[2].y, 395);
}

static void test_kept_on_the_screen(void)
{
    CHECK_EQ_INT(load_as((RadarBox){ RADAR_AT, 0, 0 }), 0);
    CHECK_EQ_INT(c.dash_points[2].x, 4);
    CHECK_EQ_INT(c.dash_points[2].y, 4);
    CHECK_EQ_INT(load_as((RadarBox){ RADAR_AT, 639, 479 }), 0);
    CHECK_EQ_INT(c.dash_points[2].x, W - 4 - 98);
    CHECK_EQ_INT(c.dash_points[2].y, H - 4 - 10);
    c.radar_fill = DARK, c.radar_edge = EDGE;
    int32_t shown = -100;
    (void)frame(1, &shown, 0);
    CHECK_EQ_INT(at(W - 1, H - 1), EDGE);
}

static int lights_drawn(int32_t count)
{
    int32_t shown = -100;
    return frame(count, &shown, 0);
}

static void test_off(void)
{
    CHECK_EQ_INT(load_as((RadarBox){ RADAR_DASH, 0, 0 }), 0);
    CHECK(lights_drawn(3) > 0);
    CHECK_EQ_INT(load_as((RadarBox){ RADAR_OFF, 0, 0 }), 0);
    CHECK_EQ_INT(lights_drawn(3), 0);
    CHECK_EQ_INT(lights_drawn(0), 0);
    CHECK(art_untouched());
    /* on the visor: our own radar is drawn there (drive_bumper.c), nothing on the dash */
    CHECK_EQ_INT(load_as((RadarBox){ RADAR_VISOR, 0, 0 }), 0);
    CHECK_EQ_INT(lights_drawn(3), 0);
    CHECK_EQ_INT(lights_drawn(0), 0);
    CHECK(art_untouched());
}

int main(void)
{
    test_the_value();
    test_without_it();
    test_moved();
    test_kept_on_the_screen();
    test_off();
    return TEST_REPORT();
}

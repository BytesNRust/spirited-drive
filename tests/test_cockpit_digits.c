/* An added car with dash_from has that car's digital speed: cockpit_load reads the num shapes for the dashboard's model, not the car's own number. Any car may
 * say where its speed goes in figures (speed_digits.h): its bank's own num shapes are read and drawn there. */
#include "formats/car_piece.h"
#include "game/race/car_registry.h"
#include "game/race/car_struct.h"
#include "game/race/cockpit.h"

#include "test.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { ZR1 = 3, SHAPES = 64, SHAPE_BYTES = 0x10 + 32, BAR_W = 16, BAR_DARK = 0x11, BAR_LIT = 0x22, BAR_RED = 0x33, FSH_8BIT = 0x7b, BLANK_FILL = 0x40, NUM0_FILL = 0x50, SURFACE_W = 64, SURFACE_H = 32 };

static uint8_t bank[0x10 + SHAPES * (8 + SHAPE_BYTES) + 0x300 + 0x10];

/* a bank holding every name find_shapes asks for but, without `nums`, the figures; the shapes are 2 x 2, the figures each of one colour */
static size_t make_bank(int nums)
{
    static const char *const names[] = { "!pal", "dash", "tach", "sped", "smlt", "smdk", "bglt", "bgdk", "gate", "gbak", "wstr", "wl06", "wl14",
        "wl22", "wl32", "wl45", "wr06", "wr14", "wr22", "wr32", "wr45", "num0", "num1", "num2", "num3", "num4", "num5", "num6", "num7", "num8", "num9", "numb" };
    const size_t n = sizeof names / sizeof names[0] - (nums ? 0 : 11), data = 0x10 + 8 * n;
    memset(bank, 0, sizeof bank);
    bank[8] = (uint8_t)n;
    for (size_t i = 0; i < n; i++) {
        uint8_t *e = bank + 0x10 + 8 * i;
        const size_t at = data + i * SHAPE_BYTES;
        memcpy(e, names[i], 4);
        e[4] = (uint8_t)at, e[5] = (uint8_t)(at >> 8);
        uint8_t *const s = bank + at;
        s[0] = FSH_8BIT, s[4] = 2, s[6] = 2;
        memset(s + 0x10, strcmp(names[i], "numb") == 0 ? BLANK_FILL : strncmp(names[i], "num", 3) == 0 ? NUM0_FILL + names[i][3] - '0' : 0, 4);
    }
    return sizeof bank;
}

/* the rev bar's three shapes over make_bank's: BAR_W x 2, each of one colour; `red_w` the red one's width */
static void add_bar(int red_w)
{
    static const char *const names[] = { "rpmd", "rpml", "rpmr" };
    static const uint8_t fill[] = { BAR_DARK, BAR_LIT, BAR_RED };
    const size_t first = bank[8], data = 0x10 + 8 * (first + 3);
    memmove(bank + data, bank + 0x10 + 8 * first, first * SHAPE_BYTES);
    for (size_t i = 0; i < first; i++) {
        uint8_t *e = bank + 0x10 + 8 * i + 4;
        const size_t at = (size_t)(e[0] | e[1] << 8) + 3 * 8;
        e[0] = (uint8_t)at, e[1] = (uint8_t)(at >> 8);
    }
    for (size_t i = 0; i < 3; i++) {
        uint8_t *e = bank + 0x10 + 8 * (first + i);
        const size_t at = data + (first + i) * SHAPE_BYTES;
        memcpy(e, names[i], 4);
        e[4] = (uint8_t)at, e[5] = (uint8_t)(at >> 8), e[6] = e[7] = 0;
        uint8_t *const s = bank + at;
        memset(s, 0, SHAPE_BYTES);
        s[0] = FSH_8BIT, s[4] = (uint8_t)(i == 2 ? red_w : BAR_W), s[6] = 2;
        memset(s + 0x10, fill[i], 2 * BAR_W);
    }
    bank[8] = (uint8_t)(first + 3);
}

static int load_bar(Cockpit *c, RpmBar at, int red_w)
{
    static Car car;
    static CockpitWorld world;
    static HudState hud;
    static RaceState race;
    int32_t camera = 0;
    memset(&car, 0, sizeof car), memset(c, 0, sizeof *c);
    c->rpm_bar = at;
    race.cars[race_slot(race.player)] = &car;
    const size_t n = make_bank(1);
    if (red_w > 0) add_bar(red_w);
    return cockpit_load(c, &world, &hud, &race, &camera, bank, n, NULL, "X", 1, 0);
}

static int load_bank(int32_t car_number, Cockpit *c, SpeedDigits at, int nums)
{
    static Car car;
    static CockpitWorld world;
    static HudState hud;
    static RaceState race;
    int32_t camera = 0;
    memset(&car, 0, sizeof car), memset(c, 0, sizeof *c);
    c->speed_digits = at;
    car.model = car_number;
    race.cars[race_slot(race.player)] = &car;
    return cockpit_load(c, &world, &hud, &race, &camera, bank, make_bank(nums), NULL, "X", 1, 0);
}

static int load(int32_t car_number, Cockpit *c) { return load_bank(car_number, c, (SpeedDigits){ 0, 0, 0 }, 1); }

static uint8_t surface[SURFACE_W * SURFACE_H];

/* the gauges at a stand: two blanks and a 0 */
static void draw(const Cockpit *c)
{
    static NeedleLine line;
    memset(&line, 0, sizeof line), memset(surface, 0, sizeof surface);
    const QuadTarget t = { surface, SURFACE_W, 0, 0, SURFACE_W, SURFACE_H };
    CockpitGaugeInputs in;
    memset(&in, 0, sizeof in);
    in.high = 1, in.redline = 8000;
    cockpit_gauges(&t, &line, c, &in);
}

/* the bar at (10, 20) after a frame at `rpm`, redline 8000: the needle's top is 8980, so the red starts at column 14 */
static void check_bar(const Cockpit *c, int32_t rpm, int lit, int red)
{
    static NeedleLine line;
    memset(&line, 0, sizeof line), memset(surface, 0, sizeof surface);
    const QuadTarget t = { surface, SURFACE_W, 0, 0, SURFACE_W, SURFACE_H };
    CockpitGaugeInputs in;
    memset(&in, 0, sizeof in);
    in.high = 1, in.redline = 8000, in.rpm = rpm;
    cockpit_gauges(&t, &line, c, &in);
    for (int x = 0; x < BAR_W; x++)
        CHECK_EQ_INT(surface[21 * SURFACE_W + 10 + x], x < lit ? BAR_LIT : x >= 14 && x < 14 + red ? BAR_RED : BAR_DARK);
    CHECK_EQ_INT(surface[21 * SURFACE_W + 9], 0);
    CHECK_EQ_INT(surface[21 * SURFACE_W + 10 + BAR_W], 0);
}

static void test_the_rev_bar(void)
{
    RpmBar at = { 0, 0, 0 };
    CHECK(rpm_bar_parse("10,20", &at) && at.on && at.x == 10 && at.y == 20);
    static const char *const bad[] = { "", "10", "10,", "10,20,", "640,1", "1,480", "a,b", "10,20 " };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        RpmBar kept = { 7, 3, 4 };
        CHECK(!rpm_bar_parse(bad[i], &kept) && kept.on == 7 && kept.x == 3 && kept.y == 4);
    }
    static Cockpit c;
    CHECK_EQ_INT(load_bar(&c, at, BAR_W), 0);
    CHECK_EQ_INT(c.rpm_bar.on, 1);
    CHECK_EQ_INT(c.rpm_bar_w, BAR_W);
    CHECK_EQ_INT(c.rpm_bar_h, 2);
    check_bar(&c, 0, 0, 0);
    check_bar(&c, 4490, 8, 0);
    check_bar(&c, 8980, 14, 2);
    check_bar(&c, 20000, 14, 2);
    CHECK(cockpit_in_rpm_bar(&c, 10, 20) && cockpit_in_rpm_bar(&c, 25, 21) && !cockpit_in_rpm_bar(&c, 26, 21) && !cockpit_in_rpm_bar(&c, 10, 22));
    /* a car without the shapes, with shapes of two sizes or a bar off the screen keeps the dash's needle */
    CHECK_EQ_INT(load_bar(&c, at, 0), 0);
    CHECK_EQ_INT(c.rpm_bar.on, 0);
    CHECK_EQ_INT(load_bar(&c, at, BAR_W - 1), 0);
    CHECK_EQ_INT(c.rpm_bar.on, 0);
    CHECK_EQ_INT(load_bar(&c, (RpmBar){ 1, 630, 20 }, BAR_W), 0);
    CHECK_EQ_INT(c.rpm_bar.on, 0);
}

static void test_a_car_that_says_where(void)
{
    SpeedDigits at = { 0, 0, 0 };
    CHECK(speed_digits_parse("305,365,9", &at) && at.x == 305 && at.y == 365 && at.step == 9);
    static const char *const bad[] = { "", "305,365", "305,365,0", "305,365,65", "640,1,9", "1,480,9", "1,2,3,4", "a,b,c", "305,365,9 " };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        SpeedDigits kept = { 7, 3, 4 };
        CHECK(!speed_digits_parse(bad[i], &kept) && kept.step == 7 && kept.x == 3 && kept.y == 4);
    }
    static Cockpit c;
    CHECK_EQ_INT(load_bank(0, &c, (SpeedDigits){ 10, 20, 8 }, 1), 0);
    CHECK_EQ_INT(c.digits_on, 1);
    CHECK(c.digits[0] != NULL);
    draw(&c);
    CHECK_EQ_INT(surface[8 * SURFACE_W + 20], BLANK_FILL);
    CHECK_EQ_INT(surface[8 * SURFACE_W + 20 + 2 * 10], NUM0_FILL);
    /* a bank with no figures: the race goes on with the dashboard's own speedometer */
    CHECK_EQ_INT(load_bank(0, &c, (SpeedDigits){ 10, 20, 8 }, 0), 0);
    CHECK_EQ_INT(c.digits_on, 0);
    CHECK_EQ_INT(c.speed_digits.step, 0);
}

int main(void)
{
    static Cockpit c;
    car_registry_clear();
    CarPiece p;
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "digits");
    snprintf(p.stem, sizeof p.stem, "DIGITS");
    p.ai = (CarAiTuning){ CAR_AI_PACE_MIN, CAR_AI_COAST_DEFAULT }, p.dash_model = ZR1;
    char why[160];
    const int added = car_registry_add(&p, why, sizeof why);
    CHECK(added >= 0);
    CHECK_EQ_INT(load(ZR1, &c), 0);
    CHECK_EQ_INT(c.digits_on, 1);
    CHECK_EQ_INT(load(added, &c), 0);
    CHECK_EQ_INT(c.digits_on, 1);
    CHECK(c.digits[0] != NULL);
    CHECK_EQ_INT(load(0, &c), 0);
    CHECK_EQ_INT(c.digits_on, 0);
    test_a_car_that_says_where();
    test_the_rev_bar();
    car_registry_clear();
    return TEST_REPORT();
}

/* A dashboard's ten points must lie on the 640 x 480 screen, the second (the mirror's far corner) not left of or above the first: the
 * mirror's picture is sized from them and the lights' boxes are summed from them. A bank that says otherwise gives no cockpit. */
#include "game/race/car_struct.h"
#include "game/race/cockpit.h"

#include "test.h"

#include <stdint.h>
#include <string.h>

enum { SHAPES = 32, SHAPE_BYTES = 16, RECORD = 8 + 8 * COCKPIT_DASH_POINTS, POINTS_TYPE = 0x7c, DASH = 1 };

static const char *const names[SHAPES] = { "!pal", "dash", "tach", "sped", "smlt", "smdk", "bglt", "bgdk", "gate", "gbak", "wstr", "wl06",
    "wl14", "wl22", "wl32", "wl45", "wr06", "wr14", "wr22", "wr32", "wr45", "num0", "num1", "num2", "num3", "num4", "num5", "num6",
    "num7", "num8", "num9", "numb" };

static uint8_t bank[0x10 + SHAPES * (8 + SHAPE_BYTES) + SHAPES * RECORD + 0x300 + 0x10];

static size_t shape_at(int i) { return 0x10 + 8 * SHAPES + (size_t)i * (SHAPE_BYTES + RECORD); }

static void put32(uint8_t *p, int32_t v)
{
    const uint32_t u = (uint32_t)v;
    p[0] = (uint8_t)u, p[1] = (uint8_t)(u >> 8), p[2] = (uint8_t)(u >> 16), p[3] = (uint8_t)(u >> 24);
}

/* each shape followed by its points record, all points 0 but the dash's: inside the screen */
static void make_bank(void)
{
    memset(bank, 0, sizeof bank);
    bank[8] = SHAPES;
    for (int i = 0; i < SHAPES; i++) {
        uint8_t *shape = bank + shape_at(i);
        memcpy(bank + 0x10 + 8 * i, names[i], 4);
        put32(bank + 0x10 + 8 * i + 4, (int32_t)shape_at(i));
        put32(shape, SHAPE_BYTES << 8);   /* its record follows */
        shape[SHAPE_BYTES] = POINTS_TYPE;
    }
    for (int k = 0; k < COCKPIT_DASH_POINTS; k++) {
        uint8_t *p = bank + shape_at(DASH) + SHAPE_BYTES + 8 + 8 * k;
        put32(p, k == 1 ? 400 : 200), put32(p + 4, k == 1 ? 60 : 20);
    }
}

static uint8_t hot;
static Cockpit c;

static int load_with(int point, int32_t x, int32_t y)   /* the dash shape's hotspot x is `hot` */
{
    static Car car;
    static CockpitWorld world;
    static HudState hud;
    static RaceState race;
    static uint8_t fmm[0x100];
    int32_t camera = 0;
    make_bank();
    bank[shape_at(DASH) + 8] = hot;
    if (point >= 0) {
        uint8_t *p = bank + shape_at(DASH) + SHAPE_BYTES + 8 + 8 * point;
        put32(p, x), put32(p + 4, y);
    }
    memset(&car, 0, sizeof car), memset(&c, 0, sizeof c);
    race.cars[race_slot(race.player)] = &car;
    return cockpit_load(&c, &world, &hud, &race, &camera, bank, sizeof bank, fmm, "X", 1, 1);
}

int main(void)
{
    CHECK_EQ_INT(load_with(-1, 0, 0), 0);
    CHECK_EQ_INT(load_with(4, 639, 479), 0);
    CHECK_EQ_INT(load_with(2, INT32_MIN, 0), -1);
    CHECK_EQ_INT(load_with(3, 640, 0), -1);
    CHECK_EQ_INT(load_with(9, 0, 480), -1);
    CHECK_EQ_INT(load_with(0, 0, -1), -1);
    CHECK_EQ_INT(load_with(1, 100, 60), -1);   /* the mirror's far corner left of its near one */
    CHECK_EQ_INT(load_with(1, 400, 10), -1);   /* above it */
    hot = 1;   /* a word near the largest, plus the shape's hotspot: added without overflowing */
    CHECK_EQ_INT(load_with(4, INT32_MAX, 20), -1);
    /* the frame's drawing still sums the dash's points after a refusal: none of the bank's are left */
    CHECK_EQ_INT(load_with(2, INT32_MAX - 100, 20), -1);
    for (int k = 0; k < COCKPIT_DASH_POINTS; k++) {
        CHECK_EQ_INT(c.dash_points[k].x, 0);
        CHECK_EQ_INT(c.dash_points[k].y, 0);
    }
    return TEST_REPORT();
}

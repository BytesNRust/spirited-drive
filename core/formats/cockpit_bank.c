/* A cockpit bank's checks (cockpit_bank.h), after what cockpit_load reads (game/race/cockpit_load.c). */
#include "formats/cockpit_bank.h"

#include "formats/fsh.h"
#include "formats/shape_bank.h"

#include <stdio.h>
#include <string.h>

enum { ENTRY = 16, POINTS = 0x7c, DASH_W = 640, DASH_H = 480, PALETTE_BYTES = 768, DASH_POINTS = 10, GAUGE_POINTS = 30, GATE_POINTS = 9, GATE_LEAST = 7 };   /* the CD's gates hold 7 to 9 (the gears), and the load reads 9 */

static uint32_t le32(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }

static const uint8_t *shape(const uint8_t *data, const char *name) { return shape_bank_find((uint8_t *)(uintptr_t)data, (const uint8_t *)name); }

/* how many places the first 0x7c record of the block chain at `at` holds, those and the `read` the load takes all inside the bank; -1
 * without one */
static int points(const uint8_t *data, size_t size, const uint8_t *at, int read)
{
    for (size_t o = (size_t)(at - data); size - o >= 8;) {
        const uint32_t word = le32(data + o), step = word >> 8;
        if ((word & 0xff) == POINTS) return (size - o - 8) / 8 >= (size_t)(data[o + 4] > read ? data[o + 4] : read) ? data[o + 4] : -1;
        if (step == 0 || step >= size - o) return -1;
        o += step;
    }
    return -1;
}

static int32_t s16(const uint8_t *b) { return (int16_t)(b[0] | b[1] << 8); }

/* dash's ten points, placed as the load places them (the record's words + the shape's hotspot + its place), inside the picture: points 0 and 1
 * are the mirror's box, whose picture is made that size (drive_mirror_start), and the wide screen's sums take the others (drive_wide.c) */
static int dash_points_inside(const uint8_t *data, const uint8_t *dash)
{
    size_t o = (size_t)(dash - data);
    while ((le32(data + o) & 0xff) != POINTS) o += le32(data + o) >> 8;   /* points() has found it */
    int64_t x[DASH_POINTS], y[DASH_POINTS];
    for (int k = 0; k < DASH_POINTS; k++) {
        x[k] = (int64_t)(int32_t)le32(data + o + 8 + 8 * k) + s16(dash + 8) + s16(dash + 0xc);
        y[k] = (int64_t)(int32_t)le32(data + o + 12 + 8 * k) + s16(dash + 0xa) + s16(dash + 0xe);
        if (x[k] < 0 || x[k] >= DASH_W || y[k] < 0 || y[k] >= DASH_H) return 0;
    }
    return x[1] >= x[0] && y[1] >= y[0];
}

static int fail(char *why, size_t cap, const char *what, const char *name)
{
    snprintf(why, cap, what, name);
    return 0;
}

int cockpit_bank_load_check(const uint8_t *data, size_t size, char *why, size_t why_cap)
{
    if (!shape_bank_valid(data, size)) return fail(why, why_cap, "%s", "not a shape bank the game can read");
    const uint8_t *dash = shape(data, "dash");
    if (dash == NULL) return 1;
    if (points(data, size, dash, DASH_POINTS) < DASH_POINTS) return fail(why, why_cap, "'%s' lacks its ten points", "dash");
    if (!dash_points_inside(data, dash)) return fail(why, why_cap, "%s points are not inside the picture, the first two the mirror's corners", "'dash'");
    return 1;
}

int cockpit_bank_check(const uint8_t *data, size_t size, int digits, char *why, size_t why_cap)
{
    static const char *const NEEDED[] = { "dash", "tach", "sped", "gate", "gbak", "smlt", "smdk", "bglt", "bgdk", "wstr" };
    static const char *const DIGITS[] = { "num0", "num1", "num2", "num3", "num4", "num5", "num6", "num7", "num8", "num9", "numb" };
    if (!shape_bank_valid(data, size)) return fail(why, why_cap, "%s", "not a shape bank the game can read");
    for (size_t i = 0; i < sizeof NEEDED / sizeof NEEDED[0]; i++)
        if (shape(data, NEEDED[i]) == NULL) return fail(why, why_cap, "it has no '%s' shape", NEEDED[i]);
    for (size_t i = 0; digits && i < sizeof DIGITS / sizeof DIGITS[0]; i++)
        if (shape(data, DIGITS[i]) == NULL) return fail(why, why_cap, "it has no '%s' digit shape", DIGITS[i]);
    const uint8_t *dash = shape(data, "dash");
    if ((dash[4] | dash[5] << 8) != DASH_W || (dash[6] | dash[7] << 8) != DASH_H) return fail(why, why_cap, "%s is not 640 x 480", "'dash'");
    if (shape(data, "!pal") == NULL) {
        const size_t at = (size_t)(dash - data) + (le32(dash) >> 8) + ENTRY;
        if (at > size || size - at < PALETTE_BYTES) return fail(why, why_cap, "%s has no palette", "'dash'");
    }
    if (points(data, size, dash, DASH_POINTS) < DASH_POINTS) return fail(why, why_cap, "'%s' lacks its ten points", "dash");
    if (!dash_points_inside(data, dash)) return fail(why, why_cap, "%s points are not inside the picture, the first two the mirror's corners", "'dash'");
    const char *const gauges[] = { "tach", "sped" };
    for (int i = 0; i < 2; i++) {
        const int n = points(data, size, shape(data, gauges[i]), 0);
        if (n < 2 || n > GAUGE_POINTS) return fail(why, why_cap, "'%s' needs 2 to 30 points: its marks, then the needle's centre", gauges[i]);
    }
    if (points(data, size, shape(data, "gate"), GATE_POINTS) < GATE_LEAST) return fail(why, why_cap, "'%s' lacks its gears' points (7 to 9)", "gate");
    return 1;
}

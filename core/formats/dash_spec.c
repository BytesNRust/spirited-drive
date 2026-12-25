/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/dash_spec.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define PI 3.14159265358979323846

enum { LINE_MOST = 200, SPEEDO = 1, TACH = 2, WHEEL = 4 };

/* clockwise from the right, on a screen */
static double angle_of(int dx, int dy)
{
    const double a = atan2(dy, dx) * 180.0 / PI;
    return a < 0 ? a + 360.0 : a;
}

/* a dial from its centre, the painted 0 and the painted `value`; `hundred` of what it shows is one "100" of the game's */
static int dial_of(const int p[6], int value, double hundred, CockpitDial *out)
{
    const int radius = (int)lround(hypot(p[2] - p[0], p[3] - p[1]));
    if (radius <= 0 || value <= 0 || (p[4] == p[0] && p[5] == p[1])) return 0;
    const double zero = angle_of(p[2] - p[0], p[3] - p[1]);
    double arc = angle_of(p[4] - p[0], p[5] - p[1]) - zero;
    if (arc <= 0) arc += 360.0;
    *out = (CockpitDial){ .x = p[0], .y = p[1], .radius = radius, .zero = zero, .per_100 = arc / value * hundred, .sweep = arc };
    return 1;
}

static int speedo_of(const char *text, DashSpec *out)
{
    int p[6], value, end = 0;
    char unit[4];
    if (sscanf(text, "%d %d %d %d %d %d %d %3s %n", &p[0], &p[1], &p[2], &p[3], &p[4], &p[5], &value, unit, &end) != 8 || text[end] != '\0') return 0;
    const int mph = strcmp(unit, "mph") == 0;
    if (!mph && strcmp(unit, "kmh") != 0) return 0;
    return dial_of(p, value, mph ? 100.0 / 1.609344 : 100.0, &out->speedo);
}

static int tach_of(const char *text, DashSpec *out)
{
    int p[6], value, end = 0;
    if (sscanf(text, "%d %d %d %d %d %d %d %n", &p[0], &p[1], &p[2], &p[3], &p[4], &p[5], &value, &end) != 7 || text[end] != '\0') return 0;
    return dial_of(p, value, 1000.0, &out->tach);
}

static int numbers_of(const char *text, int count, int *out)
{
    for (int i = 0, end = 0; i < count; i++, text += end)
        if (sscanf(text, "%d %n", &out[i], &end) != 1) return 0;
    return *text == '\0';
}

/* 1 the line's key took its value */
static int take(const char *key, const char *value, DashSpec *out, int *seen)
{
    if (strcmp(key, "speedo") == 0) return *seen |= SPEEDO, speedo_of(value, out);
    if (strcmp(key, "tach") == 0) return *seen |= TACH, tach_of(value, out);
    if (strcmp(key, "wheel") == 0) {
        int at[2];
        if (!numbers_of(value, 2, at)) return 0;
        out->wheel_x = at[0], out->wheel_y = at[1];
        return *seen |= WHEEL, 1;
    }
    if (strcmp(key, "mirror") == 0) return out->has_mirror = 1, numbers_of(value, 4, out->mirror);
    if (strcmp(key, "lever") == 0) {
        out->donor_lever = strcmp(value, "donor") == 0;
        return out->donor_lever || strcmp(value, "none") == 0;
    }
    return 0;
}

int dash_spec_read(const char *text, size_t len, DashSpec *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    int seen = 0;
    for (size_t at = 0, n = 1; at < len; n++) {
        const char *stop = memchr(text + at, '\n', len - at);
        size_t size = stop != NULL ? (size_t)(stop - (text + at)) : len - at;
        char line[LINE_MOST], key[16];
        const size_t next = at + size + 1;
        if (size > 0 && text[at + size - 1] == '\r') size--;
        if (size >= sizeof line) return exchange_fail(err, "line %zu is too long", n), 0;
        memcpy(line, text + at, size);
        line[size] = '\0';
        at = next;
        int value = 0;
        if (line[0] == '#' || strspn(line, " \t") == size) continue;
        if (sscanf(line, " %15[a-z] = %n", key, &value) != 1 || value == 0 || !take(key, line + value, out, &seen))
            return exchange_fail(err, "line %zu: '%s' is not understood", n, line), 0;
    }
    if (!(seen & SPEEDO)) return exchange_fail(err, "no speedo line"), 0;
    if (!(seen & TACH)) return exchange_fail(err, "no tach line"), 0;
    if (!(seen & WHEEL)) return exchange_fail(err, "no wheel line"), 0;
    return 1;
}

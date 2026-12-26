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

static int speedo_of(const char *text, DashPoints *out)
{
    int *p = out->speedo, end = 0;
    char unit[4];
    if (sscanf(text, "%d %d %d %d %d %d %d %3s %n", &p[0], &p[1], &p[2], &p[3], &p[4], &p[5], &out->speed, unit, &end) != 8 || text[end] != '\0') return 0;
    out->kmh = strcmp(unit, "kmh") == 0;
    return out->kmh || strcmp(unit, "mph") == 0;
}

static int tach_of(const char *text, DashPoints *out)
{
    int *p = out->tach, end = 0;
    return sscanf(text, "%d %d %d %d %d %d %d %n", &p[0], &p[1], &p[2], &p[3], &p[4], &p[5], &out->rpm, &end) == 7 && text[end] == '\0';
}

static int numbers_of(const char *text, int count, int *out)
{
    for (int i = 0, end = 0; i < count; i++, text += end)
        if (sscanf(text, "%d %n", &out[i], &end) != 1) return 0;
    return *text == '\0';
}

/* `count` colours RRGGBB, a space before each */
static int colours_of(const char *text, int count, uint8_t out[][3])
{
    for (int i = 0; i < count; i++) {
        unsigned rgb = 0;
        int end = 0;
        if (sscanf(text, " %6x%n", &rgb, &end) != 1 || end < 6 || (text[end] != '\0' && text[end] != ' ' && text[end] != '\t')) return 0;
        out[i][0] = (uint8_t)(rgb >> 16), out[i][1] = (uint8_t)(rgb >> 8), out[i][2] = (uint8_t)rgb;
        text += end;
    }
    return text[strspn(text, " \t")] == '\0';
}

static int whole_of(const char *text, int count, int *out, const char **after)
{
    for (int i = 0, end = 0; i < count; i++, text += end)
        if (sscanf(text, "%d%n", &out[i], &end) != 1) return 0;
    *after = text;
    return 1;
}

/* the box the game redraws round the figures: the speedometer's dial, moved over them */
static CockpitDial figures_dial(const int f[5])
{
    const int wide = 2 * f[4] + f[2], side = wide > f[3] ? wide : f[3];
    return (CockpitDial){ .x = f[0] + wide / 2, .y = f[1] + f[3] / 2, .radius = side / 2 + 1, .zero = 180.0, .per_100 = 1.0, .sweep = 90.0 };
}

static int dial_on_screen(const CockpitDial *d)
{
    const int r = d->radius + COCKPIT_PATCH_MARGIN;
    return d->x - r >= 0 && d->y - r >= 0 && d->x + r <= COCKPIT_SCREEN_W && d->y + r <= COCKPIT_SCREEN_H;
}

static int figures_of(const char *text, DashPoints *out)
{
    int *f = out->figures;
    const char *rest;
    if (!whole_of(text, 5, f, &rest) || !colours_of(rest, 2, out->figures_rgb)) return 0;
    if (f[0] < 0 || f[1] < 0 || f[2] < 5 || f[3] < 9 || f[4] < 1 || f[4] > 64 || f[2] > COCKPIT_SCREEN_W || f[3] > COCKPIT_SCREEN_H) return 0;
    const CockpitDial box = figures_dial(f);
    return f[0] + 2 * f[4] + f[2] <= COCKPIT_SCREEN_W && f[1] + f[3] <= COCKPIT_SCREEN_H && dial_on_screen(&box);
}

static int revbar_of(const char *text, DashPoints *out)
{
    int *b = out->revbar;
    const char *rest;
    if (!whole_of(text, 4, b, &rest) || !colours_of(rest, 3, out->revbar_rgb)) return 0;
    return b[0] >= 0 && b[1] >= 0 && b[2] >= COCKPIT_BAR_PITCH && b[3] >= 1 && b[2] <= COCKPIT_SCREEN_W && b[3] <= COCKPIT_SCREEN_H &&
           b[0] + b[2] <= COCKPIT_SCREEN_W && b[1] + b[3] <= COCKPIT_SCREEN_H;
}

/* what the window's boxes start from */
static void extras_default(DashPoints *out)
{
    static const int FIGURES[5] = { 290, 400, 14, 24, 18 }, BAR[4] = { 220, 360, 200, 12 };
    static const uint8_t FIGURE_RGB[2][3] = { { 0x00, 0xff, 0x40 }, { 0x10, 0x30, 0x1c } };
    static const uint8_t BAR_RGB[3][3] = { { 0xff, 0xcc, 0x00 }, { 0xff, 0x20, 0x00 }, { 0x30, 0x30, 0x30 } };
    memcpy(out->figures, FIGURES, sizeof FIGURES), memcpy(out->revbar, BAR, sizeof BAR);
    memcpy(out->figures_rgb, FIGURE_RGB, sizeof FIGURE_RGB), memcpy(out->revbar_rgb, BAR_RGB, sizeof BAR_RGB);
}

static double hundred_of(int kmh) { return kmh ? 100.0 : 100.0 / 1.609344; }

/* 1 the line's key took its value */
static int take(const char *key, const char *value, DashPoints *out, int *seen)
{
    DashSpec made;
    if (strcmp(key, "speedo") == 0)
        return *seen |= SPEEDO, speedo_of(value, out) && dial_of(out->speedo, out->speed, hundred_of(out->kmh), &made.speedo);
    if (strcmp(key, "tach") == 0) return *seen |= TACH, tach_of(value, out) && dial_of(out->tach, out->rpm, 1000.0, &made.tach);
    if (strcmp(key, "wheel") == 0) return *seen |= WHEEL, numbers_of(value, 2, out->wheel);
    if (strcmp(key, "mirror") == 0) return out->has_mirror = 1, numbers_of(value, 4, out->mirror);
    if (strcmp(key, "figures") == 0) return out->has_figures = 1, figures_of(value, out);
    if (strcmp(key, "revbar") == 0) return out->has_revbar = 1, revbar_of(value, out);
    if (strcmp(key, "lever") == 0) {
        out->donor_lever = strcmp(value, "donor") == 0;
        return out->donor_lever || strcmp(value, "none") == 0;
    }
    return 0;
}

void dash_points_default(DashPoints *out)
{
    static const int SPEEDO_AT[6] = { 200, 330, 150, 330, 250, 330 }, TACH_AT[6] = { 440, 330, 405, 365, 475, 365 };
    static const int MIRROR_AT[4] = { 260, 24, 380, 64 };
    memset(out, 0, sizeof *out);
    memcpy(out->speedo, SPEEDO_AT, sizeof SPEEDO_AT), memcpy(out->tach, TACH_AT, sizeof TACH_AT), memcpy(out->mirror, MIRROR_AT, sizeof MIRROR_AT);
    out->speed = 200, out->rpm = 8000, out->wheel[0] = 320, out->wheel[1] = 420, out->has_mirror = 1;
    extras_default(out);
}

/* "KEY = X Y ... RRGGBB ..." at `at` of `out`; the new end, 0 when it does not fit */
static size_t extra_write(char *out, size_t cap, size_t at, const char *key, const int *v, int n, const uint8_t rgb[][3], int colours)
{
    char line[96];
    int len = snprintf(line, sizeof line, "%s =", key);
    for (int i = 0; i < n; i++) len += snprintf(line + len, sizeof line - (size_t)len, " %d", v[i]);
    for (int i = 0; i < colours; i++) len += snprintf(line + len, sizeof line - (size_t)len, " %02x%02x%02x", rgb[i][0], rgb[i][1], rgb[i][2]);
    if (at == 0 || at + (size_t)len + 1 >= cap) return 0;
    memcpy(out + at, line, (size_t)len);
    memcpy(out + at + len, "\n", 2);
    return at + (size_t)len + 1;
}

size_t dash_points_write(const DashPoints *p, char *out, size_t cap)
{
    char mirror[64] = "";
    if (p->has_mirror) snprintf(mirror, sizeof mirror, "mirror = %d %d %d %d\n", p->mirror[0], p->mirror[1], p->mirror[2], p->mirror[3]);
    const int *s = p->speedo, *t = p->tach;
    const int n = snprintf(out, cap, "speedo = %d %d %d %d %d %d %d %s\ntach = %d %d %d %d %d %d %d\nwheel = %d %d\n%slever = %s\n",
                           s[0], s[1], s[2], s[3], s[4], s[5], p->speed, p->kmh ? "kmh" : "mph", t[0], t[1], t[2], t[3], t[4], t[5], p->rpm,
                           p->wheel[0], p->wheel[1], mirror, p->donor_lever ? "donor" : "none");
    size_t at = n > 0 && (size_t)n < cap ? (size_t)n : 0;
    if (at != 0 && p->has_figures) at = extra_write(out, cap, at, "figures", p->figures, 5, p->figures_rgb, 2);
    if (at != 0 && p->has_revbar) at = extra_write(out, cap, at, "revbar", p->revbar, 4, p->revbar_rgb, 3);
    return at;
}

int dash_points_read(const char *text, size_t len, DashPoints *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    extras_default(out);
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

int dash_spec_read(const char *text, size_t len, DashSpec *out, ExchangeError *err)
{
    DashPoints p;
    if (!dash_points_read(text, len, &p, err)) return 0;
    *out = (DashSpec){ .wheel_x = p.wheel[0], .wheel_y = p.wheel[1], .has_mirror = p.has_mirror,
                       .mirror = { p.mirror[0], p.mirror[1], p.mirror[2], p.mirror[3] }, .donor_lever = p.donor_lever };
    dial_of(p.speedo, p.speed, hundred_of(p.kmh), &out->speedo);
    dial_of(p.tach, p.rpm, 1000.0, &out->tach);
    if (p.has_figures) {
        out->speedo = figures_dial(p.figures);
        out->figure_x = p.figures[0], out->figure_y = p.figures[1], out->figure_w = p.figures[2], out->figure_h = p.figures[3], out->figure_step = p.figures[4];
        memcpy(out->figure_lit, p.figures_rgb[0], 3), memcpy(out->figure_dark, p.figures_rgb[1], 3);
    }
    if (p.has_revbar) {
        out->bar_x = p.revbar[0], out->bar_y = p.revbar[1], out->bar_w = p.revbar[2], out->bar_h = p.revbar[3];
        memcpy(out->bar_lit, p.revbar_rgb[0], 3), memcpy(out->bar_red, p.revbar_rgb[1], 3), memcpy(out->bar_dark, p.revbar_rgb[2], 3);
        /* the tach's patch over the bar, so the wheel passes in front of it; near an edge the patch stays where the tach is */
        const int side = out->bar_w > out->bar_h ? out->bar_w : out->bar_h;
        CockpitDial over = out->tach;
        over.x = out->bar_x + out->bar_w / 2, over.y = out->bar_y + out->bar_h / 2, over.radius = side / 2 + 1;
        if (dial_on_screen(&over)) out->tach = over;
    }
    return 1;
}

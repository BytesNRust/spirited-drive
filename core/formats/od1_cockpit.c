/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/od1_cockpit.h"

#include <stdlib.h>
#include <string.h>

enum { SCREEN_W = COCKPIT_SCREEN_W, SCREEN_H = COCKPIT_SCREEN_H, SCALE = 2 };

/* On the PS1's 320 x 240 screen, drawn twice its size. The board's, the wheel's and the needle's places are its program's (SLPS_010.24: the
 * board at (-16, 128), and per car the wheel's centre and radius and the needle: the BCNR's (160, 241), 94 and (182, 184), which is row 56 of
 * the board). The speedometer, which the PS1 shows in figures, the dials' radii and angles and the mirror's box are measured on the pictures. */
static const Od1Measures MEASURES[] = {
    { "KPGC", -32, 256, 324, 466, 176, { 363, 400, 28, 139, 109, 262 }, { 282, 400, 28, 144, 25, 253 }, { 0, 94, 123, 139 } },
    { "BCNR", -32, 256, 320, 482, 188, { 280, 368, 28, 100, 161, 290 }, { 364, 368, 28, 90, 29, 265 }, { 0, 94, 123, 139 } },
    { "KHGC", -32, 256, 332, 472, 168, { 402, 368, 28, 145, 145, 261 }, { 260, 368, 28, 145, 31, 248 }, { 0, 94, 123, 139 } },
    { "EHR", -32, 256, 324, 474, 184, { 276, 366, 32, 150, 133, 240 }, { 362, 366, 32, 150, 30, 240 }, { 0, 94, 123, 139 } },
    { "KBNR", -32, 256, 318, 460, 192, { 278, 394, 30, 125, 134, 240 }, { 362, 396, 30, 115, 24, 240 }, { 0, 94, 123, 139 } },
    { "KDR", -32, 256, 316, 428, 192, { 278, 356, 30, 150, 133, 240 }, { 372, 356, 30, 150, 30, 240 }, { 0, 94, 123, 139 } },
    { "PGC", -32, 256, 326, 480, 172, { 396, 412, 32, 150, 133, 240 }, { 242, 414, 32, 150, 30, 240 }, { 0, 94, 123, 139 } },
    { "S54B", -32, 256, 320, 468, 160, { 337, 368, 28, 147, 137, 246 }, { 252, 368, 28, 145, 32, 258 }, { 0, 94, 123, 139 } },
};

const Od1Measures *od1_measures(const char *code)
{
    for (size_t i = 0; i < sizeof MEASURES / sizeof MEASURES[0]; i++)
        if (strcmp(MEASURES[i].code, code) == 0) return &MEASURES[i];
    return NULL;
}

void od1_cockpit_free(Od1Cockpit *c) { cockpit_files_free(c); }

/* a piece of the PS1's screen on the game's, twice the size */
static void draw_part(uint8_t *rgba, const Od1Part *p, int x, int y)
{
    od1_dash_draw(rgba, SCREEN_W, SCREEN_H, p->pixels, p->w, p->h, SCALE, SCALE * x, SCALE * y);
}

/* the roof's tile across the top, the dashboard, then the pillar and the mirror's frame */
static void draw_screen(uint8_t *rgba, const Od1Dash *dash, const Od1Measures *m)
{
    for (int x = 0; dash->roof.w > 0 && x < SCREEN_W / SCALE; x += dash->roof.w) draw_part(rgba, &dash->roof, x, dash->roof.y);
    od1_dash_draw(rgba, SCREEN_W, SCREEN_H, dash->board, OD1_BOARD_W, OD1_BOARD_H, SCALE, m->board_x, m->board_y);
    draw_part(rgba, &dash->pillar, dash->pillar.x, dash->pillar.y);
    draw_part(rgba, &dash->mirror, dash->mirror.x, dash->mirror.y);
}

typedef struct {
    const Od1Dash *dash;
    double scale;
} Wheel;

static void turn_wheel(const void *ctx, uint8_t *rgba, int w, int h, int cx, int cy, int degrees)
{
    const Wheel *wheel = ctx;
    od1_dash_draw_turned(rgba, w, h, wheel->dash->wheel, wheel->dash->wheel_w, wheel->dash->wheel_h, wheel->scale, cx, cy, degrees);
}

int od1_cockpit(const Od1Dash *dash, const Od1Measures *m, const uint8_t *donor_bytes, size_t donor_size, int kmh, Od1Cockpit *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    if (m == NULL) return exchange_fail(err, "this car's dashboard has no measures yet"), 0;
    const double scale = 2.0 * m->wheel_radius / dash->wheel_h;                          /* the PS1 stretches the wheel to its radius */
    const int longest = dash->wheel_w > dash->wheel_h ? dash->wheel_w : dash->wheel_h;
    const int reach = (longest * m->wheel_radius + dash->wheel_h - 1) / dash->wheel_h;    /* half the frame, however turned */
    const int wx = m->wheel_x - reach, wy = m->wheel_y - reach, ww = 2 * reach, wh = SCREEN_H - wy < 2 * reach ? SCREEN_H - wy : 2 * reach;
    uint8_t *rgba = calloc(SCREEN_W * SCREEN_H, 4);
    if (rgba == NULL || wh <= 0) return free(rgba), exchange_fail(err, "out of memory"), 0;
    draw_screen(rgba, dash, m);
    const Wheel wheel = { dash, scale };
    const CockpitMake make = { .screen = rgba, .frame_x = wx, .frame_y = wy, .frame_w = ww, .frame_h = wh, .centre_x = reach, .centre_y = reach,
                               .turn = turn_wheel, .ctx = &wheel, .speedo = m->speedo, .tach = m->tach, .mirror = m->mirror, .kmh = kmh };
    const int ok = cockpit_make(&make, donor_bytes, donor_size, out, err);
    free(rgba);
    return ok;
}

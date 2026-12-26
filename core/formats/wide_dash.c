/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/wide_dash.h"

#include "formats/cockpit_make.h"
#include "formats/fsh.h"
#include "formats/png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SCREEN_W = 640, SCREEN_H = 480, SEE_THROUGH = 0xff };
/* the join, as tools/dash_wide_art.py makes it: columns at each side, the rows over the car's screen (under the HUD's bars) whole
 * and the rows fading under them */
enum { BAND = 40, BAND_ROOF = 32, BAND_TOP = 2, MIRROR_X = 960, MIRROR_W = 180, POINTS_RECORD = 0x7c };

/* the entry `name` of the bank, of type `type` */
static int entry_of(const Fsh *fsh, const char *name, FshEntry *out)
{
    uint32_t at = 0;
    return fsh_find(fsh, name, &at) == FSH_OK && fsh_entry(fsh, at, out) == FSH_OK;
}

/* the screen's palette: "!pal", or, where the bank names none (most of the game's), the entry after the screen's block */
static int palette_of(const Fsh *fsh, FshEntry *out)
{
    FshEntry screen;
    if (entry_of(fsh, "!pal", out)) return 1;
    if (!entry_of(fsh, "dash", &screen)) return 0;
    const size_t next = screen.block_size;   /* from the screen's header to the entry after it */
    if (next < 16 || next - 16 > screen.payload_size || screen.payload_size - (next - 16) < 16) return 0;
    const uint8_t *h = screen.payload - 16 + next;
    memset(out, 0, sizeof *out);
    out->type = h[0];
    out->payload = h + 16;
    out->payload_size = screen.payload_size - (next - 16) - 16;
    return 1;
}

int wide_dash_screen(const uint8_t *fsh, size_t len, uint8_t *rgba, ExchangeError *err)
{
    Fsh bank;
    FshEntry screen, colours;
    uint8_t palette[768];
    if (fsh_open(&bank, fsh, len) != FSH_OK || !entry_of(&bank, "dash", &screen) || !palette_of(&bank, &colours)
        || fsh_palette_rgb(&colours, palette) != FSH_OK || screen.type != FSH_TYPE_BITMAP || screen.width != SCREEN_W
        || screen.height != SCREEN_H || screen.payload_size < (size_t)SCREEN_W * SCREEN_H) {
        exchange_fail(err, "the car's dashboard bank has no 640 x 480 screen");
        return 0;
    }
    memset(rgba, 0, (size_t)SCREEN_W * SCREEN_H * 4);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        const uint8_t colour = screen.payload[i];
        if (colour == SEE_THROUGH) continue;
        memcpy(rgba + 4 * i, palette + 3 * colour, 3);
        rgba[4 * i + 3] = 255;
    }
    return 1;
}

int wide_dash_template(const uint8_t *fsh, size_t len, uint8_t **png, size_t *png_len, ExchangeError *err)
{
    uint8_t *screen = malloc((size_t)SCREEN_W * SCREEN_H * 4), *rgba = calloc((size_t)WIDE_DASH_W * WIDE_DASH_H, 4);
    int done = 0;
    if (screen == NULL || rgba == NULL) exchange_fail(err, "out of memory");
    else if (wide_dash_screen(fsh, len, screen, err)) {
        for (int y = 0; y < SCREEN_H; y++)
            memcpy(rgba + 4 * ((size_t)(y + WIDE_DASH_Y) * WIDE_DASH_W + WIDE_DASH_X), screen + 4 * (size_t)y * SCREEN_W, (size_t)SCREEN_W * 4);
        done = png_write_rgba(rgba, WIDE_DASH_W, WIDE_DASH_H, png, png_len) == PNG_OK;
        if (!done) exchange_fail(err, "out of memory");
    }
    free(screen), free(rgba);
    return done;
}

/* how much greener than anything else a pixel is: the generated pictures paint the glass flat green */
static int greenness(const uint8_t *p)
{
    return p[1] - (p[0] > p[2] ? p[0] : p[2]);
}

static void key_green(uint8_t *p)
{
    const int green = greenness(p);
    if (green > 90) {
        p[3] = 0;
    } else if (green > 30) {
        p[3] = (uint8_t)(p[3] * (90 - green) / 60);
        p[1] = p[0] > p[2] ? p[0] : p[2];
    }
}

/* the alpha the picture may keep at (x, y) of the frame's place */
static int band(int x, int y)
{
    if (y < WIDE_DASH_Y + BAND_ROOF) return 255;
    int most = 255 - 255 * (x - WIDE_DASH_X) / BAND;
    const int right = 255 - 255 * (WIDE_DASH_X + SCREEN_W - 1 - x) / BAND;
    const int top = 255 - 255 * (y - WIDE_DASH_Y - BAND_ROOF) / BAND_TOP;
    if (right > most) most = right;
    if (top > most) most = top;
    return most > 0 ? most : 0;
}

int wide_dash_mirror_box(const uint8_t *fsh, size_t len, int box[4])
{
    Fsh bank;
    FshEntry screen;
    if (fsh_open(&bank, fsh, len) != FSH_OK || !entry_of(&bank, "dash", &screen)) return 0;
    /* the blocks after the pixels, each with its own length: the points record is type 0x7c, its count, then int32 x, y */
    for (size_t at = (size_t)screen.width * screen.height; at + 24 <= screen.payload_size;) {
        const uint8_t *const p = screen.payload + at;
        if (p[0] == POINTS_RECORD) {
            if (p[4] < 2) return 0;
            /* the ring and the line of road round it */
            const int out = COCKPIT_MIRROR_HOUSING + 1, most[4] = { SCREEN_W, SCREEN_H, SCREEN_W, SCREEN_H };
            for (int i = 0; i < 4; i++) {
                const uint8_t *q = p + 8 + 4 * i;
                const int v = (int)((uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16 | (uint32_t)q[3] << 24) + (i < 2 ? -out : out);
                box[i] = v < 0 ? 0 : v > most[i] ? most[i] : v;
            }
            return 1;
        }
        const size_t step = (size_t)p[1] | (size_t)p[2] << 8 | (size_t)p[3] << 16;
        if (step == 0) break;
        at += step;
    }
    return 0;
}

int wide_dash_apply(const uint8_t *png, size_t len, const int behind[4], uint8_t **out, size_t *out_len, char mirror[40], ExchangeError *err)
{
    mirror[0] = '\0';
    uint32_t w = 0, h = 0;
    if (png_size(png, len, &w, &h) != PNG_OK) {
        exchange_fail(err, "the picture is not a PNG");
        return 0;
    }
    if (w != WIDE_DASH_W || h != WIDE_DASH_H) {
        exchange_fail(err, "the picture is %u x %u: a wide dashboard picture is %d x %d", w, h, WIDE_DASH_W, WIDE_DASH_H);
        return 0;
    }
    PngImage image = { 0 };
    const PngResult read = png_read(png, len, &image);
    const size_t n = (size_t)WIDE_DASH_W * WIDE_DASH_H;
    uint8_t *rgba = read == PNG_OK ? malloc(4 * n) : NULL;
    if (rgba == NULL) {
        exchange_fail(err, "the picture could not be read: %s", read == PNG_OK ? "out of memory" : png_result_str(read));
        png_free(image.pixels);
        return 0;
    }
    /* an indexed picture (a paint program's own saving) reads as indices: its colours, opaque */
    for (size_t i = 0; i < n; i++) {
        if (image.indexed) memcpy(rgba + 4 * i, image.palette + 3 * image.pixels[i], 3), rgba[4 * i + 3] = 255;
        else memcpy(rgba + 4 * i, image.pixels + 4 * i, 4);
    }
    png_free(image.pixels);
    int generated = 1;
    for (size_t i = 0; i < n && generated; i++) generated = rgba[4 * i + 3] == 255;
    if (generated) {
        for (int y = WIDE_DASH_Y; y < WIDE_DASH_H; y++)
            if (greenness(rgba + 4 * ((size_t)y * WIDE_DASH_W + MIRROR_X)) > 90) {
                snprintf(mirror, 40, "mirror=%d %d %d\n", MIRROR_X, y, MIRROR_W);
                break;
            }
        for (size_t i = 0; i < n; i++) key_green(rgba + 4 * i);
    }
    for (int y = 0; y < WIDE_DASH_H; y++)
        for (int x = 0; x < WIDE_DASH_W; x++) {
            uint8_t *p = rgba + 4 * ((size_t)y * WIDE_DASH_W + (size_t)x);
            const int fx = x - WIDE_DASH_X, fy = y - WIDE_DASH_Y;
            const int kept = behind != NULL && fx >= behind[0] && fx < behind[2] && fy >= behind[1] && fy < behind[3];
            if (!kept && y >= WIDE_DASH_Y && x >= WIDE_DASH_X && x < WIDE_DASH_X + SCREEN_W) {
                const int most = band(x, y);
                if (p[3] > most) p[3] = (uint8_t)most;
            }
            if (p[3] == 0) memset(p, 0, 3);
        }
    const int done = png_write_rgba(rgba, WIDE_DASH_W, WIDE_DASH_H, out, out_len) == PNG_OK;
    free(rgba);
    if (!done) exchange_fail(err, "out of memory");
    return done;
}

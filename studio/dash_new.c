/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/dash_new.h"

#include "formats/dash_spec.h"
#include "formats/fam_image.h"
#include "formats/png.h"
#include "studio/dash_piece.h"
#include "studio/disc_import.h"
#include "studio/fsio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define USAGE "usage: tnfs-studio car dash-new PIECE DIR [--data DIR] [--force]   (DIR: dash.png 640x480, wheel.png, dash.ini)"

enum { PICTURE_COLOURS = 48 };   /* what the game's cockpit holds (core/formats/cockpit_make.c) */

/* DIR/name, an RGBA picture; `w` x `h` 0 for any size. 0 with `err`. free() the pixels with png_free. */
static int picture_read(const char *dir, const char *name, uint32_t w, uint32_t h, PngImage *out, ExchangeError *err)
{
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    size_t len = 0;
    uint8_t *png = fsio_read_file(path, &len, err);
    if (png == NULL) return 0;
    uint32_t wide = 0, high = 0;
    int ok = png_size(png, len, &wide, &high) == PNG_OK;
    if (!ok) exchange_fail(err, "%s is not a PNG", path);
    if (ok && w != 0 && (wide != w || high != h)) ok = 0, exchange_fail(err, "%s is %u x %u: it has to be %u x %u", path, wide, high, w, h);
    if (ok) {
        const PngResult read = png_read(png, len, out);
        if (read != PNG_OK) ok = 0, exchange_fail(err, "%s: %s", path, png_result_str(read));
        else if (out->indexed) ok = 0, exchange_fail(err, "%s is a picture of 256 colours, which keeps nothing see-through: save it as RGBA", path);
    }
    free(png);
    return ok;
}

/* 1 the picture shows more colours than a cockpit holds */
static int too_many_colours(const uint8_t *rgba, size_t pixels)
{
    uint32_t seen[PICTURE_COLOURS];
    int n = 0;
    for (size_t i = 0; i < pixels; i++) {
        if (rgba[4 * i + 3] < FAM_SEEN_ALPHA) continue;
        const uint32_t c = (uint32_t)rgba[4 * i] << 16 | (uint32_t)rgba[4 * i + 1] << 8 | rgba[4 * i + 2];
        int k = 0;
        while (k < n && seen[k] != c) k++;
        if (k < n) continue;
        if (n == PICTURE_COLOURS) return 1;
        seen[n++] = c;
    }
    return 0;
}

static int has_see_through(const uint8_t *rgba, size_t pixels)
{
    for (size_t i = 0; i < pixels; i++)
        if (rgba[4 * i + 3] < FAM_SEEN_ALPHA) return 1;
    return 0;
}

typedef struct {
    DashSpec spec;
    PngImage screen, wheel;
    CockpitWheel turning;
} Own;

static int make_own(void *ctx, const uint8_t *donor, size_t size, int kmh, CockpitFiles *out, ExchangeError *err)
{
    const Own *own = ctx;
    const DashSpec *s = &own->spec;
    CockpitMake make = { .screen = own->screen.pixels, .speedo = s->speedo, .tach = s->tach, .kmh = kmh, .mirror = s->has_mirror ? s->mirror : NULL,
                         .mirror_frame = !s->has_mirror, .donor_lever = s->donor_lever };
    cockpit_wheel_set(&make, &own->turning, s->wheel_x, s->wheel_y);
    make.figure_w = s->figure_w, make.figure_h = s->figure_h;
    memcpy(make.figure_lit, s->figure_lit, 3), memcpy(make.figure_dark, s->figure_dark, 3);
    make.bar_w = s->bar_w, make.bar_h = s->bar_h;
    memcpy(make.bar_lit, s->bar_lit, 3), memcpy(make.bar_red, s->bar_red, 3), memcpy(make.bar_dark, s->bar_dark, 3);
    return cockpit_make(&make, donor, size, out, err);
}

/* where the piece's mod.ini says the game draws the figures and the rev bar this dash has */
static int places_write(const char *piece, const DashSpec *s, ExchangeError *err)
{
    char value[48];
    if (s->figure_w > 0) {
        snprintf(value, sizeof value, "%d,%d,%d", s->figure_x, s->figure_y, s->figure_step);
        if (!disc_card_set(piece, "speed_digits", value, err)) return 0;
    }
    if (s->bar_w == 0) return 1;
    snprintf(value, sizeof value, "%d,%d", s->bar_x, s->bar_y);
    return disc_card_set(piece, "rpm_bar", value, err);
}

static int own_read(const char *dir, Own *own, ExchangeError *err)
{
    char path[1400];
    snprintf(path, sizeof path, "%s/dash.ini", dir);
    size_t len = 0;
    char *text = (char *)fsio_read_file(path, &len, err);
    if (text == NULL) return 0;
    ExchangeError why = { { 0 } };
    const int ok = dash_spec_read(text, len, &own->spec, &why);
    free(text);
    if (!ok) return exchange_fail(err, "%s: %s", path, why.message), 0;
    if (!picture_read(dir, "dash.png", COCKPIT_SCREEN_W, COCKPIT_SCREEN_H, &own->screen, err) || !picture_read(dir, "wheel.png", 0, 0, &own->wheel, err))
        return 0;
    if (!has_see_through(own->screen.pixels, (size_t)COCKPIT_SCREEN_W * COCKPIT_SCREEN_H))
        return exchange_fail(err, "%s/dash.png has nothing see-through: the road has to show through the windscreen", dir), 0;
    own->turning = (CockpitWheel){ .rgba = own->wheel.pixels, .w = (int)own->wheel.width, .h = (int)own->wheel.height,
                                   .pivot_x = (int)own->wheel.width / 2, .pivot_y = (int)own->wheel.height / 2 };
    return 1;
}

int dash_new_command(int argc, char **argv, ExchangeError *err)
{
    const char *piece = NULL, *dir = NULL, *data = "original";
    int force = 0;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--data") == 0 && i + 1 < argc) data = argv[++i];
        else if (strcmp(argv[i], "--force") == 0) force = 1;
        else if (argv[i][0] != '-' && piece == NULL) piece = argv[i];
        else if (argv[i][0] != '-' && dir == NULL) dir = argv[i];
        else return exchange_fail(err, "unexpected argument '%s'; %s", argv[i], USAGE), 0;
    }
    if (dir == NULL) return exchange_fail(err, USAGE), 0;

    Own own = { 0 };
    char stem[64] = "";
    const int ok = own_read(dir, &own, err) && piece_dash_write(piece, data, force, make_own, &own, stem, sizeof stem, err) &&
                   places_write(piece, &own.spec, err);
    if (ok) {
        printf("car dash-new: %s has its own cockpit (%s)\n", piece, stem);
        if (too_many_colours(own.screen.pixels, (size_t)COCKPIT_SCREEN_W * COCKPIT_SCREEN_H))
            printf("note: dash.png has more than %d colours; the game's cockpit holds that many, so shades will band\n", PICTURE_COLOURS);
    }
    png_free(own.screen.pixels), png_free(own.wheel.pixels);
    return ok;
}

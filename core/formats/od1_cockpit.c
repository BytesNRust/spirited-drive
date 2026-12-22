/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/od1_cockpit.h"

#include "formats/fam_image.h"
#include "formats/shpi_build.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SCREEN_W = 640, SCREEN_H = 480, SCALE = 2, COLOURS = 48, FRAMES = 11, SHAPES_MOST = 64, DONOR_MOST = 128, POINTS = 0x7c, POINTS_MOST = 30,
       PAL_AT = 16, PATCH_MARGIN = 6, MASK_BLOCKS = 5, LIST_AT = 24, LIST_HEAD = 20, RUN_SIZE = 8, TACH_MARKS = 10, MPH_MARKS = 19, KMH_MARKS = 15 };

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

void od1_cockpit_free(Od1Cockpit *c)
{
    free(c->fsh), free(c->fmm);
    c->fsh = c->fmm = NULL;
    c->fsh_size = c->fmm_size = 0;
}

typedef struct {
    ShpiDescEntry entries[DONOR_MOST];
    size_t count;
    uint8_t palette[SHPI_PALETTE_BYTES];   /* 6 bits a channel */
} Donor;

static const ShpiDescEntry *donor_shape(const Donor *d, const char *name)
{
    for (size_t i = 0; i < d->count; i++)
        if (memcmp(d->entries[i].name, name, 4) == 0) return &d->entries[i];
    return NULL;
}

/* the points record among the blocks that follow a shape's pixels, its length in `len`; NULL without one */
static const uint8_t *points_of(const ShpiDescEntry *e, size_t *len)
{
    for (size_t at = 0; e->tail != NULL && e->tail_len - at >= 8;) {
        if (e->tail[at] == POINTS) {
            *len = 8 + 8 * (size_t)e->tail[at + 4];
            return *len <= e->tail_len - at ? e->tail + at : NULL;
        }
        const size_t step = (size_t)e->tail[at + 1] | (size_t)e->tail[at + 2] << 8 | (size_t)e->tail[at + 3] << 16;
        if (step == 0 || step >= e->tail_len - at) return NULL;
        at += step;
    }
    return NULL;
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

static int read_donor(const uint8_t *bytes, size_t size, Donor *d, ExchangeError *err)
{
    static const char *const NEEDED[] = { "dash", "gate", "gbak", "smlt", "smdk", "bglt", "bgdk" };
    if (!shpi_describe(bytes, size, d->entries, DONOR_MOST, &d->count, err)) return 0;
    for (size_t i = 0; i < sizeof NEEDED / sizeof NEEDED[0]; i++)
        if (donor_shape(d, NEEDED[i]) == NULL) return exchange_fail(err, "the donor's dashboard has no '%s'", NEEDED[i]), 0;
    size_t len = 0;
    if (points_of(donor_shape(d, "dash"), &len) == NULL || points_of(donor_shape(d, "gate"), &len) == NULL)
        return exchange_fail(err, "the donor's dashboard lacks its points"), 0;
    const ShpiDescEntry *pal = donor_shape(d, "!pal"), *dash = donor_shape(d, "dash");
    if (pal != NULL && (size_t)pal->width * pal->height >= SHPI_PALETTE_BYTES) {
        for (int i = 0; i < SHPI_PALETTE_BYTES; i++) d->palette[i] = (uint8_t)(pal->type == 0x24 ? pal->data[i] >> 2 : pal->data[i]);
        return 1;
    }
    if (dash->tail == NULL || dash->tail_len < PAL_AT + SHPI_PALETTE_BYTES) return exchange_fail(err, "the donor's dashboard has no palette"), 0;
    memcpy(d->palette, dash->tail + PAL_AT, SHPI_PALETTE_BYTES);
    return 1;
}

/* the nearest of the dashboard's own entries, the first 48 */
static uint8_t nearest(const uint8_t *pal6, int r, int g, int b)
{
    int best = 0;
    long best_d = -1;
    for (int i = 0; i < COLOURS; i++) {
        const long dr = (pal6[3 * i] << 2) - r, dg = (pal6[3 * i + 1] << 2) - g, db = (pal6[3 * i + 2] << 2) - b;
        const long d = dr * dr + dg * dg + db * db;
        if (best_d < 0 || d < best_d) best_d = d, best = i;
    }
    return (uint8_t)best;
}

static void indices_of(const uint8_t *rgba, size_t n, const uint8_t *pal6, uint8_t *out)
{
    for (size_t i = 0; i < n; i++)
        out[i] = rgba[4 * i + 3] >= FAM_SEEN_ALPHA ? nearest(pal6, rgba[4 * i], rgba[4 * i + 1], rgba[4 * i + 2]) : FAM_TRANSPARENT;
}

/* a dial's points, relative to its patch at (x, y): a mark each `step` units (hundredths of what the dial turns by), then the needle's centre */
static size_t dial_points(uint8_t *rec, const Od1Dial *dial, int marks, double step, int x, int y)
{
    memset(rec, 0, 8);
    rec[0] = POINTS, rec[4] = (uint8_t)(marks + 1);
    for (int i = 0; i <= marks; i++) {
        double turn = i * step * dial->per_100;
        if (turn > dial->sweep) turn = dial->sweep;
        const double angle = (dial->zero + turn) * 3.14159265358979323846 / 180.0;
        const long px = i < marks ? lround(dial->x + dial->radius * cos(angle)) : dial->x;
        const long py = i < marks ? lround(dial->y + dial->radius * sin(angle)) : dial->y;
        put32(rec + 8 + 8 * i, (uint32_t)(px - x)), put32(rec + 12 + 8 * i, (uint32_t)(py - y));
    }
    return 8 + 8 * (size_t)(marks + 1);
}

static ShpiDescEntry shape_of(const char *name, int w, int h, int x, int y, const uint8_t *data)
{
    ShpiDescEntry e;
    memset(&e, 0, sizeof e);
    memcpy(e.name, name, 4);
    e.type = 0x7b, e.width = (uint16_t)w, e.height = (uint16_t)h, e.misc[2] = (int16_t)x, e.misc[3] = (int16_t)y;
    e.data = data, e.block_size = SHPI_BLOCK_AUTO;
    return e;
}

/* the donor's shape, its pixels of the first 48 colours found again in ours (the rest are the donor's, which the palette keeps), its points kept */
static int borrow(const Donor *d, const char *name, const uint8_t *pal6, ShpiDescEntry *out, uint8_t **owned)
{
    const ShpiDescEntry *from = donor_shape(d, name);
    const size_t n = (size_t)from->width * from->height;
    uint8_t *pixels = malloc(n ? n : 1);
    if (pixels == NULL) return 0;
    for (size_t i = 0; i < n; i++) {
        const uint8_t k = from->data[i];
        pixels[i] = k < COLOURS ? nearest(pal6, d->palette[3 * k] << 2, d->palette[3 * k + 1] << 2, d->palette[3 * k + 2] << 2) : k;
    }
    *out = *from;
    out->data = *owned = pixels;
    out->tail = points_of(from, &out->tail_len);
    if (out->tail == NULL) out->tail_len = 0;
    out->block_size = SHPI_BLOCK_AUTO, out->lead = NULL, out->lead_len = 0;
    return 1;
}

/* the game's mirror box (points 0 and 1) */
static void mirror_box(uint8_t *record, const int box[4])
{
    if (record[4] < 2) return;
    for (int i = 0; i < 4; i++) put32(record + 8 + 4 * i, (uint32_t)box[i]);
}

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

/* the mask: the see-through pixels copied from the view, one list for the four the game may ask for */
static uint8_t *mask_of(const uint8_t *dash, size_t *size)
{
    uint8_t *out = calloc(1, LIST_AT + LIST_HEAD + 2 * MASK_BLOCKS + (size_t)RUN_SIZE * SCREEN_W * SCREEN_H / 2);
    if (out == NULL) return NULL;
    memset(out, 0x77, 4), put32(out + 4, 4);
    for (int i = 0; i < 4; i++) put32(out + 8 + 4 * i, LIST_AT);
    uint8_t *list = out + LIST_AT, *at = list + LIST_HEAD;
    memcpy(list, "BAMF", 4);
    list[8] = MASK_BLOCKS;
    put32(list + 12, 0x10000);
    for (int block = 0; block < MASK_BLOCKS; block++) {
        uint8_t *count = at;
        uint32_t runs = 0;
        at += 2;
        const long end = (long)(block + 1) << 16;
        for (long i = (long)block << 16; i < end && i < (long)SCREEN_W * SCREEN_H;) {
            if (dash[i] != FAM_TRANSPARENT) { i++; continue; }
            const long from = i;
            do i++; while (i < end && i % SCREEN_W != 0 && dash[i] == FAM_TRANSPARENT);
            put32(at, (uint32_t)from), at[4] = (uint8_t)from, at[5] = (uint8_t)(from >> 8);
            at[6] = (uint8_t)(i - from), at[7] = (uint8_t)((i - from) >> 8);
            at += RUN_SIZE, runs++;
        }
        count[0] = (uint8_t)runs, count[1] = (uint8_t)(runs >> 8);
    }
    put32(list + 4, (uint32_t)(at - list));
    *size = (size_t)(at - out);
    return out;
}

/* what of the wheel frame (at x, y on the screen) lies on a dial's patch; the game paints it back over the dial */
static void cover_of(const uint8_t *wheel, int w, int h, int x, int y, const ShpiDescEntry *dial, uint8_t *out)
{
    memset(out, FAM_TRANSPARENT, (size_t)dial->width * dial->height);
    for (int row = 0; row < dial->height; row++)
        for (int col = 0; col < dial->width; col++) {
            const int wx = dial->misc[2] + col - x, wy = dial->misc[3] + row - y;
            if (wx >= 0 && wy >= 0 && wx < w && wy < h) out[row * dial->width + col] = wheel[wy * w + wx];
        }
}

int od1_cockpit(const Od1Dash *dash, const Od1Measures *m, const uint8_t *donor_bytes, size_t donor_size, int kmh, Od1Cockpit *out, ExchangeError *err)
{
    static const char *const FRAME_NAMES[FRAMES] = { "wstr", "wl06", "wl14", "wl22", "wl32", "wl45", "wr06", "wr14", "wr22", "wr32", "wr45" };
    static const int FRAME_TURNS[FRAMES] = { 0, -6, -14, -22, -32, -45, 6, 14, 22, 32, 45 };
    static const char *const BORROWED[] = { "gate", "gbak", "smlt", "smdk", "bglt", "bgdk", "nob1", "lth3", "lth2", "lth1" };
    memset(out, 0, sizeof *out);
    if (m == NULL) return exchange_fail(err, "this car's dashboard has no measures yet"), 0;
    Donor *donor = calloc(1, sizeof *donor);
    if (donor == NULL) return exchange_fail(err, "out of memory"), 0;
    if (!read_donor(donor_bytes, donor_size, donor, err)) return free(donor), 0;

    const double scale = 2.0 * m->wheel_radius / dash->wheel_h;                          /* the PS1 stretches the wheel to its radius */
    const int longest = dash->wheel_w > dash->wheel_h ? dash->wheel_w : dash->wheel_h;
    const int reach = (longest * m->wheel_radius + dash->wheel_h - 1) / dash->wheel_h;    /* half the frame, however turned */
    const int wx = m->wheel_x - reach, wy = m->wheel_y - reach, ww = 2 * reach, wh = SCREEN_H - wy < 2 * reach ? SCREEN_H - wy : 2 * reach;
    ShpiDescEntry e[SHAPES_MOST];
    uint8_t *owned[SHAPES_MOST] = { 0 }, palette[SHPI_PALETTE_BYTES], ours[SHPI_PALETTE_BYTES];
    size_t n = 0, held = 0;
    uint8_t dash_rec[8 + 8 * 255];
    uint8_t *rgba = calloc(SCREEN_W * SCREEN_H, 4), *wheel_rgba = calloc((size_t)ww * (size_t)wh, 4);
    uint8_t *screen = malloc(SCREEN_W * SCREEN_H);
    int ok = rgba != NULL && wheel_rgba != NULL && screen != NULL && wh > 0;
    if (ok) {
        draw_screen(rgba, dash, m);
        od1_dash_draw_turned(wheel_rgba, ww, wh, dash->wheel, dash->wheel_w, dash->wheel_h, scale, reach, reach, 0);
        const FamPicture pics[2] = { { SCREEN_W, SCREEN_H, rgba }, { (uint32_t)ww, (uint32_t)wh, wheel_rgba } };
        ok = fam_palette_cut(pics, 2, COLOURS, ours);
    }
    if (ok) {
        memcpy(palette, donor->palette, sizeof palette);
        memcpy(palette, ours, 3 * COLOURS);
        e[n] = shape_of("!pal", 256, 3, 0, 0, palette);
        e[n].type = 0x22, e[n].misc[0] = 0, n++;

        indices_of(rgba, SCREEN_W * SCREEN_H, palette, screen);
        e[n] = shape_of("dash", SCREEN_W, SCREEN_H, 0, 0, screen);
        const uint8_t *points = points_of(donor_shape(donor, "dash"), &e[n].tail_len);
        memcpy(dash_rec, points, e[n].tail_len);
        mirror_box(dash_rec, m->mirror);
        e[n].tail = dash_rec, n++;
    }
    uint8_t dial_rec[2][8 + 8 * POINTS_MOST];
    size_t dials[2] = { 0, 0 };                     /* where 'tach' and 'sped' are among the shapes */
    char covers[2 * FRAMES][5];
    for (int g = 0; ok && g < 2; g++) {
        const Od1Dial *dial = g == 0 ? &m->tach : &m->speedo;
        const int r = dial->radius + PATCH_MARGIN, x = dial->x - r, y = dial->y - r, side = 2 * r;
        uint8_t *patch = owned[held++] = malloc((size_t)side * (size_t)side);
        if ((ok = patch != NULL) == 0) break;
        for (int row = 0; row < side; row++) memcpy(patch + row * side, screen + (y + row) * SCREEN_W + x, (size_t)side);
        dials[g] = n;
        e[n] = shape_of(g == 0 ? "tach" : "sped", side, side, x, y, patch);
        /* 1024 rpm a mark; 20 km/h, or 10 mph, a mark */
        const int marks = g == 0 ? TACH_MARKS : kmh ? KMH_MARKS : MPH_MARKS;
        e[n].tail = dial_rec[g], e[n].tail_len = dial_points(dial_rec[g], dial, marks, g == 0 ? 1.024 : kmh ? 0.2 : 0.16093, x, y), n++;
    }
    for (size_t i = 0; ok && i < sizeof BORROWED / sizeof BORROWED[0]; i++) {
        if (donor_shape(donor, BORROWED[i]) == NULL) continue;
        ok = borrow(donor, BORROWED[i], palette, &e[n], &owned[held]);
        if (ok) n++, held++;
    }
    for (int i = 0; ok && i < FRAMES; i++) {
        uint8_t *pixels = owned[held++] = malloc((size_t)ww * (size_t)wh);
        if ((ok = pixels != NULL) == 0) break;
        memset(wheel_rgba, 0, (size_t)ww * (size_t)wh * 4);
        od1_dash_draw_turned(wheel_rgba, ww, wh, dash->wheel, dash->wheel_w, dash->wheel_h, scale, reach, reach, FRAME_TURNS[i]);
        indices_of(wheel_rgba, (size_t)ww * (size_t)wh, palette, pixels);
        e[n++] = shape_of(FRAME_NAMES[i], ww, wh, wx, wy, pixels);
        for (int g = 0; ok && g < 2; g++) {          /* 'tstr', 'tl06'... over the tach, 'sstr'... over the speedometer */
            const ShpiDescEntry *dial = &e[dials[g]];
            uint8_t *cover = owned[held++] = malloc((size_t)dial->width * dial->height);
            if ((ok = cover != NULL) == 0) break;
            cover_of(pixels, ww, wh, wx, wy, dial, cover);
            char *name = covers[2 * i + g];
            snprintf(name, 5, "%c%s", g == 0 ? 't' : 's', FRAME_NAMES[i] + 1);
            e[n++] = shape_of(name, dial->width, dial->height, dial->misc[2], dial->misc[3], cover);
        }
    }
    if (ok) {
        for (size_t i = 0; i < n; i++) e[i].dir_index = (uint32_t)i;
        ok = shpi_build(e, n, &out->fsh, &out->fsh_size, err) && (out->fmm = mask_of(screen, &out->fmm_size)) != NULL;
    } else
        exchange_fail(err, "out of memory");
    for (size_t i = 0; i < held; i++) free(owned[i]);
    free(rgba), free(wheel_rgba), free(screen), free(donor);
    if (!ok) od1_cockpit_free(out);
    return ok;
}

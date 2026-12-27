/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/cockpit_make.h"

#include "formats/fam_image.h"
#include "formats/shpi_build.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979323846

enum { SCREEN_W = COCKPIT_SCREEN_W, SCREEN_H = COCKPIT_SCREEN_H, COLOURS = 48, FRAMES = 11, SHAPES_MOST = 64, DONOR_MOST = 128, POINTS = 0x7c,
       POINTS_MOST = 30, PAL_AT = 16, MASK_BLOCKS = 5, LIST_AT = 24, LIST_HEAD = 20, RUN_SIZE = 8, MARKS = POINTS_MOST - 1, PATCH_MARGIN = COCKPIT_PATCH_MARGIN,
       SWATCH = 64 };

void cockpit_files_free(CockpitFiles *c)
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

static void places_record(uint8_t *rec, const int (*at)[2], int count)
{
    memset(rec, 0, 8);
    rec[0] = POINTS, rec[4] = (uint8_t)count;
    for (int i = 0; i < count; i++) put32(rec + 8 + 8 * i, (uint32_t)at[i][0]), put32(rec + 12 + 8 * i, (uint32_t)at[i][1]);
}

static void own_shape(Donor *d, const char *name, int w, int h, int x, int y, const uint8_t *data, const uint8_t *tail, size_t tail_len)
{
    ShpiDescEntry *e = &d->entries[d->count++];
    memcpy(e->name, name, 4);
    e->type = 0x7b, e->width = (uint16_t)w, e->height = (uint16_t)h, e->misc[2] = (int16_t)x, e->misc[3] = (int16_t)y;
    e->data = data, e->tail = tail, e->tail_len = tail_len;
}

/* no CD car under the dashboard: our own places (the mirror top right, the gear gate low right, the lights' row, never seen with our detector on
 * the visor) and our own lights, flat rectangles */
static void own_donor(Donor *d)
{
    static const int DASH_AT[10][2] = { { 528, 64 }, { 628, 108 }, { 280, 64 }, { 240, 64 }, { 248, 64 }, { 256, 64 }, { 264, 64 }, { 272, 64 },
                                        { 290, 70 }, { 250, 70 } };
    static const int GATE_AT[9][2] = { { 100, 85 }, { 60, 55 }, { 20, 25 }, { 20, 85 }, { 60, 25 }, { 60, 85 }, { 100, 25 }, { 100, 85 }, { 60, 55 } };
    static uint8_t dash_rec[8 + 8 * 10], gate_rec[8 + 8 * 9], dark[40], lit[40];
    places_record(dash_rec, DASH_AT, 10), places_record(gate_rec, GATE_AT, 9);
    memset(lit, 1, sizeof lit);
    d->palette[0] = d->palette[1] = d->palette[2] = 6, d->palette[3] = 63;   /* dark, lit red */
    own_shape(d, "dash", SCREEN_W, SCREEN_H, 0, 0, NULL, dash_rec, sizeof dash_rec);
    own_shape(d, "gate", 120, 110, 500, 350, NULL, gate_rec, sizeof gate_rec);
    own_shape(d, "gbak", 120, 110, 500, 350, NULL, NULL, 0);
    own_shape(d, "smlt", 6, 4, 240, 64, lit, NULL, 0);
    own_shape(d, "smdk", 6, 4, 240, 64, dark, NULL, 0);
    own_shape(d, "bglt", 10, 4, 280, 64, lit, NULL, 0);
    own_shape(d, "bgdk", 10, 4, 280, 64, dark, NULL, 0);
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

/* degrees from the zero at `hundreds` of what the dial shows */
static double turned(const CockpitDial *dial, const CockpitMarks *marks, double hundreds)
{
    if (marks == NULL) return fmin(hundreds * dial->per_100, dial->sweep);
    const double at = hundreds / marks->step;
    if (at >= marks->count - 1) return marks->turn[marks->count - 1];
    const int i = (int)at;
    return marks->turn[i] + (at - i) * (marks->turn[i + 1] - marks->turn[i]);
}

/* a dial's points, relative to its patch at (x, y): a mark each `step` units (hundredths of what the dial turns by), then the needle's centre */
static size_t dial_points(uint8_t *rec, const CockpitDial *dial, const CockpitMarks *painted, int marks, double step, int x, int y)
{
    memset(rec, 0, 8);
    rec[0] = POINTS, rec[4] = (uint8_t)(marks + 1);
    for (int i = 0; i <= marks; i++) {
        const double angle = (dial->zero + turned(dial, painted, i * step)) * 3.14159265358979323846 / 180.0;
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

/* a dark housing COCKPIT_MIRROR_HOUSING thick round the mirror box (the dash record's points 0 and 1), for a cabin drawn with none, and a line of road
 * round it, where the game's growth of the mirror's piece stops: a roof behind would go along with the mirror and leave holes */
static void mirror_housing(uint8_t *screen, const uint8_t *record, uint8_t colour)
{
    if (record[4] < 2) return;
    int box[4];
    for (int i = 0; i < 4; i++)
        box[i] = (int)((uint32_t)record[8 + 4 * i] | (uint32_t)record[9 + 4 * i] << 8 | (uint32_t)record[10 + 4 * i] << 16 | (uint32_t)record[11 + 4 * i] << 24);
    const int out = COCKPIT_MIRROR_HOUSING + 1;
    for (int y = box[1] - out; y < box[3] + out; y++)
        for (int x = box[0] - out; x < box[2] + out; x++) {
            if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H || (x >= box[0] && x < box[2] && y >= box[1] && y < box[3])) continue;
            const int ring = x < box[0] - COCKPIT_MIRROR_HOUSING || x >= box[2] + COCKPIT_MIRROR_HOUSING || y < box[1] - COCKPIT_MIRROR_HOUSING || y >= box[3] + COCKPIT_MIRROR_HOUSING;
            screen[y * SCREEN_W + x] = ring ? FAM_TRANSPARENT : colour;
        }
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

/* the donor's shape `name` with the dashboard's own pixels at its place, its points kept: what the game pastes to put the dashboard back */
static int cut(const Donor *d, const char *name, const uint8_t *screen, ShpiDescEntry *out, uint8_t **owned, ExchangeError *err)
{
    const ShpiDescEntry *from = donor_shape(d, name);
    const int x = from->misc[2], y = from->misc[3], w = from->width, h = from->height;
    if (x < 0 || y < 0 || x + w > SCREEN_W || y + h > SCREEN_H) return exchange_fail(err, "the donor's '%s' lies off the screen", name), 0;
    uint8_t *pixels = *owned = malloc((size_t)w * (size_t)h + 1);
    if (pixels == NULL) return exchange_fail(err, "out of memory"), 0;
    for (int row = 0; row < h; row++) memcpy(pixels + row * w, screen + (y + row) * SCREEN_W + x, (size_t)w);
    *out = *from;
    out->data = pixels;
    out->tail = points_of(from, &out->tail_len);
    if (out->tail == NULL) out->tail_len = 0;
    out->block_size = SHPI_BLOCK_AUTO, out->lead = NULL, out->lead_len = 0;
    return 1;
}

/* 1 the dial's patch, the needle's reach and the margin round it, lies on the screen */
static int on_screen(const CockpitDial *d)
{
    const int r = d->radius + PATCH_MARGIN;
    return d->x >= r && d->y >= r && d->x + r <= SCREEN_W && d->y + r <= SCREEN_H;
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

/* the wheel turned about its centre, drawn on a clear picture: the four nearest pixels, weighed by how much of each is seen */
static void turn_wheel(const void *ctx, uint8_t *rgba, int w, int h, int cx, int cy, int degrees)
{
    const CockpitWheel *d = ctx;
    const double c = cos(degrees * PI / 180.0), s = sin(degrees * PI / 180.0);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const double dx = x - cx, dy = y - cy;
            const double u = d->pivot_x + c * dx + s * dy, v = d->pivot_y - s * dx + c * dy;
            const int u0 = (int)floor(u), v0 = (int)floor(v);
            double sum[3] = { 0 }, seen = 0;
            for (int k = 0; k < 4; k++) {
                const int px = u0 + (k & 1), py = v0 + (k >> 1);
                if (px < 0 || py < 0 || px >= d->w || py >= d->h) continue;
                const uint8_t *from = d->rgba + 4 * ((size_t)py * (size_t)d->w + (size_t)px);
                const double share = (1.0 - fabs(u - px)) * (1.0 - fabs(v - py)) * from[3];
                for (int i = 0; i < 3; i++) sum[i] += share * from[i];
                seen += share;
            }
            if (seen < FAM_SEEN_ALPHA) continue;
            uint8_t *to = rgba + 4 * ((size_t)y * (size_t)w + (size_t)x);
            for (int i = 0; i < 3; i++) to[i] = (uint8_t)lround(sum[i] / seen);
            to[3] = 255;
        }
}

/* how far from its centre the wheel reaches: half the side of a frame that holds it however turned */
static int reach_of(const CockpitWheel *d)
{
    double most = 1;
    for (int y = 0; y < d->h; y++)
        for (int x = 0; x < d->w; x++)
            if (d->rgba[4 * ((size_t)y * (size_t)d->w + (size_t)x) + 3] >= FAM_SEEN_ALPHA) most = fmax(most, hypot(x - d->pivot_x, y - d->pivot_y));
    return (int)ceil(most) + 1;
}

void cockpit_wheel_set(CockpitMake *make, const CockpitWheel *wheel, int at_x, int at_y)
{
    const int reach = reach_of(wheel);
    const int left = at_x > reach ? at_x - reach : 0, top = at_y > reach ? at_y - reach : 0;
    const int right = at_x + reach < SCREEN_W ? at_x + reach : SCREEN_W, bottom = at_y + reach < SCREEN_H ? at_y + reach : SCREEN_H;
    make->frame_x = left, make->frame_y = top, make->frame_w = right - left, make->frame_h = bottom - top;
    make->centre_x = at_x - left, make->centre_y = at_y - top;
    make->turn = turn_wheel, make->ctx = wheel;
}

/* 1 the mirror's box, left top right bottom, is a box on the screen */
static int mirror_on_screen(const int box[4])
{
    return box[0] >= 0 && box[1] >= 0 && box[0] < box[2] && box[1] < box[3] && box[2] <= SCREEN_W && box[3] <= SCREEN_H;
}

/* a figure's seven segments on a w x h picture of indices: top, upper left, upper right, middle, lower left, lower right, bottom */
static void figure_of(const char *segments, int w, int h, uint8_t lit, uint8_t dark, uint8_t *out)
{
    const int t = w >= 10 ? w / 5 : 1, mid = h / 2 - t / 2;
    const int box[7][4] = { { t, 0, w - t, t },     { 0, t, t, h / 2 },     { w - t, t, w, h / 2 },     { t, mid, w - t, mid + t },
                            { 0, h / 2, t, h - t }, { w - t, h / 2, w, h - t }, { t, h - t, w - t, h } };   /* left, top, right, bottom */
    memset(out, dark, (size_t)w * (size_t)h);
    for (int i = 0; i < 7; i++)
        for (int y = box[i][1]; segments[i] == '1' && y < box[i][3]; y++)
            for (int x = box[i][0]; x < box[i][2]; x++) out[y * w + x] = lit;
}

/* a rev bar's picture of indices: segments of `colour` with gaps between */
static void bar_of(int w, int h, uint8_t colour, uint8_t gap, uint8_t *out)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) out[y * w + x] = x % COCKPIT_BAR_PITCH < COCKPIT_BAR_SEGMENT ? colour : gap;
}

int cockpit_make(const CockpitMake *in, const uint8_t *donor_bytes, size_t donor_size, CockpitFiles *out, ExchangeError *err)
{
    static const char *const FRAME_NAMES[FRAMES] = { "wstr", "wl06", "wl14", "wl22", "wl32", "wl45", "wr06", "wr14", "wr22", "wr32", "wr45" };
    static const int FRAME_TURNS[FRAMES] = { 0, -6, -14, -22, -32, -45, 6, 14, 22, 32, 45 };
    static const char *const BORROWED[] = { "smlt", "smdk", "bglt", "bgdk" };
    static const char *const LEVER[] = { "nob1", "lth3", "lth2", "lth1" };   /* the knob and the arm */
    memset(out, 0, sizeof *out);
    if (!on_screen(&in->speedo) || !on_screen(&in->tach)) return exchange_fail(err, "a dial does not fit on the 640 x 480 screen"), 0;
    if (in->mirror != NULL && !mirror_on_screen(in->mirror)) return exchange_fail(err, "the mirror does not fit on the 640 x 480 screen"), 0;
    Donor *donor = calloc(1, sizeof *donor);
    if (donor == NULL) return exchange_fail(err, "out of memory"), 0;
    if (donor_bytes == NULL) own_donor(donor);
    else if (!read_donor(donor_bytes, donor_size, donor, err)) return free(donor), 0;

    const int wx = in->frame_x, wy = in->frame_y, ww = in->frame_w, wh = in->frame_h;
    ShpiDescEntry e[SHAPES_MOST];
    uint8_t *owned[SHAPES_MOST] = { 0 }, palette[SHPI_PALETTE_BYTES], ours[SHPI_PALETTE_BYTES];
    size_t n = 0, held = 0;
    uint8_t dash_rec[8 + 8 * 255];
    uint8_t *wheel_rgba = calloc((size_t)ww * (size_t)wh, 4);
    uint8_t *screen = malloc(SCREEN_W * SCREEN_H);
    int ok = wheel_rgba != NULL && screen != NULL && wh > 0;
    if (ok) {
        in->turn(in->ctx, wheel_rgba, ww, wh, in->centre_x, in->centre_y, 0);
        /* the figures' and the bar's colours in enough pixels to keep a place of their own among the 48 */
        const uint8_t *own[5];
        int colours = 0;
        if (in->figure_w > 0) own[colours++] = in->figure_lit, own[colours++] = in->figure_dark;
        if (in->bar_w > 0) own[colours++] = in->bar_lit, own[colours++] = in->bar_red, own[colours++] = in->bar_dark;
        uint8_t swatch[4 * SWATCH * 5];
        for (int i = 0; i < SWATCH * colours; i++) memcpy(swatch + 4 * i, own[i / SWATCH], 3), swatch[4 * i + 3] = 255;
        const FamPicture pics[3] = { { SCREEN_W, SCREEN_H, (uint8_t *)in->screen }, { (uint32_t)ww, (uint32_t)wh, wheel_rgba }, { SWATCH, (uint32_t)colours, swatch } };
        ok = fam_palette_cut(pics, colours > 0 ? 3 : 2, COLOURS, ours);
    }
    if (ok) {
        memcpy(palette, donor->palette, sizeof palette);
        memcpy(palette, ours, 3 * COLOURS);
        e[n] = shape_of("!pal", 256, 3, 0, 0, palette);
        e[n].type = 0x22, e[n].misc[0] = 0, n++;

        indices_of(in->screen, SCREEN_W * SCREEN_H, palette, screen);
        e[n] = shape_of("dash", SCREEN_W, SCREEN_H, 0, 0, screen);
        const uint8_t *points = points_of(donor_shape(donor, "dash"), &e[n].tail_len);
        memcpy(dash_rec, points, e[n].tail_len);
        if (in->mirror != NULL) mirror_box(dash_rec, in->mirror);
        if (in->mirror_frame || (donor_bytes == NULL && in->mirror == NULL)) mirror_housing(screen, dash_rec, nearest(palette, 16, 16, 20));
        e[n].tail = dash_rec, n++;
    }
    uint8_t dial_rec[2][8 + 8 * POINTS_MOST];
    size_t dials[2] = { 0, 0 };                     /* where 'tach' and 'sped' are among the shapes */
    char covers[2 * FRAMES][5];
    for (int g = 0; ok && g < 2; g++) {
        const CockpitDial *dial = g == 0 ? &in->tach : &in->speedo;
        const int r = dial->radius + PATCH_MARGIN, x = dial->x - r, y = dial->y - r, side = 2 * r;
        uint8_t *patch = owned[held++] = malloc((size_t)side * (size_t)side);
        if ((ok = patch != NULL) == 0) break;
        for (int row = 0; row < side; row++) memcpy(patch + row * side, screen + (y + row) * SCREEN_W + x, (size_t)side);
        dials[g] = n;
        e[n] = shape_of(g == 0 ? "tach" : "sped", side, side, x, y, patch);
        /* 1024 rpm a mark; 20 km/h, or 10 mph, a mark; as many as the format holds, so the needle past the painted end stays there */
        e[n].tail = dial_rec[g], e[n].tail_len = dial_points(dial_rec[g], dial, g == 0 ? in->tach_marks : in->speedo_marks, MARKS, g == 0 ? 1.024 : in->kmh ? 0.2 : 0.16093, x, y), n++;
    }
    for (int i = 0; ok && i < 2; i++) {          /* 'gate', drawn at a gear change, and 'gbak', drawn after it */
        const char *name = i == 0 ? "gate" : "gbak";
        ok = i == 0 && in->donor_lever ? borrow(donor, name, palette, &e[n], &owned[held]) : cut(donor, name, screen, &e[n], &owned[held], err);
        if (ok) n++, held++;
    }
    for (size_t i = 0; ok && i < sizeof BORROWED / sizeof BORROWED[0] + (in->donor_lever ? sizeof LEVER / sizeof LEVER[0] : 0); i++) {
        const char *name = i < sizeof BORROWED / sizeof BORROWED[0] ? BORROWED[i] : LEVER[i - sizeof BORROWED / sizeof BORROWED[0]];
        if (donor_shape(donor, name) == NULL) continue;
        ok = borrow(donor, name, palette, &e[n], &owned[held]);
        if (ok) n++, held++;
    }
    for (int i = 0; ok && i < FRAMES; i++) {
        uint8_t *pixels = owned[held++] = malloc((size_t)ww * (size_t)wh);
        if ((ok = pixels != NULL) == 0) break;
        memset(wheel_rgba, 0, (size_t)ww * (size_t)wh * 4);
        in->turn(in->ctx, wheel_rgba, ww, wh, in->centre_x, in->centre_y, FRAME_TURNS[i]);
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
    static const char *const FIGURES[11] = { "num0", "num1", "num2", "num3", "num4", "num5", "num6", "num7", "num8", "num9", "numb" };
    static const char *const SEGMENTS[11] = { "1110111", "0010010", "1011101", "1011011", "0111010", "1101011", "1101111", "1010010",
                                              "1111111", "1111011", "0000000" };
    for (int i = 0; ok && in->figure_w > 0 && i < 11; i++) {
        uint8_t *pixels = owned[held++] = malloc((size_t)in->figure_w * (size_t)in->figure_h);
        if ((ok = pixels != NULL) == 0) break;
        figure_of(SEGMENTS[i], in->figure_w, in->figure_h, nearest(palette, in->figure_lit[0], in->figure_lit[1], in->figure_lit[2]),
                  nearest(palette, in->figure_dark[0], in->figure_dark[1], in->figure_dark[2]), pixels);
        e[n++] = shape_of(FIGURES[i], in->figure_w, in->figure_h, 0, 0, pixels);
    }
    static const char *const BAR[3] = { "rpmd", "rpml", "rpmr" };
    for (int i = 0; ok && in->bar_w > 0 && i < 3; i++) {
        uint8_t *pixels = owned[held++] = malloc((size_t)in->bar_w * (size_t)in->bar_h);
        if ((ok = pixels != NULL) == 0) break;
        const uint8_t *rgb = i == 0 ? in->bar_dark : i == 1 ? in->bar_lit : in->bar_red;
        bar_of(in->bar_w, in->bar_h, nearest(palette, rgb[0], rgb[1], rgb[2]), nearest(palette, 16, 16, 20), pixels);
        e[n++] = shape_of(BAR[i], in->bar_w, in->bar_h, 0, 0, pixels);
    }
    if (ok) {
        for (size_t i = 0; i < n; i++) e[i].dir_index = (uint32_t)i;
        ok = shpi_build(e, n, &out->fsh, &out->fsh_size, err) && (out->fmm = mask_of(screen, &out->fmm_size)) != NULL;
    } else if (err->message[0] == '\0')
        exchange_fail(err, "out of memory");
    for (size_t i = 0; i < held; i++) free(owned[i]);
    free(wheel_rgba), free(screen), free(donor);
    if (!ok) cockpit_files_free(out);
    return ok;
}

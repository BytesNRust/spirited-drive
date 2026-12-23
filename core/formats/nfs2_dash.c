/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/nfs2_dash.h"

#include "formats/qfs.h"
#include "formats/shpi_build.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SCREEN_W = COCKPIT_SCREEN_W, SCREEN_H = COCKPIT_SCREEN_H, BITMAP = 0x7b, POINTS = 0x7c, PALETTE_BYTES = 1024, CLEAR = 255, ENTRIES_MOST = 64,
       TACH_AT = 0, TACH_MARKS_MOST = 11, SPEEDO_AT = 12, SPEEDO_MARKS_MOST = 16, POINT_COUNT = 29, BANK_MOST = 16 << 20 };

#define PI 3.14159265358979323846

/* the postures in the order they are kept: straight, the left ones by how far, the right ones */
static const char POSTURES[NFS2_POSTURES][5] = { "00cc", "04cc", "12cc", "18cc", "27cc", "38cc", "04cw", "12cw", "18cw", "27cw", "38cw" };

void nfs2_dash_free(Nfs2Dash *d)
{
    free(d->board), free(d->postures);
    d->board = d->postures = NULL;
}

static uint32_t get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

typedef struct {
    ShpiDescEntry entries[ENTRIES_MOST];
    size_t count;
    uint8_t palette[PALETTE_BYTES];      /* BGRA */
} Bank;

static const ShpiDescEntry *entry_of(const Bank *bank, const char *name)
{
    for (size_t i = 0; i < bank->count; i++)
        if (memcmp(bank->entries[i].name, name, 4) == 0) return &bank->entries[i];
    return NULL;
}

/* the entry's pixels as RGBA on `out`, a picture of w x h, with its corner at (x, y): what is clear or outside is left alone */
static void draw(const Bank *bank, const ShpiDescEntry *e, uint8_t *out, int w, int h, int x, int y)
{
    for (int row = 0; row < e->height; row++)
        for (int col = 0; col < e->width; col++) {
            const uint8_t k = e->data[(size_t)row * e->width + col];
            if (k == CLEAR || x + col < 0 || y + row < 0 || x + col >= w || y + row >= h) continue;
            uint8_t *to = out + 4 * ((size_t)(y + row) * (size_t)w + (size_t)(x + col));
            const uint8_t *c = bank->palette + 4 * k;
            to[0] = c[2], to[1] = c[1], to[2] = c[0], to[3] = 255;
        }
}

/* the mirror on the board; its glass, the colour it has most of, is left clear and boxed */
static void draw_mirror(const Bank *bank, const ShpiDescEntry *e, Nfs2Dash *d)
{
    const int x = e->misc[2], y = e->misc[3];
    size_t of[256] = { 0 };
    for (size_t i = 0; i < (size_t)e->width * e->height; i++) of[e->data[i]]++;
    int glass = 0;
    for (int k = 1; k < CLEAR; k++)
        if (of[k] > of[glass]) glass = k;
    draw(bank, e, d->board, SCREEN_W, SCREEN_H, x, y);
    int box[4] = { SCREEN_W, SCREEN_H, 0, 0 };
    for (int row = 0; row < e->height; row++)
        for (int col = 0; col < e->width; col++) {
            const int sx = x + col, sy = y + row;
            if (e->data[(size_t)row * e->width + col] != glass || sx < 0 || sy < 0 || sx >= SCREEN_W || sy >= SCREEN_H) continue;
            memset(d->board + 4 * ((size_t)sy * SCREEN_W + (size_t)sx), 0, 4);
            box[0] = sx < box[0] ? sx : box[0], box[1] = sy < box[1] ? sy : box[1];
            box[2] = sx + 1 > box[2] ? sx + 1 : box[2], box[3] = sy + 1 > box[3] ? sy + 1 : box[3];
        }
    /* the game wants the far corner on the screen too */
    box[2] = box[2] < SCREEN_W ? box[2] : SCREEN_W - 1, box[3] = box[3] < SCREEN_H ? box[3] : SCREEN_H - 1;
    if (box[2] > box[0]) memcpy(d->mirror, box, sizeof box);
}

/* the points record among the blocks after the board's pixels; NULL without `POINT_COUNT` places */
static const uint8_t *points_of(const ShpiDescEntry *e)
{
    for (size_t at = 0; e->tail != NULL && e->tail_len - at >= 8;) {
        const uint8_t *b = e->tail + at;
        if (b[0] == POINTS) return get32(b + 4) >= POINT_COUNT && e->tail_len - at >= 8 + 8 * POINT_COUNT ? b + 8 : NULL;
        const size_t step = (size_t)b[1] | (size_t)b[2] << 8 | (size_t)b[3] << 16;
        if (step == 0 || step >= e->tail_len - at) return NULL;
        at += step;
    }
    return NULL;
}

/* a needle from its places: the centre, then the tip at each mark, the last one repeated to fill; 0 when it is not on the screen */
static int dial_of(const uint8_t *points, int at, int most, double step, CockpitDial *out, double *turn, int *marks)
{
    const int cx = (int32_t)get32(points + 8 * at), cy = (int32_t)get32(points + 8 * at + 4);
    double radius = 0, zero = 0, last = 0;
    int n = 0;
    for (; n < most; n++) {
        const uint8_t *p = points + 8 * (at + 1 + n);
        if (n > 0 && memcmp(p, p - 8, 8) == 0) break;
        const double dx = (int32_t)get32(p) - cx, dy = (int32_t)get32(p + 4) - cy, a = atan2(dy, dx) * 180.0 / PI;
        if (n == 0)
            zero = a < 0 ? a + 360.0 : a, turn[0] = 0;
        else {
            double on = fmod(a - last + 720.0, 360.0);
            if (on > 330.0) on = 0;             /* a mark a pixel back of the one before */
            turn[n] = turn[n - 1] + on;
        }
        last = a;
        radius += hypot(dx, dy);
    }
    if (n < 2 || turn[n - 1] <= 0) return 0;
    const int r = (int)lround(radius / n), margin = r + COCKPIT_PATCH_MARGIN;
    if (r <= 0 || cx < margin || cx > SCREEN_W - margin || cy < margin || cy > SCREEN_H - margin) return 0;
    *out = (CockpitDial){ .x = cx, .y = cy, .radius = r, .zero = zero, .per_100 = turn[n - 1] / ((n - 1) * step), .sweep = turn[n - 1] };
    *marks = n;
    return 1;
}

static const char *read_postures(const Bank *bank, Nfs2Dash *d, char *why, size_t cap)
{
    for (int i = 0; i < NFS2_POSTURES; i++) {
        const ShpiDescEntry *e = entry_of(bank, POSTURES[i]);
        if (e == NULL || e->type != BITMAP) return snprintf(why, cap, "the dashboard's bank has no wheel '%s'", POSTURES[i]), why;
        if (i == 0) {
            d->wheel_x = e->misc[2], d->wheel_y = e->misc[3], d->wheel_w = e->width, d->wheel_h = e->height;
            if (d->wheel_w < 1 || d->wheel_h < 1 || d->wheel_w > SCREEN_W || d->wheel_h > SCREEN_H || d->wheel_x >= SCREEN_W || d->wheel_y >= SCREEN_H ||
                d->wheel_x + d->wheel_w <= 0 || d->wheel_y + d->wheel_h <= 0)
                return "the wheel is off the screen";
            d->postures = calloc((size_t)NFS2_POSTURES * d->wheel_w * d->wheel_h, 4);
            if (d->postures == NULL) return "out of memory";
        } else if (e->width != d->wheel_w || e->height != d->wheel_h || e->misc[2] != d->wheel_x || e->misc[3] != d->wheel_y)
            return "the wheel's pictures are not of one size and place";
        draw(bank, e, d->postures + 4 * (size_t)i * d->wheel_w * d->wheel_h, d->wheel_w, d->wheel_h, 0, 0);
    }
    return NULL;
}

static const char *read_bank(const uint8_t *b, size_t size, Bank *bank, Nfs2Dash *out, char *why, size_t cap)
{
    if (size < 16 || memcmp(b, "SHPI", 4) != 0) return "not a bank of pictures";
    if (get32(b + 4) > size) return "the dashboard's bank is cut short";
    ExchangeError err = { { 0 } };
    if (!shpi_describe(b, get32(b + 4), bank->entries, ENTRIES_MOST, &bank->count, &err)) return snprintf(why, cap, "%s", err.message), why;
    const ShpiDescEntry *pal = entry_of(bank, "!pal"), *dash = entry_of(bank, "dash"), *mirr = entry_of(bank, "mirr");
    if (pal == NULL || pal->tail_len < PALETTE_BYTES) return "the dashboard's bank has no palette";
    memcpy(bank->palette, pal->tail, PALETTE_BYTES);
    if (dash == NULL || dash->type != BITMAP || dash->width != SCREEN_W || dash->height != SCREEN_H) return "no 640 x 480 board in the dashboard's bank";

    const uint8_t *points = points_of(dash);
    if (points == NULL) return "the board has no needles (a digital dashboard)";
    if (!dial_of(points, TACH_AT, TACH_MARKS_MOST, 1.0, &out->tach, out->tach_turn, &out->tach_marks)) return "the rev counter's needle is off the screen";
    if (!dial_of(points, SPEEDO_AT, SPEEDO_MARKS_MOST, 0.3, &out->speedo, out->speedo_turn, &out->speedo_marks))
        return "the speedometer's needle is off the screen";

    out->board = calloc((size_t)SCREEN_W * SCREEN_H, 4);
    if (out->board == NULL) return "out of memory";
    draw(bank, dash, out->board, SCREEN_W, SCREEN_H, 0, 0);
    if (mirr != NULL && mirr->type == BITMAP) draw_mirror(bank, mirr, out);
    return read_postures(bank, out, why, cap);
}

int nfs2_dash_read(const uint8_t *bytes, size_t size, Nfs2Dash *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    uint8_t *plain = NULL;
    Bank *bank = calloc(1, sizeof *bank);
    char own[sizeof err->message] = "";
    const char *why = bank == NULL ? "out of memory" : NULL;
    if (why == NULL && qfs_is_compressed(bytes, size)) {
        size_t n = 0;
        if (qfs_decompressed_size(bytes, size, &n) != QFS_OK || n > BANK_MOST || (plain = malloc(n ? n : 1)) == NULL ||
            qfs_decompress(bytes, size, plain, n) != QFS_OK)
            why = "the dashboard's bank does not unpack";
        bytes = plain, size = n;
    }
    if (why == NULL) why = read_bank(bytes, size, bank, out, own, sizeof own);
    free(plain), free(bank);
    if (why == NULL) return 1;
    nfs2_dash_free(out);
    return exchange_fail(err, "%s", why), 0;
}

void nfs2_dash_paint(Nfs2Dash *d, const uint8_t rgb[3])
{
    uint8_t *const pictures[2] = { d->board, d->postures };
    const size_t pixels[2] = { (size_t)SCREEN_W * SCREEN_H, (size_t)NFS2_POSTURES * d->wheel_w * d->wheel_h };
    for (int p = 0; p < 2; p++)
        for (size_t i = 0; i < pixels[p]; i++) {
            uint8_t *at = pictures[p] + 4 * i;
            if (at[3] == 0 || at[0] >= 24 || at[2] >= 24 || at[1] < 32) continue;
            const int level = at[1];
            for (int c = 0; c < 3; c++) at[c] = (uint8_t)((rgb[c] * level + 127) / 255);
        }
}

/* the disc's picture of the wheel nearest to `degrees` */
static void turn_wheel(const void *ctx, uint8_t *rgba, int w, int h, int cx, int cy, int degrees)
{
    static const int DRAWN[6] = { 0, 6, 14, 22, 32, 45 };   /* the turns the game asks for (cockpit_make.c) */
    const Nfs2Dash *d = ctx;
    int far = 0;
    for (int i = 1; i < 6; i++)
        if (abs(abs(degrees) - DRAWN[i]) < abs(abs(degrees) - DRAWN[far])) far = i;
    const int posture = far == 0 || degrees < 0 ? far : 5 + far;
    const uint8_t *from = d->postures + 4 * (size_t)posture * d->wheel_w * d->wheel_h;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const int u = x - cx, v = y - cy;
            if (u < 0 || v < 0 || u >= d->wheel_w || v >= d->wheel_h) continue;
            memcpy(rgba + 4 * ((size_t)y * w + x), from + 4 * ((size_t)v * d->wheel_w + u), 4);
        }
}

int nfs2_cockpit(const Nfs2Dash *d, const uint8_t *donor, size_t donor_size, int kmh, CockpitFiles *out, ExchangeError *err)
{
    const int left = d->wheel_x > 0 ? d->wheel_x : 0, top = d->wheel_y > 0 ? d->wheel_y : 0;
    const int right = d->wheel_x + d->wheel_w < SCREEN_W ? d->wheel_x + d->wheel_w : SCREEN_W;
    const int bottom = d->wheel_y + d->wheel_h < SCREEN_H ? d->wheel_y + d->wheel_h : SCREEN_H;
    const CockpitMarks speedo = { d->speedo_turn, d->speedo_marks, 0.3 }, tach = { d->tach_turn, d->tach_marks, 1.0 };
    /* the callback's "centre" is the pictures' corner within the frame */
    const CockpitMake make = { .screen = d->board, .frame_x = left, .frame_y = top, .frame_w = right - left, .frame_h = bottom - top,
                               .centre_x = d->wheel_x - left, .centre_y = d->wheel_y - top, .turn = turn_wheel, .ctx = d,
                               .speedo = d->speedo, .tach = d->tach, .mirror = d->mirror[2] > d->mirror[0] ? d->mirror : NULL, .kmh = kmh,
                               .speedo_marks = &speedo, .tach_marks = &tach };
    return cockpit_make(&make, donor, donor_size, out, err);
}

uint8_t *nfs2_dash_template(const Nfs2Dash *d)
{
    uint8_t *out = calloc((size_t)NFS2_ART_W * NFS2_ART_H, 4);
    for (int y = 0; out != NULL && y < SCREEN_H; y++)
        memcpy(out + 4 * ((size_t)(y + NFS2_ART_Y) * NFS2_ART_W + NFS2_ART_X), d->board + 4 * (size_t)y * SCREEN_W, 4 * (size_t)SCREEN_W);
    return out;
}

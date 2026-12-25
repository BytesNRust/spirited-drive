/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/nfs3_dash.h"

#include "formats/fam_image.h"
#include "formats/qfs.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { SCREEN_W = COCKPIT_SCREEN_W, SCREEN_H = COCKPIT_SCREEN_H, PICTURE = 0x7d, POINTS = 0x7c, HEAD = 16, PAIRS = 12, WHEEL_MOST = 512,
       BANK_MOST = 16 << 20 };

#define PI 3.14159265358979323846

void nfs3_dash_free(Nfs3Dash *d)
{
    free(d->board), free(d->wheel), free(d->wide);
    d->board = d->wheel = d->wide = NULL;
}

static uint32_t get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int get16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }

typedef struct {
    size_t at;                           /* the entry's header; 0 without it */
    int w, h;
} Picture;

/* the 32-bit picture `name` of the bank, its pixels inside it */
static int find_picture(const uint8_t *b, size_t size, const char *name, Picture *out)
{
    const uint32_t count = get32(b + 8);
    for (uint32_t i = 0; i < count && HEAD + 8 * (size_t)(i + 1) <= size; i++) {
        const uint8_t *entry = b + HEAD + 8 * i;
        if (memcmp(entry, name, 4) != 0) continue;
        const size_t at = get32(entry + 4);
        if (at > size || size - at < HEAD || (b[at] & 0x7f) != (PICTURE & 0x7f)) return 0;
        *out = (Picture){ at, get16(b + at + 4), get16(b + at + 6) };
        return out->w > 0 && out->h > 0;
    }
    return 0;
}

/* BGRA to RGBA, or NULL when the pixels are cut short */
static uint8_t *pixels_of(const uint8_t *b, size_t size, const Picture *p)
{
    const size_t n = (size_t)p->w * (size_t)p->h;
    if ((size - p->at - HEAD) / 4 < n) return NULL;
    uint8_t *out = malloc(4 * n);
    for (size_t i = 0; out != NULL && i < n; i++) {
        const uint8_t *from = b + p->at + HEAD + 4 * i;
        out[4 * i] = from[2], out[4 * i + 1] = from[1], out[4 * i + 2] = from[0], out[4 * i + 3] = from[3];
    }
    return out;
}

/* clockwise from the right, on a screen */
static double angle_of(int dx, int dy)
{
    const double a = atan2(dy, dx) * 180.0 / PI;
    return a < 0 ? a + 360.0 : a;
}

/* a needle from its pairs: the centre; the least and most it shows; the tip at each. `units` turns the dial's into the game's 100. */
static int dial_of(const int32_t (*p)[2], const int32_t *centre, double units, CockpitDial *out)
{
    const int32_t *range = p[0], *least = p[1], *most = p[2];
    const int r = (int)lround(hypot(least[0] - centre[0], least[1] - centre[1]));
    const int margin = r + COCKPIT_PATCH_MARGIN;
    if (r <= 0 || range[1] <= range[0]) return 0;
    if (centre[0] < margin || centre[0] > SCREEN_W - margin || centre[1] < margin || centre[1] > SCREEN_H - margin) return 0;
    const double from = angle_of(least[0] - centre[0], least[1] - centre[1]);
    double arc = angle_of(most[0] - centre[0], most[1] - centre[1]) - from;
    if (arc <= 0) arc += 360.0;
    const double each = arc / (range[1] - range[0]);
    *out = (CockpitDial){ .x = centre[0], .y = centre[1], .radius = r, .zero = from - range[0] * each, .per_100 = each * units, .sweep = range[1] * each };
    return 1;
}

static const char *read_bank(const uint8_t *b, size_t size, Nfs3Dash *out)
{
    if (size < HEAD || memcmp(b, "SHPI", 4) != 0) return "not a bank of pictures";
    if (get32(b + 4) > size) return "the dashboard's bank is cut short";
    Picture board, wheel;
    if (!find_picture(b, size, "0000", &board) || !find_picture(b, size, "0001", &wheel)) return "no board and wheel in the dashboard's bank";
    if (board.w != SCREEN_W || board.h != SCREEN_H) return "the board is not 640 x 480";
    if (wheel.w > WHEEL_MOST || wheel.h > WHEEL_MOST) return "the wheel is too large";
    out->board = pixels_of(b, size, &board), out->wheel = pixels_of(b, size, &wheel);
    if (out->board == NULL || out->wheel == NULL) return "the dashboard's bank is cut short";
    out->wheel_w = wheel.w, out->wheel_h = wheel.h;
    const uint8_t *head = b + wheel.at;
    out->pivot_x = get16(head + 8), out->pivot_y = get16(head + 10), out->at_x = get16(head + 12), out->at_y = get16(head + 14);
    /* the centre may lie under the screen (the F355's, at 482), with the wheel's upper part in sight */
    if (out->at_x <= 0 || out->at_x >= SCREEN_W || out->at_y <= 0 || out->at_y - out->pivot_y >= SCREEN_H) return "the wheel is off the screen";

    const size_t at = board.at + (get32(b + board.at) >> 8);                /* the block after the board's pixels */
    if (at > size || size - at < 8 + 8 * PAIRS || b[at] != POINTS || get32(b + at + 4) < PAIRS) return "the board has no needles";
    int32_t p[PAIRS][2];
    for (int i = 0; i < PAIRS; i++) p[i][0] = (int32_t)get32(b + at + 8 + 8 * i), p[i][1] = (int32_t)get32(b + at + 12 + 8 * i);
    if (p[2][0] == 0 && p[7][0] == 0) return "the board has no needles (a digital dashboard)";
    out->kmh = p[3][1] != 0;
    const double per_100_kmh = out->kmh ? 100.0 : 100.0 / 1.609344;     /* of the painted unit */
    if (!dial_of((const int32_t (*)[2])(p + 4), p[2], per_100_kmh, &out->speedo)) return "the speedometer's needle is off the screen";
    if (!dial_of((const int32_t (*)[2])(p + 9), p[7], 1.0, &out->tach)) return "the rev counter's needle is off the screen";
    return NULL;
}

int nfs3_dash_read(const uint8_t *bytes, size_t size, Nfs3Dash *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    uint8_t *plain = NULL;
    const char *why = NULL;
    if (qfs_is_compressed(bytes, size)) {
        size_t n = 0;
        if (qfs_decompressed_size(bytes, size, &n) != QFS_OK || n > BANK_MOST || (plain = malloc(n ? n : 1)) == NULL ||
            qfs_decompress(bytes, size, plain, n) != QFS_OK)
            why = "the dashboard's bank does not unpack";
        bytes = plain, size = n;
    }
    if (why == NULL) why = read_bank(bytes, size, out);
    free(plain);
    if (why == NULL) return 1;
    nfs3_dash_free(out);
    return exchange_fail(err, "%s", why), 0;
}

/* the wheel turned about its centre, drawn on a clear picture: the four nearest pixels, weighed by how much of each is seen */
static void turn_wheel(const void *ctx, uint8_t *rgba, int w, int h, int cx, int cy, int degrees)
{
    const Nfs3Dash *d = ctx;
    const double c = cos(degrees * PI / 180.0), s = sin(degrees * PI / 180.0);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const double dx = x - cx, dy = y - cy;
            const double u = d->pivot_x + c * dx + s * dy, v = d->pivot_y - s * dx + c * dy;
            const int u0 = (int)floor(u), v0 = (int)floor(v);
            double sum[3] = { 0 }, seen = 0;
            for (int k = 0; k < 4; k++) {
                const int px = u0 + (k & 1), py = v0 + (k >> 1);
                if (px < 0 || py < 0 || px >= d->wheel_w || py >= d->wheel_h) continue;
                const uint8_t *from = d->wheel + 4 * ((size_t)py * (size_t)d->wheel_w + (size_t)px);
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
static int reach_of(const Nfs3Dash *d)
{
    double most = 1;
    for (int y = 0; y < d->wheel_h; y++)
        for (int x = 0; x < d->wheel_w; x++)
            if (d->wheel[4 * ((size_t)y * (size_t)d->wheel_w + (size_t)x) + 3] >= FAM_SEEN_ALPHA) most = fmax(most, hypot(x - d->pivot_x, y - d->pivot_y));
    return (int)ceil(most) + 1;
}

int nfs3_cockpit(const Nfs3Dash *d, const uint8_t *donor, size_t donor_size, int kmh, CockpitFiles *out, ExchangeError *err)
{
    const int reach = reach_of(d);
    const int left = d->at_x > reach ? d->at_x - reach : 0, top = d->at_y > reach ? d->at_y - reach : 0;
    const int right = d->at_x + reach < SCREEN_W ? d->at_x + reach : SCREEN_W, bottom = d->at_y + reach < SCREEN_H ? d->at_y + reach : SCREEN_H;
    const CockpitMake make = { .screen = d->board, .frame_x = left, .frame_y = top, .frame_w = right - left, .frame_h = bottom - top,
                               .centre_x = d->at_x - left, .centre_y = d->at_y - top, .turn = turn_wheel, .ctx = d,
                               .speedo = d->speedo, .tach = d->tach, .kmh = kmh, .mirror_frame = d->mirror_frame };
    return cockpit_make(&make, donor, donor_size, out, err);
}

uint8_t *nfs3_dash_template(const Nfs3Dash *d)
{
    uint8_t *out = calloc((size_t)NFS3_ART_W * NFS3_ART_H, 4);
    if (out != NULL && d->wide != NULL) return memcpy(out, d->wide, 4 * (size_t)NFS3_ART_W * NFS3_ART_H);
    for (int y = 0; out != NULL && y < SCREEN_H; y++)
        memcpy(out + 4 * ((size_t)(y + NFS3_ART_Y) * NFS3_ART_W + NFS3_ART_X), d->board + 4 * (size_t)y * SCREEN_W, 4 * (size_t)SCREEN_W);
    return out;
}

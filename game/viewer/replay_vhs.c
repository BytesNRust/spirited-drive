#include "game/viewer/replay_vhs.h"

#include <stddef.h>
#include <string.h>

enum { SPAN = 256, STEPS_A_SECOND = 30 };

typedef struct {
    int block;        /* pixels that share a colour, at 480 lines: the tape's soft chroma */
    int saturation;   /* of 256 */
    int lift;         /* what black becomes */
    int scan;         /* of 256, every other line */
    int jitter;       /* the tracking band's sideways shift, at 480 lines */
    int snow;         /* of 1024, a speck in the tracking band */
    int cutoff;       /* the low-pass's step, of 256 */
    int hiss;         /* the hiss's amplitude */
} Tape;

static const Tape tapes[] = {
    [VHS_LIGHT]  = { .block = 4, .saturation = 225, .lift = 8,  .scan = 222, .jitter = 4,  .snow = 6,  .cutoff = 120, .hiss = 160 },
    [VHS_STRONG] = { .block = 8, .saturation = 190, .lift = 18, .scan = 180, .jitter = 12, .snow = 24, .cutoff = 56,  .hiss = 420 },
};

/* a number for this place and step, the same every time */
static uint32_t hash(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9e3779b1u ^ b * 0x85ebca6bu;
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 13;
    return h;
}

/* 5 x 7, the letters the overlay needs */
static const struct { char c; uint8_t row[7]; } glyphs[] = {
    { 'P', { 0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10 } }, { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f } },
    { 'A', { 0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 } }, { 'Y', { 0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04 } },
    { '>', { 0x10, 0x18, 0x1c, 0x1e, 0x1c, 0x18, 0x10 } }, { ':', { 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00 } },
    { '0', { 0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e } }, { '1', { 0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e } },
    { '2', { 0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f } }, { '3', { 0x1f, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0e } },
    { '4', { 0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02 } }, { '5', { 0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e } },
    { '6', { 0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e } }, { '7', { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e } }, { '9', { 0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c } },
};

/* 1 when `text` at (tx, ty), `s` pixels a dot, covers (x, y) */
static int written(const char *text, int tx, int ty, int s, int x, int y)
{
    const int dx = x - tx, dy = y - ty;
    if (dx < 0 || dy < 0 || dy >= 7 * s || dx / (6 * s) >= (int)strlen(text) || dx % (6 * s) >= 5 * s) return 0;
    for (size_t i = 0; i < sizeof glyphs / sizeof *glyphs; i++)
        if (glyphs[i].c == text[dx / (6 * s)]) return (glyphs[i].row[dy / s] >> (4 - dx % (6 * s) / s)) & 1;
    return 0;
}

static int clamp(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static void letters(const VhsPicture *v, uint32_t *px, int x, int y, int n)
{
    const int s = v->height >= 320 ? v->height / 160 : 1, margin = v->height / 16;
    const int top = v->height / 7, bottom = top + 10 * s;
    if (!(y >= top && y < top + 8 * s) && !(y >= bottom && y < bottom + 8 * s)) return;
    const uint32_t t = v->step / STEPS_A_SECOND;
    const char time[] = { (char)('0' + t / 3600 % 10), ':', (char)('0' + t / 600 % 6), (char)('0' + t / 60 % 10), ':',
                          (char)('0' + t / 10 % 6), (char)('0' + t % 10), '\0' };
    const int shadow = (s + 1) / 2;
    const int end = margin + 7 * 6 * s + shadow;   /* "0:00:00", the longer line */
    for (int i = margin > x ? margin - x : 0; i < n && x + i < end; i++) {
        if (written("PLAY >", margin, top, s, x + i, y) || written(time, margin, bottom, s, x + i, y)) px[i] = 0xfff0f0f0u;
        else if (written("PLAY >", margin + shadow, top + shadow, s, x + i, y) || written(time, margin + shadow, bottom + shadow, s, x + i, y))
            px[i] = 0xff000000u;
    }
}

static void blend(const void *ctx, uint32_t *px, int x, int y, int n)
{
    const VhsPicture *v = ctx;
    const Tape *tape = &tapes[v->level];
    const PlatformOverlay *u = v->under;
    if (u != NULL && y >= u->y && y < u->y + u->h) {
        const int from = x > u->x ? x : u->x, to = x + n < u->x + u->w ? x + n : u->x + u->w;
        if (to > from) u->blend(u->ctx, px + (from - x), from, y, to - from);
    }
    if (y >= v->clear_from) return;
    const int s = v->height >= 480 ? v->height / 480 : 1;

    /* the tracking band: it rolls down the lower part of the picture, its lines pulled sideways and specked */
    const int band_h = v->height / 24, lower = v->clear_from / 3;
    const int band_y = v->clear_from - lower + (int)(v->step * (uint32_t)s % (uint32_t)lower);
    const int in_band = y >= band_y && y < band_y + band_h;
    const int shift = in_band ? (int)(hash((uint32_t)(y / s), v->step) % (uint32_t)(2 * tape->jitter * s + 1)) - tape->jitter * s : 0;
    uint32_t in[SPAN];
    memcpy(in, px, (size_t)n * sizeof *px);

    const int block = tape->block * s;   /* a whole part of SPAN: no block crosses two calls */
    const int gain = y / s & 1 ? tape->scan : 256;
    uint32_t grain = hash((uint32_t)x, hash((uint32_t)y, v->step));
    for (int b = 0; b < n; b += block) {
        const int count = n - b < block ? n - b : block;
        int luma[64], u_sum = 0, v_sum = 0;
        for (int i = 0; i < count; i++) {
            int at = b + i + shift;
            at = at < 0 ? 0 : at >= n ? n - 1 : at;
            const int r = (int)(in[at] >> 16) & 255, g = (int)(in[at] >> 8) & 255, bl = (int)in[at] & 255;
            luma[i] = (77 * r + 150 * g + 29 * bl) >> 8;
            u_sum += bl - luma[i], v_sum += r - luma[i];
        }
        const int whole = count == block, shift_by = __builtin_ctz((unsigned)block);
        const int cb = (whole ? u_sum >> shift_by : u_sum / count) * tape->saturation >> 8, cr = (whole ? v_sum >> shift_by : v_sum / count) * tape->saturation >> 8;
        for (int i = 0; i < count; i++) {
            int l = i > 0 ? (3 * luma[i] + luma[i - 1]) / 4 : luma[i];
            grain = grain * 1664525u + 1013904223u;
            l += (int)(grain >> 29) - 4;
            if (in_band && (int)(grain >> 16 & 1023) < tape->snow) l += 160;
            l = tape->lift + l * (256 - tape->lift) / 256;
            const int r = clamp(l + cr), bl = clamp(l + cb), g = clamp(l - ((131 * cr + 49 * cb) >> 8));
            px[b + i] = 0xff000000u | (uint32_t)(r * gain >> 8) << 16 | (uint32_t)(g * gain >> 8) << 8 | (uint32_t)(bl * gain >> 8);
        }
    }
    letters(v, px, x, y, n);
}

int vhs_replay_shown(int replay, int phase)
{
    return replay != 0 || phase == 2 || phase == 4;
}

int vhs_clear_from(int height, int hidden)
{
    if (hidden) return height;
    return height >= 400 ? height * 448 / 480 : height * 9 / 10;   /* the strip: row 448 of 480, 180 of 200 (dash_controls.c) */
}

const PlatformOverlay *vhs_picture(VhsPicture *v, int level, uint32_t step, int width, int height, int clear_from, const PlatformOverlay *under)
{
    if (level != VHS_LIGHT && level != VHS_STRONG) return under;
    v->level = level, v->step = step, v->width = width, v->height = height, v->clear_from = clear_from, v->under = under;
    v->overlay = (PlatformOverlay){ 0, 0, width, height, blend, v };
    return &v->overlay;
}

void vhs_sound(VhsSound *s, int level, int16_t *frames, uint32_t n)
{
    if (level != VHS_LIGHT && level != VHS_STRONG) return;
    const Tape *tape = &tapes[level];
    for (uint32_t i = 0; i < n; i++) {
        s->noise = s->noise * 1664525u + 1013904223u;
        const int hiss = (int)(s->noise >> 16) % (2 * tape->hiss + 1) - tape->hiss;
        for (int side = 0; side < 2; side++) {
            s->low[side] += (frames[2 * i + (uint32_t)side] * 256 - s->low[side]) / 256 * tape->cutoff;
            const int out = s->low[side] / 256 + hiss;
            frames[2 * i + (uint32_t)side] = (int16_t)(out < -32768 ? -32768 : out > 32767 ? 32767 : out);
        }
    }
}

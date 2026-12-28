#include "game/viewer/replay_vhs.h"

#include <stddef.h>
#include <string.h>

enum { SPAN = 256, STEPS_A_SECOND = 30 };

typedef struct {
    int luma;         /* the brightness filter's width, taps at 480 lines: about 240 lines of detail */
    int ring;         /* of 256, the edge boost */
    int colour;       /* the colour filter's reach each side, taps at 480 lines (run twice): about 40 lines */
    int saturation;   /* of 256 */
    int lift;         /* what black becomes */
    int grain;        /* the brightness noise's amplitude */
    int streak;       /* the colour noise's */
    int tint;         /* the slow drift towards red or cyan */
    int wobble;       /* each line's sideways shift, pixels at 480 lines x 256 */
    int tear;         /* the head switching's shift, pixels at 480 lines */
    int band;         /* the tracking band's shift, the same */
    int dropout;      /* one line in this many has one */
    int cutoff;       /* the sound's low-pass step, of 256 */
    int hiss;         /* the hiss's amplitude */
    int wow;          /* the pitch waver's depth, frames of delay */
} Tape;

static const Tape tapes[] = {
    [VHS_LIGHT]  = { .luma = 2, .ring = 160, .colour = 3, .saturation = 232, .lift = 6,  .grain = 3, .streak = 7,  .tint = 3, .wobble = 150,
                     .tear = 12, .band = 6,  .dropout = 6000, .cutoff = 120, .hiss = 160, .wow = 14 },
    [VHS_STRONG] = { .luma = 3, .ring = 208, .colour = 4, .saturation = 205, .lift = 12, .grain = 5, .streak = 13, .tint = 6, .wobble = 256,
                     .tear = 18, .band = 10, .dropout = 2000, .cutoff = 56,  .hiss = 420, .wow = 29 },
};

/* a number for this place and step, the same every time */
static uint32_t hash(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9e3779b1u ^ b * 0x85ebca6bu;
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 13;
    return h;
}

/* -a .. a */
static int spread(uint32_t h, int a) { return (int)(h % (uint32_t)(2 * a + 1)) - a; }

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


static int under_row(const PlatformOverlay *u, int y) { return u != NULL && u->blend != NULL && y >= u->y && y < u->y + u->h; }

/* the overlay underneath over row `y`, in the spans it expects */
static void under(const PlatformOverlay *u, uint32_t *px, int y, int width)
{
    if (!under_row(u, y)) return;
    const int to = u->x + u->w < width ? u->x + u->w : width;
    for (int x = u->x > 0 ? u->x : 0; x < to; x += SPAN) u->blend(u->ctx, px + x, x, y, to - x < SPAN ? to - x : SPAN);
}

/* each value the mean of the `w` around it (the ends held): one running sum, whole numbers */
static void box(const int16_t *in, int16_t *out, int n, int w)
{
    const int left = (w - 1) / 2, right = w / 2, rec = (65536 + w / 2) / w;
    int sum = in[0] * (left + 1);
    for (int i = 1; i <= right; i++) sum += in[i < n ? i : n - 1];
    for (int x = 0; x < n; x++) {
        out[x] = (int16_t)((sum * rec + 32768) >> 16);
        const int add = x + right + 1, drop = x - left;
        sum += in[add < n ? add : n - 1] - in[drop > 0 ? drop : 0];
    }
}

/* the colour noise: short streaks along the line, each its own tint */
static void streaks(const VhsPicture *v, int16_t *i, int16_t *q, int width, int line)
{
    const int length = v->height >= 40 ? 12 * v->height / 480 : 1, amplitude = tapes[v->level].streak;
    const uint32_t row = hash((uint32_t)line + 0x1000u, v->moved);
    for (int x = 0, k = 0, to = length - (int)(row % 12u) * length / 12; x < width; k++, to += length) {
        const uint32_t h = hash(row, (uint32_t)k);
        const int di = spread(h, amplitude), dq = spread(h >> 11, amplitude);
        for (const int end = to < width ? to : width; x < end; x++) i[x] = (int16_t)(i[x] + di), q[x] = (int16_t)(q[x] + dq);
    }
}

/* where line `line` (of 480) is read from, pixels x 256 to the right of where it lands: the tape's unsteady lines, the head switching's torn ones
 * at the foot, the tracking band's */
static int sideways(const VhsPicture *v, int y, int line, int s, int in_band)
{
    const Tape *tape = &tapes[v->level];
    const uint32_t group = (uint32_t)line / 12u, when = v->moved / 4u;
    const int from = spread(hash(group, when), tape->wobble), to = spread(hash(group + 1u, when), tape->wobble);
    int dx = (from + (to - from) * (line % 12) / 12) * s;
    const int foot = (v->clear_from - y) * 480 / v->height;   /* lines above the picture's foot */
    if (foot <= 7) dx += (tape->tear * s + (7 - foot) * s + spread(hash((uint32_t)line, v->moved), 4 * s)) * 256;
    if (in_band) dx += (tape->band + (int)(hash((uint32_t)line, v->moved + 1u) % (uint32_t)tape->band)) * s * 256;
    return dx;
}

/* a lost stretch of tape: a white head and a tail that dies away */
static void dropout(const VhsPicture *v, int16_t *luma, int width, int line)
{
    const uint32_t h = hash((uint32_t)line + 0x5000u, v->moved);
    if (h % (uint32_t)tapes[v->level].dropout != 0) return;
    const int from = (int)((h >> 8) % (uint32_t)width), length = (20 + (int)(h >> 26)) * v->height / 480;
    for (int k = 0; k < length && from + k < width; k++) {
        const int white = 255 - k * 200 / length;
        if (luma[from + k] < white) luma[from + k] = (int16_t)white;
    }
}

static void tape_row(const void *ctx, uint32_t *px, const uint32_t *above, int y, int width)
{
    const VhsPicture *v = ctx;
    const Tape *tape = &tapes[v->level];
    under(v->under, px, y, width);
    if (y >= v->clear_from || width > PLATFORM_OVERLAY_ROW) return;
    uint32_t chroma_from[PLATFORM_OVERLAY_ROW];
    memcpy(chroma_from, above, (size_t)width * sizeof *above);
    under(v->under, chroma_from, y > 0 ? y - 1 : 0, width);

    const int s = v->height >= 720 ? (v->height + 240) / 480 : 1;   /* the taps at this render scale */
    const int line = y * 480 / v->height;
    int16_t raw[PLATFORM_OVERLAY_ROW], luma[PLATFORM_OVERLAY_ROW], soft[PLATFORM_OVERLAY_ROW];
    int16_t i[PLATFORM_OVERLAY_ROW], q[PLATFORM_OVERLAY_ROW], half[PLATFORM_OVERLAY_ROW];

    /* brightness: low-passed, then its edges boosted so they ring */
    for (int x = 0; x < width; x++) {
        const uint32_t p = px[x];
        raw[x] = (int16_t)((77 * ((p >> 16) & 255) + 150 * ((p >> 8) & 255) + 29 * (p & 255)) >> 8);
    }
    box(raw, luma, width, tape->luma * s);
    box(luma, soft, width, 2 * tape->luma * s + 1);
    for (int x = 0; x < width; x++) luma[x] = (int16_t)(luma[x] + ((luma[x] - soft[x]) * tape->ring >> 8));

    /* colour, from the line above: far softer than the brightness */
    for (int x = 0; x < width; x++) {
        const uint32_t p = chroma_from[x];
        const int r = (int)((p >> 16) & 255), g = (int)((p >> 8) & 255), b = (int)(p & 255);
        raw[x] = (int16_t)((153 * r - 70 * g - 83 * b) >> 8);
        soft[x] = (int16_t)((54 * r - 134 * g + 80 * b) >> 8);
    }
    const int reach = 2 * tape->colour * s + 1;
    box(raw, half, width, reach), box(half, i, width, reach);
    box(soft, half, width, reach), box(half, q, width, reach);
    streaks(v, i, q, width, line);
    dropout(v, luma, width, line);

    const int in_band = v->band >= 0 && y >= v->band && y < v->band + v->height * 36 / 480;
    const int dx = sideways(v, y, line, s, in_band), later = 2 * s;
    const int t = (int)(v->moved & 511u), drift = (t < 256 ? t - 128 : 383 - t) * tape->tint / 128;
    uint32_t grain = hash((uint32_t)line, v->moved);
    int speck = 0, noise = 0;
    for (int x = 0; x < width; x++) {
        if (x % s == 0) grain = grain * 1664525u + 1013904223u, noise = spread(grain >> 16, tape->grain);
        if (in_band && x % (6 * s) == 0) speck = (hash(grain, (uint32_t)x) & 15u) == 0 ? 110 : 0;
        const int at = x * 256 - dx;
        int from = at >> 8, next;
        const int part = at & 255;
        from = from < 0 ? 0 : from >= width ? width - 1 : from;
        next = from + 1 < width ? from + 1 : from;
        int l = ((luma[from] * (256 - part) + luma[next] * part) >> 8) + noise + speck;
        l = tape->lift + l * (256 - tape->lift) / 256;
        const int c = from >= later ? from - later : 0;
        const int ci = (i[c] * tape->saturation >> 8) + drift, cq = q[c] * tape->saturation >> 8;
        const int r = clamp(l + ((245 * ci + 159 * cq) >> 8)), g = clamp(l - ((70 * ci + 166 * cq) >> 8)), b = clamp(l + ((436 * cq - 283 * ci) >> 8));
        px[x] = 0xff000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
    }
    letters(v, px, 0, y, width);
}

int vhs_replay_shown(int replay, int phase)
{
    return replay != 0 || phase == 2 || phase == 3 || phase == 4;
}

int vhs_searching(int phase)
{
    return phase == 3 || phase == 4;
}

int vhs_band(uint32_t step, int searching, int height)
{
    enum { CYCLE = 360, LASTS = 45 };   /* steps: one pass of a second and a half in every twelve */
    if (searching) return height * (180 + (int)(step * 5u % 220u)) / 480;
    const uint32_t start = hash(step / CYCLE, 0x7aceu) % (CYCLE - LASTS), at = step % CYCLE;
    if (at < start || at >= start + LASTS) return -1;
    return height * (200 + (int)(at - start) * 5) / 480;
}

int vhs_clear_from(int height, int hidden)
{
    if (hidden) return height;
    return height >= 400 ? height * 448 / 480 : height * 9 / 10;   /* the strip: row 448 of 480, 180 of 200 (dash_controls.c) */
}

const PlatformOverlay *vhs_picture(VhsPicture *v, int level, uint32_t step, int width, int height, int clear_from, int searching,
                                   const PlatformOverlay *under_it)
{
    if (level != VHS_LIGHT && level != VHS_STRONG) return under_it;
    v->held = searching && step == v->step_before ? v->held + 1 : 0;
    v->step_before = step, v->moved = step + v->held / 2;
    v->level = level, v->step = step, v->width = width, v->height = height, v->clear_from = clear_from, v->under = under_it;
    v->searching = searching, v->band = vhs_band(v->moved, searching, height);
    v->overlay = (PlatformOverlay){ .w = width, .h = height, .ctx = v, .row = tape_row };
    return &v->overlay;
}

/* a sine-like wave of `phase` (a turn = 2^32), -32768 .. 32768 */
static int wave(uint32_t phase)
{
    const int x = (int16_t)(phase >> 16);
    return (x * (32768 - (x < 0 ? -x : x))) >> 13;
}

void vhs_sound(VhsSound *s, int level, int16_t *frames, uint32_t n)
{
    enum {
        BASE = 48,              /* the delay's middle, frames */
        WOW = 116870,           /* 0.6 turns a second at the mixer's 22050 frames */
        FLUTTER = 1363480,      /* 7 */
    };
    if (level != VHS_LIGHT && level != VHS_STRONG) {
        s->playing = 0;
        return;
    }
    const Tape *tape = &tapes[level];
    if (!s->playing) memset(s->ring, 0, sizeof s->ring), s->playing = 1;
    for (uint32_t i = 0; i < n; i++) {
        s->noise = s->noise * 1664525u + 1013904223u;
        const int hiss = (int)(s->noise >> 16) % (2 * tape->hiss + 1) - tape->hiss;
        s->wow += WOW, s->flutter += FLUTTER;
        const int delay = BASE * 256 + tape->wow * wave(s->wow) / 128 + tape->wow * wave(s->flutter) / (24 * 128);   /* frames x 256 */
        const uint32_t whole = (uint32_t)(delay >> 8), part = (uint32_t)delay & 255;
        const uint32_t first = (s->at - whole) % VHS_DELAY, second = (s->at - whole - 1) % VHS_DELAY;
        for (int side = 0; side < 2; side++) {
            s->low[side] += (frames[2 * i + (uint32_t)side] * 256 - s->low[side]) / 256 * tape->cutoff;
            s->ring[s->at % VHS_DELAY][side] = (int16_t)(s->low[side] / 256);
            const int out = (s->ring[first][side] * (int)(256 - part) + s->ring[second][side] * (int)part) / 256 + hiss;
            frames[2 * i + (uint32_t)side] = (int16_t)(out < -32768 ? -32768 : out > 32767 ? 32767 : out);
        }
        s->at++;
    }
}

#include "game/viewer/replay_vhs.h"
#include "game/race/hud.h"
#include "game/race/race_replay_seek.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum { SPAN = 256, STEPS_A_SECOND = 60 };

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
    { 'R', { 0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11 } }, { 'E', { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f } },
    { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x1b, 0x11 } }, { 'F', { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10 } },
    { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e } }, { 'S', { 0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e } },
    { '<', { 0x01, 0x03, 0x07, 0x0f, 0x07, 0x03, 0x01 } }, { '|', { 0x1b, 0x1b, 0x1b, 0x1b, 0x1b, 0x1b, 0x1b } },
    { '>', { 0x10, 0x18, 0x1c, 0x1e, 0x1c, 0x18, 0x10 } }, { ':', { 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00 } },
    { '-', { 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00 } },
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

void vhs_counter(uint32_t step, char *out, size_t size)
{
    /* a part of a second counts as none after the green light and as a whole one before it, so 0:00:00 starts at the green */
    const int before = step < HUD_START_TICKS;
    const uint32_t t = before ? (HUD_START_TICKS - step + STEPS_A_SECOND - 1) / STEPS_A_SECOND : (step - HUD_START_TICKS) / STEPS_A_SECOND;
    snprintf(out, size, "%s%u:%u%u:%u%u", before ? "-" : "", t / 3600 % 10, t / 600 % 6, t / 60 % 10, t / 10 % 6, t % 10);
}

static void letters(const VhsPicture *v, uint32_t *px, int x, int y, int n)
{
    const int s = v->height >= 320 ? v->height / 160 : 1, margin = v->height / 16;
    const int top = v->height / 7, bottom = top + 10 * s;
    if (!(y >= top && y < top + 8 * s) && !(y >= bottom && y < bottom + 8 * s)) return;
    char time[16];
    vhs_counter(v->step, time, sizeof time);
    const int shadow = (s + 1) / 2;
    static const char *const LABELS[] = {
        [VHS_PLAYING] = "PLAY >", [VHS_CATCHING] = "PLAY >", [VHS_PAUSED] = "PAUSE |",   /* the '|' glyph is the pause mark, two bars */ [VHS_REWINDING] = "REW <<", [VHS_FORWARDING] = "FF >>",
    };
    const char *label = LABELS[v->deck];
    const int end = margin + 8 * 6 * s + shadow;   /* "-0:00:05", the longest line */
    for (int i = margin > x ? margin - x : 0; i < n && x + i < end; i++) {
        if (written(label, margin, top, s, x + i, y) || written(time, margin, bottom, s, x + i, y)) px[i] = 0xfff0f0f0u;
        else if (written(label, margin + shadow, top + shadow, s, x + i, y) || written(time, margin + shadow, bottom + shadow, s, x + i, y))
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
    int sum = in[0] * (left + 1), x = 0;
    for (int i = 1; i <= right; i++) sum += in[i < n ? i : n - 1];
#define STEP(add, drop) out[x] = (int16_t)((sum * rec + 32768) >> 16), sum += in[add] - in[drop]
    for (; x < n && x < left; x++) STEP(x + right + 1 < n ? x + right + 1 : n - 1, 0);
    for (; x < n - right - 1; x++) STEP(x + right + 1, x - left);
    for (; x < n; x++) STEP(n - 1, x - left > 0 ? x - left : 0);
#undef STEP
}

/* the colour noise: short streaks along the line, each its own tint */
static void streaks(const VhsPicture *v, int16_t *i, int16_t *q, int cells, int line)
{
    enum { LENGTH = 3 };   /* colour cells: 12 pixels at 480 lines */
    const int amplitude = tapes[v->level].streak;
    const uint32_t row = hash((uint32_t)line + 0x1000u, v->moved);
    for (int x = 0, k = 0, to = LENGTH - (int)(row % LENGTH); x < cells; k++, to += LENGTH) {
        const uint32_t h = hash(row, (uint32_t)k);
        const int di = spread(h, amplitude), dq = spread(h >> 11, amplitude);
        for (const int end = to < cells ? to : cells; x < end; x++) i[x] = (int16_t)(i[x] + di), q[x] = (int16_t)(q[x] + dq);
    }
}

/* The colour of line `from`, far softer than the brightness: worked out once every `cell` pixels and drawn out linearly between them, as what it
 * adds to red, green and blue. Pixel x takes the colour found `back` pixels to its left. */
static void colour(const VhsPicture *v, const uint32_t *from, int width, int line, int cell, int back, int16_t *red, int16_t *green, int16_t *blue)
{
    const Tape *tape = &tapes[v->level];
    const int cells = (width + cell - 1) / cell;
    int16_t i[PLATFORM_OVERLAY_ROW / 4], q[PLATFORM_OVERLAY_ROW / 4], soft_i[PLATFORM_OVERLAY_ROW / 4], soft_q[PLATFORM_OVERLAY_ROW / 4];
    for (int k = 0; k < cells; k++) {
        const int at = k * cell, n = width - at < cell ? width - at : cell;
        int r = 0, g = 0, b = 0;
        for (int x = at; x < at + n; x++) r += (int)((from[x] >> 16) & 255), g += (int)((from[x] >> 8) & 255), b += (int)(from[x] & 255);
        i[k] = (int16_t)((153 * r - 70 * g - 83 * b) / (256 * n));
        q[k] = (int16_t)((54 * r - 134 * g + 80 * b) / (256 * n));
    }
    box(i, soft_i, cells, tape->colour - 1), box(q, soft_q, cells, tape->colour - 1);
    streaks(v, soft_i, soft_q, cells, line);
    const int t = (int)(v->moved & 511u), drift = (t < 256 ? t - 128 : 383 - t) * tape->tint / 128;
    int16_t r[PLATFORM_OVERLAY_ROW / 4], g[PLATFORM_OVERLAY_ROW / 4], b[PLATFORM_OVERLAY_ROW / 4];
    for (int k = 0; k < cells; k++) {
        const int ci = (soft_i[k] * tape->saturation >> 8) + drift, cq = soft_q[k] * tape->saturation >> 8;
        r[k] = (int16_t)((245 * ci + 159 * cq) >> 8);
        g[k] = (int16_t)(-((70 * ci + 166 * cq) >> 8));
        b[k] = (int16_t)((436 * cq - 283 * ci) >> 8);
    }
    const int lean = tape->colour % 2 != 0 ? cell / 2 : 0;   /* an even box above takes its mean half a cell to the right */
    const int start = back + cell / 2 + lean, rec = (65536 + cell / 2) / cell;   /* the pixel the first cell's colour is at */
    int x = 0, k = 0, j = 0;
    for (; x < start && x < width; x++) red[x] = r[0], green[x] = g[0], blue[x] = b[0];
    if (start < 0) k = -start / cell, j = -start % cell;   /* a torn line's colour starts left of the picture */
    for (; x < width; k++, j = 0) {
        const int a = k < cells ? k : cells - 1, c = k + 1 < cells ? k + 1 : cells - 1;
        const int dr = (r[c] - r[a]) * rec, dg = (g[c] - g[a]) * rec, db = (b[c] - b[a]) * rec;
        for (; j < cell && x < width; j++, x++) {
            red[x] = (int16_t)(r[a] + ((dr * j) >> 16));
            green[x] = (int16_t)(g[a] + ((dg * j) >> 16));
            blue[x] = (int16_t)(b[a] + ((db * j) >> 16));
        }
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

/* `in` read `dx` pixels x 256 to the left of each place, the ends held; between two pixels in 64ths */
static void shifted(const int16_t *restrict in, int16_t *restrict out, int width, int dx)
{
    const int off = (-dx) >> 8, part = ((-dx) & 255) >> 2;
    const int lead = -off > 0 ? (-off < width ? -off : width) : 0, last = width - 1 - off, to = last < lead ? lead : last < width ? last : width;
    for (int x = 0; x < lead; x++) out[x] = in[0];
    for (int x = lead; x < to; x++) out[x] = (int16_t)((int16_t)(in[x + off] * (64 - part) + in[x + off + 1] * part) >> 6);
    for (int x = to; x < width; x++) out[x] = in[width - 1];
}

/* the grain's strip size at this render scale, and the taps */
static int taps(int height) { const int s = height >= 720 ? (height + 240) / 480 : 1; return s < VHS_NOISE_SCALE ? s : VHS_NOISE_SCALE; }

static void tape_row(const void *ctx, uint32_t *restrict px, const uint32_t *above, int y, int width)
{
    const VhsPicture *v = ctx;
    const Tape *tape = &tapes[v->level];
    under(v->under, px, y, width);
    if (y >= v->clear_from || width > PLATFORM_OVERLAY_ROW) return;
    uint32_t covered[PLATFORM_OVERLAY_ROW];
    if (under_row(v->under, y > 0 ? y - 1 : 0)) {
        memcpy(covered, above, (size_t)width * sizeof *above);
        under(v->under, covered, y > 0 ? y - 1 : 0, width);
        above = covered;
    }

    const int s = taps(v->height);   /* the taps at this render scale */
    const int line = y * 480 / v->height;
    int16_t raw[PLATFORM_OVERLAY_ROW], luma[PLATFORM_OVERLAY_ROW], soft[PLATFORM_OVERLAY_ROW];

    /* brightness: low-passed, then its edges boosted so they ring */
    for (int x = 0; x < width; x++) {
        const uint32_t p = px[x];
        raw[x] = (int16_t)((uint16_t)(77 * ((p >> 16) & 255) + 150 * ((p >> 8) & 255) + 29 * (p & 255)) >> 8);
    }
    box(raw, luma, width, tape->luma * s);
    box(luma, soft, width, 2 * tape->luma * s + 1);
    const int16_t ring = (int16_t)(tape->ring >> 2);
    for (int x = 0; x < width; x++) luma[x] = (int16_t)(luma[x] + ((int16_t)((luma[x] - soft[x]) * ring) >> 6));
    dropout(v, luma, width, line);

    /* colour, from the line above, later than the brightness */
    const int in_band = v->band >= 0 && y >= v->band && y < v->band + v->height * 36 / 480;
    const int dx = sideways(v, y, line, s, in_band);
    int16_t red[PLATFORM_OVERLAY_ROW], green[PLATFORM_OVERLAY_ROW], blue[PLATFORM_OVERLAY_ROW];
    colour(v, above, width, line, 4 * s, 2 * s + (dx >> 8), red, green, blue);

    shifted(luma, soft, width, dx);
    const int16_t *noise = v->noise + hash((uint32_t)line, v->moved) % VHS_NOISE_SHIFTS * (uint32_t)s;
    for (int x = 0; x < width; x++) soft[x] = (int16_t)(soft[x] + noise[x]);
    if (in_band)
        for (int x = 0; x < width; x += 6 * s)
            if ((hash(hash((uint32_t)line, v->moved + 2u), (uint32_t)x) & 15u) == 0)
                for (int k = x; k < x + 6 * s && k < width; k++) soft[k] = (int16_t)(soft[k] + 110);

    const int16_t lift = (int16_t)tape->lift;
    for (int x = 0; x < width; x++) {
        const int16_t l = (int16_t)(soft[x] + lift - ((int16_t)(soft[x] * lift) >> 8));
        const int16_t r = (int16_t)(l + red[x]), g = (int16_t)(l + green[x]), b = (int16_t)(l + blue[x]);
        const int16_t rl = r < 0 ? 0 : r, gl = g < 0 ? 0 : g, bl = b < 0 ? 0 : b;
        const int16_t rc = rl > 255 ? 255 : rl, gc = gl > 255 ? 255 : gl, bc = bl > 255 ? 255 : bl;
        px[x] = 0xff000000u | (uint32_t)rc << 16 | (uint32_t)gc << 8 | (uint32_t)bc;
    }
    if (!v->no_letters) letters(v, px, 0, y, width);
}

int vhs_replay_shown(int replay, int phase)
{
    return replay != 0 || phase == 2 || phase == 3 || phase == 4;
}

int vhs_deck(int phase, int button, int held)
{
    if (phase == 2 && held) return VHS_PAUSED;   /* the pause button */
    if (phase == 3) return VHS_CATCHING;
    if (phase != 4) return VHS_PLAYING;
    if (button == REPLAY_TO_START || button == REPLAY_BACK) return VHS_REWINDING;
    return button == REPLAY_TO_END || button == REPLAY_FORWARD ? VHS_FORWARDING : VHS_PAUSED;
}

int vhs_display(VhsDisplay *d, int fades, int level, uint32_t step, int deck)
{
    if (level == VHS_OFF) return d->watching = 0;
    if (!d->watching || (deck != VHS_PLAYING && deck != VHS_CATCHING) || step < d->step) d->since = step;
    d->watching = 1, d->step = step;
    return !fades || step - d->since < 5u * STEPS_A_SECOND;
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

const PlatformOverlay *vhs_picture(VhsPicture *v, int level, uint32_t step, int width, int height, int clear_from, int deck,
                                   const PlatformOverlay *under_it)
{
    if (level != VHS_LIGHT && level != VHS_STRONG) return under_it;
    const int searching = deck != VHS_PLAYING;
    v->held = searching && step == v->step_before ? v->held + 1 : 0;
    v->step_before = step, v->moved = step + v->held / 2;
    v->level = level, v->step = step, v->width = width, v->height = height, v->clear_from = clear_from, v->under = under_it;
    v->deck = deck, v->searching = searching, v->band = vhs_band(v->moved, searching, height);
    const int s = taps(height), length = (width < PLATFORM_OVERLAY_ROW ? width : PLATFORM_OVERLAY_ROW) + VHS_NOISE_SHIFTS * s;
    for (int i = 0, k = 0; i < length; k++) {
        const int16_t grain = (int16_t)spread(hash((uint32_t)k, v->moved), tapes[level].grain);
        for (int j = 0; j < s && i < length; j++) v->noise[i++] = grain;
    }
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

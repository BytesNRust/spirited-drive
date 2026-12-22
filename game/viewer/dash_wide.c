#include "game/viewer/dash_wide.h"

#include "formats/car_paint.h"

#include "game/sys/palette.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ART_BYTES = DASH_WIDE_W * DASH_WIDE_H * 4, SEE_NOTHING = 6, SEE_ALL = 250 };

int dash_wide_take(DashWide *d, const uint8_t *rgba)
{
    dash_wide_free(d);
    d->rgba = malloc(ART_BYTES);
    d->index = malloc(DASH_WIDE_W * DASH_WIDE_H);
    if (d->rgba == NULL || d->index == NULL) {
        dash_wide_free(d);
        return 0;
    }
    memcpy(d->rgba, rgba, ART_BYTES);
    return 1;
}

enum {
    HOLE_W = 640,
    JOIN_ROOF = 32,       /* the rows over the CD's picture, under the HUD's bars */
    JOIN_SIDE = 12,       /* the soft band at each side, in columns */
    JOIN_TOP = 2          /* and under the roof rows */
};

static int hole_blank(const uint8_t *rgba)
{
    for (int y = DASH_WIDE_Y; y < DASH_WIDE_H; y++)
        for (int x = DASH_WIDE_X; x < DASH_WIDE_X + HOLE_W; x++)
            if (rgba[4 * ((size_t)y * DASH_WIDE_W + x) + 3] != 0) return 0;
    return 1;
}

/* the pixel (x, y) from (from_x, from_y), at `fade` of 255 of its alpha */
static void join_pixel(uint8_t *rgba, int x, int y, int from_x, int from_y, int fade)
{
    uint8_t *const to = rgba + 4 * ((size_t)y * DASH_WIDE_W + x);
    memcpy(to, rgba + 4 * ((size_t)from_y * DASH_WIDE_W + from_x), 4);
    to[3] = (uint8_t)(to[3] * fade / 255);
}

enum { TONE_STRIP = 8, TONE_ROWS = 8, TONE_REACH = 192, TONE_FEWEST = 24, HOLE_H = 480 };

static int painted(const uint8_t *body, int x, int y) { return body[4 * ((size_t)y * DASH_WIDE_W + (size_t)x) + 3] >= 128; }

/* whether the pixel `p` is of the colour `like`: its hue, and between half and twice as light */
static int alike(const uint8_t *p, const double like[3])
{
    const double dot = p[0] * like[0] + p[1] * like[1] + p[2] * like[2], mine = (double)p[0] * p[0] + (double)p[1] * p[1] + (double)p[2] * p[2];
    const double theirs = like[0] * like[0] + like[1] * like[1] + like[2] * like[2], light = p[0] + p[1] + p[2], other = like[0] + like[1] + like[2];
    return dot * dot >= 0.97 * 0.97 * mine * theirs && light * 2 > other && light < other * 2;
}

/* the colour sums and how many of the rows around `y`: `strip` columns from `x0` of a picture `width` wide, its pixels of `alpha` or more. With `body`, only
 * the pixels whose place in the art (columns from `art_x0`, rows `art_dy` down) is painted body; with `like`, only those of its colour */
static int tone_sum(const uint8_t *rgba, int width, int height, int x0, int y, int alpha, const uint8_t *body, int art_x0, int art_dy, const double *like, double sum[3])
{
    int n = 0;
    sum[0] = sum[1] = sum[2] = 0;
    for (int yy = y - TONE_ROWS; yy <= y + TONE_ROWS; yy++) {
        if (yy < 0 || yy >= height) continue;
        for (int x = x0; x < x0 + TONE_STRIP; x++) {
            const uint8_t *const p = rgba + 4 * ((size_t)yy * (size_t)width + (size_t)x);
            if (p[3] < alpha || (body != NULL && !painted(body, art_x0 + x - x0, yy + art_dy)) || (like != NULL && !alike(p, like))) continue;
            for (int c = 0; c < 3; c++) sum[c] += p[c];
            n++;
        }
    }
    return n;
}

/* one side's gain per row: the CD's colour just inside the hole over the art's just outside it (with `body`, of the painted body alone), smoothed down the
 * rows. A row with too little of either takes its neighbours' */
static void tone_gain(const uint8_t *rgba, const uint8_t *cd, const uint8_t *body, int right, float smooth[DASH_WIDE_H][3])
{
    static float gain[DASH_WIDE_H][3];
    unsigned char known[DASH_WIDE_H] = { 0 };
    const int strip = right ? DASH_WIDE_X + HOLE_W : DASH_WIDE_X - TONE_STRIP;
    for (int y = DASH_WIDE_Y + JOIN_ROOF; y < DASH_WIDE_H; y++) {
        double in[3], out[3];
        const int outside = tone_sum(rgba, DASH_WIDE_W, DASH_WIDE_H, strip, y, 250, body, strip, 0, NULL, out);
        if (outside < TONE_FEWEST) continue;
        const double mean[3] = { out[0] / outside, out[1] / outside, out[2] / outside };   /* the body's: the CD's trim beside it is not measured */
        const int inside = tone_sum(cd, HOLE_W, HOLE_H, right ? HOLE_W - TONE_STRIP : 0, y - DASH_WIDE_Y, 128, body, strip, DASH_WIDE_Y, body != NULL ? mean : NULL, in);
        if (inside < TONE_FEWEST) continue;
        known[y] = 1;
        for (int c = 0; c < 3; c++) {
            const double g = (in[c] / inside + 8) / (out[c] / outside + 8);
            gain[y][c] = (float)(g < 0.6 ? 0.6 : g > 1.7 ? 1.7 : g);
        }
    }
    for (int y = 0; y < DASH_WIDE_H; y++) {
        float sum[3] = { 0, 0, 0 };
        int n = 0;
        for (int reach = 16; n == 0 && reach <= DASH_WIDE_H; reach *= 2)
            for (int yy = y - reach; yy <= y + reach; yy++) {
                if (yy < 0 || yy >= DASH_WIDE_H || !known[yy]) continue;
                for (int c = 0; c < 3; c++) sum[c] += gain[yy][c];
                n++;
            }
        for (int c = 0; c < 3; c++) smooth[y][c] = n > 0 ? sum[c] / (float)n : 1.0f;
    }
}

/* one side's art towards the CD's tone, fading to 1 over TONE_REACH columns. The painted body (`body`, or NULL) takes the body's own gain: what lies
 * beside it on the same rows is another colour */
static void tone_side(uint8_t *rgba, const uint8_t *cd, const uint8_t *body, int right)
{
    static float smooth[2][DASH_WIDE_H][3];
    tone_gain(rgba, cd, NULL, right, smooth[0]);
    if (body != NULL) tone_gain(rgba, cd, body, right, smooth[1]);
    const int edge = right ? DASH_WIDE_X + HOLE_W : DASH_WIDE_X - 1, step = right ? 1 : -1;
    for (int y = 0; y < DASH_WIDE_H; y++)
        for (int d = 0; d < TONE_REACH; d++) {
            const int x = edge + step * d;
            if (x < 0 || x >= DASH_WIDE_W) break;
            uint8_t *const p = rgba + 4 * ((size_t)y * DASH_WIDE_W + (size_t)x);
            if (p[3] == 0) continue;
            const float *const gain = smooth[body != NULL && painted(body, x, y)][y];
            const float w = 1.0f - (float)d / TONE_REACH;
            for (int c = 0; c < 3; c++) {
                const float v = ((float)p[c] + 8) * (1.0f + (gain[c] - 1.0f) * w) - 8 + 0.5f;   /* the 8 of the gain's ratio */
                p[c] = (uint8_t)(v > 255.0f ? 255 : v < 0.0f ? 0 : v);
            }
        }
}

/* how light a body pixel is for the paint: its own, or the mask's grey (a part the art has too dark for its paint: the CD's takes it at full) */
static int lightness(const uint8_t *p, const uint8_t *mask) { return mask[0] < 255 ? mask[0] : (p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8; }

void dash_wide_paint(uint8_t *rgba, const uint8_t *mask, const uint8_t rgb[3])
{
    enum { LEVELS = CAR_PAINT_ENTRIES };
    static uint8_t colour[LEVELS][3];
    uint32_t weight[LEVELS] = { 0 };
    double sum[LEVELS][3];
    memset(sum, 0, sizeof sum);
    /* the body's colours for the plan: one per level of lightness */
    for (size_t i = 0; i < (size_t)DASH_WIDE_W * DASH_WIDE_H; i++) {
        const uint8_t *const p = rgba + 4 * i;
        if (p[3] == 0 || mask[4 * i + 3] < 128) continue;
        const int level = lightness(p, mask + 4 * i);
        for (int c = 0; c < 3; c++) sum[level][c] += mask[4 * i] < 255 ? level : p[c];
        weight[level]++;
    }
    int n = 0;
    for (int level = 0; level < LEVELS; level++) {
        if (weight[level] == 0) continue;
        for (int c = 0; c < 3; c++) colour[n][c] = (uint8_t)(sum[level][c] / weight[level] + 0.5);
        weight[n++] = weight[level];
    }
    if (n == 0) return;
    CarPaintPlan plan;
    car_paint_plan(&plan, (const uint8_t (*)[3])colour, weight, n, rgb);
    for (size_t i = 0; i < (size_t)DASH_WIDE_W * DASH_WIDE_H; i++) {
        uint8_t *const p = rgba + 4 * i;
        if (p[3] == 0 || mask[4 * i + 3] < 128) continue;
        const uint8_t level = (uint8_t)lightness(p, mask + 4 * i), flat = mask[4 * i] < 255;
        const uint8_t in[3] = { flat ? level : p[0], flat ? level : p[1], flat ? level : p[2] };
        car_paint_shade(&plan, in, p);
    }
}

void dash_wide_join(uint8_t *rgba, const uint8_t *cd, const uint8_t *body)
{
    enum { RIGHT = DASH_WIDE_X + HOLE_W, PICTURE = DASH_WIDE_Y + JOIN_ROOF };
    if (!hole_blank(rgba)) return;
    if (cd != NULL) tone_side(rgba, cd, body, 0), tone_side(rgba, cd, body, 1);
    for (int y = DASH_WIDE_Y; y < PICTURE; y++)
        for (int x = DASH_WIDE_X; x < RIGHT; x++) join_pixel(rgba, x, y, x, 2 * DASH_WIDE_Y - 1 - y, 255);
    for (int y = PICTURE; y < DASH_WIDE_H; y++) {
        const int top = y - PICTURE < JOIN_TOP ? 255 - 255 * (y - PICTURE) / JOIN_TOP : 0;
        for (int x = DASH_WIDE_X; x < RIGHT; x++) {
            const int left = x - DASH_WIDE_X, right = RIGHT - 1 - x, d = left < right ? left : right;
            const int side = d < JOIN_SIDE ? 255 - 255 * d / JOIN_SIDE : 0;
            if (side > top) join_pixel(rgba, x, y, left < right ? 2 * DASH_WIDE_X - 1 - x : 2 * RIGHT - 1 - x, y, side);
            else if (top > 0) join_pixel(rgba, x, y, x, 2 * PICTURE - 1 - y, top);
        }
    }
}

void dash_wide_free(DashWide *d)
{
    free(d->rgba);
    free(d->index);
    d->rgba = d->index = NULL;
    d->made = 0;
}

static int cube_at(int r, int g, int b) { return ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3); }

void dash_wide_colours(DashWide *d, const uint8_t palette[768], const uint8_t usable[256])
{
    if (d->rgba == NULL || (d->made && memcmp(d->palette, palette, sizeof d->palette) == 0)) return;
    memcpy(d->palette, palette, sizeof d->palette);
    for (int i = 0; i < 32 * 32 * 32; i++) {
        const int r = i >> 10, g = (i >> 5) & 31, b = i & 31;
        d->cube[i] = (uint8_t)palette_nearest(palette, usable, (r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2));
    }
    for (int i = 0; i < DASH_WIDE_W * DASH_WIDE_H; i++) {
        const uint8_t *p = d->rgba + (size_t)i * 4;
        d->index[i] = d->cube[cube_at(p[0], p[1], p[2])];
    }
    d->made = 1;
}

/* the art's pixel under the frame's (x, y); -1 outside the art */
static int under(int x, int y, int width, int drop)
{
    const int ax = x + (DASH_WIDE_W - width) / 2, ay = y + DASH_WIDE_Y - drop;
    return ax >= 0 && ax < DASH_WIDE_W && ay >= 0 && ay < DASH_WIDE_H ? ay * DASH_WIDE_W + ax : -1;
}

/* the art's pixel `at` over *px; `clear` (the frame shows the 3D there) is not blended: covered from half the alpha up */
static void over(const DashWide *d, uint8_t *px, int at, int clear)
{
    const uint8_t *q = d->rgba + (size_t)at * 4;
    const int a = q[3];
    if (a < SEE_NOTHING) return;
    if (a >= SEE_ALL || clear) {
        if (a >= 128) *px = d->index[at];
        return;
    }
    const uint8_t *p = d->palette + 3 * *px;
    *px = d->cube[cube_at((q[0] * a + p[0] * (255 - a)) / 255, (q[1] * a + p[1] * (255 - a)) / 255, (q[2] * a + p[2] * (255 - a)) / 255)];
}

void dash_wide_rows(const DashWide *d, uint8_t *canvas, int width, int drop, uint8_t key, int top, int bottom)
{
    if (!d->made) return;
    for (int y = top; y < bottom; y++) {
        uint8_t *const row = canvas + (size_t)y * (size_t)width;
        for (int x = 0; x < width; x++) {
            const int at = under(x, y, width, drop);
            if (at >= 0) over(d, row + x, at, row[x] == key);
        }
    }
}

void dash_wide_grab(const DashWide *d, uint8_t *out, int x, int y, int w, int h, int width, int drop)
{
    if (!d->made) return;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            const int at = under(x + i, y + j, width, drop);
            if (at >= 0) over(d, out + j * w + i, at, 0);
        }
}

void dash_wide_class_rows(const DashWide *d, uint8_t *classes, int width, int drop, uint8_t cls, int top, int bottom)
{
    if (d->rgba == NULL) return;
    for (int y = top; y < bottom; y++)
        for (int x = 0; x < width; x++) {
            const int at = under(x, y, width, drop);
            if (at >= 0 && d->rgba[(size_t)at * 4 + 3] >= 128) classes[(size_t)y * (size_t)width + x] = cls;
        }
}

int dash_wide_mirror_read(const char *text, size_t size, int *x, int *top, int *w)
{
    for (size_t i = 0; i < size; i++) {
        if (i != 0 && text[i - 1] != '\n') continue;
        char line[64];
        const size_t n = size - i < sizeof line - 1 ? size - i : sizeof line - 1;
        memcpy(line, text + i, n);
        line[n] = '\0';
        line[strcspn(line, "\r\n")] = '\0';
        int a = 0, b = 0, c = 0;
        if (sscanf(line, "mirror=%d %d %d", &a, &b, &c) >= 2) {
            *x = a, *top = b, *w = c > 0 && c <= DASH_WIDE_W ? c : 0;
            return 1;
        }
    }
    return 0;
}

static int kept(int v, int most) { return v > most ? (most > 0 ? most : 0) : v < 0 ? 0 : v; }

void dash_wide_mirror_at(int x, int top, int width, int drop, int mirror_w, int *out_x, int *out_y)
{
    *out_x = kept(x - (DASH_WIDE_W - width) / 2 - mirror_w / 2, width - mirror_w);
    *out_y = kept(top - DASH_WIDE_Y + drop, DASH_WIDE_H);
}

int dash_wide_hide_read(const char *text, size_t size, DashWidePoly *box, int room)
{
    int count = 0;
    for (size_t at = 0; at < size && count < room; at++) {
        if ((at > 0 && text[at - 1] != '\n') || size - at < 5 || memcmp(text + at, "hide=", 5) != 0) continue;
        char line[192];
        const size_t left = size - at - 5;
        snprintf(line, sizeof line, "%.*s", (int)(left < sizeof line - 1 ? left : sizeof line - 1), text + at + 5);
        line[strcspn(line, "\r\n")] = '\0';
        int n = 0;
        const long at_most[2] = { DASH_WIDE_W, DASH_WIDE_H };
        long value[2 * DASH_WIDE_CORNERS + 1];
        for (char *p = line, *end; n <= 2 * DASH_WIDE_CORNERS; p = end, n++) {
            value[n] = strtol(p, &end, 10);
            if (end == p) break;
        }
        if (n < 6 || n > 2 * DASH_WIDE_CORNERS || n % 2 != 0) continue;
        box[count].count = n / 2;
        for (int k = 0; k < n; k++) {   /* a number far outside would be walked pixel by pixel */
            const long v = value[k] < 0 ? 0 : value[k] > at_most[k % 2] ? at_most[k % 2] : value[k];
            *(k % 2 == 0 ? &box[count].x[k / 2] : &box[count].y[k / 2]) = (int)v;
        }
        count++;
    }
    return count;
}

int dash_wide_inside(const DashWidePoly *shape, int x, int y)
{
    const double cx = x + 0.5, cy = y + 0.5;
    int hit = 0;
    for (int k = 0; k < shape->count; k++) {
        const int b = (k + 1) % shape->count;
        const double ay = shape->y[k], by = shape->y[b];
        if ((ay > cy) != (by > cy) && cx < shape->x[k] + (cy - ay) * (shape->x[b] - shape->x[k]) / (by - ay)) hit = !hit;
    }
    return hit;
}

int dash_wide_pivot_read(const char *text, size_t size, int *x, int *y)
{
    for (size_t at = 0; at < size; at++) {
        if ((at > 0 && text[at - 1] != '\n') || size - at < 6 || memcmp(text + at, "wiper=", 6) != 0) continue;
        char line[64];
        snprintf(line, sizeof line, "%.*s", (int)(size - at - 6 < sizeof line - 1 ? size - at - 6 : sizeof line - 1), text + at + 6);
        return sscanf(line, "%d %d", x, y) == 2;
    }
    return 0;
}

int dash_wide_blade_measure(const uint8_t *rgba, int x, int y, DashBladeShape *out)
{
    double sum_x = 0, sum_y = 0, far = 0;
    long count = 0;
    for (int j = 0; j < DASH_WIDE_H; j++)
        for (int i = 0; i < DASH_WIDE_W; i++) {
            if (rgba[((size_t)j * DASH_WIDE_W + i) * 4 + 3] < 128) continue;
            const double dx = i - x, dy = y - j;
            sum_x += dx, sum_y += dy, count++;
            if (dx * dx + dy * dy > far) far = dx * dx + dy * dy;
        }
    if (count == 0) return 0;
    out->angle = out->plane = (float)atan2(sum_y, sum_x);
    out->len = (float)sqrt(far);
    return 1;
}

/* the screen's angle and the reach at `plane` on the glass: between the nearest picture under it and the nearest over it; past
 * the ends, the end's */
static DashBladeShape shape_at(const DashBladeShape *s, int n, float plane)
{
    int lo = -1, hi = -1;
    for (int k = 0; k < n; k++) {
        if (s[k].plane <= plane && (lo < 0 || s[k].plane > s[lo].plane)) lo = k;
        if (s[k].plane >= plane && (hi < 0 || s[k].plane < s[hi].plane)) hi = k;
    }
    if (lo < 0) return s[hi];
    if (hi < 0 || s[hi].plane <= s[lo].plane) return s[lo];
    const float t = (plane - s[lo].plane) / (s[hi].plane - s[lo].plane);
    return (DashBladeShape){ s[lo].angle + t * (s[hi].angle - s[lo].angle), s[lo].len + t * (s[hi].len - s[lo].len), plane };
}

int dash_wide_blade_pick(const DashBladeShape *shapes, int n, float fraction, float *turn, float *scale)
{
    *turn = 0.0f, *scale = 1.0f;
    if (n < 2 || fraction <= 0.0f) return 0;
    float top = shapes[1].plane;
    for (int k = 2; k < n; k++)
        if (shapes[k].plane > top) top = shapes[k].plane;
    const float plane = shapes[0].plane + (fraction < 1.0f ? fraction : 1.0f) * (top - shapes[0].plane);
    int best = 1;
    for (int k = 2; k < n; k++)
        if (fabsf(shapes[k].plane - plane) < fabsf(shapes[best].plane - plane)) best = k;
    const DashBladeShape there = shape_at(shapes, n, plane);
    *turn = there.angle - shapes[best].angle;
    if (shapes[best].len > 0.0f) *scale = there.len / shapes[best].len;
    return best;
}

void dash_wide_blade_rows(const DashWide *d, uint8_t *canvas, int width, int drop, const DashBladePose *pose, int only, int value,
                          int top, int bottom)
{
    if (!d->made || pose->scale <= 0.0f) return;
    const float c = cosf(pose->turn) / pose->scale, s = sinf(pose->turn) / pose->scale;
    for (int y = top; y < bottom; y++) {
        uint8_t *const row = canvas + (size_t)y * (size_t)width;
        const float up = pose->y - (float)(y + DASH_WIDE_Y - drop);
        for (int x = 0; x < width; x++) {
            if (only >= 0 && row[x] != only) continue;
            const float right = (float)(x + (DASH_WIDE_W - width) / 2) - pose->x;
            /* back by the turn: where this pixel is in the picture */
            const int sx = (int)lrintf(pose->x + c * right + s * up);
            const int sy = (int)lrintf(pose->y - (c * up - s * right));
            if (sx < 0 || sx >= DASH_WIDE_W || sy < 0 || sy >= DASH_WIDE_H) continue;
            const int at = sy * DASH_WIDE_W + sx;
            if (d->rgba[(size_t)at * 4 + 3] >= 128) row[x] = value >= 0 ? (uint8_t)value : d->index[at];
        }
    }
}

int dash_wide_angles_read(const char *text, size_t size, float *radians, int most)
{
    for (size_t at = 0; at < size; at++) {
        if ((at > 0 && text[at - 1] != '\n') || size - at < 13 || memcmp(text + at, "wiper_angles=", 13) != 0) continue;
        char line[128];
        snprintf(line, sizeof line, "%.*s", (int)(size - at - 13 < sizeof line - 1 ? size - at - 13 : sizeof line - 1), text + at + 13);
        line[strcspn(line, "\r\n")] = '\0';
        int n = 0, used = 0;
        float degrees = 0.0f;
        for (const char *p = line; n < most && sscanf(p, "%f%n", &degrees, &used) == 1; p += used) radians[n++] = degrees * (3.14159265f / 180.0f);
        return n;
    }
    return 0;
}

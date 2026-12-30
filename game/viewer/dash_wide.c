#include "game/viewer/dash_wide.h"
#include "game/viewer/layer_compose.h"

#include "game/race/dash_mask.h"
#include "game/viewer/screen_layout.h"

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

/* how light a body pixel is for the paint: its own, or the mask's grey (a part the art has too dark for its paint: the CD's takes it at full) */
static int lightness(const uint8_t *p, const uint8_t *mask) { return mask[0] < 255 ? mask[0] : (p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8; }

void dash_wide_over(uint8_t *rgba, const uint8_t *over)
{
    for (size_t i = 0; i < (size_t)DASH_WIDE_W * DASH_WIDE_H; i++) {
        uint8_t *const d = rgba + 4 * i;
        const uint8_t *const o = over + 4 * i;
        const unsigned a = o[3], under = d[3] * (255 - a) / 255, out = a + under;
        if (a == 0) continue;
        for (int c = 0; c < 3; c++) d[c] = (uint8_t)((o[c] * a + d[c] * under + out / 2) / out);
        d[3] = (uint8_t)out;
    }
}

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


void dash_wide_free(DashWide *d)
{
    free(d->rgba);
    free(d->index);
    free(d->mask);
    d->rgba = d->index = d->mask = NULL;
    d->made = 0;
}

int dash_wide_take_mask(DashWide *d, const uint8_t *classes)
{
    free(d->mask);
    d->mask = malloc((size_t)DASH_WIDE_W * DASH_WIDE_H);
    if (d->mask == NULL) return 0;
    memcpy(d->mask, classes, (size_t)DASH_WIDE_W * DASH_WIDE_H);
    return 1;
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

void dash_wide_fit(DashWide *d, const uint8_t palette[768]) { dash_wide_colours(d, palette, palette_world_usable()); }

/* the art's pixel under the frame's (x, y); -1 outside the art */
static int under(int x, int y, int width, int drop)
{
    const int ax = x + (DASH_WIDE_W - width) / 2, up = y + DASH_WIDE_Y - drop, ay = up < 0 ? 0 : up;
    return ax >= 0 && ax < DASH_WIDE_W && ay < DASH_WIDE_H ? ay * DASH_WIDE_W + ax : -1;
}

int dash_wide_art_at(int x, int y, int width, int drop) { return under(x, y, width, drop); }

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
    const int *const column = screen_dash_rest_columns(width);
    for (int y = top; y < bottom; y++) {
        uint8_t *const row = canvas + (size_t)y * (size_t)width;
        const int rest = screen_dash_rest_row(y);
        for (int x = 0; x < width; x++) {
            const int at = under(column[x], rest, width, drop);
            if (at >= 0) over(d, row + x, at, row[x] == key);
        }
    }
}

void dash_wide_grab(const DashWide *d, uint8_t *out, int x, int y, int w, int h, int width, int drop)
{
    if (!d->made) return;
    const int *const column = screen_dash_rest_columns(width);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            if (x + i < 0 || x + i >= width) continue;
            const int at = under(column[x + i], screen_dash_rest_row(y + j), width, drop);
            if (at >= 0) over(d, out + j * w + i, at, out[j * w + i] == LAYER_KEY);   /* a window: no colour to blend with */
        }
}

void dash_wide_class_rows(const DashWide *d, uint8_t *classes, int width, int drop, uint8_t cls, int lit, int (*bright)(uint8_t entry), int top, int bottom)
{
    const int marked = lit >= 0 && d->mask != NULL;
    if (d->rgba == NULL) return;
    const int *const column = screen_dash_rest_columns(width);
    for (int y = top; y < bottom; y++)
        for (int x = 0; x < width; x++) {
            const int at = under(column[x], screen_dash_rest_row(y), width, drop);
            if (at < 0 || d->rgba[(size_t)at * 4 + 3] < 128) continue;
            const int lamp = marked && (d->mask[at] == DASH_MASK_LIT || (d->mask[at] == DASH_MASK_DIAL && bright(d->index[at])));
            classes[(size_t)y * (size_t)width + x] = lamp ? (uint8_t)lit : cls;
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
    /* its place on the art, as the field of view's zoom moves it: the mirror stays hung from the roof; no higher than under the HUD bars */
    const double zoom = screen_dash_zoom_now();
    const int centre = (int)floor(screen_dash_frame_x(width, x - (DASH_WIDE_W - width) / 2));
    const int line = (int)floor(screen_dash_frame_y(top - DASH_WIDE_Y + drop));
    *out_x = kept(centre - mirror_w / 2, width - mirror_w);
    *out_y = kept(zoom != 1.0 && line < HUD_BAR_HEIGHT ? HUD_BAR_HEIGHT : line, DASH_WIDE_H);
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
    const int *const column = screen_dash_rest_columns(width);
    for (int y = top; y < bottom; y++) {
        uint8_t *const row = canvas + (size_t)y * (size_t)width;
        const float up = pose->y - (float)(screen_dash_rest_row(y) + DASH_WIDE_Y - drop);
        for (int x = 0; x < width; x++) {
            if (only >= 0 && row[x] != only) continue;
            const float right = (float)(column[x] + (DASH_WIDE_W - width) / 2) - pose->x;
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

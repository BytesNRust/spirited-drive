/* port: the flat horizon blended (horizon_smooth.h). */
#include "viewer/horizon_smooth.h"

#include "game/platform/frame_stats.h"
#include "game/sys/bands.h"
#include "game/sys/palette.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { CHOICES = 0xfe };   /* 0xfe and 0xff mark shadow and see-through texels */

/* port: the table is the search's cost (32768 cells against up to 254 colours, at each new palette), and a sanitizer build
 * checks each of its loads. Its indexes are inside the colours gathered below and the table (cell < its size). */
#if defined(__clang__) || defined(__GNUC__)
#define NEAREST_UNCHECKED __attribute__((no_sanitize("address", "undefined")))
#else
#define NEAREST_UNCHECKED
#endif

/* the table for `palette` (what the screen can show): each cell's middle, the first usable colour at the least distance.
 * Made a block of BLOCK^3 cells at a time: a colour whose nearest point of the block is farther than the farthest point of some colour
 * (the least of those) is farther than that one from every cell in it, so it is never the nearest nor a tie: only the colours left, in the palette's order, are searched for the block's cells,
 * and the first at the least distance wins as in a search of all of them. */
enum { BLOCK = 4, BLOCKS = 32 / BLOCK };

static int axis_near(int v, int lo, int hi)   /* the least distance of v to [lo, hi] */
{
    return v < lo ? lo - v : v > hi ? v - hi : 0;
}

static int axis_far(int v, int lo, int hi)   /* the greatest */
{
    const int a = v > lo ? v - lo : lo - v, b = v > hi ? v - hi : hi - v;
    return a > b ? a : b;
}

NEAREST_UNCHECKED static void make_nearest(uint8_t *nearest, const uint8_t palette[768])
{
    const uint8_t *usable = palette_world_usable();   /* not the entries the race rewrites (the brake lamp, the police lights) */
    int index[CHOICES], rgb[CHOICES][3], n = 0;
    for (int i = 0; i < CHOICES; i++)
        if (usable[i]) index[n] = i, rgb[n][0] = palette[3 * i], rgb[n][1] = palette[3 * i + 1], rgb[n][2] = palette[3 * i + 2], n++;
    for (int br = 0; br < BLOCKS; br++)
        for (int bg = 0; bg < BLOCKS; bg++)
            for (int bb = 0; bb < BLOCKS; bb++) {
                const int lo[3] = { br * BLOCK * 8 + 4, bg * BLOCK * 8 + 4, bb * BLOCK * 8 + 4 };   /* the first and last middle of the block, a channel */
                const int hi[3] = { lo[0] + (BLOCK - 1) * 8, lo[1] + (BLOCK - 1) * 8, lo[2] + (BLOCK - 1) * 8 };
                int far_least = 1 << 30;
                for (int k = 0; k < n; k++) {
                    const int a = axis_far(rgb[k][0], lo[0], hi[0]), b = axis_far(rgb[k][1], lo[1], hi[1]), c = axis_far(rgb[k][2], lo[2], hi[2]);
                    if (a * a + b * b + c * c < far_least) far_least = a * a + b * b + c * c;
                }
                int near_k[CHOICES], m = 0;
                for (int k = 0; k < n; k++) {
                    const int a = axis_near(rgb[k][0], lo[0], hi[0]), b = axis_near(rgb[k][1], lo[1], hi[1]), c = axis_near(rgb[k][2], lo[2], hi[2]);
                    if (a * a + b * b + c * c <= far_least) near_k[m++] = k;
                }
                for (int dr = 0; dr < BLOCK; dr++)
                    for (int dg = 0; dg < BLOCK; dg++)
                        for (int db = 0; db < BLOCK; db++) {
                            const int r = lo[0] + dr * 8, g = lo[1] + dg * 8, b = lo[2] + db * 8;
                            int best = 0, best_d = 1 << 30;
                            for (int q = 0; q < m; q++) {
                                const int k = near_k[q], er = rgb[k][0] - r, eg = rgb[k][1] - g, eb = rgb[k][2] - b;
                                const int d = er * er + eg * eg + eb * eb;
                                if (d < best_d) best = index[k], best_d = d;
                            }
                            nearest[((br * BLOCK + dr) << 10) | ((bg * BLOCK + dg) << 5) | (bb * BLOCK + db)] = (uint8_t)best;
                        }
            }
}

void horizon_smooth_palette(HorizonSmooth *s, const uint8_t palette[768])
{
    if (s->ready && memcmp(s->palette, palette, sizeof s->palette) == 0) return;
    const uint8_t *usable = palette_world_usable();
    int same_map = s->ready && memcmp(s->usable, usable, sizeof s->usable) == 0;   /* the same colours to pick from, and only entries the searches cannot pick moved (the brake lamp's): the nearest map is the one it was */
    for (int i = 0; i < 256 && same_map; i++)
        if (usable[i] && memcmp(s->palette + 3 * i, palette + 3 * i, 3) != 0) same_map = 0;
    memcpy(s->palette, palette, sizeof s->palette);
    memcpy(s->usable, usable, sizeof s->usable);
    if (!same_map) {
        const uint64_t t0 = frame_stats_tables_now_ns();
        make_nearest(s->nearest, palette);
        frame_stats_tables_note(TABLES_SKY, t0);
    }
    for (int i = 0; i < 256; i++) s->map[i] = (uint8_t)i;
    s->ready = 1;
}

/* port: a lightning flash blends the shown palette toward the full one in 16 levels, so a storm's night shows at most 17 palettes: the tables made for them are kept
 * (the search is 32768 cells, and the frames of a flash were each the slow ones). A table is the same for the same target and the same usable colours. */
enum { NEAREST_SLOTS = 20 };
static struct {
    uint8_t target[768], usable[256], nearest[HORIZON_SMOOTH_CELLS];
    int valid;
} nearest_kept[NEAREST_SLOTS];
static int nearest_next;
static unsigned searches;

static void nearest_for(uint8_t *nearest, const uint8_t target[768])
{
    const uint8_t *const usable = palette_world_usable();
    for (int k = 0; k < NEAREST_SLOTS; k++)
        if (nearest_kept[k].valid && memcmp(nearest_kept[k].target, target, 768) == 0 && memcmp(nearest_kept[k].usable, usable, 256) == 0) {
            memcpy(nearest, nearest_kept[k].nearest, HORIZON_SMOOTH_CELLS);
            return;
        }
    const uint64_t t0 = frame_stats_tables_now_ns();
    make_nearest(nearest, target);
    searches++;
    frame_stats_tables_note(TABLES_SKY, t0);
    memcpy(nearest_kept[nearest_next].target, target, 768), memcpy(nearest_kept[nearest_next].usable, usable, 256);
    memcpy(nearest_kept[nearest_next].nearest, nearest, HORIZON_SMOOTH_CELLS);
    nearest_kept[nearest_next].valid = 1;
    nearest_next = (nearest_next + 1) % NEAREST_SLOTS;
}

void horizon_smooth_prime(const uint8_t target[768])
{
    static uint8_t scratch[HORIZON_SMOOTH_CELLS];
    nearest_for(scratch, target);
}

unsigned horizon_smooth_searches(void) { return searches; }

void horizon_smooth_sky(HorizonSmooth *s, const uint8_t decode[768], const uint8_t target[768])
{
    if (s->ready && memcmp(s->palette, decode, sizeof s->palette) == 0 && memcmp(s->target, target, sizeof s->target) == 0) return;
    memcpy(s->palette, decode, sizeof s->palette);
    memcpy(s->target, target, sizeof s->target);
    nearest_for(s->nearest, target);
    for (int i = 0; i < 256; i++) s->map[i] = horizon_smooth_nearest(s, decode[3 * i], decode[3 * i + 1], decode[3 * i + 2]);
    s->ready = 1;
}

uint8_t horizon_smooth_nearest(const HorizonSmooth *s, int r, int g, int b)
{
    return s->nearest[(r >> 3) << 10 | (g >> 3) << 5 | b >> 3];
}

typedef struct {
    const HorizonSmooth *s;
    const HorizonTables *t;
    const HorizonTarget *target;
    const ClipRect *clip;
} Draw;

/* 004829b0 over the clip's width, clipped to its rows (as horizon.c's); the colour through the map as every texel is (the console version sky's texels index a palette of their own:
 * the raw index was a screen entry of the cars' fit, a red block under the art) */
static void smooth_fill(void *user, int32_t x, int32_t y, int32_t w, int32_t rows, uint8_t colour)
{
    const Draw *d = user;
    (void)x, (void)w;
    if (y < d->clip->y0) rows -= d->clip->y0 - y, y = d->clip->y0;
    if (y + rows > d->clip->y1) rows = d->clip->y1 - y;
    for (int32_t r = 0; r < rows; r++)
        memset(d->target->pixels + (size_t)(y + r) * d->target->pitch + d->clip->x0, d->s->map[colour],
               (size_t)(d->clip->x1 - d->clip->x0));
}

/* where screen column i falls in the bitmap (its texel's left edge at the column the tables give): across the run of
 * columns that table gives the same texel */
static void column_positions(const HorizonTables *t, float *at)
{
    int start = 0;
    for (int i = 1; i <= t->width; i++) {
        if (i < t->width && t->columns[i] == t->columns[start]) continue;
        const int run = i - start;
        for (int k = start; k < i; k++) at[k] = (float)t->columns[start] + ((float)(k - start) + 0.5f) / (float)run;
        start = i;
    }
}

/* the 4x4 ordered dither, BAYER * 2 - 15 by (y & 3, x & 3), times DITHER / 32: a blend between two palette colours
 * comes out as a pattern of both, not the nearer alone */
static const int8_t BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
enum { DITHER = 24, ONE = 256 };   /* ONE: the blend weights' scale */

/* a screen column's two bitmap columns (wrapped on the row) and the right one's weight */
typedef struct {
    int32_t c0, c1, w;
} Column;

static int32_t wrap(int32_t c, int32_t w)
{
    c %= w;
    return c < 0 ? c + w : c;
}

/* a screen column over a pair of bitmap rows: the two rows blended across (RGB times ONE), or the one texel all four
 * are (-1 none) */
typedef struct {
    int32_t top[4], bottom[4];   /* the fourth lane 0: the blend runs the three channels in a register's lanes */
    int16_t only, same;    /* same: the four texels are one, its colour; `only` unless the cover may open it */
    uint8_t holed, t[4];   /* one of the four is the hole (HorizonSmooth.hole): the texels and the right column's weight, for hole_pixel */
    int32_t w;
    uint8_t covered, share[4];   /* HorizonSmooth.cover: the hole's share of each of the four */
} Pair;

/* HorizonSmooth.cover's row of bitmap row `r`, NULL outside its rows: looked up once a row pair, so a row without it pays nothing a column */
static inline const uint8_t *cover_row(const HorizonSmooth *s, int32_t width, int32_t r)
{
    const int32_t at = r - s->cover_top;
    return s->cover != NULL && at >= 0 && at < s->cover_rows ? s->cover + (size_t)at * width : NULL;
}

/* whether the sky's share of the four land texels takes pixel (x, y): the same 4x4 pattern as the outline's, in screen pixels */
static int covered_pixel(const uint8_t share[4], int32_t wu, int32_t wv, int x, int y)
{
    const int32_t cover = (ONE - wu) * (ONE - wv) * share[0] + wu * (ONE - wv) * share[1] + (ONE - wu) * wv * share[2] + wu * wv * share[3];
    return cover > (BAYER[y & 3][x & 3] * 2 + 1) * (ONE * ONE * 255 / 32);
}

static inline __attribute__((always_inline)) void pair_make(const HorizonSmooth *s, const Column *c, const uint8_t *row0, const uint8_t *row1, const uint8_t *cover0, const uint8_t *cover1, Pair *p)
{
    const uint8_t t00 = row0[c->c0], t10 = row0[c->c1], t01 = row1[c->c0], t11 = row1[c->c1];
    p->covered = 0;
    if (cover0 != NULL || cover1 != NULL) {
        p->share[0] = cover0 != NULL ? cover0[c->c0] : 0, p->share[1] = cover0 != NULL ? cover0[c->c1] : 0;
        p->share[2] = cover1 != NULL ? cover1[c->c0] : 0, p->share[3] = cover1 != NULL ? cover1[c->c1] : 0;
        p->covered = (p->share[0] | p->share[1] | p->share[2] | p->share[3]) != 0;
        p->w = c->w;
    }
    p->same = t00 == t10 && t00 == t01 && t00 == t11 ? s->map[t00] : -1;
    p->only = p->covered ? -1 : p->same;
    p->holed = 0;
    if (p->same >= 0) return;   /* one texel: no blend to make, its index is the pixel */
    if (s->hole != 0 && (t00 == s->hole - 1 || t10 == s->hole - 1 || t01 == s->hole - 1 || t11 == s->hole - 1)) {
        p->holed = 1, p->t[0] = t00, p->t[1] = t10, p->t[2] = t01, p->t[3] = t11, p->w = c->w;
        return;
    }
    for (int k = 0; k < 3; k++) {
        p->top[k] = (ONE - c->w) * s->palette[3 * t00 + k] + c->w * s->palette[3 * t10 + k];
        p->bottom[k] = (ONE - c->w) * s->palette[3 * t01 + k] + c->w * s->palette[3 * t11 + k];
    }
    p->top[3] = p->bottom[3] = 0;
}


/* a pixel on the hole's outline: the hole where its share of the four texels passes the dither's threshold, else the heaviest of the others as it is */
static uint8_t hole_pixel(const HorizonSmooth *s, const uint8_t t[4], const uint8_t *share, int32_t wu, int32_t wv, int x, int y)
{
    const int32_t weight[4] = { (ONE - wu) * (ONE - wv), wu * (ONE - wv), (ONE - wu) * wv, wu * wv };
    int32_t cover = 0, most = -1;
    uint8_t land = (uint8_t)(s->hole - 1);
    for (int k = 0; k < 4; k++) {
        if (t[k] == s->hole - 1) cover += weight[k] * 255;
        else {
            if (share != NULL) cover += weight[k] * share[k];
            if (weight[k] > most) most = weight[k], land = s->map[t[k]];
        }
    }
    return cover > (BAYER[y & 3][x & 3] * 2 + 1) * (ONE * ONE * 255 / 32) ? (uint8_t)(s->hole - 1) : land;
}

/* the pair blended down by wv of ONE, dithered for screen x, y, the palette's nearest */
static uint8_t pair_blend(const HorizonSmooth *s, const Pair *p, int32_t wv, int x, int y)
{
    const int covered = p->covered && y <= s->cover_last;
    if (p->holed) return hole_pixel(s, p->t, covered ? p->share : NULL, p->w, wv, x, y);
    if (covered && covered_pixel(p->share, p->w, wv, x, y)) return (uint8_t)(s->hole - 1);
    if (p->same >= 0) return (uint8_t)p->same;
    const int32_t d = (BAYER[y & 3][x & 3] * 2 - 15) * DITHER * ONE * ONE / 32 + ONE * ONE / 2;
    int rgb[3];
    for (int k = 0; k < 3; k++) {
        const int32_t m = ((ONE - wv) * p->top[k] + wv * p->bottom[k] + d) >> 16;   /* / (ONE * ONE) */
        rgb[k] = m < 0 ? 0 : m > 255 ? 255 : m;
    }
    return horizon_smooth_nearest(s, rgb[0], rgb[1], rgb[2]);
}

static int32_t clamp_texel(int32_t c, int32_t n)
{
    return c < 0 ? 0 : c >= n ? n - 1 : c;
}


/* inlined into the span: a call per pixel kept the blend's Pair in memory */
static inline __attribute__((always_inline)) uint8_t texel_at(const HorizonSmooth *s, const FshEntry *bitmap, int32_t u,
                                                              int32_t v, int x, int y)
{
    const int32_t w = bitmap->width, h = bitmap->height;
    const int32_t c = u >> 16, r = v >> 16;   /* floor: arithmetic shift */
    const Column col = { clamp_texel(c, w), clamp_texel(c + 1, w), (int32_t)((uint32_t)u & 0xffff) >> 8 };
    const uint8_t *row0 = bitmap->payload + (size_t)clamp_texel(r, h) * w;
    const uint8_t *row1 = bitmap->payload + (size_t)clamp_texel(r + 1, h) * w;
    Pair p;
    pair_make(s, &col, row0, row1, cover_row(s, w, clamp_texel(r, h)), cover_row(s, w, clamp_texel(r + 1, h)), &p);
    return p.only >= 0 ? (uint8_t)p.only : pair_blend(s, &p, (int32_t)((uint32_t)v & 0xffff) >> 8, x, y);
}

uint8_t horizon_smooth_texel(const HorizonSmooth *s, const FshEntry *bitmap, int32_t u, int32_t v, int x, int y)
{
    return texel_at(s, bitmap, u, v, x, y);
}


/* a bitmap column over the row pair of a flat-v span: its two texels and the palette between them blended down by the row weight (RGB times ONE), made once
 * for a column and kept while the span is over it */
typedef struct {
    int32_t at, blend[3];
    uint8_t top, bottom, top_share, bottom_share;
} SpanColumn;

static inline __attribute__((always_inline)) void span_column(const HorizonSmooth *s, const uint8_t *row0, const uint8_t *row1, const uint8_t *cover0, const uint8_t *cover1, int32_t wv, int32_t at, SpanColumn *c)
{
    c->at = at, c->top = row0[at], c->bottom = row1[at];
    c->top_share = cover0 != NULL ? cover0[at] : 0, c->bottom_share = cover1 != NULL ? cover1[at] : 0;
    for (int k = 0; k < 3; k++) c->blend[k] = (ONE - wv) * s->palette[3 * c->top + k] + wv * s->palette[3 * c->bottom + k];
}

/* v not changing along the row: the row pair and its weight are the span's, a column's vertical blend is made once, and a pixel only blends its two columns
 * across. The same integer sum as pair_make and pair_blend make, in the other order (no rounding between). */
static inline __attribute__((always_inline)) void span_flat_v_over(const HorizonSmooth *s, const FshEntry *bitmap, uint8_t *row, int32_t x0, int32_t x1, int y, const double u[3], int32_t v,
    const uint8_t *cover0, const uint8_t *cover1)
{
    const int32_t w = bitmap->width, h = bitmap->height, r = v >> 16, wv = (int32_t)((uint32_t)v & 0xffff) >> 8;
    const uint8_t *row0 = bitmap->payload + (size_t)clamp_texel(r, h) * w;
    const uint8_t *row1 = bitmap->payload + (size_t)clamp_texel(r + 1, h) * w;
    int32_t dither[4];   /* the Bayer row of y, as pair_blend's d */
    for (int i = 0; i < 4; i++) dither[i] = (BAYER[y & 3][i] * 2 - 15) * DITHER * ONE * ONE / 32 + ONE * ONE / 2;
    SpanColumn a = { -1, { 0 }, 0, 0, 0, 0 }, b = a;
    int covered = 0;
    int32_t from[3] = { 0 }, delta[3] = { 0 };   /* the two columns blended across as from + wu * delta, made when a column changes */
    int uniform = -1, same = -1;   /* the one texel all four are, -1 none; uniform: unless the cover may open it */
    int holed = 0;
    const double u0 = u[0], u1 = u[1], uy = u[2] * y;   /* locals: a byte written to the row may alias u, which was read again for each pixel */
    int32_t last = INT32_MIN;
    for (int32_t x = x0; x <= x1; x++) {
        const int32_t pu = (int32_t)floor(u0 + u1 * x + uy), c = pu >> 16, wu = (int32_t)((uint32_t)pu & 0xffff) >> 8;
        if (c != last) {
            const int32_t c0 = clamp_texel(c, w), c1 = clamp_texel(c + 1, w);
            last = c;
            if (a.at != c0) {
                if (b.at == c0) a = b;
                else span_column(s, row0, row1, cover0, cover1, wv, c0, &a);
            }
            if (b.at != c1) span_column(s, row0, row1, cover0, cover1, wv, c1, &b);
            covered = (a.top_share | a.bottom_share | b.top_share | b.bottom_share) != 0;
            same = a.top == a.bottom && b.top == b.bottom && a.top == b.top ? s->map[a.top] : -1;
            uniform = covered ? -1 : same;
            const int h = s->hole - 1;   /* -1 none: no texel is it */
            holed = a.top == h || a.bottom == h || b.top == h || b.bottom == h;
            for (int k = 0; k < 3; k++) from[k] = ONE * a.blend[k], delta[k] = b.blend[k] - a.blend[k];
        }
        if (uniform >= 0) {
            row[x] = (uint8_t)uniform;
            continue;
        }
        if (holed) {
            const uint8_t t[4] = { a.top, b.top, a.bottom, b.bottom };
            const uint8_t share[4] = { a.top_share, b.top_share, a.bottom_share, b.bottom_share };
            row[x] = hole_pixel(s, t, y <= s->cover_last ? share : NULL, wu, wv, x, y);
            continue;
        }
        if (covered && y <= s->cover_last) {
            const uint8_t share[4] = { a.top_share, b.top_share, a.bottom_share, b.bottom_share };
            if (covered_pixel(share, wu, wv, x, y)) {
                row[x] = (uint8_t)(s->hole - 1);
                continue;
            }
        }
        if (same >= 0) {
            row[x] = (uint8_t)same;
            continue;
        }
        int rgb[3];
        for (int k = 0; k < 3; k++) {
            const int32_t m = (from[k] + wu * delta[k] + dither[x & 3]) >> 16;   /* / (ONE * ONE) */
            rgb[k] = m < 0 ? 0 : m > 255 ? 255 : m;
        }
        row[x] = horizon_smooth_nearest(s, rgb[0], rgb[1], rgb[2]);
    }
}

static void span_flat_v(const HorizonSmooth *s, const FshEntry *bitmap, uint8_t *row, int32_t x0, int32_t x1, int y, const double u[3], int32_t v)
{
    const int32_t h = bitmap->height, r = v >> 16;
    const uint8_t *cover0 = cover_row(s, bitmap->width, clamp_texel(r, h)), *cover1 = cover_row(s, bitmap->width, clamp_texel(r + 1, h));
    if (cover0 == NULL && cover1 == NULL) span_flat_v_over(s, bitmap, row, x0, x1, y, u, v, NULL, NULL);
    else span_flat_v_over(s, bitmap, row, x0, x1, y, u, v, cover0, cover1);
}

void horizon_smooth_span(const HorizonSmooth *s, const FshEntry *bitmap, uint8_t *row, int32_t x0, int32_t x1, int y,
                         const double u[3], const double v[3])
{
    if (v[1] == 0.0 && x0 <= x1) {   /* the sky's rows: v is the same all along */
        span_flat_v(s, bitmap, row, x0, x1, y, u, (int32_t)floor(v[0] + v[1] * x0 + v[2] * y));
        return;
    }
    for (int32_t x = x0; x <= x1; x++)
        row[x] = texel_at(s, bitmap, (int32_t)floor(u[0] + u[1] * x + u[2] * y), (int32_t)floor(v[0] + v[1] * x + v[2] * y),
                          x, y);
}


/* 0043a18c's band blended: the same rows ((height - 1) x scale from y, the bitmap's from first_row), clipped */
static void blend_band(const Draw *d, const FshEntry *horz, int32_t x_offset, int32_t first_row, int32_t x, int32_t y)
{
    const HorizonTables *t = d->t;
    const int32_t w = horz->width, h = horz->height;
    if (t->scale <= 0 || w <= 0 || h <= 0) return;
    static BANDS_THREAD_LOCAL float at[HORIZON_WIDE_WIDTH + 1];   /* port (render bands): per thread */
    static BANDS_THREAD_LOCAL Column cols[HORIZON_WIDE_WIDTH + 1];
    static BANDS_THREAD_LOCAL Pair pairs[HORIZON_WIDE_WIDTH + 1];
    column_positions(t, at);
    for (int i = 0; i < t->width; i++) {   /* texel centres at k + 0.5 */
        const float fu = (float)x_offset + at[i] - 0.5f;
        const int32_t c = (int32_t)floorf(fu);
        cols[i] = (Column){ wrap(c, w), wrap(c + 1, w), (int32_t)((fu - (float)c) * ONE) };
    }
    const int32_t rows = (int32_t)(((int64_t)t->scale * (h - 1) + 0x8000) >> 16);
    const float step = 65536.0f / (float)t->scale;
    const int x0 = d->clip->x0 > x ? d->clip->x0 - x : 0;
    const int x1 = d->clip->x1 - x < t->width ? d->clip->x1 - x : t->width;
    int32_t made = INT32_MIN;   /* the bitmap row `pairs` hold */
    for (int32_t k = 0; k < rows; k++) {
        const int32_t sy = y + k;
        if (sy < d->clip->y0 || sy >= d->clip->y1) continue;
        const float fv = (float)first_row + ((float)k + 0.5f) * step - 0.5f;
        const int32_t r = (int32_t)floorf(fv), wv = (int32_t)((fv - (float)r) * ONE);
        if (r != made) {
            const uint8_t *row0 = horz->payload + (size_t)(r < 0 ? 0 : r >= h ? h - 1 : r) * w;
            const uint8_t *row1 = horz->payload + (size_t)(r + 1 < 0 ? 0 : r + 1 >= h ? h - 1 : r + 1) * w;
            const uint8_t *cover0 = cover_row(d->s, w, clamp_texel(r, h)), *cover1 = cover_row(d->s, w, clamp_texel(r + 1, h));
            if (cover0 == NULL && cover1 == NULL)
                for (int i = x0; i < x1; i++) pair_make(d->s, &cols[i], row0, row1, NULL, NULL, &pairs[i]);
            else
                for (int i = x0; i < x1; i++) pair_make(d->s, &cols[i], row0, row1, cover0, cover1, &pairs[i]);
            made = r;
        }
        uint8_t *dst = d->target->pixels + (size_t)sy * d->target->pitch + x;
        for (int i = x0; i < x1; i++)
            dst[i] = pairs[i].only >= 0 ? (uint8_t)pairs[i].only : pair_blend(d->s, &pairs[i], wv, x + i, sy);
    }
}

/* port: the band's pixels kept from the last frame. A car on a straight keeps the camera's yaw, and the band is a function of
 * the bitmap, the palette, the columns and where it falls, so the same draw again is a copy. Everything the draw reads is
 * in the key and compared whole (the bitmap, palette and columns by content, not address), so a hit is the pixels a
 * redraw would make. One slot to a render band (bands_index): a band is run by one thread at a time. */
typedef struct {
    int valid, ready, hole, cover_top, cover_last;
    unsigned cover_serial;
    int32_t x_offset, first_row, x, y, scale, width, bw, bh;
    ClipRect clip;
    uint8_t palette[768];
    int32_t *columns;
    uint8_t *bitmap;
    size_t columns_cap, bitmap_cap, out_cap;
    uint8_t *out;   /* the band's rows y0 .. y1 by x0 .. x1, tight */
    int32_t out_x0, out_x1, out_y0, out_y1;
    unsigned long hits;
} BandCache;

static BandCache band_cache[BANDS_MAX];
static int cache_on = 1;

void horizon_smooth_cache_enable(int on) { cache_on = on; }

static int grow(void **p, size_t *cap, size_t need)
{
    if (need > *cap) {
        void *n = realloc(*p, need);
        if (n == NULL) return 0;
        *p = n, *cap = need;
    }
    return 1;
}

void horizon_smooth_cache_reset(void)
{
    for (int i = 0; i < BANDS_MAX; i++) {
        free(band_cache[i].columns), free(band_cache[i].bitmap), free(band_cache[i].out);
        band_cache[i] = (BandCache){ 0 };
    }
}

unsigned long horizon_smooth_cache_hits(void)
{
    unsigned long n = 0;
    for (int i = 0; i < BANDS_MAX; i++) n += band_cache[i].hits;
    return n;
}

static int same_clip(const ClipRect *a, const ClipRect *b)
{
    return a->x0 == b->x0 && a->x1 == b->x1 && a->y0 == b->y0 && a->y1 == b->y1;
}

static int cache_matches(const BandCache *c, const Draw *d, const FshEntry *horz, int32_t x_offset, int32_t first_row,
                         int32_t x, int32_t y)
{
    const HorizonTables *t = d->t;
    const size_t bitmap = (size_t)horz->width * (size_t)horz->height;
    return c->valid && c->ready == d->s->ready && c->hole == d->s->hole && c->cover_serial == (d->s->cover != NULL ? d->s->cover_serial : 0) && c->cover_top == d->s->cover_top && c->cover_last == d->s->cover_last && c->x_offset == x_offset && c->first_row == first_row && c->x == x &&
           c->y == y && c->scale == t->scale && c->width == t->width && c->bw == horz->width && c->bh == horz->height &&
           same_clip(&c->clip, d->clip) && memcmp(c->palette, d->s->palette, sizeof c->palette) == 0 &&
           memcmp(c->columns, t->columns, (size_t)t->width * sizeof *t->columns) == 0 &&
           memcmp(c->bitmap, horz->payload, bitmap) == 0;
}

static void smooth_band(void *user, const FshEntry *horz, int32_t x_offset, int32_t first_row, int32_t x, int32_t y)
{
    const Draw *d = user;
    const HorizonTables *t = d->t;
    const int32_t w = horz->width, h = horz->height;
    if (t->scale <= 0 || w <= 0 || h <= 0 || t->width < 0 || t->width > HORIZON_WIDE_WIDTH) return;
    const int slot = bands_index();
    BandCache *c = &band_cache[slot >= 0 && slot < BANDS_MAX ? slot : 0];
    if (!cache_on) {
        blend_band(d, horz, x_offset, first_row, x, y);
        return;
    }
    if (cache_matches(c, d, horz, x_offset, first_row, x, y) && c->out != NULL) {
        const size_t span = (size_t)(c->out_x1 - c->out_x0);
        for (int32_t sy = c->out_y0; sy < c->out_y1; sy++)
            memcpy(d->target->pixels + (size_t)sy * d->target->pitch + c->out_x0, c->out + (size_t)(sy - c->out_y0) * span,
                   span);
        c->hits++;
        return;
    }
    blend_band(d, horz, x_offset, first_row, x, y);
    /* keep it: the rows and columns the draw wrote */
    const int32_t rows = (int32_t)(((int64_t)t->scale * (h - 1) + 0x8000) >> 16);
    const int32_t y0 = y > d->clip->y0 ? y : d->clip->y0, y1 = y + rows < d->clip->y1 ? y + rows : d->clip->y1;
    const int32_t x0 = x + (d->clip->x0 > x ? d->clip->x0 - x : 0);
    const int32_t x1 = x + (d->clip->x1 - x < t->width ? d->clip->x1 - x : t->width);
    c->valid = 0;
    if (y1 <= y0 || x1 <= x0) return;
    const size_t span = (size_t)(x1 - x0), bitmap = (size_t)w * (size_t)h;
    if (!grow((void **)&c->columns, &c->columns_cap, (size_t)t->width * sizeof *t->columns) ||
        !grow((void **)&c->bitmap, &c->bitmap_cap, bitmap) || !grow((void **)&c->out, &c->out_cap, span * (size_t)(y1 - y0)))
        return;
    for (int32_t sy = y0; sy < y1; sy++)
        memcpy(c->out + (size_t)(sy - y0) * span, d->target->pixels + (size_t)sy * d->target->pitch + x0, span);
    memcpy(c->columns, t->columns, (size_t)t->width * sizeof *t->columns);
    memcpy(c->bitmap, horz->payload, bitmap);
    memcpy(c->palette, d->s->palette, sizeof c->palette);
    c->ready = d->s->ready, c->hole = d->s->hole, c->cover_serial = d->s->cover != NULL ? d->s->cover_serial : 0, c->cover_top = d->s->cover_top, c->cover_last = d->s->cover_last, c->x_offset = x_offset, c->first_row = first_row, c->x = x, c->y = y, c->scale = t->scale;
    c->width = t->width, c->bw = w, c->bh = h, c->clip = *d->clip;
    c->out_x0 = x0, c->out_x1 = x1, c->out_y0 = y0, c->out_y1 = y1;
    c->valid = 1;
}

void horizon_draw_flat_smooth(const HorizonSmooth *s, const HorizonTables *t, const HorizonTarget *target,
                              const ClipRect *clip, const FshEntry *horz, int32_t yaw, int mirrored, int sky_off,
                              int32_t line)
{
    if (t->width == 0 || line == INT32_MIN) return;
    const Draw d = { s, t, target, clip };
    const HorizonFlatSink sink = { (void *)&d, smooth_fill, smooth_band };
    const HorizonBox box = { clip->x0, clip->y0, clip->x1 - clip->x0, clip->y1 - clip->y0 };
    horizon_flat(horz, yaw, mirrored, sky_off, t->scale, &box, line, &sink);
}

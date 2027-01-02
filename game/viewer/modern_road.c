/* port (spike): a near road cell drawn from its camera-space corners: clipped against the near plane rather than
 * pushed onto it, projected in floating point (no pixel snapping) and textured perspective-correct (no affine
 * warp). The exe's path is 00425718's subdivision into the affine mapper (track_draw.c, quad.c). */
#include "viewer/modern_road.h"
#include "viewer/gen_sky_noise.h"

#include "game/gfx/quad_pixel.h"
#include "game/gfx/raster_record.h"
#include "game/sys/palette.h"

#include <math.h>
#include <string.h>
#if defined(__SSE2__) && !defined(__FMA__)
#include <emmintrin.h>
#endif

enum { MAX_VERTS = 8 };

/* what a polygon is painted with: a texture through a MapMode's rules, or (texture NULL) one palette colour */
typedef struct {
    const FshEntry *texture;
    Paint paint;
    uint8_t colour;
    float u_lo, u_hi, v_lo, v_hi;   /* the polygon's own uv: a pixel past its edge (EDGE_GROW) reads no texel beyond */
    const uint8_t (*lit)[256];      /* port (baked light): MODERN_FOG_LEVELS tables a pixel's darkness picks from; NULL none */
    float dark[4];                  /* the darkness (0 light .. MODERN_FOG_LEVELS - 1) at each corner, in cam's order */
    const uint8_t (*warm)[256];     /* port (lamp_pool_tint): the tables of a lamp's full warmth, which a pixel takes where its heat says (NULL none: the lit tables alone) */
    float heat[4];                  /* the warmth (0..1) at each corner, in cam's order */
    int warm_steps;                 /* port (`lamp`): 0 the warm tables are one, taken by the ordered dither; else `warm` holds that many tables' blocks, a pixel takes the one its heat rounds to (no dither) */
    float heat_lo, heat_hi;         /* the corners' least and greatest heat: a pixel past an edge (EDGE_GROW) of a sliver extrapolates far beyond them (to -54 and, past 1 / z = 0, millions on TR4) */
    const float *mix;               /* port (a tunnel mouth's asphalt): the weight (0..1) at each corner, in cam's order: a pixel is drawn where it and the dither say (NULL: every pixel) */
} Fill;

static void uv_box(Fill *fill, const int32_t uv[8], int corners)
{
    fill->u_lo = fill->v_lo = 1e30f, fill->u_hi = fill->v_hi = -1e30f;
    for (int i = 0; i < corners; i++) {
        const float u = uv[2 * i] / 65536.0f, v = uv[2 * i + 1] / 65536.0f;
        fill->u_lo = fminf(fill->u_lo, u), fill->u_hi = fmaxf(fill->u_hi, u);
        fill->v_lo = fminf(fill->v_lo, v), fill->v_hi = fmaxf(fill->v_hi, v);
    }
}

typedef struct {
    float x, y, z, u, v, l, h, m;
} Vert;

typedef struct {
    float sx, sy, iz, uz, vz, lz, hz, mz;
} Screen;

static Vert lerp(Vert a, Vert b, float t)
{
    return (Vert){ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.u + (b.u - a.u) * t,
                   a.v + (b.v - a.v) * t, a.l + (b.l - a.l) * t, a.h + (b.h - a.h) * t, a.m + (b.m - a.m) * t };
}

static int clip_near(const Vert *in, int count, float near_z, Vert *out)
{
    int n = 0;
    for (int i = 0; i < count; i++) {
        const Vert a = in[i], b = in[(i + 1) % count];
        const int a_in = a.z >= near_z, b_in = b.z >= near_z;
        if (a_in) out[n++] = a;
        if (a_in != b_in) out[n++] = lerp(a, b, (near_z - a.z) / (b.z - a.z));
    }
    return n;
}

static float edge(const Screen *a, const Screen *b, float x, float y)
{
    return (b->sx - a->sx) * (y - a->sy) - (b->sy - a->sy) * (x - a->sx);
}

static ModernStyle style;   /* none: filter 0, fog NULL */

/* port (perf): the exponential fog's curve 1 - e^-u of u = (z - start) / exp, read from a table with a straight line between its entries (one expf a pixel was a
 * third of a fog frame's extra cost). 1024 steps up to u = 12 (past it the curve is at 1 to 6 millionths): the error is under 2e-5, a hundredth of a fog level at most. */
enum { FOG_TABLE = 1024 };
#define FOG_TABLE_U 12.0f
static float fog_table[FOG_TABLE + 1];
static int fog_table_made;

void modern_road_set_style(const ModernStyle *s)
{
    style = s != NULL ? *s : (ModernStyle){ 0, NULL, 0, 0, 0, 0 };
    if (style.fog_exp > 0 && !fog_table_made) {   /* the render threads only read it: made here, before they run */
        for (int i = 0; i <= FOG_TABLE; i++) fog_table[i] = 1.0f - expf(-FOG_TABLE_U * (float)i / FOG_TABLE);
        fog_table_made = 1;
    }
}

static const uint8_t *rows_only;   /* modern_tables_rows_only */

void modern_tables_rows_only(const uint8_t rows[256]) { rows_only = rows; }

int modern_tables_patchable(const uint8_t before[768], const uint8_t after[768], const uint8_t usable_before[256], const uint8_t usable_now[256], uint8_t rows[256])
{
    if (memcmp(usable_before, usable_now, 256) != 0) return 0;   /* the colours to pick from changed: every row may pick another */
    int moved = 0;
    for (int e = 0; e < 256; e++) {
        rows[e] = memcmp(before + 3 * e, after + 3 * e, 3) != 0;
        if (rows[e] && usable_now[e]) return 0;
        moved |= rows[e];
    }
    return moved;
}

/* what a colour turned away from the wanted one's hue costs: `any` way, and the further cost of a turn to green (`greener`) */
typedef struct { float any, greener; } HueWeight;
static const HueWeight BY_DISTANCE = { 0, 0 };
static const HueWeight LAMP_HUE = { 4, 0 };   /* i193 (the lamps' tables): CY1N node 1097, tunnel_tone 100: the pink share of the road 15.9 % at 2, 0.4 % at 4; 8 and more turn the pools olive-brown */
/* the new light's tunnels, matched as shown. `any`: TR7 node 604 at dusk, greenish road left of the car 30 % at 0, 1 % at 2; 4 only flattens the asphalt's grain. `greener`: where the headlights' white light
 * meets a bluish grey texel a teal was still nearest (the same road, right of the car: 11 % at 0, none at 3; AL1 node 1602, left: 41 % and none); at 6 the dark tyre marks of an amber road are brown, not olive grey
 * (CY3 node 340 at night: 7.2 % of the road olive at 3, 1.1 % at 6, 0.7 % at 8 and 12), and the other tunnels stay as they were */
static const HueWeight SHOWN_HUE = { 2, 6 };
/* the open road's, the plain tunnels' and the shadows' (modern_tables_as_shown, modern_match_shown). `any`: CL2 node 1073 by day, a dark tyre mark wanted at (27, 24, 24): brown (40, 32, 28) at 2, a plum nearly black
 * at 5, the road's own grey (40, 36, 36) at 10; TR6 node 597 by day, olive 13 % of the road at 2, none at 5 */
static const HueWeight OPEN_HUE = { 10, 6 };

/* the colours a table's colours may be changed to (the usable ones), gathered once for a table's whole run, by their red (then their entry) so a search looks at the ones near the wanted red only */
typedef struct {
    int n, index[0xfe];
    float r[0xfe], g[0xfe], b[0xfe], rg[0xfe], gb[0xfe];   /* rg, gb: red - green and green - blue, for the hue's cost */
    int hint;   /* where the last search ended: the next wanted colour is often near */
} Candidates;

static const float AS_IT_IS[3] = { 1, 1, 1 };
/* `shown`: the tint the picture is shown through, by channel: the colours as they are seen (1, 1, 1: as they are in the palette) */
static void candidates_gather(Candidates *cand, const uint8_t palette[768], const float shown[3])
{
    const uint8_t *usable = palette_world_usable();   /* not the entries the race rewrites (the brake lamp, the police lights) */
    cand->n = cand->hint = 0;
    for (int i = 0; i < 0xfe; i++) {   /* 0xfe and 0xff mark shadow and see-through texels */
        if (!usable[i]) continue;
        int q = cand->n++;
        while (q > 0 && palette[3 * cand->index[q - 1]] > palette[3 * i]) {   /* insertion by red; equal reds keep the entry order */
            cand->index[q] = cand->index[q - 1];
            q--;
        }
        cand->index[q] = i;
    }
    for (int q = 0; q < cand->n; q++) {
        const int i = cand->index[q];
        cand->r[q] = palette[3 * i] * shown[0], cand->g[q] = palette[3 * i + 1] * shown[1], cand->b[q] = palette[3 * i + 2] * shown[2];
        cand->rg[q] = cand->r[q] - cand->g[q], cand->gb[q] = cand->g[q] - cand->b[q];
    }
}

/* the cost of candidate q for a wanted colour: the distance squared (red, green, blue, summed in that order) and, with a hue weight, the cost of its colour turning away from the wanted colour's: its red - green and
 * green - blue against the wanted's, squared, `any` times, and a turn to green `greener` times more.
 * A neutral grey nearby costs less than a colour of the wrong hue: a tunnel lamp's warm light on a dark grey wants red > green > blue; by the RGB distance alone the nearest entry was often a pinkish grey and the pools' edges went mauve */
static float candidate_cost(const Candidates *cand, int q, const float want[3], HueWeight hue)
{
    const float dr = cand->r[q] - want[0], dg = cand->g[q] - want[1], db = cand->b[q] - want[2];
    float d = dr * dr + dg * dg + db * db;
    if (hue.any > 0) {
        const float rg = cand->rg[q] - (want[0] - want[1]), gb = cand->gb[q] - (want[1] - want[2]);
        d += hue.any * (rg * rg + gb * gb);
        if (rg < 0) d += hue.greener * rg * rg;
    }
    return d;
}

/* the entry at the least cost, the lowest entry of equals (what a search of every usable colour in the palette's order finds). The cost of the last answer bounds the search: a colour whose red alone is farther
 * than that costs more, so only the reds within reach are looked at (a margin over the root keeps the rounding out of it) */
static int candidates_nearest(Candidates *cand, const float want[3], HueWeight hue)
{
    const int n = cand->n;
    if (n == 0) return 0;
    const float bound = candidate_cost(cand, cand->hint, want, hue);
    const float w = hue.any, least = 1.0f + w - w * w / (1.0f + 2.0f * w - w * w / (1.0f + w));   /* the least a red off by 1 costs, whatever the green and blue: 1 with no hue weight, more with one (`greener` only adds) */
    const float reach = sqrtf(bound / least) * 1.001f + 0.01f;
    int lo = 0, hi = n;   /* the first q with r >= want - reach, the first with r > want + reach */
    for (int a = 0, b = n; a < b;) {
        const int m = (a + b) / 2;
        if (cand->r[m] < want[0] - reach) a = m + 1; else b = m;
        lo = a;
    }
    for (int a = lo, b = n; a < b;) {
        const int m = (a + b) / 2;
        if (cand->r[m] <= want[0] + reach) a = m + 1; else b = m;
        hi = a;
    }
    int best = cand->hint;
    float best_d = bound;
    for (int q = lo; q < hi; q++) {
        const float d = candidate_cost(cand, q, want, hue);
        if (d < best_d || (d == best_d && cand->index[q] < cand->index[best])) best = q, best_d = d;
    }
    cand->hint = best;
    return cand->index[best];
}

void modern_fog_tables(const uint8_t palette[768], const uint8_t rgb[3], uint8_t out[MODERN_FOG_LEVELS][256])
{
    Candidates cand;
    candidates_gather(&cand, palette, AS_IT_IS);
    const uint8_t *emissive = palette_emissive();   /* port (emissive lamps): a lamp is not fogged */
    for (int c = 0; c < 256; c++) out[0][c] = (uint8_t)c;
    for (int l = 1; l < MODERN_FOG_LEVELS; l++) {
        const float t = (float)l / (MODERN_FOG_LEVELS - 1);
        for (int c = 0; c < 256; c++) {
            if (rows_only != NULL && !rows_only[c]) continue;
            if (emissive[c]) {
                out[l][c] = (uint8_t)c;
                continue;
            }
            float want[3];
            for (int k = 0; k < 3; k++) want[k] = palette[3 * c + k] + (rgb[k] - palette[3 * c + k]) * t;
            out[l][c] = (uint8_t)candidates_nearest(&cand, want, BY_DISTANCE);
        }
    }
}

void modern_light_tables(const uint8_t palette[768], const float tint[3], uint8_t out[MODERN_FOG_LEVELS][256])
{
    static const float neutral[3] = { 1, 1, 1 };
    modern_light_tables_cast(palette, tint, neutral, out);
}

static float plain_shown[3];   /* modern_tables_as_shown's tint, while plain_as_shown */
static int plain_as_shown;

int modern_tables_as_shown(const float shown[3])
{
    const int on = shown != NULL;
    if (on == plain_as_shown && (!on || memcmp(plain_shown, shown, sizeof plain_shown) == 0)) return 0;
    plain_as_shown = on;
    if (on) memcpy(plain_shown, shown, sizeof plain_shown);
    return 1;
}

const float *modern_tables_shown(void) { return plain_as_shown ? plain_shown : NULL; }

void modern_match_shown(const uint8_t palette[768], const float want[256][3], const float shown[3], uint8_t out[256])
{
    Candidates cand;
    candidates_gather(&cand, palette, shown);
    for (int c = 0; c < 256; c++) {
        const float seen[3] = { want[c][0] * shown[0], want[c][1] * shown[1], want[c][2] * shown[2] };
        out[c] = (uint8_t)candidates_nearest(&cand, seen, OPEN_HUE);
    }
}

/* light_tables' `cast_full`: 0 the cast from the second level on, 1 the first too (but see as_texture), 2 the first even when the tint is 1 */
enum { CAST_AT_FULL = 2 };
static void light_tables(const uint8_t palette[768], const float tint[3], const float cast[3], int cast_full, const float *add, HueWeight hue, const float shown[3], uint8_t out[MODERN_FOG_LEVELS][256])
{
    enum { CHOICES = 0xfe };   /* 0xfe and 0xff mark shadow and see-through texels: they stay */
    if (plain_as_shown && shown == AS_IT_IS && hue.any == 0) hue = OPEN_HUE, shown = plain_shown;   /* modern_tables_as_shown */
    Candidates cand;
    candidates_gather(&cand, palette, shown);
    const uint8_t *emissive = palette_emissive();   /* port (emissive lamps): a lamp is not darkened */
    /* the first level of a light at full is the texture itself; a CAST_AT_FULL light's colour shows there too */
    const int as_texture = add == NULL && tint[0] == 1.0f && tint[1] == 1.0f && tint[2] == 1.0f && (cast_full != CAST_AT_FULL || (cast[0] == 1.0f && cast[1] == 1.0f && cast[2] == 1.0f));
    for (int l = 0; l < MODERN_FOG_LEVELS; l++) {
        const float f = 1.0f - (float)l / (MODERN_FOG_LEVELS - 1);
        for (int c = 0; c < 256; c++) {
            if (rows_only != NULL && !rows_only[c]) continue;
            if (c >= CHOICES || emissive[c] || (l == 0 && as_texture)) {
                out[l][c] = (uint8_t)c;
                continue;
            }
            float want[3];
            for (int k = 0; k < 3; k++) {
                float v = palette[3 * c + k] * tint[k] * f * (l > 0 || cast_full ? cast[k] : 1.0f);
                if (add != NULL) v += add[k];   /* port (`lamp`): a coloured lamp's light, added to what the surface has (never darkens) */
                want[k] = fminf(v, 255.0f) * shown[k];
            }
            out[l][c] = (uint8_t)candidates_nearest(&cand, want, hue);
        }
    }
}

void modern_light_tables_cast(const uint8_t palette[768], const float tint[3], const float cast[3], uint8_t out[MODERN_FOG_LEVELS][256])
{
    light_tables(palette, tint, cast, 0, NULL, BY_DISTANCE, AS_IT_IS, out);
}

void modern_light_tables_add(const uint8_t palette[768], const float tint[3], const float add[3], uint8_t out[MODERN_FOG_LEVELS][256])
{
    static const float neutral[3] = { 1, 1, 1 };
    light_tables(palette, tint, neutral, 0, add, BY_DISTANCE, AS_IT_IS, out);
}

void modern_tunnel_tables(const uint8_t palette[768], const float tint[3], const float cast[3], float min_light, uint8_t out[MODERN_FOG_LEVELS][256])
{
    const float mean = (tint[0] + tint[1] + tint[2]) / 3.0f, m = mean > min_light ? mean : min_light, grey[3] = { m, m, m };
    light_tables(palette, grey, cast, 1, NULL, BY_DISTANCE, AS_IT_IS, out);
}

void modern_tunnel_tables_add(const uint8_t palette[768], const float tint[3], const float cast[3], float min_light, const float add[3], uint8_t out[MODERN_FOG_LEVELS][256])
{
    const float mean = (tint[0] + tint[1] + tint[2]) / 3.0f, m = mean > min_light ? mean : min_light, grey[3] = { m, m, m };
    light_tables(palette, grey, cast, 1, add, BY_DISTANCE, AS_IT_IS, out);
}

/* the 4x4 ordered dither's thresholds, (BAYER + 0.5) / 16 by (y & 3, x & 3) */
static const float BAYER[4][4] = {
    { 0.5f / 16, 8.5f / 16, 2.5f / 16, 10.5f / 16 },
    { 12.5f / 16, 4.5f / 16, 14.5f / 16, 6.5f / 16 },
    { 3.5f / 16, 11.5f / 16, 1.5f / 16, 9.5f / 16 },
    { 15.5f / 16, 7.5f / 16, 13.5f / 16, 5.5f / 16 },
};

/* the depth the line from fog_start to fog_end would reach the exponential curve's fraction at: the curve in the line's terms,
 * so the rest of the fog is one code (z itself when the style has no curve or before the fog starts) */
static inline float fog_depth(float z)
{
    if (style.fog_exp <= 0 || z <= style.fog_start) return z;
    const float u = (z - style.fog_start) / style.fog_exp * (FOG_TABLE / FOG_TABLE_U);   /* in table steps */
    float t;
    if (u >= (float)FOG_TABLE) t = style.fog_cap * fog_table[FOG_TABLE];
    else if (u >= 0.0f) {
        const int i = (int)u;
        t = style.fog_cap * (fog_table[i] + (fog_table[i + 1] - fog_table[i]) * (u - (float)i));
    } else return z;   /* NaN stays NaN */
    return style.fog_start + t * (style.fog_end - style.fog_start);
}

float modern_road_fog_depth(float z) { return fog_depth(z); }

/* the fog's level at camera depth z for pixel x, y: between two levels a dither of both, so no bands */
static int fog_level(float z, int x, int y)
{
    z = fog_depth(z);
    const float t = fminf(fmaxf((z - style.fog_start) / (style.fog_end - style.fog_start), -1), 2);
    const int l = (int)floorf(t * (MODERN_FOG_LEVELS - 1) + BAYER[y & 3][x & 3]);
    return l < 0 ? 0 : l >= MODERN_FOG_LEVELS ? MODERN_FOG_LEVELS - 1 : l;
}

/* port (baked light): the level of a pixel whose interpolated darkness is d, a dither between two levels as the fog's */
static int dark_level(float d, int x, int y)
{
    const float f = d + BAYER[y & 3][x & 3];
    /* a darkness out of the int range (or NaN: a pixel extrapolated past the polygon toward the camera, lz * r with r = 1 / IZ_MIN) is level 0, as dark_levels' truncating convert
     * gives it (the lowest int): the float to int cast was undefined here, and gave another level on other CPUs */
    if (!(f > -2147483648.0f && f < 2147483648.0f)) return 0;
    const int l = (int)floorf(f);
    return l < 0 ? 0 : l >= MODERN_FOG_LEVELS ? MODERN_FOG_LEVELS - 1 : l;
}

/* port (lamp_pool_tint): whether the pixel takes the warm tables, by its interpolated heat (0..1) against the same ordered dither: a pool's warmth fades in with the
 * lamp's class at the corners, no polygon of its own class */
static int warm_pixel(float h, int x, int y) { return h + BAYER[y & 3][x & 3] >= 1.0f; }

/* whether a pixel of a cell drawn over another is drawn: by the generated sky's blue noise, fixed to the screen. An ordered pattern reads as a chequer where the two textures differ */
static int mix_pixel(float m, int x, int y) { return m + ((float)SCATTER[y & 63][x & 63] + 0.5f) / 256.0f >= 1.0f; }

/* The tables a pixel of heat h is drawn through: the lit ones; `warm` (one block) where the dither says; or, with `steps`, the block of the step h rounds to (1..steps; 0 the lit tables):
 * the pool grades in `steps` even steps with nothing random or ordered between them. */
static inline const uint8_t (*warm_pick(const uint8_t (*lit)[256], const uint8_t (*warm)[256], int steps, float h, int x, int y))[256]
{
    if (warm == NULL) return lit;
    if (steps == 0) return warm_pixel(h, x, y) ? warm : lit;
    float f = h * (float)steps + 0.5f;
    if (!(f >= 1.0f)) return lit;   /* NaN too; clamped in float, so no heat converts out of the int range */
    if (f > (float)steps) f = (float)steps;
    return warm + (size_t)((int)f - 1) * MODERN_FOG_LEVELS;
}

#if defined(__SSE2__) && !defined(__FMA__)
/* fog_level for the depths z of four pixels x .. x + 3 of row y: the same operations, a lane each */
static inline __m128i fog_levels_line(__m128 z, int x, int y, const float fog_start, const float fog_span)
{
    const __m128 t = _mm_min_ps(_mm_max_ps(_mm_div_ps(_mm_sub_ps(z, _mm_set1_ps(fog_start)), _mm_set1_ps(fog_span)),
                                           _mm_set1_ps(-1)),
                                _mm_set1_ps(2));
    const float *b = BAYER[y & 3];
    const __m128 f = _mm_add_ps(_mm_mul_ps(t, _mm_set1_ps(MODERN_FOG_LEVELS - 1)),
                                _mm_setr_ps(b[x & 3], b[(x + 1) & 3], b[(x + 2) & 3], b[(x + 3) & 3]));
    __m128i l = _mm_cvttps_epi32(f);   /* floor: the truncation, one less where f was below it */
    l = _mm_add_epi32(l, _mm_castps_si128(_mm_cmplt_ps(f, _mm_cvtepi32_ps(l))));
    const __m128i top = _mm_set1_epi32(MODERN_FOG_LEVELS - 1);
    l = _mm_andnot_si128(_mm_cmplt_epi32(l, _mm_setzero_si128()), l);
    const __m128i over = _mm_cmpgt_epi32(l, top);
    return _mm_or_si128(_mm_and_si128(over, top), _mm_andnot_si128(over, l));
}

/* dark_level for the darkness d of four pixels x .. x + 3 of row y: the same operations, a lane each */
static inline __m128i dark_levels(__m128 d, int x, int y)
{
    const float *b = BAYER[y & 3];
    const __m128 f = _mm_add_ps(d, _mm_setr_ps(b[x & 3], b[(x + 1) & 3], b[(x + 2) & 3], b[(x + 3) & 3]));
    __m128i l = _mm_cvttps_epi32(f);   /* floor: the truncation, one less where f was below it */
    l = _mm_add_epi32(l, _mm_castps_si128(_mm_cmplt_ps(f, _mm_cvtepi32_ps(l))));
    const __m128i top = _mm_set1_epi32(MODERN_FOG_LEVELS - 1);
    l = _mm_andnot_si128(_mm_cmplt_epi32(l, _mm_setzero_si128()), l);
    const __m128i over = _mm_cmpgt_epi32(l, top);
    return _mm_or_si128(_mm_and_si128(over, top), _mm_andnot_si128(over, l));
}

static inline __m128i fog_levels(__m128 z, int x, int y, const float fog_start, const float fog_span)
{
    /* port (perf): four depths at or before the fog's start are level 0 whatever the dither: fog_depth gives z itself there, t = (z - start) / span is not above 0 (span > 0), so
     * t * (levels - 1) + bayer is below 1 (bayer < 1): the floor is 0 or less, and a level below 0 is 0. A NaN depth is not "at or before": it takes the path below. */
    if (fog_span > 0.0f && _mm_movemask_ps(_mm_cmple_ps(z, _mm_set1_ps(fog_start))) == 0xF) return _mm_setzero_si128();
    if (style.fog_exp > 0) {   /* the curve a lane at a time, then the line's levels */
        /* the curve's four depths together: a lane that is not in the table's range (before the fog, past it, NaN) takes the scalar path */
        const __m128 u = _mm_mul_ps(_mm_sub_ps(z, _mm_set1_ps(style.fog_start)), _mm_set1_ps((FOG_TABLE / FOG_TABLE_U) / style.fog_exp));
        if (_mm_movemask_ps(_mm_and_ps(_mm_cmpgt_ps(u, _mm_setzero_ps()), _mm_cmplt_ps(u, _mm_set1_ps((float)FOG_TABLE)))) == 0xF) {
            const __m128i ix = _mm_cvttps_epi32(u);
            const __m128 fr = _mm_sub_ps(u, _mm_cvtepi32_ps(ix));
            int i[4];
            _mm_storeu_si128((__m128i *)i, ix);
            const __m128 lo = _mm_setr_ps(fog_table[i[0]], fog_table[i[1]], fog_table[i[2]], fog_table[i[3]]);
            const __m128 hi = _mm_setr_ps(fog_table[i[0] + 1], fog_table[i[1] + 1], fog_table[i[2] + 1], fog_table[i[3] + 1]);
            const __m128 t = _mm_mul_ps(_mm_set1_ps(style.fog_cap), _mm_add_ps(lo, _mm_mul_ps(_mm_sub_ps(hi, lo), fr)));
            z = _mm_add_ps(_mm_set1_ps(style.fog_start), _mm_mul_ps(t, _mm_set1_ps(style.fog_end - style.fog_start)));
        } else {
            float d[4];
            _mm_storeu_ps(d, z);
            for (int j = 0; j < 4; j++) d[j] = fog_depth(d[j]);
            z = _mm_loadu_ps(d);
        }
    }
    return fog_levels_line(z, x, y, fog_start, fog_span);
}
#endif

void modern_road_fog_levels(const float z[4], int x, int y, int out[4])
{
#if defined(__SSE2__) && !defined(__FMA__)
    _mm_storeu_si128((__m128i *)out, fog_levels(_mm_loadu_ps(z), x, y, style.fog_start, style.fog_end - style.fog_start));
#else
    for (int j = 0; j < 4; j++) out[j] = fog_level(z[j], x + j, y);
#endif
}

/* the filter's offsets in texels, by (x & 1) | (y & 1) << 1: the 2x2 ordered pattern, centred on 0 */
static const float FILTER[4][2] = { { -0.125f, -0.375f }, { 0.125f, 0.375f }, { 0.375f, 0.125f }, { -0.375f, -0.125f } };

static uint8_t texel(const Fill *fill, float u, float v)
{
    const FshEntry *t = fill->texture;
    u = fminf(fmaxf(u, fill->u_lo), fill->u_hi), v = fminf(fmaxf(v, fill->v_lo), fill->v_hi);
    int x = (int)floorf(u), y = (int)floorf(v);
    x = x < 0 ? 0 : x >= t->width ? t->width - 1 : x;
    y = y < 0 ? 0 : y >= t->height ? t->height - 1 : y;
    return t->payload[(size_t)y * t->width + x];
}

#if defined(__SSE2__) && !defined(__FMA__)
/* texel's addressing for the texels of four pixels at once: the same clamps, floors and bounds, a lane each (fmaxf and
 * fminf as _mm_max_ps / _mm_min_ps with the polygon's limit second: a NaN u comes out as the limit, as fmaxf gives) */
static inline void texel_offsets(const Fill *fill, __m128 u, __m128 v, size_t at[4])
{
    const FshEntry *t = fill->texture;
    u = _mm_min_ps(_mm_max_ps(u, _mm_set1_ps(fill->u_lo)), _mm_set1_ps(fill->u_hi));
    v = _mm_min_ps(_mm_max_ps(v, _mm_set1_ps(fill->v_lo)), _mm_set1_ps(fill->v_hi));
    /* floor(u) is the truncation wherever u >= 0, and a u below 0 is a texel below 0 either way: clamped to 0 */
    __m128i x = _mm_cvttps_epi32(u), y = _mm_cvttps_epi32(v);
    const __m128i w = _mm_set1_epi32(t->width), h = _mm_set1_epi32(t->height), one = _mm_set1_epi32(1);
    const __m128i xneg = _mm_cmplt_epi32(x, _mm_setzero_si128()), xhi = _mm_cmpgt_epi32(x, _mm_sub_epi32(w, one));
    const __m128i yneg = _mm_cmplt_epi32(y, _mm_setzero_si128()), yhi = _mm_cmpgt_epi32(y, _mm_sub_epi32(h, one));
    x = _mm_andnot_si128(xneg, _mm_or_si128(_mm_and_si128(xhi, _mm_sub_epi32(w, one)), _mm_andnot_si128(xhi, x)));
    y = _mm_andnot_si128(yneg, _mm_or_si128(_mm_and_si128(yhi, _mm_sub_epi32(h, one)), _mm_andnot_si128(yhi, y)));
    int32_t xs[4], ys[4];
    _mm_storeu_si128((__m128i *)xs, x), _mm_storeu_si128((__m128i *)ys, y);
    for (int j = 0; j < 4; j++) at[j] = (size_t)ys[j] * t->width + xs[j];
}
#endif

/* a barycentric weight along a row: w(px) = step * px + at; `lo`..`hi` narrowed to the pixel centres where it is
 * not below -SPAN_SLACK (the slack keeps shared edges covered by both triangles: no cracks); 0 when none are */
static const float SPAN_SLACK = 1e-5f;
/* a polygon's outer edges reach this much of a pixel further out: a T junction (a strip's edge straight beside its
 * neighbours' bent through a point of a finer level) leaves a sliver under a pixel wide, which the exe's mapper rounds
 * over and the exact edges here would show as a broken line; under half a pixel, a polygon on pixel edges grows by none */
static const float EDGE_GROW = 0.45f;
/* 1 / z at the least: a pixel past an edge (EDGE_GROW) of a polygon seen nearly edge on extrapolates past its plane's
 * vanishing line, where 1 / z reaches 0 */
static const float IZ_MIN = 1e-9f;

static int narrow(float step, float at, float slack, float *lo, float *hi)
{
    const float bound = (-slack - at);
    if (step > 0) *lo = fmaxf(*lo, bound / step);
    else if (step < 0) *hi = fminf(*hi, bound / step);
    else if (at < -SPAN_SLACK) return 0;
    return *lo <= *hi;
}

/* the attribute planes: a value at a pixel centre is base + px * dx + py * dy */
typedef struct {
    float base, dx, dy;
} Plane;

static Plane plane(const float c[3][2], float a0, float a1, float a2)
{
    /* attribute = a2 + w0 (a0 - a2) + w1 (a1 - a2), with w = c[i][0] px + c[i][1] py + c[i][2] */
    const float d0 = a0 - a2, d1 = a1 - a2;
    return (Plane){ 0, c[0][0] * d0 + c[1][0] * d1, c[0][1] * d0 + c[1][1] * d1 };
}

/* one row's span: the pixels whose centres all three weights cover, its attributes stepped along it with one divide
 * per pixel for the perspective */
static void span(const QuadTarget *q, int y, int x0, int x1, const float w[3][3], const float slack[3], const Plane at[6],
                 const Fill *fill)
{
    const float py = y + 0.5f;
    float lo = x0 + 0.5f, hi = x1 + 0.5f;
    for (int i = 0; i < 3; i++)
        if (!narrow(w[i][0], w[i][1] * py + w[i][2], slack[i], &lo, &hi)) return;
    const int xs = (int)ceilf(lo - 0.5f), xe = (int)floorf(hi - 0.5f);
    if (xs > xe) return;
    uint8_t *row = q->pixels + (size_t)y * q->pitch;
    const float px = xs + 0.5f;
    const float iz = at[0].base + at[0].dx * px + at[0].dy * py, uz = at[1].base + at[1].dx * px + at[1].dy * py,
                vz = at[2].base + at[2].dx * px + at[2].dy * py;
    if (fill->texture == NULL) {
        if (style.fog == NULL) {
            memset(row + xs, fill->colour, (size_t)(xe - xs + 1));
            return;
        }
        int x = xs;
#if defined(__SSE2__) && !defined(__FMA__)
        for (; x + 3 <= xe; x += 4) {   /* four pixels at a time, as below */
            const __m128 k = _mm_add_ps(_mm_set1_ps((float)(x - xs)), _mm_setr_ps(0, 1, 2, 3));
            const __m128 z = _mm_div_ps(_mm_set1_ps(1.0f),
                                        _mm_max_ps(_mm_add_ps(_mm_set1_ps(iz), _mm_mul_ps(_mm_set1_ps(at[0].dx), k)),
                                                   _mm_set1_ps(IZ_MIN)));
            int32_t l[4];
            _mm_storeu_si128((__m128i *)l, fog_levels(z, x, y, style.fog_start, style.fog_end - style.fog_start));
            for (int j = 0; j < 4; j++) row[x + j] = style.fog[l[j]][fill->colour];
        }
#endif
        for (; x <= xe; x++)
            row[x] = style.fog[fog_level(1.0f / fmaxf(iz + at[0].dx * (float)(x - xs), IZ_MIN), x, y)][fill->colour];
        return;
    }
    /* the loop's inputs in locals: the stores to the row may alias the globals and the planes, which would reload them
     * for every pixel */
    const float izdx = at[0].dx, izdy = at[0].dy, udx = at[1].dx, udy = at[1].dy, vdx = at[2].dx, vdy = at[2].dy;
    const int filter = style.filter;
    const uint8_t (*fog)[256] = style.fog;
    const uint8_t (*lit)[256] = fill->lit;
    const float lz = at[3].base + at[3].dx * px + at[3].dy * py, lzdx = at[3].dx;
    const uint8_t (*warm)[256] = lit != NULL ? fill->warm : NULL;   /* port (lamp_pool_tint) */
    const int steps = fill->warm_steps;
    const float hz = at[4].base + at[4].dx * px + at[4].dy * py, hzdx = at[4].dx, heat_lo = fill->heat_lo, heat_hi = fill->heat_hi;
    const int mixed = fill->mix != NULL;
    const float mz = at[5].base + at[5].dx * px + at[5].dy * py, mzdx = at[5].dx;
    const Paint paint = fill->paint;   /* locals: the row's stores (chars) would make every pixel reload them */
    int x = xs;
#if defined(__SSE2__) && !defined(__FMA__)
    const uint8_t *const payload = fill->texture->payload;   /* only the four-pixel loop reads it: arm64 has no SSE2 */
    /* four pixels at a time through the perspective: the same IEEE operations in the same order, so the same floats
     * (no fused multiply-add on this target), then each lane's texel as below */
    const __m128 abs_mask = _mm_castsi128_ps(_mm_set1_epi32(0x7fffffff)), one = _mm_set1_ps(1.0f);
    for (; !mixed && x + 3 <= xe; x += 4) {   /* a mixed cell, a few pieces at a tunnel's mouth, is all tail */
        const __m128 k = _mm_add_ps(_mm_set1_ps((float)(x - xs)), _mm_setr_ps(0, 1, 2, 3));
        const __m128 rv = _mm_div_ps(one, _mm_max_ps(_mm_add_ps(_mm_set1_ps(iz), _mm_mul_ps(_mm_set1_ps(izdx), k)),
                                                     _mm_set1_ps(IZ_MIN)));
        __m128 uv = _mm_mul_ps(_mm_add_ps(_mm_set1_ps(uz), _mm_mul_ps(_mm_set1_ps(udx), k)), rv);
        __m128 vv = _mm_mul_ps(_mm_add_ps(_mm_set1_ps(vz), _mm_mul_ps(_mm_set1_ps(vdx), k)), rv);
        if (filter) {
            const __m128 izx = _mm_set1_ps(izdx), izy = _mm_set1_ps(izdy);
            const __m128 du_x = _mm_mul_ps(_mm_sub_ps(_mm_set1_ps(udx), _mm_mul_ps(uv, izx)), rv);
            const __m128 dv_x = _mm_mul_ps(_mm_sub_ps(_mm_set1_ps(vdx), _mm_mul_ps(vv, izx)), rv);
            const __m128 du_y = _mm_mul_ps(_mm_sub_ps(_mm_set1_ps(udy), _mm_mul_ps(uv, izy)), rv);
            const __m128 dv_y = _mm_mul_ps(_mm_sub_ps(_mm_set1_ps(vdy), _mm_mul_ps(vv, izy)), rv);
            const __m128 over = _mm_and_ps(
                _mm_and_ps(_mm_cmplt_ps(_mm_and_ps(du_x, abs_mask), one), _mm_cmplt_ps(_mm_and_ps(dv_x, abs_mask), one)),
                _mm_and_ps(_mm_cmplt_ps(_mm_and_ps(du_y, abs_mask), one), _mm_cmplt_ps(_mm_and_ps(dv_y, abs_mask), one)));
            const float *e = FILTER[(x & 1) | (y & 1) << 1], *o = FILTER[(~x & 1) | (y & 1) << 1];
            const __m128 ou = _mm_setr_ps(e[0], o[0], e[0], o[0]), ov = _mm_setr_ps(e[1], o[1], e[1], o[1]);
            uv = _mm_or_ps(_mm_and_ps(over, _mm_add_ps(uv, ou)), _mm_andnot_ps(over, uv));
            vv = _mm_or_ps(_mm_and_ps(over, _mm_add_ps(vv, ov)), _mm_andnot_ps(over, vv));
        }
        size_t at4[4];
        int32_t lv[4] = { 0 };
        texel_offsets(fill, uv, vv, at4);
        int32_t dl[4] = { 0 };
        float hl[4] = { 0 };
        if (fog != NULL)
            _mm_storeu_si128((__m128i *)lv, fog_levels(rv, x, y, style.fog_start, style.fog_end - style.fog_start));
        if (lit != NULL) {   /* (lz + lzdx k) r a lane each, as the scalar tail computes it */
            const __m128 kl = _mm_add_ps(_mm_set1_ps((float)(x - xs)), _mm_setr_ps(0, 1, 2, 3));
            _mm_storeu_si128((__m128i *)dl, dark_levels(_mm_mul_ps(_mm_add_ps(_mm_set1_ps(lz), _mm_mul_ps(_mm_set1_ps(lzdx), kl)), rv), x, y));
            if (warm != NULL)   /* the scalar tail's (hz + hzdx k) r within the corners' heat (max takes the bound for a NaN, as fmaxf) */
                _mm_storeu_ps(hl, _mm_min_ps(_mm_max_ps(_mm_mul_ps(_mm_add_ps(_mm_set1_ps(hz), _mm_mul_ps(_mm_set1_ps(hzdx), kl)), rv), _mm_set1_ps(heat_lo)),
                                             _mm_set1_ps(heat_hi)));
        }
        for (int j = 0; j < 4; j++) {
            uint8_t c = payload[at4[j]];
            if (fog != NULL && c < MAP_SHADE_TEXEL) c = fog[lv[j]][c];
            if (lit != NULL && c < MAP_SHADE_TEXEL) c = warm_pick(lit, warm, steps, hl[j], x + j, y)[dl[j]][c];
            paint_texel(&paint, &row[x + j], c);
        }
    }
#endif
    for (; x <= xe; x++) {
        const float k = (float)(x - xs), r = 1.0f / fmaxf(iz + izdx * k, IZ_MIN);
        if (mixed && !mix_pixel((mz + mzdx * k) * r, x, y)) continue;
        float u = (uz + udx * k) * r, v = (vz + vdx * k) * r;
        if (filter) {
            /* a texel's span across and down the screen at this pixel: the filter only where it is over a pixel */
            const float du_x = (udx - u * izdx) * r, dv_x = (vdx - v * izdx) * r;
            const float du_y = (udy - u * izdy) * r, dv_y = (vdy - v * izdy) * r;
            if (fabsf(du_x) < 1 && fabsf(dv_x) < 1 && fabsf(du_y) < 1 && fabsf(dv_y) < 1) {
                const float *o = FILTER[(x & 1) | (y & 1) << 1];
                u += o[0], v += o[1];
            }
        }
        uint8_t c = texel(fill, u, v);
        if (fog != NULL && c < MAP_SHADE_TEXEL) c = fog[fog_level(r, x, y)][c];
        if (lit != NULL && c < MAP_SHADE_TEXEL) c = warm_pick(lit, warm, steps, fminf(fmaxf((hz + hzdx * k) * r, heat_lo), heat_hi), x, y)[dark_level((lz + lzdx * k) * r, x, y)][c];
        paint_texel(&paint, &row[x], c);
    }
}

/* outer: bit i set when the edge opposite corner i is the polygon's own (not a diagonal of its fan) */
static void triangle(const QuadTarget *q, const Screen *p0, const Screen *p1, const Screen *p2, const Fill *fill,
                     unsigned outer)
{
    const float area = edge(p0, p1, p2->sx, p2->sy);
    if (fabsf(area) < 1e-6f) return;
    const float lo_x = fminf(p0->sx, fminf(p1->sx, p2->sx)) - 1, hi_x = fmaxf(p0->sx, fmaxf(p1->sx, p2->sx)) + 1;
    const float lo_y = fminf(p0->sy, fminf(p1->sy, p2->sy)) - 1, hi_y = fmaxf(p0->sy, fmaxf(p1->sy, p2->sy)) + 1;
    const int x0 = (int)fmaxf((float)q->clip_left, floorf(lo_x)), x1 = (int)fminf((float)q->clip_right - 1, ceilf(hi_x));
    const int y0 = (int)fmaxf((float)q->clip_top, floorf(lo_y)), y1 = (int)fminf((float)q->clip_bottom - 1, ceilf(hi_y));
    /* w0 = edge(p1, p2) / area, w1 = edge(p2, p0) / area as planes in px, py; w2 = 1 - w0 - w1 */
    const float inv = 1.0f / area;
    float w[3][3] = {
        { -(p2->sy - p1->sy) * inv, (p2->sx - p1->sx) * inv, 0 },
        { -(p0->sy - p2->sy) * inv, (p0->sx - p2->sx) * inv, 0 },
        { 0, 0, 0 }
    };
    w[0][2] = -(w[0][0] * p1->sx + w[0][1] * p1->sy);
    w[1][2] = -(w[1][0] * p2->sx + w[1][1] * p2->sy);
    for (int k = 0; k < 3; k++) w[2][k] = (k == 2 ? 1.0f : 0.0f) - w[0][k] - w[1][k];
    const float c[3][2] = { { w[0][0], w[0][1] }, { w[1][0], w[1][1] }, { 0, 0 } };
    Plane at[6] = { plane(c, p0->iz, p1->iz, p2->iz), plane(c, p0->uz, p1->uz, p2->uz),
                    plane(c, p0->vz, p1->vz, p2->vz), plane(c, p0->lz, p1->lz, p2->lz), plane(c, p0->hz, p1->hz, p2->hz),
                    plane(c, p0->mz, p1->mz, p2->mz) };
    const float a2[6] = { p2->iz, p2->uz, p2->vz, p2->lz, p2->hz, p2->mz }, a0[6] = { p0->iz, p0->uz, p0->vz, p0->lz, p0->hz, p0->mz },
                a1[6] = { p1->iz, p1->uz, p1->vz, p1->lz, p1->hz, p1->mz };
    for (int k = 0; k < 6; k++) at[k].base = a2[k] + w[0][2] * (a0[k] - a2[k]) + w[1][2] * (a1[k] - a2[k]);
    /* a shade texel darkens what is under it: drawn twice where two polygons meet, a dark seam; those keep their edges */
    const int grow = fill->texture == NULL || fill->paint.mode != MAP_SHADE;
    float slack[3];
    for (int i = 0; i < 3; i++)   /* a weight's distance from its edge is the weight over its gradient's length */
        slack[i] = SPAN_SLACK + (grow && (outer >> i & 1) ? EDGE_GROW * hypotf(w[i][0], w[i][1]) : 0);
    for (int y = y0; y <= y1; y++) span(q, y, x0, x1, w, slack, at, fill);
}

static void draw_clipped(const QuadTarget *q, const View *view, const int32_t uv[8], const int32_t *const cam[4],
                         int corners, const Fill *fill)
{
    Vert in[4], out[MAX_VERTS];
    for (int i = 0; i < corners; i++)
        in[i] = (Vert){ (float)cam[i][0], (float)cam[i][1], (float)cam[i][2], uv[2 * i] / 65536.0f,
                        uv[2 * i + 1] / 65536.0f, fill->lit != NULL ? fill->dark[i] : 0, fill->lit != NULL && fill->warm != NULL ? fill->heat[i] : 0, fill->mix != NULL ? fill->mix[i] : 0 };
    const int n = clip_near(in, corners, (float)view->near_z, out);
    if (n < 3) return;
    Screen s[MAX_VERTS];
    const float focal = (float)view->focal_x;  /* 00475eac scales both axes by focal_x's reciprocals */
    for (int i = 0; i < n; i++) {
        const float iz = 1.0f / out[i].z;
        s[i] = (Screen){ view->centre_x + out[i].x * focal * iz, view->centre_y - out[i].y * focal * iz, iz,
                         out[i].u * iz, out[i].v * iz, out[i].l * iz, out[i].h * iz, out[i].m * iz };
    }
    /* the fan's triangle i: its edge i..i+1 the polygon's, 0..i only for the first, i+1..0 only for the last */
    for (int i = 1; i + 1 < n; i++)
        triangle(q, &s[0], &s[i], &s[i + 1], fill, 1u | (i + 2 == n ? 2u : 0) | (i == 1 ? 4u : 0));
}

/* port (render bands): the three polygon draws recorded as their arguments and replayed over a band's rows (each row
 * is computed from absolute coordinates, so a narrowed clip is exact); the view is kept by pointer, the style is the
 * frame's */
static void keep(RasterCmd *c, const View *view, const int32_t uv[8], const int32_t *const cam[4], int corners)
{
    c->table = view, c->count = corners;
    memcpy(c->v, uv, 8 * sizeof *uv);
    for (int i = 0; i < corners; i++) memcpy(c->v + 8 + 3 * i, cam[i], 3 * sizeof *cam[i]);
    /* the rows it can touch, so a band that cannot see it skips its set-up too (the projection, the planes of each triangle): the corners' screen rows as draw_clipped takes them, a few rows
     * over (its own edges reach a pixel past, EDGE_GROW less); a polygon the near plane clips is left unbounded */
    float lo = 0, hi = 0;
    const float near_z = (float)view->near_z, focal = (float)view->focal_x;
    for (int i = 0; i < corners; i++) {
        const float z = (float)cam[i][2];
        if (!(z >= near_z) || !(z > 0.0f)) return;
        const float y = view->centre_y - (float)cam[i][1] * focal * (1.0f / z);
        if (i == 0 || y < lo) lo = y;
        if (i == 0 || y > hi) hi = y;
    }
    if (!(lo > -1.0e9f && hi < 1.0e9f)) return;
    c->top = (int32_t)floorf(lo) - 3, c->bottom = (int32_t)ceilf(hi) + 4;
}

static void cam_of(const RasterCmd *c, const int32_t *cam[4])
{
    for (int i = 0; i < 4; i++) cam[i] = c->v + 8 + 3 * i;
}

static void replay_cell(const RasterCmd *c, const QuadTarget *whole, int32_t top, int32_t bottom)
{
    QuadTarget band;
    const int32_t *cam[4];
    cam_of(c, cam);
    if (raster_narrow(whole, top, bottom, &band)) modern_road_cell(&band, c->table, c->texture, c->v, cam, (int)c->mode);
}

static void replay_polygon(const RasterCmd *c, const QuadTarget *whole, int32_t top, int32_t bottom)
{
    QuadTarget band;
    const int32_t *cam[4];
    cam_of(c, cam);
    if (raster_narrow(whole, top, bottom, &band))
        modern_polygon(&band, c->table, c->texture, c->v, cam, c->count, (MapMode)c->mode, c->shape);
}

static void replay_flat(const RasterCmd *c, const QuadTarget *whole, int32_t top, int32_t bottom)
{
    QuadTarget band;
    const int32_t *cam[4];
    cam_of(c, cam);
    if (raster_narrow(whole, top, bottom, &band)) modern_flat(&band, c->table, (uint8_t)c->colour, cam, c->count);
}

void modern_road_cell(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8],
                      const int32_t *const cam[4], int transparent)
{
    struct RasterRecorder *rec = raster_recorder_for(q);
    if (rec != NULL) {
        RasterCmd *c = raster_record_add(rec, q, replay_cell);
        c->texture = texture, c->mode = transparent;
        keep(c, view, uv, cam, 4);
        return;
    }
    Fill fill = { texture, { transparent ? MAP_TRANSPARENT : MAP_OPAQUE, NULL }, 0, 0, 0, 0, 0, NULL, { 0 }, NULL, { 0 }, 0, 0, 0, NULL };
    uv_box(&fill, uv, 4);
    draw_clipped(q, view, uv, cam, 4, &fill);
}

/* port (baked light): a road cell whose corners carry a darkness, drawn through `tables` a pixel at a time (replay_lit keeps
 * the four floats in the last four words of the command; a mixed cell's weights in its a..d, colour 1) */
static void replay_lit(const RasterCmd *c, const QuadTarget *whole, int32_t top, int32_t bottom)
{
    QuadTarget band;
    const int32_t *cam[4];
    float dark[4], heat[4];
    const uint8_t (*warm)[256];
    cam_of(c, cam);
    memcpy(dark, c->v + 20, sizeof dark);
    memcpy(heat, c->v + 24, sizeof heat);
    memcpy(&warm, c->v + 28, sizeof warm);
    const int32_t words[4] = { c->a, c->b, c->c, c->d };
    float mix[4];
    memcpy(mix, words, sizeof mix);
    if (raster_narrow(whole, top, bottom, &band))
        modern_road_cell_lit_mix(&band, c->table, c->texture, c->v, cam, (int)c->mode, (const uint8_t (*)[256])c->shape, dark, warm, warm != NULL ? heat : NULL, c->v[30], c->colour ? mix : NULL);
}

void modern_road_cell_lit(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8],
                          const int32_t *const cam[4], int transparent, const uint8_t (*tables)[256], const float dark[4])
{
    modern_road_cell_lit_warm(q, view, texture, uv, cam, transparent, tables, dark, NULL, NULL, 0);
}

void modern_road_cell_lit_warm(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8],
                               const int32_t *const cam[4], int transparent, const uint8_t (*tables)[256], const float dark[4],
                               const uint8_t (*warm)[256], const float heat[4], int steps)
{
    modern_road_cell_lit_mix(q, view, texture, uv, cam, transparent, tables, dark, warm, heat, steps, NULL);
}

void modern_road_cell_lit_mix(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8],
                              const int32_t *const cam[4], int transparent, const uint8_t (*tables)[256], const float dark[4],
                              const uint8_t (*warm)[256], const float heat[4], int steps, const float mix[4])
{
    if (warm == NULL || heat == NULL) warm = NULL, heat = NULL;
    else if (heat[0] <= 0 && heat[1] <= 0 && heat[2] <= 0 && heat[3] <= 0) warm = NULL, heat = NULL;   /* no warmth anywhere on it: the lit tables, as without the pool */
    struct RasterRecorder *rec = raster_recorder_for(q);
    if (rec != NULL) {
        RasterCmd *c = raster_record_add(rec, q, replay_lit);
        c->texture = texture, c->mode = transparent, c->shape = (const uint8_t *)tables;
        keep(c, view, uv, cam, 4);
        memcpy(c->v + 20, dark, 4 * sizeof *dark);
        if (warm != NULL) memcpy(c->v + 24, heat, 4 * sizeof *heat);
        else memset(c->v + 24, 0, 4 * sizeof *heat);
        memcpy(c->v + 28, &warm, sizeof warm);
        c->v[30] = warm != NULL ? steps : 0;
        int32_t words[4] = { 0 };
        if (mix != NULL) memcpy(words, mix, sizeof words);
        c->colour = mix != NULL, c->a = words[0], c->b = words[1], c->c = words[2], c->d = words[3];
        return;
    }
    Fill fill = { texture, { transparent ? MAP_TRANSPARENT : MAP_OPAQUE, NULL }, 0, 0, 0, 0, 0, tables,
                  { dark[0], dark[1], dark[2], dark[3] }, warm, { 0 }, warm != NULL ? steps : 0, 0, 0, mix };
    if (warm != NULL) {
        memcpy(fill.heat, heat, sizeof fill.heat);
        fill.heat_lo = fminf(fminf(heat[0], heat[1]), fminf(heat[2], heat[3]));
        fill.heat_hi = fmaxf(fmaxf(heat[0], heat[1]), fmaxf(heat[2], heat[3]));
    }
    uv_box(&fill, uv, 4);
    draw_clipped(q, view, uv, cam, 4, &fill);
}

void modern_polygon(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8],
                    const int32_t *const cam[4], int corners, MapMode mode, const uint8_t *shade)
{
    if (texture == NULL || (corners != 3 && corners != 4)) return;
    Fill fill = { texture, { mode, shade }, 0, 0, 0, 0, 0, NULL, { 0 }, NULL, { 0 }, 0, 0, 0, NULL };
    if (!paint_valid(&fill.paint)) return;
    struct RasterRecorder *rec = raster_recorder_for(q);
    if (rec != NULL) {
        RasterCmd *c = raster_record_add(rec, q, replay_polygon);
        c->texture = texture, c->mode = mode, c->shape = shade;
        keep(c, view, uv, cam, corners);
        return;
    }
    uv_box(&fill, uv, corners);
    draw_clipped(q, view, uv, cam, corners, &fill);
}

void modern_flat(const QuadTarget *q, const View *view, uint8_t colour, const int32_t *const cam[4], int corners)
{
    if (corners != 3 && corners != 4) return;
    const int32_t uv[8] = { 0 };
    struct RasterRecorder *rec = raster_recorder_for(q);
    if (rec != NULL) {
        RasterCmd *c = raster_record_add(rec, q, replay_flat);
        c->colour = colour;
        keep(c, view, uv, cam, corners);
        return;
    }
    const Fill fill = { NULL, { MAP_OPAQUE, NULL }, colour, 0, 0, 0, 0, NULL, { 0 }, NULL, { 0 }, 0, 0, 0, NULL };
    draw_clipped(q, view, uv, cam, corners, &fill);
}

void modern_light_tables_add_hue(const uint8_t palette[768], const float tint[3], const float add[3], uint8_t out[MODERN_FOG_LEVELS][256])
{
    static const float neutral[3] = { 1, 1, 1 };
    light_tables(palette, tint, neutral, 0, add, LAMP_HUE, AS_IT_IS, out);
}

void modern_tunnel_tables_add_hue(const uint8_t palette[768], const float tint[3], const float cast[3], float min_light, const float add[3], uint8_t out[MODERN_FOG_LEVELS][256])
{
    const float mean = (tint[0] + tint[1] + tint[2]) / 3.0f, m = mean > min_light ? mean : min_light, grey[3] = { m, m, m };
    light_tables(palette, grey, cast, 1, add, LAMP_HUE, AS_IT_IS, out);
}

void modern_tunnel_tables_hue(const uint8_t palette[768], const float tint[3], const float cast[3], const float shown[3], uint8_t out[MODERN_FOG_LEVELS][256])
{
    light_tables(palette, tint, cast, CAST_AT_FULL, NULL, SHOWN_HUE, shown, out);
}

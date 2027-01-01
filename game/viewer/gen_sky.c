#include "viewer/gen_sky.h"
#include "sys/palette.h"
#include "viewer/gen_sky_noise.h"
#include "game/race/weather.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

/* by the hour: the sky at the horizon and at the top, and its clouds */
static const uint8_t LOW[GEN_SKY_HOURS][3] = { { 236, 184, 160 }, { 180, 208, 236 }, { 250, 116, 40 }, { 30, 40, 70 } };
static const uint8_t TOP[GEN_SKY_HOURS][3] = { { 78, 104, 166 }, { 60, 105, 200 }, { 72, 52, 112 }, { 4, 6, 18 } };
static const uint8_t CLOUD[GEN_SKY_HOURS][3] = { { 250, 214, 204 }, { 246, 248, 252 }, { 252, 152, 112 }, { 44, 52, 74 } };
static const uint8_t SUN[GEN_SKY_HOURS][3] = { { 255, 224, 184 }, { 255, 250, 220 }, { 255, 212, 110 }, { 200, 210, 230 } };
static const uint8_t GROUND[GEN_SKY_HOURS][3] = { { 76, 68, 76 }, { 96, 100, 84 }, { 66, 48, 34 }, { 14, 16, 20 } };
static const uint8_t STAR[3] = { 190, 195, 210 };

void gen_sky_colour(GenSkyHour hour, float t, uint8_t rgb[3])
{
    const float k = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    for (int c = 0; c < 3; c++) rgb[c] = (uint8_t)((float)LOW[hour][c] + (float)(TOP[hour][c] - LOW[hour][c]) * k + 0.5f);
}

static const GenSkyHourMood *hour_mood(const GenSkyShot *s) { return s->mood != NULL ? s->mood->hour[s->hour] : NULL; }

/* gen_sky_colour, in the track's mood when it has one for the hour */
static void sky_colour(const GenSkyShot *s, float t, uint8_t rgb[3])
{
    const GenSkyHourMood *const m = hour_mood(s);
    if (m == NULL) { gen_sky_colour(s->hour, t, rgb); return; }
    const float k = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    for (int c = 0; c < 3; c++) rgb[c] = (uint8_t)((float)m->sky[0][c] + (float)(m->sky[1][c] - m->sky[0][c]) * k + 0.5f);
}

void gen_sky_cloud_colour(GenSkyHour hour, uint8_t rgb[3]) { memcpy(rgb, CLOUD[hour], 3); }

void gen_sky_sun_colour(GenSkyHour hour, uint8_t rgb[3]) { memcpy(rgb, SUN[hour], 3); }

void gen_sky_ground_colour(GenSkyHour hour, uint8_t rgb[3]) { memcpy(rgb, GROUND[hour], 3); }

enum { OCTAVES = 5, COARSE = 8, FINE = COARSE << (OCTAVES - 1) };

/* value noise in five octaves, each a whole number of cells across, so the picture tiles */
void gen_sky_clouds(GenSkyHour hour, uint8_t *cover)
{
    static float grid[OCTAVES][FINE * FINE];
    uint32_t n = 2463534242u + (uint32_t)hour * 2654435761u;
    for (int o = 0; o < OCTAVES; o++)
        for (int i = 0; i < FINE * FINE; i++) n ^= n << 13, n ^= n >> 17, n ^= n << 5, grid[o][i] = (float)(n & 0xFFFF) / 65535.0f;
    for (int y = 0; y < GEN_SKY_CLOUD_SIDE; y++)
        for (int x = 0; x < GEN_SKY_CLOUD_SIDE; x++) {
            float sum = 0.0f, amp = 0.5f;
            for (int o = 0; o < OCTAVES; o++, amp *= 0.55f) {
                const int cells = COARSE << o;
                const float fx = (float)x * (float)cells / GEN_SKY_CLOUD_SIDE, fy = (float)y * (float)cells / GEN_SKY_CLOUD_SIDE;
                const int ix = (int)fx, iy = (int)fy;
                float tx = fx - (float)ix, ty = fy - (float)iy;
                tx = tx * tx * (3 - 2 * tx), ty = ty * ty * (3 - 2 * ty);
                const float *const g = grid[o], *const up = g + (size_t)(iy % cells) * FINE, *const down = g + (size_t)((iy + 1) % cells) * FINE;
                const float a = up[ix % cells], b = up[(ix + 1) % cells], c = down[ix % cells], d = down[(ix + 1) % cells];
                sum += amp * ((a + (b - a) * tx) * (1 - ty) + (c + (d - c) * tx) * ty);
            }
            const float k = (sum - 0.56f) / 0.22f;
            cover[(size_t)y * GEN_SKY_CLOUD_SIDE + x] = (uint8_t)(k <= 0 ? 0 : k >= 1 ? 255 : 255 * k * k * (3 - 2 * k));
        }
}

int gen_sky_disc(int dx, int dy, int r)
{
    enum { SUB = 4 };   /* samples a side in the pixel, in eighths of it */
    const long radius = 2L * SUB * r;
    int inside = 0;
    for (int j = 0; j < SUB; j++)
        for (int i = 0; i < SUB; i++) {
            const long x = 2L * SUB * dx - SUB + 2 * i + 1, y = 2L * SUB * dy - SUB + 2 * j + 1;
            inside += x * x + y * y <= radius * radius;
        }
    return (inside * 255 + SUB * SUB / 2) / (SUB * SUB);
}

void gen_sky_sun_way(float azimuth, float elevation, int32_t way[3])
{
    const float flat = cosf(elevation) * (float)(1 << 20);
    way[0] = (int32_t)lrintf(flat * cosf(azimuth));
    way[1] = (int32_t)lrintf(sinf(elevation) * (float)(1 << 20));
    way[2] = (int32_t)lrintf(flat * sinf(azimuth));
}

void gen_sky_hue(const uint8_t today[3], const uint8_t ref[3], uint8_t out[3])
{
    const int light = 77 * today[0] + 150 * today[1] + 29 * today[2], of = 77 * ref[0] + 150 * ref[1] + 29 * ref[2];
    for (int k = 0; k < 3; k++) {
        const int v = of > 0 ? (ref[k] * light + of / 2) / of : today[k];
        out[k] = (uint8_t)(v > 255 ? 255 : v);
    }
}

void gen_sky_warm_grey(GenSkyHour hour, const uint8_t today[3], const uint8_t ref[3], uint8_t out[3])
{
    /* what the race's light does to each channel at these hours, undone: measured on the screen */
    static const float DAWN[3] = { 0.985f, 0.77f, 1.60f }, DUSK[3] = { 0.80f, 1.02f, 1.13f };
    uint8_t hued[3];
    gen_sky_hue(today, ref, hued);
    const float grey = (float)(77 * hued[0] + 150 * hued[1] + 29 * hued[2]) / 256.0f;
    for (int k = 0; k < 3; k++) {
        const float v = (grey + ((float)hued[k] - grey) / 3.0f) * (hour == GEN_SKY_DUSK ? DUSK : DAWN)[k];
        out[k] = (uint8_t)(v > 255.0f ? 255.0f : v + 0.5f);
    }
}

static uint32_t xrgb(const float c[3], float dither)
{
    uint32_t word = 0;
    for (int i = 0; i < 3; i++) {
        const int v = (int)(c[i] + dither);
        word = word << 8 | (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
    return word;
}

static float deck_at(const uint8_t *deck, float u, float v)
{
    const int iu = (int)floorf(u), iv = (int)floorf(v), side = GEN_SKY_CLOUD_SIDE - 1;
    const float tu = u - (float)iu, tv = v - (float)iv;
    const uint8_t *const up = deck + (size_t)(iv & side) * GEN_SKY_CLOUD_SIDE, *const down = deck + (size_t)((iv + 1) & side) * GEN_SKY_CLOUD_SIDE;
    const float a = (float)up[iu & side] + (float)(up[(iu + 1) & side] - up[iu & side]) * tu;
    const float b = (float)down[iu & side] + (float)(down[(iu + 1) & side] - down[iu & side]) * tu;
    return (a + (b - a) * tv) / 255.0f;
}

static float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

/* the side of the sky's blocks: 240 rows at 1x, 480 at 2x and 3x */
static int block_of(int height) { return height >= 960 ? height / 480 : height >= 480 ? height / 240 : 1; }

static float smooth_step(float lo, float hi, float x)
{
    const float k = x <= lo ? 0 : x >= hi ? 1 : (x - lo) / (hi - lo);
    return k * k * (3 - 2 * k);
}

/* broad soft banks: the layer's brightness at a point of its plane, about 0..1, its darker undersides and the lit tops; (du, dv) points higher on screen */
static float layer(const uint8_t *deck, float u, float v, float du, float dv)
{
    const float wu = (deck_at(deck, u * 0.5f + 171, v * 0.5f + 63) - 0.5f) * 90, wv = (deck_at(deck, u * 0.5f + 11, v * 0.5f + 301) - 0.5f) * 90;
    u += wu, v += wv;
    const float d = deck_at(deck, u, v), higher = deck_at(deck, u + du, v + dv);
    const float body = smooth_step(0.30f, 0.72f, d);
    return 0.78f - 0.62f * body - 1.3f * (higher > d ? higher - d : 0) + 0.45f * (d > higher ? d - higher : 0);
}

#if defined(__clang__) || __GNUC__ >= 9   /* __builtin_convertvector: GCC 9 on; older ones (the handheld package's GCC 8) go one by one */
/* four points of the layer at once (SSE2, NEON): the same operations in the same order as `layer`, so the same words. The reads of the deck stay one by one. */
typedef float Four __attribute__((vector_size(16)));
typedef int32_t FourI __attribute__((vector_size(16)));

static inline Four four_keep(Four v, FourI mask) { return (Four)((FourI)v & mask); }

static inline Four deck_at4(const uint8_t *deck, Four u, Four v)
{
    FourI iu = __builtin_convertvector(u, FourI), iv = __builtin_convertvector(v, FourI);   /* floorf: cut, then one less where that went up */
    iu += __builtin_convertvector(iu, Four) > u, iv += __builtin_convertvector(iv, Four) > v;
    const int side = GEN_SKY_CLOUD_SIDE - 1;
    const Four tu = u - __builtin_convertvector(iu, Four), tv = v - __builtin_convertvector(iv, Four);
    FourI a0, a1, b0, b1;
    for (int k = 0; k < 4; k++) {
        const uint8_t *const up = deck + (size_t)(iv[k] & side) * GEN_SKY_CLOUD_SIDE, *const down = deck + (size_t)((iv[k] + 1) & side) * GEN_SKY_CLOUD_SIDE;
        a0[k] = up[iu[k] & side], a1[k] = up[(iu[k] + 1) & side], b0[k] = down[iu[k] & side], b1[k] = down[(iu[k] + 1) & side];
    }
    const Four a = __builtin_convertvector(a0, Four) + __builtin_convertvector(a1 - a0, Four) * tu;
    const Four b = __builtin_convertvector(b0, Four) + __builtin_convertvector(b1 - b0, Four) * tu;
    return (a + (b - a) * tv) / 255.0f;
}

static void layer4(const uint8_t *deck, const float *pu, const float *pv, const float *pdu, const float *pdv, float *out)
{
    Four u, v, du, dv;
    memcpy(&u, pu, sizeof u), memcpy(&v, pv, sizeof v), memcpy(&du, pdu, sizeof du), memcpy(&dv, pdv, sizeof dv);
    const Four wu = (deck_at4(deck, u * 0.5f + 171.0f, v * 0.5f + 63.0f) - 0.5f) * 90.0f, wv = (deck_at4(deck, u * 0.5f + 11.0f, v * 0.5f + 301.0f) - 0.5f) * 90.0f;
    u += wu, v += wv;
    const Four d = deck_at4(deck, u, v), higher = deck_at4(deck, u + du, v + dv);
    Four k = (d - 0.30f) / (0.72f - 0.30f);   /* smooth_step(0.30, 0.72, d) */
    const Four one = { 1.0f, 1.0f, 1.0f, 1.0f };
    const FourI under = d <= 0.30f, over = d >= 0.72f;
    k = (Four)(((FourI)k & ~(under | over)) | ((FourI)one & over));
    const Four body = k * k * (3.0f - 2.0f * k);
    const Four tone = 0.78f - 0.62f * body - 1.3f * four_keep(higher - d, higher > d) + 0.45f * four_keep(d - higher, d > higher);
    memcpy(out, &tone, sizeof tone);
}
#else
static void layer4(const uint8_t *deck, const float *u, const float *v, const float *du, const float *dv, float *out)
{
    for (int k = 0; k < 4; k++) out[k] = layer(deck, u[k], v[k], du[k], dv[k]);
}
#endif

enum { DECK_OCTAVES = 5, DECK_COARSE = 4, DECK_FINE = DECK_COARSE << (DECK_OCTAVES - 1), DECK_LOOK = 14 };

void gen_sky_deck(GenSkyDeck *deck, const uint8_t *cover)
{
    static float grid[DECK_OCTAVES][DECK_FINE * DECK_FINE], sum[GEN_SKY_CLOUD_SIDE * GEN_SKY_CLOUD_SIDE];
    uint32_t n = 88675123u;
    for (int o = 0; o < DECK_OCTAVES; o++)
        for (int i = 0; i < DECK_FINE * DECK_FINE; i++) n ^= n << 13, n ^= n >> 17, n ^= n << 5, grid[o][i] = (float)(n & 0xFFFF) / 65535.0f;
    float lo = 9, hi = -9;
    for (int y = 0; y < GEN_SKY_CLOUD_SIDE; y++)
        for (int x = 0; x < GEN_SKY_CLOUD_SIDE; x++) {
            float all = 0, amp = 0.5f;
            for (int o = 0; o < DECK_OCTAVES; o++, amp *= 0.5f) {
                const int cells = DECK_COARSE << o;
                const float fx = (float)x * (float)cells / GEN_SKY_CLOUD_SIDE, fy = (float)y * (float)cells / GEN_SKY_CLOUD_SIDE;
                const int ix = (int)fx, iy = (int)fy;
                float tx = fx - (float)ix, ty = fy - (float)iy;
                tx = tx * tx * (3 - 2 * tx), ty = ty * ty * (3 - 2 * ty);
                const float *const g = grid[o], *const up = g + (size_t)(iy % cells) * DECK_FINE, *const down = g + (size_t)((iy + 1) % cells) * DECK_FINE;
                const float a = up[ix % cells], b = up[(ix + 1) % cells], c = down[ix % cells], d = down[(ix + 1) % cells];
                all += amp * ((a + (b - a) * tx) * (1 - ty) + (c + (d - c) * tx) * ty);
            }
            sum[y * GEN_SKY_CLOUD_SIDE + x] = all;
            lo = all < lo ? all : lo, hi = all > hi ? all : hi;
        }
    for (int i = 0; i < GEN_SKY_CLOUD_SIDE * GEN_SKY_CLOUD_SIDE; i++) deck->v[i] = (uint8_t)(255.0f * (sum[i] - lo) / (hi - lo) + 0.5f);
    double tone = 0, level = 0;
    int count = 0;
    for (int v = 0; v < GEN_SKY_CLOUD_SIDE; v += 3)
        for (int u = 0; u < GEN_SKY_CLOUD_SIDE; u += 3, count++) {
            tone += layer(deck->v, (float)u, (float)v, 0, -DECK_LOOK);
            level += cover[(size_t)v * GEN_SKY_CLOUD_SIDE + u];
        }
    deck->mean = (float)(tone / count), deck->level = (float)(level / count / 255.0);
}

static float heading_of(const GenSkyShot *s)
{
    const int32_t turn = (int32_t)((uint32_t)s->yaw << 8) >> 8;
    return (float)turn * 6.2831853f / 16777216.0f;
}

static GenSkyColumn column_at(int width, float focal, float heading, int x)
{
    const float angle = atanf(((float)x - (float)width / 2) / focal) + heading;
    return (GenSkyColumn){ cosf(angle), sinf(angle) };
}

void gen_sky_columns(const GenSkyShot *shot, GenSkyColumn *out)
{
    const float focal = shot->focal, heading = heading_of(shot);
    for (int x = 0; x < shot->width; x++) out[x] = column_at(shot->width, focal, heading, x);
}

/* rain, snow, storm and fog: the weather's colour at the horizon, no sun, no stars; drifting clouds over it, the storm's heavier, the fog's sky almost plain */
static void overcast_row(const GenSkyShot *s, uint32_t *row, int y, int step)
{
    const int w = s->width, up = s->line - y;
    const float focal = s->focal, heading = heading_of(s);
    float t = (float)up / (float)(s->height * 9 / 16);
    t = t > 1.0f ? 1.0f : t;
    const float distance = focal / ((float)up + 0.17f * focal) * 80.0f;
    const float near_horizon = up >= s->height / 10 ? 1.0f : (float)up / (float)(s->height / 10);
    const float darkening = near_horizon * (s->deck->level * 0.44f - 0.14f - 0.20f * t);
    const float contrast = s->weather == WEATHER_STORM ? 1.6f : 1.0f;
    float tones[4], banks[4];
    for (int x = 0; x < w; x += step) {
        const int lane = x / step % 4;
        if (lane == 0) {   /* the next four blocks' clouds */
            float u[4], v[4], du[4], dv[4], bu[4], bv[4];
            for (int k = 0; k < 4; k++) {
                const int at = x + k * step < w ? x + k * step : x;
                const GenSkyColumn column = s->columns != NULL ? s->columns[at] : column_at(w, focal, heading, at);
                const float ca = column.ca, sa = column.sa;
                u[k] = ca * distance + s->drift, v[k] = sa * distance, du[k] = -ca * DECK_LOOK, dv[k] = -sa * DECK_LOOK;
                bu[k] = ca * distance * 0.35f + s->drift * 0.35f + 137.0f, bv[k] = sa * distance * 0.35f + 59.0f;
            }
            layer4(s->deck->v, u, v, du, dv, tones);
            if (s->weather == WEATHER_STORM) layer4(s->deck->v, bu, bv, du, dv, banks);
        }
        const float tone = tones[lane] - s->deck->mean;
        float light;
        if (s->weather == WEATHER_FOG)
            light = 1.0f + tone * 0.09f * smooth_step(0.35f, 0.85f, t) + (GEN_SKY_FOG_LIGHT ? 0.0f : darkening);
        else
            light = 1.0f + near_horizon * ((s->deck->level + tone * 1.35f * contrast) * 0.44f - 0.14f - 0.20f * t);
        if (s->weather == WEATHER_STORM) {   /* a heavy sky of large dark banks, paler along the horizon */
            const float bank = banks[lane] - s->deck->mean;
            const float high = smooth_step(0.02f, 0.30f, t);
            light *= (1.14f - 0.52f * high) * (1.0f + bank * 0.7f * high);
        }
        float c[3];
        for (int i = 0; i < 3; i++) c[i] = (float)s->overcast[i] * light;
        if (s->weather != WEATHER_FOG && (s->hour == GEN_SKY_DAWN || s->hour == GEN_SKY_DUSK)) {   /* a touch lighter and warmer towards the horizon */
            const float low = 1.0f - t;
            c[0] *= (1.0f + 0.10f * low) * (1.0f + 0.09f * low);
            c[1] *= 1.0f + 0.10f * low;
            c[2] *= (1.0f + 0.10f * low) * (1.0f - 0.09f * low);
        }
        const float dither = (float)(((x / step * 5 + y / step * 3) & 7) - 4) / 8.0f;
        const uint32_t word = xrgb(c, dither);
        for (int k = 0; k < step && x + k < w; k++) row[x + k] = word;
    }
}

/* a block of the sky, `step` pixels a side (the art's texels are that size), is one computed colour */
/* the clear sky is 1996's: flat colours of the VGA's 6 bits, a scattered dot pattern between close ones */
enum { BANDS = 11, SHADES = 4 };   /* SHADES: the flat tones between the sky and a cloud, so the dots only ever mix close ones */

/* `k` of the way from `from` to `to`, at 6 bits a channel, shown as the VGA shows them (the top bits again below) */
static uint32_t flat(const uint8_t from[3], const uint8_t to[3], float k)
{
    uint32_t word = 0;
    for (int i = 0; i < 3; i++) {
        const uint32_t v = (uint32_t)((float)from[i] + (float)(to[i] - from[i]) * k + 0.5f) & 0xFCu;
        word = word << 8 | v | v >> 6;
    }
    return word;
}

/* `k` of the way between two flat colours, a flat colour too */
static uint32_t between(uint32_t from, uint32_t to, float k)
{
    const uint8_t a[3] = { (uint8_t)(from >> 16), (uint8_t)(from >> 8), (uint8_t)from }, b[3] = { (uint8_t)(to >> 16), (uint8_t)(to >> 8), (uint8_t)to };
    return flat(a, b, k);
}

/* City's noon after the CD's covered sky: the gradient's foot and top, the thin cloud and the thick one */
static const uint8_t CITY[4][3] = { { 240, 240, 228 }, { 168, 204, 232 }, { 196, 196, 198 }, { 228, 222, 216 } };

static void sky_row(const GenSkyShot *s, uint32_t *row, int y, int step)
{
    const int w = s->width, h = s->height, up = s->line - y;
    const float focal = s->focal;
    const int32_t turn = (int32_t)((uint32_t)s->yaw << 8) >> 8;
    const float heading = heading_of(s);
    float t = (float)up / (float)(h * 9 / 16);
    t = t > 1.0f ? 1.0f : t;
    t = sqrtf(t) * 0.5f + t * 0.5f;
    float band = t * (float)(BANDS - 1);   /* where the row is between two of the gradient's colours */
    const int low = band >= (float)(BANDS - 1) ? BANDS - 2 : (int)band;
    band -= (float)low;
    uint8_t rgb[3], middle[3];
    uint32_t gradient[2];
    for (int i = 0; i < 2; i++) {
        sky_colour(s, ((float)(low + i) + 0.5f) / (float)BANDS, rgb);
        gradient[i] = flat(rgb, rgb, 0.0f);
    }
    sky_colour(s, 0.5f, middle);
    uint32_t cloud[2] = { flat(middle, CLOUD[s->hour], 0.45f), flat(middle, CLOUD[s->hour], 0.85f) };
    const GenSkyHourMood *const mood = hour_mood(s);
    if (mood != NULL)
        for (int i = 0; i < 2; i++) cloud[i] = flat(mood->cloud[i], mood->cloud[i], 0.0f);
    const int city = s->mood != NULL && s->mood->noon_city && s->hour == GEN_SKY_DAY;
    /* the low banks: just over a clear strip on the horizon, none above the sky's lowest quarter */
    const float rise = (float)up / (float)(h * 9 / 64);
    const float low_banks = s->mood != NULL ? s->mood->low * clamp01((rise - 0.08f) * 8.0f) * clamp01(1.0f - rise * rise) : 0.0f;
    if (city) {
        for (int i = 0; i < 2; i++) gradient[i] = flat(CITY[0], CITY[1], ((float)(low + i) + 0.5f) / (float)BANDS);
        for (int i = 0; i < 2; i++) cloud[i] = flat(CITY[2 + i], CITY[2 + i], 0.0f);
    }
    /* the tones from each of the row's two sky colours to the thin cloud, then on to the thick one */
    uint32_t ramp[2][2 * SHADES + 1];
    for (int g = 0; g < 2; g++)
        for (int i = 0; i <= SHADES; i++) {
            ramp[g][i] = between(gradient[g], cloud[0], (float)i / (float)SHADES);
            ramp[g][SHADES + i] = between(cloud[0], cloud[1], (float)i / (float)SHADES);
        }
    const uint32_t star = flat(STAR, STAR, 0.0f);
    const float distance = focal / ((float)up + 0.035f * focal) * 64.0f;   /* the cloud layer's on this row */
    const float fade = (up >= h / 14 ? 0.85f : 0.85f * (float)up / (float)(h / 14)) / 255.0f;
    for (int x = 0; x < w; x += step) {
        const GenSkyColumn column = s->columns != NULL ? s->columns[x] : column_at(w, focal, heading, x);
        const int u = (int)(column.ca * distance) & (GEN_SKY_CLOUD_SIDE - 1), v = (int)(column.sa * distance) & (GEN_SKY_CLOUD_SIDE - 1);
        float a = (float)s->cover[(size_t)v * GEN_SKY_CLOUD_SIDE + u] * fade;
        if (mood != NULL) a = clamp01(a * mood->gain + mood->add);
        if (low_banks > 0.0f) {   /* long flat ones: the cover read three times as long as it is deep */
            const int bu = ((int)(column.ca * distance / 8) + 90) & (GEN_SKY_CLOUD_SIDE - 1), bv = ((int)(column.sa * distance / 2) + 31) & (GEN_SKY_CLOUD_SIDE - 1);
            const float bank = clamp01((float)s->cover[(size_t)bv * GEN_SKY_CLOUD_SIDE + bu] / 255.0f * 2.4f) * low_banks;
            a = a > bank ? a : bank;
        }
        if (city) {   /* broader banks under the layer's own clouds */
            /* a third of the point before it wraps: a third of u or v would leap back where those do */
            const int bu = ((int)(column.ca * distance / 3) + 40) & (GEN_SKY_CLOUD_SIDE - 1), bv = ((int)(column.sa * distance / 3) + 170) & (GEN_SKY_CLOUD_SIDE - 1);
            const float bank = (float)s->cover[(size_t)bv * GEN_SKY_CLOUD_SIDE + bu] * fade;
            a = (a > bank ? a : bank) * 1.3f + 0.3f;
            a = a > 0.85f ? 0.85f : a;
        }
        const float dot = ((float)SCATTER[(y / step) & 63][(x / step) & 63] + 0.5f) / 256.0f;   /* scattered: an ordered pattern reads as a checkerboard */
        const float level = a / 0.425f;   /* none, the half tone, the full one */
        const float shade = (level < 2.0f ? level : 2.0f) * (float)SHADES;
        const int tone = (int)shade + (shade - (float)(int)shade > dot);
        uint32_t word = ramp[band > dot][tone > 2 * SHADES ? 2 * SHADES : tone];
        if (s->hour == GEN_SKY_NIGHT && a < 0.2f + (mood != NULL ? mood->add : 0.0f) && up > h / 20) {   /* stars fixed to the compass */
            const int across = (int)((float)turn * (6.2831853f / 16777216.0f) * focal) + x - w / 2 + 100000;
            const int cell = h >= 960 ? 2 * step : step;   /* a star's place: today's block, four of the finer ones */
            uint32_t n = (uint32_t)(across / cell) * 374761393u + (uint32_t)(up / cell) * 668265263u;
            n = (n ^ (n >> 13)) * 1274126177u;
            n ^= n >> 16;
            if (n % 700u == 0 && (mood == NULL || (float)(n / 700u % 100u) < mood->stars * 100.0f)) {
                const uint32_t more = n / 700u;
                const int quarter = (across / step & 1) + 2 * (up / step & 1);
                if (cell == step || more % 10u == 0 || quarter == (int)(more / 10u % 4u)) word = star;   /* about one in ten as big as the block was */
            }
        }
        for (int k = 0; k < step && x + k < w; k++) row[x + k] = word;
    }
}

/* the sun's or moon's disc over a painted row, by the pixel: its own colour inside a ring of a half tone */
static void disc_row(const GenSkyShot *s, uint32_t *row, int y)
{
    const int r = s->height / 40, dy = y - s->body_y;
    if (!s->body || dy < -r - 1 || dy > r + 1) return;
    uint8_t middle[3];
    sky_colour(s, 0.5f, middle);
    const uint32_t ring = flat(middle, SUN[s->hour], 0.5f), disc = flat(SUN[s->hour], SUN[s->hour], 0.0f);
    for (int x = s->body_x - r - 1; x <= s->body_x + r + 1; x++) {
        if (x < 0 || x >= s->width) continue;
        const int cover = gen_sky_disc(x - s->body_x, dy, r);
        if (cover >= 64) row[x] = cover >= 170 ? disc : ring;
    }
}

/* a quarter of a texel every eight ticks, about half a degree a second a quarter of the way up; the cover's pattern is back every two sides, which keeps the number small */
float gen_sky_drift(uint32_t tick) { return (float)(tick % (GEN_SKY_CLOUD_SIDE * 2u * 32u)) / 32.0f; }

int gen_sky_body_row(int line, float focal, const int32_t way[3])
{
    return line - (int)lrintf(focal * (float)way[1] / hypotf((float)way[0], (float)way[2]));
}

/* a row under the horizon: the picture's foot colour down to where the picture ends, then fading to a calmer, darker one of it over a quarter of the frame */
static void ground_row(const GenSkyShot *s, uint32_t *row, int y)
{
    static const float DARK[3] = { 0.55f, 0.58f, 0.65f };   /* leaning to blue: snow goes blue-grey */
    const float grey = ((float)s->edge[0] + (float)s->edge[1] + (float)s->edge[2]) / 3.0f;
    const float k = clamp01((float)(y - s->line - s->foot) / (float)(s->height / 4));
    float c[3];
    for (int i = 0; i < 3; i++) {
        const float from = (float)s->edge[i];
        c[i] = from + ((from + (grey - from) * 0.3f) * DARK[i] - from) * k;
    }
    const uint32_t word = xrgb(c, 0.0f);
    for (int x = 0; x < s->width; x++) row[x] = word;
}

void gen_sky_paint(const GenSkyShot *shot, uint32_t *out, int first, int last)
{
    const int step = block_of(shot->height);
    const float ground[3] = { GROUND[shot->hour][0], GROUND[shot->hour][1], GROUND[shot->hour][2] };
    for (int y = first; y < last; y++) {
        uint32_t *const row = out + (ptrdiff_t)y * shot->width;
        if (shot->line - y < 0) {
            if (shot->foot < 0 && shot->overcast == NULL) {   /* a mirror's: the horizon's colour goes on, no band */
                if (y > first && y - 1 > shot->line) memcpy(row, row - shot->width, (size_t)shot->width * sizeof *row);
                else sky_row(shot, row, shot->line - shot->line % step, step);
            } else if (shot->overcast != NULL) {
                const float under[3] = { shot->overcast[0], shot->overcast[1], shot->overcast[2] };
                for (int x = 0; x < shot->width; x++) row[x] = xrgb(under, 0.0f);
            } else if (shot->edge != NULL) ground_row(shot, row, y);
            else
                for (int x = 0; x < shot->width; x++) row[x] = xrgb(ground, 0.0f);
        }
        else if (y > first && y % step != 0)   /* the block's colour again (the discs go on after) */
            memcpy(row, row - shot->width, (size_t)shot->width * sizeof *row);
        else if (shot->overcast != NULL) overcast_row(shot, row, y - y % step, step);
        else sky_row(shot, row, y - y % step, step);
    }
    for (int y = first; y < last && y <= shot->line && shot->overcast == NULL; y++) disc_row(shot, out + (ptrdiff_t)y * shot->width, y);
}

int gen_sky_tint(GenSkyHour hour, float tint[3])
{
    static const float DAWN[3] = { 0.90f, 0.74f, 0.72f }, DUSK[3] = { 0.98f, 0.66f, 0.38f };
    if (hour != GEN_SKY_DAWN && hour != GEN_SKY_DUSK) return 0;
    memcpy(tint, hour == GEN_SKY_DAWN ? DAWN : DUSK, 3 * sizeof *tint);
    return 1;
}

void gen_sky_clean_edge(uint8_t *art, const uint8_t *land, int width, int height, const uint8_t palette[768])
{
    for (int x = 0; x < width; x++)
        for (int y = 1; y + 2 < height; y++) {
            const size_t at = (size_t)y * width + x;
            if (land[at - width] || !land[at] || !land[at + width] || !land[at + 2 * (size_t)width]) continue;   /* not an edge with three texels of land under it */
            const uint8_t *const sky = palette + 3 * art[at - width], *const hill = palette + 3 * art[at + 2 * (size_t)width];
            int span = 0;
            for (int i = 0; i < 3; i++) span += (sky[i] - hill[i]) * (sky[i] - hill[i]);
            for (int row = 0; row < 2; row++) {
                uint8_t *const texel = &art[at + (size_t)row * width];
                int toward = 0;
                for (int i = 0; i < 3; i++) toward += (palette[3 * *texel + i] - hill[i]) * (sky[i] - hill[i]);
                if (4 * toward > span) *texel = art[at + 2 * (size_t)width];
            }
        }
}

void gen_sky_edge_cover(const uint8_t *land, int width, int height, uint8_t *cover)
{
    static const uint8_t share[3] = { 153, 89, 38 };
    memset(cover, 0, (size_t)width * height);
    for (int x = 0; x < width; x++)
        for (int y = 1; y + 2 < height; y++) {
            const size_t at = (size_t)y * width + x;
            if (land[at - width] || !land[at] || !land[at + width] || !land[at + 2 * (size_t)width]) continue;
            for (int row = 0; row < 3; row++) cover[at + (size_t)row * width] = share[row];
        }
}

int gen_sky_cut(const uint8_t *art, const uint8_t *land, size_t n, uint8_t *out, int ceiling)
{
    uint8_t used[256] = { 0 };
    for (size_t i = 0; i < n; i++)
        if (land[i]) used[art[i]] = 1;
    int marker = ceiling;
    while (marker >= 0 && used[marker]) marker--;
    if (marker < 0) return -1;
    for (size_t i = 0; i < n; i++) out[i] = land[i] ? art[i] : (uint8_t)marker;
    return marker;
}

void gen_sky_foot_row(uint8_t *texels, size_t width, size_t height, size_t level, int marker)
{
    memset(texels + width * height, marker, width);
    size_t first = height;   /* the flat rows at the foot: a row of one colour */
    while (first > 1 && memcmp(texels + (first - 1) * width, texels + (first - 1) * width + 1, width - 1) == 0) first--;
    if (first <= level) return;   /* they reach above the level row: land, Lost Vegas' black city */
    for (size_t y = first; y < height; y++) memset(texels + y * width, marker, width);
}

/* a texel `k` of the way to `low`, dithered by its place, in the nearest usable colour */
static uint8_t lean(const uint8_t palette[768], const uint8_t usable[256], uint8_t texel, const uint8_t low[3], float k, int x, int y)
{
    const uint8_t *const from = palette + 3 * texel;
    const int push = SCATTER[y & 63][x & 63] / 16 - 8;
    int to[3];
    for (int c = 0; c < 3; c++) {
        const int v = (int)((float)from[c] + (float)(low[c] - from[c]) * k + 0.5f) + push;
        to[c] = v < 0 ? 0 : v > 255 ? 255 : v;
    }
    return (uint8_t)palette_nearest(palette, usable, to[0], to[1], to[2]);
}

/* the far water's own rows: the haze takes these, so it stays as light as the far sea and not the deep blue below */
enum { SEA_ROWS = 6 };

void gen_sky_sea(uint8_t *texels, int width, int height, int top, int sea, const uint8_t palette[768], const uint8_t usable[256],
                 const uint8_t low[3], float strength)
{
    for (int y = top; y < sea; y++) {
        /* a haze no taller than those rows takes them turned over; a taller one (CL3's) would show them twice, so each of its rows takes one of
         * them slid along the picture: the step between two rows of the same one is more than a sixth of the width */
        const int back = sea - 1 - y, tall = sea - top > SEA_ROWS;
        const int from = sea + (tall ? back % SEA_ROWS : back), slide = tall ? (int)((unsigned)back * 0x9e3779b9u >> 8) % width : 0;
        if (from >= height) continue;
        uint8_t *const row = texels + (size_t)y * width;
        const uint8_t *const water = texels + (size_t)from * width;
        memcpy(row, water + slide, (size_t)(width - slide));
        memcpy(row + width - slide, water, (size_t)slide);
    }
    for (int y = top; strength > 0.0f && y < top + GEN_SKY_SEA_FADE && y < height; y++) {
        const float k = strength * (1.0f - (float)(y - top) / (float)GEN_SKY_SEA_FADE);
        uint8_t *const row = texels + (size_t)y * width;
        for (int x = 0; x < width; x++) row[x] = lean(palette, usable, row[x], low, k, x, y);
    }
}

void gen_sky_haze(uint8_t *texels, int width, int height, int level, const uint8_t palette[768], const uint8_t usable[256], int marker,
                  const uint8_t low[3], float strength)
{
    int top = 0;
    while (top < height && texels[(size_t)top * width] == marker && memcmp(texels + (size_t)top * width, texels + (size_t)top * width + 1, (size_t)width - 1) == 0) top++;
    const int foot = level > 0 && level < height ? level : height - 1;
    for (int y = top; strength > 0.0f && y < height; y++) {
        const float rise = y >= foot ? 1.0f : 2.0f * (float)(y - top) / (float)(foot - top);   /* full from half way down the land */
        const float k = strength * (rise < 1.0f ? rise : 1.0f);
        uint8_t *const row = texels + (size_t)y * width;
        for (int x = 0; x < width; x++)
            if (row[x] != marker) row[x] = lean(palette, usable, row[x], low, k, x, y);
    }
}

static void blend_under(const void *ctx, uint32_t *px, int x, int y, int n)
{
    const GenSkyUnder *u = ctx;
    const size_t at = (size_t)y * u->width + x;
    for (int i = 0; i < n; i++) {
        if (u->pixels[at + i] != u->marker) continue;
        if (u->flip == 0) {
            px[i] = u->sky[at + i];
            continue;
        }
        const int from = u->flip - (x + i);
        px[i] = u->sky[(size_t)y * u->width + (from < 0 ? 0 : from >= u->width ? u->width - 1 : from)];
    }
    const PlatformOverlay *next = u->next;
    if (next == NULL || y < next->y || y >= next->y + next->h) return;
    const int first = x > next->x ? x : next->x, last = x + n < next->x + next->w ? x + n : next->x + next->w;
    if (last > first) next->blend(next->ctx, px + (first - x), first, y, last - first);
}

int gen_sky_find(const uint8_t *pixels, int width, int height, uint8_t marker, GenSkyBox *box)
{
    enum { RUN = 16 };
    *box = (GenSkyBox){ width, -1, height, -1 };
    for (int y = 0; y < height; y++) {
        const uint8_t *const row = pixels + (size_t)y * width;
        for (const uint8_t *at = memchr(row, marker, (size_t)width); at != NULL;) {
            int end = (int)(at - row);
            const int start = end;
            while (end < width && row[end] == marker) end++;
            if (end - start >= RUN) {
                if (start < box->left) box->left = start;
                if (end - 1 > box->right) box->right = end - 1;
                if (y < box->top) box->top = y;
                box->bottom = y;
            }
            at = memchr(row + end, marker, (size_t)(width - end));
        }
    }
    return box->right >= 0;
}

PlatformOverlay gen_sky_under(const GenSkyUnder *under)
{
    return (PlatformOverlay){ .x = 0, .y = 0, .w = under->width, .h = under->height, .blend = blend_under, .ctx = under };
}

/* ---- the storm's lightning ---- */

enum { BOLT_PIECES = 16, BOLT_GROWING = 9, BOLT_TICKS = 14 };   /* a trunk is at most this many straight pieces; the bolt grows downwards in a flash's first ticks and is soon gone */

static uint32_t bolt_hash(uint32_t strike, uint32_t which)
{
    uint32_t h = strike * 0x9e3779b1u + which * 0x85ebca6bu + 0x165667b1u;
    h ^= h >> 16, h *= 0x85ebca6bu, h ^= h >> 13, h *= 0xc2b2ae35u, h ^= h >> 16;
    return h;
}

/* -1 .. 1 */
static float bolt_side(uint32_t strike, uint32_t which) { return (float)(bolt_hash(strike, which) >> 8 & 0xffffu) / 32767.5f - 1.0f; }

int gen_sky_flash_level(int level) { return (level * 2 + 4) / 5; }

float gen_sky_bolt_azimuth(const GenSkyShot *shot, uint32_t strike)
{
    const float half = atanf((float)shot->width / 2 / shot->focal), place = bolt_side(strike, 1);
    const float off = bolt_hash(strike, 2) % 4u != 0 ? place * 0.75f * half : place * 3.14159265f;
    return heading_of(shot) + off;
}

typedef struct { float x, y; } BoltPoint;
typedef struct {
    uint32_t *plane;
    int width, step, first, last;   /* rows [first, last) */
    int cell, thick, thin;          /* the lines' own grid, and a near trunk's and the rest's width, in pixels */
} BoltCanvas;

/* the canvas of a sky `height` rows tall: up to 480 the bolt keeps to the sky's blocks; over it, lines finer than them */
static BoltCanvas bolt_canvas(uint32_t *plane, int width, int height, int first, int last)
{
    const int step = block_of(height), finer = height >= 960;
    return (BoltCanvas){ .plane = plane, .width = width, .step = step, .first = first, .last = last, .cell = finer ? 1 : step,
                         .thick = !finer ? 2 * step : height >= 1440 ? 4 : 3, .thin = !finer ? step : height >= 1440 ? 2 : 1 };
}

/* a piece of the bolt, `wide` pixels across, from `a` down to `b`: every row of the lines' grid reaches from where it starts to where it ends, so the line
 * never breaks */
static void bolt_piece(const BoltCanvas *c, BoltPoint a, BoltPoint b, int wide)
{
    const int step = c->cell;
    for (int y = (int)floorf(a.y / (float)step) * step; (float)y < b.y; y += step) {
        const float fall = b.y - a.y;
        const float from = a.x + (b.x - a.x) * clamp01(((float)y - a.y) / fall), to = a.x + (b.x - a.x) * clamp01(((float)(y + step) - a.y) / fall);
        const int left = (int)floorf((from < to ? from : to) / (float)step) * step;
        const int right = (int)floorf((from < to ? to : from) / (float)step) * step + wide;
        for (int row = y > c->first ? y : c->first; row < y + step && row < c->last; row++)
            for (int x = left > 0 ? left : 0; x < right && x < c->width; x++) c->plane[(size_t)row * (size_t)c->width + (size_t)x] = 0x00EBF0FFu;
    }
}

/* light on the clouds: a round patch `reach` wide and 0.6 as high about (cx, cy), `strength` of the way to the bolt's light at its middle */
static void bolt_glow(const BoltCanvas *c, float cx, float cy, float reach, float strength)
{
    static const float LIT[3] = { 200.0f, 210.0f, 235.0f };
    for (int y = c->first; y < c->last; y++) {
        const float dy = ((float)(y - y % c->step) - cy) / (reach * 0.6f);
        if (dy * dy >= 1.0f) continue;
        uint32_t *const row = c->plane + (size_t)y * (size_t)c->width;
        for (int x = 0; x < c->width; x++) {
            const float dx = ((float)(x - x % c->step) - cx) / reach, d = dx * dx + dy * dy;
            if (d >= 1.0f) continue;
            const float k = (1.0f - d) * (1.0f - d) * strength;
            uint32_t word = 0;
            for (int bits = 16, i = 0; bits >= 0; bits -= 8, i++) {
                const float v = (float)(row[x] >> bits & 255u);
                word |= (uint32_t)(v + (LIT[i] - v) * k + 0.5f) << bits;
            }
            row[x] = word;
        }
    }
}

/* a jagged run of `pieces` from `at`, each `dx` across on average (give or take `jitter`) and `dy` down, `wide` pixels thick */
static BoltPoint bolt_run(const BoltCanvas *c, uint32_t strike, uint32_t which, BoltPoint at, int pieces, float dx, float dy, float jitter, int wide)
{
    for (int i = 0; i < pieces; i++) {
        const BoltPoint next = { at.x + dx + jitter * bolt_side(strike, which + (uint32_t)i), at.y + dy };
        bolt_piece(c, at, next, wide);
        at = next;
    }
    return at;
}

void gen_sky_bolt(const GenSkyShot *shot, const GenSkyBolt *bolt, uint32_t *plane, int first, int last)
{
    if (bolt->level <= 0) return;
    const float off = remainderf(bolt->azimuth - heading_of(shot), 6.2831853f);
    if (fabsf(off) > 1.4f) return;
    const uint32_t strike = bolt->strike;
    const int w = shot->width, h = shot->height;
    last = last < shot->line + 1 ? last : shot->line + 1;   /* nothing under the horizon */
    const float foot = (float)w / 2 + shot->focal * tanf(off);
    /* the thunder's delay is the distance */
    const float near = clamp01((float)(WEATHER_THUNDER_MAX_TICKS - weather_thunder_delay(strike)) / (float)(WEATHER_THUNDER_MAX_TICKS - WEATHER_THUNDER_MIN_TICKS));
    const float rise = (float)h * (0.15f + 0.14f * near) * (1.0f + 0.1f * bolt_side(strike, 8)), top = (float)shot->line - rise;
    const int ground = bolt_hash(strike, 9) % 3u != 0;   /* two in three fall to the ground, the others stop in the air */
    const float end = ground ? (float)shot->line + 1.0f : top + rise * (0.6f + 0.15f * bolt_side(strike, 11));
    BoltCanvas canvas = bolt_canvas(plane, w, h, first > 0 ? first : 0, last);

    const float strength = (float)bolt->level / 15.0f;
    bolt_glow(&canvas, foot, top + 0.25f * rise, (float)w * (0.15f + 0.20f * near), 0.55f * strength);
    if (bolt->age >= BOLT_TICKS || bolt_hash(strike, 3) % 4u == 0) return;   /* one strike in four lights the clouds alone */
    if (ground && bolt->age >= BOLT_GROWING - 1) bolt_glow(&canvas, foot, (float)shot->line, rise * 0.35f, 0.7f * strength);

    /* it grows downwards: only what the tip has reached is drawn, the branches with it */
    const int tip = (int)(top + (end - top) * clamp01((float)(bolt->age + 1) / BOLT_GROWING)) + 1;
    canvas.last = tip < canvas.last ? tip : canvas.last;

    /* three shapes: a lone trunk, a tree of many branches, a fork of two trunks */
    const uint32_t shape = bolt_hash(strike, 12) % 3u;
    const int pieces = shape == 0 ? 12 + (int)(bolt_hash(strike, 13) % 5u) : 8 + (int)(bolt_hash(strike, 13) % 4u);
    const float piece = (end - top) / (float)pieces, lean = bolt_side(strike, 14) * (shape == 0 ? 0.3f : 0.6f) * piece;
    const float jitter = piece * (shape == 0 ? 0.7f : shape == 1 ? 1.2f : 0.9f);
    const int wide = near > 0.5f ? canvas.thick : canvas.thin;
    BoltPoint line[BOLT_PIECES + 1];
    line[pieces] = (BoltPoint){ foot, end };   /* from the foot upwards, so it lands where it is meant to */
    for (int i = pieces - 1; i >= 0; i--) line[i] = (BoltPoint){ line[i + 1].x - lean + bolt_side(strike, 40u + (uint32_t)i) * jitter, top + piece * (float)i };
    const int fork = shape == 2 ? pieces / 4 + (int)(bolt_hash(strike, 15) % (uint32_t)(pieces / 4 + 1)) : pieces;
    for (int i = 0; i < pieces; i++) bolt_piece(&canvas, line[i], line[i + 1], wide);
    if (shape == 2) {   /* the second trunk, away from the first, down to the same height */
        const float side = line[pieces].x > line[fork].x ? -1.0f : 1.0f;
        bolt_run(&canvas, strike, 70, line[fork], pieces - fork, side * piece * 0.9f, piece, jitter, wide);
    }
    const uint32_t branches = shape == 0 ? bolt_hash(strike, 4) % 2u : shape == 1 ? 4u + bolt_hash(strike, 4) % 3u : 2u;
    for (uint32_t b = 0; b < branches; b++) {
        const BoltPoint from = line[1u + bolt_hash(strike, 5u + 100u * b) % (uint32_t)(pieces - 2)];
        const float side = (bolt_hash(strike, 7u + 100u * b) & 1u) != 0 ? 1.0f : -1.0f;
        const int reach = shape == 1 ? 3 + (int)(bolt_hash(strike, 16u + 100u * b) % 4u) : 2 + (int)(bolt_hash(strike, 16u + 100u * b) % 3u);
        const float spread = side * piece * (shape == 1 ? 1.5f : 0.8f);
        const BoltPoint tail = bolt_run(&canvas, strike, 100u + 10u * b, from, reach, spread, piece * 0.6f, piece * 0.5f, canvas.thin);
        if (shape == 1 && (bolt_hash(strike, 17u + 100u * b) & 1u) != 0) bolt_run(&canvas, strike, 200u + 10u * b, tail, 2, -spread * 0.3f, piece * 0.7f, piece * 0.4f, canvas.thin);
    }
}

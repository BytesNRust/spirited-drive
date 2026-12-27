#include "formats/nfs3_sky.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* how much cloud hides the sky at (x, y), 0..1: the disc's noise laid on a flat ceiling, seen as far ahead as the picture's width says (half a turn), and
 * thinning out towards the eye's level, where its texels would be smaller than the picture's */
static float cloud(const uint8_t *noise, int x, int y)
{
    enum { TEXELS = 20, CLEAR = 80, WHOLE = 200, FROM = 12, FULL = 52 };
    const float high = (float)(NFS3_SKY_EYE - y);
    if (noise == NULL || high <= FROM) return 0;
    const float round = 6.28318531f * (float)x / NFS3_SKY_WIDTH, away = (float)NFS3_SKY_WIDTH / 3.14159265f / high * TEXELS;
    const float u = away * cosf(round), v = away * sinf(round), fu = u - floorf(u), fv = v - floorf(v);
    const unsigned iu = (unsigned)(int)floorf(u), iv = (unsigned)(int)floorf(v);
    float shade = 0;
    for (int k = 0; k < 4; ++k) {
        const unsigned at = ((iv + (unsigned)(k >> 1)) % NFS3_SKY_SIDE) * NFS3_SKY_SIDE + (iu + (unsigned)(k & 1)) % NFS3_SKY_SIDE;
        shade += (float)noise[4 * at] * (k & 1 ? fu : 1 - fu) * (k >> 1 ? fv : 1 - fv);
    }
    const float a = (shade - CLEAR) / (WHOLE - CLEAR), thin = (high - FROM) / (FULL - FROM);
    return (a < 0 ? 0 : a > 1 ? 1 : a) * (thin > 1 ? 1 : thin);
}

enum { CLOUD_WHITE = 235,   /* the .HRZ's "Cloud bright" */
       PIECE_WIDTH = NFS3_SKY_WIDTH / NFS3_SKY_PIECES };

/* `count` numbers from `at`, past the spaces, commas and comments between them; NULL when the text holds no more */
static const char *numbers(const char *at, const char *end, int *out, int count)
{
    for (int i = 0; i < count;) {
        if (at >= end) return NULL;
        if (end - at >= 2 && at[0] == '/' && at[1] == '*') {
            for (at += 2; end - at >= 2 && !(at[0] == '*' && at[1] == '/'); ++at) { }
            if (end - at < 2) return NULL;
            at += 2;
        } else if (isdigit((unsigned char)*at)) {
            int v = 0;
            for (; at < end && isdigit((unsigned char)*at); ++at) v = v > 255 ? v : v * 10 + (*at - '0');
            out[i++] = v > 255 ? 255 : v;
        } else {
            ++at;
        }
    }
    return at;
}

/* past the comment that holds `words`; NULL when there is none */
static const char *after(const char *text, const char *end, const char *words)
{
    const size_t n = strlen(words);
    for (const char *at = text; (size_t)(end - at) >= n; ++at) {
        if (memcmp(at, words, n) != 0) continue;
        for (at += n; end - at >= 2; ++at)
            if (at[0] == '*' && at[1] == '/') return at + 2;
        break;
    }
    return NULL;
}

int nfs3_hrz_sky(const char *text, size_t size, uint8_t top[3], uint8_t base[3])
{
    const char *const end = text + size;
    const char *at = after(text, end, "top of Gourad shaded SKY");
    int high[3], sides[6];
    if (at == NULL || numbers(at, end, high, 3) == NULL) return 0;
    at = after(text, end, "base of Gourad shaded SKY");
    if (at == NULL || numbers(at, end, sides, 6) == NULL) return 0;
    for (int c = 0; c < 3; ++c) top[c] = (uint8_t)high[c], base[c] = (uint8_t)((sides[c] + sides[c + 3]) / 2);
    return 1;
}

/* the number, negative too, after the comment that holds `words`; 0 when there is none */
static int said(const char *text, const char *end, const char *words, int *out)
{
    const char *at = after(text, end, words);
    while (at != NULL && at < end && isspace((unsigned char)*at)) ++at;
    if (at == NULL || at >= end) return 0;
    const int sign = *at == '-' ? -1 : 1;
    if (sign < 0) ++at;
    if (at >= end || !isdigit((unsigned char)*at)) return 0;
    int v = 0;
    for (; at < end && isdigit((unsigned char)*at); ++at) v = v > 100000 ? v : v * 10 + (*at - '0');
    *out = sign * v;
    return 1;
}

/* the sky's row where `height` above the eye shows on a circle of `radius`: the picture's width is half a turn */
static int row_of(int height, int radius)
{
    const int row = (int)floorf(NFS3_SKY_EYE - atanf((float)height / (float)radius) * NFS3_SKY_WIDTH / 3.14159265f);
    return row < 0 ? 0 : row > NFS3_SKY_HEIGHT ? NFS3_SKY_HEIGHT : row;
}

void nfs3_hrz_land(const char *text, size_t size, int *land_top, int *land_end, int *clouds)
{
    const char *const end = text + size;
    int type, pixmap, radius, base, high, low;
    *clouds = !said(text, end, "Cloud Type", &type) || type != 0;
    *land_top = NFS3_SKY_LAND_TOP, *land_end = NFS3_SKY_LAND_END;
    if (said(text, end, "Has a pixmap", &pixmap) && pixmap == 0) {
        *land_top = *land_end = NFS3_SKY_HEIGHT;
    } else if (said(text, end, "radius of the horizon", &radius) && radius > 0 && said(text, end, "base of the Gourad shaded area", &base) &&
               said(text, end, "Top of horizon pixmap", &high) && said(text, end, "Bottom of horizon pixmap", &low)) {
        const int top = row_of(base + high, radius), bottom = row_of(base + low, radius) + 1;
        if (bottom > top) *land_top = top, *land_end = bottom < NFS3_SKY_HEIGHT ? bottom : NFS3_SKY_HEIGHT;
    }
}

int nfs2_hrz_sky(const char *text, size_t size, uint8_t sky[3], uint8_t ground[3], int *land_top, int *land_end)
{
    const char *const end = text + size;
    const char *const above = after(text, end, "flat shaded sky area"), *const below = after(text, end, "horizon base area");
    int radius, base, height, percent, high[3], low[3];
    if (above == NULL || below == NULL || numbers(above, end, high, 3) == NULL || numbers(below, end, low, 3) == NULL || !said(text, end, "radius of the horizon", &radius) ||
        radius <= 0 || !said(text, end, "base of the flat shaded area", &base) || !said(text, end, "Height of the horizon", &height) ||
        !said(text, end, "pixmap base", &percent))
        return 0;
    for (int c = 0; c < 3; ++c) sky[c] = (uint8_t)high[c], ground[c] = (uint8_t)low[c];
    const int bottom = row_of(base + height * percent / 100, radius) + 1;
    *land_top = row_of(base + height, radius), *land_end = bottom < NFS3_SKY_HEIGHT ? bottom : NFS3_SKY_HEIGHT;
    return *land_end > *land_top;
}

uint8_t *nfs2_sky(const uint8_t *const *pieces, int width, int height, const uint8_t sky[3], const uint8_t ground[3], int land_top, int land_end)
{
    uint8_t *const out = malloc((size_t)4 * NFS3_SKY_WIDTH * NFS3_SKY_HEIGHT);
    for (int y = 0; out != NULL && y < NFS3_SKY_HEIGHT; ++y) {
        const uint8_t *const flat = y < land_end ? sky : ground;
        const int py = pieces != NULL && y >= land_top && y < land_end ? (y - land_top) * height / (land_end - land_top) : -1;
        for (int x = 0; x < NFS3_SKY_WIDTH; ++x) {
            uint8_t *const at = out + 4 * ((size_t)y * NFS3_SKY_WIDTH + (size_t)x);
            if (py >= 0)
                memcpy(at, pieces[x / PIECE_WIDTH] + 4 * (size_t)(py * width + x % PIECE_WIDTH * width / PIECE_WIDTH), 3);
            else
                memcpy(at, flat, 3);
            at[3] = 255;
        }
    }
    return out;
}

/* past `key`; NULL when the text has none */
static const char *past(const char *at, const char *end, const char *key)
{
    const size_t n = strlen(key);
    for (; (size_t)(end - at) >= n; ++at)
        if (memcmp(at, key, n) == 0) return at + n;
    return NULL;
}

/* `key`=[r,g,b]; 0 when the text has no whole one */
static int ini_colour(const char *text, const char *end, const char *key, int out[3])
{
    const char *at = past(text, end, key);
    if (at == NULL || at >= end || *at != '[') return 0;
    at = numbers(at, end, out, 3);
    return at != NULL && at < end && *at == ']';
}

int hs_ini_sky(const char *text, size_t size, uint8_t top[3], uint8_t base[3], int *clouds)
{
    const char *const end = text + size;
    int high[3], sun[3], across[3];
    if (!ini_colour(text, end, "hrzSkyTopColor=", high) || !ini_colour(text, end, "hrzSunColor=", sun) || !ini_colour(text, end, "hrzOppositeSunColor=", across)) return 0;
    for (int c = 0; c < 3; ++c) top[c] = (uint8_t)high[c], base[c] = (uint8_t)((sun[c] + across[c]) / 2);
    const char *type = past(text, end, "cloudType=");
    *clouds = type == NULL || type >= end || *type != '0';
    return 1;
}

uint8_t *nfs3_sky(const uint8_t *const *pieces, int side, const uint8_t top[3], const uint8_t base[3], const uint8_t *clouds, int land_top, int land_end)
{
    uint8_t *sky = malloc((size_t)4 * NFS3_SKY_WIDTH * NFS3_SKY_HEIGHT);
    for (int y = 0; sky != NULL && y < NFS3_SKY_HEIGHT; ++y) {
        uint8_t *const row = sky + (size_t)4 * NFS3_SKY_WIDTH * (size_t)y;
        if (y >= land_end) {
            memcpy(row, row - 4 * NFS3_SKY_WIDTH, (size_t)4 * NFS3_SKY_WIDTH);
            continue;
        }
        const int to_base = y < NFS3_SKY_EYE ? y : NFS3_SKY_EYE;
        uint8_t shade[4] = { 0, 0, 0, 255 };
        for (int c = 0; c < 3; ++c) shade[c] = (uint8_t)((top[c] * (NFS3_SKY_EYE - to_base) + base[c] * to_base) / NFS3_SKY_EYE);
        for (int x = 0; x < NFS3_SKY_WIDTH; ++x) {
            const uint8_t *colour = shade;
            if (pieces != NULL && y >= land_top) {
                const int px = x % PIECE_WIDTH * side / PIECE_WIDTH, py = (y - land_top) * side / (land_end - land_top);
                /* the picture's last row, which the rows below repeat */
                const int last = y == land_end - 1 ? side - 1 : py;
                const uint8_t *const p = pieces[x / PIECE_WIDTH] + 4 * (size_t)(last * side + px);
                if (p[3] != 0) colour = p;
            }
            memcpy(row + 4 * x, colour, 4);
            const float a = colour == shade ? cloud(clouds, x, y) : 0;
            for (int c = 0; a > 0 && c < 3; ++c) row[4 * x + c] = (uint8_t)((float)shade[c] + a * (float)(CLOUD_WHITE - shade[c] > 0 ? CLOUD_WHITE - shade[c] : 0));
        }
    }
    return sky;
}

void nfs3_sky_edges(uint8_t *sky, const uint8_t top[3], int land_end)
{
    enum { FADE = 32, GROUND = 8 };
    const size_t row = (size_t)4 * NFS3_SKY_WIDTH;
    for (int y = 0; y < FADE; ++y)
        for (size_t x = 0; x < row; x += 4)
            for (int c = 0; c < 3; ++c) sky[row * (size_t)y + x + (size_t)c] = (uint8_t)((top[c] * (FADE - y) + sky[row * (size_t)y + x + (size_t)c] * y) / FADE);
    if (land_end >= NFS3_SKY_HEIGHT) return;
    const uint8_t *const last = sky + row * (size_t)(land_end - 1);
    unsigned mean[3] = { 0 };
    for (size_t x = 0; x < row; x += 4)
        for (int c = 0; c < 3; ++c) mean[c] += last[x + (size_t)c];
    for (int y = land_end; y < NFS3_SKY_HEIGHT; ++y) {
        const int t = y - land_end < GROUND ? y - land_end + 1 : GROUND;
        for (size_t x = 0; x < row; x += 4)
            for (int c = 0; c < 3; ++c)
                sky[row * (size_t)y + x + (size_t)c] = (uint8_t)((last[x + (size_t)c] * (unsigned)(GROUND - t) + mean[c] / NFS3_SKY_WIDTH * (unsigned)t) / GROUND);
    }
}

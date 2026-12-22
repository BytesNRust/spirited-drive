/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see nfs3_fedata.h. */
#include "formats/nfs3_fedata.h"

#include "formats/fsh.h"
#include "formats/qfs.h"

#include <stdlib.h>
#include <string.h>

enum {
    COUNT_AT = 45, TABLE = 47, NAME_STRING = 2, FIRST_COLOUR_STRING = 30,   /* fedata.eng: a count, offsets, the strings */
    HS_VERSION = 4, HS_TABLE = 960, HS_STRINGS = 41, HS_FIRST_COLOUR_STRING = 31,   /* High Stakes': a version word, no count */
    PIXELS_565 = 0x78, SIDE_MOST = 2048, UNPACKED_MOST = 16 << 20,
    BLACK_UNDER = 12                                                        /* a border's darkest channel value */
};

static uint32_t le(const uint8_t *p, int bytes)
{
    uint32_t v = 0;
    for (int i = 0; i < bytes; i++) v |= (uint32_t)p[i] << (8 * i);
    return v;
}

/* the Latin-1 string at data + at, as ASCII with no ':' or ',' and no space at its ends */
static void plain(const uint8_t *data, size_t len, size_t at, char *out, size_t cap)
{
    /* 0xC0 .. 0xFF */
    static const char LATIN[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
    size_t n = 0;
    for (; at < len && data[at] != '\0' && n + 1 < cap; at++) {
        const uint8_t c = data[at];
        char to = c >= 0xC0 ? LATIN[c - 0xC0] : c >= 0x20 && c < 0x7F ? (char)c : '\0';
        if (to == ':' || to == ',') to = '-';
        if (to != '\0' && (n > 0 || to != ' ')) out[n++] = to;
    }
    while (n > 0 && out[n - 1] == ' ') n--;
    out[n] = '\0';
}

int nfs3_fedata_read(const uint8_t *data, size_t len, char *name, size_t cap, Nfs3Car *car)
{
    if (cap > 0) name[0] = '\0';
    memset(car->colour_name, 0, sizeof car->colour_name);
    if (len < TABLE) return 0;
    const int high_stakes = le(data, 4) == HS_VERSION && le(data + COUNT_AT, 2) == 0;
    const size_t table = high_stakes ? HS_TABLE : TABLE, count = high_stakes ? HS_STRINGS : le(data + COUNT_AT, 2);
    const size_t first_colour = high_stakes ? HS_FIRST_COLOUR_STRING : FIRST_COLOUR_STRING;
    if (len < table || count <= NAME_STRING || count > (len - table) / 4) return 0;
    if (cap > 0) plain(data, len, le(data + table + 4 * NAME_STRING, 4), name, cap);
    for (size_t i = 0; i < NFS3_COLOURS && first_colour + i < count; i++)
        plain(data, len, le(data + table + 4 * (first_colour + i), 4), car->colour_name[i], sizeof car->colour_name[i]);
    return 1;
}

static int black(const uint8_t *rgb, size_t step, int n)
{
    for (int i = 0; i < n; i++, rgb += step)
        if (rgb[0] >= BLACK_UNDER || rgb[1] >= BLACK_UNDER || rgb[2] >= BLACK_UNDER) return 0;
    return 1;
}

/* the shape "back" of the SHPI in `data` as RGB, its borders cut */
static uint8_t *back_rgb(const uint8_t *data, size_t len, int *width, int *height)
{
    Fsh fsh;
    FshEntry back;
    uint32_t at = 0;
    if (fsh_open(&fsh, data, len) != FSH_OK || fsh_find(&fsh, "back", &at) != FSH_OK || fsh_entry(&fsh, at, &back) != FSH_OK) return NULL;
    const int w = back.width, h = back.height;
    if (back.type != PIXELS_565 || w < 1 || h < 1 || w > SIDE_MOST || h > SIDE_MOST || back.payload_size < (size_t)w * h * 2) return NULL;
    uint8_t *rgb = malloc((size_t)w * h * 3);
    if (rgb == NULL) return NULL;
    for (size_t i = 0; i < (size_t)w * h; i++) {
        const uint32_t v = le(back.payload + 2 * i, 2);
        rgb[3 * i] = (uint8_t)((v >> 11) * 255 / 31), rgb[3 * i + 1] = (uint8_t)((v >> 5 & 63) * 255 / 63), rgb[3 * i + 2] = (uint8_t)((v & 31) * 255 / 31);
    }
    int top = 0, bottom = h, left = 0, right = w;
    const size_t row = (size_t)w * 3;
    while (top < bottom && black(rgb + row * top, 3, w)) top++;
    while (bottom > top && black(rgb + row * (bottom - 1), 3, w)) bottom--;
    while (left < right && black(rgb + 3 * left, row, h)) left++;
    while (right > left && black(rgb + 3 * (right - 1), row, h)) right--;
    if (top == bottom || left == right) { free(rgb); return NULL; }
    /* in place: every row moves towards the start */
    for (int y = top; y < bottom; y++)
        memmove(rgb + (size_t)(y - top) * (right - left) * 3, rgb + row * y + 3 * (size_t)left, (size_t)(right - left) * 3);
    *width = right - left, *height = bottom - top;
    return rgb;
}

uint8_t *nfs3_slide_rgb(const uint8_t *data, size_t len, int *width, int *height)
{
    if (!qfs_is_compressed(data, len)) return back_rgb(data, len, width, height);
    size_t size = 0;
    if (qfs_decompressed_size(data, len, &size) != QFS_OK || size == 0 || size > UNPACKED_MOST) return NULL;
    uint8_t *unpacked = malloc(size);
    uint8_t *rgb = unpacked != NULL && qfs_decompress(data, len, unpacked, size) == QFS_OK ? back_rgb(unpacked, size, width, height) : NULL;
    free(unpacked);
    return rgb;
}

void nfs3_picture_cover(const uint8_t *src, int sw, int sh, uint8_t *dst, int dw, int dh)
{
    /* the part of src that has dst's shape */
    const double scale = (double)sw / dw < (double)sh / dh ? (double)sw / dw : (double)sh / dh;
    const double x0 = (sw - dw * scale) / 2, y0 = (sh - dh * scale) / 2;
    for (int y = 0; y < dh; y++)
        for (int x = 0; x < dw; x++) {
            const int from_x = (int)(x0 + x * scale), from_y = (int)(y0 + y * scale);
            int to_x = (int)(x0 + (x + 1) * scale), to_y = (int)(y0 + (y + 1) * scale);
            to_x = to_x > from_x ? to_x > sw ? sw : to_x : from_x + 1;
            to_y = to_y > from_y ? to_y > sh ? sh : to_y : from_y + 1;
            unsigned sum[3] = { 0, 0, 0 };
            for (int v = from_y; v < to_y; v++)
                for (int u = from_x; u < to_x; u++)
                    for (int k = 0; k < 3; k++) sum[k] += src[3 * ((size_t)v * sw + u) + k];
            const unsigned n = (unsigned)((to_x - from_x) * (to_y - from_y));
            for (int k = 0; k < 3; k++) dst[3 * ((size_t)y * dw + x) + k] = (uint8_t)((sum[k] + n / 2) / n);
        }
}

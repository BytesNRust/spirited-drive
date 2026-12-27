/* See psd_write.h. */
#include "formats/psd_write.h"

#include <stdlib.h>
#include <string.h>

enum { MAX_SIDE = 8192, MAX_LAYERS = 16, RECORD_MOST = 16 + 2 + 4 * 6 + 12 + 4 + 4 + 4 + 256 + 16 };

static void put16(uint8_t **p, unsigned v)
{
    *(*p)++ = (uint8_t)(v >> 8);
    *(*p)++ = (uint8_t)v;
}

static void put32(uint8_t **p, uint32_t v)
{
    put16(p, v >> 16);
    put16(p, v & 0xffffu);
}

static void put_bytes(uint8_t **p, const void *src, size_t n)
{
    memcpy(*p, src, n);
    *p += n;
}

/* one layer record: the whole canvas, its channels (the alpha first, as Photoshop writes it), a Pascal name padded to four, and, locked, the 'lspf'
 * protection block */
static void layer_record(uint8_t **p, const PsdOutLayer *l, int w, int h)
{
    static const int ids[4] = { -1, 0, 1, 2 };
    const int channels = l->alpha ? 4 : 3;
    put32(p, 0), put32(p, 0), put32(p, (uint32_t)h), put32(p, (uint32_t)w);
    put16(p, (unsigned)channels);
    for (int i = 4 - channels; i < 4; ++i) put16(p, (unsigned)ids[i] & 0xffffu), put32(p, 2u + (uint32_t)w * (uint32_t)h);   /* the compression word, then raw rows */
    put_bytes(p, "8BIMnorm", 8);
    *(*p)++ = (uint8_t)l->opacity, *(*p)++ = 0, *(*p)++ = 0, *(*p)++ = 0;   /* opacity, clipping, flags, filler */
    const size_t n = strlen(l->name), padded = (1 + n + 3) / 4 * 4;
    put32(p, 4 + 4 + (uint32_t)padded + (l->lock ? 16u : 0u));   /* the extra data: no layer mask, no blending ranges, the name, the lock */
    put32(p, 0), put32(p, 0);
    *(*p)++ = (uint8_t)n;
    put_bytes(p, l->name, n);
    for (size_t i = 1 + n; i < padded; ++i) *(*p)++ = 0;
    if (l->lock) put_bytes(p, "8BIMlspf", 8), put32(p, 4), put32(p, 0x80000000u);
}

/* the layer's planes, raw, in the records' order */
static void layer_planes(uint8_t **p, const PsdOutLayer *l, size_t pixels)
{
    static const int from[4] = { 3, 0, 1, 2 };
    for (int k = l->alpha ? 0 : 1; k < 4; ++k) {
        put16(p, 0);
        for (size_t i = 0; i < pixels; ++i) *(*p)++ = l->rgba != NULL ? l->rgba[4 * i + (size_t)from[k]] : from[k] == 3 ? 0 : 255;
    }
}

/* the merged picture, raw */
static void merged(uint8_t **p, const PsdOutLayer *layers, int count, size_t pixels)
{
    put16(p, 0);
    for (size_t c = 0; c < 3; ++c)
        for (size_t i = 0; i < pixels; ++i) {
            unsigned v = layers[0].rgba != NULL ? layers[0].rgba[4 * i + c] : 255u;
            for (int k = 1; k < count; ++k) {
                if (layers[k].rgba == NULL) continue;
                const unsigned a = layers[k].rgba[4 * i + 3] * (unsigned)layers[k].opacity / 255u;
                v = (v * (255u - a) + layers[k].rgba[4 * i + c] * a) / 255u;
            }
            *(*p)++ = (uint8_t)v;
        }
}

uint8_t *psd_write(const PsdOutLayer *layers, int count, int w, int h, size_t *len)
{
    if (count < 1 || count > MAX_LAYERS || w < 1 || h < 1 || w > MAX_SIDE || h > MAX_SIDE) return NULL;
    const size_t px = (size_t)w * (size_t)h;
    const size_t total = 64 + (size_t)count * (RECORD_MOST + 4 * (2 + px)) + 2 + 3 * px;
    uint8_t *out = malloc(total), *p = out;
    if (out == NULL) return NULL;
    put_bytes(&p, "8BPS", 4), put16(&p, 1);
    memset(p, 0, 6), p += 6;
    put16(&p, 3), put32(&p, (uint32_t)h), put32(&p, (uint32_t)w), put16(&p, 8), put16(&p, 3);   /* 3 channels, 8 bits, RGB */
    put32(&p, 0), put32(&p, 0);   /* no colour mode data, no image resources */
    uint8_t *section_len = p;
    p += 4;
    uint8_t *info_len = p;
    p += 4;
    uint8_t *info_start = p;
    put16(&p, (unsigned)count);
    for (int i = 0; i < count; ++i) layer_record(&p, &layers[i], w, h);
    for (int i = 0; i < count; ++i) layer_planes(&p, &layers[i], px);
    if ((size_t)(p - info_start) % 2 != 0) *p++ = 0;
    uint8_t *q = info_len;
    put32(&q, (uint32_t)(p - info_start));
    put32(&p, 0);   /* no global layer mask */
    q = section_len;
    put32(&q, (uint32_t)(p - info_start) + 4);   /* the layer info's length word, its bytes and the global mask word */
    merged(&p, layers, count, px);
    *len = (size_t)(p - out);
    return out;
}

uint8_t *psd_write_masked(const char *base, const uint8_t *rgba, const uint8_t *mask, int w, int h, size_t *len)
{
    if (rgba == NULL) return NULL;
    const PsdOutLayer layers[2] = { { base, rgba, 0, 255, 1 }, { "mask", mask, 1, 128, 0 } };
    return psd_write(layers, 2, w, h, len);
}

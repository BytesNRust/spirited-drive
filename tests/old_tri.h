/* A synthetic Action Ware 6 TRI (version 0x10) for the tests: no Action Ware or CD bytes. */
#ifndef TNFS_TEST_OLD_TRI_H
#define TNFS_TEST_OLD_TRI_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum {
    OLD_NODES = 0x12F8, OLD_BRIGHT = 0x16478, OLD_OBJECTS = 0x16B80, OLD_TERRAIN = 0x1B000, OLD_STRIDE = 1364,
    OLD_ROWS = 48, OLD_ROW_STEP = 144,
    NODE_BYTES = 36, DESCS = 64, OBJ_CHUNK = 12 + DESCS * 16 + 1000 * 16,
    WORD_28 = 0x2f, METRE = 0x10000
};

static inline void put_u16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static inline void put_u32(uint8_t *p, uint32_t v)
{
    put_u16(p, v);
    put_u16(p + 2, v >> 16);
}

static inline size_t old_size(int segments)
{
    return (size_t)OLD_TERRAIN + (size_t)segments * OLD_STRIDE;
}

static inline uint8_t *node_at(uint8_t *f, int node)
{
    return f + OLD_NODES + (size_t)node * NODE_BYTES + 8;
}

static inline uint8_t *point_at(uint8_t *f, int segment, int row, int point)
{
    return f + OLD_TERRAIN + (size_t)segment * OLD_STRIDE + OLD_ROWS + OLD_ROW_STEP * row + 12 * point;
}

static inline void set_vec(uint8_t *p, int32_t x, int32_t y, int32_t z)
{
    put_u32(p, (uint32_t)x);
    put_u32(p + 4, (uint32_t)y);
    put_u32(p + 8, (uint32_t)z);
}

static inline int32_t i32_at(const uint8_t *p)
{
    return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}

/* a road along z, 6 m a node; row point i at x = node + (i - 5) metres and a bit that does not fit 1/128 m */
static inline uint8_t *build_old(int segments, int circuit)
{
    uint8_t *f = calloc(1, old_size(segments));
    if (f == NULL) return NULL;
    f[0] = 0x10;
    put_u16(f + 4, (uint32_t)circuit);
    put_u16(f + 6, (uint32_t)segments);
    put_u16(f + 0x18, 7);
    put_u16(f + 0x20, 9);
    put_u32(f + 0x24, (uint32_t)segments * OLD_STRIDE);
    for (int n = 0; n < segments * 4; n++) set_vec(node_at(f, n), 100 * METRE, -3 * METRE, n * 6 * METRE);
    for (int i = 0; i < 1800; i++) f[OLD_BRIGHT + i] = (uint8_t)(i * 7);
    uint8_t *o = f + OLD_OBJECTS;
    put_u32(o, DESCS);
    put_u32(o + 4, 1000);
    memcpy(o + 8, "OBJS", 4);
    put_u32(o + 12, OBJ_CHUNK);
    for (int i = 0; i < DESCS * 16; i++) o[20 + i] = (uint8_t)(i * 3);
    uint8_t *scenery = o + 20 + DESCS * 16;
    put_u32(scenery, 5);
    scenery[4] = 1;
    put_u32(scenery + 16, 0xffffffffu);
    for (int s = 0; s < segments; s++) {
        uint8_t *c = f + OLD_TERRAIN + (size_t)s * OLD_STRIDE;
        memcpy(c, "TRKD", 4);
        put_u32(c + 4, circuit ? 1352 : 1348); /* as the AW6 files: rings carry four bytes more */
        put_u32(c + 8, (uint32_t)s);
        c[12] = 0x44;
        c[13] = 0xc3;
        for (int i = 0; i < 10; i++) c[14 + i] = (uint8_t)(s * 10 + i);
        for (int r = 0; r < 4; r++) {
            for (int i = 0; i < 11; i++) {
                set_vec(point_at(f, s, r, i), 100 * METRE + (i - 5) * METRE + 300 + i, -3 * METRE - i * 100, (s * 4 + r) * 6 * METRE - 17);
            }
        }
    }
    return f;
}

#endif

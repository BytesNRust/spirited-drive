#include "formats/tri_upgrade.h"

#include "formats/le.h"
#include "formats/tri.h"

#include <math.h>
#include <string.h>

enum {
    OLD_VERSION = 0x10,
    OLD_NODES = 0x12F8,
    OLD_BRIGHT = 0x16478,
    OLD_OBJECTS = 0x16B80, /* descriptor count, scenery slots, then the chunk */
    OLD_TERRAIN = 0x1B000,
    OLD_STRIDE = 1364,
    OLD_ROWS = 48,
    OLD_ROW_STEP = 144,
    OLD_ROWS_END = OLD_ROWS + 3 * OLD_ROW_STEP + 11 * 12,
    OBJECTS_HEAD = 8,      /* the two counts before the chunk */
    CHUNK_HEAD = 12,

    NEW_HEADER = 0x2C,
    NEW_TABLE = 0x2C,
    NEW_NODES = 0x98C,
    NEW_BRIGHT = 0x15B0C,
    NEW_OBJECTS = 0x16214,
    NODE_SIZE = 36,
    NODE_BYTES = TRI_NODE_CAPACITY * NODE_SIZE,
    BRIGHT_BYTES = TRI_SEGMENT_CAPACITY * 3,
    ROW_SIZE = 66,
    ROW_POINTS = 11,
    LEFT_START = 6,        /* point 6 steps from the middle, not from point 5 */
    GAP_WARN_M = 10
};

static uint16_t rd_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static void wr_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

/* the longest object chunk the CD's layout has room for: 64 descriptors and 1000 placements */
enum { NEW_OBJECT_BYTES = OBJECTS_HEAD + CHUNK_HEAD + 64 * TRI_DESCRIPTOR_SIZE + TRI_SCENERY_NARROW * TRI_SCENERY_SIZE };

static int32_t rd_i32(const uint8_t *p)
{
    return (int32_t)le_u32(p);
}

static void wr_u32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

static size_t object_bytes(const uint8_t *src)
{
    return OBJECTS_HEAD + (size_t)le_u32(src + OLD_OBJECTS + OBJECTS_HEAD + 4);
}

size_t tri_upgrade_size(uint32_t segments)
{
    return (size_t)NEW_OBJECTS + NEW_OBJECT_BYTES + (size_t)segments * TRI_SEGMENT_SIZE;
}

static TriUpgradeResult check(const uint8_t *src, size_t size)
{
    if (size < 1) return TRI_UPGRADE_ERR_SHORT;
    if (src[0] != OLD_VERSION) return TRI_UPGRADE_ERR_VERSION;
    if (size < OLD_TERRAIN) return TRI_UPGRADE_ERR_SHORT;
    const uint32_t ring = rd_u16(src + 4), segments = rd_u16(src + 6);
    if (segments == 0 || segments > TRI_SEGMENT_CAPACITY || ring > segments || le_u32(src + 0x24) != segments * OLD_STRIDE) return TRI_UPGRADE_ERR_COUNTS;
    if (size < OLD_TERRAIN + (size_t)segments * OLD_STRIDE) return TRI_UPGRADE_ERR_SHORT;

    const uint8_t *objects = src + OLD_OBJECTS;
    const uint32_t chunk = le_u32(objects + OBJECTS_HEAD + 4);
    if (memcmp(objects + OBJECTS_HEAD, "OBJS", 4) != 0 || chunk < CHUNK_HEAD || chunk > NEW_OBJECT_BYTES - OBJECTS_HEAD) return TRI_UPGRADE_ERR_OBJECTS;
    if (le_u32(objects) > (chunk - CHUNK_HEAD) / TRI_DESCRIPTOR_SIZE) return TRI_UPGRADE_ERR_OBJECTS;

    for (uint32_t s = 0; s < segments; s++) {
        const uint8_t *c = src + OLD_TERRAIN + (size_t)s * OLD_STRIDE;
        if (memcmp(c, "TRKD", 4) != 0 || le_u32(c + 4) < OLD_ROWS_END - CHUNK_HEAD || le_u32(c + 4) > OLD_STRIDE - CHUNK_HEAD) return TRI_UPGRADE_ERR_SEGMENT; /* 1348 in a stage, 1352 in a ring */
    }
    return TRI_UPGRADE_OK;
}

/* One row: int16 steps of 1/128 m along the chain. Each step starts from where the steps before it really ended, so what a cut step loses is not carried on. */
static void convert_row(const uint8_t *points, const uint8_t *node, uint8_t *row, TriUpgradeReport *report)
{
    int64_t at[ROW_POINTS][3]; /* reached, in 1/128 m from the node */
    for (int i = 0; i < ROW_POINTS; i++) {
        const int from = i == LEFT_START ? 0 : i - 1;
        for (int k = 0; k < 3; k++) {
            const int64_t want = ((int64_t)rd_i32(points + 12 * i + 4 * k) - rd_i32(node + 4 * k)) >> 9;
            const int64_t start = i == 0 ? 0 : at[from][k];
            int64_t step = want - start;
            if (step < INT16_MIN || step > INT16_MAX) {
                step = step < 0 ? INT16_MIN : INT16_MAX;
                report->clamped++;
            }
            at[i][k] = start + step;
            wr_u16(row + 6 * i + 2 * k, (uint16_t)step);
        }
    }
}

static uint32_t ring_gap(const uint8_t *nodes, uint32_t ring)
{
    if (ring == 0) return 0;
    const uint8_t *first = nodes + 8, *last = nodes + (size_t)(ring * TRI_NODES_PER_SEGMENT - 1) * NODE_SIZE + 8;
    double sum = 0;
    for (int k = 0; k < 3; k++) {
        const double d = ((double)rd_i32(last + 4 * k) - rd_i32(first + 4 * k)) / 65536.0;
        sum += d * d;
    }
    const uint32_t metres = (uint32_t)sqrt(sum);
    return metres >= GAP_WARN_M ? metres : 0;
}

TriUpgradeResult tri_upgrade(const uint8_t *src, size_t size, uint32_t word_28, uint8_t *dst, size_t cap, size_t *len, TriUpgradeReport *report)
{
    const TriUpgradeResult bad = check(src, size);
    if (bad != TRI_UPGRADE_OK) return bad;
    const uint32_t segments = rd_u16(src + 6);
    const size_t objects = object_bytes(src);
    const size_t terrain = NEW_OBJECTS + objects;
    const size_t total = terrain + (size_t)segments * TRI_SEGMENT_SIZE;
    if (cap < total) return TRI_UPGRADE_ERR_SPACE;

    memset(dst, 0, total);
    memcpy(dst, src, NEW_HEADER);
    dst[0] = TRI_VERSION;
    wr_u32(dst + 0x24, segments * TRI_SEGMENT_SIZE);
    wr_u32(dst + 0x28, word_28);
    for (uint32_t i = 0; i < TRI_SEGMENT_CAPACITY; i++) wr_u32(dst + NEW_TABLE + 4 * i, i * TRI_SEGMENT_SIZE);
    memcpy(dst + NEW_NODES, src + OLD_NODES, NODE_BYTES);
    memcpy(dst + NEW_BRIGHT, src + OLD_BRIGHT, BRIGHT_BYTES);
    memcpy(dst + NEW_OBJECTS, src + OLD_OBJECTS, objects);
    memcpy(dst + NEW_OBJECTS + OBJECTS_HEAD, "SJBO", 4);

    TriUpgradeReport r = { 0, ring_gap(src + OLD_NODES, rd_u16(src + 4)) };
    for (uint32_t s = 0; s < segments; s++) {
        const uint8_t *in = src + OLD_TERRAIN + (size_t)s * OLD_STRIDE;
        uint8_t *out = dst + terrain + (size_t)s * TRI_SEGMENT_SIZE;
        memcpy(out, "TRKD", 4);
        wr_u32(out + 4, TRI_SEGMENT_SIZE - CHUNK_HEAD);
        memcpy(out + CHUNK_HEAD, in + CHUNK_HEAD, 12); /* a byte, the fence, the ten textures */
        for (uint32_t row = 0; row < TRI_NODES_PER_SEGMENT; row++) {
            const uint8_t *node = src + OLD_NODES + (size_t)(s * TRI_NODES_PER_SEGMENT + row) * NODE_SIZE + 8;
            convert_row(in + OLD_ROWS + OLD_ROW_STEP * row, node, out + 24 + ROW_SIZE * row, &r);
        }
    }
    *len = total;
    *report = r;
    return TRI_UPGRADE_OK;
}

const char *tri_upgrade_result_str(TriUpgradeResult result)
{
    switch (result) {
    case TRI_UPGRADE_OK: return "ok";
    case TRI_UPGRADE_ERR_VERSION: return "not a version 0x10 TRI";
    case TRI_UPGRADE_ERR_SHORT: return "the TRI is cut short";
    case TRI_UPGRADE_ERR_COUNTS: return "a count in the TRI header is out of range";
    case TRI_UPGRADE_ERR_OBJECTS: return "bad scenery block";
    case TRI_UPGRADE_ERR_SEGMENT: return "bad terrain chunk";
    case TRI_UPGRADE_ERR_SPACE: return "output buffer too small";
    }
    return "unknown error";
}

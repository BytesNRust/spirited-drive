#include "formats/hs_road.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { HEAD = 36, BLOCKS_AT = 28, COUNT_AT = 32, RECORD = 84, PER_BLOCK = 8, MIN_POINTS = 4, MAX_POINTS = 8000 };
enum { POSITION = 0, FORWARD = 24, RIGHT = 36, WALL_LEFT = 48, WALL_RIGHT = 52 };

static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static double f32(const uint8_t *p)
{
    const uint32_t bits = u32(p);
    float v;
    memcpy(&v, &bits, sizeof v);
    return (double)v;
}

static int read_record(const uint8_t *r, Nfs3RoadPoint *p)
{
    for (int i = 0; i < 3; ++i) {
        p->position[i] = f32(r + POSITION + 4 * i);
        p->forward[i] = f32(r + FORWARD + 4 * i);
        p->right[i] = f32(r + RIGHT + 4 * i);
        if (!isfinite(p->position[i]) || !isfinite(p->forward[i]) || !isfinite(p->right[i])) return 0;
    }
    p->wall_left = f32(r + WALL_LEFT);
    p->wall_right = f32(r + WALL_RIGHT);
    p->half = 0;
    return isfinite(p->wall_left) && isfinite(p->wall_right);
}

int hs_road_read(const uint8_t *data, size_t size, Nfs3RoadPoint **points, int *count, ExchangeError *err)
{
    const uint32_t n = size >= HEAD && memcmp(data, "\x58\x00\xef\xbe", 4) == 0 ? u32(data + COUNT_AT) : 0;
    Nfs3RoadPoint *out = NULL;
    if (n >= MIN_POINTS && n <= MAX_POINTS && (size - HEAD) / RECORD >= n && u32(data + BLOCKS_AT) == (n - 1) / PER_BLOCK) {
        out = malloc((size_t)n * sizeof *out);
        if (out == NULL) {
            exchange_fail(err, "out of memory");
            return 0;
        }
        for (uint32_t i = 0; i < n; ++i)
            if (!read_record(data + HEAD + (size_t)i * RECORD, &out[i])) {
                free(out);
                out = NULL;
                break;
            }
    }
    if (out == NULL) {
        exchange_fail(err, "not the .FRD of a Need for Speed High Stakes track, or a damaged one");
        return 0;
    }
    *points = out;
    *count = (int)n;
    return 1;
}

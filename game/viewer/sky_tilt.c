#include "viewer/sky_tilt.h"

#include <math.h>
#include <string.h>

#include "game/race/horizon.h"

enum { ASIDE = (1 << 24) / 18 };   /* the two far points the slope is taken from stand 20 degrees to each side */

int sky_tilt_offsets(const View *view, int world_shift, int32_t yaw, int32_t roll, const int32_t matrix[9], int width, int *offs)
{
    int32_t centre[2], left[2], right[2];
    double slope = 0.0;
    centre[0] = width / 2;
    if (roll != 0) {   /* a level camera: exactly today's picture, whatever the projection rounds */
        horizon_point(view, world_shift, yaw, matrix, centre);
        horizon_point(view, world_shift, yaw - ASIDE, matrix, left);
        horizon_point(view, world_shift, yaw + ASIDE, matrix, right);
        if (centre[0] != INT32_MIN && left[0] != INT32_MIN && right[0] != INT32_MIN && left[0] != right[0])
            slope = ((double)right[1] - left[1]) / ((double)right[0] - left[0]);
        slope = slope > 1.0 ? 1.0 : slope < -1.0 ? -1.0 : slope;
    }
    int most = 0;
    for (int x = 0; x < width; x++) {
        offs[x] = slope != 0.0 ? (int)lrint(slope * ((double)x - centre[0])) : 0;
        /* a point far out of the view (a roll-over) must not ask for a picture's worth of rows */
        offs[x] = offs[x] > width ? width : offs[x] < -width ? -width : offs[x];
        const int size = offs[x] < 0 ? -offs[x] : offs[x];
        most = size > most ? size : most;
    }
    return most;
}

/* the columns from `x` on that move as it does */
static int run(const int *offs, int x, int end)
{
    int n = 1;
    while (x + n < end && offs[x + n] == offs[x]) n++;
    return n;
}

void sky_tilt_bytes(uint8_t *pixels, int pitch, const int32_t box[4], const int *offs)
{
    for (int x = box[0], n; x < box[2]; x += n) {
        n = run(offs, x, box[2]);
        const int off = offs[x];
        /* from the far end of the move, so a row is read before it is written over */
        for (int i = 0; off != 0 && i < box[3] - box[1]; i++) {
            const int y = off > 0 ? box[3] - 1 - i : box[1] + i;
            int from = y - off;
            from = from < box[1] ? box[1] : from >= box[3] ? box[3] - 1 : from;
            if (from != y) memcpy(pixels + (size_t)y * pitch + x, pixels + (size_t)from * pitch + x, (size_t)n);
        }
    }
}

void sky_tilt_words(const uint32_t *level, int width, int height, int margin, const int *offs, uint32_t *out)
{
    /* a word at a time from a table: a steep bank makes runs of two or three words, too short to copy as runs */
    static ptrdiff_t from[8192];
    if (width > (int)(sizeof from / sizeof *from)) return;
    for (int x = 0; x < width; x++) {
        const int off = offs[x] > margin ? margin : offs[x] < -margin ? -margin : offs[x];
        from[x] = (ptrdiff_t)x - (ptrdiff_t)off * width;
    }
    enum { STRIP = 64 };   /* a strip of columns at a time: the rows it reads stay in the first cache */
    for (int left = 0; left < width; left += STRIP) {
        const int right = left + STRIP < width ? left + STRIP : width;
        for (int y = 0; y < height; y++)
            for (int x = left; x < right; x++) out[(size_t)y * width + x] = level[(ptrdiff_t)y * width + from[x]];
    }
}

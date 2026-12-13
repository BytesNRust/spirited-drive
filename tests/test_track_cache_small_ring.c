/* port: the segment window on a short circuit (the Studio's: 32 or 64 segments). The window slides until its head is `ahead` segments past the camera,
 * a distance folded into -ring/2..ring/2: an ahead of half the ring or more is never reached and the first frame never ended */
#include "game/race/track_cache.h"
#include "test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { RING_MAX = 64, BEHIND_MORE = 5, LOADS_MAX = 100000 };

typedef struct {
    uint8_t loaded[RING_MAX];
    int32_t mask;
    int loads;
} Seen;

static void note(void *ctx, int32_t segment)
{
    Seen *seen = ctx;
    seen->loaded[segment & seen->mask] = 1;
    if (++seen->loads > LOADS_MAX) {
        fprintf(stderr, "the window never ends on a ring of %d segments\n", seen->mask + 1);
        exit(1);
    }
}

/* the exe's 30 segments ahead, the draw distance's least and most (11, 58) */
static const int32_t AHEADS[] = { 11, 30, 58 };
static const int32_t RINGS[] = { 32, 64 };

static int missing(const Seen *seen, int32_t from, int32_t count)
{
    int n = 0;
    for (int32_t i = 0; i < count; i++) n += !seen->loaded[(from + i) & seen->mask];
    return n;
}

/* a race from any segment, both ways round: every call returns, the first one with the road ahead loaded */
static void test_a_short_ring_loads_and_slides(int32_t ring, int32_t ahead)
{
    for (int32_t start = 0; start < ring; start++) {
        Seen seen = { .mask = ring - 1 };
        const TrackWindowOps ops = { &seen, note };
        TrackCacheWindow w = { TRACK_WINDOW_UNLOADED, 0, ahead + BEHIND_MORE, ahead, ring, ring - 1 };
        track_cache_window(&ops, &w, start);
        CHECK_EQ_INT(missing(&seen, start, ahead < ring ? ahead : ring), 0);
        for (int32_t i = 1; i <= 2 * ring; i++) {
            seen.loads = 0;
            track_cache_window(&ops, &w, (start + i) & seen.mask);
        }
        for (int32_t i = 2 * ring - 1; i >= 0; i--) {
            seen.loads = 0;
            track_cache_window(&ops, &w, (start + i) & seen.mask);
        }
        seen.loads = 0;
        track_cache_window(&ops, &w, (start + ring / 2) & seen.mask);   /* a jump across: a reset car */
    }
}

int main(void)
{
    for (size_t r = 0; r < sizeof RINGS / sizeof RINGS[0]; r++)
        for (size_t a = 0; a < sizeof AHEADS / sizeof AHEADS[0]; a++) test_a_short_ring_loads_and_slides(RINGS[r], AHEADS[a]);
    return TEST_REPORT();
}

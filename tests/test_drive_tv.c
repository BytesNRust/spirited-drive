/* The smoke's draws in a replay on the television cameras (drive_tv.h): a paused replay draws the same tick again, so
 * it draws the same numbers again and the smoke stays as it was; the next tick draws others. */

#include "game/viewer/drive_tv.h"
#include "game/sys/port_settings.h"
#include "test.h"

/* only the cameras ask for it, not the draws: the settings store and the platform under it stay out of this test */
int port_settings_profile(void) { return 0; }

static void draws(int32_t tick, int32_t *out)
{
    drive_tv_frame(tick);
    for (int i = 0; i < 8; i++) out[i] = drive_tv_rand(1000);
}

static int same(const int32_t *a, const int32_t *b)
{
    for (int i = 0; i < 8; i++)
        if (a[i] != b[i]) return 0;
    return 1;
}

int main(void)
{
    int32_t first[8], again[8], next[8];
    drive_tv_reset();
    draws(100, first);
    draws(100, again);
    draws(101, next);
    CHECK(same(first, again));
    CHECK(!same(first, next));
    return TEST_REPORT();
}

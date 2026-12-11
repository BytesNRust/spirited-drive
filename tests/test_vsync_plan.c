/* The swap interval chosen for a display's refresh and the game's rate. */
#include "game/platform/vsync_plan.h"
#include "test.h"

int main(void)
{
    CHECK_EQ_INT(vsync_plan_interval(60.0, 60), 1);
    CHECK_EQ_INT(vsync_plan_interval(59.94, 60), 1);
    CHECK_EQ_INT(vsync_plan_interval(60.0, 30), 2);
    CHECK_EQ_INT(vsync_plan_interval(120.0, 60), 2);
    CHECK_EQ_INT(vsync_plan_interval(144.0, 144), 1);
    CHECK_EQ_INT(vsync_plan_interval(240.0, 60), 4);
    CHECK_EQ_INT(vsync_plan_interval(240.0, 120), 2);
    CHECK_EQ_INT(vsync_plan_interval(119.88, 60), 2);
    CHECK_EQ_INT(vsync_plan_interval(144.0, 60), 0);    /* 72 or 48: not 60 */
    CHECK_EQ_INT(vsync_plan_interval(75.0, 60), 0);
    CHECK_EQ_INT(vsync_plan_interval(165.0, 144), 0);
    CHECK_EQ_INT(vsync_plan_interval(60.0, 120), 0);    /* a display slower than the game */
    CHECK_EQ_INT(vsync_plan_interval(0.0, 60), 0);      /* an unknown refresh */
    CHECK_EQ_INT(vsync_plan_interval(-5.0, 60), 0);
    CHECK_EQ_INT(vsync_plan_interval(60.0, 0), 0);
    CHECK_EQ_INT(vsync_plan_interval(61.8, 60), 0);     /* 3 % fast: the software pace stays */
    CHECK_EQ_INT(vsync_plan_interval(143.98, 144), 1);
    CHECK_EQ_INT(vsync_plan_interval(239.76, 60), 4);
    CHECK_EQ_INT(vsync_plan_interval(60.5, 60), 1);     /* under 1 % */
    CHECK_EQ_INT(vsync_plan_interval(60.7, 60), 0);
    /* with the vsync on the software clock only holds a loop that runs ahead of it by more than half a period */
    CHECK(vsync_cap_wait(16666666, 16666666) == 0);               /* on the clock */
    CHECK(vsync_cap_wait(0, 16666666) == 0);                      /* behind it (a display a little slower than the game) */
    CHECK(vsync_cap_wait(24999999, 16666666) == 0);               /* half a period ahead: still the vsync's */
    CHECK(vsync_cap_wait(30000000, 16666666) == 30000000 - 24999999);
    CHECK(vsync_cap_wait(66666664, 33333333) == 66666664 - 49999999);
    /* auto: the display's own rate; unknown, 0 or under the race's 30 steps: 60 */
    CHECK(refresh_auto_hz(0.0) == 60.0);
    CHECK(refresh_auto_hz(-1.0) == 60.0);
    CHECK(refresh_auto_hz(24.0) == 60.0);
    CHECK(refresh_auto_hz(1e9) == 60.0);
    CHECK(refresh_auto_hz(59.94) == 59.94);
    CHECK(refresh_auto_hz(143.98) == 143.98);
    CHECK(refresh_auto_hz(29.97) == 29.97);
    /* the race's frames beside a vsync: a present that waits is always due at once, also on a display a little slower or faster than the rate asked for */
    {
        const uint64_t p = 16666666;
        const uint64_t vblanks[] = { 16666666, 16683350, 16611295 };   /* 60.00, 59.94, 60.20 Hz */
        for (int d = 0; d < 3; d++) {
            uint64_t next = 0, now = 1000000000;
            int held = 0;
            for (int i = 0; i < 6000; i++) {
                next = vsync_frame_clock(next, now, p);   /* the present has returned */
                now += 1000000;                           /* the loop comes round */
                if (!vsync_frame_due(next, now, p)) held++;
                now += vblanks[d] - 1000000;              /* the next present waits for the vblank */
            }
            CHECK_EQ_INT(held, 0);
        }
        /* a present that does not wait: the clock holds the frames to the rate (never more than 1 % over it) */
        uint64_t next = 0, now = 1000000000;
        const uint64_t start = now;
        int shown = 0;
        while (now - start < 10000000000u) {
            if (vsync_frame_due(next, now, p)) shown++, next = vsync_frame_clock(next, now, p);
            now += 1000000;
        }
        CHECK(shown >= 595 && shown <= 606);
    }
    /* the race's frames on the timer path (software renderer, no vsync): the render and the present are inside the period, not added to it.
     * 60 Hz, 12 ms of work and present: about 60 frames a second, where "next = end of present + a period" gave about 34. */
    {
        const uint64_t p = 16666666, work = 12000000;
        for (int variant = 0; variant < 2; variant++) {
            uint64_t next = 0, now = 1000000000;
            const uint64_t start = now;
            int shown = 0;
            while (now - start < 10000000000u) {
                if (variant == 0 ? !vsync_frame_due(next, now, p) : now < next) { now += 1000000; continue; }   /* DRIVE_IDLE_MS */
                now += work, shown++;                                              /* render + present */
                next = variant == 0 ? vsync_frame_clock(next, now, p) : now + p;     /* 0: the clock; 1: the old rule, kept as the control */
            }
            if (variant == 0) CHECK(shown >= 595 && shown <= 606);
            else CHECK(shown < 400);   /* 12 + 16.7 + the idle ms: about 34 */
        }
    }
    return TEST_REPORT();
}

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
    return TEST_REPORT();
}

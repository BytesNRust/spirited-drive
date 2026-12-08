/* The race's steps by real time (drive_clock.h): 0043b9e8's countdown at the 90 Hz base, 3 then (short, short,
 * long) ticks a step: 30 a second on level 1, 9/7 of that on Turbo's level 3. */
#include "game/race/drive_clock.h"
#include "test.h"

int main(void)
{
    const DriveClock normal = drive_clock_of_level(1), turbo = drive_clock_of_level(3);
    CHECK_EQ_INT(normal.long_ticks, 3);
    CHECK_EQ_INT(normal.short_ticks, 3);
    CHECK_EQ_INT(turbo.long_ticks, 3);
    CHECK_EQ_INT(turbo.short_ticks, 2);
    /* level 1 is the port's 30 Hz: ms x 30 / 1000 */
    for (uint32_t ms = 0; ms < 20000; ms += 7) CHECK_EQ_INT(drive_clock_steps(&normal, ms), (int32_t)(ms * 30 / 1000));
    /* Turbo: steps end at base ticks 3, 5, 7, 10, 12, 14, 17 */
    const uint32_t ends[] = { 3, 5, 7, 10, 12, 14, 17 };
    for (int i = 0; i < 7; i++) {
        const uint32_t ms = (ends[i] * 1000 + 89) / 90;   /* the first ms at that base tick */
        CHECK_EQ_INT(drive_clock_steps(&turbo, ms), i + 1);
        CHECK_EQ_INT(drive_clock_steps(&turbo, ms - 1), i);
        CHECK_EQ_INT((int32_t)drive_clock_ms_of(&turbo, i + 1), (int32_t)ms);
    }
    /* a minute of Turbo is 9/7 of a normal minute's steps */
    CHECK_EQ_INT(drive_clock_steps(&turbo, 60000), 2314);
    CHECK_EQ_INT(drive_clock_ms_of(&normal, 30), 1000);
    /* other levels as 0043bb44 leaves them; an unknown one is level 1's */
    CHECK_EQ_INT(drive_clock_of_level(0).long_ticks, 4);
    CHECK_EQ_INT(drive_clock_of_level(9).short_ticks, 3);
    /* the harness's TNFS_CLOCK_RATE: 1 unset or odd, 2..8 as given, and never in a network race of the network */
    CHECK_EQ_INT((int32_t)drive_clock_rate_of(NULL, 0, 0), 1);
    CHECK_EQ_INT((int32_t)drive_clock_rate_of("4", 0, 0), 4);
    CHECK_EQ_INT((int32_t)drive_clock_rate_of("8", 0, 0), 8);
    CHECK_EQ_INT((int32_t)drive_clock_rate_of("9", 0, 0), 1);
    CHECK_EQ_INT((int32_t)drive_clock_rate_of("0", 0, 0), 1);
    CHECK_EQ_INT((int32_t)drive_clock_rate_of("-4", 0, 0), 1);
    CHECK_EQ_INT((int32_t)drive_clock_rate_of("fast", 0, 0), 1);
    CHECK_EQ_INT((int32_t)drive_clock_rate_of("4", 1, 0), 1);
    /* but a network race of a test's machines on one alone (TNFS_NET_LOOPBACK=1) runs at the rate, as the others do */
    CHECK_EQ_INT((int32_t)drive_clock_rate_of("4", 1, 1), 4);
    CHECK_EQ_INT((int32_t)drive_clock_rate_of("9", 1, 1), 1);
    CHECK_EQ_INT((int32_t)drive_clock_rate_of(NULL, 1, 1), 1);
    /* the harness's stall (TNFS_TEST_STALL_MS at race tick TNFS_TEST_STALL_AT): once, at or after that tick, only on the loopback */
    int stalled = 0;
    CHECK_EQ_INT((int32_t)drive_test_stall_ms("3000", "300", 1, 299, &stalled), 0);
    CHECK_EQ_INT((int32_t)drive_test_stall_ms("3000", "300", 1, 301, &stalled), 3000);
    CHECK_EQ_INT((int32_t)drive_test_stall_ms("3000", "300", 1, 302, &stalled), 0);   /* once */
    stalled = 0;
    CHECK_EQ_INT((int32_t)drive_test_stall_ms("3000", "300", 0, 301, &stalled), 0);   /* never off the loopback */
    CHECK_EQ_INT((int32_t)drive_test_stall_ms(NULL, "300", 1, 301, &stalled), 0);
    CHECK_EQ_INT((int32_t)drive_test_stall_ms("3000", NULL, 1, 301, &stalled), 0);
    CHECK_EQ_INT((int32_t)drive_test_stall_ms("0", "300", 1, 301, &stalled), 0);
    CHECK_EQ_INT((int32_t)drive_test_stall_ms("99999", "300", 1, 301, &stalled), 0);   /* above a minute: refused */
    CHECK_EQ_INT((int32_t)drive_test_stall_ms("3000", "-1", 1, 301, &stalled), 0);
    CHECK_EQ_INT(stalled, 0);
    /* a link host's catch-up: after a hold its clock lets at most `most` steps be due past the ones done, at every rate and level */
    const DriveClock *const clocks[] = { &normal, &turbo };
    for (int k = 0; k < 2; k++)
        for (uint32_t rate = 1; rate <= 8; rate++)
            for (int32_t done = 0; done < 400; done += 37) {
                const uint32_t base = 1000, now = base + drive_clock_ms_of(clocks[k], done) / rate;
                /* in step: the base stays */
                CHECK_EQ_INT((int32_t)drive_clock_catch_up_base(clocks[k], base, now, rate, done, 32), (int32_t)base);
                CHECK_EQ_INT((int32_t)drive_clock_catch_up_base(clocks[k], base, now + 500 / rate, rate, done, 32), (int32_t)base);
                /* 5 s held: the base moves on, and exactly `most` steps are due */
                const uint32_t late = now + 5000, moved = drive_clock_catch_up_base(clocks[k], base, late, rate, done, 32);
                CHECK(moved > base);
                CHECK_EQ_INT(drive_clock_steps(clocks[k], (late - moved) * rate), done + 32);
            }
    /* a clock behind the steps done (a race start, a pause) is left alone */
    CHECK_EQ_INT((int32_t)drive_clock_catch_up_base(&normal, 1000, 1000, 1, 90, 32), 1000);
    /* a pass: a host's (most 32) held 5 s has 32 steps due past the 90 done, its base moved on; uncapped (-1), the whole hold's */
    const uint32_t at90 = 1000 + drive_clock_ms_of(&normal, 90);
    const DriveClockDue host = drive_clock_due(&normal, 1000, at90 + 5000, 1, 90, 32);
    CHECK(host.base_ms > 1000);
    CHECK_EQ_INT(host.timer, 90 + 32);
    const DriveClockDue guest = drive_clock_due(&normal, 1000, at90 + 5000, 1, 90, -1);
    CHECK_EQ_INT((int32_t)guest.base_ms, 1000);
    CHECK_EQ_INT(guest.timer, drive_clock_steps(&normal, drive_clock_ms_of(&normal, 90) + 5000));
    CHECK(guest.timer > 90 + 32);
    return TEST_REPORT();
}

/* The frames between the race's fixed steps (drive_interp.h): a pose blended between two steps and put back after
 * the draw, and the jumps that are shown as they are. */
#include "viewer/drive_interp.h"
#include "race/drive_clock.h"
#include "test.h"

#include <string.h>

static RaceSim sim;

static void place(int32_t x, int32_t heading, int32_t eye_x, int32_t kind, int32_t tick)
{
    Car *car = sim.race.cars[0];
    car->x = x, car->y = 2 * x, car->z = -x;
    car->heading = heading, car->draw_pitch = heading, car->draw_roll = 0, car->tilt_x = 0, car->tilt_z = 0;
    car->steer = x / 4;
    sim.race.chase.position[0] = eye_x, sim.race.chase.position[1] = 0, sim.race.chase.position[2] = 0;
    sim.race.chase.angles[1] = heading;
    sim.race.chase.kind = kind;
    sim.race.tick = tick;
}

/* Two minutes of a vsync-paced race (issue 417): the loop wakes on each vblank of a display at `mhz` thousandths of a Hz, up to 1 ms late
 * (a fixed pseudo-random wake), runs the steps the ms clock has due, and draws one frame, blended by the time since its anchor: the
 * step's due time (drive_clock_anchor_ms) or, with `ran`, the time it ran. A frame at 60 Hz shows half a step more than the one before;
 * the frames counted are those that move less than a quarter or more than three quarters of a step: a pose held or skipped while the
 * counter stays at 60. */
static int uneven_frames(uint32_t mhz, int ran)
{
    const DriveClock c = drive_clock_of_level(1);
    uint32_t seed = 417;
    int32_t done = 0, last = 0, uneven = 0;
    uint32_t anchor = 0;
    for (uint64_t k = 1; k <= (uint64_t)mhz * 120 / 1000; k++) {
        seed = seed * 1103515245u + 12345u;
        const uint32_t now = (uint32_t)((k * 1000000000u / mhz + (seed >> 16) % 1000) / 1000);
        const int32_t timer = drive_clock_steps(&c, now);
        if (timer > done) done = timer, anchor = ran ? now : drive_clock_anchor_ms(&c, 0, 1, timer, now);
        if (done < 2) continue;
        const int32_t alpha = drive_interp_alpha((uint64_t)(now - anchor) * DRIVE_CLOCK_BASE_HZ * 3,
                                                 1000u * (uint32_t)drive_clock_round_ticks(&c));
        const int32_t shown = (done - 1) * DRIVE_INTERP_ONE + alpha, moved = shown - last;
        if (last != 0 && (moved < DRIVE_INTERP_ONE / 4 || moved > DRIVE_INTERP_ONE * 3 / 4)) uneven++;
        last = shown;
    }
    return uneven;
}

int main(void)
{
    memset(&sim, 0, sizeof sim);
    for (int i = 0; i < RACE_CARS; i++) sim.race.cars[i] = &sim.slots[i].car;
    sim.count = 1;
    sim.race.chase.car = sim.race.cars[0];   /* the camera follows it */

    DriveInterpPose a, b, saved;
    place(0x100000, 0xfff000, 0x100000, 5, 10);
    drive_interp_capture(&a, &sim);
    place(0x180000, 0x001000, 0x180000, 5, 12);
    drive_interp_capture(&b, &sim);
    const RaceSim before = sim;

    /* the ends are the steps themselves */
    drive_interp_apply(&sim, &a, &b, 0, &saved);
    CHECK_EQ_INT(sim.race.cars[0]->x, 0x100000);
    CHECK_EQ_INT(sim.race.cars[0]->heading, 0xfff000);
    drive_interp_restore(&sim, &saved);
    CHECK(memcmp(&sim, &before, sizeof sim) == 0);
    drive_interp_apply(&sim, &a, &b, 0x10000, &saved);
    CHECK_EQ_INT(sim.race.cars[0]->x, 0x180000);
    CHECK_EQ_INT(sim.race.chase.position[0], 0x180000);
    drive_interp_restore(&sim, &saved);

    /* halfway, and a 24-bit angle the short way round, through 0 */
    drive_interp_apply(&sim, &a, &b, 0x8000, &saved);
    const Car *mid = sim.race.cars[0];
    CHECK_EQ_INT(mid->x, 0x140000);
    CHECK_EQ_INT(mid->y, 0x280000);
    CHECK_EQ_INT(mid->z, -0x140000);
    CHECK_EQ_INT(mid->steer, 0x50000);
    CHECK_EQ_INT(mid->heading & 0xffffff, 0);
    CHECK_EQ_INT(sim.race.chase.position[0], 0x140000);
    CHECK_EQ_INT(sim.race.chase.angles[1] & 0xffffff, 0);
    drive_interp_restore(&sim, &saved);
    CHECK(memcmp(&sim, &before, sizeof sim) == 0);

    /* the eye's node: the older step's for the whole interval, the newer's never: the track drawn from it starts at or
     * behind the blended eye (the newer node's segment may begin past it), and the car rows of a frame are flagged
     * against the node of the step's first frame, so a frame at alpha ONE (the newer pose) must keep that node too;
     * put back after */
    sim.race.chase.node = 40;
    drive_interp_capture(&a, &sim);
    sim.race.chase.node = 41;
    drive_interp_capture(&b, &sim);
    drive_interp_apply(&sim, &a, &b, 0x8000, &saved);
    CHECK_EQ_INT(sim.race.chase.node, 40);
    drive_interp_restore(&sim, &saved);
    CHECK_EQ_INT(sim.race.chase.node, 41);
    drive_interp_apply(&sim, &a, &b, 0x10000, &saved);
    CHECK_EQ_INT(sim.race.chase.node, 40);
    drive_interp_restore(&sim, &saved);
    /* Turbo's 3-tick gap (33 ms) outlasts its round's average step (1000 x 7 / 270 = 25.9 ms): the alpha of a frame
     * 30 ms after the step is already ONE, with the newer pose and the older node */
    const int32_t turbo_alpha = drive_interp_alpha(30u * 90u * 3u, 1000u * 7u);
    CHECK_EQ_INT(turbo_alpha, DRIVE_INTERP_ONE);
    drive_interp_apply(&sim, &a, &b, turbo_alpha, &saved);
    CHECK_EQ_INT(sim.race.chase.node, 40);
    drive_interp_restore(&sim, &saved);
    CHECK_EQ_INT(sim.race.chase.node, 41);
    sim.race.chase.node = 0;
    place(0x100000, 0xfff000, 0x100000, 5, 10);
    drive_interp_capture(&a, &sim);
    place(0x180000, 0x001000, 0x180000, 5, 12);
    drive_interp_capture(&b, &sim);

    /* a normal step is not a jump */
    CHECK_EQ_INT(drive_interp_snap(&a, &b), 0);
    /* the jumps: the followed car moved too far, the eye moved too far, another camera kind, ticks not consecutive, no pose */
    DriveInterpPose j = b;
    j.pos[0][0] = a.pos[0][0] + 0x200001;
    CHECK_EQ_INT(drive_interp_snap(&a, &j), 1);
    j = b, j.eye[2] = a.eye[2] + 0x400001;
    CHECK_EQ_INT(drive_interp_snap(&a, &j), 1);
    j = b, j.chase_kind = 6;
    CHECK_EQ_INT(drive_interp_snap(&a, &j), 1);
    j = b, j.tick = a.tick + 6;
    CHECK_EQ_INT(drive_interp_snap(&a, &j), 1);
    j = b, j.tick = a.tick;
    CHECK_EQ_INT(drive_interp_snap(&a, &j), 1);
    DriveInterpPose none = a;
    none.valid = 0;
    CHECK_EQ_INT(drive_interp_snap(&none, &b), 1);

    /* issue 417: traffic moved by the road (ai_place_car) is that one car's jump, not the frame's: it stays where the newer step has it,
     * the followed car, the others and the eye are blended. Only the followed car's jump shows the whole step as it is */
    place(0x100000, 0, 0x100000, 5, 10);
    sim.race.cars[1]->x = 0x100000, sim.race.cars[2]->x = 0x100000;
    drive_interp_capture(&a, &sim);
    place(0x180000, 0, 0x180000, 5, 11);
    sim.race.cars[1]->x = 0x100000 + 240 * 0x10000, sim.race.cars[2]->x = 0x180000;
    drive_interp_capture(&b, &sim);
    CHECK_EQ_INT(drive_interp_snap(&a, &b), 0);
    drive_interp_apply(&sim, &a, &b, 0x8000, &saved);
    CHECK_EQ_INT(sim.race.cars[0]->x, 0x140000);
    CHECK_EQ_INT(sim.race.cars[1]->x, 0x100000 + 240 * 0x10000);
    CHECK_EQ_INT(sim.race.cars[2]->x, 0x140000);
    CHECK_EQ_INT(sim.race.chase.position[0], 0x140000);
    drive_interp_restore(&sim, &saved);
    /* and the line for the log (TNFS_FRAME_STATS) names what was not blended */
    char why[160];
    CHECK(drive_interp_why(&a, &b, why, sizeof why) > 0);
    CHECK(strcmp(why, "1 car not blended (car 1 jumped 240 m)") == 0);
    j = b, j.present[2] = 0;
    CHECK_EQ_INT(drive_interp_snap(&a, &j), 0);
    CHECK(drive_interp_why(&a, &j, why, sizeof why) > 0);
    CHECK(strcmp(why, "2 cars not blended (car 1 jumped 240 m, car 2 present changed)") == 0);
    j = b, j.pos[0][0] = a.pos[0][0] + 40 * 0x10000;
    CHECK_EQ_INT(drive_interp_snap(&a, &j), 1);
    CHECK(drive_interp_why(&a, &j, why, sizeof why) > 0);
    CHECK(strcmp(why, "snapped: followed car 0 jumped 40 m; 1 car not blended (car 1 jumped 240 m)") == 0);
    j = a, j.tick = a.tick + 1, j.eye[0] = a.eye[0] + 0x400001;
    CHECK(drive_interp_why(&a, &j, why, sizeof why) > 0);
    CHECK(strcmp(why, "snapped: eye jumped 64 m") == 0);
    j = a, j.tick = a.tick + 6;
    CHECK(drive_interp_why(&a, &j, why, sizeof why) > 0);
    CHECK(strcmp(why, "snapped: 6 ticks") == 0);
    j = a, j.tick = a.tick + 1;
    CHECK_EQ_INT(drive_interp_why(&a, &j, why, sizeof why), 0);

    /* alpha from the time since the step, held to 0..0x10000 */
    CHECK_EQ_INT(drive_interp_alpha(0, 1000), 0);
    CHECK_EQ_INT(drive_interp_alpha(500, 1000), 0x8000);
    CHECK_EQ_INT(drive_interp_alpha(2000, 1000), 0x10000);
    /* issue 417: from the step's due time every frame moves half a step, at any display near 60 Hz; from the time it ran, a vblank's
     * wait moves the picture by up to a frame, and as the display drifts against the clock the frames come uneven in bursts */
    const uint32_t displays[] = { 59940, 60000, 60020, 60050 };
    for (int i = 0; i < 4; i++) CHECK_EQ_INT(uneven_frames(displays[i], 0), 0);
    CHECK(uneven_frames(60020, 1) > 20);
    /* the anchor: the due time while the step runs within a step of it; a step held longer (a network wait), or not due, the time it ran */
    const DriveClock normal = drive_clock_of_level(1);
    CHECK_EQ_INT((int32_t)drive_clock_anchor_ms(&normal, 1000, 1, 30, 2000), 2000);
    CHECK_EQ_INT((int32_t)drive_clock_anchor_ms(&normal, 1000, 1, 30, 2016), 2000);
    CHECK_EQ_INT((int32_t)drive_clock_anchor_ms(&normal, 1000, 1, 30, 2033), 2000);
    CHECK_EQ_INT((int32_t)drive_clock_anchor_ms(&normal, 1000, 1, 30, 2034), 2034);
    CHECK_EQ_INT((int32_t)drive_clock_anchor_ms(&normal, 1000, 1, 30, 1999), 1999);
    CHECK_EQ_INT((int32_t)drive_clock_anchor_ms(&normal, 1000, 4, 30, 1250), 1250);   /* TNFS_CLOCK_RATE 4: a quarter of the ms */
    CHECK_EQ_INT((int32_t)drive_clock_anchor_ms(&normal, 1000, 4, 30, 1257), 1250);
    CHECK_EQ_INT((int32_t)drive_clock_anchor_ms(&normal, 1000, 1, 0, 1500), 1500);
    return TEST_REPORT();
}

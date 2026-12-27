/* The smoke's draws in a replay on the television cameras (drive_tv.h): a paused replay draws the same tick again, so
 * it draws the same numbers again and the smoke stays as it was; the next tick draws others. */

#include "game/viewer/drive_interp.h"
#include "game/viewer/drive_tv.h"
#include "formats/tri.h"
#include "game/race/tv_camera.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "tests/fake_tri.h"
#include "test.h"

#include <stdlib.h>

/* only the cameras ask for it, not the draws: the settings store and the platform under it stay out of this test */
static int profile = PROFILE_RESTOMOD;
int port_settings_profile(void) { return profile; }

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

static TriNode test_node(const void *race, int32_t node) { return race_node(race, node); }
static int test_segment(const void *tri, int32_t index, TrackSegment *out)
{
    const Tri *t = tri;
    const int32_t n = (int32_t)t->ring_segments;
    return n > 0 && track_decode_segment(t, (uint32_t)(((index % n) + n) % n), out) == TRI_OK;
}


/* the replay is heard from the camera that shows it; a race, another mode and the original's cameras from the race's own */
static void listener(void)
{
    static RaceState race;
    static Car car;
    static uint8_t file[1 << 20];
    static Tri tri;
    CHECK(fake_tri_write("drive_tv_test.tri", 4));
    FILE *fp = fopen("drive_tv_test.tri", "rb");
    const size_t size = fp != NULL ? fread(file, 1, sizeof file, fp) : 0;
    if (fp != NULL) fclose(fp);
    remove("drive_tv_test.tri");
    CHECK(tri_open(&tri, file, size) == TRI_OK);
    race.tri = &tri, race.cars[0] = &car, race.replay = 1;
    const TriNode at = race_node(&race, 20);
    car.x = at.position.x, car.y = at.position.y, car.z = at.position.z, car.node = 20;
    drive_tv_reset();
    drive_tv_press(&race);   /* auto to pan */
    drive_tv_listen(&race);
    const TvGround ground = { test_segment, &tri, NULL, 0 };
    const TvCamera pan = tv_camera_at(test_node, &race, &ground, TV_SHOT_PAN, (TvTarget){ car.x, car.y, car.z, car.node, 0, 0 }, race.tick);
    CHECK_EQ_INT(race.port_listener.on, 1);
    CHECK_EQ_INT(race.port_listener.tv, 1);
    CHECK_EQ_INT(race.port_listener.position[0], pan.position[0]);
    CHECK_EQ_INT(race.port_listener.position[2], pan.position[2]);
    CHECK_EQ_INT(race.port_listener.heading, pan.yaw);
    CHECK(race.port_listener.kind > 1);
    /* a frame between two steps is filmed at its own moment: the helicopter is where it is then, not where the last step left it */
    for (int i = 0; i < 2; i++) drive_tv_press(&race);   /* pan to the helicopter at the side */
    race.tick = 300;
    drive_tv_between(DRIVE_INTERP_ONE / 2);
    drive_tv_listen(&race);
    const TvCamera between = tv_camera_at(test_node, &race, &ground, TV_SHOT_HELI_SIDE, (TvTarget){ car.x, car.y, car.z, car.node, 0, 0 }, 299.5);
    CHECK_EQ_INT(race.port_listener.position[0], between.position[0]);
    CHECK_EQ_INT(race.port_listener.position[2], between.position[2]);
    drive_tv_between(DRIVE_INTERP_ONE);
    drive_tv_listen(&race);
    const TvCamera step = tv_camera_at(test_node, &race, &ground, TV_SHOT_HELI_SIDE, (TvTarget){ car.x, car.y, car.z, car.node, 0, 0 }, 300);
    CHECK_EQ_INT(race.port_listener.position[0], step.position[0]);
    CHECK_EQ_INT(race.port_listener.position[2], step.position[2]);
    CHECK(between.position[0] != step.position[0] || between.position[2] != step.position[2]);
    race.replay = 0;
    drive_tv_listen(&race);
    CHECK_EQ_INT(race.port_listener.on, 0);
    race.replay = 1, profile = 0;
    drive_tv_listen(&race);
    CHECK_EQ_INT(race.port_listener.on, 0);
    profile = PROFILE_RESTOMOD;
    for (int i = 0; i < 16 && drive_tv_label(&race) != NULL; i++) drive_tv_press(&race);   /* on to the original's cameras */
    race.port_listener.on = 1;
    drive_tv_listen(&race);
    CHECK_EQ_INT(race.port_listener.on, 0);
}

int main(void)
{
    listener();
    int32_t first[8], again[8], next[8];
    drive_tv_reset();
    draws(100, first);
    draws(100, again);
    draws(101, next);
    CHECK(same(first, again));
    CHECK(!same(first, next));
    return TEST_REPORT();
}

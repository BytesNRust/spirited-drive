/* port (tv_cameras): the original's views inside the television's automatic choice are the real ones: the pose the race's
 * own chase settles on (race_chase_settled), the screen's lens, the car's road node rather than the one it is drawn at, and
 * nothing of the race written.
 *   test_tv_classic SIMDATA_DIR */
#include "formats/tri.h"
#include "game/race/car_body.h"
#include "game/race/car_load.h"
#include "game/race/race_chase.h"
#include "game/race/race_sim.h"
#include "game/race/tv_camera.h"
#include "game/sys/port_profile.h"
#include "game/viewer/drive_tv.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SETTLE = 900, START_NODE = 300, SINGLE_RACE = 2, SEED = 0x2468ace, TILT = 0x30000, ASIDE = 0x28000 };

/* the television's in Restomod; the settings store and the platform under it stay out of this test */
int port_settings_profile(void) { return PROFILE_RESTOMOD; }

static RaceSim sim;
static CarPdn pdns[RACE_PLAYERS];

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) return NULL;
    uint8_t *data = NULL;
    long length = fseek(fp, 0, SEEK_END) == 0 ? ftell(fp) : -1;
    if (length > 0 && fseek(fp, 0, SEEK_SET) == 0 && (data = malloc((size_t)length)) != NULL &&
        fread(data, 1, (size_t)length, fp) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(fp);
    *size = data != NULL ? (size_t)length : 0;
    return data;
}

/* a car on the road at `node`, off its middle, climbing and leaning a little */
static void place(Car *car, const RaceState *race, int32_t node)
{
    const TriNode a = race_node(race, node);
    car->x = a.position.x + ASIDE;
    car->y = a.position.y;
    car->z = a.position.z;
    car->node = car->draw_node = node;
    car->lateral = 0x6000;
    car->yaw = (int32_t)(a.orientation * 0x400 + 0x20000) & 0xffffff;
    car->pitch = car->draw_pitch = TILT;
    car->roll = car->draw_roll = -TILT;
}

/* the real chase: the same car, followed and ticked until its glides are over */
static void test_the_views_are_the_chases_own(void)
{
    static RaceState real, before;
    RaceState *race = &sim.race;
    Car *car = race->cars[race_slot(race->player)];
    place(car, race, START_NODE);
    for (int32_t kind = 1; kind <= TV_CLASSIC_VIEWS; kind++) {
        real = *race;
        real.port_follow_camera = 0, real.select_view = NULL;
        real.chase.car = NULL;
        race_chase_follow(&real, &real.chase, car, kind);
        for (int i = 0; i < SETTLE; i++) race_chase_tick(&real, &real.chase);
        race->port_follow_camera = 1;   /* the player's follow camera is not the original's view */
        before = *race;
        RaceChase view;
        race_chase_settled(race, car, kind, &view);
        CHECK_EQ_INT(memcmp(&before, race, sizeof before), 0);
        CHECK_EQ_INT(view.kind, kind);
        CHECK_EQ_INT(view.node, real.chase.node);
        for (int i = 0; i < 3; i++) {
            CHECK(llabs((long long)view.position[i] - real.chase.position[i]) < 0x1000);
            CHECK(llabs((long long)view.angles[i] - real.chase.angles[i]) <= 0x400);   /* a step: the chase's eased heading never lands */
        }
        CHECK(view.camera != NULL && view.camera->fov == real.chase.camera->fov);
        race->port_follow_camera = 0;
    }
}

/* a road node in the automatic choice's stretch for the classic `shot` */
static int32_t node_of(int circuit, TvShot shot)
{
    for (int32_t n = 60; n < 8000; n++)
        if (tv_camera_auto(circuit, n) == shot) return n;
    return -1;
}

static void test_auto_shows_them_with_the_screens_lens(void)
{
    RaceState *race = &sim.race;
    race->replay = 1;
    race->viewed = race_slot(race->player);
    Car *car = race->cars[race->viewed];
    drive_tv_reset();
    for (int s = TV_SHOT_BUMPER; s < TV_SHOTS_ALL; s++) {
        const int32_t node = node_of(race->circuit, (TvShot)s);
        CHECK(node >= 0);
        if (node < 0) continue;
        place(car, race, node);
        PortedCamera cam = { 0 }, moved = { 0 };
        DriveTvFrame frame;
        CHECK_EQ_INT(drive_tv_camera(race, &cam, &frame), 1);
        CHECK_EQ_INT(frame.lens, 0);   /* the screen's own lens, widened as the player has it */
        CHECK(frame.view != NULL);
        if (frame.view != NULL) CHECK_EQ_INT(frame.view->kind, s - TV_SHOT_BUMPER + 1);
        car->draw_node = node - 3;   /* the drawing's node moves after the camera: the camera does not follow it */
        CHECK_EQ_INT(drive_tv_camera(race, &moved, &frame), 1);
        CHECK_EQ_INT(memcmp(&cam, &moved, sizeof cam), 0);
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: test_tv_classic SIMDATA_DIR\n");
        return 2;
    }
    char path[512];
    snprintf(path, sizeof path, "%s/MISC/TR2.TRI", argv[1]);
    size_t size = 0;
    uint8_t *tri_file = read_file(path, &size);
    Tri tri;
    if (tri_file == NULL || tri_open(&tri, tri_file, size) != TRI_OK) {
        printf("skip (no %s)\n", path);
        free(tri_file);
        return 0;
    }
    snprintf(path, sizeof path, "%s/CARSPECS/%s.PBS", argv[1], car_model_names[0]);
    uint8_t *file = read_file(path, &size);
    CarSpecs specs;
    const int read = file != NULL && car_specs_read(&specs, file, size);
    free(file);
    if (!read) {
        printf("skip (no %s)\n", path);
        free(tri_file);
        return 0;
    }
    RaceField field;
    memset(&field, 0, sizeof field);
    field.racers = RACE_PLAYERS;
    field.race_type = SINGLE_RACE;
    field.seed = SEED;
    for (int i = 0; i < RACE_PLAYERS; i++) {
        snprintf(field.entries[i].name, sizeof field.entries[i].name, "Car%d", i);
        field.entries[i].car = i;
        field.entries[i].automatic = 1;
        snprintf(path, sizeof path, "%s/CARFAMS/%s.PDN", argv[1], car_model_names[i]);
        uint8_t *f = read_file(path, &size);
        const int ok = f != NULL && car_pdn_read(&pdns[i], f, size);
        free(f);
        if (!ok) {
            printf("skip (no %s)\n", path);
            free(tri_file);
            return 0;
        }
        field.pdns[i] = &pdns[i];
    }
    race_sim_start_field(&sim, &tri, "TR2", &specs, &field, 2, 0);

    test_the_views_are_the_chases_own();
    test_auto_shows_them_with_the_screens_lens();
    free(tri_file);
    return TEST_REPORT();
}

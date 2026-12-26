/* Pop-up headlights drawn on a car that has none, as a race loads it (game/sys/car_popup_of.h): a mod's car_popup file gives a CD car a
 * "popup" part; without the mod, or with faces the car has not, the car loads as it comes, and so it does in Stock and Restored. */
#include "game/sys/car_popup_of.h"
#include "game/race/car_model.h"
#include "game/race/race_state.h"
#include "game/sys/data_path.h"
#include "game/sys/mod_set.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/gfx/object3d.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static uint8_t *file;
static size_t size;

/* the player's TSupra as the race loads it: its high mesh's polygons, and whether it has lids */
static uint32_t load(int *lids)
{
    static RaceState race;
    static Car car;
    static RacePalette pal;
    static CarLoad m;
    memset(&race, 0, sizeof race), memset(&car, 0, sizeof car), memset(&pal, 0, sizeof pal);
    race.player = 0, race.models[0] = 200, race.cars[0] = &car;   /* 200: the player's set, car 0 */
    uint8_t *copy = malloc(size);
    if (copy == NULL) return 0;
    memcpy(copy, file, size);
    uint32_t polygons = 0;
    *lids = 0;
    if (car_load_setup(&car, &race, &pal, NULL, &m, copy, size, car_popup_of(car.model)) == CAR_LOAD_OK) {
        polygons = m.mesh[0].polygon_count;
        *lids = object3d_part_named(&m.object[0], "popup") >= 0;
    }
    car_load_free(&m);
    free(copy);
    return polygons;
}

static void mod_says(const char *top, const char *line)
{
    char path[512];
    snprintf(path, sizeof path, "%s/car_popup/TSupra.txt", top);
    FILE *const f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(line, f), fclose(f);
    mod_set_generation_move();
}

int main(void)
{
    const char *const root = getenv("TNFS_DATA");
    char path[600];
    snprintf(path, sizeof path, "%s/SIMDATA/CARFAMS/TSupra.CFM", root != NULL ? root : TNFS_SOURCE_DIR "/original");
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "test_car_popup_of: no %s, skipped\n", path);
        return 77;
    }
    file = malloc(4 << 20);
    size = file != NULL ? fread(file, 1, 4 << 20, f) : 0;
    fclose(f);

    port_settings_run_mode(PROFILE_RESTOMOD, NULL);
    const char *const top = "car_popup_of_mod";   /* in the test's own folder */
    mkdir(top, 0700);
    snprintf(path, sizeof path, "%s/car_popup", top);
    mkdir(path, 0700);

    int lids = 0;
    const uint32_t as_it_comes = load(&lids);
    CHECK(as_it_comes > 0);
    CHECK_EQ_INT(lids, 0);

    const char *dirs[] = { top };
    data_path_set_mods(dirs, 1);
    mod_says(top, "popup=30,0;0\n");
    const uint32_t with = load(&lids);
    CHECK_EQ_INT(lids, 1);
    CHECK(with > as_it_comes);   /* the hole under the lid and its walls */
    CHECK(car_popup_of(0) != NULL && car_popup_of(0)->angle == 30);

    const int others[] = { PROFILE_STOCK, PROFILE_RESTORED };   /* the CD's car stays the CD's there, without a mod change in between */
    for (int i = 0; i < 2; i++) {
        port_settings_run_mode(others[i], NULL);
        CHECK_EQ_INT(load(&lids), as_it_comes);
        CHECK_EQ_INT(lids, 0);
    }
    port_settings_run_mode(PROFILE_RESTOMOD, NULL);
    CHECK_EQ_INT(load(&lids), with);

    mod_says(top, "popup=30,0;4000\n");   /* a face it has not: the car as it comes */
    CHECK_EQ_INT(load(&lids), as_it_comes);
    CHECK_EQ_INT(lids, 0);

    snprintf(path, sizeof path, "%s/car_popup/TSupra.txt", top);
    remove(path);
    snprintf(path, sizeof path, "%s/car_popup", top);
    remove(path);
    remove(top);
    free(file);
    return TEST_REPORT();
}

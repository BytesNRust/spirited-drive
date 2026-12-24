/* The race's car list holds 16 slots; what a race is filled with, and what a replay keeps, stay the original's nine. */
#include "game/race/race_replay_image.h"
#include "game/race/race_replay_police.h"
#include "game/race/race_sim.h"
#include "game/race/car_draw_setup.h"
#include "game/viewer/drive_lamps.h"
#include "game/viewer/ported_view.h"
#include "test.h"

#include <string.h>

enum { LIST = 16, ORIGINAL = 9 };

static void the_list_holds_sixteen(void)
{
    CHECK(RACE_CARS >= LIST);
    CHECK(PORTED_VIEW_CARS >= LIST);
    CHECK(CAR_DRAW_PDNS >= LIST);
    CHECK(DRIVE_LAMP_SLOTS >= LIST);
    if (RACE_CARS < LIST) return;   /* the slots below are not there to write */

    static RaceState race;
    static Car car[LIST];
    race.car_count = LIST;
    for (int i = 0; i < LIST; i++) {
        car[i].node = LIST - i, car[i].progress = LIST - i, car[i].unknown_088 = 100 + (uint32_t)i;
        race.cars[i] = &car[i], race.by_node[i] = race.by_progress[i] = i;
    }
    CHECK(race_car_by_handle(&race, 100 + LIST - 1) == &car[LIST - 1]);
    race_sort_cars(&race);
    CHECK_EQ_INT(race.by_node[0], LIST - 1);
    CHECK_EQ_INT(race.by_progress[LIST - 1], 0);
}

static void a_replay_keeps_nine(void)
{
    static RaceState race;
    static uint8_t setup[REPLAY_SETUP_SIZE], other[REPLAY_SETUP_SIZE];
    race_replay_image_setup(&race, 1, setup);
    for (int i = ORIGINAL; i < RACE_CARS; i++) race.models[i] = -1;
    race_replay_image_setup(&race, 1, other);
    CHECK(memcmp(setup, other, sizeof setup) == 0);
    CHECK_EQ_INT(REPLAY_POLICE_BLOCK, REPLAY_POLICE_MAGIC + ORIGINAL * REPLAY_CARS_ID);
}

static void a_race_is_filled_with_nine(void)
{
    static RaceField field;
    field.cops = 1, field.traffic = 6;
    CHECK(race_field_pursuit(&field, 1, 0));
    CHECK_EQ_INT(field.traffic, ORIGINAL - 2 - RACE_POLICE_MOST);
}

int main(void)
{
    the_list_holds_sixteen();
    a_replay_keeps_nine();
    a_race_is_filled_with_nine();
    return TEST_REPORT();
}

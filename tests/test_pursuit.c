/* The pursuit with several police cars (pursuit.h): whom a patrol takes, how fast it goes, and escaping it. */
#include "game/race/ai_drive.h"
#include "game/race/ai_lanes.h"
#include "game/race/ai_manager.h"
#include "game/race/ai_police.h"
#include "game/race/car_collide.h"
#include "game/race/car_held.h"
#include "game/race/car_registry.h"
#include "game/race/pursuit.h"
#include "game/race/race_sound.h"
#include "game/race/roadblock.h"
#include "game/race/spikes.h"
#include "test.h"

#include <string.h>

#define MPS(v) ((v) << 16)

static uint8_t track_data[0x15b0c + 3 * 1024];
static Tri tri;
static RaceState race;
static Car human, rival, cop, second;

/* a head to head on a 30 m/s road, five patrols of which two are here; the human in slot 0, the rival in slot 1 */
static void reset(void)
{
    memset(&race, 0, sizeof race);
    memset(&human, 0, sizeof human);
    memset(&rival, 0, sizeof rival);
    memset(&cop, 0, sizeof cop);
    memset(&second, 0, sizeof second);
    memset(track_data, 0, sizeof track_data);
    for (size_t i = 0; i < 1024; i++) track_data[0x15b0c + 3 * i + 1] = 30;
    tri.data = track_data, tri.size = sizeof track_data;
    race.tri = &tri, race.cops = 5, race.racers = 2, race.humans = 1, race.laps_setting = 1, race.loop_nodes = 2000;
    race.tick = PURSUIT_QUIET_TICKS;
    race.cars[0] = &human, race.cars[1] = &rival, race.cars[2] = &cop, race.cars[3] = &second;
    human.index = 0, rival.index = 1, cop.index = 2, second.index = 3;
    human.node = rival.node = 110, cop.node = second.node = 100;
    cop.flags_51a = second.flags_51a = 4;
}


#include "pursuit_chase.h"
#include "pursuit_ahead.h"

int main(void)
{
    test_pick();
    test_police_car();
    test_chase_and_escape();
    test_released();
    test_slide_is_its_own();
    test_hit_racer_still_chased();
    test_lap_end();
    test_one_lap_ring();
    test_speed();
    test_from_police_stop();
    test_stop();
    test_arrest();
    test_rival_arrested();
    test_rolled();
    test_stop_in_seconds();
    test_siren();
    test_backs_up();
    test_blocker();
    test_speed_joins();
    test_lanes();
    test_reinforcements();
    test_no_reinforcements();
    test_sent_joins();
    test_sent_called_off();
    test_sent_from_far();
    test_roadblock();
    test_roadblock_draw();
    test_no_roadblock();
    test_roadblock_ends();
    test_roadblock_pieces();
    test_roadblock_cones();
    test_spikes_draw();
    test_no_spikes();
    test_spikes_run();
    test_group();
    test_steers_beside();
    test_picks_up_speed();
    test_turn_seen();
    test_turns_round();
    test_turn_waits_no_longer();
    test_turn_called_off();
    return TEST_REPORT();
}

/* The split times of an added track (menu number 16..79): the CD's tables have no rows for it, so its five checkpoints are
 * spread evenly over the lap and no record rival is made up for it. */
#include "tests/test.h"

#include "game/race/race_split_times.h"
#include "game/race/track_traits.h"

#include <string.h>

enum { LAP_NODES = 1000, LAPS = 2, SPLITS_A_LAP = 5 };

static RaceState race;

/* a time trial's start on `track` */
static void start(int32_t track)
{
    memset(&race, 0, sizeof race);
    race.track = track, race.race_type = 0;
    race_laps_start(&race, LAP_NODES, LAPS);
}

/* the player crosses each split of both laps in turn, a node past it */
static void drive(void)
{
    for (int32_t n = 0; n < LAPS * SPLITS_A_LAP; n++) {
        const int32_t at = (n + 1) * (LAP_NODES / SPLITS_A_LAP);
        race.tick = 100 * (n + 1);
        race_splits_pass(&race, at, 0);
        CHECK_EQ_INT(race.splits.passed, n);   /* at the split, not past it yet */
        race_splits_pass(&race, at + 1, 0);
        CHECK_EQ_INT(race.splits.passed, n + 1);
        CHECK_EQ_INT(race.splits.passed_ticks[n], 100 * (n + 1));
        race_splits_gap(&race);
        CHECK_EQ_INT(race.splits.gap, 0);   /* no rival, no gap */
    }
}

int main(void)
{
    memset(RACE_SPLIT_TABLES, 0x11, sizeof RACE_SPLIT_TABLES);   /* what the CD's rows would give: nothing an added track takes */
    for (int32_t track = TRACK_PICK_ADDED_FIRST; track <= TRACK_PICK_ADDED_FIRST + 3; track += 3) {   /* 16: a row inside the tables; 19: past them */
        start(track);
        CHECK_EQ_INT(race.splits.checkpoints[0], 200);
        CHECK_EQ_INT(race.splits.checkpoints[4], 1000);
        CHECK_EQ_INT(race.splits.checkpoints[9], 2000);
        CHECK_EQ_INT(race.splits.rival_passed, 0);
        CHECK_EQ_INT(race.splits.rival_ticks[0], 0);
        drive();
    }
    start(0);   /* one of the CD's reads its row as before */
    CHECK_EQ_INT(race.splits.checkpoints[0], 0x11111111);
    return TEST_REPORT();
}

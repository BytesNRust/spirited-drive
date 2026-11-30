/* dep59 step 3 (Task 11): what the menus' replay list says of a Replay.rpx (game/frontend/replay_label.h): its name when its added cars
 * are here as they were, which mod it needs, or which one changed; cut to the room given, never past it. */
#include "game/frontend/replay_label.h"
#include "game/sys/port_profile.h"
#include "test.h"

#include <string.h>

/* port (replay mode): the mode a replay's file plays in, when it is not the one in use; -1 otherwise */
static void other_mode(void)
{
    static uint8_t file[REPLAY_CARS_AT];
    uint8_t *const snow = file + REPLAY_FILE_SIZE + REPLAY_PAINT_TRAILER_SIZE, *const conditions = snow + REPLAY_SNOW_TRAILER_SIZE;
    CHECK_EQ_INT(replay_label_other_mode(file, REPLAY_FILE_SIZE, PROFILE_STOCK), -1);   /* the CD's: no record */
    race_replay_snow_put(0, snow);
    ReplayConditions c = { 0 };
    c.mode_known = 1, c.mode = PROFILE_RESTOMOD;
    race_replay_conditions_put(&c, conditions);
    CHECK_EQ_INT(replay_label_other_mode(file, sizeof file, PROFILE_STOCK), PROFILE_RESTOMOD);
    CHECK_EQ_INT(replay_label_other_mode(file, sizeof file, PROFILE_RESTOMOD), -1);
    c = (ReplayConditions){ 0 };
    race_replay_conditions_put(&c, conditions);   /* an older port's, day and clear: the mode in use */
    CHECK_EQ_INT(replay_label_other_mode(file, sizeof file, PROFILE_STOCK), -1);
    race_replay_snow_put(1, snow);   /* ... on snow: only Restomod starts one */
    CHECK_EQ_INT(replay_label_other_mode(file, sizeof file, PROFILE_STOCK), PROFILE_RESTOMOD);
    CHECK_EQ_INT(replay_label_other_mode(NULL, 0, PROFILE_STOCK), -1);
}

int main(void)
{
    other_mode();
    char row[40] = "RACE1";
    replay_label_mode(row, sizeof row, PROFILE_RESTOMOD);
    CHECK(strcmp(row, "RACE1 - Restomod") == 0);
    replay_label_mode(row, sizeof row, -1);
    CHECK(strcmp(row, "RACE1 - Restomod") == 0);
    char tight[9] = "RACE1";
    replay_label_mode(tight, sizeof tight, PROFILE_STOCK);
    CHECK(strcmp(tight, "RACE1 - ") == 0);
    char out[64];
    replay_label("RACE1.RPX", REPLAY_CARS_OK, "", out, sizeof out);
    CHECK(strcmp(out, "RACE1") == 0);
    replay_label("RACE1.RPX", REPLAY_CARS_MISSING, "test-car", out, sizeof out);
    CHECK(strcmp(out, "RACE1 - needs test-car") == 0);
    replay_label("RACE1.RPX", REPLAY_CARS_CHANGED, "test-car", out, sizeof out);
    CHECK(strcmp(out, "RACE1 - test-car changed") == 0);
    replay_label("RACE1.RPX", REPLAY_CARS_BAD, "", out, sizeof out);
    CHECK(strcmp(out, "RACE1 - not a replay") == 0);
    replay_label("NONAME", REPLAY_CARS_OK, "", out, sizeof out);   /* a name without an extension: as it is */
    CHECK(strcmp(out, "NONAME") == 0);
    char small[12];
    memset(small, 'x', sizeof small);
    replay_label("RACE1.RPX", REPLAY_CARS_MISSING, "test-car", small, sizeof small);   /* cut to the room */
    CHECK(strcmp(small, "RACE1 - nee") == 0);
    replay_label("RACE1.RPX", REPLAY_CARS_OK, "", small, 1);
    CHECK(small[0] == '\0');
    CHECK(replay_label_plays(REPLAY_CARS_OK) && !replay_label_plays(REPLAY_CARS_MISSING) && !replay_label_plays(REPLAY_CARS_CHANGED) &&
          !replay_label_plays(REPLAY_CARS_BAD));
    CHECK(replay_label_added("RACE1.RPX") && replay_label_added("race1.rpx") && !replay_label_added("RACE1.RPL") && !replay_label_added("RPX"));
    return TEST_REPORT();
}

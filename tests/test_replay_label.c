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

/* the confirm box's question: the exe's own words, with the mode named when the replay plays in another one */
static void questions(void)
{
    static const struct { int german, highlight, mode; const char *want; } CASES[] = {
        { 0, 0, -1, "Load replay ?" }, { 0, 1, -1, "Load highlight ?" }, { 1, 0, -1, "Wiederholung laden ?" }, { 1, 1, -1, "Highlight laden ?" },
        { 0, 0, PROFILE_RESTOMOD, "Load Restomod replay ?" }, { 0, 1, PROFILE_STOCK, "Load Stock highlight ?" },
        { 1, 0, PROFILE_RESTORED, "Restored-Replay laden ?" }, { 1, 1, PROFILE_RESTOMOD, "Restomod-Highlight laden ?" },
    };
    for (size_t i = 0; i < sizeof CASES / sizeof CASES[0]; i++) {
        char q[40];
        replay_label_question(q, sizeof q, CASES[i].german, CASES[i].highlight, CASES[i].mode);
        CHECK(strcmp(q, CASES[i].want) == 0);
    }
}

int main(void)
{
    other_mode();
    questions();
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

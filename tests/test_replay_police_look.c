/* The police cars' looks a replay keeps (race_replay_police.h): the file's last block, after the wheel's. */
#include "game/race/race_replay_fine.h"
#include "game/race/race_replay_police.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

int main(void)
{
    static char ids[RACE_CARS][REPLAY_CARS_ID], got[RACE_CARS][REPLAY_CARS_ID];
    CHECK(!race_replay_police_any(ids));
    snprintf(ids[2], sizeof ids[2], "cop-a");
    snprintf(ids[6], sizeof ids[6], "cop-b");
    CHECK(race_replay_police_any(ids));

    static int16_t fine[REPLAY_FINE_VALUES], fine_got[REPLAY_FINE_VALUES];
    race_replay_fine_clear(fine);
    fine[3] = 1234;
    const size_t head = 100, size = head + REPLAY_FINE_BLOCK + REPLAY_POLICE_BLOCK;
    uint8_t *file = calloc(1, size);
    CHECK(file != NULL);
    race_replay_fine_put(fine, file + head);
    race_replay_police_put(ids, file + head + REPLAY_FINE_BLOCK);

    CHECK(race_replay_police_body(file, size) == head + REPLAY_FINE_BLOCK);
    CHECK(race_replay_police_get(file, size, got));
    CHECK(strcmp(got[2], "cop-a") == 0 && strcmp(got[6], "cop-b") == 0 && got[0][0] == '\0');
    CHECK(race_replay_fine_body(file, size) == head);          /* both blocks off */
    CHECK(race_replay_fine_get(file, size, fine_got));
    CHECK_EQ_INT(fine_got[3], 1234);

    CHECK(race_replay_police_body(file, head) == head);        /* a file without it */
    CHECK(!race_replay_police_get(file, head, got));
    CHECK(got[2][0] == '\0');

    race_replay_police_put(ids, file + head + REPLAY_FINE_BLOCK);
    memset(file + size - REPLAY_CARS_ID, 'Z', REPLAY_CARS_ID);    /* a damaged name is no name */
    CHECK(race_replay_police_get(file, size, got));
    CHECK(got[RACE_FIELD - 1][0] == '\0');
    free(file);
    return TEST_REPORT();
}

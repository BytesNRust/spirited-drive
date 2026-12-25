/* A replay of a race with more cars than the original's nine (More traffic): the cars past the ninth keep their minutes and their marks, in a block
 * of the replay's file after all the others, and nothing of the original's recording is written over. */
#include "game/race/race_replay_fine.h"
#include "game/race/race_replay_more.h"
#include "game/race/race_replay_police.h"
#include "test.h"

#include <string.h>

enum { CARS = 13, OTHERS = CARS - 1, MINUTE = 0x708 };

static RaceState race;
static Car car[CARS];
static uint8_t recording[REPLAY_MORE_ROOM];

static void field(void)
{
    memset(&race, 0, sizeof race), memset(car, 0, sizeof car), memset(recording, 0, sizeof recording);
    race.car_count = CARS, race.humans = 1, race.unknown_4fbb0c = 1, race.segments = 500;
    for (int i = 0; i < CARS; i++) car[i].index = i, car[i].node = 100 + i, race.cars[i] = &car[i];
}

/* each car of the minute saved, as the race's mark saves them: `others` the index among those not human */
static void save_minute(int minute)
{
    race.clock = minute * MINUTE;
    int others = 0;
    for (int i = 0; i < CARS; i++) {
        race_replay_save_minute(&race, &car[i], others, recording, sizeof recording);
        if (i >= race.humans) others++;
    }
}

static void restore_others(int minute)
{
    for (int i = 0; i < CARS; i++) car[i].node = 0;
    for (int i = 0; i < OTHERS; i++) race_replay_restore_car(&race, 0, minute, i, recording, sizeof recording);
}

static void cars_past_the_ninth_keep_their_minutes(void)
{
    field();
    save_minute(2);
    for (int i = 0; i < CARS; i++) car[i].node = 200 + i;
    save_minute(3);
    restore_others(2);
    for (int i = 1; i < CARS; i++) CHECK_EQ_INT(car[i].node, 100 + i);
    restore_others(3);
    for (int i = 1; i < CARS; i++) CHECK_EQ_INT(car[i].node, 200 + i);
}

/* past the sixteen minutes the original keeps nothing: nor do the added cars, and nothing lands on theirs */
static void a_late_minute_writes_nothing(void)
{
    field();
    static uint8_t before[REPLAY_MORE_ROOM];
    save_minute(0);
    memcpy(before, recording, sizeof before);
    car[12].node = 999;
    save_minute(16);
    CHECK(memcmp(before + REPLAY_RECORDING_SIZE, recording + REPLAY_RECORDING_SIZE, REPLAY_MORE_BYTES) == 0);
}

static void the_file_keeps_them(void)
{
    field();
    save_minute(2);
    race.port_marks_more[1][5] = 77;
    static uint8_t file[REPLAY_MORE_BLOCK + 100];
    const size_t body = 100;
    memset(file, 0x5a, body);
    race_replay_more_put(&race, recording, file + body);
    const size_t size = body + REPLAY_MORE_BLOCK;
    CHECK_EQ_INT((int)race_replay_more_body(file, size), (int)body);
    CHECK_EQ_INT((int)race_replay_police_body(file, size), (int)body);
    CHECK_EQ_INT((int)race_replay_fine_body(file, size), (int)body);
    static RaceState back;
    static uint8_t into[REPLAY_MORE_ROOM];
    CHECK(race_replay_more_get(file, size, &back, into));
    CHECK_EQ_INT(back.port_marks_more[1][5], 77);
    CHECK(memcmp(into + REPLAY_RECORDING_SIZE, recording + REPLAY_RECORDING_SIZE, REPLAY_MORE_BYTES) == 0);
    /* a file without the block: none, and nothing left of the last replay */
    CHECK(!race_replay_more_get(file, body, &back, into));
    CHECK_EQ_INT(back.port_marks_more[1][5], 0);
    CHECK_EQ_INT(into[REPLAY_RECORDING_SIZE + 0x172 * 7 * 2 + 9], 0);
    CHECK_EQ_INT((int)race_replay_more_body(file, body), (int)body);
}

static void the_police_looks_still_read_before_it(void)
{
    field();
    static char ids[RACE_CARS][REPLAY_CARS_ID], got[RACE_CARS][REPLAY_CARS_ID];
    static uint8_t file[REPLAY_POLICE_BLOCK + REPLAY_MORE_BLOCK + 8];
    snprintf(ids[2], REPLAY_CARS_ID, "cop");
    race_replay_police_put(ids, file + 8);
    race_replay_more_put(&race, recording, file + 8 + REPLAY_POLICE_BLOCK);
    CHECK(race_replay_police_get(file, sizeof file, got));
    CHECK(strcmp(got[2], "cop") == 0);
    CHECK_EQ_INT((int)race_replay_police_body(file, sizeof file), 8);
}

static void no_word(void *ctx, int32_t clock) { (void)ctx, (void)clock; }
static void no_record(void *ctx) { (void)ctx; }
static void no_car(void *ctx, int32_t slot, int32_t index) { (void)ctx, (void)slot, (void)index; }
static void no_seek(void *ctx, int32_t clock, int32_t mark) { (void)ctx, (void)clock, (void)mark; }
static void no_restore(void *ctx, int32_t human, int32_t minute, int32_t index) { (void)ctx, (void)human, (void)minute, (void)index; }

/* a minute's mark keeps each car's place in the field's two orders, and the seek gives them back */
static void a_mark_keeps_every_cars_place(void)
{
    field();
    for (int i = 0; i < CARS; i++) race.by_node[i] = CARS - 1 - i, race.by_progress[i] = i;
    race.clock = 3 * MINUTE;
    const RaceReplayTickOps tick = { NULL, no_word, no_record, no_car, no_seek };
    race_replay_tick(&race, &tick);
    memset(race.by_node, 0, sizeof race.by_node), memset(race.by_progress, 0, sizeof race.by_progress);
    const RaceReplaySeekOps seek = { NULL, no_restore };
    race_replay_seek(&race, &seek, 3 * MINUTE, -1);
    for (int i = 0; i < CARS; i++) {
        CHECK_EQ_INT(race.by_node[i], CARS - 1 - i);
        CHECK_EQ_INT(race.by_progress[i], i);
    }
}

int main(void)
{
    cars_past_the_ninth_keep_their_minutes();
    a_late_minute_writes_nothing();
    the_file_keeps_them();
    the_police_looks_still_read_before_it();
    a_mark_keeps_every_cars_place();
    return TEST_REPORT();
}

/* The place in the top bar and the leader of the splits count the racers only: the police and the traffic of the slots order are not in the race. */
#include "game/race/hud.h"
#include "game/race/race_tick.h"
#include "test.h"

#include <string.h>

static RaceState race;
static Car cars[RACE_CARS];
static int32_t split_mine, split_rival;

/* two humans and six more racers, then police in slot 8 and traffic after it; `order` is the slots, first place first */
static void setup(const int *order, int count)
{
    memset(&race, 0, sizeof race);
    memset(cars, 0, sizeof cars);
    race.racers = 8, race.humans = 1, race.cops = 1, race.car_count = count, race.race_type = 2;
    for (int i = 0; i < count; i++) {
        race.cars[i] = &cars[i];
        race.by_progress[count - 1 - i] = order[i];
        cars[order[i]].progress = 1000 - i;
    }
}

/* the place the bar draws, on digits that are no shape (nothing is blitted) */
static int map_order;  /* what the map's arrows compare with: among all cars */
static int place_of(int viewed)
{
    static uint8_t no_shape[16];
    static DashArt dash;
    static const QuadTarget target;
    for (int i = 0; i < DASH_YELLOW; i++) dash.yellow[i] = no_shape;
    HudState hud;
    memset(&hud, 0, sizeof hud);
    race.viewed = viewed;
    hud_draw_place(&target, &hud, &dash, &race, 0, 0, 0, 0);
    map_order = hud.order;
    return hud.place;
}

static void test_place(void)
{
    /* traffic 9, 10 and the police 8 are ahead of the player (slot 0): only the racers 1 and 2 are */
    const int order[] = { 9, 1, 8, 10, 2, 0, 3, 4, 5, 6, 7, 11 };
    setup(order, 12);
    CHECK_EQ_INT(place_of(0), 3);    CHECK_EQ_INT(map_order, 6);
    CHECK_EQ_INT(race.players[1].unknown_000, 3);  /* the record the results read */
    CHECK_EQ_INT(race.players[2].unknown_000, 1);  /* slot 1 leads the racers */
}

static void test_last(void)
{
    const int order[] = { 9, 1, 2, 3, 4, 5, 6, 7, 10, 0, 8 };
    setup(order, 11);
    CHECK_EQ_INT(place_of(0), 8);
}

static void nothing(void *ctx) { (void)ctx; }
static void no_pick(void *ctx, Car *car) { (void)ctx, (void)car; }
static void keep_splits(void *ctx, int32_t mine, int32_t rival) { (void)ctx, split_mine = mine, split_rival = rival; }

static void split(void)
{
    static const RaceTickOps ops = { .replay = nothing, .sort = nothing, .contacts = nothing, .splits_pass = keep_splits, .splits_gap = nothing,
                                     .camera_pick = no_pick, .chase_tick = nothing, .platform = nothing };
    RaceTickWords words;
    memset(&words, 0, sizeof words);
    race.phase = 3;  /* over: no sounds */
    race.tick = 10000;
    race.tick_flags = 1;  /* physics */
    race_tick(&ops, &race, &words);
}

static void test_leader_split(void)
{
    const int behind[] = { 9, 1, 8, 0, 2, 3, 4, 5, 6, 7, 10 };
    setup(behind, 11);
    split();
    CHECK_EQ_INT(split_rival, cars[1].progress);  /* not the traffic car ahead of the leader */
    const int leads[] = { 9, 0, 8, 10, 2, 1, 3, 4, 5, 6, 7 };
    setup(leads, 11);
    split();
    CHECK_EQ_INT(split_mine, cars[0].progress);
    CHECK_EQ_INT(split_rival, cars[2].progress);  /* the second racer, past the police and the traffic between */
}

int main(void)
{
    test_place();
    test_last();
    test_leader_split();
    return TEST_REPORT();
}

/* fine_queue.h: the wheel's value travels in its word's slot, once. */
#include "game/race/fine_queue.h"
#include "test.h"

#include <string.h>

static FineQueue f;
static InputQueue q;

static void setup(void)
{
    fine_queue_clear(&f);
    memset(&q, 0, sizeof q);
    q.clock = 1;
}

static void test_a_value_is_taken_in_its_words_slot_once(void)
{
    setup();
    for (int i = 0; i < 4; i++) {   /* four words put, as input_put steps the clock by 2 */
        fine_queue_put(&f, 0, &q, 1000 * (i + 1), 0);
        q.clock += 2;
    }
    CHECK_EQ_INT(fine_queue_take(&f, 0, 0), 1000);
    CHECK_EQ_INT(fine_queue_take(&f, 0, 1), 2000);
    CHECK_EQ_INT(fine_queue_take(&f, 0, 1), FINE_NONE);   /* once: a repeated word has no value */
    CHECK_EQ_INT(fine_queue_take(&f, 0, 3), 4000);
    CHECK_EQ_INT(fine_queue_take(&f, 0, 9), FINE_NONE);   /* nothing put there */
    CHECK_EQ_INT(fine_queue_take(&f, 1, 0), FINE_NONE);   /* another player's */
}

static void test_the_slot_wraps_with_the_queue(void)
{
    setup();
    q.clock = 2 * INPUT_SLOTS + 1;   /* slot 0 again */
    fine_queue_put(&f, 0, &q, -7, 0);
    CHECK_EQ_INT(fine_queue_take(&f, 0, 0), -7);
}

static void test_a_mirrored_track_turns_the_wheel(void)
{
    setup();
    fine_queue_put(&f, 0, &q, 5000, 1);
    CHECK_EQ_INT(fine_queue_take(&f, 0, 0), -5000);
    q.clock += 2;
    fine_queue_put(&f, 0, &q, -32767, 1);
    CHECK_EQ_INT(fine_queue_take(&f, 0, 1), 32767);
    q.clock += 2;
    fine_queue_put(&f, 0, &q, FINE_NONE, 1);   /* none stays none */
    CHECK_EQ_INT(fine_queue_take(&f, 0, 2), FINE_NONE);
}

static void test_the_race_gets_the_value_or_none(void)
{
    static RaceState race;
    memset(&race, 0, sizeof race);
    fine_queue_apply(&race, 0, 1234);
    CHECK_EQ_INT(race.port_fine_on[0], 1);
    CHECK_EQ_INT(race.port_fine_steer[0], 1234);
    fine_queue_apply(&race, 0, FINE_NONE);
    CHECK_EQ_INT(race.port_fine_on[0], 0);
    CHECK_EQ_INT(race.port_fine_steer[0], 0);
}

/* after a pause the words queued before it still hold the wheel as it was; they take the wheel's present angle, so the car steers by the physical wheel at once */
static void test_a_refresh_gives_the_queued_words_the_wheel_now(void)
{
    setup();
    for (int i = 0; i < 4; i++) {
        fine_queue_put(&f, 0, &q, i == 2 ? FINE_NONE : 1000 * (i + 1), 0);   /* slot 2: a word with no value */
        q.clock += 2;
    }
    fine_queue_put(&f, 1, &q, 500, 0);
    fine_queue_refresh(&f, 0, -7000, 0);
    CHECK_EQ_INT(fine_queue_take(&f, 0, 0), -7000);
    CHECK_EQ_INT(fine_queue_take(&f, 0, 1), -7000);
    CHECK_EQ_INT(fine_queue_take(&f, 0, 2), FINE_NONE);   /* a slot with no value stays so */
    CHECK_EQ_INT(fine_queue_take(&f, 0, 3), -7000);
    CHECK_EQ_INT(fine_queue_take(&f, 1, 4), 500);   /* another player's is not touched */
    setup();
    fine_queue_put(&f, 0, &q, 1000, 0);
    fine_queue_refresh(&f, 0, 7000, 1);   /* mirrored: turned as the put does */
    CHECK_EQ_INT(fine_queue_take(&f, 0, 0), -7000);
    fine_queue_put(&f, 0, &q, 1000, 0);
    fine_queue_refresh(&f, 0, FINE_NONE, 0);   /* no wheel now: nothing is rewritten */
    CHECK_EQ_INT(fine_queue_take(&f, 0, 0), 1000);
}

int main(void)
{
    test_a_value_is_taken_in_its_words_slot_once();
    test_the_slot_wraps_with_the_queue();
    test_a_mirrored_track_turns_the_wheel();
    test_the_race_gets_the_value_or_none();
    test_a_refresh_gives_the_queued_words_the_wheel_now();
    return TEST_REPORT();
}

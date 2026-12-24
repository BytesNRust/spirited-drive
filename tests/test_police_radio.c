/* The police radio (race/police_radio.h): one notice for each event, a comment every fifteen seconds of a chase, and nothing else. */
#include "game/race/police_radio.h"
#include "game/race/pursuit.h"
#include "test.h"

#include <string.h>

enum { ARRESTED = UINT16_MAX };

static RaceState race;
static Car cars[6];
static PoliceRadio radio;
static int said[RADIO_LINES];

static void start(void)
{
    memset(&race, 0, sizeof race);
    memset(cars, 0, sizeof cars);
    race.cops = 4, race.racers = 2, race.humans = 1, race.tick = 1000;
    for (int i = 0; i < 6; i++) race.cars[i] = &cars[i], cars[i].index = i;
    police_radio_reset(&radio);
    CHECK_EQ_INT(police_radio_step(&radio, &race, 0), RADIO_NOTHING);
}

/* the seconds go by a step at a time; what was said is counted, the first line returned */
static RadioLine seconds(int n)
{
    RadioLine first = RADIO_NOTHING;
    memset(said, 0, sizeof said);
    for (int i = 0; i < 30 * n; i++) {
        race.tick += 2;
        const RadioLine line = police_radio_step(&radio, &race, 0);
        said[line]++;
        if (first == RADIO_NOTHING) first = line;
    }
    said[RADIO_NOTHING] = 0;
    return first;
}

static int lines(void)
{
    int n = 0;
    for (int i = 0; i < RADIO_LINES; i++) n += said[i];
    return n;
}

static void chase(void)
{
    race.pursuit.target[2] = 1;
    CHECK_EQ_INT(seconds(1), RADIO_CHASE);
    CHECK_EQ_INT(lines(), 1);
}

static void test_quiet(void)
{
    start();
    CHECK_EQ_INT(seconds(60), RADIO_NOTHING);
    race.pursuit.target[2] = 2;                            /* the rival's chase is not this racer's */
    race.pursuit.sent[3] = 2, race.pursuit.tickets[1] = 1;
    CHECK_EQ_INT(seconds(60), RADIO_NOTHING);
}

static void test_comments(void)
{
    start();
    chase();
    seconds(13);
    CHECK_EQ_INT(lines(), 0);
    CHECK_EQ_INT(seconds(2), RADIO_COMMENT);
    seconds(30);
    CHECK_EQ_INT(said[RADIO_COMMENT], 2);
    race.pursuit.target[3] = 1;                            /* one more patrol in it is no new chase */
    seconds(5);
    CHECK_EQ_INT(said[RADIO_CHASE], 0);
}

static void test_events(void)
{
    start();
    chase();
    seconds(5);
    race.pursuit.sent[3] = 1;
    CHECK_EQ_INT(seconds(5), RADIO_BACKUP);
    CHECK_EQ_INT(lines(), 1);
    race.pursuit.helicopter.flying = 1, race.pursuit.helicopter.racer = 1;
    CHECK_EQ_INT(seconds(5), RADIO_HELICOPTER);
    race.pursuit.sent[4] = 1, race.pursuit.block[3] = race.pursuit.block[4] = BLOCK_ACROSS;
    CHECK_EQ_INT(seconds(1), RADIO_ROADBLOCK);             /* two patrols, one roadblock; the second's call goes with it */
    seconds(5);
    CHECK_EQ_INT(said[RADIO_ROADBLOCK], 0);
    race.pursuit.sent[5] = 1, race.pursuit.strips[5].laid = 1;
    CHECK_EQ_INT(seconds(1), RADIO_SPIKES);
    seconds(5);
    race.pursuit.strips[5].laid = 0, race.pursuit.flat[0] = 3;
    CHECK_EQ_INT(seconds(1), RADIO_FLAT);
    seconds(5);
    race.pursuit.tickets[0] = 1, race.pursuit.stopped[0] = 600;
    CHECK_EQ_INT(seconds(1), RADIO_TICKET);
}

static void test_ends(void)
{
    start();
    chase();
    seconds(5);
    race.pursuit.target[2] = 0, race.pursuit.escapes[0] = 1;
    CHECK_EQ_INT(seconds(1), RADIO_LOST);
    CHECK_EQ_INT(seconds(60), RADIO_NOTHING);              /* no comments with nobody after it */
    chase();                                               /* and a new one is told */
    seconds(5);
    race.pursuit.tickets[0] = 2, race.pursuit.stopped[0] = ARRESTED;
    CHECK_EQ_INT(seconds(1), RADIO_ARREST);
    CHECK_EQ_INT(seconds(60), RADIO_NOTHING);
}

/* the last car of the race counts too */
static void test_last_car(void)
{
    start();
    race.pursuit.target[RACE_CARS - 1] = 1;
    CHECK_EQ_INT(seconds(1), RADIO_CHASE);
    seconds(5);
    race.pursuit.sent[RACE_CARS - 1] = 1, race.pursuit.block[RACE_CARS - 1] = BLOCK_ACROSS;
    CHECK_EQ_INT(seconds(1), RADIO_ROADBLOCK);
}

/* two at once: the weightier first, the other four seconds after; one that waited eight is dropped */
static void test_queue(void)
{
    start();
    chase();
    race.pursuit.sent[3] = 1, race.pursuit.flat[0] = 1;
    CHECK_EQ_INT(seconds(2), RADIO_NOTHING);               /* the chase's line is still on */
    CHECK_EQ_INT(seconds(2), RADIO_FLAT);
    CHECK_EQ_INT(lines(), 1);
    CHECK_EQ_INT(seconds(4), RADIO_BACKUP);
    seconds(5);
    race.pursuit.sent[4] = 1, race.pursuit.flat[0] = 0;
    seconds(5);
    race.pursuit.sent[5] = 1;
    seconds(1);
    race.pursuit.flat[0] = 1, race.pursuit.helicopter.flying = 1, race.pursuit.helicopter.racer = 1;
    seconds(8);
    CHECK_EQ_INT(said[RADIO_FLAT], 1);
    CHECK_EQ_INT(said[RADIO_HELICOPTER], 1);
}

static void test_afresh(void)
{
    start();
    chase();
    seconds(5);
    race.tick -= 200;                                      /* the race went back, with a patrol already after it: told again only if it starts */
    race.pursuit.tickets[0] = 1;
    CHECK_EQ_INT(police_radio_step(&radio, &race, 0), RADIO_NOTHING);
    CHECK_EQ_INT(seconds(5), RADIO_NOTHING);
    race.cops = 1;
    race.pursuit.tickets[0] = 2;
    CHECK_EQ_INT(seconds(30), RADIO_NOTHING);              /* the original's police have no radio */
}

int main(void)
{
    test_quiet();
    test_comments();
    test_events();
    test_ends();
    test_last_car();
    test_queue();
    test_afresh();
    return TEST_REPORT();
}

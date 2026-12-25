/* The police radio (race/police_radio.h): one notice for each event, a comment every fifteen seconds of a chase, and nothing else. */
#include "game/race/police_radio.h"
#include "game/race/pursuit.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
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

/* a radio of zeros is one just reset: it watches first and says nothing of what it never saw */
static void test_zeros(void)
{
    start();
    memset(&radio, 0, sizeof radio);
    race.tick = 2;
    CHECK_EQ_INT(seconds(30), RADIO_NOTHING);
    chase();
}

/* every way of a line comes in turn, never the same twice running, also once the race has moved on */
static void test_takes(void)
{
    start();
    for (int line = RADIO_COMMENT; line < RADIO_LINES; line++) {
        const int n = police_radio_takes((RadioLine)line);
        CHECK(n >= 2 && n <= RADIO_TAKES);
        int last = 0, seen = 0;
        for (int i = 0; i < n; i++) {
            const int take = police_radio_take(&radio, (RadioLine)line);
            CHECK(take >= 1 && take <= n && take != last);
            seen |= 1 << take, last = take;
            race.tick += 2;
            (void)police_radio_step(&radio, &race, 0);
        }
        CHECK_EQ_INT(seen, (2 << n) - 2);
    }
    CHECK_EQ_INT(police_radio_takes(RADIO_NOTHING), 0);
    CHECK_EQ_INT(police_radio_takes(RADIO_LINES), 0);
}

static unsigned le(const unsigned char *p, int n)
{
    unsigned v = 0;
    for (int i = n - 1; i >= 0; i--) v = v << 8 | p[i];
    return v;
}

/* each take's file: 16-bit mono at the mixer's rate, over before the next line may start, not silent, not clipped */
static void test_files(void)
{
    for (int line = RADIO_COMMENT; line < RADIO_LINES; line++) {
        for (int take = 1; take <= police_radio_takes((RadioLine)line); take++) {
            char name[RADIO_FILE_MAX], path[1024];
            CHECK_EQ_INT(police_radio_file((RadioLine)line, take, name), 1);
            snprintf(path, sizeof path, "%s/data/%s", TNFS_SOURCE_DIR, name);
            FILE *const f = fopen(path, "rb");
            CHECK(f != NULL);
            if (f == NULL) continue;
            static unsigned char wav[44 + 2 * 22050 * 5];
            const size_t n = fread(wav, 1, sizeof wav, f);
            fclose(f);
            CHECK(n > 44 && memcmp(wav, "RIFF", 4) == 0 && memcmp(wav + 36, "data", 4) == 0);
            if (n <= 44) continue;
            CHECK_EQ_INT(le(wav + 22, 2), 1);
            CHECK_EQ_INT(le(wav + 24, 4), 22050);
            CHECK_EQ_INT(le(wav + 34, 2), 16);
            CHECK((n - 44) / 2 < 22050 * RADIO_GAP_TICKS / 60);
            int top = 0;
            for (size_t i = 44; i + 1 < n; i += 2) {
                const int v = abs((int16_t)le(wav + i, 2));
                top = v > top ? v : top;
            }
            CHECK(top > 8000 && top < 32000);
        }
    }
    char name[RADIO_FILE_MAX] = "x";
    CHECK_EQ_INT(police_radio_file(RADIO_CHASE, 0, name), 0);
    CHECK_EQ_INT(name[0], 0);
    CHECK_EQ_INT(police_radio_file(RADIO_CHASE, police_radio_takes(RADIO_CHASE) + 1, name), 0);

    static char text[65536];
    FILE *const f = fopen(TNFS_SOURCE_DIR "/data/sounds/LICENSES.md", "rb");
    CHECK(f != NULL);
    if (f == NULL) return;
    text[fread(text, 1, sizeof text - 1, f)] = 0;
    fclose(f);
    const char *const entry = strstr(text, "## radio_");
    CHECK(entry != NULL && strstr(entry, "norman") != NULL && strstr(entry, "public domain") != NULL);
}

int main(void)
{
    test_zeros();
    test_takes();
    test_files();
    test_quiet();
    test_comments();
    test_events();
    test_ends();
    test_last_car();
    test_queue();
    test_afresh();
    return TEST_REPORT();
}

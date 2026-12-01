/* core/update/usage.h: the events' lines are the agreed JSON and nothing else, the queue keeps the newest 200, a batch keeps the server's limits. */
#include "update/usage.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_lines(void)
{
    char line[USAGE_LINE_MAX];
    const UsageSessionStart s = { "restomod", "en", 1920, 1080, 1, "gamepad", "gamedata" };
    CHECK(usage_line_session_start(line, sizeof line, 1000, &s) > 0);
    CHECK(strcmp(line, "{\"type\":\"session_start\",\"ts\":1000,\"mode\":\"restomod\",\"lang\":\"en\",\"display\":\"1920x1080\",\"fullscreen\":true,"
                       "\"input\":\"gamepad\",\"data\":\"gamedata\"}") == 0);
    CHECK(usage_line_session_end(line, sizeof line, 1001, 125, 3) > 0);
    CHECK(strcmp(line, "{\"type\":\"session_end\",\"ts\":1001,\"seconds\":125,\"races\":3}") == 0);
    const UsageRaceEnd r = { "coastal", "512tr", "stock", "head_to_head", 4, "finished", 2, 301, NULL };
    CHECK(usage_line_race_end(line, sizeof line, 1002, &r) > 0);
    CHECK(strcmp(line, "{\"type\":\"race_end\",\"ts\":1002,\"track\":\"coastal\",\"car\":\"512tr\",\"mode\":\"stock\",\"kind\":\"head_to_head\","
                       "\"laps\":4,\"result\":\"finished\",\"position\":2,\"seconds\":301}") == 0);
    const UsageCrash menu = { "menu", "0.13.0", NULL, NULL };
    CHECK(usage_line_crash(line, sizeof line, 1003, &menu) > 0);
    CHECK(strcmp(line, "{\"type\":\"crash\",\"ts\":1003,\"where\":\"menu\",\"version\":\"0.13.0\"}") == 0);
    const UsageCrash race = { "race", "0.13.0", "added", "restored" };
    CHECK(usage_line_crash(line, sizeof line, 1004, &race) > 0);
    CHECK(strcmp(line, "{\"type\":\"crash\",\"ts\":1004,\"where\":\"race\",\"version\":\"0.13.0\",\"track\":\"added\",\"mode\":\"restored\"}") == 0);
}

/* a word that is not of the field's list never makes a line: no free text goes out */
static void test_only_listed_words(void)
{
    char line[USAGE_LINE_MAX];
    UsageRaceEnd r = { "my road", "rx7", "stock", "single", 1, "finished", 1, 1, NULL };
    CHECK_EQ_INT(usage_line_race_end(line, sizeof line, 1, &r), 0);
    r.track = "city", r.car = "my car";
    CHECK_EQ_INT(usage_line_race_end(line, sizeof line, 1, &r), 0);
    r.car = "rx7", r.kind = "championship";
    CHECK_EQ_INT(usage_line_race_end(line, sizeof line, 1, &r), 0);
    r.kind = "net";   /* a network race is one of the four kinds, with `net` beside */
    CHECK_EQ_INT(usage_line_race_end(line, sizeof line, 1, &r), 0);
    r.kind = "single", r.net = "someone";
    CHECK_EQ_INT(usage_line_race_end(line, sizeof line, 1, &r), 0);
    UsageSessionStart s = { "stock", "en\"", 640, 480, 0, "keyboard", "data" };
    CHECK_EQ_INT(usage_line_session_start(line, sizeof line, 1, &s), 0);
    UsageCrash c = { "menu", "/Users/someone", NULL, NULL };
    CHECK_EQ_INT(usage_line_crash(line, sizeof line, 1, &c), 0);
    c.version = "0.13.0", c.where = "options";
    CHECK_EQ_INT(usage_line_crash(line, sizeof line, 1, &c), 0);
    /* a track is only told of a race */
    const UsageCrash menu = { "menu", "0.13.0", "city", "stock" };
    CHECK(usage_line_crash(line, sizeof line, 1, &menu) > 0);
    CHECK(strstr(line, "city") == NULL && strstr(line, "mode") == NULL);
    char tiny[16];
    CHECK_EQ_INT(usage_line_session_end(tiny, sizeof tiny, 1, 1, 1), 0);
}

static void test_numbers_are_bounded(void)
{
    char line[USAGE_LINE_MAX];
    CHECK(usage_line_session_end(line, sizeof line, 1, 99999999, -4) > 0);
    CHECK(strstr(line, "\"seconds\":604800,\"races\":0}") != NULL);
    const UsageRaceEnd r = { "vegas", "warrior", "restomod", "single", 500, "dnf", 12, -1, "guest" };
    CHECK(usage_line_race_end(line, sizeof line, 1, &r) > 0);
    CHECK(strstr(line, "\"laps\":99,\"result\":\"dnf\",\"position\":0,\"seconds\":0,\"net\":\"guest\"}") != NULL);
}

static void test_ids_of_content(void)
{
    CHECK(strcmp(usage_track(0), "city") == 0);
    CHECK(strcmp(usage_track(8), "vegas") == 0);
    CHECK(strcmp(usage_track(10), "lunar") == 0);
    CHECK(strcmp(usage_track(9), "added") == 0);   /* the cut track: never raced */
    CHECK(strcmp(usage_track(40), "added") == 0);
    CHECK(strcmp(usage_car(6), "512tr") == 0);
    CHECK(strcmp(usage_car(11), "warrior") == 0);
    CHECK(strcmp(usage_car(16), "added") == 0);
    CHECK(strcmp(usage_car(-1), "added") == 0);
}

static void test_queue(void)
{
    static char a[USAGE_QUEUE_MAX], b[USAGE_QUEUE_MAX];
    CHECK(usage_queue_add("", "{\"n\":1}", a, sizeof a) > 0);
    CHECK(strcmp(a, "{\"n\":1}\n") == 0);
    usage_queue_add(a, "{\"n\":2}", b, sizeof b);
    CHECK(strcmp(b, "{\"n\":1}\n{\"n\":2}\n") == 0);
    /* not an event: not added, the rest kept */
    usage_queue_add(b, "hello", a, sizeof a);
    CHECK(strcmp(a, b) == 0);
    /* a broken line of the file (a write cut short) is let go */
    usage_queue_add("{\"n\":1}\n{\"n\":\n", "{\"n\":3}", a, sizeof a);
    CHECK(strcmp(a, "{\"n\":1}\n{\"n\":3}\n") == 0);
    a[0] = '\0';
    for (int i = 0; i < USAGE_QUEUE_LINES + 5; i++) {
        char line[32];
        snprintf(line, sizeof line, "{\"n\":%d}", i);
        usage_queue_add(a, line, b, sizeof b);
        memcpy(a, b, strlen(b) + 1);
    }
    CHECK(strncmp(a, "{\"n\":5}\n", 8) == 0);
    CHECK(strstr(a, "{\"n\":204}\n") != NULL);
    CHECK(strcmp(usage_queue_after(a, USAGE_QUEUE_LINES), "") == 0);
    CHECK(strncmp(usage_queue_after(a, 2), "{\"n\":7}\n", 8) == 0);
}

static void test_id(void)
{
    const uint8_t bytes[16] = { 0x00, 0x01, 0x0f, 0x10, 0xab, 0xcd, 0xef, 0xff, 1, 2, 3, 4, 5, 6, 7, 8 };
    char id[USAGE_ID_LEN + 1];
    usage_id_format(bytes, id);
    CHECK(strcmp(id, "00010f10abcdefff0102030405060708") == 0);
    CHECK(usage_id_ok(id));
    CHECK(!usage_id_ok("00010f10ABCDEFFF0102030405060708"));
    CHECK(!usage_id_ok("0001"));
    CHECK(!usage_id_ok("00010f10abcdefff010203040506070800"));
    CHECK(!usage_id_ok(""));
}

static void test_batch(void)
{
    static char queue[USAGE_QUEUE_MAX], body[USAGE_BODY_MAX + 1];
    const char *const id = "00010f10abcdefff0102030405060708";
    CHECK_EQ_INT(usage_batch("{\"n\":1}\n{\"n\":2}\n", id, "0.13.0", "macos", 0, body, sizeof body), 2);
    CHECK(strcmp(body, "{\"id\":\"00010f10abcdefff0102030405060708\",\"v\":\"0.13.0\",\"p\":\"macos\",\"events\":[{\"n\":1},{\"n\":2}]}") == 0);
    CHECK_EQ_INT(usage_batch("{\"n\":1}\n", id, "0.13.0", "linux", 1, body, sizeof body), 1);
    CHECK(strstr(body, "\"p\":\"linux\",\"internal\":1,\"events\":[") != NULL);
    CHECK_EQ_INT(usage_batch("", id, "0.13.0", "macos", 0, body, sizeof body), 0);
    CHECK_EQ_INT(usage_batch("{\"n\":1}\n", "not-an-id", "0.13.0", "macos", 0, body, sizeof body), 0);
    CHECK_EQ_INT(usage_batch("{\"n\":1}\n", id, "0.13\"", "macos", 0, body, sizeof body), 0);
    /* 50 events at the most */
    size_t n = 0;
    for (int i = 0; i < 60; i++) n += (size_t)snprintf(queue + n, sizeof queue - n, "{\"n\":%d}\n", i);
    CHECK_EQ_INT(usage_batch(queue, id, "0.13.0", "macos", 0, body, sizeof body), USAGE_BATCH_EVENTS);
    CHECK(strstr(body, "{\"n\":49}]}") != NULL);
    /* and the body never past the server's size: long lines, fewer of them */
    n = 0;
    for (int i = 0; i < 100; i++) {
        n += (size_t)snprintf(queue + n, sizeof queue - n, "{\"n\":\"");
        memset(queue + n, 'x', 240), n += 240;
        n += (size_t)snprintf(queue + n, sizeof queue - n, "\"}\n");
    }
    const int took = usage_batch(queue, id, "0.13.0", "macos", 0, body, sizeof body);
    CHECK(took > 40 && took < USAGE_BATCH_EVENTS + 1);
    CHECK(strlen(body) <= USAGE_BODY_MAX);
    CHECK(body[strlen(body) - 1] == '}' && body[strlen(body) - 2] == ']');
}

static void test_replies(void)
{
    CHECK(usage_reply_drops(204));
    CHECK(usage_reply_drops(200));
    CHECK(usage_reply_drops(400));
    CHECK(usage_reply_drops(413));
    CHECK(!usage_reply_drops(429));
    CHECK(!usage_reply_drops(0));
    CHECK(!usage_reply_drops(404));
    CHECK(!usage_reply_drops(500));
    CHECK(!usage_reply_drops(503));
    CHECK(!usage_reply_drops(301));
}

int main(void)
{
    test_lines();
    test_only_listed_words();
    test_numbers_are_bounded();
    test_ids_of_content();
    test_queue();
    test_id();
    test_batch();
    test_replies();
    return TEST_REPORT();
}

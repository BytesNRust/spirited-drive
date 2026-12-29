/* port (live view): the command frames of `tnfs --live` */
#include "live/live_wire.h"
#include "test.h"

#include <stdint.h>
#include <string.h>

static uint8_t wire[512];
static size_t used;

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

static void frame(uint8_t type, const void *payload, size_t n)
{
    put32(wire + used, (uint32_t)n + 1);
    wire[used + 4] = type;
    if (n != 0) memcpy(wire + used + 5, payload, n);
    used += 5 + n;
}

static void numbers(uint8_t type, const int32_t *v, int n)
{
    uint8_t p[24];
    for (int i = 0; i < n; i++) put32(p + 4 * i, (uint32_t)v[i]);
    frame(type, p, (size_t)n * 4);
}

static void whole_commands(void)
{
    static const int32_t cam[6] = { 1, -2, 3, 4, -5, 70 }, chase[2] = { 56, -1 }, pick[2] = { 640, 360 }, tod[1] = { 2 }, at[1] = { 1039 }, look[3] = { 3, 1, 1 }, car[3] = { 77, -65536, 0x400000 };
    used = 0;
    numbers(LIVE_CAM, cam, 6);
    numbers(LIVE_CHASE, chase, 2);
    frame(LIVE_SETTLE, NULL, 0);
    frame(LIVE_LIGHT, "sun=1\n", 6);
    numbers(LIVE_TOD, tod, 1);
    numbers(LIVE_PICK, pick, 2);
    numbers(LIVE_AT, at, 1);
    numbers(LIVE_LOOK, look, 3);
    numbers(LIVE_CAR, car, 3);
    frame(LIVE_QUIT, NULL, 0);
    LiveStream s = { 0 };
    LiveCommand c;
    CHECK(live_stream_feed(&s, wire, used));
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_CAM);
    for (int i = 0; i < 6; i++) CHECK_EQ_INT(c.v[i], cam[i]);
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_CHASE);
    CHECK_EQ_INT(c.v[0], 56);
    CHECK_EQ_INT(c.v[1], -1);
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_SETTLE);
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_LIGHT);
    CHECK_EQ_INT(c.size, 6);
    CHECK_MEM(c.data, "sun=1\n", 6);
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_TOD);
    CHECK_EQ_INT(c.v[0], 2);
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_PICK);
    CHECK_EQ_INT(c.v[1], 360);
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_AT);
    CHECK_EQ_INT(c.v[0], 1039);
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_LOOK);
    CHECK_EQ_INT(c.v[0], 3);
    CHECK_EQ_INT(c.v[1], 1);
    CHECK_EQ_INT(c.v[2], 1);
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_CAR);
    CHECK_EQ_INT(c.v[0], 77);
    CHECK_EQ_INT(c.v[1], -65536);
    CHECK_EQ_INT(c.v[2], 0x400000);
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_QUIT);
    CHECK_EQ_INT(live_stream_next(&s, &c), 0);
    live_stream_free(&s);
}

/* a pipe gives any number of bytes: a command comes out once its last one is in */
static void a_byte_at_a_time(void)
{
    used = 0;
    frame(LIVE_TRI, "abcdef", 6);
    frame(LIVE_SETTLE, NULL, 0);
    LiveStream s = { 0 };
    LiveCommand c;
    int got = 0;
    for (size_t i = 0; i < used; i++) {
        CHECK(live_stream_feed(&s, wire + i, 1));
        while (live_stream_next(&s, &c) == 1) {
            if (got == 0) {
                CHECK_EQ_INT(c.type, LIVE_TRI);
                CHECK_EQ_INT(i, 10);
                CHECK_MEM(c.data, "abcdef", 6);
            } else {
                CHECK_EQ_INT(c.type, LIVE_SETTLE);
                CHECK_EQ_INT(i, used - 1);
            }
            got++;
        }
    }
    CHECK_EQ_INT(got, 2);
    live_stream_free(&s);
}

static void only_the_newest_track(void)
{
    static const int32_t pick[2] = { 1, 2 };
    used = 0;
    frame(LIVE_TRI, "old", 3);
    numbers(LIVE_PICK, pick, 2);
    frame(LIVE_TRI, "new", 3);
    put32(wire + used, 100);   /* a third one, still arriving */
    wire[used + 4] = LIVE_TRI;
    used += 5;
    LiveStream s = { 0 };
    LiveCommand c;
    CHECK(live_stream_feed(&s, wire, used));
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_PICK);
    CHECK_EQ_INT(live_stream_next(&s, &c), 1);
    CHECK_EQ_INT(c.type, LIVE_TRI);
    CHECK_MEM(c.data, "new", 3);
    CHECK_EQ_INT(live_stream_next(&s, &c), 0);
    live_stream_free(&s);
}

static void broken_at(uint32_t length, uint8_t type, size_t bytes)
{
    uint8_t p[16] = { 0 };
    put32(p, length);
    p[4] = type;
    LiveStream s = { 0 };
    LiveCommand c;
    CHECK(live_stream_feed(&s, p, bytes));
    CHECK_EQ_INT(live_stream_next(&s, &c), -1);
    CHECK(!live_stream_feed(&s, p, 1));
    CHECK_EQ_INT(live_stream_next(&s, &c), -1);
    live_stream_free(&s);
}

int main(void)
{
    whole_commands();
    a_byte_at_a_time();
    only_the_newest_track();
    broken_at(0, 0, 4);                       /* no room for the type */
    broken_at(LIVE_WIRE_MAX + 1, LIVE_TRI, 5);
    broken_at(1, 0, 5);                       /* no such type */
    broken_at(1, LIVE_QUIT + 1, 5);
    broken_at(2, LIVE_QUIT, 6);               /* a payload QUIT does not take */
    broken_at(5, LIVE_PICK, 9);               /* half a PICK */
    return TEST_REPORT();
}

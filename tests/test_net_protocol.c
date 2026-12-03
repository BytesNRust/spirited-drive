/* The network protocol number (game/net/net_protocol.c): the four bytes a game announces and a joiner sends. */
#include "game/net/net_protocol.h"

#include "tests/test.h"

#include <stdint.h>

static void test_round_trip(void)
{
    uint8_t tag[NET_PROTOCOL_TAG] = { 0 };
    net_protocol_put(tag, 0x1234);
    CHECK_EQ_INT(net_protocol_get(tag), 0x1234);
}

/* the releases before the number send zeros: they count as the first number */
static void test_unmarked(void)
{
    const uint8_t zeros[NET_PROTOCOL_TAG] = { 0 };
    CHECK_EQ_INT(net_protocol_get(zeros), NET_PROTOCOL_UNMARKED);
    const uint8_t other[NET_PROTOCOL_TAG] = { 'x', 'y', 7, 0 };   /* what a longer name might leave there */
    CHECK_EQ_INT(net_protocol_get(other), NET_PROTOCOL_UNMARKED);
    uint8_t none[NET_PROTOCOL_TAG];
    net_protocol_put(none, 0);                                    /* no such number */
    CHECK_EQ_INT(net_protocol_get(none), NET_PROTOCOL_UNMARKED);
}

static void test_match(void)
{
    uint8_t tag[NET_PROTOCOL_TAG] = { 0 };
    CHECK(net_protocol_matches(tag, NET_PROTOCOL_UNMARKED) != 0);
    CHECK(net_protocol_matches(tag, 3) == 0);
    net_protocol_put(tag, 3);
    CHECK(net_protocol_matches(tag, 3) != 0);
    CHECK(net_protocol_matches(tag, 1) == 0);
}

/* the number this build speaks, and the test harness's stand-in for it */
static void test_ours(void)
{
    CHECK_EQ_INT(net_protocol_ours(NULL), NET_PROTOCOL);
    CHECK_EQ_INT(net_protocol_ours("3"), 3);   /* not this build's own number: told from the default */
    CHECK_EQ_INT(net_protocol_ours(""), NET_PROTOCOL);
    CHECK_EQ_INT(net_protocol_ours("two"), NET_PROTOCOL);
    CHECK_EQ_INT(net_protocol_ours("70000"), NET_PROTOCOL);
}

int main(void)
{
    test_round_trip();
    test_unmarked();
    test_match();
    test_ours();
    return TEST_REPORT();
}

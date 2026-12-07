/* The encrypted game's host key kept by the UDP service (game/net/net_udp_service.c): net_udp_service_keep_key keeps the service's own copy for
 * its opens, net_udp_service_forget_key wipes that copy and the opens after it host no encrypted game (the game's exit calls it). */
#include "game/net/net_udp_service.h"

#include "tests/test.h"

#include <stdint.h>
#include <string.h>

static int all_zero(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (p[i] != 0) return 0;
    return 1;
}

static void test_the_kept_copy_is_wiped(void)
{
    NetUdpService s;
    memset(&s, 0, sizeof s);
    uint8_t key[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    net_udp_service_keep_key(&s, key);
    CHECK(s.host_key != NULL);
    CHECK(s.host_key != key);   /* the service's own copy */
    CHECK(memcmp(s.host_key, key, sizeof key) == 0);
    memset(key, 0, sizeof key);   /* the caller may wipe its own at once */
    CHECK(s.host_key[0] == 1 && s.host_key[9] == 10);
    net_udp_service_forget_key(&s);
    CHECK(s.host_key == NULL);   /* the opens after it host no encrypted game */
    CHECK(all_zero(s.kept_key, sizeof s.kept_key));
}

static void test_forgetting_twice_or_without_a_key(void)
{
    NetUdpService s;
    memset(&s, 0, sizeof s);
    net_udp_service_forget_key(&s);
    net_udp_service_forget_key(&s);
    CHECK(s.host_key == NULL);
    CHECK(all_zero(s.kept_key, sizeof s.kept_key));
}

int main(void)
{
    test_the_kept_copy_is_wiped();
    test_forgetting_twice_or_without_a_key();
    return TEST_REPORT();
}

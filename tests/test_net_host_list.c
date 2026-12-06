/* The direct hosts a search asks (game/net/net_host_list.c): the ones the command line gave and the one the player saved, the saved one
 * first, none twice, at most NET_UDP_HOSTS. */
#include "game/net/net_host_list.h"

#include "tests/test.h"

#include <string.h>

static int count(const char *const *list)
{
    int n = 0;
    while (list[n] != NULL) n++;
    return n;
}

static void test_command_line_only(void)
{
    NetHostList l;
    const char *const base[] = { "127.0.0.1:15001", "10.0.0.2:15000", NULL };
    const char *const *list = net_host_list_init(&l, base);
    CHECK_EQ_INT(count(list), 2);
    CHECK(strcmp(list[0], "127.0.0.1:15001") == 0 && strcmp(list[1], "10.0.0.2:15000") == 0);
    list = net_host_list_init(&l, NULL);
    CHECK_EQ_INT(count(list), 0);
}

static void test_saved_comes_first(void)
{
    NetHostList l;
    const char *const base[] = { "127.0.0.1:15001", NULL };
    net_host_list_init(&l, base);
    const char *const *list = net_host_list_set_saved(&l, "203.0.113.7:15000");
    CHECK_EQ_INT(count(list), 2);
    CHECK(strcmp(list[0], "203.0.113.7:15000") == 0 && strcmp(list[1], "127.0.0.1:15001") == 0);
    list = net_host_list_set_saved(&l, "198.51.100.1:4000");   /* replaced, not added */
    CHECK_EQ_INT(count(list), 2);
    CHECK(strcmp(list[0], "198.51.100.1:4000") == 0);
    list = net_host_list_set_saved(&l, "");                    /* forgotten */
    CHECK_EQ_INT(count(list), 1);
    CHECK(strcmp(list[0], "127.0.0.1:15001") == 0);
    list = net_host_list_set_saved(&l, NULL);
    CHECK_EQ_INT(count(list), 1);
}

static void test_the_saved_text_is_copied(void)
{
    NetHostList l;
    char text[32] = "203.0.113.7:15000";
    net_host_list_init(&l, NULL);
    const char *const *list = net_host_list_set_saved(&l, text);
    memset(text, 'x', sizeof text - 1);                         /* the caller's buffer is its own */
    CHECK(strcmp(list[0], "203.0.113.7:15000") == 0);
    list = net_host_list_set_saved(&l, "1.2.3.4:5000000000000000000000000000000000000000");   /* too long to be one: not kept */
    CHECK_EQ_INT(count(list), 0);
}

static void test_no_twice_and_a_limit(void)
{
    NetHostList l;
    const char *const same[] = { "203.0.113.7:15000", "10.0.0.2:15000", NULL };
    net_host_list_init(&l, same);
    CHECK_EQ_INT(count(net_host_list_set_saved(&l, "203.0.113.7:15000")), 2);   /* the command line's too: once */

    const char *const full[] = { "10.0.0.1:1", "10.0.0.2:1", "10.0.0.3:1", "10.0.0.4:1", "10.0.0.5:1", "10.0.0.6:1",
                                 "10.0.0.7:1", "10.0.0.8:1", NULL };
    net_host_list_init(&l, full);
    const char *const *list = net_host_list_set_saved(&l, "203.0.113.7:15000");
    CHECK_EQ_INT(count(list), NET_HOST_LIST_MAX);
    CHECK(strcmp(list[0], "203.0.113.7:15000") == 0);              /* the saved one is the one that is never left out */
    CHECK(strcmp(list[NET_HOST_LIST_MAX - 1], "10.0.0.7:1") == 0);

    const char *const nine[] = { "10.0.0.1:1", "10.0.0.2:1", "10.0.0.3:1", "10.0.0.4:1", "10.0.0.5:1", "10.0.0.6:1",
                                 "10.0.0.7:1", "10.0.0.8:1", "10.0.0.9:1", NULL };
    CHECK_EQ_INT(count(net_host_list_init(&l, nine)), NET_HOST_LIST_MAX);
}

int main(void)
{
    test_command_line_only();
    test_saved_comes_first();
    test_the_saved_text_is_copied();
    test_no_twice_and_a_limit();
    return TEST_REPORT();
}

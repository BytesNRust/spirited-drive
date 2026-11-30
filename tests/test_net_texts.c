/* The Multiplayer screen's words: the host's name in the banners, and the list of what to check when no race is found. */
#include "game/frontend/net_texts.h"
#include "test.h"

#include <string.h>

static void test_all_there(void)
{
    for (int german = 0; german < 2; german++)
        for (int i = 0; i < NET_TEXT_COUNT; i++) CHECK(net_text_of((NetText)i, german)[0] != '\0');
    CHECK(strcmp(net_text_of(NET_TEXT_HOST, 0), "Host a race") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_HOST, 1), "Rennen er\x94" "ffnen") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_FULL, 0), "Race full. Watch it?") == 0);
}

static void test_named(void)
{
    char out[80];
    net_text_named(NET_TEXT_JOINING, 0, "EDGAR", out, sizeof out);
    CHECK(strcmp(out, "Joining EDGAR's race...") == 0);
    net_text_named(NET_TEXT_JOINED, 1, "EDGAR", out, sizeof out);
    CHECK(strcmp(out, "EDGARs Rennen beigetreten.") == 0);
    net_text_named(NET_TEXT_NO_ANSWER, 0, "%s%n", out, sizeof out);   /* a name off the network is only ever data */
    CHECK(strcmp(out, "%s%n's race did not answer.") == 0);
    char small[10];
    net_text_named(NET_TEXT_JOINING, 0, "EDGAR", small, sizeof small);
    CHECK(strcmp(small, "Joining E") == 0);
}

static void test_checklist(void)
{
    char lines[NET_CHECK_LINES][NET_CHECK_TEXT];
    CHECK_EQ_INT(net_check_lines(0, NET_ON_MAC, "0.10.1", "192.168.50.124", lines), 9);
    CHECK(strcmp(lines[0], "None found:") == 0);
    CHECK(strcmp(lines[4], "Same version: 0.10.1") == 0);
    CHECK(strcmp(lines[5], "Mac: Local Network on?") == 0);
    CHECK(strcmp(lines[8], "192.168.50.124") == 0);
    CHECK_EQ_INT(net_check_lines(1, NET_ON_WINDOWS, "0.11.0", "10.0.0.2", lines), 9);
    CHECK(strcmp(lines[5], "Windows: privates Netzwerk?") == 0);
    CHECK_EQ_INT(net_check_lines(0, NET_ON_LINUX, "0.11.0", "10.0.0.2", lines), 8);
    CHECK(strcmp(lines[5], "Your address") == 0);
    CHECK_EQ_INT(net_check_lines(0, NET_ON_LINUX, "0.11.0", "", lines), 5);
    CHECK(strcmp(lines[4], "Same version: 0.11.0") == 0);
}

int main(void)
{
    test_all_there();
    test_named();
    test_checklist();
    return TEST_REPORT();
}

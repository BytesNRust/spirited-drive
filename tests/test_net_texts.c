/* The Multiplayer screen's words: the host's name in the banners, and the list of what to check when no race is found. */
#include "game/frontend/net_texts.h"
#include "game/race/race_net_session.h"
#include "test.h"

#include <string.h>

static void test_all_there(void)
{
    for (int german = 0; german < 2; german++)
        for (int i = 0; i < NET_TEXT_COUNT; i++) CHECK(net_text_of((NetText)i, german)[0] != '\0');
    CHECK(strcmp(net_text_of(NET_TEXT_HOST, 0), "Host a race") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_HOST, 1), "Rennen er\x94" "ffnen") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_FULL, 0), "Race full. Watch it?") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_UPDATE_LATEST, 0), "Update to the latest.") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_UPDATE_LATEST, 1), "Neueste Version laden.") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_ADDRESS, 0), "Connect to IP...") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_ADDRESS, 1), "Mit IP verbinden...") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_LIST_TITLE, 0), "Races in your LAN") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_LIST_TITLE, 1), "Rennen in deinem LAN") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_SEARCH_RACES, 0), "SEARCH RACES") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_SEARCH_RACES, 1), "SEARCH RACES") == 0);   /* no German yet: the English */
    CHECK(strcmp(net_text_of(NET_TEXT_NOT_ADDRESS, 0), "Not an address: use IP or IP:PORT.") == 0);
    CHECK(strcmp(net_text_of(NET_TEXT_NOT_ADDRESS, 1), "Keine Adresse: IP oder IP:PORT.") == 0);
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
    CHECK_EQ_INT(net_check_lines(0, NET_ON_MAC, "0.10.1", "192.168.50.124", lines), 10);
    CHECK(strcmp(lines[0], "None found:") == 0);
    CHECK(strcmp(lines[4], "Network version: 3") == 0);
    CHECK(strcmp(lines[5], "Local Network on?") == 0);          /* no "Mac:" in front */
    CHECK(strcmp(lines[6], "Game Version: 0.10.1") == 0);       /* just before the address, informative */
    CHECK(strcmp(lines[7], "Your address") == 0);
    CHECK(strcmp(lines[9], "192.168.50.124") == 0);
    CHECK_EQ_INT(net_check_lines(1, NET_ON_WINDOWS, "0.11.0", "10.0.0.2", lines), 10);
    CHECK(strcmp(lines[4], "Netzwerkversion: 3") == 0);
    CHECK(strcmp(lines[5], "Windows: privates Netzwerk?") == 0);
    CHECK(strcmp(lines[6], "Spielversion: 0.11.0") == 0);
    CHECK_EQ_INT(net_check_lines(1, NET_ON_MAC, "0.11.0", "", lines), 7);
    CHECK(strcmp(lines[5], "Lokales Netzwerk?") == 0);
    CHECK_EQ_INT(net_check_lines(0, NET_ON_LINUX, "0.11.0", "10.0.0.2", lines), 9);
    CHECK(strcmp(lines[5], "Game Version: 0.11.0") == 0);
    CHECK(strcmp(lines[6], "Your address") == 0);
    CHECK_EQ_INT(net_check_lines(0, NET_ON_LINUX, "0.11.0", "", lines), 6);
    CHECK(strcmp(lines[5], "Game Version: 0.11.0") == 0);      /* still shown without an address */
}

/* the original's banners, by their address, given the screen's words */
static void test_the_originals_banners(void)
{
    char out[80];
    CHECK(strcmp(net_text_banner(RACE_NET_CREATED, "", out, sizeof out), "Race open. Others can join now.") == 0);
    CHECK(strcmp(net_text_banner(RACE_NET_CREATE_FAILED_G, "", out, sizeof out), "Rennen konnte nicht er\x94" "ffnet werden.") == 0);
    CHECK(strcmp(net_text_banner(RACE_NET_CONNECTING, "EDGAR", out, sizeof out), "Joining EDGAR's race...") == 0);
    CHECK(strcmp(net_text_banner(RACE_NET_CONNECTED_G, "EDGAR", out, sizeof out), "EDGARs Rennen beigetreten.") == 0);
    CHECK(strcmp(net_text_banner(RACE_NET_CONNECT_FAILED, "EDGAR", out, sizeof out), "EDGAR's race did not answer.") == 0);
    CHECK(strcmp(net_text_banner(RACE_NET_LINK_FAILED_G, "EDGAR", out, sizeof out), "EDGARs Rennen antwortet nicht.") == 0);
    CHECK(net_text_banner(RACE_NET_CONNECTING, "", out, sizeof out) == NULL);   /* no race picked: the original's */
    CHECK(net_text_banner(RACE_NET_ABORTED, "EDGAR", out, sizeof out) == NULL);
}

static int ten_a_letter(void *ctx, const char *s, size_t n)
{
    (void)ctx;
    (void)s;
    return (int)n * 10;
}

/* a line too wide breaks at the last space that fits; one that fits, or has no space to break at, stays whole */
static void test_fit(void)
{
    const char *const t = "Check the IP, the port, the key.";   /* 32 letters */
    CHECK_EQ_INT((int)net_text_fit(t, 400, ten_a_letter, NULL), 32);
    CHECK_EQ_INT((int)net_text_fit(t, 200, ten_a_letter, NULL), 17);   /* "Check the IP, the" */
    CHECK_EQ_INT((int)net_text_fit(t, 100, ten_a_letter, NULL), 9);    /* "Check the" */
    CHECK_EQ_INT((int)net_text_fit(t, 30, ten_a_letter, NULL), 5);     /* a word too wide alone: the first word */
    CHECK_EQ_INT((int)net_text_fit("Unbreakable", 30, ten_a_letter, NULL), 11);
    CHECK_EQ_INT((int)net_text_fit("", 30, ten_a_letter, NULL), 0);
}

int main(void)
{
    test_fit();
    test_the_originals_banners();
    test_all_there();
    test_named();
    test_checklist();
    return TEST_REPORT();
}

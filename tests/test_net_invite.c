/* The invite key's text (game/net/net_invite.c): 80 bits as 16 Crockford base32 symbols in four groups, and the "IP:PORT#KEY" line split. */
#include "game/net/net_address.h"
#include "game/net/net_invite.h"

#include "tests/test.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int parse(uint8_t key[NET_INVITE_BYTES], const char *text) { return net_invite_parse(key, text, strlen(text)); }

static int all(const uint8_t key[NET_INVITE_BYTES], uint8_t v)
{
    for (int i = 0; i < NET_INVITE_BYTES; i++)
        if (key[i] != v)
            return 0;
    return 1;
}

static void fill(uint8_t key[NET_INVITE_BYTES], uint8_t v) { memset(key, v, NET_INVITE_BYTES); }

static void test_vectors(void)
{
    char text[NET_INVITE_TEXT + 1];
    uint8_t key[NET_INVITE_BYTES];
    fill(key, 0);
    net_invite_format(text, key);
    CHECK(strcmp(text, "0000-0000-0000-0000") == 0);
    fill(key, 0xFF);
    net_invite_format(text, key);
    CHECK(strcmp(text, "ZZZZ-ZZZZ-ZZZZ-ZZZZ") == 0);
    for (int i = 0; i < NET_INVITE_BYTES; i++)
        key[i] = (uint8_t)i;
    net_invite_format(text, key);
    CHECK(strcmp(text, "000G-40R4-0M30-E209") == 0);   /* 00 01 02 03 04 05 06 07 08 09, five bits at a time, the top bits first */
    uint8_t back[NET_INVITE_BYTES];
    CHECK_EQ_INT(parse(back, "000G-40R4-0M30-E209"), 1);
    CHECK(memcmp(back, key, sizeof key) == 0);
    CHECK_EQ_INT(strlen(text), NET_INVITE_TEXT);
}

static void test_round_trip(void)
{
    uint32_t s = 12345u;
    for (int n = 0; n < 2000; n++) {
        uint8_t key[NET_INVITE_BYTES], back[NET_INVITE_BYTES];
        char text[NET_INVITE_TEXT + 1];
        for (int i = 0; i < NET_INVITE_BYTES; i++) {
            s = s * 1664525u + 1013904223u;
            key[i] = (uint8_t)(s >> 24);
        }
        net_invite_format(text, key);
        CHECK_EQ_INT(strlen(text), NET_INVITE_TEXT);
        CHECK(text[4] == '-' && text[9] == '-' && text[14] == '-');
        for (int i = 0; text[i]; i++)
            CHECK(strchr("ILOU", text[i]) == NULL);   /* the symbols Crockford leaves out */
        CHECK_EQ_INT(parse(back, text), 1);
        CHECK(memcmp(back, key, sizeof key) == 0);
    }
}

static void test_forms(void)
{
    uint8_t want[NET_INVITE_BYTES], got[NET_INVITE_BYTES];
    CHECK_EQ_INT(parse(want, "K7QM-2FXD-9RTA-HC4P"), 1);
    const char *same[] = { "K7QM2FXD9RTAHC4P", "k7qm-2fxd-9rta-hc4p", "k7qm2fxd9rtahc4p", "K7QM 2FXD 9RTA HC4P", " K7QM-2FXD-9RTA-HC4P ",
                           "K-7-Q-M2FXD9RTAHC4P-", "K7QM--2FXD-9RTA-HC4P" };
    for (size_t i = 0; i < sizeof same / sizeof *same; i++) {
        fill(got, 0x55);
        CHECK_EQ_INT(parse(got, same[i]), 1);
        CHECK(memcmp(got, want, sizeof got) == 0);
    }
}

static void test_substitutions(void)
{
    uint8_t a[NET_INVITE_BYTES], b[NET_INVITE_BYTES];
    CHECK_EQ_INT(parse(a, "0011-0011-0011-0011"), 1);
    const char *same[] = { "OO11-OO11-OO11-OO11", "oOiI-oOlL-0OiL-0o1l", "0O1I-0O1L-0O1I-0O1L" };
    for (size_t i = 0; i < sizeof same / sizeof *same; i++) {
        CHECK_EQ_INT(parse(b, same[i]), 1);
        if (i != 1)
            CHECK(memcmp(a, b, sizeof a) == 0);
    }
    CHECK_EQ_INT(parse(b, "OOII-OOLL-OOII-OOLL"), 1);
    CHECK_EQ_INT(parse(a, "0011-0011-0011-0011"), 1);
    CHECK(memcmp(a, b, sizeof a) == 0);
}

static void test_lengths(void)
{
    const char *symbols = "K7QM2FXD9RTAHC4P";
    for (int n = 0; n <= 40; n++) {
        char text[64];
        for (int i = 0; i < n; i++)
            text[i] = symbols[i % 16];
        text[n] = 0;
        uint8_t key[NET_INVITE_BYTES];
        fill(key, 0xAA);
        CHECK_EQ_INT(net_invite_parse(key, text, (size_t)n), n == 16 ? 1 : 0);
        if (n != 16)
            CHECK(all(key, 0));   /* nothing half-parsed is left */
    }
}

static void test_bad_symbols(void)
{
    for (int c = 1; c < 256; c++) {
        char text[NET_INVITE_TEXT + 1] = "K7QM-2FXD-9RTA-HC4P";
        uint8_t key[NET_INVITE_BYTES];
        for (int pos = 0; pos < NET_INVITE_TEXT; pos += 3) {
            const char saved = text[pos];
            if (saved == '-')
                continue;
            text[pos] = (char)c;
            fill(key, 0xAA);
            const int ok = net_invite_parse(key, text, NET_INVITE_TEXT);
            const int usable = strchr("0123456789ABCDEFGHJKMNPQRSTVWXYZabcdefghjkmnpqrstvwxyzOoIiLl", c) != NULL;
            CHECK_EQ_INT(ok, usable);
            if (!ok)
                CHECK(all(key, 0));
            text[pos] = saved;
        }
    }
    uint8_t key[NET_INVITE_BYTES];
    CHECK_EQ_INT(parse(key, "U7QM-2FXD-9RTA-HC4P"), 0);
    CHECK_EQ_INT(parse(key, "K7QM-2FXD-9RTA-HC4#"), 0);
    CHECK_EQ_INT(net_invite_parse(key, "K7QM-2FXD-9RTA-HC4P\0", 20), 0);   /* a NUL inside the text is no symbol */
}

static void test_split(void)
{
    uint8_t want[NET_INVITE_BYTES], key[NET_INVITE_BYTES];
    size_t an = 99;
    CHECK_EQ_INT(parse(want, "K7QM-2FXD-9RTA-HC4P"), 1);

    const char *plain = "203.0.113.7:9495";
    fill(key, 0x77);
    CHECK_EQ_INT(net_invite_split(plain, strlen(plain), &an, key), 0);
    CHECK_EQ_INT(an, strlen(plain));
    CHECK(all(key, 0x77));   /* untouched */

    const char *line = "203.0.113.7:9495#K7QM-2FXD-9RTA-HC4P";
    CHECK_EQ_INT(net_invite_split(line, strlen(line), &an, key), 1);
    CHECK_EQ_INT(an, 16);
    CHECK(memcmp(key, want, sizeof key) == 0);

    const char *low = "10.0.0.5#k7qm2fxd9rtahc4p";
    fill(key, 0);
    CHECK_EQ_INT(net_invite_split(low, strlen(low), &an, key), 1);
    CHECK_EQ_INT(an, 8);
    CHECK(memcmp(key, want, sizeof key) == 0);

    const char *longest = "255.255.255.255:65535#K7QM-2FXD-9RTA-HC4P";
    CHECK_EQ_INT(strlen(longest), 41);
    CHECK_EQ_INT(net_invite_split(longest, strlen(longest), &an, key), 1);
    CHECK_EQ_INT(an, 21);

    const char *bad[] = { "1.2.3.4:5#K7QM", "1.2.3.4:5#", "1.2.3.4:5#K7QM-2FXD-9RTA-HC4P#", "1.2.3.4:5#K7QM-2FXD-9RTA-HC4P#K7QM-2FXD-9RTA-HC4P",
                          "1.2.3.4:5##K7QM-2FXD-9RTA-HC4P", "#K7QM-2FXD-9RTA-HC4U", "1.2.3.4:5#K7QM-2FXD-9RTA-HC4PP" };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        fill(key, 0x77);
        CHECK_EQ_INT(net_invite_split(bad[i], strlen(bad[i]), &an, key), -1);
        CHECK(all(key, 0));
    }
    /* '#' alone with nothing before it is still a key line: the address part is checked elsewhere */
    CHECK_EQ_INT(net_invite_split("#K7QM-2FXD-9RTA-HC4P", 20, &an, key), 1);
    CHECK_EQ_INT(an, 0);
    /* n limits what is read: a '#' past it does not count */
    fill(key, 0x77);
    CHECK_EQ_INT(net_invite_split("1.2.3.4:5#K7QM-2FXD-9RTA-HC4P", 7, &an, key), 0);
    CHECK_EQ_INT(an, 7);
    CHECK(all(key, 0x77));
}

/* the line the host copies: "a.b.c.d:port#KEY", the one a guest pastes in the IP field (net_address_parse reads it back) */
static void test_line(void)
{
    uint8_t key[NET_INVITE_BYTES], back[NET_INVITE_BYTES];
    const uint8_t ip[4] = { 192, 168, 1, 20 };
    char line[NET_INVITE_LINE + 1], canon[NET_ADDRESS_TEXT];
    size_t an = 0;
    fill(key, 0x5a);
    net_invite_line(line, ip, 9496, key);
    char text[NET_INVITE_TEXT + 1];
    net_invite_format(text, key);
    char want[64];
    snprintf(want, sizeof want, "192.168.1.20:9496#%s", text);
    CHECK(strcmp(line, want) == 0);
    CHECK_EQ_INT(net_invite_split(line, strlen(line), &an, back), 1);
    CHECK(memcmp(key, back, sizeof key) == 0);
    CHECK_EQ_INT(net_address_parse(line, strlen(line), canon) != 0, 1);
    /* the longest: 255.255.255.255:65535#KEY fits NET_INVITE_LINE */
    const uint8_t top[4] = { 255, 255, 255, 255 };
    net_invite_line(line, top, 65535, key);
    CHECK_EQ_INT((int)strlen(line), NET_INVITE_LINE);
}

int main(void)
{
    test_vectors();
    test_round_trip();
    test_forms();
    test_substitutions();
    test_lengths();
    test_bad_symbols();
    test_split();
    test_line();
    return TEST_REPORT();
}

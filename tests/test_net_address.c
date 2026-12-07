/* The address a player types or pastes to join a host the broadcast does not reach (game/net/net_address.c): outside text, so the
 * parser takes only what is an IPv4 address with an optional port, whatever else it is handed. */
#include "game/net/net_address.h"

#include "tests/test.h"

#include <stdio.h>
#include <string.h>

static int parse(const char *text, char out[NET_ADDRESS_TEXT]) { return net_address_parse(text, strlen(text), out); }

static void good(const char *text, const char *want)
{
    char out[NET_ADDRESS_TEXT];
    memset(out, 'x', sizeof out);
    CHECK_EQ_INT(parse(text, out), 1);
    CHECK(strcmp(out, want) == 0);
}

static void bad(const char *text)
{
    char out[NET_ADDRESS_TEXT];
    memset(out, 'x', sizeof out);
    CHECK_EQ_INT(parse(text, out), 0);
    CHECK_EQ_INT(out[0], 0);   /* nothing half-written is left to be used */
}

static void test_good(void)
{
    good("203.0.113.7", "203.0.113.7:15000");      /* the port is the game's when there is none */
    good("203.0.113.7:15000", "203.0.113.7:15000");
    good("192.168.1.20:4000", "192.168.1.20:4000");
    good("10.0.0.1:1", "10.0.0.1:1");
    good("10.0.0.1:65535", "10.0.0.1:65535");
    good("127.0.0.1:15001", "127.0.0.1:15001");   /* a second game on this machine */
    good("1.2.3.4", "1.2.3.4:15000");
    good("100.64.0.9", "100.64.0.9:15000");       /* a VPN's */
}

static void test_trim(void)
{
    good("  203.0.113.7:15000", "203.0.113.7:15000");
    good("203.0.113.7:15000  \n", "203.0.113.7:15000");   /* what a paste brings */
    good("\t203.0.113.7\r\n", "203.0.113.7:15000");
    good("\r\n 10.1.2.3:99 \r\n", "10.1.2.3:99");
    bad("203.0.113. 7");                                  /* nothing inside */
    bad("203.0.113.7 :15000");
    bad("203.0.113.7: 15000");
    bad("203.0.113.7 15000");
    bad("203.0.113.7\n15000");
}

static void test_refused(void)
{
    bad("");
    bad("   ");
    bad("1.2.3");            /* three numbers */
    bad("1.2.3.4.5");
    bad("1.2.3.");
    bad(".1.2.3");
    bad("1..2.3");
    bad("256.1.1.1");
    bad("1.1.1.256");
    bad("1.2.3.999");
    bad("-1.2.3.4");
    bad("+1.2.3.4");
    bad("0x7f.0.0.1");       /* no other bases */
    bad("010.0.0.1");        /* a leading zero reads as octal in some places */
    bad("1.2.3.04");
    bad("1.2.3.4:");         /* a colon with no port */
    bad("1.2.3.4:0");
    bad("1.2.3.4:65536");
    bad("1.2.3.4:99999999999999999999");
    bad("1.2.3.4:-5");
    bad("1.2.3.4:015000");
    bad("1.2.3.4:15000:1");
    bad("1.2.3.4:15x");
    bad("::1");
    bad("[::1]:15000");      /* IPv6 is not wired */
    bad("example.com");      /* no names: a lookup can stall the game */
    bad("example.com:15000");
    bad("localhost:15000");
    bad("1.2.3.4#K7QM");     /* a key that is not complete */
    bad("http://1.2.3.4");
    bad("1.2.3.4\"");
    bad("0.0.0.0");          /* not a host */
    bad("0.1.2.3");
    bad("255.255.255.255");  /* the broadcast */
    bad("224.0.0.1");        /* multicast */
    bad("239.255.255.250:1900");
}

static void test_outside_text(void)
{
    char out[NET_ADDRESS_TEXT];
    char big[1024];
    memset(big, '1', sizeof big - 1), big[sizeof big - 1] = 0;
    CHECK_EQ_INT(parse(big, out), 0);                    /* far longer than any address */
    CHECK_EQ_INT(out[0], 0);
    memset(big, ' ', sizeof big - 1);
    memcpy(big + 300, "1.2.3.4", 7);
    CHECK_EQ_INT(parse(big, out), 0);                    /* a long pad is not trimmed to an address: the field never gives more than 255 */
}

static void test_length_is_given(void)
{
    char out[NET_ADDRESS_TEXT];
    const char text[] = { '1', '.', '2', '.', '3', '.', '4', ':', '9', '9', 'x', 'y' };   /* not terminated: the count rules */
    CHECK_EQ_INT(net_address_parse(text, 10, out), 1);
    CHECK(strcmp(out, "1.2.3.4:99") == 0);
    CHECK_EQ_INT(net_address_parse(text, 11, out), 0);   /* the x */
    const char with_nul[] = { '1', '.', '2', '.', '3', '.', '4', 0, '5' };   /* an embedded NUL is not an end */
    CHECK_EQ_INT(net_address_parse(with_nul, sizeof with_nul, out), 0);
    CHECK_EQ_INT(net_address_parse(NULL, 0, out), 0);
    CHECK_EQ_INT(net_address_parse("1.2.3.4", 7, NULL), 0);
}

static void test_text_fits(void)
{
    char out[NET_ADDRESS_TEXT];
    CHECK_EQ_INT(parse("223.255.255.254:65535#K7QM-2FXD-9RTA-HC4P", out), 1);
    CHECK_EQ_INT((int)strlen(out), NET_ADDRESS_TEXT - 1);   /* the longest an address is fits its buffer */
}

static void test_invite_line(void)
{
    good("203.0.113.7:15000#K7QM-2FXD-9RTA-HC4P", "203.0.113.7:15000#K7QM-2FXD-9RTA-HC4P");
    good("203.0.113.7#K7QM-2FXD-9RTA-HC4P", "203.0.113.7:15000#K7QM-2FXD-9RTA-HC4P");   /* the game's port; the line is made whole */
    good("  203.0.113.7:4000#k7qm2fxd9rtahc4p \n", "203.0.113.7:4000#K7QM-2FXD-9RTA-HC4P");   /* any case, no hyphens, trimmed: written the one way */
    good("223.255.255.254:65535#K7QM-2FXD-9RTA-HC4P", "223.255.255.254:65535#K7QM-2FXD-9RTA-HC4P");   /* the longest line */
    bad("203.0.113.7#");
    bad("203.0.113.7#K7QM-2FXD-9RTA-HC4");        /* 15 symbols */
    bad("203.0.113.7#K7QM-2FXD-9RTA-HC4PP");      /* 17 */
    bad("203.0.113.7#K7QM-2FXD-9RTA-HC4U");       /* U is not a symbol */
    bad("203.0.113.7#K7QM-2FXD-9RTA-HC4P#K7QM");  /* a second key */
    bad("#K7QM-2FXD-9RTA-HC4P");                   /* a key and no address */
    bad("example.com#K7QM-2FXD-9RTA-HC4P");
    bad("203.0.113.7:#K7QM-2FXD-9RTA-HC4P");
}

/* a race's address in the list (the UDP driver's: the IP's four bytes, then the port's two, high first) against a saved line */
static void test_the_race_at_a_line(void)
{
    static const uint8_t AT[6] = { 203, 0, 113, 7, 0x3a, 0x98 };   /* 203.0.113.7:15000 */
    CHECK(net_address_is("203.0.113.7:15000", AT));
    CHECK(net_address_is("203.0.113.7:15000#K7QM-2FXD-9RTA-HC4P", AT));   /* the key is not the address */
    CHECK(!net_address_is("203.0.113.7:15001", AT));
    CHECK(!net_address_is("203.0.113.8:15000", AT));
    CHECK(!net_address_is("3.0.113.7:15000", AT));
    CHECK(!net_address_is("", AT));
    CHECK(!net_address_is(NULL, AT));
    CHECK(!net_address_is("203.0.113.7", AT));   /* only canonical lines: the port written */
    static const uint8_t HIGH[6] = { 223, 255, 255, 254, 0xff, 0xff };
    CHECK(net_address_is("223.255.255.254:65535", HIGH));
}

int main(void)
{
    test_the_race_at_a_line();
    test_invite_line();
    test_good();
    test_trim();
    test_refused();
    test_outside_text();
    test_length_is_given();
    test_text_fits();
    return TEST_REPORT();
}

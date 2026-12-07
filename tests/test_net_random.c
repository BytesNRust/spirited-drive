/* The random source of the encrypted games (game/net/net_random.c) and the vendored Monocypher it sits beside: the library gives the
 * published answers for the two primitives the games' handshake starts from, and the source gives bytes that differ from call to call. */
#include "game/net/net_random.h"

#include "third_party/monocypher/monocypher.h"

#include "tests/test.h"

#include <stdint.h>
#include <string.h>

static void hex(const char *text, uint8_t *out, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        unsigned v = 0;
        for (int k = 0; k < 2; k++) {
            const char c = text[i * 2 + (size_t)k];
            v = v * 16 + (unsigned)(c <= '9' ? c - '0' : c - 'a' + 10);
        }
        out[i] = (uint8_t)v;
    }
}

/* RFC 7748, 5.2: the first X25519 vector */
static void test_x25519_published_vector(void)
{
    uint8_t scalar[32], point[32], want[32], got[32];
    hex("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4", scalar, 32);
    hex("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c", point, 32);
    hex("c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552", want, 32);
    crypto_x25519(got, scalar, point);
    CHECK(memcmp(got, want, 32) == 0);
}

/* RFC 7693, appendix A: BLAKE2b-512 of "abc" */
static void test_blake2b_published_vector(void)
{
    uint8_t want[64], got[64];
    hex("ba80a53f981c4d0d6a2797b69f12f6e94c212f14685ac4b74b12bb6fdbffa2d17d87c5392aab792dc252d5de4533cc9518d38aa8dbf1925ab92386edd4009923", want, 64);
    crypto_blake2b(got, 64, (const uint8_t *)"abc", 3);
    CHECK(memcmp(got, want, 64) == 0);
}

static void test_random_bytes_differ(void)
{
    uint8_t a[32] = { 0 }, b[32] = { 0 }, zero[32] = { 0 };
    CHECK_EQ_INT(net_random_fill(a, sizeof a), 1);
    CHECK_EQ_INT(net_random_fill(b, sizeof b), 1);
    CHECK(memcmp(a, b, sizeof a) != 0);
    CHECK(memcmp(a, zero, sizeof a) != 0);
}

/* a request of any length is filled whole (the system call takes at most 256 at a time) */
static void test_a_long_fill_is_whole(void)
{
    uint8_t big[1000];
    memset(big, 0, sizeof big);
    CHECK_EQ_INT(net_random_fill(big, sizeof big), 1);
    int zeros_tail = 0;
    for (size_t i = sizeof big - 64; i < sizeof big; i++) zeros_tail += big[i] == 0;
    CHECK(zeros_tail < 16);
    CHECK_EQ_INT(net_random_fill(big, 0), 1);
}

int main(void)
{
    test_x25519_published_vector();
    test_blake2b_published_vector();
    test_random_bytes_differ();
    test_a_long_fill_is_whole();
    return TEST_REPORT();
}

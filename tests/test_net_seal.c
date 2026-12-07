/* The encrypted games' cipher layer (game/net/net_seal.c): the published vector of Noise_NNpsk0_25519_ChaChaPoly_BLAKE2b (cacophony's, message by message and the
 * transport after it), RFC 8439's AEAD tag, a round trip, every byte flipped and every truncation refused, the replay window, a wrong key giving nothing, and the
 * first message costing no X25519. */
#include "game/net/net_seal.h"

#include "third_party/monocypher/monocypher.h"

#include "tests/test.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char V_PROLOGUE[] = "4a6f686e2047616c74";
static const char V_PSK[] = "54686973206973206d7920417573747269616e20706572737065637469766521";
static const char V_INIT_E[] = "893e28b9dc6ca8d611ab664754b8ceb7bac5117349a4439a6b0569da977c464a";
static const char V_RESP_E[] = "bbdb4cdbd309f1a1f2e1456967fe288cadd6f712d65dc7b7793d5e63da6b375b";
static const char V_HASH[] = "ed5e9692d0ab507b6c2beec3f584fd5b127817a9d20b26cd50aa72c507260fa31aa7d88dd3723316338af37ce0b4cfb2923aeb848bbf2b934911306f01ffc963";
static const char V_PAY0[] = "4c756477696720766f6e204d69736573";
static const char V_CT0[] = "ca35def5ae56cec33dc2036731ab14896bc4c75dbb07a61f879f8e3afa4c7944ed63df2f5a12aee1185ee9c50305f2ecf12421dcb53c047a63b784cf7c54a105";
static const char V_PAY1[] = "4d757272617920526f746862617264";
static const char V_CT1[] = "95ebc60d2b1fa672c1f46a8aa265ef51bfe38e7ccb39ec5be34069f1448088430e0fe7d5c0c9b92f7478716c8852f1b4f389edb75e3ebe546fafafd5b6f0f7";
static const char V_PAY2[] = "462e20412e20486179656b";
static const char V_CT2[] = "0fe04b26dcfbb69f8a6a94c61f1a26ef88769218d32f5d17c068a6";
static const char V_PAY3[] = "4361726c204d656e676572";
static const char V_CT3[] = "2239e0c540c01f09eb1f4cc5258fd5acfefff18a5a3773f21b7bfe";
static const char V_PAY4[] = "4a65616e2d426170746973746520536179";
static const char V_CT4[] = "f216cb03d30fb8af1e561fe02a07552d09b416e27a75e62c77d193718b0bdaae9f";
static const char V_PAY5[] = "457567656e2042f6686d20766f6e2042617765726b";
static const char V_CT5[] = "6e8baf98b944184dd7dc5ef14d8108cbeca626de118a5460f3308e294d61e17238bce29bd9";

static size_t hex(const char *text, uint8_t *out)
{
    const size_t n = strlen(text) / 2;
    for (size_t i = 0; i < n; i++) {
        unsigned v = 0;
        for (int k = 0; k < 2; k++) {
            const char c = text[i * 2 + (size_t)k];
            v = v * 16 + (unsigned)(c <= '9' ? c - '0' : c - 'a' + 10);
        }
        out[i] = (uint8_t)v;
    }
    return n;
}

/* RFC 8439, 2.8.2 */
static void test_aead_published_tag(void)
{
    uint8_t key[32], nonce[12], aad[12], tag[16], want[16], cipher[114], back[114];
    for (int i = 0; i < 32; i++) key[i] = (uint8_t)(0x80 + i);
    hex("070000004041424344454647", nonce);
    hex("50515253c0c1c2c3c4c5c6c7", aad);
    hex("1ae10b594f09e26a7e902ecbd0600691", want);
    const char *const text = "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.";
    net_seal_aead_lock(cipher, tag, key, nonce, aad, sizeof aad, (const uint8_t *)text, strlen(text));
    CHECK(memcmp(tag, want, 16) == 0);
    CHECK_EQ_INT(cipher[0], 0xd3);
    CHECK_EQ_INT(cipher[1], 0x1a);
    CHECK_EQ_INT(net_seal_aead_unlock(back, key, nonce, aad, sizeof aad, cipher, strlen(text), tag), 1);
    CHECK(memcmp(back, text, strlen(text)) == 0);
    tag[15] ^= 1;
    memset(back, 0, sizeof back);
    CHECK_EQ_INT(net_seal_aead_unlock(back, key, nonce, aad, sizeof aad, cipher, strlen(text), tag), 0);
    CHECK_EQ_INT(back[0], 0);   /* nothing written for a refused one */
}

static void nonce_of(uint64_t n, uint8_t nonce[12])
{
    memset(nonce, 0, 12);
    for (int i = 0; i < 8; i++) nonce[4 + i] = (uint8_t)(n >> (8 * i));
}

static void test_noise_published_vector(void)
{
    uint8_t prologue[16], psk[32], ie[32], re[32], hash[64], pay[6][32], ct[6][80], buf[128], got[64];
    size_t prologue_n = hex(V_PROLOGUE, prologue), pay_n[6], ct_n[6];
    hex(V_PSK, psk), hex(V_INIT_E, ie), hex(V_RESP_E, re), hex(V_HASH, hash);
    const char *const pays[6] = { V_PAY0, V_PAY1, V_PAY2, V_PAY3, V_PAY4, V_PAY5 };
    const char *const cts[6] = { V_CT0, V_CT1, V_CT2, V_CT3, V_CT4, V_CT5 };
    for (int i = 0; i < 6; i++) pay_n[i] = hex(pays[i], pay[i]), ct_n[i] = hex(cts[i], ct[i]);

    NetSealHs a, b;
    net_seal_hs_start(&a, psk, prologue, prologue_n, ie);
    net_seal_hs_start(&b, psk, prologue, prologue_n, re);
    size_t n = net_seal_hs_write1(&a, pay[0], pay_n[0], buf);
    CHECK_EQ_INT((int)n, (int)ct_n[0]);
    CHECK(memcmp(buf, ct[0], ct_n[0]) == 0);
    size_t got_n = 0;
    CHECK_EQ_INT(net_seal_hs_read1(&b, buf, n, got, &got_n), 1);
    CHECK(got_n == pay_n[0] && memcmp(got, pay[0], got_n) == 0);
    n = net_seal_hs_write2(&b, pay[1], pay_n[1], buf);
    CHECK_EQ_INT((int)n, (int)ct_n[1]);
    CHECK(memcmp(buf, ct[1], ct_n[1]) == 0);
    CHECK_EQ_INT(net_seal_hs_read2(&a, buf, n, got, &got_n), 1);
    CHECK(got_n == pay_n[1] && memcmp(got, pay[1], got_n) == 0);
    CHECK(memcmp(a.h, hash, 64) == 0);
    CHECK(memcmp(b.h, hash, 64) == 0);

    NetSealLink la, lb;
    net_seal_hs_split(&a, 1, &la);
    net_seal_hs_split(&b, 0, &lb);
    CHECK(memcmp(a.ck, (uint8_t[64]){ 0 }, 64) == 0);   /* the handshake is wiped */
    /* the transport messages: the initiator sends 2 and 4, the responder 3 and 5 (nonces 0, 1 on each side) */
    for (int i = 2; i < 6; i++) {
        const NetSealLink *const from = i % 2 == 0 ? &la : &lb;
        const uint64_t counter = (uint64_t)((i - 2) / 2);
        uint8_t nonce[12], tag[16], cipher[40];
        nonce_of(counter, nonce);
        net_seal_aead_lock(cipher, tag, from->send_key, nonce, NULL, 0, pay[i], pay_n[i]);
        CHECK(memcmp(cipher, ct[i], pay_n[i]) == 0);
        CHECK(memcmp(tag, ct[i] + pay_n[i], 16) == 0);
    }
}

/* the usual exchange with no payload, random-looking ephemerals */
static void pair(NetSealLink *la, NetSealLink *lb, const uint8_t key[10])
{
    uint8_t psk[32], ea[32], eb[32], m[NET_SEAL_HELLO_MIN];
    net_seal_psk(psk, key);
    for (int i = 0; i < 32; i++) ea[i] = (uint8_t)(i * 7 + 1), eb[i] = (uint8_t)(i * 5 + 3);
    NetSealHs a, b;
    net_seal_hs_start(&a, psk, (const uint8_t *)"sd", 2, ea);
    net_seal_hs_start(&b, psk, (const uint8_t *)"sd", 2, eb);
    size_t n = net_seal_hs_write1(&a, NULL, 0, m);
    CHECK_EQ_INT((int)n, NET_SEAL_HELLO_MIN);
    size_t pn = 0;
    CHECK_EQ_INT(net_seal_hs_read1(&b, m, n, NULL, &pn), 1);
    n = net_seal_hs_write2(&b, NULL, 0, m);
    CHECK_EQ_INT((int)n, NET_SEAL_HELLO_MIN);
    CHECK_EQ_INT(net_seal_hs_read2(&a, m, n, NULL, &pn), 1);
    net_seal_hs_split(&a, 1, la);
    net_seal_hs_split(&b, 0, lb);
}

static const uint8_t KEY[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };

static void test_round_trip_both_ways(void)
{
    NetSealLink a, b;
    pair(&a, &b, KEY);
    const uint8_t head[4] = { 0xd5, 1, 2, 0 };
    uint8_t d[64 + NET_SEAL_OVERHEAD], back[64];
    for (int round = 0; round < 3; round++) {
        size_t n = net_seal_lock(&a, head, (const uint8_t *)"from the guest", 14, d);
        CHECK_EQ_INT((int)n, 14 + NET_SEAL_OVERHEAD);
        CHECK_EQ_INT(net_seal_unlock(&b, d, n, back), 1);
        CHECK(memcmp(back, "from the guest", 14) == 0);
        n = net_seal_lock(&b, head, (const uint8_t *)"from the host", 13, d);
        CHECK_EQ_INT(net_seal_unlock(&a, d, n, back), 1);
        CHECK(memcmp(back, "from the host", 13) == 0);
    }
    CHECK_EQ_INT((int)net_seal_lock(&a, head, NULL, 0, d), NET_SEAL_OVERHEAD);   /* an empty datagram is a datagram */
    CHECK_EQ_INT(net_seal_unlock(&b, d, NET_SEAL_OVERHEAD, back), 1);
}

/* a datagram sent back to its own sender is not taken (the two directions have their own keys) */
static void test_a_reflection_is_refused(void)
{
    NetSealLink a, b;
    pair(&a, &b, KEY);
    const uint8_t head[4] = { 0xd5, 1, 2, 0 };
    uint8_t d[40 + NET_SEAL_OVERHEAD], back[40];
    const size_t n = net_seal_lock(&a, head, (const uint8_t *)"hello", 5, d);
    CHECK_EQ_INT(net_seal_unlock(&a, d, n, back), 0);
}

static void test_every_flipped_byte_and_every_truncation_is_refused(void)
{
    NetSealLink a, b;
    pair(&a, &b, KEY);
    const uint8_t head[4] = { 0xd5, 1, 2, 0 };
    uint8_t d[40 + NET_SEAL_OVERHEAD], bad[40 + NET_SEAL_OVERHEAD], back[40];
    const size_t n = net_seal_lock(&a, head, (const uint8_t *)"one datagram", 12, d);
    for (size_t i = 0; i < n; i++)
        for (int bit = 0; bit < 8; bit += 7) {   /* the low and the high bit of each byte */
            memcpy(bad, d, n);
            bad[i] ^= (uint8_t)(1 << bit);
            CHECK_EQ_INT(net_seal_unlock(&b, bad, n, back), 0);
        }
    for (size_t len = 0; len < n; len++) CHECK_EQ_INT(net_seal_unlock(&b, d, len, back), 0);
    CHECK_EQ_INT(net_seal_unlock(&b, d, n, back), 1);   /* the refused ones changed nothing: the real one still opens */
}

static void test_replay_and_reorder(void)
{
    NetSealLink a, b;
    pair(&a, &b, KEY);
    const uint8_t head[4] = { 0xd5, 1, 2, 0 };
    uint8_t d[100][8 + NET_SEAL_OVERHEAD], back[8];
    size_t n[100];
    for (int i = 0; i < 100; i++) n[i] = net_seal_lock(&a, head, (const uint8_t *)"datagram", 8, d[i]);
    CHECK_EQ_INT(net_seal_unlock(&b, d[5], n[5], back), 1);
    CHECK_EQ_INT(net_seal_unlock(&b, d[5], n[5], back), 0);   /* a replay */
    CHECK_EQ_INT(net_seal_unlock(&b, d[3], n[3], back), 1);   /* late, inside the window, new */
    CHECK_EQ_INT(net_seal_unlock(&b, d[3], n[3], back), 0);
    CHECK_EQ_INT(net_seal_unlock(&b, d[90], n[90], back), 1);
    CHECK_EQ_INT(net_seal_unlock(&b, d[5], n[5], back), 0);   /* 85 behind the top: outside the window, refused whether seen or not */
    CHECK_EQ_INT(net_seal_unlock(&b, d[10], n[10], back), 0);
    CHECK_EQ_INT(net_seal_unlock(&b, d[27], n[27], back), 1);   /* 63 behind the top: the oldest slot of the window */
    CHECK_EQ_INT(net_seal_unlock(&b, d[26], n[26], back), 0);   /* 64 behind: out */
    CHECK_EQ_INT(net_seal_unlock(&b, d[99], n[99], back), 1);
}

static void test_the_counter_running_out_closes_the_link(void)
{
    NetSealLink a, b;
    pair(&a, &b, KEY);
    const uint8_t head[4] = { 0xd5, 1, 2, 0 };
    uint8_t d[8 + NET_SEAL_OVERHEAD];
    a.send_n = UINT64_MAX;
    CHECK_EQ_INT((int)net_seal_lock(&a, head, (const uint8_t *)"datagram", 8, d), 0);
}

static void test_a_wrong_key_gives_nothing(void)
{
    uint8_t psk[32], other[32], ea[32] = { 9 }, eb[32] = { 8 }, m[NET_SEAL_HELLO_MIN], p[4];
    net_seal_psk(psk, KEY);
    const uint8_t key2[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 11 };
    net_seal_psk(other, key2);
    CHECK(memcmp(psk, other, 32) != 0);
    NetSealHs a, b;
    net_seal_hs_start(&a, psk, NULL, 0, ea);
    net_seal_hs_start(&b, other, NULL, 0, eb);
    const size_t n = net_seal_hs_write1(&a, NULL, 0, m);
    size_t pn = 0;
    CHECK_EQ_INT(net_seal_hs_read1(&b, m, n, p, &pn), 0);
    CHECK(memcmp(b.e, (uint8_t[32]){ 0 }, 32) == 0);   /* nothing kept, not even its own secret */
    CHECK(memcmp(b.ck, (uint8_t[64]){ 0 }, 64) == 0);
}

/* every flipped byte of a first message, every truncation: refused, and the second message is never made */
static void test_a_damaged_first_message_is_refused(void)
{
    uint8_t psk[32], ea[32] = { 9 }, eb[32] = { 8 }, m[NET_SEAL_HELLO_MIN + 4], bad[sizeof m], p[8];
    net_seal_psk(psk, KEY);
    NetSealHs a;
    net_seal_hs_start(&a, psk, NULL, 0, ea);
    const size_t n = net_seal_hs_write1(&a, (const uint8_t *)"ABCD", 4, m);
    for (size_t i = 0; i < n; i++) {
        memcpy(bad, m, n);
        bad[i] ^= 0x01;
        NetSealHs b;
        net_seal_hs_start(&b, psk, NULL, 0, eb);
        size_t pn = 0;
        CHECK_EQ_INT(net_seal_hs_read1(&b, bad, n, p, &pn), 0);
    }
    for (size_t len = 0; len < n; len++) {
        NetSealHs b;
        net_seal_hs_start(&b, psk, NULL, 0, eb);
        size_t pn = 0;
        CHECK_EQ_INT(net_seal_hs_read1(&b, m, len, p, &pn), 0);
    }
}

/* a point of small order as the first message's key gives a zero shared secret: the key is proven, the exchange is refused */
static void test_a_zero_shared_secret_is_refused(void)
{
    uint8_t psk[32], ea[32] = { 9 }, eb[32] = { 8 }, zero_point[32] = { 0 }, m[NET_SEAL_HELLO_MIN], out[NET_SEAL_HELLO_MIN];
    net_seal_psk(psk, KEY);
    NetSealHs a, b;
    net_seal_hs_start(&a, psk, NULL, 0, ea);
    net_seal_hs_write1_public(&a, zero_point, NULL, 0, m);
    net_seal_hs_start(&b, psk, NULL, 0, eb);
    size_t pn = 0;
    CHECK_EQ_INT(net_seal_hs_read1(&b, m, sizeof m, NULL, &pn), 1);
    CHECK_EQ_INT((int)net_seal_hs_write2(&b, NULL, 0, out), 0);
    CHECK(memcmp(b.ck, (uint8_t[64]){ 0 }, 64) == 0);
}

/* the host's first read does no X25519: with a wrong tag nothing about the message's key was computed (the state holds no shared secret) */
static void test_a_first_message_costs_no_exchange(void)
{
    uint8_t psk[32], eb[32] = { 8 }, m[NET_SEAL_HELLO_MIN];
    net_seal_psk(psk, KEY);
    memset(m, 0x55, sizeof m);
    NetSealHs b;
    const int before = net_seal_dh_count();
    net_seal_hs_start(&b, psk, NULL, 0, eb);
    size_t pn = 0;
    CHECK_EQ_INT(net_seal_hs_read1(&b, m, sizeof m, NULL, &pn), 0);
    CHECK_EQ_INT(net_seal_dh_count(), before);
}

int main(void)
{
    test_aead_published_tag();
    test_noise_published_vector();
    test_round_trip_both_ways();
    test_a_reflection_is_refused();
    test_every_flipped_byte_and_every_truncation_is_refused();
    test_replay_and_reorder();
    test_the_counter_running_out_closes_the_link();
    test_a_wrong_key_gives_nothing();
    test_a_damaged_first_message_is_refused();
    test_a_zero_shared_secret_is_refused();
    test_a_first_message_costs_no_exchange();
    return TEST_REPORT();
}

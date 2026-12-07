/* port: see net_seal.h. Noise_NNpsk0_25519_ChaChaPoly_BLAKE2b written out from the Noise specification (revision 34) over Monocypher's primitives. */
#include "game/net/net_seal.h"

#include "third_party/monocypher/monocypher.h"

#include <string.h>

enum { HASH_BLOCK = 128 };

static const char PROTOCOL[] = "Noise_NNpsk0_25519_ChaChaPoly_BLAKE2b";
static const char PSK_LABEL[] = "spirited-drive net invite key v1";

static int dh_count;

int net_seal_dh_count(void) { return dh_count; }

/* ---- ChaCha20-Poly1305, RFC 8439 ---- */

static void poly_pad(crypto_poly1305_ctx *p, size_t n)
{
    static const uint8_t zeros[16];
    if (n % 16 != 0) crypto_poly1305_update(p, zeros, 16 - n % 16);
}

static void poly_u64(crypto_poly1305_ctx *p, uint64_t v)
{
    uint8_t b[8];
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)(v >> (8 * i));
    crypto_poly1305_update(p, b, 8);
}

/* the tag over aad | pad | cipher | pad | lengths, under the first 32 bytes of the key stream's block 0 */
static void aead_tag(uint8_t tag[NET_SEAL_TAG], const uint8_t key[NET_SEAL_KEY], const uint8_t nonce[12], const uint8_t *aad, size_t aad_n,
                     const uint8_t *cipher, size_t n)
{
    uint8_t poly_key[32];
    crypto_chacha20_ietf(poly_key, NULL, sizeof poly_key, key, nonce, 0);
    crypto_poly1305_ctx p;
    crypto_poly1305_init(&p, poly_key);
    if (aad_n != 0) crypto_poly1305_update(&p, aad, aad_n);
    poly_pad(&p, aad_n);
    if (n != 0) crypto_poly1305_update(&p, cipher, n);
    poly_pad(&p, n);
    poly_u64(&p, aad_n);
    poly_u64(&p, n);
    crypto_poly1305_final(&p, tag);
    crypto_wipe(poly_key, sizeof poly_key);
    crypto_wipe(&p, sizeof p);
}

void net_seal_aead_lock(uint8_t *out, uint8_t tag[NET_SEAL_TAG], const uint8_t key[NET_SEAL_KEY], const uint8_t nonce[12], const uint8_t *aad, size_t aad_n,
                        const uint8_t *text, size_t n)
{
    if (n != 0) crypto_chacha20_ietf(out, text, n, key, nonce, 1);
    aead_tag(tag, key, nonce, aad, aad_n, out, n);
}

int net_seal_aead_unlock(uint8_t *out, const uint8_t key[NET_SEAL_KEY], const uint8_t nonce[12], const uint8_t *aad, size_t aad_n, const uint8_t *cipher,
                         size_t n, const uint8_t tag[NET_SEAL_TAG])
{
    uint8_t want[NET_SEAL_TAG];
    aead_tag(want, key, nonce, aad, aad_n, cipher, n);
    const int fits = crypto_verify16(want, tag) == 0;
    crypto_wipe(want, sizeof want);
    if (!fits) return 0;
    if (n != 0) crypto_chacha20_ietf(out, cipher, n, key, nonce, 1);
    return 1;
}

/* Noise's nonce: 32 zero bits, then the counter little-endian */
static void nonce_of(uint64_t n, uint8_t nonce[12])
{
    memset(nonce, 0, 4);
    for (int i = 0; i < 8; i++) nonce[4 + i] = (uint8_t)(n >> (8 * i));
}

/* ---- BLAKE2b, HMAC and HKDF (Noise's, with a 64-byte hash and a 128-byte block) ---- */

static void hash2(uint8_t out[NET_SEAL_HASH], const uint8_t *a, size_t an, const uint8_t *b, size_t bn)
{
    crypto_blake2b_ctx c;
    crypto_blake2b_init(&c, NET_SEAL_HASH);
    if (an != 0) crypto_blake2b_update(&c, a, an);
    if (bn != 0) crypto_blake2b_update(&c, b, bn);
    crypto_blake2b_final(&c, out);
}

/* key: at most one block (a chaining key or a HMAC output: 64 bytes) */
static void hmac(uint8_t out[NET_SEAL_HASH], const uint8_t *key, size_t key_n, const uint8_t *a, size_t an, const uint8_t *b, size_t bn)
{
    uint8_t pad[HASH_BLOCK], inner[NET_SEAL_HASH];
    crypto_blake2b_ctx c;
    memset(pad, 0x36, sizeof pad);
    for (size_t i = 0; i < key_n; i++) pad[i] ^= key[i];
    crypto_blake2b_init(&c, NET_SEAL_HASH);
    crypto_blake2b_update(&c, pad, sizeof pad);
    if (an != 0) crypto_blake2b_update(&c, a, an);
    if (bn != 0) crypto_blake2b_update(&c, b, bn);
    crypto_blake2b_final(&c, inner);
    memset(pad, 0x5c, sizeof pad);
    for (size_t i = 0; i < key_n; i++) pad[i] ^= key[i];
    crypto_blake2b_init(&c, NET_SEAL_HASH);
    crypto_blake2b_update(&c, pad, sizeof pad);
    crypto_blake2b_update(&c, inner, sizeof inner);
    crypto_blake2b_final(&c, out);
    crypto_wipe(pad, sizeof pad);
    crypto_wipe(inner, sizeof inner);
}

/* HKDF(ck, ikm) into 2 or 3 outputs of 64 bytes */
static void hkdf(uint8_t o1[NET_SEAL_HASH], uint8_t o2[NET_SEAL_HASH], uint8_t o3[NET_SEAL_HASH], const uint8_t ck[NET_SEAL_HASH], const uint8_t *ikm, size_t ikm_n)
{
    uint8_t temp[NET_SEAL_HASH];
    hmac(temp, ck, NET_SEAL_HASH, ikm, ikm_n, NULL, 0);
    static const uint8_t ONE = 1, TWO = 2, THREE = 3;
    hmac(o1, temp, sizeof temp, &ONE, 1, NULL, 0);
    hmac(o2, temp, sizeof temp, o1, NET_SEAL_HASH, &TWO, 1);
    if (o3 != NULL) hmac(o3, temp, sizeof temp, o2, NET_SEAL_HASH, &THREE, 1);
    crypto_wipe(temp, sizeof temp);
}

void net_seal_psk(uint8_t psk[NET_SEAL_KEY], const uint8_t invite[10])
{
    crypto_blake2b_ctx c;
    crypto_blake2b_init(&c, NET_SEAL_KEY);
    crypto_blake2b_update(&c, (const uint8_t *)PSK_LABEL, sizeof PSK_LABEL);   /* with its zero byte: the label ends there */
    crypto_blake2b_update(&c, invite, 10);
    crypto_blake2b_final(&c, psk);
}

/* ---- the symmetric state ---- */

static void mix_hash(NetSealHs *hs, const uint8_t *data, size_t n) { hash2(hs->h, hs->h, NET_SEAL_HASH, data, n); }

static void mix_key(NetSealHs *hs, const uint8_t *ikm, size_t n)
{
    uint8_t ck[NET_SEAL_HASH], k[NET_SEAL_HASH];
    hkdf(ck, k, NULL, hs->ck, ikm, n);
    memcpy(hs->ck, ck, NET_SEAL_HASH);
    memcpy(hs->k, k, NET_SEAL_KEY);
    hs->n = 0;
    hs->keyed = 1;
    crypto_wipe(ck, sizeof ck);
    crypto_wipe(k, sizeof k);
}

static void mix_key_and_hash(NetSealHs *hs, const uint8_t *ikm, size_t n)
{
    uint8_t ck[NET_SEAL_HASH], th[NET_SEAL_HASH], k[NET_SEAL_HASH];
    hkdf(ck, th, k, hs->ck, ikm, n);
    memcpy(hs->ck, ck, NET_SEAL_HASH);
    mix_hash(hs, th, NET_SEAL_HASH);
    memcpy(hs->k, k, NET_SEAL_KEY);
    hs->n = 0;
    hs->keyed = 1;
    crypto_wipe(ck, sizeof ck);
    crypto_wipe(th, sizeof th);
    crypto_wipe(k, sizeof k);
}

/* out: n bytes, and the tag after them when there is a key */
static size_t encrypt_and_hash(NetSealHs *hs, const uint8_t *text, size_t n, uint8_t *out)
{
    if (!hs->keyed) {
        if (n != 0) memcpy(out, text, n);
        mix_hash(hs, out, n);
        return n;
    }
    uint8_t nonce[12];
    nonce_of(hs->n++, nonce);
    net_seal_aead_lock(out, out + n, hs->k, nonce, hs->h, NET_SEAL_HASH, text, n);
    mix_hash(hs, out, n + NET_SEAL_TAG);
    return n + NET_SEAL_TAG;
}

/* 1 and the plain text when the tag fits (len includes it) */
static int decrypt_and_hash(NetSealHs *hs, const uint8_t *in, size_t len, uint8_t *text)
{
    if (!hs->keyed) {
        if (len != 0 && text != NULL) memcpy(text, in, len);
        mix_hash(hs, in, len);
        return 1;
    }
    if (len < NET_SEAL_TAG) return 0;
    const size_t n = len - NET_SEAL_TAG;
    uint8_t nonce[12], scratch[1];
    nonce_of(hs->n, nonce);
    if (!net_seal_aead_unlock(text != NULL ? text : scratch, hs->k, nonce, hs->h, NET_SEAL_HASH, in, text != NULL ? n : 0, in + n)) return 0;
    hs->n++;
    mix_hash(hs, in, len);
    return 1;
}

static void wipe(NetSealHs *hs) { crypto_wipe(hs, sizeof *hs); }

void net_seal_hs_start(NetSealHs *hs, const uint8_t psk[NET_SEAL_KEY], const uint8_t *prologue, size_t prologue_n, const uint8_t eph[NET_SEAL_KEY])
{
    memset(hs, 0, sizeof *hs);
    memcpy(hs->h, PROTOCOL, sizeof PROTOCOL - 1);   /* shorter than the hash: zero padded */
    memcpy(hs->ck, hs->h, NET_SEAL_HASH);
    memcpy(hs->e, eph, NET_SEAL_KEY);
    mix_hash(hs, prologue, prologue_n);
    mix_key_and_hash(hs, psk, NET_SEAL_KEY);   /* the psk token that opens the first message, on both sides */
}

/* a shared secret that is all zero comes of a point of small order: refused */
static int shared(uint8_t out[NET_SEAL_KEY], const uint8_t secret[NET_SEAL_KEY], const uint8_t pub[NET_SEAL_KEY])
{
    static const uint8_t ZERO[NET_SEAL_KEY];
    dh_count++;
    crypto_x25519(out, secret, pub);
    return crypto_verify32(out, ZERO) != 0;
}

size_t net_seal_hs_write1_public(NetSealHs *hs, const uint8_t pub[NET_SEAL_KEY], const uint8_t *payload, size_t n, uint8_t *out)
{
    memcpy(out, pub, NET_SEAL_KEY);
    mix_hash(hs, pub, NET_SEAL_KEY);
    mix_key(hs, pub, NET_SEAL_KEY);   /* psk mode: an ephemeral key also keys */
    return NET_SEAL_KEY + encrypt_and_hash(hs, payload, n, out + NET_SEAL_KEY);
}

size_t net_seal_hs_write1(NetSealHs *hs, const uint8_t *payload, size_t n, uint8_t *out)
{
    uint8_t pub[NET_SEAL_KEY];
    dh_count++;
    crypto_x25519_public_key(pub, hs->e);
    return net_seal_hs_write1_public(hs, pub, payload, n, out);
}

int net_seal_hs_read1(NetSealHs *hs, const uint8_t *msg, size_t len, uint8_t *payload, size_t *n_out)
{
    if (len < NET_SEAL_HELLO_MIN) return wipe(hs), 0;
    memcpy(hs->re, msg, NET_SEAL_KEY);
    mix_hash(hs, msg, NET_SEAL_KEY);
    mix_key(hs, msg, NET_SEAL_KEY);
    if (!decrypt_and_hash(hs, msg + NET_SEAL_KEY, len - NET_SEAL_KEY, payload)) return wipe(hs), 0;
    *n_out = len - NET_SEAL_HELLO_MIN;
    return 1;
}

size_t net_seal_hs_write2(NetSealHs *hs, const uint8_t *payload, size_t n, uint8_t *out)
{
    uint8_t pub[NET_SEAL_KEY], dh[NET_SEAL_KEY];
    dh_count++;
    crypto_x25519_public_key(pub, hs->e);
    memcpy(out, pub, NET_SEAL_KEY);
    mix_hash(hs, pub, NET_SEAL_KEY);
    mix_key(hs, pub, NET_SEAL_KEY);
    const int fine = shared(dh, hs->e, hs->re);
    if (!fine) return crypto_wipe(dh, sizeof dh), wipe(hs), 0;
    mix_key(hs, dh, sizeof dh);
    crypto_wipe(dh, sizeof dh);
    return NET_SEAL_KEY + encrypt_and_hash(hs, payload, n, out + NET_SEAL_KEY);
}

int net_seal_hs_read2(NetSealHs *hs, const uint8_t *msg, size_t len, uint8_t *payload, size_t *n_out)
{
    uint8_t dh[NET_SEAL_KEY];
    if (len < NET_SEAL_HELLO_MIN) return wipe(hs), 0;
    memcpy(hs->re, msg, NET_SEAL_KEY);
    mix_hash(hs, msg, NET_SEAL_KEY);
    mix_key(hs, msg, NET_SEAL_KEY);
    const int fine = shared(dh, hs->e, hs->re);
    if (!fine) return crypto_wipe(dh, sizeof dh), wipe(hs), 0;
    mix_key(hs, dh, sizeof dh);
    crypto_wipe(dh, sizeof dh);
    if (!decrypt_and_hash(hs, msg + NET_SEAL_KEY, len - NET_SEAL_KEY, payload)) return wipe(hs), 0;
    *n_out = len - NET_SEAL_HELLO_MIN;
    return 1;
}

void net_seal_hs_split(NetSealHs *hs, int initiator, NetSealLink *link)
{
    uint8_t k1[NET_SEAL_HASH], k2[NET_SEAL_HASH];
    hkdf(k1, k2, NULL, hs->ck, NULL, 0);
    memset(link, 0, sizeof *link);
    memcpy(link->send_key, initiator ? k1 : k2, NET_SEAL_KEY);
    memcpy(link->recv_key, initiator ? k2 : k1, NET_SEAL_KEY);
    crypto_wipe(k1, sizeof k1);
    crypto_wipe(k2, sizeof k2);
    wipe(hs);
}

/* ---- the link's datagrams ---- */

size_t net_seal_lock(NetSealLink *link, const uint8_t head[NET_SEAL_HEAD], const uint8_t *text, size_t n, uint8_t *out)
{
    if (link->send_n == UINT64_MAX) return 0;   /* the last counter is never used: the link is to be closed first */
    const uint64_t counter = link->send_n++;
    uint8_t nonce[12];
    nonce_of(counter, nonce);
    memcpy(out, head, NET_SEAL_HEAD);
    for (int i = 0; i < 8; i++) out[NET_SEAL_HEAD + i] = (uint8_t)(counter >> (8 * i));
    uint8_t *const cipher = out + NET_SEAL_HEAD + NET_SEAL_COUNTER;
    net_seal_aead_lock(cipher, cipher + n, link->send_key, nonce, head, NET_SEAL_HEAD, text, n);
    return n + NET_SEAL_OVERHEAD;
}

/* the window holds the 64 counters up to the highest taken */
static int fresh(const NetSealLink *link, uint64_t counter)
{
    if (!link->recv_any || counter > link->recv_top) return 1;
    const uint64_t behind = link->recv_top - counter;
    return behind < NET_SEAL_WINDOW && ((link->recv_mask >> behind) & 1) == 0;
}

static void take(NetSealLink *link, uint64_t counter)
{
    if (!link->recv_any) {
        link->recv_any = 1;
        link->recv_top = counter;
        link->recv_mask = 1;
    } else if (counter > link->recv_top) {
        const uint64_t ahead = counter - link->recv_top;
        link->recv_mask = ahead >= NET_SEAL_WINDOW ? 1 : (link->recv_mask << ahead) | 1;
        link->recv_top = counter;
    } else {
        link->recv_mask |= (uint64_t)1 << (link->recv_top - counter);
    }
}

int net_seal_unlock(NetSealLink *link, const uint8_t *datagram, size_t len, uint8_t *text)
{
    if (len < NET_SEAL_OVERHEAD) return 0;
    uint64_t counter = 0;
    for (int i = 0; i < 8; i++) counter |= (uint64_t)datagram[NET_SEAL_HEAD + i] << (8 * i);
    if (counter == UINT64_MAX || !fresh(link, counter)) return 0;
    const size_t n = len - NET_SEAL_OVERHEAD;
    const uint8_t *const cipher = datagram + NET_SEAL_HEAD + NET_SEAL_COUNTER;
    uint8_t nonce[12];
    nonce_of(counter, nonce);
    if (!net_seal_aead_unlock(text, link->recv_key, nonce, datagram, NET_SEAL_HEAD, cipher, n, cipher + n)) return 0;
    take(link, counter);
    return 1;
}

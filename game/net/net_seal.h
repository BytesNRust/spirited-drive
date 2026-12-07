/* port: the encrypted games' cipher layer (no sockets). The published Noise pattern NNpsk0 (X25519, ChaChaPoly, BLAKE2b) with the invite key as the
 * pre-shared key opens a link in two messages; its two keys then seal every datagram of the link (ChaCha20-Poly1305 of RFC 8439, a counter for the nonce)
 * and a window of 64 counters refuses a replay. The host does no X25519 and keeps nothing until a first message has proven the key. */
#ifndef TNFS_NET_SEAL_H
#define TNFS_NET_SEAL_H

#include <stddef.h>
#include <stdint.h>

enum {
    NET_SEAL_KEY = 32,
    NET_SEAL_TAG = 16,
    NET_SEAL_HASH = 64,
    NET_SEAL_HELLO_MIN = NET_SEAL_KEY + NET_SEAL_TAG   /* a first or second message with no payload: the ephemeral key and the tag */
};

/* ChaCha20-Poly1305 (RFC 8439), a 96-bit nonce: out gets n bytes of cipher text and tag the 16 of the tag. */
void net_seal_aead_lock(uint8_t *out, uint8_t tag[NET_SEAL_TAG], const uint8_t key[NET_SEAL_KEY], const uint8_t nonce[12], const uint8_t *aad, size_t aad_n,
                        const uint8_t *text, size_t n);
/* 1 and the n bytes of plain text when the tag fits (nothing is written otherwise) */
int net_seal_aead_unlock(uint8_t *out, const uint8_t key[NET_SEAL_KEY], const uint8_t nonce[12], const uint8_t *aad, size_t aad_n, const uint8_t *cipher,
                         size_t n, const uint8_t tag[NET_SEAL_TAG]);

/* The pre-shared key of an invite key (its 10 bytes): BLAKE2b-256 under a fixed label */
void net_seal_psk(uint8_t psk[NET_SEAL_KEY], const uint8_t invite[10]);

/* One side of a handshake in progress (the fields are public for the published vectors' sake). */
typedef struct {
    uint8_t ck[NET_SEAL_HASH], h[NET_SEAL_HASH], k[NET_SEAL_KEY], e[NET_SEAL_KEY], re[NET_SEAL_KEY];
    uint64_t n;
    int keyed;
} NetSealHs;

/* The keys of a link: what this side sends under and what it takes. */
typedef struct {
    uint8_t send_key[NET_SEAL_KEY], recv_key[NET_SEAL_KEY];
    uint64_t send_n;               /* the next counter to send under */
    uint64_t recv_top, recv_mask;  /* the highest counter taken and, bit i, whether top - i was */
    int recv_any;
} NetSealLink;

/* eph: this side's ephemeral secret (random; fixed ones only in tests). */
void net_seal_hs_start(NetSealHs *hs, const uint8_t psk[NET_SEAL_KEY], const uint8_t *prologue, size_t prologue_n, const uint8_t eph[NET_SEAL_KEY]);

/* Initiator, first message: out has room for 32 + n + 16 bytes; returns that size. */
size_t net_seal_hs_write1(NetSealHs *hs, const uint8_t *payload, size_t n, uint8_t *out);
/* The same with the public key given (the tests make a first message with a point of small order in it) */
size_t net_seal_hs_write1_public(NetSealHs *hs, const uint8_t pub[NET_SEAL_KEY], const uint8_t *payload, size_t n, uint8_t *out);
/* How many X25519 exchanges this process has made (the tests' proof that a first message costs none) */
int net_seal_dh_count(void);
/* Responder: the first message. 1 and the payload (n_out bytes) when the key is proven; 0 and the state wiped otherwise. No X25519 is done here. */
int net_seal_hs_read1(NetSealHs *hs, const uint8_t *msg, size_t len, uint8_t *payload, size_t *n_out);
/* Responder, second message: returns its size, 0 when the exchange is a weak point's (a zero shared secret): the state is wiped. */
size_t net_seal_hs_write2(NetSealHs *hs, const uint8_t *payload, size_t n, uint8_t *out);
/* Initiator: the second message, as read1 */
int net_seal_hs_read2(NetSealHs *hs, const uint8_t *msg, size_t len, uint8_t *payload, size_t *n_out);
/* The two keys; the handshake is wiped. */
void net_seal_hs_split(NetSealHs *hs, int initiator, NetSealLink *link);

enum { NET_SEAL_HEAD = 4, NET_SEAL_COUNTER = 8, NET_SEAL_OVERHEAD = NET_SEAL_HEAD + NET_SEAL_COUNTER + NET_SEAL_TAG };
enum { NET_SEAL_WINDOW = 64 };

/* A datagram of the link: head (4 bytes, covered by the tag) | counter | cipher text | tag. out has room for n + NET_SEAL_OVERHEAD; returns the size, or 0
 * when the counter has run out (the link is to be closed). */
size_t net_seal_lock(NetSealLink *link, const uint8_t head[NET_SEAL_HEAD], const uint8_t *text, size_t n, uint8_t *out);
/* 1 and the plain text (len - NET_SEAL_OVERHEAD bytes) when the tag fits and the counter is new; nothing is changed otherwise. */
int net_seal_unlock(NetSealLink *link, const uint8_t *datagram, size_t len, uint8_t *text);

#endif

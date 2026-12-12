/* The signature of the catalogue's index (docs/modding/catalogue.md), index.sig: "SDS1", an 8-byte key id (the first 8 bytes of the
 * SHA-256 of the raw public key) and a 64-byte Ed25519 signature (SHA-512, as openssl signs) over the exact bytes of index.txt. */
#ifndef TNFS_CATALOGUE_SIG_H
#define TNFS_CATALOGUE_SIG_H

#include <stddef.h>
#include <stdint.h>

enum {
    CATALOGUE_KEY_SIZE = 32,
    CATALOGUE_KEY_ID_SIZE = 8,
    CATALOGUE_SIG_SIZE = 4 + CATALOGUE_KEY_ID_SIZE + 64,
    CATALOGUE_KEYS = 2                      /* the active key and a spare kept offline */
};

/* The public keys compiled in. An all-zero key is a place not yet filled: it verifies nothing. */
extern const uint8_t catalogue_public_keys[CATALOGUE_KEYS][CATALOGUE_KEY_SIZE];

/* 1 when `sig` is a good signature of `data` by one of `keys` (the one its key id names). */
int catalogue_verify(const uint8_t *data, size_t size, const uint8_t *sig, size_t sig_size, const uint8_t keys[][CATALOGUE_KEY_SIZE], int key_count);

#endif

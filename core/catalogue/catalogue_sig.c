/* See catalogue_sig.h. */
#include "catalogue/catalogue_sig.h"
#include "formats/sha256.h"
#include "monocypher-ed25519.h"

#include <string.h>

/* port: our active key and the spare kept offline */
const uint8_t catalogue_public_keys[CATALOGUE_KEYS][CATALOGUE_KEY_SIZE] = {
    { 0xd0, 0xab, 0xa5, 0x77, 0xe4, 0xca, 0xdb, 0x3a, 0x98, 0x77, 0x03, 0xa2, 0x1d, 0xd0, 0xf1, 0x70,
      0xff, 0x95, 0xec, 0xa4, 0x97, 0xba, 0x6c, 0x58, 0xe6, 0xed, 0xf1, 0x8d, 0x0b, 0x21, 0x3b, 0xf8 },
    { 0x40, 0x10, 0x38, 0x06, 0xb5, 0x93, 0xc7, 0x02, 0xbd, 0x5f, 0xc9, 0x2b, 0xad, 0xdc, 0x6a, 0x68,
      0x9c, 0xd7, 0x1b, 0x24, 0xc6, 0x4c, 0x06, 0x2a, 0x2a, 0x55, 0x74, 0x60, 0x6d, 0xbe, 0x3e, 0x34 },
};

static int blank(const uint8_t key[CATALOGUE_KEY_SIZE])
{
    for (int i = 0; i < CATALOGUE_KEY_SIZE; i++)
        if (key[i] != 0) return 0;
    return 1;
}

int catalogue_verify(const uint8_t *data, size_t size, const uint8_t *sig, size_t sig_size, const uint8_t keys[][CATALOGUE_KEY_SIZE], int key_count)
{
    if (sig_size != CATALOGUE_SIG_SIZE || memcmp(sig, "SDS1", 4) != 0) return 0;
    for (int k = 0; k < key_count; k++) {
        if (blank(keys[k])) continue;
        Sha256 s;
        uint8_t id[32];
        sha256_init(&s);
        sha256_update(&s, keys[k], CATALOGUE_KEY_SIZE);
        sha256_digest(&s, id);
        if (memcmp(sig + 4, id, CATALOGUE_KEY_ID_SIZE) != 0) continue;
        return crypto_ed25519_check(sig + 4 + CATALOGUE_KEY_ID_SIZE, keys[k], data, size) == 0;
    }
    return 0;
}

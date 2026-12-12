/* See catalogue_sig.h. */
#include "catalogue/catalogue_sig.h"
#include "formats/sha256.h"
#include "monocypher-ed25519.h"

#include <string.h>

/* port: the owner's active key and the spare, to be filled once the pair is made: until then no index is accepted */
const uint8_t catalogue_public_keys[CATALOGUE_KEYS][CATALOGUE_KEY_SIZE] = { { 0 }, { 0 } };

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

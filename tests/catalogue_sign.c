/* Signs a catalogue index for the Manager's tests with a throwaway key made from a fixed seed, and prints the public key (hex): what
 * TNFS_CATALOGUE_KEY gives a test build.
 *   catalogue_sign INDEX SIG */
#include "catalogue/catalogue_sig.h"
#include "formats/sha256.h"
#include "monocypher-ed25519.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    static uint8_t text[1 << 20];
    if (argc != 3) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (f == NULL) return 1;
    const size_t size = fread(text, 1, sizeof text, f);
    fclose(f);
    uint8_t seed[32], secret[64], pub[32], id[32], sig[CATALOGUE_SIG_SIZE];
    memset(seed, 7, sizeof seed);
    crypto_ed25519_key_pair(secret, pub, seed);
    Sha256 h;
    sha256_init(&h);
    sha256_update(&h, pub, sizeof pub);
    sha256_digest(&h, id);
    memcpy(sig, "SDS1", 4);
    memcpy(sig + 4, id, CATALOGUE_KEY_ID_SIZE);
    crypto_ed25519_sign(sig + 4 + CATALOGUE_KEY_ID_SIZE, secret, text, size);
    f = fopen(argv[2], "wb");
    if (f == NULL) return 1;
    const int ok = fwrite(sig, 1, sizeof sig, f) == sizeof sig;
    if (fclose(f) != 0 || !ok) return 1;
    for (int i = 0; i < 32; i++) printf("%02x", pub[i]);
    printf("\n");
    return 0;
}

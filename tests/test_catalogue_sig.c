/* core/catalogue/catalogue_sig.h against a signature openssl made (the CI that publishes signs the same way). The files of tests/catalogue
 * are remade, with a new throwaway key each time, by:
 *   openssl genpkey -algorithm ed25519 -out test.key
 *   openssl pkey -in test.key -pubout -outform DER | tail -c 32 > test_key.pub
 *   openssl pkeyutl -sign -rawin -inkey test.key -in index.txt -out raw.sig
 *   { printf SDS1; openssl dgst -sha256 -binary test_key.pub | head -c 8; cat raw.sig; } > index.sig
 * The private key is not kept. */
#include "catalogue/catalogue_index.h"
#include "catalogue/catalogue_sig.h"
#include "formats/sha256.h"
#include "test.h"

#include <stdlib.h>

static uint8_t text[4096], sig[256], key[CATALOGUE_KEY_SIZE];
static size_t text_size, sig_size;

static size_t read_file(const char *dir, const char *name, uint8_t *out, size_t cap)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    CHECK(f != NULL);
    if (f == NULL) return 0;
    const size_t n = fread(out, 1, cap, f);
    fclose(f);
    return n;
}

static int verify_with(const uint8_t k[][CATALOGUE_KEY_SIZE], int count) { return catalogue_verify(text, text_size, sig, sig_size, k, count); }

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (argc != 2) return TEST_REPORT();
    text_size = read_file(argv[1], "index.txt", text, sizeof text);
    sig_size = read_file(argv[1], "index.sig", sig, sizeof sig);
    CHECK_EQ_INT(read_file(argv[1], "test_key.pub", key, sizeof key), CATALOGUE_KEY_SIZE);
    CHECK_EQ_INT(sig_size, CATALOGUE_SIG_SIZE);

    uint8_t keys[2][CATALOGUE_KEY_SIZE] = { { 0 } };
    memcpy(keys[1], key, sizeof key);   /* the second of two, the first not yet filled */
    CHECK(verify_with((const uint8_t (*)[CATALOGUE_KEY_SIZE])keys, 2));
    CHECK(!verify_with((const uint8_t (*)[CATALOGUE_KEY_SIZE])keys, 1));   /* the signing key is not among them */
    CHECK(!catalogue_verify(text, text_size, sig, sig_size, NULL, 0));

    Catalogue c;
    char why[200];
    why[0] = '\0';
    CHECK(catalogue_parse(text, text_size, "https://github.com/BytesNRust/spirited-drive-catalogue/releases/download/", &c, why, sizeof why));   /* what was signed reads */
    if (why[0] != '\0') fprintf(stderr, "%s\n", why);
    CHECK_EQ_INT(c.entries, 2);
    CHECK_EQ_INT(c.serial, 7);
    catalogue_free(&c);

    const uint8_t (*k)[CATALOGUE_KEY_SIZE] = (const uint8_t (*)[CATALOGUE_KEY_SIZE])keys;
    for (size_t i = 0; i < sig_size; i++) {   /* a change anywhere: magic, key id, signature */
        sig[i] ^= 1;
        CHECK(!verify_with(k, 2));
        sig[i] ^= 1;
    }
    for (size_t i = 0; i < text_size; i += 37) {
        text[i] ^= 1;
        CHECK(!verify_with(k, 2));
        text[i] ^= 1;
    }
    text_size--;
    CHECK(!verify_with(k, 2));
    text_size++;
    sig_size--;
    CHECK(!verify_with(k, 2));
    sig_size += 2;
    CHECK(!verify_with(k, 2));
    sig_size--;
    CHECK(verify_with(k, 2));

    /* a signature of an all-zero key verifies nothing, whatever it holds: the zero point would let a forged one through */
    uint8_t zero[1][CATALOGUE_KEY_SIZE] = { { 0 } }, forged[CATALOGUE_SIG_SIZE] = { 'S', 'D', 'S', '1' }, id[32];
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, zero[0], CATALOGUE_KEY_SIZE);
    sha256_digest(&s, id);
    memcpy(forged + 4, id, CATALOGUE_KEY_ID_SIZE);
    forged[4 + CATALOGUE_KEY_ID_SIZE] = 1;   /* R = the neutral point, S = 0 */
    for (int i = 0; i < 64; i++) {     /* such a forgery holds for about one text in four: not one may */
        text[0] = (uint8_t)i;
        CHECK(!catalogue_verify(text, text_size, forged, sizeof forged, (const uint8_t (*)[CATALOGUE_KEY_SIZE])zero, 1));
    }
    text[0] = '#';

    /* the compiled keys are our active one and the spare, as published; a signature by any other key is refused */
    static const char *const OURS[CATALOGUE_KEYS] = { "d0aba577e4cadb3a987703a21dd0f170ff95eca497ba6c58e6edf18d0b213bf8",
                                                      "40103806b593c702bd5fc92baddc6a689cd71b24c64c062a2a5574606dbe3e34" };
    for (int i = 0; i < CATALOGUE_KEYS; i++) {
        char hex[2 * CATALOGUE_KEY_SIZE + 1];
        for (int j = 0; j < CATALOGUE_KEY_SIZE; j++) snprintf(hex + 2 * j, 3, "%02x", catalogue_public_keys[i][j]);
        CHECK(strcmp(hex, OURS[i]) == 0);
    }
    CHECK(!catalogue_verify(text, text_size, sig, sig_size, catalogue_public_keys, CATALOGUE_KEYS));
    return TEST_REPORT();
}

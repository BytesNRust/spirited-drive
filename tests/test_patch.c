// The patch files of a format 2 mod (formats/patch.h): round trips, what the patch leaves out, and every way a damaged or wrong one is refused.
#include "formats/patch.h"
#include "formats/zip.h"
#include "test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { HEADER = 4 + 4 + 32 + 4 + 32 };

/* `n` bytes that no block repeats, the same on every run */
static uint8_t *noise(size_t n, uint32_t seed)
{
    uint8_t *p = malloc(n > 0 ? n : 1);
    uint32_t x = seed * 2654435761u + 1;
    for (size_t i = 0; i < n; i++) x ^= x << 13, x ^= x >> 17, x ^= x << 5, p[i] = (uint8_t)(x >> 24);
    return p;
}

/* makes the patch, applies it and compares; returns the patch's size */
static size_t round_trip(const uint8_t *base, size_t base_size, const uint8_t *target, size_t target_size)
{
    uint8_t *patch = NULL, *back = NULL;
    size_t patch_size = 0, back_size = 0;
    char why[128] = "";
    CHECK(patch_make(base, base_size, target, target_size, &patch, &patch_size, why, sizeof why));
    CHECK(patch_apply(base, base_size, patch, patch_size, &back, &back_size, why, sizeof why));
    CHECK_EQ_INT(back_size, target_size);
    CHECK(back != NULL && back_size == target_size && (target_size == 0 || memcmp(back, target, target_size) == 0));
    free(patch), free(back);
    return patch_size;
}

static void test_round_trips(void)
{
    enum { N = 200000 };
    uint8_t *base = noise(N, 1), *t = malloc(N * 2);
    CHECK(round_trip(base, N, base, N) < HEADER + 32);   /* equal: one COPY */
    memcpy(t, base, N), memset(t + N, 7, 100);
    CHECK(round_trip(base, N, t, N + 100) < HEADER + 200);   /* appended */
    memcpy(t, base, 5000), memcpy(t + 5000, "new bytes in the middle", 23), memcpy(t + 5023, base + 5000, N - 5000);
    CHECK(round_trip(base, N, t, N + 23) < HEADER + 100);   /* inserted: what follows is found off the block grid */
    memcpy(t, base + N / 2, N / 2), memcpy(t + N / 2, base, N / 2);
    CHECK(round_trip(base, N, t, N) < HEADER + N / 100);   /* two halves swapped: under 1% of the target */
    uint8_t *other = noise(N, 2);
    CHECK(round_trip(base, N, other, N) > N);   /* all new */
    CHECK(round_trip(NULL, 0, other, N) > N);   /* no base */
    round_trip(base, N, NULL, 0);               /* no target */
    round_trip(NULL, 0, NULL, 0);
    round_trip(base, 10, base, 10);             /* shorter than a block */
    free(base), free(t), free(other);
}

static int refused(const uint8_t *base, size_t base_size, const uint8_t *patch, size_t patch_size, const char *says)
{
    uint8_t *out = NULL;
    size_t out_size = 0;
    char why[128] = "";
    const int ok = patch_apply(base, base_size, patch, patch_size, &out, &out_size, why, sizeof why);
    const int good = !ok && out == NULL && strstr(why, says) != NULL;
    if (!good) fprintf(stderr, "  wanted a refusal saying \"%s\", got ok=%d why=\"%s\"\n", says, ok, why);
    free(out);
    return good;
}

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

static void test_refusals(void)
{
    enum { N = 1000 };
    uint8_t *base = noise(N, 3), target[N + 8], *patch = NULL;
    size_t n = 0;
    char why[128] = "";
    memcpy(target, base, N), memcpy(target + N, "appended", 8);
    CHECK(patch_make(base, N, target, sizeof target, &patch, &n, why, sizeof why));
    for (size_t cut = 0; cut < n; cut++) CHECK(refused(base, N, patch, cut, "patch"));   /* every truncation */

    uint8_t *bad = malloc(n + 1);
    memcpy(bad, patch, n), bad[n] = 0;
    CHECK(refused(base, N, bad, n + 1, "patch"));   /* goes on after END */
    bad[0] = 'X';
    CHECK(refused(base, N, bad, n, "patch"));
    CHECK(refused(base, N - 1, patch, n, "base"));   /* the wrong size */
    base[500] ^= 1;
    CHECK(refused(base, N, patch, n, "base"));   /* the wrong bytes */
    base[500] ^= 1;
    memcpy(bad, patch, n), put32(bad + 40, ZIP_MAX_FILE + 1u);
    CHECK(refused(base, N, bad, n, "large"));
    memcpy(bad, patch, n), bad[44] ^= 1;
    CHECK(refused(base, N, bad, n, "target"));   /* the wrong target hash */
    memcpy(bad, patch, n), put32(bad + 40, N + 9);
    CHECK(refused(base, N, bad, n, "patch"));   /* writes less than it says */
    memcpy(bad, patch, n), put32(bad + 40, N);
    CHECK(refused(base, N, bad, n, "patch"));   /* writes past it */

    /* operations written by hand on the same header */
    CHECK_EQ_INT(patch[HEADER], 1);   /* the first is the COPY of the base */
    memcpy(bad, patch, n), put32(bad + HEADER + 1, N);
    CHECK(refused(base, N, bad, n, "patch"));   /* reads outside the base */
    memcpy(bad, patch, n), put32(bad + HEADER + 1, 0xfffffff0u);
    CHECK(refused(base, N, bad, n, "patch"));   /* an offset that would wrap */
    memcpy(bad, patch, n), put32(bad + HEADER + 5, 0);
    CHECK(refused(base, N, bad, n, "patch"));   /* no length */
    memcpy(bad, patch, n), bad[HEADER] = 9;
    CHECK(refused(base, N, bad, n, "patch"));   /* no such operation */
    free(bad), free(patch), free(base);
}

/* CPU seconds: it catches a search that is quadratic, not a slow machine. Release takes well under one; the Intel Mac runner with the sanitizers has taken
 * over 5 */
#define QUICK_S 30.0

static void test_a_large_file_is_quick(void)
{
    enum { N = 6 << 20 };
    uint8_t *base = noise(N, 4), *t = malloc(N);
    memcpy(t, base, N);
    for (size_t i = 0; i < N; i += 4096) t[i] ^= 1;   /* a change in every page */
    const clock_t start = clock();
    CHECK(round_trip(base, N, t, N) < N / 20);
    CHECK((double)(clock() - start) / CLOCKS_PER_SEC < QUICK_S);
    memset(base, 0, N), memset(t, 0, N);
    const clock_t flat = clock();
    CHECK(round_trip(base, N, t, N) < HEADER + 64);   /* a file of one repeated byte: every block alike, and still quick */
    CHECK((double)(clock() - flat) / CLOCKS_PER_SEC < QUICK_S);
    free(base), free(t);
}

int main(void)
{
    test_round_trips();
    test_refusals();
    test_a_large_file_is_quick();
    return TEST_REPORT();
}

/* A mod's tweak patch over one of the player's files: the first two bytes cut the input into the base and the patch */
#include "fuzz/fuzz.h"
#include "formats/patch.h"

#include <stdlib.h>

/* the input cut in two: the first two bytes say where */
static void cut(const uint8_t *data, size_t size, const uint8_t **a, size_t *an, const uint8_t **b, size_t *bn)
{
    const size_t at = size >= 2 ? (size_t)(data[0] << 8 | data[1]) : 0;
    const size_t left = size >= 2 ? size - 2 : 0;
    *a = data + (size >= 2 ? 2 : size), *an = at < left ? at : left, *b = *a + *an, *bn = left - *an;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const uint8_t *base, *patch;
    size_t base_size, patch_size, target = 0, got = 0;
    uint8_t *out = NULL;
    char why[160];
    cut(data, size, &base, &base_size, &patch, &patch_size);
    static const char digest[] = "0000000000000000000000000000000000000000000000000000000000000000";
    (void)patch_check(patch, patch_size, base_size, digest, &target, why, sizeof why);
    if (patch_apply(base, base_size, patch, patch_size, &out, &got, why, sizeof why)) fuzz_touch(out, got), free(out);
    return 0;
}

/* TRI 0x10: an Action Ware 6 track's road, converted to the CD's 0x11 */
#include "fuzz/fuzz.h"
#include "formats/tri.h"
#include "formats/tri_upgrade.h"

#include <stdlib.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const size_t cap = tri_upgrade_size(TRI_SEGMENT_CAPACITY);
    uint8_t *out = malloc(cap);
    if (out == NULL) return 0;
    size_t len = 0;
    TriUpgradeReport report;
    Tri tri;
    if (tri_upgrade(data, size, 0, out, cap, &len, &report) == TRI_UPGRADE_OK && tri_open(&tri, out, len) != TRI_OK) abort(); /* what it writes opens */
    free(out);
    return 0;
}

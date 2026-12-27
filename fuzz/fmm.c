/* A dashboard's FMM and MMB tables; the first byte picks the screen they are checked for */
#include "fuzz/fuzz.h"
#include "formats/fmm.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const int32_t wide = size > 0 && (data[0] & 1) ? 640 : 320, high = wide == 640 ? 480 : 200;
    if (size > 0) data++, size--;
    (void)fmm_check(data, size, wide, high);
    (void)fmm_view_floor(data, size, wide, high);
    (void)fmm_list_check(data, size, 0, wide, high);
    (void)mmb_check(data, size, wide, high);
    return 0;
}

/* An artist's PSD: the layers read, and the three masks made from them */
#include "fuzz/fuzz.h"
#include "formats/psd_mask.h"
#include "formats/psd_read.h"

#include <stdlib.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    char why[160];
    uint32_t w = 0, h = 0;
    uint8_t *grey = NULL, *classes = NULL, *colour = NULL, *marks = NULL;
    int lamp = 0;
    PsdFile psd;
    if (psd_parse(data, size, NULL, 0, &psd, why, sizeof why)) psd_free(&psd);
    if (psd_car_mask_bytes(data, size, &grey, &w, &h, why, sizeof why)) fuzz_touch(grey, (size_t)w * h), free(grey);
    if (psd_dash_mask_bytes(data, size, &classes, &colour, &w, &h, why, sizeof why))
        fuzz_touch(classes, (size_t)w * h), free(classes), free(colour);
    if (psd_track_mask_bytes(data, size, &marks, &lamp, &w, &h, why, sizeof why)) fuzz_touch(marks, (size_t)w * h), free(marks);
    return 0;
}

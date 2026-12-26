/* A car's drawn pop-up headlights (car_popup/<STEM>.txt, data/ or a mod): the file's line, and the value alone as a mod.ini's popup= gives it */
#include "fuzz/fuzz.h"
#include "formats/car_popup.h"

#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    CarPopup popup;
    if (car_popup_file((const char *)data, size, &popup)) fuzz_touch((const uint8_t *)popup.face, (size_t)popup.count * sizeof popup.face[0]);
    char *const value = calloc(1, size + 1);
    if (value == NULL) return 0;
    memcpy(value, data, size);
    if (car_popup_parse(value, &popup)) fuzz_touch((const uint8_t *)popup.face, (size_t)popup.count * sizeof popup.face[0]);
    free(value);
    return 0;
}

/* A car's exhaust pipes (car_pipes/<STEM>.txt, data/ or a mod): the file's line, and the value alone as a mod.ini's pipes= gives it */
#include "fuzz/fuzz.h"
#include "formats/car_pipes.h"

#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    CarPipes pipes;
    if (car_pipes_file((const char *)data, size, &pipes)) fuzz_touch((const uint8_t *)pipes.at, (size_t)pipes.count * sizeof pipes.at[0]);
    char *const value = calloc(1, size + 1);
    if (value == NULL) return 0;
    memcpy(value, data, size);
    if (car_pipes_parse(value, &pipes)) fuzz_touch((const uint8_t *)pipes.at, (size_t)pipes.count * sizeof pipes.at[0]);
    free(value);
    return 0;
}

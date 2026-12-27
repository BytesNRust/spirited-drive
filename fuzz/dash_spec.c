/* A dashboard's text files: its colours and its points */
#include "fuzz/fuzz.h"
#include "formats/dash_spec.h"

#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    DashSpec spec;
    DashPoints points;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    (void)dash_spec_read((const char *)data, size, &spec, &err);
    dash_points_default(&points);
    (void)dash_points_read((const char *)data, size, &points, &err);
    return 0;
}

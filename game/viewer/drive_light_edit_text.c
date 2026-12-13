/* See drive_light_edit_text.h. */
#include "game/viewer/drive_light_edit_text.h"

#include <stdio.h>

const char *drive_light_edit_source(int from_file) { return from_file ? "light: file" : "light: made in code"; }

void drive_light_edit_row(const uint8_t *row, char *out, size_t cap)
{
    snprintf(out, cap, "row  10:%u 9:%u 8:%u 7:%u 6:%u  C:%u  1:%u 2:%u 3:%u 4:%u 5:%u", row[10], row[9], row[8], row[7], row[6], row[0], row[1], row[2], row[3], row[4], row[5]);
}

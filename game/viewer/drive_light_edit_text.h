/* The words of the light editor's lines over the race (drive_light_edit_lines), apart so that their test needs no viewer. */
#ifndef TNFS_DRIVE_LIGHT_EDIT_TEXT_H
#define TNFS_DRIVE_LIGHT_EDIT_TEXT_H

#include <stddef.h>
#include <stdint.h>

/* Where the made light came from, with no path: Studio's Drive reads a scratch copy, whose path means nothing to the user (the log has it). */
const char *drive_light_edit_source(int from_file);

/* A node's row of 11 points (p0 the centre, p1..p5 the right, p6..p10 the left) in the order of the Track light window's strip: 10 9 8 7 6 C 1 2 3 4 5. */
void drive_light_edit_row(const uint8_t *row, char *out, size_t cap);

#endif

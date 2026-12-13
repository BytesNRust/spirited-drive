/* The words the light editor writes over the race (TNFS_LIGHT_EDIT): the light's source with no path (Studio's Drive reads a scratch copy), and a node's row read as the Track light
 * window's strip does, 10 9 8 7 6 C 1 2 3 4 5. */
#include "tests/test.h"

#include "game/viewer/drive_light_edit_text.h"

#include <string.h>

int main(void)
{
    static const uint8_t row[11] = { 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110 };   /* p0 (C) .. p10 */
    char line[96];
    drive_light_edit_row(row, line, sizeof line);
    CHECK(strcmp(line, "row  10:110 9:100 8:90 7:80 6:70  C:10  1:20 2:30 3:40 4:50 5:60") == 0);
    static const uint8_t full[11] = { 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 };
    drive_light_edit_row(full, line, sizeof line);
    CHECK(strstr(line, " 5:255") != NULL && strlen(line) < sizeof line - 1);   /* the widest row fits the screen's line */
    CHECK(strcmp(drive_light_edit_source(1), "light: file") == 0);
    CHECK(strcmp(drive_light_edit_source(0), "light: made in code") == 0);
    return TEST_REPORT();
}

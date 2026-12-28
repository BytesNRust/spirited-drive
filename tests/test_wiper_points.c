/* The wiper lines of a car's wide dash text: read, and written over without touching the other lines. */
#include "test.h"

#include "formats/wiper_points.h"

#include <stdlib.h>
#include <string.h>

static void test_read(void)
{
    static const char text[] = "# comment\nmirror=1 2\nwiper=10 20\nwiper=1 2 3 4 5 6\nwiper=7 8 9 10 11 12.5\nwiper=1 1 1 1 1 1\n";
    WiperPoints p[WIPER_LINES];
    CHECK_EQ_INT(wiper_points_read(text, sizeof text - 1, p), 2);
    CHECK(p[0].px == 1.0f && p[0].ty == 6.0f && p[1].ty == 12.5f);
    CHECK_EQ_INT(wiper_points_read("mirror=1 2\n", 11, p), 0);
}

static void written(const char *text, const WiperPoints *p, int count, const char *want)
{
    size_t n = 0;
    char *got = wiper_points_write(text, strlen(text), p, count, &n);
    CHECK(got != NULL && n == strlen(want) && memcmp(got, want, n) == 0);
    free(got);
}

static void test_write(void)
{
    static const WiperPoints p[2] = { { 1, 2, 3, 4, 5, 6 }, { 700, 345.4f, 660, 347, 960, 150 } };
    written("", p, 1, "wiper=1 2 3 4 5 6\n");
    written("mirror=1 2\nwiper=9 9 9 9 9 9\nhide=1 1\nwiper=8", p, 2, "mirror=1 2\nhide=1 1\nwiper=1 2 3 4 5 6\nwiper=700 345 660 347 960 150\n");
    written("mirror=1 2", p, 1, "mirror=1 2\nwiper=1 2 3 4 5 6\n");   /* a last line with no end of line gets one */
    written("mirror=1 2\nwiper=9 9 9 9 9 9\n", NULL, 0, "mirror=1 2\n");
}

int main(void)
{
    test_read();
    test_write();
    return TEST_REPORT();
}

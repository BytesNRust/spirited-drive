/* The dial's ellipse (dial_ellipse.h) over every pixel of the screen: a pixel far from a dial is outside it. With a 32-bit `long` (Windows) the sum
 * overflowed there and rings of the dashboard were taken for the gauge, so they kept their daytime colour (issue #1232). */
#include "viewer/dial_ellipse.h"

#include "test.h"

/* the same question in floating point, which cannot overflow at these sizes */
static int inside(int x, int y, int left, int top, int w, int h)
{
    const double dx = (x + 0.5 - left - w / 2.0) / (w / 2.0), dy = (y + 0.5 - top - h / 2.0) / (h / 2.0);
    return dx * dx + dy * dy <= 1.0 + 1e-12;
}

int main(void)
{
    static const int DIAL[][4] = { { 180, 330, 80, 80 }, { 380, 330, 81, 79 }, { 270, 300, 100, 100 }, { 100, 280, 200, 160 } };
    for (size_t i = 0; i < sizeof DIAL / sizeof DIAL[0]; i++) {
        long wrong = 0;
        for (int y = 0; y < 480; y++)
            for (int x = 0; x < 1290; x++)   /* the widest frame the port composes, and past it */
                wrong += dial_ellipse(x, y, DIAL[i][0], DIAL[i][1], DIAL[i][2], DIAL[i][3]) != inside(x, y, DIAL[i][0], DIAL[i][1], DIAL[i][2], DIAL[i][3]);
        CHECK_EQ_INT(wrong, 0);
    }
    CHECK_EQ_INT(dial_ellipse(10, 10, 0, 0, 0, 20), 0);   /* no dial */
    return TEST_REPORT();
}

/* road_path.h: the line of a stretch drawn anew between two fixed nodes. */
#include "formats/road_path.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static const double PI = 3.14159265358979323846;

static double turned(double a, double b) { return fabs(remainder(b - a, 2 * PI)); }

/* the road's limits, and the spacing even */
static int within(const RoadPathNode *n, int count)
{
    const double first = hypot(n[1].x - n[0].x, n[1].z - n[0].z);
    for (int i = 1; i < count; ++i) {
        const double step = hypot(n[i].x - n[i - 1].x, n[i].z - n[i - 1].z), turn = turned(n[i - 1].heading, n[i].heading);
        CHECK(step >= 4 && step <= 10);
        CHECK(fabs(step - first) < 0.05);
        CHECK(turn <= 16.5 * PI / 180);
        CHECK(turn == 0 || step / turn >= 20.9);
    }
    return 0;
}

int main(void)
{
    static RoadPathNode out[256];
    ExchangeError err = {0};
    int count = 0;

    const RoadPathNode a = {0, 0, 0}, b = {0, 80, 0};
    CHECK(road_path_fit(&a, &b, NULL, 0, 5, out, 256, &count, &err));
    CHECK(count == 17);
    for (int i = 0; i < count; ++i) CHECK(fabs(out[i].x) < 1e-6 && fabs(out[i].z - 5 * i) < 0.01 && fabs(out[i].heading) < 1e-6);

    /* through a point to the right: the ends stay, the line passes by it, longer by whole segments */
    const RoadPathNode c = {0, 0, 0}, d = {0, 200, 0};
    const RoadPathPoint p = {30, 100};
    CHECK(road_path_fit(&c, &d, &p, 1, 5, out, 256, &count, &err));
    CHECK((count - 1) % 4 == 0 && count > 41);
    CHECK(out[0].x == 0 && out[0].z == 0 && out[count - 1].x == 0 && out[count - 1].z == 200);
    CHECK(turned(out[0].heading, 0) < 1e-6 && turned(out[count - 1].heading, 0) < 1e-6);
    double nearest = 1e9;
    for (int i = 0; i < count; ++i) nearest = fmin(nearest, hypot(out[i].x - p.x, out[i].z - p.z));
    CHECK(nearest < 3);
    if (within(out, count)) return 1;

    /* a bend: the end heading a quarter turn to the right */
    const RoadPathNode e = {0, 0, 0}, f = {100, 100, PI / 2};
    CHECK(road_path_fit(&e, &f, NULL, 0, 5, out, 256, &count, &err));
    CHECK(turned(out[count - 1].heading, PI / 2) < 1e-6);
    if (within(out, count)) return 1;

    /* too tight: a point far to the side of a short stretch */
    const RoadPathNode g = {0, 0, 0}, h = {0, 60, 0};
    const RoadPathPoint q = {40, 30};
    CHECK(!road_path_fit(&g, &h, &q, 1, 5, out, 256, &count, &err));
    CHECK(err.message[0] != '\0');

    /* too long for the caller's room */
    CHECK(!road_path_fit(&c, &d, NULL, 0, 5, out, 16, &count, &err));

    printf("road_path: ok\n");
    return 0;
}

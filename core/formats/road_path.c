/* road_path.h: cubic Hermite spans through the points (Catmull-Rom's tangents inside, the two headings at the ends), measured and then
 * resampled by length. */
#include "formats/road_path.h"

#include <math.h>
#include <stdlib.h>

enum { PER_SPAN = 512 };
static const double TURN_MAX = 16.5 * 3.14159265358979323846 / 180, RADIUS_MIN = 20.9, STEP_MIN = 4, STEP_MAX = 10;

typedef struct {
    double x, z, mx, mz;   /* a control point and the line's tangent there, a unit */
} Knot;

/* the line at `t` (0..1) of the span a..b: the place, and in (dx, dz) its direction */
static RoadPathPoint at(const Knot *a, const Knot *b, double t, double *dx, double *dz)
{
    const double len = hypot(b->x - a->x, b->z - a->z), t2 = t * t, t3 = t2 * t;
    const double h00 = 2 * t3 - 3 * t2 + 1, h10 = t3 - 2 * t2 + t, h01 = -2 * t3 + 3 * t2, h11 = t3 - t2;
    const double d00 = 6 * t2 - 6 * t, d10 = 3 * t2 - 4 * t + 1, d01 = -d00, d11 = 3 * t2 - 2 * t;
    if (dx != NULL) *dx = d00 * a->x + d10 * len * a->mx + d01 * b->x + d11 * len * b->mx;
    if (dz != NULL) *dz = d00 * a->z + d10 * len * a->mz + d01 * b->z + d11 * len * b->mz;
    return (RoadPathPoint){h00 * a->x + h10 * len * a->mx + h01 * b->x + h11 * len * b->mx,
                           h00 * a->z + h10 * len * a->mz + h01 * b->z + h11 * len * b->mz};
}

static void knots_of(const RoadPathNode *from, const RoadPathNode *to, const RoadPathPoint *through, int n, Knot *knot)
{
    knot[0] = (Knot){from->x, from->z, sin(from->heading), cos(from->heading)};
    knot[n + 1] = (Knot){to->x, to->z, sin(to->heading), cos(to->heading)};
    for (int i = 1; i <= n; ++i) knot[i] = (Knot){through[i - 1].x, through[i - 1].z, 0, 0};
    for (int i = 1; i <= n; ++i) {
        const double x = knot[i + 1].x - knot[i - 1].x, z = knot[i + 1].z - knot[i - 1].z, len = hypot(x, z);
        if (len > 0) knot[i].mx = x / len, knot[i].mz = z / len;
    }
}

/* the line's length up to each of its samples, `spans` * PER_SPAN + 1 of them */
static void measure(const Knot *knot, int spans, double *length)
{
    RoadPathPoint was = {knot[0].x, knot[0].z};
    length[0] = 0;
    for (int i = 1; i <= spans * PER_SPAN; ++i) {
        const int span = (i - 1) / PER_SPAN;
        const RoadPathPoint p = at(&knot[span], &knot[span + 1], (double)(i - span * PER_SPAN) / PER_SPAN, NULL, NULL);
        length[i] = length[i - 1] + hypot(p.x - was.x, p.z - was.z);
        was = p;
    }
}

static int within(const RoadPathNode *out, int count, ExchangeError *err)
{
    for (int i = 1; i < count; ++i) {
        const double step = hypot(out[i].x - out[i - 1].x, out[i].z - out[i - 1].z);
        const double turn = fabs(remainder(out[i].heading - out[i - 1].heading, 2 * 3.14159265358979323846));
        if (step < STEP_MIN || step > STEP_MAX)
            return exchange_fail(err, "the road's nodes would be %.1f m apart (4 to 10)", step), 0;
        if (turn > TURN_MAX || (turn > 0 && step / turn < RADIUS_MIN))
            return exchange_fail(err, "too tight a curve %.0f m along the new stretch (a radius of at least 20.9 m)", step * i), 0;
    }
    return 1;
}

static void resample(const Knot *knot, int spans, const double *length, RoadPathNode *out, int count)
{
    const double step = length[spans * PER_SPAN] / (count - 1);
    for (int i = 0, s = 1; i < count; ++i) {
        const double want = step * i;
        while (s < spans * PER_SPAN && length[s] < want) ++s;
        const double part = length[s] > length[s - 1] ? (want - length[s - 1]) / (length[s] - length[s - 1]) : 0;
        const int span = (s - 1) / PER_SPAN;
        double dx, dz;
        const RoadPathPoint p = at(&knot[span], &knot[span + 1], (s - 1 - span * PER_SPAN + fmin(fmax(part, 0), 1)) / PER_SPAN, &dx, &dz);
        out[i] = (RoadPathNode){p.x, p.z, atan2(dx, dz)};
    }
}

int road_path_fit(const RoadPathNode *from, const RoadPathNode *to, const RoadPathPoint *through, int through_count, double spacing,
                  RoadPathNode *out, int cap, int *count, ExchangeError *err)
{
    const int spans = through_count + 1;
    Knot *knot = malloc((size_t)(spans + 1) * sizeof *knot);
    double *length = malloc(((size_t)spans * PER_SPAN + 1) * sizeof *length);
    int ok = knot != NULL && length != NULL;
    *count = 0;
    if (!ok) exchange_fail(err, "out of memory");
    if (ok) {
        knots_of(from, to, through, through_count, knot);
        measure(knot, spans, length);
        const double segments = fmax(floor(length[spans * PER_SPAN] / (4 * spacing) + 0.5), 1);
        if (4 * segments + 1 > cap) ok = (exchange_fail(err, "the new stretch is too long: %.0f m", length[spans * PER_SPAN]), 0);
        else {
            const int n = 4 * (int)segments + 1;
            resample(knot, spans, length, out, n);
            out[0] = *from, out[n - 1] = *to;
            ok = within(out, n, err);
            if (ok) *count = n;
        }
    }
    free(knot), free(length);
    return ok;
}

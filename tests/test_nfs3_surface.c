/* The ground of an NFS III track (core/formats/nfs3_surface.c), on quads made here: a flat square, a slope beside it, a bridge above, a wall, and a quad
 * with nonsense corners. No NFS III data. */
#include "formats/nfs3_surface.h"
#include "test.h"

#include <math.h>

static Nfs3Quad square(float x, float z, float side, float y_near, float y_far)
{
    Nfs3Quad q = {{{x, y_near, z}, {x + side, y_far, z}, {x + side, y_far, z + side}, {x, y_near, z + side}}, 0, 0, 0, 0, {0}};
    return q;
}

/* a face standing by a point: found within the reach, with its height; not a flat quad, a kerb, a bridge's side high above or one too far */
static void test_wall(void)
{
    Nfs3Quad q[4];
    q[0] = square(0, 0, 10, 0, 0);                                      /* flat */
    q[1] = (Nfs3Quad){ { {10, 0, 0}, {10, 0, 10}, {10, 3, 10}, {10, 3, 0} }, 0, 0, 0, 0, {0} };     /* a 3 m wall along z at x = 10 */
    q[2] = (Nfs3Quad){ { {30, 0, 0}, {30, 0, 10}, {30, 0.3f, 10}, {30, 0.3f, 0} }, 0, 0, 0, 0, {0} };   /* a kerb */
    q[3] = (Nfs3Quad){ { {50, 9, 0}, {50, 9, 10}, {50, 12, 10}, {50, 12, 0} }, 0, 0, 0, 0, {0} };   /* high above */
    Nfs3Frd frd = { q, 4, NULL, 0, NULL, 0, NULL, 0 };
    Nfs3Surface *surface = nfs3_surface_new(&frd);
    CHECK(surface != NULL);
    double height = 0;
    int quad = -1;
    CHECK(nfs3_surface_wall(surface, 8.5, 5, 0, 2.5, &height, &quad) && quad == 1 && fabs(height - 3) < 1e-6);
    CHECK(nfs3_surface_wall(surface, 11.5, 5, 0.5, 2.5, &height, &quad) && quad == 1);
    CHECK(!nfs3_surface_wall(surface, 5, 5, 0, 2.5, &height, &quad));
    CHECK(!nfs3_surface_wall(surface, 10, 14, 0, 2.5, &height, &quad));      /* past its end */
    CHECK(!nfs3_surface_wall(surface, 30, 5, 0, 2.5, &height, &quad));
    CHECK(!nfs3_surface_wall(surface, 50, 5, 0, 2.5, &height, &quad));
    CHECK(!nfs3_surface_wall(surface, 1e12, 0, 0, 2.5, &height, &quad));
    nfs3_surface_free(surface);
}

/* a decal with nothing to see, laid over the grass: the ground under it is the grass, and a fence of the same picture is still a wall */
static void test_passed_over(void)
{
    Nfs3Quad q[3] = { square(0, 0, 10, 0, 0), square(0, 0, 10, 0, 0),
                      { { {10, 0, 0}, {10, 0, 10}, {10, 3, 10}, {10, 3, 0} }, 1, 0, 0, 0, {0} } };
    q[0].texture = 1;
    Nfs3Frd frd = { q, 3, NULL, 0, NULL, 0, NULL, 0 };
    Nfs3Surface *surface = nfs3_surface_new(&frd);
    CHECK(surface != NULL);
    static const uint8_t unseen[2] = { 0, 1 };
    nfs3_surface_pass(surface, unseen, 2);
    double y = -1, height = 0;
    int quad = -1;
    CHECK(nfs3_surface_at(surface, 5, 5, 0, &y, &quad) && quad == 1);
    CHECK(nfs3_surface_wall(surface, 8.5, 5, 0, 2.5, &height, &quad) && quad == 2);
    nfs3_surface_free(surface);
}

int main(void)
{
    test_wall();
    test_passed_over();
    Nfs3Quad quads[5];
    quads[0] = square(0, 0, 10, 0, 0);                  /* flat */
    quads[1] = square(10, 0, 10, 0, 5);                 /* rises along x */
    quads[2] = square(2, 2, 6, 8, 8);                   /* a bridge over the flat one */
    quads[3] = square(-100, -100, 0, 0, 0);             /* a wall: no extent seen from above */
    quads[3].corner[1][0] = quads[3].corner[2][0] = -90;
    quads[3].corner[2][1] = quads[3].corner[3][1] = 4;
    quads[4] = square(0, 500, 10, 0, 0);
    quads[4].corner[2][0] = INFINITY;
    Nfs3Frd frd = {quads, 5, NULL, 0, NULL, 0, NULL, 0};

    Nfs3Surface *surface = nfs3_surface_new(&frd);
    CHECK(surface != NULL);
    double y = -1;
    int quad = -1;
    CHECK(nfs3_surface_at(surface, 1, 1, 0, &y, &quad) && y == 0 && quad == 0);
    CHECK(nfs3_surface_at(surface, 5, 5, 0.5, &y, &quad) && y == 0 && quad == 0);       /* under the bridge */
    CHECK(nfs3_surface_at(surface, 5, 5, 7, &y, &quad) && y == 8 && quad == 2);         /* on it */
    CHECK(nfs3_surface_at(surface, 15, 3, 0, &y, &quad) && fabs(y - 2.5) < 1e-6 && quad == 1);
    CHECK(nfs3_surface_at(surface, 15, 8, 0, &y, &quad) && fabs(y - 2.5) < 1e-6);       /* its other half */
    CHECK(nfs3_surface_at(surface, 10, 10, 0, &y, &quad) && y == 0);                    /* a shared corner */
    CHECK(!nfs3_surface_at(surface, 25, 5, 0, &y, &quad));
    CHECK(!nfs3_surface_at(surface, -95, -100, 0, &y, &quad));                          /* the wall */
    CHECK(!nfs3_surface_at(surface, 1e12, -1e12, 0, &y, &quad));
    CHECK(!nfs3_surface_at(surface, 5, 505, 0, &y, &quad));
    nfs3_surface_free(surface);

    Nfs3Frd nothing = {NULL, 0, NULL, 0, NULL, 0, NULL, 0};
    surface = nfs3_surface_new(&nothing);
    CHECK(surface != NULL && !nfs3_surface_at(surface, 0, 0, 0, &y, &quad));
    nfs3_surface_free(surface);

    static Nfs3Quad huge[40];                           /* a damaged file: every quad as wide as the whole track, too many to file */
    for (int i = 0; i < 40; ++i) huge[i] = square(0, 0, 8000, 0, 0);
    Nfs3Frd damaged = {huge, 40, NULL, 0, NULL, 0, NULL, 0};
    CHECK(nfs3_surface_new(&damaged) == NULL);
    return TEST_REPORT();
}

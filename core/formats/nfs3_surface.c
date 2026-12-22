#include "formats/nfs3_surface.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#define CELL_METRES 8.0
#define MAX_CELLS_PER_SIDE 1024
#define FARTHEST 1e5            /* m from the origin: a quad further out is damage, not track */
#define MAX_FILED (1 << 24)     /* quad-in-cell entries of the whole grid: a real track files far fewer, a damaged one can ask for more than an int counts */
#define EDGE_SLACK 1e-6         /* of a triangle: a point on a shared edge is inside both */

/* cell c's quads are list[start[c]] .. list[start[c + 1] - 1] */
struct Nfs3Surface {
    const Nfs3Frd *frd;
    double min_x, min_z, cell;
    int columns, rows;
    int *start, *list;
};

/* the quad's extent seen from above; 0 when a corner is not a finite place near the track */
static int bounds(const Nfs3Quad *q, double *x0, double *x1, double *z0, double *z1)
{
    for (int k = 0; k < 4; ++k)
        for (int axis = 0; axis < 3; ++axis)
            if (!(fabs(q->corner[k][axis]) <= FARTHEST)) return 0;
    *x0 = *x1 = q->corner[0][0];
    *z0 = *z1 = q->corner[0][2];
    for (int k = 1; k < 4; ++k) {
        *x0 = fmin(*x0, q->corner[k][0]), *x1 = fmax(*x1, q->corner[k][0]);
        *z0 = fmin(*z0, q->corner[k][2]), *z1 = fmax(*z1, q->corner[k][2]);
    }
    return 1;
}

static int cell_of(double v, double min, double cell, int count)
{
    const int i = (int)((v - min) / cell);
    return i < 0 ? 0 : i >= count ? count - 1 : i;
}

/* 1 when the quads' cells add up to no more than MAX_FILED */
static int fits(const Nfs3Surface *s)
{
    int64_t filed = 0;
    for (int i = 0; i < s->frd->quad_count && filed <= MAX_FILED; ++i) {
        double x0, x1, z0, z1;
        if (!bounds(&s->frd->quads[i], &x0, &x1, &z0, &z1)) continue;
        const int64_t wide = cell_of(x1, s->min_x, s->cell, s->columns) - cell_of(x0, s->min_x, s->cell, s->columns) + 1;
        const int64_t deep = cell_of(z1, s->min_z, s->cell, s->rows) - cell_of(z0, s->min_z, s->cell, s->rows) + 1;
        filed += wide * deep;
    }
    return filed <= MAX_FILED;
}

/* one pass over the cells every quad touches: counts them into start[c + 1] when next is NULL, files them at next[c] otherwise */
static void file_quads(Nfs3Surface *s, int *next)
{
    for (int i = 0; i < s->frd->quad_count; ++i) {
        double x0, x1, z0, z1;
        if (!bounds(&s->frd->quads[i], &x0, &x1, &z0, &z1)) continue;
        const int left = cell_of(x0, s->min_x, s->cell, s->columns), right = cell_of(x1, s->min_x, s->cell, s->columns);
        const int top = cell_of(z0, s->min_z, s->cell, s->rows), bottom = cell_of(z1, s->min_z, s->cell, s->rows);
        for (int row = top; row <= bottom; ++row)
            for (int column = left; column <= right; ++column) {
                const size_t c = (size_t)row * (size_t)s->columns + (size_t)column;
                if (next == NULL) ++s->start[c + 1];
                else s->list[next[c]++] = i;
            }
    }
}

static void measure(Nfs3Surface *s)
{
    double min_x = 0, max_x = 0, min_z = 0, max_z = 0;
    int any = 0;
    for (int i = 0; i < s->frd->quad_count; ++i) {
        double x0, x1, z0, z1;
        if (!bounds(&s->frd->quads[i], &x0, &x1, &z0, &z1)) continue;
        min_x = any ? fmin(min_x, x0) : x0, max_x = any ? fmax(max_x, x1) : x1;
        min_z = any ? fmin(min_z, z0) : z0, max_z = any ? fmax(max_z, z1) : z1;
        any = 1;
    }
    s->min_x = min_x, s->min_z = min_z;
    s->cell = fmax(CELL_METRES, fmax(max_x - min_x, max_z - min_z) / (MAX_CELLS_PER_SIDE - 1));
    s->columns = (int)((max_x - min_x) / s->cell) + 1;
    s->rows = (int)((max_z - min_z) / s->cell) + 1;
}

Nfs3Surface *nfs3_surface_new(const Nfs3Frd *frd)
{
    Nfs3Surface *s = calloc(1, sizeof *s);
    if (s == NULL) return NULL;
    s->frd = frd;
    measure(s);
    if (!fits(s)) {
        free(s);
        return NULL;
    }
    const size_t cells = (size_t)s->columns * (size_t)s->rows;
    s->start = calloc(cells + 1, sizeof *s->start);
    int *next = malloc(cells * sizeof *next);
    if (s->start != NULL && next != NULL) {
        file_quads(s, NULL);
        for (size_t c = 0; c < cells; ++c) {
            next[c] = s->start[c];
            s->start[c + 1] += s->start[c];
        }
        s->list = malloc((size_t)(s->start[cells] + 1) * sizeof *s->list);
        if (s->list != NULL) file_quads(s, next);
    }
    free(next);
    if (s->list == NULL) {
        nfs3_surface_free(s);
        return NULL;
    }
    return s;
}

void nfs3_surface_free(Nfs3Surface *surface)
{
    if (surface == NULL) return;
    free(surface->start);
    free(surface->list);
    free(surface);
}

/* the height of triangle abc at (x, z): 1 and *y; 0 when (x, z) is outside it, or it has no extent seen from above */
static int triangle_at(const float *a, const float *b, const float *c, double x, double z, double *y)
{
    const double abx = (double)b[0] - a[0], abz = (double)b[2] - a[2], acx = (double)c[0] - a[0], acz = (double)c[2] - a[2];
    const double area = abx * acz - acx * abz;
    if (fabs(area) < 1e-6) return 0;
    const double u = ((x - a[0]) * acz - acx * (z - a[2])) / area, v = (abx * (z - a[2]) - (x - a[0]) * abz) / area;
    if (u < -EDGE_SLACK || v < -EDGE_SLACK || u + v > 1 + EDGE_SLACK) return 0;
    *y = a[1] + u * ((double)b[1] - a[1]) + v * ((double)c[1] - a[1]);
    return 1;
}

int nfs3_surface_at(const Nfs3Surface *surface, double x, double z, double near_y, double *y, int *quad)
{
    if (surface == NULL) return 0;
    const double right = surface->min_x + surface->columns * surface->cell, bottom = surface->min_z + surface->rows * surface->cell;
    if (!(x >= surface->min_x && x <= right && z >= surface->min_z && z <= bottom)) return 0;
    const size_t c = (size_t)cell_of(z, surface->min_z, surface->cell, surface->rows) * (size_t)surface->columns
                     + (size_t)cell_of(x, surface->min_x, surface->cell, surface->columns);
    int found = 0;
    for (int k = surface->start[c]; k < surface->start[c + 1]; ++k) {
        const Nfs3Quad *q = &surface->frd->quads[surface->list[k]];
        double height;
        if (!triangle_at(q->corner[0], q->corner[1], q->corner[2], x, z, &height)
            && !triangle_at(q->corner[0], q->corner[2], q->corner[3], x, z, &height))
            continue;
        if (found && fabs(height - near_y) >= fabs(*y - near_y)) continue;
        *y = height;
        *quad = surface->list[k];
        found = 1;
    }
    return found;
}

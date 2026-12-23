/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see nfs3_marks.h. Each cell of the grid lists the marks whose box touches it. */
#include "formats/nfs3_marks.h"

#include <math.h>
#include <stdlib.h>

#define CELL_M 8.0
#define NEAR_M 2.0          /* how far above or below a mark still counts as on it */

#define FAR_M 1e6           /* no track reaches this from its origin */
#define LONG_M 64.0         /* no lane mark is this long or wide */

enum { SIDE_MOST = 4096 };

struct Nfs3Marks {
    const Nfs3Frd *frd;
    double x0, z0;
    int wide, deep;
    int *first;             /* wide * deep + 1: where each cell's list starts in item */
    int *item;              /* mark indexes */
};

typedef struct { int x0, x1, z0, z1; } Cells;

static int cell_of(double v, double from, int n)
{
    const int c = (int)((v - from) / CELL_M);
    return c < 0 ? 0 : c >= n ? n - 1 : c;
}

/* a damaged mark is left out of the grid: its corners would stretch the grid or its own list of cells without bound */
static int sound(const Nfs3Quad *q)
{
    for (int k = 0; k < 4; ++k)
        for (int axis = 0; axis < 3; ++axis)
            if (!(fabs((double)q->corner[k][axis]) < FAR_M)) return 0;   /* not a number too */
    for (int k = 1; k < 4; ++k)
        if (fabs((double)q->corner[k][0] - q->corner[0][0]) > LONG_M || fabs((double)q->corner[k][2] - q->corner[0][2]) > LONG_M) return 0;
    return 1;
}

static Cells cells_of(const Nfs3Marks *m, const Nfs3Quad *q)
{
    double x0 = q->corner[0][0], x1 = x0, z0 = q->corner[0][2], z1 = z0;
    for (int k = 1; k < 4; ++k) {
        x0 = fmin(x0, q->corner[k][0]), x1 = fmax(x1, q->corner[k][0]);
        z0 = fmin(z0, q->corner[k][2]), z1 = fmax(z1, q->corner[k][2]);
    }
    return (Cells){ cell_of(x0, m->x0, m->wide), cell_of(x1, m->x0, m->wide), cell_of(z0, m->z0, m->deep), cell_of(z1, m->z0, m->deep) };
}

Nfs3Marks *nfs3_marks_new(const Nfs3Frd *frd)
{
    Nfs3Marks *m = calloc(1, sizeof *m);
    if (m == NULL) return NULL;
    m->frd = frd;
    double x1 = 0, z1 = 0;
    for (int i = 0, first = 1; i < frd->mark_count; ++i) {
        if (!sound(&frd->marks[i])) continue;
        for (int k = 0; k < 4; ++k, first = 0) {
            const double x = frd->marks[i].corner[k][0], z = frd->marks[i].corner[k][2];
            m->x0 = first ? x : fmin(m->x0, x), x1 = first ? x : fmax(x1, x);
            m->z0 = first ? z : fmin(m->z0, z), z1 = first ? z : fmax(z1, z);
        }
    }
    m->wide = (int)fmin((x1 - m->x0) / CELL_M + 1, SIDE_MOST);
    m->deep = (int)fmin((z1 - m->z0) / CELL_M + 1, SIDE_MOST);
    const size_t cells = (size_t)m->wide * (size_t)m->deep;
    m->first = calloc(cells + 1, sizeof *m->first);
    if (m->first == NULL) return nfs3_marks_free(m), NULL;
    for (int i = 0; i < frd->mark_count; ++i) {
        if (!sound(&frd->marks[i])) continue;
        const Cells c = cells_of(m, &frd->marks[i]);
        for (int z = c.z0; z <= c.z1; ++z)
            for (int x = c.x0; x <= c.x1; ++x) ++m->first[(size_t)z * m->wide + x];
    }
    for (size_t i = 1; i <= cells; ++i) m->first[i] += m->first[i - 1];
    m->item = malloc(((size_t)m->first[cells] + 1) * sizeof *m->item);
    if (m->item == NULL) return nfs3_marks_free(m), NULL;
    for (int i = frd->mark_count - 1; i >= 0; --i) {   /* each list ends up in the marks' order, `first` at its start */
        if (!sound(&frd->marks[i])) continue;
        const Cells c = cells_of(m, &frd->marks[i]);
        for (int z = c.z0; z <= c.z1; ++z)
            for (int x = c.x0; x <= c.x1; ++x) m->item[--m->first[(size_t)z * m->wide + x]] = i;
    }
    return m;
}

void nfs3_marks_free(Nfs3Marks *m)
{
    if (m == NULL) return;
    free(m->first);
    free(m->item);
    free(m);
}

/* 1 and *across when (x, z) near near_y is on `q`: its long sides are taken as parallel */
static int on(const Nfs3Quad *q, double x, double z, double near_y, double *across)
{
    const float (*c)[3] = q->corner;
    /* the corners from one end's: the short sides are the ends */
    const double side01 = hypot(c[1][0] - c[0][0], c[1][2] - c[0][2]), side12 = hypot(c[2][0] - c[1][0], c[2][2] - c[1][2]);
    const int r = side01 <= side12 ? 0 : 1;
    const float *a = c[r], *b = c[r + 1], *far_b = c[r + 2], *far_a = c[(r + 3) & 3];
    const double from[3] = { (a[0] + b[0]) / 2.0, (a[1] + b[1]) / 2.0, (a[2] + b[2]) / 2.0 };
    const double along[3] = { (far_a[0] + far_b[0]) / 2.0 - from[0], (far_a[1] + far_b[1]) / 2.0 - from[1], (far_a[2] + far_b[2]) / 2.0 - from[2] };
    const double wx = b[0] - a[0], wz = b[2] - a[2];
    const double det = along[0] * wz - along[2] * wx, px = x - from[0], pz = z - from[2];
    if (fabs(det) < 1e-9) return 0;
    const double t = (px * wz - pz * wx) / det, s = 0.5 + (along[0] * pz - along[2] * px) / det;
    if (t < 0 || t > 1 || s < 0 || s > 1 || fabs(from[1] + t * along[1] - near_y) > NEAR_M) return 0;
    *across = s;
    return 1;
}

int nfs3_marks_at(const Nfs3Marks *m, double x, double z, double near_y, int *mark, double *across)
{
    const double cx = floor((x - m->x0) / CELL_M), cz = floor((z - m->z0) / CELL_M);
    if (cx < 0 || cz < 0 || cx >= m->wide || cz >= m->deep) return 0;
    const size_t cell = (size_t)cz * m->wide + (size_t)cx;
    for (int i = m->first[cell]; i < m->first[cell + 1]; ++i)
        if (on(&m->frd->marks[m->item[i]], x, z, near_y, across)) return *mark = m->item[i], 1;
    return 0;
}

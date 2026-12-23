#include "formats/nfs2_pick.h"
#include "formats/track_scenery.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979323846
#define SAME_WITHIN_M 1.0     /* two shapes are one kind when every vertex is this near after turning */
#define UPRIGHT 0.3           /* a normal's height under this share of its length stands up */

static int same_pictures(const Nfs2Shape *a, const Nfs2Shape *b)
{
    if (a->vertex_count != b->vertex_count || a->polygon_count != b->polygon_count) return 0;
    for (int i = 0; i < a->polygon_count; ++i) {
        const Nfs2Polygon *p = &a->polygons[i], *q = &b->polygons[i];
        if (p->texture != q->texture || p->back != q->back || p->corners != q->corners || memcmp(p->vertex, q->vertex, sizeof p->vertex) != 0) return 0;
    }
    return 1;
}

/* 1 and the turn about y, in radians, that lays `a` on `b` */
static int turned(const Nfs2Shape *a, const Nfs2Shape *b, double *angle)
{
    if (!same_pictures(a, b)) return 0;
    int far = -1;
    double reach = 0.25;   /* (0.5 m)^2: nearer the axis a vertex tells no direction */
    for (int v = 0; v < a->vertex_count; ++v) {
        const double r = (double)a->vertices[v][0] * a->vertices[v][0] + (double)a->vertices[v][2] * a->vertices[v][2];
        if (r > reach) reach = r, far = v;
    }
    *angle = far < 0 ? 0.0 : atan2(b->vertices[far][0], b->vertices[far][2]) - atan2(a->vertices[far][0], a->vertices[far][2]);
    const double c = cos(*angle), s = sin(*angle);
    for (int v = 0; v < a->vertex_count; ++v) {
        const double x = a->vertices[v][0], y = a->vertices[v][1], z = a->vertices[v][2];
        const double dx = x * c + z * s - b->vertices[v][0], dy = y - b->vertices[v][1], dz = z * c - x * s - b->vertices[v][2];
        if (dx * dx + dy * dy + dz * dz > SAME_WITHIN_M * SAME_WITHIN_M) return 0;
    }
    return 1;
}

static int is_billboard(const Nfs2Shape *s)
{
    if (s->polygon_count != 1) return 0;
    const uint16_t *q = s->polygons[0].vertex;
    double u[3], w[3];
    for (int k = 0; k < 3; ++k) {   /* the diagonals: the normal of a quadrilateral, or of a triangle said as one */
        u[k] = (double)s->vertices[q[2]][k] - s->vertices[q[0]][k];
        w[k] = (double)s->vertices[q[3]][k] - s->vertices[q[1]][k];
    }
    const double n[3] = { u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0] };
    const double length = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    return length > 0 && fabs(n[1]) < UPRIGHT * length;
}

/* the largest of the shape's three extents */
static double size_of(const Nfs2Shape *s)
{
    double most = 0;
    for (int k = 0; k < 3 && s->vertex_count > 0; ++k) {
        double low = s->vertices[0][k], high = low;
        for (int v = 1; v < s->vertex_count; ++v) {
            if (s->vertices[v][k] < low) low = s->vertices[v][k];
            if (s->vertices[v][k] > high) high = s->vertices[v][k];
        }
        if (high - low > most) most = high - low;
    }
    return most;
}

static int nearest(const double (*road)[3], int count, const double *at, double *distance)
{
    int best = 0;
    double least = -1;
    for (int i = 0; i < count; ++i) {
        const double dx = road[i][0] - at[0], dz = road[i][2] - at[2], d = dx * dx + dz * dz;
        if (least < 0 || d < least) least = d, best = i;
    }
    *distance = sqrt(least);
    return best;
}

typedef struct {
    Nfs2Kind kind;
    int found;   /* its place among the kinds as met: the tie's order */
} Met;

static int more_seen(const void *a, const void *b)
{
    const Met *x = a, *y = b;
    if (x->kind.weight != y->kind.weight) return x->kind.weight < y->kind.weight ? 1 : -1;
    return x->found - y->found;
}

int nfs2_pick(const Nfs2Objects *objects, const double (*road)[3], int road_count, int max_models, int max_billboards, Nfs2Pick *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    if (road_count <= 0) return exchange_fail(err, "no road to place the objects by"), 0;
    const size_t n = (size_t)objects->placement_count + 1;
    Met *met = malloc(n * sizeof *met);
    Nfs2Chosen *chosen = malloc(n * sizeof *chosen);
    int *place = malloc(n * sizeof *place);   /* a met kind's place among the kept, -1 dropped */
    out->kinds = malloc(n * sizeof *out->kinds);
    if (met == NULL || chosen == NULL || place == NULL || out->kinds == NULL) {
        free(met), free(chosen), free(place);
        nfs2_pick_free(out);
        return exchange_fail(err, "out of memory"), 0;
    }
    int kinds = 0, count = 0;
    for (int i = 0; i < objects->placement_count; ++i) {
        const Nfs2Placement *at = &objects->placements[i];
        const Nfs2Shape *shape = &objects->shapes[at->shape];
        if (shape->polygon_count == 0) continue;
        int k = 0;
        double angle = 0;
        while (k < kinds && !turned(&objects->shapes[met[k].kind.shape], shape, &angle)) ++k;
        if (k == kinds) {
            met[kinds] = (Met){ { at->shape, is_billboard(shape), 0 }, kinds };
            ++kinds, angle = 0;
        }
        double distance;
        const int node = nearest(road, road_count, at->position, &distance);
        met[k].kind.weight += size_of(shape) / (distance > 1 ? distance : 1);
        chosen[count++] = (Nfs2Chosen){ i, k, node, (int)lround(angle / (2 * PI) * 256) & 255 };
    }
    qsort(met, (size_t)kinds, sizeof *met, more_seen);
    int models = 0, billboards = 0;
    for (int i = 0; i < kinds; ++i) {
        int *taken = met[i].kind.billboard ? &billboards : &models;
        const int keep = out->kind_count < TRACK_SCENERY_PICTURES_MAX && *taken < (met[i].kind.billboard ? max_billboards : max_models);
        place[met[i].found] = keep ? out->kind_count : -1;
        if (keep) out->kinds[out->kind_count++] = met[i].kind, ++*taken;
    }
    for (int i = 0; i < count; ++i)
        if (place[chosen[i].kind] >= 0) {
            chosen[out->chosen_count] = chosen[i];
            chosen[out->chosen_count++].kind = place[chosen[i].kind];
        }
    out->chosen = chosen;
    free(met), free(place);
    return 1;
}

void nfs2_pick_free(Nfs2Pick *p)
{
    free(p->kinds);
    free(p->chosen);
    memset(p, 0, sizeof *p);
}

#include "formats/nfs2_place.h"

#include "formats/nfs2_pick.h"
#include "formats/obj_read.h"
#include "formats/track_object.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { PILLAR_GAP_NODES = 12 };   /* EMPIRE's stand about six nodes apart */
#define PILLAR_TALL_M 4.0
#define PILLAR_THICK_M 1.5
#define PILLAR_SUNK_M 2.0


/* a picture halved (each pixel the mean of four, see-through where most of them are) */
static uint8_t *halved(const uint8_t *rgba, uint32_t width, uint32_t height, uint32_t out_width, uint32_t out_height)
{
    uint8_t *out = malloc(4u * out_width * out_height);
    if (out == NULL) return NULL;
    for (uint32_t y = 0; y < out_height; ++y)
        for (uint32_t x = 0; x < out_width; ++x) {
            unsigned sum[3] = { 0, 0, 0 }, seen = 0;
            for (int k = 0; k < 4; ++k) {
                const uint32_t px = 2 * x + (k & 1) < width ? 2 * x + (k & 1) : width - 1, py = 2 * y + (k >> 1) < height ? 2 * y + (k >> 1) : height - 1;
                const uint8_t *p = rgba + 4u * (py * width + px);
                if (p[3] == 0) continue;
                for (int c = 0; c < 3; ++c) sum[c] += p[c];
                ++seen;
            }
            uint8_t *q = out + 4u * (y * out_width + x);
            for (int c = 0; c < 3; ++c) q[c] = (uint8_t)(seen ? sum[c] / seen : 0);
            q[3] = seen >= 2 ? 255 : 0;
        }
    return out;
}

int nfs2_shrink(FamPicture *p, uint32_t side, uint8_t **owned)
{
    while (p->width > side || p->height > side) {
        const uint32_t width = p->width > 1 ? p->width / 2 : 1, height = p->height > 1 ? p->height / 2 : 1;
        uint8_t *smaller = halved(p->rgba, p->width, p->height, width, height);
        if (smaller == NULL) return 0;
        free(*owned);
        *owned = smaller;
        *p = (FamPicture){ width, height, smaller };
    }
    return 1;
}

int nfs2_twin(FamPicture *p, int right, uint8_t **owned)
{
    const uint32_t width = p->width, height = p->height;
    uint8_t *out = malloc(8u * width * height);
    if (out == NULL) return 0;
    for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < 2 * width; ++x) {
            const uint32_t half = x < width ? x : 2 * width - 1 - x;
            memcpy(out + 4u * (y * 2 * width + x), p->rgba + 4u * (y * width + (right ? half : width - 1 - half)), 4);
        }
    free(*owned);
    *owned = out;
    *p = (FamPicture){ 2 * width, height, out };
    return 1;
}

typedef struct {
    ObjModel obj;
    FamPicture pictures[256];
    uint8_t *owned[256];
    unsigned textures[256];
} Model;

/* the material of texture `index`, -1 when it has no picture */
static int material_of(Model *m, unsigned index, Nfs2Texture texture, void *context)
{
    for (uint32_t i = 0; i < m->obj.material_count; ++i)
        if (m->textures[i] == index) return (int)i;
    const uint32_t i = m->obj.material_count;
    if (i == 256 || !texture(context, index, &m->pictures[i]) || !nfs2_shrink(&m->pictures[i], NFS2_OBJECT_PICTURE_SIDE, &m->owned[i])) return -1;
    m->textures[i] = index;
    ++m->obj.material_count;
    return (int)i;
}

/* a face on the polygon's distinct corners; `back`: from behind */
static void add_face(Model *m, const Nfs2Polygon *p, int material, int back)
{
    /* seen from its front a polygon's corners run counter-clockwise from the top right; its back reads the same way from behind */
    static const int32_t FRONT[4] = { 1, 0, 3, 2 }, BACK[4] = { 0, 1, 2, 3 };
    ObjModel *o = &m->obj;
    ObjFace *f = &o->faces[o->face_count];
    *f = (ObjFace){ o->corner_count, 0, material, 0, o->face_count + 1 };
    for (int k = 0; k < 4; ++k) {
        const int c = back ? 3 - k : k;
        int said = 0;
        for (uint32_t j = f->first; j < o->corner_count; ++j) said |= o->corner_vertex[j] == p->vertex[c];
        if (said) continue;
        o->corner_vertex[o->corner_count] = p->vertex[c];
        o->corner_uv[o->corner_count++] = p->corners != 0 && (!back || p->back == p->texture) ? (p->corners >> 2 * c) & 3 : back ? BACK[c] : FRONT[c];
        ++f->corners;
    }
    if (f->corners >= 3) ++o->face_count;
    else o->corner_count = f->first;
}

int nfs2_object_pair(const Nfs2Shape *shape, Nfs2Texture texture, void *context, uint8_t **pair, size_t *len, ExchangeError *err)
{
    /* a picture's corners: bottom left, bottom right, top right, top left */
    static const ObjVec2 CORNERS[4] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 } };
    *pair = NULL, *len = 0;
    const size_t faces = 2u * (size_t)shape->polygon_count + 1;
    Model *m = calloc(1, sizeof *m);
    int ok = m != NULL;
    if (ok) {
        m->obj.vertices = malloc(((size_t)shape->vertex_count + 1) * sizeof *m->obj.vertices);
        m->obj.faces = malloc(faces * sizeof *m->obj.faces);
        m->obj.corner_vertex = malloc(4 * faces * sizeof *m->obj.corner_vertex);
        m->obj.corner_uv = malloc(4 * faces * sizeof *m->obj.corner_uv);
        m->obj.materials = calloc(256, sizeof *m->obj.materials);
        ok = m->obj.vertices && m->obj.faces && m->obj.corner_vertex && m->obj.corner_uv && m->obj.materials;
    }
    if (!ok) exchange_fail(err, "out of memory");
    if (ok) {
        m->obj.uvs = (ObjVec2 *)CORNERS, m->obj.uv_count = 4;
        for (int v = 0; v < shape->vertex_count; ++v)   /* an OBJ's forward is -z */
            m->obj.vertices[v] = (ObjVec3){ shape->vertices[v][0], shape->vertices[v][1], -shape->vertices[v][2] };
        m->obj.vertex_count = (uint32_t)shape->vertex_count;
        for (int i = 0; i < shape->polygon_count; ++i) {
            const Nfs2Polygon *p = &shape->polygons[i];
            int material = material_of(m, p->texture, texture, context);
            if (material >= 0) add_face(m, p, material, 0);
            if (p->back == NFS2_NO_BACK) continue;
            material = material_of(m, p->back, texture, context);
            if (material >= 0) add_face(m, p, material, 1);
        }
        ok = track_object_build(&m->obj, m->pictures, pair, len, err);
    }
    if (m != NULL) {
        for (int i = 0; i < 256; ++i) free(m->owned[i]);
        free(m->obj.vertices), free(m->obj.faces), free(m->obj.corner_vertex), free(m->obj.corner_uv), free(m->obj.materials);
        free(m);
    }
    return ok;
}

void nfs2_shape_turn(Nfs2Shape *shape, double degrees)
{
    const double a = degrees * 3.14159265358979323846 / 180, c = cos(a), s = sin(a);
    for (int v = 0; v < shape->vertex_count; ++v) {
        const double x = shape->vertices[v][0], z = shape->vertices[v][2];
        shape->vertices[v][0] = (float)(x * c + z * s), shape->vertices[v][2] = (float)(z * c - x * s);
    }
}

typedef struct { double side, height; } Seen;

/* a point beside the road: how far right of the nearest node's middle, and over it */
static Seen seen_from_road(const Nfs2Node *road, int count, double x, double y, double z, const Nfs2Node **at)
{
    int best = 0;
    double least = -1;
    for (int i = 0; i < count; ++i) {
        const double dx = x - road[i].at[0], dz = z - road[i].at[2], d = dx * dx + dz * dz;
        if (least < 0 || d < least) least = d, best = i;
    }
    *at = &road[best];
    return (Seen){ (x - road[best].at[0]) * road[best].right[0] + (z - road[best].at[2]) * road[best].right[1], y - road[best].at[1] };
}

/* whether `b` goes round the places of `a`'s four corners the other way; each face may have vertices of its own there */
static int turned_against(float (*at)[3], const uint16_t a[4], const uint16_t b[4])
{
#define SAME(i, k) (memcmp(at[b[i]], at[a[k]], sizeof at[0]) == 0)
    for (int j = 0; j < 4; ++j)
        if (SAME(j, 0) && SAME((j + 3) % 4, 1) && SAME((j + 2) % 4, 2) && SAME((j + 1) % 4, 3)) return 1;
#undef SAME
    return 0;
}

/* `b`'s corners become `a`'s vertices at the same places. The game draws a polygon from both sides when another shares none of one of its edges: the two
 * faces of a board must be one closed board, or the one listed last shows from both sides */
static void weld(float (*at)[3], const uint16_t a[4], uint16_t b[4])
{
    for (int j = 0; j < 4; ++j)
        for (int k = 0; k < 4; ++k)
            if (memcmp(at[b[j]], at[a[k]], sizeof at[0]) == 0) {
                b[j] = a[k];
                break;
            }
}

void nfs2_one_sided_twins(Nfs2Objects *objects)
{
    for (int s = 0; s < objects->shape_count; ++s) {
        Nfs2Polygon *p = objects->shapes[s].polygons;
        for (int i = 0; i < objects->shapes[s].polygon_count; ++i)
            for (int k = i + 1; k < objects->shapes[s].polygon_count; ++k)
                if (turned_against(objects->shapes[s].vertices, p[i].vertex, p[k].vertex)) {
                    p[i].back = p[k].back = NFS2_NO_BACK;
                    weld(objects->shapes[s].vertices, p[i].vertex, p[k].vertex);
                }
    }
}

void nfs2_narrow(Nfs2Node *road, int count, double by_m)
{
    for (int i = 0; i < count; ++i) road[i].left_m -= by_m, road[i].right_m -= by_m;
}

int nfs2_on_road(const Nfs2Shape *shape, const double *position, const Nfs2Node *road, int count, double under_m)
{
    if (count > 0 && shape->polygon_count > 1 && nfs2_is_billboard(shape)) {   /* a tree: its leaves may hang over the road */
        const int trunk = nfs2_trunk(shape);
        double x = position[0], z = position[2];
        if (trunk >= 0) x += shape->vertices[trunk][0], z += shape->vertices[trunk][2];
        else
            for (int v = 0; v < shape->vertex_count; ++v) x += shape->vertices[v][0] / shape->vertex_count, z += shape->vertices[v][2] / shape->vertex_count;
        const Nfs2Node *node;
        const Seen s = seen_from_road(road, count, x, position[1], z, &node);
        return s.side > -node->left_m && s.side < node->right_m;
    }
    for (int i = 0; count > 0 && i < shape->polygon_count; ++i) {
        double left = 0, right = 0, low = 0, left_edge = 0, right_edge = 0;
        for (int k = 0; k < 4; ++k) {
            const float *v = shape->vertices[shape->polygons[i].vertex[k]];
            const Nfs2Node *node;
            const Seen s = seen_from_road(road, count, position[0] + v[0], position[1] + v[1], position[2] + v[2], &node);
            if (k == 0 || s.side < left) left = s.side, left_edge = node->left_m;
            if (k == 0 || s.side > right) right = s.side, right_edge = node->right_m;
            if (k == 0 || s.height < low) low = s.height;
        }
        if (low < under_m && right > -left_edge && left < right_edge) return 1;
    }
    return 0;
}

int nfs2_on_median(const Nfs2Shape *shape, const double *position, const Nfs2Node *road, int count, double half_m)
{
    double low = 0;
    for (int v = 0; count > 0 && v < shape->vertex_count; ++v) {
        const float *at = shape->vertices[v];
        const Nfs2Node *node;
        const Seen s = seen_from_road(road, count, position[0] + at[0], position[1] + at[1], position[2] + at[2], &node);
        if (fabs(s.side) > half_m) return 0;
        if (v == 0 || s.height < low) low = s.height;
    }
    return count > 0 && shape->vertex_count > 0 && low < 1;
}

int nfs2_pillar(const Nfs2Shape *shape, const double *position, const Nfs2Node *road, int count, double half_m, Nfs2Pillar *out)
{
    if (!nfs2_on_median(shape, position, road, count, half_m)) return 0;
    double low = 0, high = 0, bottom = 0, top = 0;
    int node = 0;
    for (int v = 0; v < shape->vertex_count; ++v) {
        const float *at = shape->vertices[v];
        const Nfs2Node *near;
        const Seen s = seen_from_road(road, count, position[0] + at[0], position[1] + at[1], position[2] + at[2], &near);
        if (v == 0 || s.side < low) low = s.side;
        if (v == 0 || s.side > high) high = s.side;
        if (v == 0 || s.height < bottom) bottom = s.height, node = (int)(near - road);
        if (v == 0 || s.height > top) top = s.height;
    }
    /* a bridge's leg reaches far under the road, a post or a barrel is no pillar */
    if (bottom < -PILLAR_SUNK_M || top < PILLAR_TALL_M || high - low < PILLAR_THICK_M) return 0;
    *out = (Nfs2Pillar){ node, low, high };
    return 1;
}

static int by_node(const void *a, const void *b) { return ((const Nfs2Pillar *)a)->node - ((const Nfs2Pillar *)b)->node; }

/* `m` metres in eighths, rounded up, a byte */
static unsigned eighths(double m) { return m <= 0 ? 0 : m * 8 >= 255 ? 255 : (unsigned)ceil(m * 8 - 1e-6); }

void nfs2_median_strip(Nfs2Pillar *pillars, int n, uint16_t *strip, int count)
{
    qsort(pillars, (size_t)n, sizeof *pillars, by_node);
    for (int first = 0, last = 0; first < n; first = last + 1) {
        unsigned left = 0, right = 0;
        for (last = first; last + 1 < n && pillars[last + 1].node - pillars[last].node <= PILLAR_GAP_NODES; ++last) {}
        for (int i = first; i <= last; ++i) {
            const unsigned l = eighths(-pillars[i].low), r = eighths(pillars[i].high);
            if (l > left) left = l;
            if (r > right) right = r;
        }
        for (int node = pillars[first].node - 1; node <= pillars[last].node + 1; ++node)
            strip[(node % count + count) % count] = (uint16_t)(left | right << 8);
    }
}

int nfs2_is_kerb(const uint8_t *rgba, uint32_t width, uint32_t height)
{
    uint32_t reds = 0, pales = 0, changes = 0;
    /* down each column, not by row averages: a stripe lying askew in the picture still follows the other one down it */
    for (uint32_t x = 0; x < width; ++x) {
        int last = 0;
        for (uint32_t y = 0; y < height; ++y) {
            const uint8_t *p = rgba + 4 * ((size_t)y * width + x);
            const unsigned r = p[0], g = p[1], b = p[2];
            const int px = r >= 40 && 2 * g < r && 2 * b < r ? 1 : g >= 70 && 4 * g >= 3 * r && 2 * b >= r ? 2 : 0;
            if (px == 0) continue;   /* the blur between two stripes */
            reds += px == 1, pales += px == 2, changes += last != 0 && px != last;
            last = px;
        }
    }
    const uint32_t pixels = width * height;
    return 4 * reds >= pixels && 4 * pales >= pixels && changes >= 3 * width;
}

int nfs2_stays(const Nfs2Shape *shape, int anchor, const double *position, const Nfs2Node *road, int count, double median_m, double under_m, int cliffs)
{
    if (anchor > 0 || !nfs2_on_road(shape, position, road, count, under_m) || (median_m > 0 && nfs2_on_median(shape, position, road, count, median_m))) return 1;
    if (!cliffs || nfs2_is_billboard(shape)) return 0;
    int over = 0;
    for (int i = 0; i < shape->polygon_count; ++i) {
        const Nfs2Shape face = { shape->vertices, shape->polygons + i, shape->vertex_count, 1 };
        over += nfs2_on_road(&face, position, road, count, under_m);
    }
    return 4 * over <= shape->polygon_count;
}

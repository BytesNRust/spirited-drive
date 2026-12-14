/* See track_object.h. The CD's objects (every one of them): the header word at 0x08 is 700, one group "NON-SORT" of every polygon, no
 * parts, points or labels, and polygon byte 3 is 2 on most. */
#include "formats/track_object.h"

#include "formats/mesh_build.h"
#include "formats/shpi_build.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MESH_WORD_08 = 700, PALETTE_TYPE = 0x22, BITMAP_TYPE = 0x7b, OBJECT_PALETTE_HEIGHT = 3,
    /* polygon byte 0: textured, the see-through mode; byte 1: mapped with its own uvs; byte 3 */
    FLAG_TEXTURED = 0x80, FLAG_SEE_THROUGH = 0x08, BYTE1_UV = 0x10, BYTE3 = 2,
    TABLE_HEAD = 8, TABLE_ENTRY = 4, PAIR_CHILDREN = 2
};

typedef struct {
    const ObjModel *obj;
    const FamPicture *pictures;
    MeshDesc mesh;
    uint32_t material[MESH_MAX_TEXTURES];   /* the material of each texture */
    int see_through[MESH_MAX_TEXTURES];
} Build;

static int has_gaps(const FamPicture *p)
{
    for (size_t i = 0; i < (size_t)p->width * p->height; i++)
        if (p->rgba[4 * i + 3] < FAM_SEEN_ALPHA) return 1;
    return 0;
}

/* the texture showing `material`, added when new; -1 with why */
static int texture_of(Build *b, int32_t material, uint32_t line, ExchangeError *err)
{
    if (material < 0 || b->pictures[material].rgba == NULL)
        return exchange_fail(err, "the face at line %u has no material with a picture (map_Kd)", line), -1;
    MeshDesc *m = &b->mesh;
    for (uint32_t i = 0; i < m->texture_count; i++)
        if (b->material[i] == (uint32_t)material) return (int)i;
    const FamPicture *p = &b->pictures[material];
    const char *name = b->obj->materials[material].name;
    if (p->width == 0 || p->height == 0 || p->width > TRACK_OBJECT_MAX_SIDE || p->height > TRACK_OBJECT_MAX_SIDE)
        return exchange_fail(err, "the picture of '%s' is %ux%u: a side is 1 to %d", name, p->width, p->height, TRACK_OBJECT_MAX_SIDE), -1;
    if (m->texture_count == MESH_MAX_TEXTURES) return exchange_fail(err, "more than %d pictures", MESH_MAX_TEXTURES), -1;
    const uint32_t i = m->texture_count++;
    char entry[8];
    snprintf(entry, sizeof entry, "o%03u", i);
    memcpy(m->textures[i].name, entry, sizeof m->textures[i].name);
    b->material[i] = (uint32_t)material;
    b->see_through[i] = has_gaps(p);
    return (int)i;
}

/* the uv in texels, counted from the top, kept inside the picture */
static uint32_t add_uv(Build *b, const FamPicture *p, ObjVec2 uv)
{
    const double u = fmin(fmax(uv.u * p->width, 0), p->width), v = fmin(fmax((1 - uv.v) * p->height, 0), p->height);
    b->mesh.uvs[b->mesh.uv_count] = (MeshUv){ (int32_t)lround(u), (int32_t)lround(v) };
    return b->mesh.uv_count++;
}

/* one polygon on the `n` (3 or 4) corners `c` of face `f` */
static int add_polygon(Build *b, const ObjFace *f, const uint32_t *c, int n, ExchangeError *err)
{
    const ObjModel *obj = b->obj;
    MeshDesc *m = &b->mesh;
    if (m->polygon_count == TRACK_OBJECT_MAX_POLYGONS) return exchange_fail(err, "more than %d polygons", TRACK_OBJECT_MAX_POLYGONS), 0;
    for (int k = 0; k < n; k++)
        if (obj->corner_uv[f->first + c[k]] < 0) return exchange_fail(err, "the face at line %u has no texture coordinates", f->line), 0;
    const int t = texture_of(b, f->material, f->line, err);
    if (t < 0) return 0;
    MeshDescPolygon p = { .flags = (uint8_t)(FLAG_TEXTURED | n | (b->see_through[t] ? FLAG_SEE_THROUGH : 0)), .unknown_1 = BYTE1_UV,
                          .texture = (uint8_t)t, .unknown_3 = BYTE3, .has_uv = 1 };
    /* mirroring z turns the OBJ's counter-clockwise corners clockwise, as a face without the reversed bit lists them: the order stays */
    for (int k = 0; k < n; k++) {
        p.vertex[k] = obj->corner_vertex[f->first + c[k]];
        p.uv[k] = add_uv(b, &b->pictures[f->material], obj->uvs[obj->corner_uv[f->first + c[k]]]);
    }
    m->polygons[m->polygon_count++] = p;
    return 1;
}

static int add_face(Build *b, const ObjFace *f, ExchangeError *err)
{
    if (f->corners <= 4) {
        const uint32_t c[4] = { 0, 1, 2, 3 };
        return add_polygon(b, f, c, (int)f->corners, err);
    }
    for (uint32_t k = 1; k + 1 < f->corners; k++) {
        const uint32_t c[3] = { 0, k, k + 1 };
        if (!add_polygon(b, f, c, 3, err)) return 0;
    }
    return 1;
}

static int add_vertices(Build *b, ExchangeError *err)
{
    const ObjModel *obj = b->obj;
    for (uint32_t i = 0; i < obj->vertex_count; i++) {
        const ObjVec3 v = obj->vertices[i];
        if (!(fabs(v.x) <= TRACK_OBJECT_MAX_REACH && fabs(v.y) <= TRACK_OBJECT_MAX_REACH && fabs(v.z) <= TRACK_OBJECT_MAX_REACH))
            return exchange_fail(err, "vertex %u is more than %d m from the object's origin", i + 1, TRACK_OBJECT_MAX_REACH), 0;
        b->mesh.vertices[i] = (MeshVertex){ (int32_t)lround(v.x * TRACK_OBJECT_UNITS_PER_METRE), (int32_t)lround(v.y * TRACK_OBJECT_UNITS_PER_METRE),
                                            (int32_t)lround(-v.z * TRACK_OBJECT_UNITS_PER_METRE) };
    }
    b->mesh.vertex_count = b->mesh.real_vertices = obj->vertex_count;
    return 1;
}

static int describe(Build *b, ExchangeError *err)
{
    const ObjModel *obj = b->obj;
    MeshDesc *m = &b->mesh;
    if (obj->face_count == 0) return exchange_fail(err, "the OBJ has no face"), 0;
    m->unknown_08 = MESH_WORD_08;
    memcpy(m->name, "_PROP", 5);
    m->vertices = calloc(obj->vertex_count ? obj->vertex_count : 1, sizeof *m->vertices);
    m->uvs = calloc(TRACK_OBJECT_MAX_POLYGONS * 4, sizeof *m->uvs);
    m->polygons = calloc(TRACK_OBJECT_MAX_POLYGONS, sizeof *m->polygons);
    m->textures = calloc(MESH_MAX_TEXTURES, sizeof *m->textures);
    m->groups = calloc(1, sizeof *m->groups);
    if (!m->vertices || !m->uvs || !m->polygons || !m->textures || !m->groups) return exchange_fail(err, "out of memory"), 0;
    if (!add_vertices(b, err)) return 0;
    for (uint32_t i = 0; i < obj->face_count; i++)
        if (!add_face(b, &obj->faces[i], err)) return 0;
    memcpy(m->groups[0].name, "NON-SORT", 8);
    m->group_count = 1;
    if ((m->groups[0].polygons = calloc(m->polygon_count, sizeof *m->groups[0].polygons)) == NULL) return exchange_fail(err, "out of memory"), 0;
    for (uint32_t i = 0; i < m->polygon_count; i++) m->groups[0].polygons[i] = i;
    m->groups[0].count = m->polygon_count;
    return 1;
}

/* the bank: the palette of every picture used, then a bitmap a texture */
static int bank_build(const Build *b, uint8_t **out, size_t *len, ExchangeError *err)
{
    const uint32_t n = b->mesh.texture_count;
    uint8_t palette6[FAM_PALETTE_BYTES];
    FamPicture *used = calloc(n, sizeof *used);
    ShpiDescEntry *e = calloc(n + 1u, sizeof *e);
    uint8_t **pixels = calloc(n, sizeof *pixels);
    int ok = used != NULL && e != NULL && pixels != NULL;
    for (uint32_t i = 0; ok && i < n; i++) used[i] = b->pictures[b->material[i]];
    ok = ok && fam_palette_make(used, n, palette6);
    for (uint32_t i = 0; ok && i < n; i++) ok = (pixels[i] = fam_indices(&used[i], palette6)) != NULL;
    if (ok) {
        e[0] = (ShpiDescEntry){ .type = PALETTE_TYPE, .width = FAM_PALETTE_COLOURS, .height = OBJECT_PALETTE_HEIGHT,
                                .misc = { FAM_PALETTE_COLOURS, 0, 0, 0 }, .data = palette6, .block_size = SHPI_BLOCK_AUTO };
        memcpy(e[0].name, "!PAL", 4);
        for (uint32_t i = 0; i < n; i++) {
            e[i + 1] = (ShpiDescEntry){ .type = BITMAP_TYPE, .width = (uint16_t)used[i].width, .height = (uint16_t)used[i].height,
                                        .data = pixels[i], .block_size = SHPI_BLOCK_AUTO, .dir_index = i + 1 };
            memcpy(e[i + 1].name, b->mesh.textures[i].name, 4);
        }
        ok = shpi_build(e, n + 1u, out, len, err);
    } else {
        exchange_fail(err, "out of memory");
    }
    for (uint32_t i = 0; pixels != NULL && i < n; i++) free(pixels[i]);
    free(pixels), free(e), free(used);
    return ok;
}

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

/* "wwww" of the mesh and the bank, each padded to 4 bytes */
static int pair_of(const uint8_t *mesh, size_t mesh_len, const uint8_t *bank, size_t bank_len, uint8_t **out, size_t *out_len, ExchangeError *err)
{
    const size_t head = TABLE_HEAD + TABLE_ENTRY * PAIR_CHILDREN, first = (mesh_len + 3u) & ~(size_t)3u, total = head + first + ((bank_len + 3u) & ~(size_t)3u);
    uint8_t *p = calloc(total, 1);
    if (p == NULL) return exchange_fail(err, "out of memory"), 0;
    memcpy(p, "wwww", 4), put32(p + 4, PAIR_CHILDREN);
    put32(p + TABLE_HEAD, (uint32_t)head), put32(p + TABLE_HEAD + TABLE_ENTRY, (uint32_t)(head + first));
    memcpy(p + head, mesh, mesh_len), memcpy(p + head + first, bank, bank_len);
    *out = p, *out_len = total;
    return 1;
}

int track_object_build(const ObjModel *obj, const FamPicture *pictures, uint8_t **pair, size_t *len, ExchangeError *err)
{
    *pair = NULL, *len = 0;
    Build *b = calloc(1, sizeof *b);
    if (b == NULL) return exchange_fail(err, "out of memory"), 0;
    b->obj = obj, b->pictures = pictures;
    uint8_t *mesh = NULL, *bank = NULL;
    size_t mesh_len = 0, bank_len = 0;
    const int ok = describe(b, err) && mesh_build(&b->mesh, &mesh, &mesh_len, err) && bank_build(b, &bank, &bank_len, err) &&
                   pair_of(mesh, mesh_len, bank, bank_len, pair, len, err);
    free(mesh), free(bank);
    mesh_desc_free(&b->mesh);
    free(b);
    return ok;
}

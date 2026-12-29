/* See track_kit_object.h. */
#include "studio/track_kit_object.h"

#include "formats/chunk.h"
#include "formats/fam_build.h"
#include "formats/track_kit_paths.h"
#include "formats/track_object.h"
#include "formats/tri.h"
#include "formats/tri_exchange.h"
#include "studio/car_import.h"
#include "studio/fam_command.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MODEL_TYPE = 1, ROOT_CHILDREN = 4 };

/* what the CD's model descriptors hold after the two object numbers (flags 0, type 1) */
static const uint8_t DESCRIPTOR_TAIL[TRI_DESCRIPTOR_SIZE - 4] = { 0x00, 0x80, 0x01, 0x00, 0x00, 0x80, 0x01, 0x00, 0x00, 0x00, 0x03, 0x00 };

static void object_rel(char *out, size_t cap, int stage, int k) { snprintf(out, cap, "stage%d/objects/%02d.pair", stage, k); }

static int object_count(const char *kit, int stage)
{
    char rel[64], path[PATH_MAX];
    int k = 0;
    for (;; k++) {
        object_rel(rel, sizeof rel, stage, k);
        if (!fsio_find_ci(kit, rel, path, sizeof path)) return k;
    }
}

/* `*fam` with `pair` after its objects; the error names `what` */
static int append(uint8_t **fam, size_t *len, const uint8_t *pair, size_t pair_len, const char *what, ExchangeError *err)
{
    uint8_t *out = NULL;
    size_t out_len = 0;
    if (!fam_object_add(*fam, *len, pair, pair_len, &out, &out_len, err)) {
        char why[sizeof err->message];
        snprintf(why, sizeof why, "%s", err->message);
        exchange_fail(err, "%s: %s", what, why);
        return 0;
    }
    free(*fam);
    *fam = out, *len = out_len;
    return 1;
}

/* the stage's first `n` objects (all of them when it has fewer) appended, but those of the bits in `skip` */
static int append_first(const char *kit, int stage, int n, uint64_t skip, uint8_t **fam, size_t *len, ExchangeError *err)
{
    char rel[64], path[PATH_MAX];
    for (int k = 0; k < n; k++) {
        if (k < 64 && (skip >> k & 1) != 0) continue;
        object_rel(rel, sizeof rel, stage, k);
        if (!fsio_find_ci(kit, rel, path, sizeof path)) return 1;
        size_t size = 0;
        uint8_t *pair = fsio_read_file(path, &size, err);
        const int ok = pair != NULL && append(fam, len, pair, size, rel, err);
        free(pair);
        if (!ok) return 0;
    }
    return 1;
}

int track_kit_objects_but(const char *kit, int stage, uint64_t skip, uint8_t **fam, size_t *len, ExchangeError *err)
{
    return append_first(kit, stage, INT_MAX, skip, fam, len, err);
}

/* the stage's objects a descriptor shows, and those before them: the last ones an Undo left with no descriptor are replaced by the next */
static int shown_count(const char *kit, int stage, const Tri *tri, uint32_t base_count)
{
    int n = 0;
    for (uint32_t d = 0; d < tri->descriptor_count; d++) {
        TriDescriptor desc;
        if (tri_descriptor(tri, d, &desc) == TRI_OK && desc.type == MODEL_TYPE && desc.model >= base_count && (int)(desc.model - base_count) >= n)
            n = (int)(desc.model - base_count) + 1;
    }
    const int there = object_count(kit, stage);
    return n < there ? n : there;
}

/* the objects in child 3 of an art file; 0 with why */
static int art_objects(const uint8_t *fam, size_t len, const char *what, uint32_t *count, ExchangeError *err)
{
    Chunk root, objects;
    if (chunk_open(&root, fam, len) != CHUNK_OK || root.count < ROOT_CHILDREN || chunk_child(&root, FAM_CHILD_OBJECTS, &objects) != CHUNK_OK)
        return exchange_fail(err, "%s is not a track's art file", what), 0;
    *count = objects.count;
    return 1;
}

int track_kit_objects_into(const char *kit, int stage, uint8_t **fam, size_t *len, ExchangeError *err)
{
    if (object_count(kit, stage) == 0) return 1;
    uint8_t *data = NULL;
    size_t size = 0;
    Tri tri;
    uint32_t base_count = 0;
    if (!art_objects(*fam, *len, "the stage's art", &base_count, err) || !track_kit_road(kit, stage, &data, &size, err)) return 0;
    int ok = tri_open(&tri, data, size) == TRI_OK;
    if (!ok) exchange_fail(err, "the road of stage %d cannot be read", stage);
    ok = ok && append_first(kit, stage, shown_count(kit, stage, &tri, base_count), 0, fam, len, err);
    free(data);
    return ok;
}

/* a path written in an MTL, from the MTL's folder */
static void beside(char *out, size_t cap, const char *dir, const char *name)
{
    if (name[0] == '/') snprintf(out, cap, "%s", name);
    else snprintf(out, cap, "%s/%s", dir, name);
}

/* the OBJ's pair, its pictures read */
static int pair_from(const char *obj_path, uint8_t **pair, size_t *len, ExchangeError *err)
{
    ObjModel model;
    memset(&model, 0, sizeof model);
    char mtl_dir[PATH_MAX], path[PATH_MAX];
    if (!obj_file_read(obj_path, &model, mtl_dir, sizeof mtl_dir, err)) return 0;
    const uint32_t n = model.material_count;
    FamPictureFile *files = calloc(n ? n : 1, sizeof *files);
    FamPicture *pics = calloc(n ? n : 1, sizeof *pics);
    int ok = files != NULL && pics != NULL;
    if (!ok) exchange_fail(err, "out of memory");
    for (uint32_t i = 0; ok && i < model.face_count; i++) {   /* only the pictures a face shows */
        const int32_t m = model.faces[i].material;
        if (m < 0 || pics[m].rgba != NULL || model.materials[m].texture[0] == '\0') continue;
        beside(path, sizeof path, mtl_dir, model.materials[m].texture);
        ok = fam_picture_load(path, &files[m], err);
        if (ok) pics[m] = files[m].pic;
    }
    ok = ok && track_object_build(&model, pics, pair, len, err);
    for (uint32_t i = 0; files != NULL && i < n; i++) fam_picture_free(&files[i]);
    free(files), free(pics);
    obj_free(&model);
    return ok;
}

/* the objects the CD's art has (every look of the stage the same), the stage's own that stay (`kept`), and whether each art file takes them and `pair` */
static int fits_the_art(const char *kit, int stage, const Tri *tri, const uint8_t *pair, size_t pair_len, int after, uint32_t *base_count, int *kept, ExchangeError *err)
{
    int seen = 0;
    for (int p = 0; p < TRACK_KIT_PART_COUNT; p++) {
        const TrackKitPart *part = &TRACK_KIT_PARTS[p];
        if (strncmp(part->kit, "art/", 4) != 0) continue;
        char rel[PATH_MAX], path[PATH_MAX];
        snprintf(rel, sizeof rel, "base/%d/%s", stage, part->base);
        if (!fsio_find_ci(kit, rel, path, sizeof path)) continue;
        size_t len = 0;
        uint8_t *fam = fsio_read_file(path, &len, err);
        if (fam == NULL) return 0;
        uint32_t count = 0;
        int ok = art_objects(fam, len, rel, &count, err);
        if (ok && seen && count != *base_count) ok = (exchange_fail(err, "the art files of the stage hold different numbers of objects (%s)", rel), 0);
        else if (ok) *base_count = count, seen = 1;
        if (ok) *kept = after ? object_count(kit, stage) : shown_count(kit, stage, tri, *base_count);
        ok = ok && append_first(kit, stage, *kept, 0, &fam, &len, err) && append(&fam, &len, pair, pair_len, part->kit, err);
        free(fam);
        if (!ok) return 0;
    }
    if (!seen) exchange_fail(err, "the project has no art of stage %d in base/", stage);
    return seen;
}

/* a descriptor no placed object uses and no added object holds, from the last one down; -1 when there is none */
static int free_descriptor(const Tri *tri, uint32_t base_count)
{
    for (int d = (int)tri->descriptor_count - 1; d >= 0; d--) {
        TriDescriptor desc;
        if (tri_descriptor(tri, (uint32_t)d, &desc) != TRI_OK || (desc.type == MODEL_TYPE && desc.model >= base_count)) continue;
        uint32_t i = 0;
        TriScenery s;
        while (i < tri->scenery_count && !(tri_scenery(tri, i, &s) == TRI_OK && s.descriptor == d)) i++;
        if (i == tri->scenery_count) return d;
    }
    return -1;
}

/* descriptor `d` of the road set to show object `id`, and the descriptors' table of the road with it (malloc'd) */
static uint8_t *table_with(uint8_t *data, size_t size, const Tri *tri, int d, uint32_t id, size_t *len, ExchangeError *err)
{
    uint8_t *r = data + tri->descriptors_offset + (size_t)d * TRI_DESCRIPTOR_SIZE;
    r[0] = 0, r[1] = MODEL_TYPE, r[2] = (uint8_t)id;
    r[3] = tri->descriptor_count > TRI_KINDS_NARROW ? (uint8_t)(id >> 8) : (uint8_t)id;
    memcpy(r + 4, DESCRIPTOR_TAIL, sizeof DESCRIPTOR_TAIL);
    FileSet tables;
    fileset_init(&tables);
    uint8_t *made = NULL;
    const SetFile *f = tri_export(data, size, &tables, err) ? fileset_find(&tables, "descriptors.tsv") : NULL;
    if (f != NULL && (made = malloc(f->size)) != NULL) memcpy(made, f->data, *len = f->size);
    fileset_free(&tables);
    return made;
}

/* the object's file, then the road's table: neither when one cannot be written */
static int keep(const char *kit, int stage, int k, const uint8_t *pair, size_t pair_len, const uint8_t *table, size_t table_len, ExchangeError *err)
{
    char rel[64], path[PATH_MAX], table_path[PATH_MAX];
    snprintf(rel, sizeof rel, "stage%d/road/descriptors.tsv", stage);
    if (!fsio_find_ci(kit, rel, table_path, sizeof table_path)) return exchange_fail(err, "the project has no %s", rel), 0;
    for (int i = object_count(kit, stage) - 1; i >= k; i--) {
        object_rel(rel, sizeof rel, stage, i);
        if (fsio_find_ci(kit, rel, path, sizeof path)) fsio_remove(path);
    }
    object_rel(rel, sizeof rel, stage, k);
    snprintf(path, sizeof path, "%s/%s", kit, rel);
    if (!fsio_write_file(path, pair, pair_len, 0, err)) return 0;
    if (fsio_write_atomic(table_path, table, table_len, err)) return 1;
    fsio_remove(path);
    return 0;
}

int track_kit_object_count(const char *dir, int stage) { return object_count(dir, stage); }

int track_kit_object_keep(const char *dir, int stage, const char *obj_path, const uint8_t *fam, size_t fam_len, int most, ExchangeError *err)
{
    const int k = object_count(dir, stage);
    if (k >= most) return exchange_fail(err, "the track already has %d 3D models, the most it takes", k), -1;
    uint8_t *pair = NULL, *made = NULL;
    size_t pair_len = 0, made_len = 0;
    char rel[64], path[PATH_MAX];
    object_rel(rel, sizeof rel, stage, k);
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    const int ok = pair_from(obj_path, &pair, &pair_len, err) && fam_object_add(fam, fam_len, pair, pair_len, &made, &made_len, err) &&
                   fsio_write_file(path, pair, pair_len, 0, err);
    free(pair), free(made);
    return ok ? k : -1;
}

static int add(const char *kit, int stage, const char *obj_path, int after, ExchangeError *err)
{
    uint8_t *data = NULL, *pair = NULL, *table = NULL;
    size_t size = 0, pair_len = 0, table_len = 0;
    uint32_t base_count = 0;
    Tri tri;
    int d = -1, kept = 0;
    if (!track_kit_road(kit, stage, &data, &size, err)) return -1;
    if (tri_open(&tri, data, size) != TRI_OK) exchange_fail(err, "the road of stage %d cannot be read", stage);
    else if (pair_from(obj_path, &pair, &pair_len, err) && fits_the_art(kit, stage, &tri, pair, pair_len, after, &base_count, &kept, err)) {
        d = free_descriptor(&tri, base_count);
        if (d < 0) exchange_fail(err, "every descriptor of the road is in use");
        else if (tri.descriptor_count <= TRI_KINDS_NARROW && base_count + (uint32_t)kept >= TRI_KINDS_NARROW)
            exchange_fail(err, "the road names at most %d objects", TRI_KINDS_NARROW), d = -1;
        else if ((table = table_with(data, size, &tri, d, base_count + (uint32_t)kept, &table_len, err)) == NULL ||
                 !keep(kit, stage, kept, pair, pair_len, table, table_len, err))
            d = -1;
    }
    free(data), free(pair), free(table);
    return d;
}

int track_kit_add_object(const char *kit, int stage, const char *obj_path, ExchangeError *err) { return add(kit, stage, obj_path, 0, err); }

int track_kit_add_object_after(const char *kit, int stage, const char *obj_path, ExchangeError *err) { return add(kit, stage, obj_path, 1, err); }

int track_kit_base_objects(const char *kit, int stage, uint32_t *count, ExchangeError *err)
{
    for (int p = 0; p < TRACK_KIT_PART_COUNT; p++) {
        const TrackKitPart *part = &TRACK_KIT_PARTS[p];
        if (strncmp(part->kit, "art/", 4) != 0) continue;
        char rel[PATH_MAX], path[PATH_MAX];
        snprintf(rel, sizeof rel, "base/%d/%s", stage, part->base);
        if (!fsio_find_ci(kit, rel, path, sizeof path)) continue;
        size_t len = 0;
        uint8_t *fam = fsio_read_file(path, &len, err);
        const int ok = fam != NULL && art_objects(fam, len, rel, count, err);
        free(fam);
        return ok;
    }
    return exchange_fail(err, "the project has no art of stage %d in base/", stage), 0;
}

int track_kit_take_out(const char *kit, int stage, int d, ExchangeError *err)
{
    uint8_t *data = NULL, *base = NULL;
    size_t size = 0, base_size = 0;
    uint32_t base_count = 0;
    Tri tri, was;
    TriDescriptor desc;
    char rel[64], path[PATH_MAX];
    if (!track_kit_base_objects(kit, stage, &base_count, err) || !track_kit_road(kit, stage, &data, &size, err)) return 0;
    int ok = tri_open(&tri, data, size) == TRI_OK;
    if (!ok) exchange_fail(err, "the road of stage %d cannot be read", stage);
    else if (d < 0 || tri_descriptor(&tri, (uint32_t)d, &desc) != TRI_OK || desc.type != MODEL_TYPE || desc.model < base_count)
        ok = (exchange_fail(err, "kind %d is not a model added to the track", d), 0);
    for (uint32_t i = 0; ok && i < tri.scenery_count; i++) {
        TriScenery s;
        if (tri_scenery(&tri, i, &s) == TRI_OK && s.descriptor == d) ok = (exchange_fail(err, "an object of the track is of kind %d: remove it first", d), 0);
    }
    if (ok) {
        snprintf(rel, sizeof rel, "base/%d/%s", stage, TRACK_KIT_PARTS[0].base);
        if (!fsio_find_ci(kit, rel, path, sizeof path)) ok = (exchange_fail(err, "the project has no %s", rel), 0);
        else ok = (base = fsio_read_file(path, &base_size, err)) != NULL;
    }
    if (ok && (tri_open(&was, base, base_size) != TRI_OK || (uint32_t)d >= was.descriptor_count)) ok = (exchange_fail(err, "%s does not name kind %d", rel, d), 0);
    if (ok) {
        memcpy(data + tri.descriptors_offset + (size_t)d * TRI_DESCRIPTOR_SIZE, base + was.descriptors_offset + (size_t)d * TRI_DESCRIPTOR_SIZE, TRI_DESCRIPTOR_SIZE);
        FileSet tables;
        fileset_init(&tables);
        const SetFile *made = tri_export(data, size, &tables, err) ? fileset_find(&tables, "descriptors.tsv") : NULL;
        snprintf(rel, sizeof rel, "stage%d/road/descriptors.tsv", stage);
        ok = made != NULL && fsio_find_ci(kit, rel, path, sizeof path) && fsio_write_atomic(path, made->data, made->size, err);
        fileset_free(&tables);
    }
    free(data), free(base);
    return ok;
}

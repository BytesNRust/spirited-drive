#include "kit_unsaved.h"
#include "kit_scenery.h"

#include "formats/tri_exchange.h"
#include "formats/track_scenery.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"
#include "studio/track_kit_object.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* a record's fields (tri_exchange.c's scenery table) */
enum { AT_NODE = 0, AT_ORIENTATION = 5, AT_FLAGS = 6, FLAG_BYTES = 4, AT_X = 10, AT_Y = 12, AT_Z = 14, OFFSET_PER_M = 256 };

static int get16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static void put16(uint8_t *p, int v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static int get_node(const uint8_t *r) { return (int)((uint32_t)r[0] | (uint32_t)r[1] << 8 | (uint32_t)r[2] << 16 | (uint32_t)r[3] << 24); }
static void put_node(uint8_t *r, int v) { for (int i = 0; i < 4; ++i) r[AT_NODE + i] = (uint8_t)((uint32_t)v >> (8 * i)); }

/* node `i`'s position, metres; a node past the road's end is its last */
static void node_at(const KitScenery *s, int i, double *x, double *y, double *z)
{
    TriNode n = { 0 };
    const int last = (int)s->view.node_count - 1;
    tri_node(&s->view, (uint32_t)(i < 0 ? 0 : i > last ? last : i), &n);
    *x = n.position.x / 65536.0, *y = n.position.y / 65536.0, *z = n.position.z / 65536.0;
}

int kit_scenery_item(const KitScenery *s, int i, KitSceneryItem *out)
{
    if (i < 0 || i >= s->count) return 0;
    const uint8_t *r = s->record[i];
    double x, y, z;
    out->node = get_node(r), out->descriptor = (int)tri_record_kind(r, s->view.descriptor_count), out->orientation = r[AT_ORIENTATION];
    node_at(s, out->node, &x, &y, &z);
    out->x = x + get16(r + AT_X) / (double)OFFSET_PER_M, out->z = z + get16(r + AT_Z) / (double)OFFSET_PER_M;
    out->height_m = get16(r + AT_Y) / (double)OFFSET_PER_M;
    return 1;
}

/* into the record: the node nearest (x, z) and the offset from it. 0 with `why` when that is too far from the road */
static int place(const KitScenery *s, uint8_t *r, double x, double z, char *why, size_t cap)
{
    int best = -1;
    double best_d = 0, bx = 0, bz = 0;
    for (int i = 0; i < (int)s->view.node_count; ++i) {
        double nx, ny, nz;
        node_at(s, i, &nx, &ny, &nz);
        const double d = (x - nx) * (x - nx) + (z - nz) * (z - nz);
        if (best < 0 || d < best_d) best = i, best_d = d, bx = nx, bz = nz;
    }
    if (best < 0 || best_d > (double)TRACK_SCENERY_SIDE_MAX_M * TRACK_SCENERY_SIDE_MAX_M) {
        snprintf(why, cap, "too far from the road: an object stands within %d m of it", TRACK_SCENERY_SIDE_MAX_M);
        return 0;
    }
    put_node(r, best);
    put16(r + AT_X, (int)lround((x - bx) * OFFSET_PER_M));
    put16(r + AT_Z, (int)lround((z - bz) * OFFSET_PER_M));
    return 1;
}

/* the terrain under the record, metres over its node */
static double ground_of(const KitScenery *s, const uint8_t *r)
{
    double x, y, z;
    node_at(s, get_node(r), &x, &y, &z);
    const double over = kit_road_ground(&s->view, get_node(r), x + get16(r + AT_X) / (double)OFFSET_PER_M, z + get16(r + AT_Z) / (double)OFFSET_PER_M) - y;
    return fmax(-TRACK_SCENERY_HEIGHT_MAX_M, fmin(TRACK_SCENERY_HEIGHT_MAX_M, over));
}

/* an object whose height is the ground's stays on the ground when it moves; any other height (typed, or the CD's) is kept */
static int stands(const KitScenery *s, const uint8_t *r) { return fabs(get16(r + AT_Y) / (double)OFFSET_PER_M - ground_of(s, r)) <= 0.25; }
static void stand(const KitScenery *s, uint8_t *r) { put16(r + AT_Y, (int)lround(ground_of(s, r) * OFFSET_PER_M)); }

/* `r` into the list after the last record of its node or before it: its index */
static int insert(KitScenery *s, const uint8_t *r)
{
    int at = 0;
    while (at < s->count && get_node(s->record[at]) <= get_node(r)) ++at;
    memmove(s->record[at + 1], s->record[at], (size_t)(s->count - at) * TRI_SCENERY_SIZE);
    memcpy(s->record[at], r, TRI_SCENERY_SIZE);
    ++s->count;
    return at;
}

static int has_room(const KitScenery *s, char *why, size_t cap)
{
    if (s->count < s->room) return 1;
    snprintf(why, cap, "the road's object table holds %d, and it is full", s->room);
    return 0;
}

int kit_scenery_add(KitScenery *s, int descriptor, double x, double z, char *why, size_t cap)
{
    if (descriptor < 0 || (uint32_t)descriptor >= s->view.descriptor_count) {
        snprintf(why, cap, "the road has no descriptor %d (it has %u)", descriptor, (unsigned)s->view.descriptor_count);
        return -1;
    }
    if (!has_room(s, why, cap)) return -1;
    uint8_t r[TRI_SCENERY_SIZE] = { 0 };
    for (int i = 0; i < s->count; ++i)   /* the way the others of its kind stand, when there is one */
        if (tri_record_kind(s->record[i], s->view.descriptor_count) == (uint32_t)descriptor) {
            memcpy(r + AT_ORIENTATION, s->record[i] + AT_ORIENTATION, 1 + FLAG_BYTES);
            break;
        }
    tri_record_set_kind(r, s->view.descriptor_count, (uint32_t)descriptor);
    if (!place(s, r, x, z, why, cap)) return -1;
    stand(s, r);
    return insert(s, r);
}

int kit_scenery_remove(KitScenery *s, int i)
{
    if (i < 0 || i >= s->count) return 0;
    memmove(s->record[i], s->record[i + 1], (size_t)(s->count - i - 1) * TRI_SCENERY_SIZE);
    --s->count;
    return 1;
}

int kit_scenery_move(KitScenery *s, int i, double x, double z, char *why, size_t cap)
{
    if (i < 0 || i >= s->count) return -1;
    uint8_t r[TRI_SCENERY_SIZE];
    memcpy(r, s->record[i], sizeof r);
    const int grounded = stands(s, r);
    if (!place(s, r, x, z, why, cap)) return -1;
    if (grounded) stand(s, r);
    if (get_node(r) == get_node(s->record[i])) {
        memcpy(s->record[i], r, sizeof r);
        return i;
    }
    kit_scenery_remove(s, i);
    return insert(s, r);
}

int kit_scenery_set(KitScenery *s, int i, int descriptor, int orientation, double height_m, char *why, size_t cap)
{
    if (i < 0 || i >= s->count) return 0;
    if (descriptor < 0 || (uint32_t)descriptor >= s->view.descriptor_count) {
        snprintf(why, cap, "the road has no descriptor %d (it has %u)", descriptor, (unsigned)s->view.descriptor_count);
        return 0;
    }
    if (!(height_m >= -TRACK_SCENERY_HEIGHT_MAX_M && height_m <= TRACK_SCENERY_HEIGHT_MAX_M)) {
        snprintf(why, cap, "the height goes to %d m above or below the road", TRACK_SCENERY_HEIGHT_MAX_M);
        return 0;
    }
    uint8_t *r = s->record[i];
    tri_record_set_kind(r, s->view.descriptor_count, (uint32_t)descriptor);
    r[AT_ORIENTATION] = (uint8_t)orientation;
    put16(r + AT_Y, (int)lround(height_m * OFFSET_PER_M));
    return 1;
}

int kit_scenery_copy(KitScenery *s, int i, char *why, size_t cap)
{
    if (i < 0 || i >= s->count || !has_room(s, why, cap)) return -1;
    uint8_t r[TRI_SCENERY_SIZE];
    memcpy(r, s->record[i], sizeof r);
    const int last = (int)s->view.node_count - 1, node = get_node(r) + KIT_SCENERY_COPY_NODES;
    const int grounded = stands(s, r);
    put_node(r, node > last ? last : node);
    if (grounded) stand(s, r);
    return insert(s, r);
}

void kit_scenery_close(KitScenery *s)
{
    free(s->tri), free(s->file);
    s->tri = NULL, s->file = NULL, s->count = 0;
}

int kit_scenery_open(const char *kit, int stage, KitScenery *s, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    char rel[64];
    kit_scenery_close(s);
    snprintf(rel, sizeof rel, "stage%d/road/scenery.tsv", stage);
    if (!fsio_find_ci(kit, rel, s->path, sizeof s->path)) { snprintf(why, cap, "the project has no %s", rel); return 0; }
    s->file = fsio_read_file(s->path, &s->file_size, &err);
    if (s->file == NULL || !track_kit_road(kit, stage, &s->tri, &s->size, &err)) {
        snprintf(why, cap, "%s", err.message);
        kit_scenery_close(s);
        return 0;
    }
    if (tri_open(&s->view, s->tri, s->size) != TRI_OK || s->view.scenery_count > KIT_SCENERY_MAX) {
        snprintf(why, cap, "the road of stage %d cannot be read", stage);
        kit_scenery_close(s);
        return 0;
    }
    s->room = s->view.scenery_slots < TRI_SCENERY_NARROW ? (int)s->view.scenery_slots : KIT_SCENERY_MAX;   /* a road as the CD's widens when it fills */
    s->count = (int)s->view.scenery_count;
    if (!track_kit_base_objects(kit, stage, &s->base_objects, &err)) s->base_objects = UINT32_MAX;   /* no model can be told to be the author's */
    memcpy(s->record, s->tri + s->view.scenery_offset, (size_t)s->count * TRI_SCENERY_SIZE);
    return 1;
}

int kit_scenery_save(KitScenery *s, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    size_t now_size = 0;
    uint8_t *now = fsio_read_file(s->path, &now_size, &err);
    const int same = now != NULL && now_size == s->file_size && memcmp(now, s->file, now_size) == 0;
    free(now);
    if (!same) { snprintf(why, cap, "the table was changed outside Studio: not overwritten"); return 0; }
    size_t size = s->size;
    uint8_t *tri = malloc(size);
    if (tri == NULL) { snprintf(why, cap, "out of memory"); return 0; }
    memcpy(tri, s->tri, size);
    if ((uint32_t)s->count >= s->view.scenery_area && !tri_widen_scenery(&tri, &size)) { free(tri); snprintf(why, cap, "out of memory"); return 0; }
    uint8_t *list = tri + s->view.scenery_offset;   /* room for the records, then the end's -1 */
    memcpy(list, s->record, (size_t)s->count * TRI_SCENERY_SIZE);
    memset(list + (size_t)s->count * TRI_SCENERY_SIZE, 0xff, 4);
    FileSet tables;
    fileset_init(&tables);
    int ok = tri_export(tri, size, &tables, &err);
    const SetFile *made = ok ? fileset_find(&tables, "scenery.tsv") : NULL;
    ok = made != NULL && kit_unsaved_write(s->path, made->data, made->size, 1, &err);
    if (ok) {
        free(s->file);
        s->file = fsio_read_file(s->path, &s->file_size, &err);
    } else {
        snprintf(why, cap, "%s", err.message[0] != '\0' ? err.message : "cannot write the objects' table");
    }
    fileset_free(&tables);
    free(tri);
    return ok;
}

int kit_scenery_commit(KitScenery *s, KitRoadHistory *history, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    KitRoadStep step = { 0 };
    step.before = fsio_read_file(s->path, &step.before_size, &err);
    int ok = step.before != NULL && kit_scenery_save(s, why, cap);
    if (step.before == NULL) snprintf(why, cap, "%s", err.message);
    if (ok) {
        step.after = fsio_read_file(s->path, &step.after_size, &err);
        step.path = strdup(s->path);
        if (step.after == NULL || step.path == NULL) snprintf(why, cap, "saved, with no undo: %s", err.message), ok = 0;
    }
    if (ok && (step.after_size != step.before_size || memcmp(step.after, step.before, step.after_size) != 0)) {
        kit_road_remember(history, step);
        return 1;
    }
    free(step.path), free(step.before), free(step.after);
    return ok;
}

int kit_scenery_own_model(const KitScenery *s, int descriptor)
{
    TriDescriptor d;
    return descriptor >= 0 && tri_descriptor(&s->view, (uint32_t)descriptor, &d) == TRI_OK && d.type == 1 && d.model >= s->base_objects;
}

int kit_scenery_uses(const KitScenery *s, int descriptor)
{
    KitSceneryItem it;
    int n = 0;
    for (int i = 0; i < s->count; i++) n += kit_scenery_item(s, i, &it) && it.descriptor == descriptor;
    return n;
}

/* the road's descriptors' table: its path, and its text before an edit */
static int table_before(const char *kit, int stage, char *path, size_t path_cap, KitRoadStep *step, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    char rel[64];
    snprintf(rel, sizeof rel, "stage%d/road/descriptors.tsv", stage);
    if (!fsio_find_ci(kit, rel, path, path_cap)) { snprintf(why, cap, "the project has no %s", rel); return 0; }
    step->before = fsio_read_file(path, &step->before_size, &err);
    if (step->before == NULL) snprintf(why, cap, "%s", err.message);
    return step->before != NULL;
}

/* the table as it became, the step into `history`; 0 when it has no Undo */
static int table_after(const char *path, KitRoadStep *step, KitRoadHistory *history)
{
    ExchangeError err = { { 0 } };
    step->after = fsio_read_file(path, &step->after_size, &err);
    step->path = strdup(path);
    if (step->after != NULL && step->path != NULL) {
        kit_road_remember(history, *step);
        return 1;
    }
    free(step->path), free(step->before), free(step->after);
    return 0;
}

int kit_scenery_take_out(const char *kit, int stage, int descriptor, KitRoadHistory *history, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    KitRoadStep step = { 0 };
    char path[4096];
    if (!table_before(kit, stage, path, sizeof path, &step, why, cap)) return 0;
    if (!track_kit_take_out(kit, stage, descriptor, &err)) {
        snprintf(why, cap, "%s", err.message);
        free(step.before);
        return 0;
    }
    history->taken_out = 1;
    if (!table_after(path, &step, history)) snprintf(why, cap, "taken out, with no undo");
    return 1;
}

int kit_scenery_add_model(const char *kit, int stage, const char *obj_path, KitRoadHistory *history, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    KitRoadStep step = { 0 };
    char path[4096];
    if (!table_before(kit, stage, path, sizeof path, &step, why, cap)) return -1;
    const int kind = history->taken_out ? track_kit_add_object_after(kit, stage, obj_path, &err) : track_kit_add_object(kit, stage, obj_path, &err);
    if (kind < 0) {
        snprintf(why, cap, "%s", err.message);
        free(step.before);
        return -1;
    }
    if (!table_after(path, &step, history)) snprintf(why, cap, "added, with no undo");
    return kind;
}

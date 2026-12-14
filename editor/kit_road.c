#include "kit_road.h"

#include "formats/tri_exchange.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { NODES, SEGMENTS, SPEEDS };                                   /* the tables a field is in */
enum { BRIGHTNESS_OFFSET = 0x15B0C, BRIGHTNESS_SIZE = 3 };          /* formats/tri.h: a segment's three bytes, the computer drivers' speeds */

static const char *const TABLE[] = { "nodes.tsv", "segments.tsv", "brightness.tsv" };

/* where each field is in its record (formats/tri.h): the table, the byte, its lowest bit there and its width; the left side of a packed byte is its high half */
static const struct { int table, at, shift, bits; } FIELD[KIT_ROAD_FIELDS] = {
    { NODES, 2, 0, 8 }, { NODES, 3, 0, 8 }, { NODES, 0, 0, 8 }, { NODES, 1, 0, 8 }, { NODES, 4, 4, 4 }, { NODES, 4, 0, 4 }, { NODES, 5, 4, 4 }, { NODES, 5, 0, 4 },
    { NODES, 6, 4, 4 }, { NODES, 6, 0, 4 }, { NODES, 7, 0, 8 }, { SEGMENTS, 0x0d, 7, 1 }, { SEGMENTS, 0x0d, 6, 1 }, { SEGMENTS, 0x0d, 5, 1 }, { SEGMENTS, 0x0d, 0, 5 },
    { SPEEDS, 0, 0, 8 }, { SPEEDS, 1, 0, 8 }, { SPEEDS, 2, 0, 8 },
    { SEGMENTS, 0x0e, 0, 8 }, { SEGMENTS, 0x0f, 0, 8 }, { SEGMENTS, 0x10, 0, 8 }, { SEGMENTS, 0x11, 0, 8 }, { SEGMENTS, 0x12, 0, 8 },
    { SEGMENTS, 0x13, 0, 8 }, { SEGMENTS, 0x14, 0, 8 }, { SEGMENTS, 0x15, 0, 8 }, { SEGMENTS, 0x16, 0, 8 }, { SEGMENTS, 0x17, 0, 8 },
};

enum { LETTERS = 3, GROUPS = 48 };                                  /* game/race/track_art.h: a slot is 3 x group + letter */

static int mask(KitRoadField field) { return (1 << FIELD[field].bits) - 1; }

int kit_road_max(KitRoadField field) { return field >= KIT_ROAD_TEXTURE ? GROUPS * LETTERS - 1 : mask(field); }

void kit_road_texture_name(int value, char *out, size_t cap) { snprintf(out, cap, "%d%c", value / LETTERS, 'A' + value % LETTERS); }

int kit_road_texture_value(const char *name)
{
    int group = 0, digits = 0;
    for (; name[digits] >= '0' && name[digits] <= '9' && digits < 3; ++digits) group = group * 10 + name[digits] - '0';
    const int letter = digits > 0 && name[digits] != '\0' && name[digits + 1] == '\0' ? (name[digits] | 32) - 'a' : -1;
    return group < GROUPS && letter >= 0 && letter < LETTERS ? group * LETTERS + letter : -1;
}

int kit_road_span(KitRoadField field) { return FIELD[field].table == NODES ? 1 : TRI_NODES_PER_SEGMENT; }

/* the file offset of the field's byte for `node` */
static size_t field_at(const Tri *tri, int node, KitRoadField field)
{
    const size_t segment = (size_t)node / TRI_NODES_PER_SEGMENT;
    const size_t record = FIELD[field].table == NODES      ? TRI_NODES_OFFSET + (size_t)node * TRI_NODE_SIZE
                          : FIELD[field].table == SEGMENTS ? tri->terrain_offset + segment * TRI_SEGMENT_SIZE
                                                           : BRIGHTNESS_OFFSET + segment * BRIGHTNESS_SIZE;
    return record + (size_t)FIELD[field].at;
}

int kit_road_value(const Tri *tri, int node, KitRoadField field) { return tri->data[field_at(tri, node, field)] >> FIELD[field].shift & mask(field); }

static void step_free(KitRoadStep *s)
{
    free(s->path), free(s->before), free(s->after);
    memset(s, 0, sizeof *s);
}

/* a new step: what waited for Redo is gone, and the oldest goes when the list is full */
void kit_road_remember(KitRoadHistory *h, KitRoadStep step)
{
    while (h->count > h->at) step_free(&h->step[--h->count]);
    if (h->count == KIT_ROAD_STEPS) {
        step_free(&h->step[0]);
        memmove(&h->step[0], &h->step[1], (size_t)(--h->count) * sizeof h->step[0]);
        h->step[h->count] = (KitRoadStep){ 0 };
    }
    h->step[h->count++] = step;
    h->at = h->count;
}

enum { ROWS_AT = 0x18, ROW_SIZE = 66, POINT_SIZE = 6, POINT_HEIGHT = 2 };   /* formats/tri.h, TriSegment: a row a node, 11 points of x, y, z */

/* the file offset of the node's row */
static size_t row_at(const Tri *tri, int node)
{
    return tri->terrain_offset + (size_t)(node / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE + ROWS_AT + (size_t)(node % TRI_NODES_PER_SEGMENT) * ROW_SIZE;
}

static int get16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }

void kit_road_profile(const Tri *tri, int node, KitRoadPoint out[KIT_ROAD_POINTS])
{
    const uint8_t *row = tri->data + row_at(tri, node);
    double x = 0, z = 0, height = get16(row + POINT_HEIGHT) * KIT_ROAD_HEIGHT_UNIT;
    out[0] = (KitRoadPoint){ 0, height };
    for (int point = 1; point < KIT_ROAD_POINTS; ++point) {   /* each is stored from the one before, the first of a side from the middle */
        if (point == 6) x = 0, z = 0, height = out[0].height;
        const uint8_t *p = row + point * POINT_SIZE;
        x += get16(p), z += get16(p + 4), height += get16(p + POINT_HEIGHT) * KIT_ROAD_HEIGHT_UNIT;
        out[point] = (KitRoadPoint){ (point < 6 ? 1 : -1) * hypot(x, z) * KIT_ROAD_HEIGHT_UNIT, height };
    }
}

/* one edit of the road: a field set, a terrain point raised, or one smoothed along */
enum { RAISE = -1, SMOOTH = -2 };
typedef struct {
    int field, point, value;
} Change;

static const char *changed_table(const Change *c) { return TABLE[c->field < 0 ? SEGMENTS : FIELD[c->field].table]; }

static int add16(uint8_t *p, int add)
{
    const int v = get16(p) + add;
    if (v < INT16_MIN || v > INT16_MAX) return 0;
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8);
    return 1;
}

static int change_node(uint8_t *tri, const Tri *t, int node, const Change *c)
{
    if (c->field >= 0) {
        uint8_t *byte = &tri[field_at(t, node, (KitRoadField)c->field)];
        *byte = (uint8_t)((*byte & ~(mask((KitRoadField)c->field) << FIELD[c->field].shift)) | c->value << FIELD[c->field].shift);
        return 1;
    }
    uint8_t *height = tri + row_at(t, node) + c->point * POINT_SIZE + POINT_HEIGHT;
    if (!add16(height, c->value)) return 0;
    return c->point % 5 == 0 || add16(height + POINT_SIZE, -c->value);   /* the next one out is stored from this one: it stays where it was */
}

/* the TRI `tri` with the change made, as the text of the changed table: what the step writes */
static double height_of(const Tri *tri, int node, int point)
{
    KitRoadPoint row[KIT_ROAD_POINTS];
    kit_road_profile(tri, node, row);
    return row[point].height / KIT_ROAD_HEIGHT_UNIT;
}

static int change_stretch(uint8_t *tri, const Tri *t, int first, int last, const Change *c, ExchangeError *err)
{
    const int smooth = c->field == SMOOTH;
    double before = smooth ? height_of(t, first, c->point) : 0;   /* of the node behind, as it was */
    for (int i = first + smooth; i <= last - smooth; ++i) {
        Change one = *c;
        if (smooth) {
            const double here = height_of(t, i, c->point);
            one = (Change){ RAISE, c->point, (int)lround((before + here + height_of(t, i + 1, c->point)) / 3 - here) };
            before = here;
        }
        if (!change_node(tri, t, i, &one)) return exchange_fail(err, "node %d's terrain cannot reach that height", i), 0;
    }
    return 1;
}

static uint8_t *edited_table(uint8_t *tri, size_t size, const Change *c, int first, int last, size_t *len, ExchangeError *err)
{
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK || (uint32_t)last >= t.node_count) { exchange_fail(err, "the road has no nodes %d to %d", first, last); return NULL; }
    if (!change_stretch(tri, &t, first, last, c, err)) return NULL;
    FileSet tables;
    fileset_init(&tables);
    uint8_t *made = NULL;
    if (tri_export(tri, size, &tables, err)) {
        const SetFile *table = fileset_find(&tables, changed_table(c));
        if (table != NULL && (made = malloc(table->size)) != NULL) memcpy(made, table->data, *len = table->size);
        else exchange_fail(err, "cannot make %s", changed_table(c));
    }
    fileset_free(&tables);
    return made;
}

static int apply(const char *kit, int stage, const Change *c, int first, int last, KitRoadHistory *history, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    char rel[64], path[PATH_MAX];
    snprintf(rel, sizeof rel, "stage%d/road/%s", stage, changed_table(c));
    if (!fsio_find_ci(kit, rel, path, sizeof path)) { snprintf(why, cap, "the project has no %s", rel); return 0; }
    KitRoadStep step = { 0 };
    uint8_t *tri = NULL;
    size_t size = 0;
    if ((step.before = fsio_read_file(path, &step.before_size, &err)) != NULL && track_kit_road(kit, stage, &tri, &size, &err))
        step.after = edited_table(tri, size, c, first, last, &step.after_size, &err);
    free(tri);
    if (step.after != NULL && step.after_size == step.before_size && memcmp(step.after, step.before, step.after_size) == 0) {
        step_free(&step);
        return 1;
    }
    if (step.after == NULL || (step.path = strdup(path)) == NULL || !fsio_write_file(path, step.after, step.after_size, 1, &err)) {
        snprintf(why, cap, "%s", err.message[0] != '\0' ? err.message : "out of memory");
        step_free(&step);
        return 0;
    }
    kit_road_remember(history, step);
    return 1;
}

int kit_road_set(const char *kit, int stage, KitRoadField field, int first, int last, int value, KitRoadHistory *history, char *why, size_t cap)
{
    if (field < 0 || field >= KIT_ROAD_FIELDS || first < 0 || last < first || value < 0 || value > kit_road_max(field)) {
        snprintf(why, cap, "nothing of the road is %d at nodes %d to %d", value, first, last);
        return 0;
    }
    const Change change = { (int)field, 0, value };
    return apply(kit, stage, &change, first, last, history, why, cap);
}

int kit_road_raise(const char *kit, int stage, int point, int first, int last, int steps, KitRoadHistory *history, char *why, size_t cap)
{
    if (point < 1 || point >= KIT_ROAD_POINTS || first < 0 || last < first || steps < INT16_MIN || steps > INT16_MAX) {
        snprintf(why, cap, "nothing of the terrain is point %d by %d at nodes %d to %d", point, steps, first, last);
        return 0;
    }
    const Change change = { RAISE, point, steps };
    return apply(kit, stage, &change, first, last, history, why, cap);
}

int kit_road_smooth(const char *kit, int stage, int point, int first, int last, KitRoadHistory *history, char *why, size_t cap)
{
    if (point < 1 || point >= KIT_ROAD_POINTS || first < 0 || last < first + 2) {
        snprintf(why, cap, "smoothing takes a terrain point over a stretch of 3 nodes or more");
        return 0;
    }
    const Change change = { SMOOTH, point, 0 };
    return apply(kit, stage, &change, first, last, history, why, cap);
}

int kit_road_can(const KitRoadHistory *history, int redo)
{
    return redo ? history->at < history->count : history->at > 0;
}

int kit_road_step(KitRoadHistory *history, int redo, char *why, size_t cap)
{
    if (!kit_road_can(history, redo)) { snprintf(why, cap, "nothing to %s", redo ? "redo" : "undo"); return 0; }
    const KitRoadStep *s = &history->step[redo ? history->at : history->at - 1];
    const uint8_t *from = redo ? s->before : s->after, *to = redo ? s->after : s->before;
    const size_t from_size = redo ? s->before_size : s->after_size, to_size = redo ? s->after_size : s->before_size;
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *now = fsio_read_file(s->path, &size, &err);
    const int same = now != NULL && size == from_size && memcmp(now, from, size) == 0;
    free(now);
    if (!same) { snprintf(why, cap, "the table was changed outside Studio: not overwritten"); return 0; }
    if (!fsio_write_file(s->path, to, to_size, 1, &err)) { snprintf(why, cap, "%s", err.message); return 0; }
    history->at += redo ? 1 : -1;
    return 1;
}

void kit_road_history_free(KitRoadHistory *history)
{
    while (history->count > 0) step_free(&history->step[--history->count]);
    history->at = 0;
}

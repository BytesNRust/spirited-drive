#include "kit_road.h"

#include "formats/tri_exchange.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"

#include <limits.h>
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

/* the TRI `tri` with the field set, as the text of the field's table: what the step writes */
static uint8_t *edited_table(uint8_t *tri, size_t size, KitRoadField field, int first, int last, int value, size_t *len, ExchangeError *err)
{
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK || (uint32_t)last >= t.node_count) { exchange_fail(err, "the road has no nodes %d to %d", first, last); return NULL; }
    for (int i = first; i <= last; ++i) {
        uint8_t *byte = &tri[field_at(&t, i, field)];
        *byte = (uint8_t)((*byte & ~(mask(field) << FIELD[field].shift)) | value << FIELD[field].shift);
    }
    FileSet tables;
    fileset_init(&tables);
    uint8_t *made = NULL;
    if (tri_export(tri, size, &tables, err)) {
        const SetFile *table = fileset_find(&tables, TABLE[FIELD[field].table]);
        if (table != NULL && (made = malloc(table->size)) != NULL) memcpy(made, table->data, *len = table->size);
        else exchange_fail(err, "cannot make %s", TABLE[FIELD[field].table]);
    }
    fileset_free(&tables);
    return made;
}

int kit_road_set(const char *kit, int stage, KitRoadField field, int first, int last, int value, KitRoadHistory *history, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    char rel[64], path[PATH_MAX];
    if (field < 0 || field >= KIT_ROAD_FIELDS || first < 0 || last < first || value < 0 || value > kit_road_max(field)) {
        snprintf(why, cap, "nothing of the road is %d at nodes %d to %d", value, first, last);
        return 0;
    }
    snprintf(rel, sizeof rel, "stage%d/road/%s", stage, TABLE[FIELD[field].table]);
    if (!fsio_find_ci(kit, rel, path, sizeof path)) { snprintf(why, cap, "the project has no %s", rel); return 0; }
    KitRoadStep step = { 0 };
    uint8_t *tri = NULL;
    size_t size = 0;
    if ((step.before = fsio_read_file(path, &step.before_size, &err)) != NULL && track_kit_road(kit, stage, &tri, &size, &err))
        step.after = edited_table(tri, size, field, first, last, value, &step.after_size, &err);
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

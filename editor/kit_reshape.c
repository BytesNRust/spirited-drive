#include "kit_unsaved.h"
#include "kit_reshape.h"

#include "kit_points.h"

#include "formats/tri.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TEXT_CAP = (ROAD_RESHAPE_MAX + ROAD_SPLICE_MAX + 1) * 96 };

/* the stage's list and the file's text (malloc'd; a header alone when there is no file) */
static char *read_list(const char *kit, int stage, char *path, size_t path_cap, RoadReshapeList *list, size_t *len, char *why, size_t cap)
{
    char rel[64], found[PATH_MAX];
    ExchangeError err = { { 0 } };
    snprintf(rel, sizeof rel, "stage%d/%s", stage, KIT_RESHAPE_FILE);
    char *text = NULL;
    if (fsio_find_ci(kit, rel, found, sizeof found)) {
        snprintf(path, path_cap, "%s", found);
        text = (char *)fsio_read_file(path, len, &err);
    } else {
        snprintf(path, path_cap, "%s/%s", kit, rel);
        memset(list, 0, sizeof *list);
        if ((text = malloc(TEXT_CAP)) != NULL) *len = road_reshape_format(list, text, TEXT_CAP);
    }
    if (text == NULL) {
        snprintf(why, cap, "%s", err.message[0] != '\0' ? err.message : "out of memory");
        return NULL;
    }
    if (!road_reshape_parse(text, *len, list, &err)) {
        snprintf(why, cap, "stage%d/%s", stage, err.message);
        free(text);
        return NULL;
    }
    return text;
}

int kit_reshape_apply(const char *kit, int stage, uint8_t *tri, size_t size, RoadReshapeList *list, int *reshaped, char *why, size_t cap)
{
    char path[PATH_MAX];
    size_t len = 0;
    *reshaped = 0;
    char *text = read_list(kit, stage, path, sizeof path, list, &len, why, cap);
    if (text == NULL) return 0;
    free(text);
    RoadReshapeReport report;
    ExchangeError err = { { 0 } };
    if (!road_reshape_apply(tri, size, list, NULL, &report, &err)) {
        snprintf(why, cap, "stage%d/%s", stage, err.message);
        return 0;
    }
    *reshaped = report.moved > 0;
    return 1;
}

/* A refused edit as the window says it: by the road's nearest point, in plain words, with no file name and no node number (the build's tool keeps them) */
static void say_refused(const char *kit, int stage, const RoadReshapeReport *report, const char *message, char *why, size_t cap)
{
    KitPoints points;
    char unread[160];
    if (report->refused != NULL && kit_points_load(kit, stage, &points, unread, sizeof unread) && points.count > 0) {
        int nearest = 0;
        for (int i = 1; i < points.count; ++i)
            if (abs(points.node[i] - report->refused_node) < abs(points.node[nearest] - report->refused_node)) nearest = i;
        snprintf(why, cap, "point %d: %s", nearest, report->refused);
        return;
    }
    const size_t file = strlen(KIT_RESHAPE_FILE);
    if (strncmp(message, KIT_RESHAPE_FILE, file) == 0 && strncmp(message + file, ": ", 2) == 0) message += file + 2;
    snprintf(why, cap, "%s", message[0] != '\0' ? message : "out of memory");
}

/* `list` written over the file, one step for Undo, if the road it makes builds; `before` is freed or kept by the history */
static int keep(const char *kit, int stage, const char *path, const RoadReshapeList *list, char *before, size_t len, KitRoadHistory *history, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    uint8_t *road = NULL, *spliced = NULL;
    size_t road_size = 0, spliced_size = 0;
    RoadReshapeReport report = { 0 };
    char *after = malloc(TEXT_CAP);
    char *kept = strdup(path);
    const size_t after_len = after != NULL ? road_reshape_format(list, after, TEXT_CAP) : 0;
    const int ok = after_len > 0 && kept != NULL && track_kit_road(kit, stage, &road, &road_size, &err) &&
                   road_reshape_apply(road, road_size, list, NULL, &report, &err) &&
                   road_reshape_splice(road, road_size, list, &spliced, &spliced_size, &err) &&
                   kit_unsaved_write(path, (const uint8_t *)after, after_len, 1, &err);
    free(road);
    free(spliced);
    if (!ok) {
        say_refused(kit, stage, &report, err.message, why, cap);
        free(before);
        free(after);
        free(kept);
        return 0;
    }
    kit_road_remember(history, (KitRoadStep){ kept, (uint8_t *)before, (uint8_t *)after, len, after_len });
    return 1;
}

int kit_reshape_touches(const RoadSplice *s, int first, int last)
{
    const int from = s->nodes < 0 ? s->at : s->at - s->nodes, count = abs(s->nodes);
    return first < from + count && last >= from;
}

int kit_reshape_splice(const char *kit, int stage, int first, int last, int repeat, KitRoadHistory *history, char *why, size_t cap)
{
    char path[PATH_MAX];
    size_t len = 0;
    RoadReshapeList list;
    char *before = read_list(kit, stage, path, sizeof path, &list, &len, why, cap);
    if (before == NULL) return 0;
    if (list.splice_count == ROAD_SPLICE_MAX) {
        snprintf(why, cap, "stage%d/%s holds %d cuts and repeats at most", stage, KIT_RESHAPE_FILE, ROAD_SPLICE_MAX);
        free(before);
        return 0;
    }
    const int from = first / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT, count = last / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT + TRI_NODES_PER_SEGMENT - from;
    for (int i = 0; i < list.splice_count; ++i)
        if (kit_reshape_touches(&list.splice[i], from, from + count - 1) && !(repeat > 0 && list.splice[i].at == from + count && list.splice[i].nodes == count)) {   /* the same stretch again is one more copy */
            snprintf(why, cap, "these nodes are already cut or repeated: press Take cut or repeat away first");
            free(before);
            return 0;
        }
    list.splice[list.splice_count++] = repeat > 0 ? (RoadSplice){ from + count, count } : (RoadSplice){ from, -count };
    return keep(kit, stage, path, &list, before, len, history, why, cap);
}

int kit_reshape_unsplice(const char *kit, int stage, int first, int last, KitRoadHistory *history, char *why, size_t cap)
{
    char path[PATH_MAX];
    size_t len = 0;
    RoadReshapeList list;
    char *before = read_list(kit, stage, path, sizeof path, &list, &len, why, cap);
    if (before == NULL) return 0;
    int left = 0;
    for (int i = 0; i < list.splice_count; ++i)
        if (!kit_reshape_touches(&list.splice[i], first, last)) list.splice[left++] = list.splice[i];
    if (left == list.splice_count) {
        snprintf(why, cap, "nothing is cut or repeated at nodes %d to %d", first, last);
        free(before);
        return 0;
    }
    list.splice_count = left;
    return keep(kit, stage, path, &list, before, len, history, why, cap);
}

int kit_reshape_edit(const char *kit, int stage, const RoadReshape *by, KitRoadHistory *history, char *why, size_t cap)
{
    char path[PATH_MAX];
    size_t len = 0;
    RoadReshapeList list;
    char *before = read_list(kit, stage, path, sizeof path, &list, &len, why, cap);
    if (before == NULL) return 0;
    int e = 0;
    while (e < list.count && (list.edit[e].first != by->first || list.edit[e].at != by->at || list.edit[e].last != by->last)) ++e;
    if (e == ROAD_RESHAPE_MAX) {
        snprintf(why, cap, "stage%d/%s holds %d edits at most", stage, KIT_RESHAPE_FILE, ROAD_RESHAPE_MAX);
        free(before);
        return 0;
    }
    if (e == list.count) list.edit[list.count++] = (RoadReshape){ by->first, by->at, by->last, 0, 0, 0, 0, 0 };
    list.edit[e].dx += by->dx, list.edit[e].dz += by->dz;
    list.edit[e].dy += by->dy, list.edit[e].bank += by->bank, list.edit[e].width += by->width;
    return keep(kit, stage, path, &list, before, len, history, why, cap);
}

int kit_reshape_width(const char *kit, int stage, int first, int last, double metres, KitRoadHistory *history, char *why, size_t cap)
{
    char path[PATH_MAX];
    size_t len = 0;
    RoadReshapeList list;
    char *before = read_list(kit, stage, path, sizeof path, &list, &len, why, cap);
    if (before == NULL) return 0;
    int left = 0;   /* a set this one covers says nothing any more */
    for (int i = 0; i < list.width_count; ++i)
        if (list.width[i].first < first || list.width[i].last > last) list.width[left++] = list.width[i];
    list.width_count = left;
    if (left == ROAD_WIDTH_MAX) {
        snprintf(why, cap, "stage%d/%s holds %d widths at most", stage, KIT_RESHAPE_FILE, ROAD_WIDTH_MAX);
        free(before);
        return 0;
    }
    list.width[list.width_count++] = (RoadWidth){ first, last, metres };
    for (int e = 0; e < list.count; ++e)
        if (list.edit[e].at >= first && list.edit[e].at <= last) list.edit[e].width = 0;
    return keep(kit, stage, path, &list, before, len, history, why, cap);
}

int kit_reshape_drag(const char *kit, int stage, int first, int at, int last, double dx, double dz, KitRoadHistory *history, char *why, size_t cap)
{
    const RoadReshape by = { first, at, last, dx, dz, 0, 0, 0 };
    return kit_reshape_edit(kit, stage, &by, history, why, cap);
}

/* the stage's redraw.tsv and its text (malloc'd; a comment alone when there is no file) */
static char *read_redraws(const char *kit, int stage, char *path, size_t path_cap, RoadRedrawList *list, size_t *len, char *why, size_t cap)
{
    static const char NONE[] = "# redraw FIRST LAST X Z ...\n";
    char rel[64], found[PATH_MAX];
    ExchangeError err = { { 0 } };
    snprintf(rel, sizeof rel, "stage%d/%s", stage, KIT_REDRAW_FILE);
    char *text = NULL;
    if (fsio_find_ci(kit, rel, found, sizeof found)) {
        snprintf(path, path_cap, "%s", found);
        text = (char *)fsio_read_file(path, len, &err);
    } else {
        snprintf(path, path_cap, "%s/%s", kit, rel);
        if ((text = strdup(NONE)) != NULL) *len = strlen(NONE);
    }
    if (text != NULL && road_redraw_parse(text, *len, list, &err)) return text;
    snprintf(why, cap, "stage%d/%s: %s", stage, KIT_REDRAW_FILE, err.message[0] != '\0' ? err.message : "out of memory");
    free(text);
    return NULL;
}

/* 1 when the road the build makes takes `list`: over the tables' road with the reshape list's moves, cuts and repeats */
static int redraws_build(const char *kit, int stage, const RoadRedrawList *list, ExchangeError *err)
{
    uint8_t *road = NULL;
    size_t size = 0, len = 0;
    char path[PATH_MAX], why[256];
    RoadReshapeList moves = { 0 };
    RoadReshapeReport report;
    int added[ROAD_REDRAWS_MAX];
    char *const text = read_list(kit, stage, path, sizeof path, &moves, &len, why, sizeof why);
    if (text == NULL) return exchange_fail(err, "%s", why), 0;
    free(text);
    const int ok = track_kit_road(kit, stage, &road, &size, err) && road_reshape_apply(road, size, &moves, NULL, &report, err) &&
                   road_redraw_apply(&road, &size, list, &moves, added, err);
    free(road);
    return ok;
}

/* `list` written over the file, one step for Undo, if the road it makes builds; `before` is freed or kept by the history */
static int keep_redraws(const char *kit, int stage, const char *path, const RoadRedrawList *list, char *before, size_t len, KitRoadHistory *history, char *why, size_t cap)
{
    enum { CAP = ROAD_REDRAWS_MAX * (32 + ROAD_REDRAW_POINTS_MAX * 32) };
    ExchangeError err = { { 0 } };
    char *const after = malloc(CAP), *const kept = strdup(path);
    size_t after_len = 0;
    if (after != NULL) after_len = list->count > 0 ? road_redraw_format(list, after, CAP) : (size_t)snprintf(after, CAP, "# redraw FIRST LAST X Z ...\n");
    RoadRedrawList read;
    /* the file as it will be read: two stretches that overlap are refused there */
    const int ok = after_len > 0 && kept != NULL && road_redraw_parse(after, after_len, &read, &err) && redraws_build(kit, stage, &read, &err) &&
                   kit_unsaved_write(path, (const uint8_t *)after, after_len, 1, &err);
    if (!ok) {
        snprintf(why, cap, "%s", err.message[0] != '\0' ? err.message : "out of memory");
        free(before);
        free(after);
        free(kept);
        return 0;
    }
    kit_road_remember(history, (KitRoadStep){ kept, (uint8_t *)before, (uint8_t *)after, len, after_len });
    return 1;
}

int kit_redraw_set(const char *kit, int stage, int first, int last, const double (*through)[2], int count, KitRoadHistory *history, char *why, size_t cap)
{
    if (count < 0 || count > ROAD_REDRAW_POINTS_MAX) return snprintf(why, cap, "a stretch takes %d points at most", ROAD_REDRAW_POINTS_MAX), 0;
    char path[PATH_MAX];
    size_t len = 0;
    RoadRedrawList list;
    char *const before = read_redraws(kit, stage, path, sizeof path, &list, &len, why, cap);
    if (before == NULL) return 0;
    RoadRedraw by = { .first = first / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT, .last = (last + TRI_NODES_PER_SEGMENT - 1) / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT,
                      .count = count };
    for (int i = 0; i < count; ++i) by.through[i].x = through[i][0], by.through[i].z = through[i][1];
    int at = 0;
    while (at < list.count && (list.redraw[at].first != by.first || list.redraw[at].last != by.last)) ++at;
    if (at == ROAD_REDRAWS_MAX) {
        free(before);
        return snprintf(why, cap, "a stage holds %d redrawn stretches at most", ROAD_REDRAWS_MAX), 0;
    }
    list.redraw[at] = by;
    if (at == list.count) ++list.count;
    return keep_redraws(kit, stage, path, &list, before, len, history, why, cap);
}

/* the line of `list` for the whole segments first..last touches; list->count when there is none */
static int line_of(const RoadRedrawList *list, int *first, int *last)
{
    *first = *first / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT;
    *last = (*last + TRI_NODES_PER_SEGMENT - 1) / TRI_NODES_PER_SEGMENT * TRI_NODES_PER_SEGMENT;
    int at = 0;
    while (at < list->count && (list->redraw[at].first != *first || list->redraw[at].last != *last)) ++at;
    return at;
}

int kit_redraw_mirrored(const char *kit, int stage, int first, int last)
{
    char path[PATH_MAX], why[256];
    size_t len = 0;
    RoadRedrawList list;
    char *const text = read_redraws(kit, stage, path, sizeof path, &list, &len, why, sizeof why);
    if (text == NULL) return 0;
    free(text);
    const int at = line_of(&list, &first, &last);
    return at < list.count ? list.redraw[at].mirror : 0;
}

int kit_redraw_mirror(const char *kit, int stage, int first, int last, int how, KitRoadHistory *history, char *why, size_t cap)
{
    char path[PATH_MAX];
    size_t len = 0;
    RoadRedrawList list;
    char *const before = read_redraws(kit, stage, path, sizeof path, &list, &len, why, cap);
    if (before == NULL) return 0;
    const int at = line_of(&list, &first, &last);
    if (at < list.count && list.redraw[at].mirror == 0) {
        free(before);
        return snprintf(why, cap, "this stretch is drawn anew: take the new drawing away first"), 0;
    }
    if (at == ROAD_REDRAWS_MAX) {
        free(before);
        return snprintf(why, cap, "a stage holds %d redrawn stretches at most", ROAD_REDRAWS_MAX), 0;
    }
    if (at == list.count) list.redraw[list.count++] = (RoadRedraw){ .first = first, .last = last };
    list.redraw[at].mirror ^= how;
    if (list.redraw[at].mirror == 0) list.redraw[at] = list.redraw[--list.count];
    return keep_redraws(kit, stage, path, &list, before, len, history, why, cap);
}

int kit_redraw_remove(const char *kit, int stage, int first, int last, KitRoadHistory *history, char *why, size_t cap)
{
    char path[PATH_MAX];
    size_t len = 0;
    RoadRedrawList list;
    char *const before = read_redraws(kit, stage, path, sizeof path, &list, &len, why, cap);
    if (before == NULL) return 0;
    int left = 0;
    for (int i = 0; i < list.count; ++i)
        if (first >= list.redraw[i].last || last <= list.redraw[i].first) list.redraw[left++] = list.redraw[i];
    if (left == list.count) {
        free(before);
        return snprintf(why, cap, "none of these nodes are drawn anew"), 0;
    }
    list.count = left;
    return keep_redraws(kit, stage, path, &list, before, len, history, why, cap);
}

int kit_redraw_apply(const char *kit, int stage, uint8_t **tri, size_t *size, RoadReshapeList *splices, KitNumbering *numbering, char *why, size_t cap)
{
    char rel[64], path[PATH_MAX];
    ExchangeError err = { { 0 } };
    numbering->redraws = 0;
    snprintf(rel, sizeof rel, "stage%d/%s", stage, KIT_REDRAW_FILE);
    if (!fsio_find_ci(kit, rel, path, sizeof path)) return 1;
    size_t len = 0;
    uint8_t *text = fsio_read_file(path, &len, &err);
    RoadRedrawList list;
    int added[ROAD_REDRAWS_MAX] = { 0 };
    const int ok = text != NULL && road_redraw_parse((const char *)text, len, &list, &err) && road_redraw_apply(tri, size, &list, splices, added, &err);
    free(text);
    if (!ok) return snprintf(why, cap, "%s: %s", rel, err.message), 0;
    numbering->redraws = list.count;
    for (int i = 0; i < list.count; ++i) numbering->redraw[i] = (KitRedrawn){ list.redraw[i].first, list.redraw[i].last, added[i] };
    return 1;
}

/* the stretches of the kit's road as the build draws them: on the base road with the list's moves */
static void read_redrawn(const char *kit, int stage, KitNumbering *numbering)
{
    char rel[64], path[PATH_MAX], why[256];
    ExchangeError err = { { 0 } };
    size_t size = 0;
    numbering->redraws = 0;
    snprintf(rel, sizeof rel, "stage%d/%s", stage, KIT_REDRAW_FILE);
    if (!fsio_find_ci(kit, rel, path, sizeof path)) return;
    snprintf(rel, sizeof rel, "base/%d/road.tri", stage);
    uint8_t *data = fsio_find_ci(kit, rel, path, sizeof path) ? fsio_read_file(path, &size, &err) : NULL;
    if (data == NULL) return;
    RoadReshapeList moves, splices = numbering->list;
    int reshaped = 0;
    if (!kit_reshape_apply(kit, stage, data, size, &moves, &reshaped, why, sizeof why) || !kit_redraw_apply(kit, stage, &data, &size, &splices, numbering, why, sizeof why))
        numbering->redraws = 0;
    free(data);
}

/* the nodes the stretches that end at or before `node` add */
static int added_before(const KitNumbering *numbering, int node)
{
    int added = 0;
    for (int i = 0; i < numbering->redraws; ++i)
        if (numbering->redraw[i].last <= node) added += numbering->redraw[i].added;
    return added;
}

void kit_numbering(const char *kit, int stage, KitNumbering *numbering)
{
    char path[PATH_MAX], why[256];
    size_t len = 0;
    char *text = read_list(kit, stage, path, sizeof path, &numbering->list, &len, why, sizeof why);
    if (text == NULL) memset(&numbering->list, 0, sizeof numbering->list);
    free(text);
    read_redrawn(kit, stage, numbering);
}

unsigned kit_reshape_built_node(const KitNumbering *numbering, unsigned node, unsigned nodes, unsigned *built)
{
    const RoadReshapeList *const list = &numbering->list;
    int count = (int)nodes + added_before(numbering, (int)nodes);
    for (int i = 0; i < list->splice_count; ++i) count += list->splice[i].nodes;
    *built = count > 0 ? (unsigned)count : 0;
    for (int i = 0; i < numbering->redraws; ++i) {   /* inside a redrawn stretch: as far along it */
        const KitRedrawn *const r = &numbering->redraw[i];
        if ((int)node <= r->first || (int)node >= r->last) continue;
        const int at = road_reshape_built_index(list, r->first);
        return (unsigned)((at >= 0 ? at : r->first) + added_before(numbering, r->first) + ((int)node - r->first) * (r->last - r->first + r->added) / (r->last - r->first));
    }
    for (unsigned n = node; n < nodes; ++n) {
        const int at = road_reshape_built_index(list, (int)n);
        if (at >= 0) return (unsigned)(at + added_before(numbering, (int)n));
    }
    return *built > 0 ? *built - 1 : 0;   /* everything from it on is cut */
}

char *kit_reshape_built_text(const KitNumbering *numbering, char *text, size_t *size)
{
    if (text == NULL || numbering == NULL) return text;
    int done[ROAD_REDRAWS_MAX] = { 0 };
    for (int step = 0; step < numbering->redraws; ++step) {   /* the last stretch first: the earlier ones' nodes keep their numbers */
        int next = -1;
        for (int i = 0; i < numbering->redraws; ++i)
            if (!done[i] && (next < 0 || numbering->redraw[i].first > numbering->redraw[next].first)) next = i;
        done[next] = 1;
        const KitRedrawn *const r = &numbering->redraw[next];
        size_t len = 0;
        char *const made = road_reshape_renumber(text, *size, r->first, r->last, r->added, &len);
        free(text);
        if (made == NULL) return NULL;
        text = made;
        *size = len;
    }
    if (numbering->list.splice_count == 0) return text;
    RoadReshapeList splices = numbering->list;
    for (int i = 0; i < splices.splice_count; ++i) splices.splice[i].at += added_before(numbering, splices.splice[i].at);
    size_t len = 0;
    char *const built = road_reshape_remap(&splices, text, *size, &len);
    free(text);
    if (built == NULL) return NULL;
    *size = len;
    return built;
}

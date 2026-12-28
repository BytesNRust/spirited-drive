#include "kit_unsaved.h"
#include "kit_points.h"

#include "kit_reshape.h"
#include "formats/tri.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"

#include <math.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TEXT_CAP = KIT_POINTS_MAX * 8 + 16 };

/* the stage's road: its node count and whether it closes on itself */
static int road(const char *kit, int stage, int *nodes, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    uint8_t *bytes = NULL;
    size_t size = 0;
    Tri tri;
    const int ok = track_kit_road(kit, stage, &bytes, &size, &err) && tri_open(&tri, bytes, size) == TRI_OK && tri.node_count > 2 * KIT_POINTS_SPACING;
    if (ok) *nodes = (int)tri.node_count;
    else snprintf(why, cap, "stage %d: %s", stage, err.message[0] != '\0' ? err.message : "the road does not read");
    free(bytes);
    return ok;
}

static void file_path(const char *kit, int stage, char *path, size_t cap)
{
    char rel[64], found[PATH_MAX];
    snprintf(rel, sizeof rel, "stage%d/%s", stage, KIT_POINTS_FILE);
    if (fsio_find_ci(kit, rel, found, sizeof found)) snprintf(path, cap, "%s", found);
    else snprintf(path, cap, "%s/%s", kit, rel);
}

int kit_points_load(const char *kit, int stage, KitPoints *points, char *why, size_t cap)
{
    int nodes = 0;
    points->count = 0;
    if (!road(kit, stage, &nodes, why, cap)) return 0;
    char path[PATH_MAX];
    file_path(kit, stage, path, sizeof path);
    ExchangeError err = { { 0 } };
    size_t len = 0;
    char *text = (char *)fsio_read_file(path, &len, &err);
    if (text == NULL) {   /* no file: the default points (the last one 2 nodes from its neighbour at least) */
        for (int n = 0; n < nodes - 2 && points->count < KIT_POINTS_MAX - 1; n += KIT_POINTS_SPACING) points->node[points->count++] = n;
        points->node[points->count++] = nodes - 1;
        return 1;
    }
    int ok = 1;
    for (char *line = text, *end; ok && line < text + len; line = end + 1) {
        if ((end = memchr(line, '\n', (size_t)(text + len - line))) == NULL) end = text + len;
        char *stop = line;
        const long node = strtol(line, &stop, 10);
        if (*line == '#' || stop == line) continue;
        ok = points->count < KIT_POINTS_MAX && node < nodes && node >= (points->count > 0 ? points->node[points->count - 1] + 2 : 0);
        if (ok) points->node[points->count++] = (int)node;
    }
    free(text);
    if (!ok || points->count < 2) {
        snprintf(why, cap, "stage%d/%s: the points must be nodes of the road, rising, 2 apart", stage, KIT_POINTS_FILE);
        return 0;
    }
    return 1;
}

int kit_points_movable(const KitPoints *points, int i) { return i > 0 && i < points->count - 1; }

/* point `i` changed by `by`'s amounts, the road following between its neighbours */
static int edit_point(const char *kit, int stage, int i, RoadReshape by, KitRoadHistory *history, char *why, size_t cap)
{
    KitPoints p;
    if (!kit_points_load(kit, stage, &p, why, cap)) return 0;
    if (!kit_points_movable(&p, i)) {
        snprintf(why, cap, "the road's first and last points stay where they are");
        return 0;
    }
    by.first = p.node[i - 1], by.at = p.node[i], by.last = p.node[i + 1];
    return kit_reshape_edit(kit, stage, &by, history, why, cap);
}

int kit_points_move(const char *kit, int stage, int i, double dx, double dz, KitRoadHistory *history, char *why, size_t cap)
{
    return edit_point(kit, stage, i, (RoadReshape){ .dx = dx, .dz = dz }, history, why, cap);
}

int kit_points_shape(const char *kit, int stage, int i, double dy, double bank, double width, KitRoadHistory *history, char *why, size_t cap)
{
    return edit_point(kit, stage, i, (RoadReshape){ .dy = dy, .bank = bank, .width = width }, history, why, cap);
}

static size_t format(const KitPoints *p, char *out)
{
    size_t n = (size_t)snprintf(out, TEXT_CAP, "node\n");
    for (int i = 0; i < p->count; ++i) n += (size_t)snprintf(out + n, TEXT_CAP - n, "%d\n", p->node[i]);
    return n;
}

/* `after` written as the stage's points, one step of the history back to `before` */
static int keep(const char *kit, int stage, const KitPoints *before, const KitPoints *after, KitRoadHistory *history, char *why, size_t cap)
{
    char path[PATH_MAX];
    file_path(kit, stage, path, sizeof path);
    ExchangeError err = { { 0 } };
    char *kept = strdup(path), *new_text = malloc(TEXT_CAP), *old_text = NULL;
    size_t old_len = 0;
    if (fsio_exists(path)) old_text = (char *)fsio_read_file(path, &old_len, &err);
    else if ((old_text = malloc(TEXT_CAP)) != NULL) old_len = format(before, old_text);
    const size_t new_len = new_text != NULL ? format(after, new_text) : 0;
    if (kept == NULL || old_text == NULL || new_len == 0 || !kit_unsaved_write(path, (const uint8_t *)new_text, new_len, 1, &err)) {
        snprintf(why, cap, "%s", err.message[0] != '\0' ? err.message : "out of memory");
        free(kept);
        free(old_text);
        free(new_text);
        return 0;
    }
    kit_road_remember(history, (KitRoadStep){ kept, (uint8_t *)old_text, (uint8_t *)new_text, old_len, new_len });
    return 1;
}

int kit_points_insert(const char *kit, int stage, int i, KitRoadHistory *history, char *why, size_t cap)
{
    KitPoints p;
    if (!kit_points_load(kit, stage, &p, why, cap)) return 0;
    if (i < 0 || i >= p.count - 1 || p.count == KIT_POINTS_MAX || p.node[i + 1] - p.node[i] < 4) {
        snprintf(why, cap, "no room for a point between these two");
        return 0;
    }
    KitPoints after = p;
    memmove(&after.node[i + 2], &after.node[i + 1], (size_t)(p.count - i - 1) * sizeof after.node[0]);
    after.node[i + 1] = (p.node[i] + p.node[i + 1]) / 2;
    ++after.count;
    return keep(kit, stage, &p, &after, history, why, cap);
}

int kit_points_remove(const char *kit, int stage, int i, KitRoadHistory *history, char *why, size_t cap)
{
    KitPoints p;
    if (!kit_points_load(kit, stage, &p, why, cap)) return 0;
    if (!kit_points_movable(&p, i)) {
        snprintf(why, cap, "the road's first and last points stay where they are");
        return 0;
    }
    KitPoints after = p;
    memmove(&after.node[i], &after.node[i + 1], (size_t)(p.count - i - 1) * sizeof after.node[0]);
    --after.count;
    return keep(kit, stage, &p, &after, history, why, cap);
}

int kit_road_limit(double ax, double az, double bx, double bz, double cx, double cz)
{
    const double a = hypot(bx - ax, bz - az), b = hypot(cx - bx, cz - bz), c = hypot(cx - ax, cz - az);
    if (a < 4.2 || a > 9.8 || b < 4.2 || b > 9.8) return KIT_ROAD_LIMIT;
    const double twice = fabs((bx - ax) * (cz - az) - (bz - az) * (cx - ax));
    if (twice < 1e-9) return KIT_ROAD_EASY;
    const double radius = a * b * c / (2 * twice);
    return radius < 23 ? KIT_ROAD_LIMIT : radius < 43 ? KIT_ROAD_TIGHT : KIT_ROAD_EASY;
}

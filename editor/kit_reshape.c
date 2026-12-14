#include "kit_reshape.h"

#include "formats/road_reshape.h"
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

int kit_reshape_apply(const char *kit, int stage, uint8_t *tri, size_t size, int *reshaped, char *why, size_t cap)
{
    char path[PATH_MAX];
    size_t len = 0;
    RoadReshapeList list;
    *reshaped = 0;
    char *text = read_list(kit, stage, path, sizeof path, &list, &len, why, cap);
    if (text == NULL) return 0;
    free(text);
    RoadReshapeReport report;
    ExchangeError err = { { 0 } };
    if (!road_reshape_apply(tri, size, &list, NULL, &report, &err)) {
        snprintf(why, cap, "stage%d/%s", stage, err.message);
        return 0;
    }
    *reshaped = report.moved > 0;
    return 1;
}

int kit_reshape_drag(const char *kit, int stage, int first, int at, int last, double dx, double dz, KitRoadHistory *history, char *why, size_t cap)
{
    char path[PATH_MAX];
    size_t len = 0;
    RoadReshapeList list;
    ExchangeError err = { { 0 } };
    char *before = read_list(kit, stage, path, sizeof path, &list, &len, why, cap);
    if (before == NULL) return 0;
    int e = 0;
    while (e < list.count && (list.edit[e].first != first || list.edit[e].at != at || list.edit[e].last != last)) ++e;
    if (e == ROAD_RESHAPE_MAX) {
        snprintf(why, cap, "stage%d/%s holds %d edits at most", stage, KIT_RESHAPE_FILE, ROAD_RESHAPE_MAX);
        free(before);
        return 0;
    }
    if (e == list.count) list.edit[list.count++] = (RoadReshape){ first, at, last, 0, 0 };
    list.edit[e].dx += dx, list.edit[e].dz += dz;

    /* the road it would make, before anything is written */
    uint8_t *road = NULL;
    size_t road_size = 0;
    RoadReshapeReport report;
    char *after = malloc(TEXT_CAP);
    char *kept = strdup(path);
    const size_t after_len = after != NULL ? road_reshape_format(&list, after, TEXT_CAP) : 0;
    int ok = after_len > 0 && kept != NULL && track_kit_road(kit, stage, &road, &road_size, &err) &&
             road_reshape_apply(road, road_size, &list, NULL, &report, &err) &&
             fsio_write_file(path, (const uint8_t *)after, after_len, 1, &err);
    free(road);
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

/* See library_picture.h. */
#include "library_picture.h"

#include "card_central.h"
#include "car_export.h"
#include "car_export_kit.h"
#include "formats/tri.h"
#include "studio/fsio.h"
#include "original_track.h"
#include "tweak.h"
#include "studio/track_project.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* the game's car the row is a Retouch of, by the base its working copy records, else by the names Studio gives that car's folders; NULL for a track or another car */
static const ExportCar *original_car(const LibraryRow *r)
{
    const ExportCar *car;
    for (int i = 0; (car = car_export_car(i)) != NULL; ++i) {
        char kit[LIBRARY_NAME], tweak[LIBRARY_NAME];
        car_export_kit_folder(i, kit, sizeof kit);
        tweak_id(car->folder, tweak, sizeof tweak);
        if (strcasecmp(r->base, car->file) == 0 || strcmp(r->id, tweak) == 0 || strcmp(r->id, kit) == 0) return car;
    }
    return NULL;
}

/* the stem of the original track: the working copy's original.ini, else what the tweak's name says */
static void track_stem(const LibraryRow *r, char *stem, size_t cap)
{
    if (original_track_stem_of(r->edits[0] != '\0' ? r->edits : r->dir, stem, cap)) return;
    const char *end = strstr(r->id, "-tweak");
    size_t n = 0;
    for (const char *c = r->id; c != end && *c != '\0' && n + 1 < cap; ++c) stem[n++] = (char)toupper((unsigned char)*c);
    stem[n] = '\0';
}

static int track_picture(const char *cd, const LibraryRow *r, uint8_t **png, size_t *len)
{
    char stem[16], rel[64], path[LIBRARY_PATH * 2];
    track_stem(r, stem, sizeof stem);
    snprintf(rel, sizeof rel, "SIMDATA/MISC/%s.TRI", stem);
    if (!fsio_find_ci(cd, rel, path, sizeof path)) return 0;
    ExchangeError err;
    size_t size = 0;
    uint8_t *data = fsio_read_file(path, &size, &err);
    if (data == NULL) return 0;
    Tri tri;
    FileSet set = { 0 };
    int ok = tri_open(&tri, data, size) == TRI_OK && track_card_picture(&tri, &set) && set.count == 1;
    if (ok) {
        *png = set.file[0].data, *len = set.file[0].size;
        set.file[0].data = NULL;   /* the caller's now */
    }
    fileset_free(&set);
    free(data);
    return ok;
}

int library_original_picture(const char *cd, const LibraryRow *r, uint8_t **png, size_t *len)
{
    if (cd[0] == '\0' || r->origin != LIBRARY_ORIGIN_RETOUCH) return 0;
    if (r->kind == LIBRARY_KIND_TRACK) return track_picture(cd, r, png, len);
    const ExportCar *car = original_car(r);
    char why[128];
    return car != NULL && card_central_car_png(cd, car->file, png, len, why, sizeof why);
}

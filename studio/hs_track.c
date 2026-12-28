#include "studio/hs_track.h"

#include "formats/hs_banks.h"
#include "formats/hs_road.h"
#include "formats/hs_terrain.h"
#include "studio/nfs2_dress.h"
#include "studio/nfs3.h"
#include "studio/track_new.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* the disc's folders; a track's place here gives its piece's stem, so only append */
static const char *const TRACKS[] = { "AQUATICA", "ATLANTIC", "COASTAL", "COUNTRY", "EMPIRE", "FRANCE", "GERMANY", "GT1", "GT2", "GT3", "HILLS", "HOMETOWN",
                                      "LOSTCANY", "PARK", "REDROCK", "ROCKYPAS", "SNOWY", "SUMMIT", "UK" };
enum { TRACK_COUNT = sizeof TRACKS / sizeof TRACKS[0] };

static int track_index(const char *track)
{
    for (int i = 0; i < TRACK_COUNT; ++i)
        if (strcasecmp(track, TRACKS[i]) == 0) return i;
    return -1;
}

int hs_track_known(const char *track) { return track_index(track) >= 0; }

const char *hs_track_folder(int number) { return number >= 0 && number < TRACK_COUNT ? TRACKS[number] : NULL; }

int hs_disc_tracks(const char *disc, int *numbers, int cap, ExchangeError *err)
{
    int found = 0;
    for (int number = 0; number < TRACK_COUNT && found < cap; ++number) {
        char rel[64];
        size_t size = 0;
        snprintf(rel, sizeof rel, "DATA/TRACKS/%s/TR.FRD", TRACKS[number]);
        ExchangeError absent = { { 0 } };
        uint8_t *frd = nfs3_disc_read(disc, rel, &size, &absent);
        if (frd != NULL) numbers[found++] = number;
        free(frd);
    }
    if (found == 0) exchange_fail(err, "%s: no DATA/TRACKS/<NAME> on the disc", disc);
    return found;
}

static int solid_picture(void *context, unsigned texture) { return ((const uint8_t *)context)[texture]; }

int hs_track_import(const char *disc, const char *track, const char *donor, const char *data, const char *id, const char *name, const char *piece, int force,
                    ExchangeError *err)
{
    const int index = track_index(track);
    if (index < 0) {
        exchange_fail(err, "'%s' is not a High Stakes track", track);
        return 0;
    }
    char rel[64], stem[8], lower[12], own_id[16], own_name[32];
    size_t i = 0;
    for (; TRACKS[index][i] != '\0' && i + 1 < sizeof lower; ++i) lower[i] = (char)tolower((unsigned char)TRACKS[index][i]);
    lower[i] = '\0';
    snprintf(rel, sizeof rel, "DATA/TRACKS/%s/TR.FRD", TRACKS[index]);
    snprintf(stem, sizeof stem, "H%03d", index);
    snprintf(own_id, sizeof own_id, "hs-%s", lower);
    lower[0] = (char)toupper((unsigned char)lower[0]);
    snprintf(own_name, sizeof own_name, "High Stakes %s", lower);

    size_t size = 0;
    uint8_t *frd = nfs3_disc_read(disc, rel, &size, err);
    if (frd == NULL) {
        if (err->message[0] == '\0') exchange_fail(err, "%s: the disc has no %s", disc, rel);
        return 0;
    }
    Nfs3RoadPoint *points = NULL;
    TrackGenNode *nodes = NULL;
    uint8_t *speeds = NULL;
    int point_count = 0, count = 0;
    double start[3] = { 0, 0, 0 };
    DiscLand land = { .start = start };
    Nfs2Dress *dress = NULL;
    int no_pictures = 0;
    int ok = hs_road_read(frd, size, &points, &point_count, err);
    if (ok) memcpy(start, points[0].position, sizeof start);
    ok = ok && hs_terrain_read(frd, size, &land.quads, err);
    /* the cliffs and banks leave the ground before it is laid: they are objects, with the disc's own shape */
    double (*middle)[3] = ok ? malloc(((size_t)point_count + 1) * sizeof *middle) : NULL;
    for (int k = 0; middle != NULL && k < point_count; ++k) memcpy(middle[k], points[k].position, sizeof middle[k]);
    uint8_t *solid = ok ? malloc(UINT16_MAX + 1) : NULL;
    uint8_t *unseen = ok ? calloc(UINT16_MAX + 1, 1) : NULL;
    double (*feet)[2] = ok ? malloc(((size_t)point_count + 1) * sizeof *feet) : NULL;
    if (solid != NULL) hs_dress_solid(disc, TRACKS[index], solid, unseen, UINT16_MAX + 1);
    if (ok && (middle == NULL || solid == NULL || unseen == NULL || feet == NULL || !hs_banks(&land.quads, (const double (*)[3])middle, point_count, solid_picture, solid, feet))) {
        ok = 0;
        exchange_fail(err, "out of memory");
    }
    /* the disc's invisible walls stand behind many of the cliffs it draws: the car has to hit what it sees */
    if (ok) nfs3_road_walls_to(points, point_count, (const double (*)[2])feet);
    free(feet);
    free(middle);
    free(solid);
    if (ok && land.quads.quad_count > 0 && (land.surface = nfs3_surface_new(&land.quads)) == NULL) {
        ok = 0;
        exchange_fail(err, "%s: the land cannot be laid out (out of memory, or a damaged file)", rel);
    }
    if (land.surface != NULL && unseen != NULL) nfs3_surface_pass(land.surface, unseen, UINT16_MAX + 1);
    ok = ok && nfs3_road_nodes(points, point_count, nfs3_road_segments(points, point_count), &nodes, &count, err);
    if (ok && (speeds = malloc(3 * (size_t)((count - 1) / 4))) == NULL) {
        ok = 0;
        exchange_fail(err, "out of memory");
    }
    if (ok) {
        nfs3_road_speeds(nodes, count, speeds);
        const TrackGenGround ground = {disc_land_height, &land, 1};   /* past the disc's land there is the sky */
        TrackNewDress art;
        if (land.surface != NULL) {
            dress = hs_dress_new(disc, TRACKS[index], &land.quads, land.surface, start, &no_pictures, err);
            ok = dress != NULL || no_pictures;
            if (dress != NULL) art = nfs2_dress_callbacks(dress);
        }
        ok = ok && track_new_ring(nodes, count, speeds, land.surface != NULL ? &ground : NULL, dress != NULL ? &art : NULL, donor, data, stem, id != NULL ? id : own_id, name != NULL ? name : own_name, piece, force, err);
    }
    nfs2_dress_free(dress);
    nfs3_surface_free(land.surface);
    free(unseen);
    nfs3_frd_free(&land.quads);
    free(frd);
    free(points);
    free(nodes);
    free(speeds);
    return ok;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio nfs3 track: the road of a track of the player's own Need for Speed III disc (formats/nfs3_road.h) as a circuit piece. The disc is only
 * read. The road, the ground, its pictures and the objects beside the road come from the disc. */
#include "studio/track_project.h"
#include "studio/nfs3.h"
#include "studio/hs_track.h"

#include "formats/nfs3_road.h"
#include "studio/nfs2_dress.h"
#include "studio/track_new.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define TRACK_USAGE "usage: tnfs-studio nfs3 track DISC TRKnnn|NAME PIECE [--donor SLOT] [--id ID] [--name NAME] [--data DIR] [--force]"

int nfs3_track_command(int argc, char **argv, ExchangeError *err)
{
    const char *disc = NULL, *track = NULL, *piece = NULL, *donor = "AL1", *id = NULL, *name = NULL, *data = "original";
    int force = 0;
    for (int i = 2; i < argc; ++i) {
        const int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--donor") == 0 && has_value) donor = argv[++i];
        else if (strcmp(argv[i], "--id") == 0 && has_value) id = argv[++i];
        else if (strcmp(argv[i], "--name") == 0 && has_value) name = argv[++i];
        else if (strcmp(argv[i], "--data") == 0 && has_value) data = argv[++i];
        else if (strcmp(argv[i], "--force") == 0) force = 1;
        else if (argv[i][0] != '-' && disc == NULL) disc = argv[i];
        else if (argv[i][0] != '-' && track == NULL) track = argv[i];
        else if (argv[i][0] != '-' && piece == NULL) piece = argv[i];
        else { exchange_fail(err, "unexpected argument '%s'; %s", argv[i], TRACK_USAGE); return 0; }
    }
    if (piece == NULL) { exchange_fail(err, TRACK_USAGE); return 0; }
    const int hs = hs_track_known(track);
    if (!hs && (strlen(track) != 6 || strncasecmp(track, "TRK", 3) != 0 || !isdigit((unsigned char)track[3]) || !isdigit((unsigned char)track[4]) ||
                !isdigit((unsigned char)track[5]))) {
        exchange_fail(err, "'%s' is not a track of the disc: TRK000, TRK001, ...", track);
        return 0;
    }
    char mod[1024];
    if (!track_project_begin(piece, force, mod, sizeof mod, err)) return 0;
    const int imported = hs ? hs_track_import(disc, track, donor, data, id, name, mod, force, err)
                            : nfs3_track_import(disc, atoi(track + 3), donor, data, id, name, mod, force, err);
    const int ok = track_project_end(imported, mod, 3, donor, name != NULL, piece, force, err);
    if (ok) printf("project %s: open its workspace in Studio to build its zip\n", piece);
    return ok;
}

enum { TRACK_NUMBERS = 64 };   /* the folders looked into: the game ships nine */

static void road_file(int number, char *rel, size_t cap) { snprintf(rel, cap, "GAMEDATA/TRACKS/TRK%03d/TR%02d.COL", number, number); }

int nfs3_disc_tracks(const char *disc, int *numbers, int cap, ExchangeError *err)
{
    int found = 0;
    for (int number = 0; number < TRACK_NUMBERS && found < cap; ++number) {
        char rel[64];
        size_t size = 0;
        road_file(number, rel, sizeof rel);
        ExchangeError absent = {{0}};
        uint8_t *col = nfs3_disc_read(disc, rel, &size, &absent);
        if (col != NULL) numbers[found++] = number;
        free(col);
    }
    if (found == 0) exchange_fail(err, "%s: no GAMEDATA/TRACKS/TRKnnn on the disc", disc);
    return found;
}

/* 1 with the land of the track's .FRD read, or none when the disc lacks the file; 0 with err when it is damaged */
static int read_land(const char *disc, int number, const double *start, DiscLand *land, ExchangeError *err)
{
    char rel[64];
    snprintf(rel, sizeof rel, "GAMEDATA/TRACKS/TRK%03d/TR%02d.FRD", number, number);
    *land = (DiscLand){ .start = start };
    size_t size = 0;
    ExchangeError absent = {{0}};
    uint8_t *frd = nfs3_disc_read(disc, rel, &size, &absent);
    if (frd == NULL) return 1;
    ExchangeError why = {{0}};
    int ok = nfs3_frd_read(frd, size, &land->quads, &why);
    free(frd);
    if (!ok) exchange_fail(err, "%s: %s", rel, why.message);
    else if ((land->surface = nfs3_surface_new(&land->quads)) == NULL) {
        ok = 0;
        exchange_fail(err, "%s: the land cannot be laid out (out of memory, or a damaged file)", rel);
    }
    return ok;
}

void nfs3_track_name(int number, char *out, size_t cap)
{
    static const char *const NAMES[] = { "Hometown", "Redrock Ridge", "Atlantica", "Rocky Pass", "Country Woods", "Lost Canyons", "Aquatica", "Summit",
                                         "Empire City" };
    if (number >= 0 && number < (int)(sizeof NAMES / sizeof NAMES[0])) snprintf(out, cap, "NFS III %s", NAMES[number]);
    else snprintf(out, cap, "NFS III TRK%03d", number);
}

int nfs3_track_import(const char *disc, int number, const char *donor, const char *data, const char *id, const char *name, const char *piece, int force,
                      ExchangeError *err)
{
    char rel[64], stem[8], own_id[16], own_name[32];
    road_file(number, rel, sizeof rel);
    snprintf(stem, sizeof stem, "N%03d", number);   /* a piece's stem must not begin like the CD's, and "TRK" does */
    snprintf(own_id, sizeof own_id, "nfs3-trk%03d", number);
    nfs3_track_name(number, own_name, sizeof own_name);

    size_t size = 0;
    uint8_t *col = nfs3_disc_read(disc, rel, &size, err);
    if (col == NULL) return 0;
    Nfs3RoadPoint *points = NULL;
    TrackGenNode *nodes = NULL;
    uint8_t *speeds = NULL;
    int point_count = 0, count = 0, no_pictures = 0;
    double start[3] = { 0, 0, 0 };
    DiscLand land = {0};
    Nfs2Dress *dress = NULL;
    int ok = nfs3_road_read(col, size, &points, &point_count, err);
    if (ok) memcpy(start, points[0].position, sizeof start);
    ok = ok && nfs3_road_nodes(points, point_count, nfs3_road_segments(points, point_count), &nodes, &count, err);
    ok = ok && read_land(disc, number, start, &land, err);
    if (ok && (speeds = malloc(3 * (size_t)((count - 1) / 4))) == NULL) {
        ok = 0;
        exchange_fail(err, "out of memory");
    }
    if (ok) {
        nfs3_road_speeds(nodes, count, speeds);
        const TrackGenGround ground = {disc_land_height, &land, 0};
        TrackNewDress art;
        if (land.surface != NULL) {
            dress = nfs3_dress_new(disc, number, &land.quads, land.surface, start, &no_pictures, err);
            ok = dress != NULL || no_pictures;
            if (dress != NULL) art = nfs2_dress_callbacks(dress);
        }
        ok = ok && track_new_ring(nodes, count, speeds, land.surface != NULL ? &ground : NULL, dress != NULL ? &art : NULL, donor, data, stem, id != NULL ? id : own_id, name != NULL ? name : own_name, piece, force, err);
    }
    nfs2_dress_free(dress);
    nfs3_surface_free(land.surface);
    nfs3_frd_free(&land.quads);
    free(col);
    free(speeds);
    free(points);
    free(nodes);
    return ok;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio nfs2 track: the road of a track of the player's own Need for Speed II SE disc (formats/nfs2_road.h) as a circuit piece. The disc is only read.
 * The road, the height of the land beside it and the ground's pictures come from the disc; the sky and what stands
 * beside the road are the donor's. */
#include "studio/nfs2.h"

#include "formats/nfs2_road.h"
#include "formats/nfs2_trk.h"
#include "formats/nfs3_surface.h"
#include "studio/nfs2_dress.h"
#include "studio/nfs3.h"
#include "studio/track_new.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define TRACK_USAGE "usage: tnfs-studio nfs2 track DISC TRnn PIECE [--donor SLOT] [--id ID] [--name NAME] [--data DIR] [--force]"

enum { GRADE_MOST = 62 };   /* percent: under the generator's 65, which resampling the eased road must stay within */
enum { TRACK_NUMBERS = 64 };   /* the files looked for: the game ships eight */

static void col_name(int number, char *rel, size_t cap) { snprintf(rel, cap, "GAMEDATA/TRACKS/SE/TR%02d.COL", number); }

/* The road of a track as the generator's nodes. 1 and *nodes (*count); *eased the ramps that were too steep; *over 1 when it goes over itself (at
 * *a and *b), which is no error: 0 with err when it cannot be read. */
typedef struct {
    TrackGenNode *nodes;
    int count, eased, over, a, b;
    double start[3];   /* the nodes' origin, in the disc's metres */
} Road;

static int read_road(const char *disc, int number, Road *road, ExchangeError *err)
{
    char rel[64];
    col_name(number, rel, sizeof rel);
    memset(road, 0, sizeof *road);
    size_t size = 0;
    uint8_t *col = nfs3_disc_read(disc, rel, &size, err);
    if (col == NULL) return 0;
    Nfs3RoadPoint *points = NULL;
    int point_count = 0;
    int ok = nfs2_road_read(col, size, &points, &point_count, err);
    if (ok) road->eased = nfs2_road_tame_grades(points, point_count, GRADE_MOST);
    if (ok) memcpy(road->start, points[0].position, sizeof road->start);
    ok = ok && nfs3_road_nodes(points, point_count, nfs3_road_segments(points, point_count), &road->nodes, &road->count, err);
    if (ok) road->over = nfs2_road_crossing(road->nodes, road->count, &road->a, &road->b);
    free(col);
    free(points);
    return ok;
}

/* the land of a track's .TRK, looked up in the nodes' axes */
typedef struct {
    Nfs3Frd quads;
    Nfs3Surface *surface;   /* NULL: the disc has no .TRK */
    const double *start;
} Land;

static int land_height(void *context, double x, double z, double near_y, double *y)
{
    const Land *land = context;
    int quad;
    if (!nfs3_surface_at(land->surface, x + land->start[0], z + land->start[2], near_y + land->start[1], y, &quad)) return 0;
    *y -= land->start[1];
    return 1;
}

/* 1 with the land read, or none when the disc lacks the file; 0 with err when it is damaged */
static int read_land(const char *disc, int number, const double *start, Land *land, ExchangeError *err)
{
    char rel[64];
    snprintf(rel, sizeof rel, "GAMEDATA/TRACKS/SE/TR%02d.TRK", number);
    *land = (Land){ .start = start };
    size_t size = 0;
    ExchangeError absent = {{0}};
    uint8_t *trk = nfs3_disc_read(disc, rel, &size, &absent);
    if (trk == NULL) return 1;
    ExchangeError why = {{0}};
    int ok = nfs2_trk_read(trk, size, &land->quads, &why);
    free(trk);
    if (!ok) exchange_fail(err, "%s: %s", rel, why.message);
    else if ((land->surface = nfs3_surface_new(&land->quads)) == NULL) {
        ok = 0;
        exchange_fail(err, "%s: the land cannot be laid out (out of memory, or a damaged file)", rel);
    }
    return ok;
}

int nfs2_disc_tracks(const char *disc, int *numbers, int *refused, int cap, ExchangeError *err)
{
    int found = 0;
    for (int number = 0; number < TRACK_NUMBERS && found < cap; ++number) {
        char rel[64];
        size_t size = 0;
        col_name(number, rel, sizeof rel);
        ExchangeError absent = {{0}};
        uint8_t *col = nfs3_disc_read(disc, rel, &size, &absent);
        if (col == NULL) continue;
        free(col);
        Road road;
        ExchangeError unread = {{0}};
        refused[found] = !read_road(disc, number, &road, &unread);
        numbers[found++] = number;
        free(road.nodes);
    }
    if (found == 0) exchange_fail(err, "%s: no GAMEDATA/TRACKS/SE/TRnn.COL on the disc", disc);
    return found;
}

int nfs2_track_import(const char *disc, int number, const char *donor, const char *data, const char *id, const char *name, const char *piece, int force,
                      int *over, ExchangeError *err)
{
    char stem[8], own_id[16], own_name[32];
    snprintf(stem, sizeof stem, "S%03d", number);   /* a piece's stem must not begin like the CD's, and "TR" does */
    snprintf(own_id, sizeof own_id, "nfs2-tr%02d", number);
    snprintf(own_name, sizeof own_name, "NFS II TR%02d", number);

    Road road;
    if (over != NULL) *over = 0;
    uint8_t *speeds = NULL;
    Land land = {0};
    Nfs2Dress *dress = NULL;
    int no_pictures = 0;
    int ok = read_road(disc, number, &road, err);
    ok = ok && read_land(disc, number, road.start, &land, err);
    if (ok && (speeds = malloc(3 * (size_t)((road.count - 1) / 4))) == NULL) {
        ok = 0;
        exchange_fail(err, "out of memory");
    }
    if (ok) {
        nfs3_road_speeds(road.nodes, road.count, speeds);
        const TrackGenGround ground = {land_height, &land};
        TrackNewDress art;
        if (land.surface != NULL) {
            dress = nfs2_dress_new(disc, number, &land.quads, land.surface, road.start, &no_pictures, err);
            ok = dress != NULL || no_pictures;
            if (dress != NULL) art = nfs2_dress_callbacks(dress);
        }
        ok = ok && track_new_ring(road.nodes, road.count, speeds, land.surface != NULL ? &ground : NULL, dress != NULL ? &art : NULL, donor, data, stem, id != NULL ? id : own_id, name != NULL ? name : own_name, piece, force, err);
    }
    if (ok && over != NULL) *over = road.over;
    if (ok && road.over) printf("TR%02d goes over itself (points %d and %d): the ground where it crosses may look or drive wrong\n", number, road.a, road.b);
    if (ok && road.eased > 0) printf("TR%02d has ramps too steep for the game: their height is spread over the road around them\n", number);
    nfs2_dress_free(dress);
    nfs3_surface_free(land.surface);
    nfs3_frd_free(&land.quads);
    free(speeds);
    free(road.nodes);
    return ok;
}

int nfs2_track_command(int argc, char **argv, ExchangeError *err)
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
        else return exchange_fail(err, "unexpected argument '%s'; %s", argv[i], TRACK_USAGE), 0;
    }
    if (piece == NULL) return exchange_fail(err, TRACK_USAGE), 0;
    if (strlen(track) != 4 || strncasecmp(track, "TR", 2) != 0 || !isdigit((unsigned char)track[2]) || !isdigit((unsigned char)track[3]))
        return exchange_fail(err, "'%s' is not a track of the disc: TR00, TR02, ...", track), 0;
    return nfs2_track_import(disc, atoi(track + 2), donor, data, id, name, piece, force, NULL, err);
}

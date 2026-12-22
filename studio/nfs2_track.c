/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio nfs2 track: the road of a track of the player's own Need for Speed II SE disc (formats/nfs2_road.h) as a circuit piece. The disc is only read.
 * The road comes from the disc; the ground, the art and the objects are the donor's. */
#include "studio/nfs2.h"

#include "formats/nfs2_road.h"
#include "studio/nfs3.h"
#include "studio/track_new.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define TRACK_USAGE "usage: tnfs-studio nfs2 track DISC TRnn PIECE [--donor SLOT] [--id ID] [--name NAME] [--data DIR] [--force]"

enum { GRADE_MOST = 62 };   /* percent: under the generator's 65, which resampling the eased road must stay within */

static int import(const char *disc, int number, const char *donor, const char *data, const char *id, const char *name, const char *piece, int force,
                  ExchangeError *err)
{
    char rel[64], stem[8], own_id[16], own_name[32];
    snprintf(rel, sizeof rel, "GAMEDATA/TRACKS/SE/TR%02d.COL", number);
    snprintf(stem, sizeof stem, "S%03d", number);   /* a piece's stem must not begin like the CD's, and "TR" does */
    snprintf(own_id, sizeof own_id, "nfs2-tr%02d", number);
    snprintf(own_name, sizeof own_name, "NFS II TR%02d", number);

    size_t size = 0;
    uint8_t *col = nfs3_disc_read(disc, rel, &size, err);
    if (col == NULL) return 0;
    Nfs3RoadPoint *points = NULL;
    TrackGenNode *nodes = NULL;
    uint8_t *speeds = NULL;
    int point_count = 0, count = 0, a = 0, b = 0, eased = 0;
    int ok = nfs2_road_read(col, size, &points, &point_count, err);
    if (ok) eased = nfs2_road_tame_grades(points, point_count, GRADE_MOST);
    ok = ok && nfs3_road_nodes(points, point_count, nfs3_road_segments(points, point_count), &nodes, &count, err);
    if (ok && nfs2_road_crossing(nodes, count, &a, &b)) {
        ok = 0;
        exchange_fail(err, "TR%02d goes over itself (points %d and %d), which the game's ground cannot do: it cannot be imported", number, a, b);
    }
    if (ok && (speeds = malloc(3 * (size_t)((count - 1) / 4))) == NULL) {
        ok = 0;
        exchange_fail(err, "out of memory");
    }
    if (ok) {
        nfs3_road_speeds(nodes, count, speeds);
        ok = track_new_ring(nodes, count, speeds, donor, data, stem, id != NULL ? id : own_id, name != NULL ? name : own_name, piece, force, err);
    }
    if (ok && eased > 0) printf("TR%02d has ramps too steep for the game: their height is spread over the road around them\n", number);
    free(col);
    free(speeds);
    free(points);
    free(nodes);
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
    return import(disc, atoi(track + 2), donor, data, id, name, piece, force, err);
}

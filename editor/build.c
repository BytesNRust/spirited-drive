#define _POSIX_C_SOURCE 200809L   /* mkdir, rename, fork */
#include "build.h"
#include "project_art.h"

#include "light_track.h"
#include "studio/track_kit_object.h"

#include "formats/exchange.h"
#include "formats/mod_ini.h"
#include "formats/chunk.h"
#include "formats/fam_build.h"
#include "formats/track_gen.h"
#include "formats/track_piece.h"
#include "formats/track_template.h"
#include "formats/track_trace.h"
#include "formats/validate.h"
#include "formats/zip.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#if !defined(_WIN32)
#include <sys/wait.h>
#include <unistd.h>
#endif

enum {
    PATH_LEN = 4096,
    INFO_TEXT_MAX = 4096
};

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    uint8_t *data = NULL;
    if (fseek(f, 0, SEEK_END) == 0) {
        const long n = ftell(f);
        if (n >= 0 && fseek(f, 0, SEEK_SET) == 0) {
            data = malloc(n > 0 ? (size_t)n : 1);
            if (data != NULL && fread(data, 1, (size_t)n, f) == (size_t)n) {
                *size = (size_t)n;
            } else {
                free(data);
                data = NULL;
            }
        }
    }
    fclose(f);
    return data;
}

static int write_file(const char *path, const uint8_t *data, size_t size)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;
    const int ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

/* the road's nodes, refused while one breaks a limit: the nodes are malloc'd into *nodes (count in *count) */
/* the generator's own refusal of the nodes (track_generate_check_turned, or _ring for a circuit, on the generic template) */
static int generator_takes(const TrackGenNode *nodes, int count, int circuit, char *why, size_t why_cap)
{
    ExchangeError err;
    memset(&err, 0, sizeof err);
    uint8_t *tmpl = NULL;
    size_t tmpl_len = 0;
    const int ok = track_template_generic(&tmpl, &tmpl_len, &err) &&
                   (circuit ? track_generate_check_ring : track_generate_check_turned)(nodes, count, tmpl, tmpl_len, &err);
    if (!ok) snprintf(why, why_cap, "%s", err.message);
    free(tmpl);
    return ok;
}

int build_road_check(const TrackGenNode *nodes, int count, int circuit, char *why, size_t why_cap)
{
    TraceFlags *flags = calloc((size_t)count, sizeof *flags);
    if (flags == NULL) {
        snprintf(why, why_cap, "out of memory");
        return 0;
    }
    track_trace_flags(nodes, count, flags);
    int ok = 1;
    for (int i = 0; ok && i < count; ++i) {
        if (flags[i] & TRACE_FLAG_TURN) {
            snprintf(why, why_cap, "point %d turns more than %g degrees from the point before", i, TRACE_TURN_MAX_DEGREES);
            ok = 0;
        } else if (flags[i] & TRACE_FLAG_RADIUS) {
            snprintf(why, why_cap, "the curve at point %d is tighter than %g m", i, TRACE_METRES(TRACE_RADIUS_MIN));
            ok = 0;
        } else if (flags[i] & TRACE_FLAG_WALL_FAR) {
            snprintf(why, why_cap, "a barrier at point %d is more than %g m from the centre: bring it nearer the road or narrow the road", i, TRACE_WALL_FAR_M);
            ok = 0;
        } else if (flags[i] & TRACE_FLAG_BANK_LIMIT) {
            snprintf(why, why_cap, "point %d banks more than %g degrees: the most the game's road takes", i, TRACE_BANK_MAX_DEG);
            ok = 0;
        } else if (flags[i] & TRACE_FLAG_GRADE_LIMIT) {
            snprintf(why, why_cap, "point %d %s more than %g %%: the most the game's road takes", i, nodes[i].grade >= 0 ? "climbs" : "descends", TRACK_GEN_GRADE_MAX_PERCENT);
            ok = 0;
        }
    }
    free(flags);
    return ok && generator_takes(nodes, count, circuit, why, why_cap);
}

/* the road's nodes, refused while one breaks a limit: the nodes are malloc'd into *nodes (count in *count) */
static int road_nodes(const Trace *t, TrackGenNode **nodes, int *count, char *why, size_t why_cap)
{
    ExchangeError err;
    memset(&err, 0, sizeof err);
    if (!(t->width >= PROJECT_WIDTH_MIN && t->width <= PROJECT_WIDTH_MAX)) {
        snprintf(why, why_cap, "width %g is outside %d..%d", t->width, PROJECT_WIDTH_MIN, PROJECT_WIDTH_MAX);
        return 0;
    }
    if (!(t->closed ? track_trace_ring_nodes_keyed : track_trace_nodes_keyed)(t->points, t->count, t->width, t->keys, t->key_count, nodes, count, &err)) {
        snprintf(why, why_cap, "%s", err.message);
        return 0;
    }
    if (build_road_check(*nodes, *count, t->closed, why, why_cap)) return 1;
    free(*nodes);
    *nodes = NULL;
    return 0;
}

/* the card of the piece, its keys the generator writes and the author line; 1 with `info` parsed */
int build_card(const Project *p, double length_m, int circuit, uint8_t *text, size_t cap, size_t *len, ModInfo *info, char *why, size_t why_cap)
{
    char head[MOD_INI_MAX_SIZE], texts[MOD_INI_MAX_SIZE];
    const char *name = p->name[0] != '\0' ? p->name : p->id;
    int edge_known = p->edge[0] == '\0';
    for (int i = 0; PROJECT_EDGES[i] != NULL; ++i) edge_known |= strcmp(p->edge, PROJECT_EDGES[i]) == 0;
    if (!edge_known) {
        snprintf(why, why_cap, "edge=%s is not grass, gravel, sand, snow, dirt or water", p->edge);
        return 0;
    }
    char length[32];
    if (p->length[0] != '\0') snprintf(length, sizeof length, "%s", p->length);
    else if (length_m > 0) snprintf(length, sizeof length, "%.1f km", length_m / 1000);
    else length[0] = '\0';
    /* port (studio P2): the track's own traits keys, as project.ini has them */
    const struct {
        const char *key, *value;
    } own[] = { { "traffic", p->traffic }, { "police", p->police }, { "police_car", p->police_car },
                { "ground", p->ground },
                { "sound_gravel", p->sound_gravel }, { "sound_water", p->sound_water }, { "rally_dust", p->rally_dust },
                { "start", circuit ? "" : p->start }, { "run_off", circuit ? "" : p->run_off }, { "splits", p->splits } };
    char keys[512] = "";
    for (size_t i = 0, at = 0; i < sizeof own / sizeof own[0]; ++i)
        if (own[i].value[0] != '\0') at += (size_t)snprintf(keys + at, sizeof keys - at, "%s=%s\n", own[i].key, own[i].value);
    const int head_len = snprintf(head, sizeof head, "id=%s\nname=%s\nversion=0.1\ntype=track\nstem=%s\nkind=%s\nsegments=1\nroad=%s\nedge=%s\n%s%s%s%s%s%s%s%s%s%s%s%s%s",
                 p->id, name, p->stem, circuit ? "circuit" : "stage", p->road[0] != '\0' ? p->road : "asphalt", p->edge[0] != '\0' ? p->edge : "grass",
                 circuit ? "laps=" : "", circuit ? (p->laps[0] != '\0' ? p->laps : "long") : "", circuit ? "\n" : "",
                 /* a circuit races as no track of the CD's: its card has no traits_from */
                 !circuit && p->traits_from[0] != '\0' ? "traits_from=" : "", !circuit ? p->traits_from : "", !circuit && p->traits_from[0] != '\0' ? "\n" : "",
                 p->times[0] != '\0' ? "times=" : "", p->times, p->times[0] != '\0' ? "\n" : "",
                 length[0] != '\0' ? "length=" : "", length, length[0] != '\0' ? "\n" : "", keys);
    if (head_len < 0 || head_len >= (int)sizeof head ||
        !mod_ini_text_keys(p->author, p->description, texts, sizeof texts)) {
        snprintf(why, why_cap, "the card does not fit mod.ini");
        return 0;
    }
    const int n = snprintf((char *)text, cap, "%s%s%s%s%s", head, texts, p->licence[0] != '\0' ? "licence=" : "", p->licence, p->licence[0] != '\0' ? "\n" : "");
    if (n < 0 || (size_t)n >= cap) {
        snprintf(why, why_cap, "the card does not fit mod.ini");
        return 0;
    }
    *len = (size_t)n;
    return mod_ini_parse(text, *len, info, why, why_cap);
}

/* the piece's files of `set` and its card, as the zip's entries (mod.ini first) in `pack` */
static int pack_piece(const FileSet *set, const uint8_t *card, size_t card_len, FileSet *pack, char *why, size_t why_cap)
{
    fileset_init(pack);
    if (!fileset_add(pack, "mod.ini", card, card_len)) {
        snprintf(why, why_cap, "cannot add mod.ini");
        return 0;
    }
    for (size_t i = 0; i < set->count; ++i) {
        if (!fileset_add(pack, set->file[i].name, set->file[i].data, set->file[i].size)) {
            snprintf(why, why_cap, "cannot add %s", set->file[i].name);
            return 0;
        }
    }
    return 1;
}

static int write_zip(const char *dir, const char *id, const FileSet *pack, char *zip, size_t zip_cap, char *why, size_t why_cap)
{
    size_t size = 0;
    uint8_t *bytes = zip_write_stored(pack, &size);
    if (bytes == NULL) {
        snprintf(why, why_cap, "the piece does not fit a zip");
        return 0;
    }
    char build[PATH_LEN], path[PATH_LEN], tmp[PATH_LEN];
    snprintf(build, sizeof build, "%s/build", dir);
    if (mkdir(build, 0777) != 0 && errno != EEXIST) {
        snprintf(why, why_cap, "%s: %s", build, strerror(errno));
        free(bytes);
        return 0;
    }
    snprintf(path, sizeof path, "%s/%s.zip", build, id);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    const int ok = write_file(tmp, bytes, size) && rename(tmp, path) == 0;
    free(bytes);
    if (!ok) {
        snprintf(why, why_cap, "%s: cannot write it", path);
        return 0;
    }
    snprintf(zip, zip_cap, "%s", path);
    return 1;
}

static void art_path(const Project *p, const char *dir, char *art, size_t cap)
{
    if (p->art[0] == '/') snprintf(art, cap, "%s", p->art);
    else snprintf(art, cap, "%s/%s", dir, p->art);
}

int build_scenery_pictures(const Project *p, const char *dir, TrackSceneryPicture *out, int cap, char *why, size_t why_cap)
{
    char art[PATH_LEN];
    art_path(p, dir, art, sizeof art);
    size_t art_len = 0;
    char what[200] = "";
    uint8_t *fam = project_art_fam_built(dir, art, project_models_removed(p), &art_len, what, sizeof what);
    if (fam == NULL) {
        snprintf(why, why_cap, "%s: cannot read the art (%s)", art, what);
        return -1;
    }
    int count = track_scenery_pictures(fam, art_len, out, cap);
    const int own = track_kit_object_count(dir, 1);
    Chunk root, objects;
    if (own > 0 && chunk_open(&root, fam, art_len) == CHUNK_OK && chunk_child(&root, FAM_CHILD_OBJECTS, &objects) == CHUNK_OK) {
        /* the project's models, the art's last objects, at the pictures from TRACK_SCENERY_BITMAPS_MAX up; one taken out is not in the art */
        for (; count < TRACK_SCENERY_BITMAPS_MAX && count < cap; ++count) out[count] = (TrackSceneryPicture){ 0, 0, 0 };
        int kept = 0;
        for (int k = 0; k < own; ++k) kept += !project_model_removed(p, k);
        int next = (int)objects.count - kept;
        for (int k = 0; k < own && count < cap; ++k, ++count) out[count] = (TrackSceneryPicture){ 0, 0, project_model_removed(p, k) ? 0 : ++next };
    }
    free(fam);
    return count;
}

/* build_road_tri, and the road's node count */
static int road_tri(const Trace *t, const TrackSceneryPicture *pictures, int picture_count, uint8_t **tri, size_t *len, int *node_count, char *why, size_t why_cap)
{
    TrackGenNode *nodes = NULL;
    int count = 0;
    *tri = NULL;
    *len = 0;
    *node_count = 0;
    if (!road_nodes(t, &nodes, &count, why, why_cap)) return 0;
    size_t tmpl_len = 0;
    uint8_t *tmpl = NULL;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    int ok = track_template_generic(&tmpl, &tmpl_len, &err);
    if (ok) ok = (t->closed ? track_generate_ring_turned : track_generate_nodes_turned)(nodes, count, tmpl, tmpl_len, tri, len, &err);
    free(tmpl);
    free(nodes);
    if (ok && t->scenery_count > 0) ok = track_scenery_room(tri, len, picture_count, t->scenery_count, &err) && track_scenery_place(*tri, *len, t->scenery, t->scenery_count, pictures, picture_count, &err);
    if (ok) {
        *node_count = count;
        return 1;
    }
    snprintf(why, why_cap, "%s", err.message);
    free(*tri);
    *tri = NULL;
    *len = 0;
    return 0;
}

int build_road_tri(const Trace *t, const TrackSceneryPicture *pictures, int picture_count, uint8_t **tri, size_t *len, char *why, size_t why_cap)
{
    int count;
    return road_tri(t, pictures, picture_count, tri, len, &count, why, why_cap);
}

/* the circuit's length is the way round its loop, the way back to point 0 with it */
static double road_length(const Trace *t)
{
    double length = track_trace_length(t->points, t->count);
    TrackGenNode *nodes = NULL;
    int count = 0;
    char why[1];
    if (!t->closed || !road_nodes(t, &nodes, &count, why, sizeof why)) return length;
    double *dist = calloc((size_t)count, sizeof *dist);
    if (dist != NULL) {
        track_trace_distances(nodes, count, dist);
        length = dist[count - 1];
        free(dist);
    }
    free(nodes);
    return length;
}

/* the piece's four files into `set`: the TRI made from the road, the INFO, and the stage's art (a FAM, read from `art`) as the two day
 * FAMs of the game's two languages */
static int piece_files(const Project *p, const char *dir, const uint8_t *tri, size_t tri_len, FileSet *set, char *why, size_t why_cap)
{
    char paths[TRACK_PIECE_FILES][TRACK_PIECE_PATH], art[PATH_LEN];
    track_piece_paths(p->stem, 1, paths);
    if (p->art[0] == '\0') {
        snprintf(why, why_cap, "set art= in project.ini: a stage's FAM (a new project copies the editor's generic one as GENERIC.FAM; this editor has none beside it)");
        return 0;
    }
    art_path(p, dir, art, sizeof art);
    size_t art_len = 0;
    char what[200] = "";
    uint8_t *fam = project_art_fam_built(dir, art, project_models_removed(p), &art_len, what, sizeof what);
    if (fam == NULL) {
        snprintf(why, why_cap, "%s: cannot read the art (%s)", art, what);
        return 0;
    }
    char info_text[INFO_TEXT_MAX];
    ExchangeError err = { { 0 } };
    if (!track_template_check_fence_art(fam, art_len, tri, tri_len, &err)) {   /* a fence picture the art lacks (the fence step): said, not built */
        snprintf(why, why_cap, "%s: %s", art, err.message);
        free(fam);
        return 0;
    }
    int ok = fileset_add(set, paths[0], tri, tri_len) && fileset_add(set, paths[2], fam, art_len) && fileset_add(set, paths[3], fam, art_len);
    free(fam);
    if (!ok) snprintf(why, why_cap, "cannot add the piece's files");
    if (ok) {
        const size_t n = project_sky_info(dir, info_text, sizeof info_text);
        ok = fileset_add(set, paths[1], (const uint8_t *)info_text, n);
        if (!ok) snprintf(why, why_cap, "cannot add %s", paths[1]);
    }
    return ok;
}

/* the project's light file (the Light step), when there is one, into `set`; refused when a line of it does not fit the road of `nodes` nodes, which the game would ignore */
static int piece_light_file(const char *dir, const char *name, unsigned nodes, FileSet *set, char *why, size_t why_cap)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/light/%s", dir, name);
    size_t len = 0;
    uint8_t *text = read_file(path, &len);
    if (text == NULL) return 1;   /* no Light step yet: the game makes this track's light */
    LightTrack light;
    char bad[LT_WHY] = "";
    int ok = light_track_parse((const char *)text, len, nodes, &light, bad, sizeof bad);
    if (ok) {
        const int line = light_track_first_bad(&light);
        if (line != 0) snprintf(bad, sizeof bad, "line %d does not fit the road (%u nodes)", line, nodes), ok = 0;
        light_track_free(&light);
    }
    if (!ok) snprintf(why, why_cap, "%s: %s", path, bad);
    else if (!fileset_add(set, name, text, len)) snprintf(why, why_cap, "cannot add %s", name), ok = 0;
    free(text);
    return ok;
}

/* the track's light file and, when the second light engine has made its own, that one */
static int piece_light(const Project *p, const char *dir, unsigned nodes, FileSet *set, char *why, size_t why_cap)
{
    char name[TRACK_PIECE_PATH], name2[TRACK_PIECE_PATH + 16];
    snprintf(name, sizeof name, "track_light/%s1.txt", p->stem);
    snprintf(name2, sizeof name2, "track_light/%s1.engine2.txt", p->stem);
    return piece_light_file(dir, name, nodes, set, why, why_cap) && piece_light_file(dir, name2, nodes, set, why, why_cap);
}

int build_project(const char *dir, const Project *p, const Trace *t, char *zip, size_t zip_cap, char *why, size_t why_cap)
{
    TrackSceneryPicture pictures[TRACK_SCENERY_OWN_MAX];
    int picture_count = 0;
    if (t->scenery_count > 0) {
        picture_count = build_scenery_pictures(p, dir, pictures, TRACK_SCENERY_OWN_MAX, why, why_cap);
        if (picture_count < 0) return 0;
    }
    uint8_t *tri = NULL;
    size_t tri_len = 0;
    int count = 0;
    int ok = road_tri(t, pictures, picture_count, &tri, &tri_len, &count, why, why_cap);
    if (!ok) return 0;
    const double length = road_length(t);
    FileSet set;
    fileset_init(&set);
    if (ok) ok = piece_files(p, dir, tri, tri_len, &set, why, why_cap);
    free(tri);
    if (ok) ok = piece_light(p, dir, (unsigned)count, &set, why, why_cap);
    uint8_t card[MOD_INI_MAX_SIZE];
    size_t card_len = 0;
    ModInfo info;
    if (ok) ok = build_card(p, length, t->closed, card, sizeof card, &card_len, &info, why, why_cap);
    if (ok) {
        Report report;
        report_init(&report);
        if (!track_piece_check(&info, &set, NULL, &report)) {
            char text[512];
            report_text(&report, VALIDATE_COMPATIBLE, text, sizeof text);
            snprintf(why, why_cap, "the piece is not good: %s", text);
            ok = 0;
        }
        report_free(&report);
    }
    FileSet pack;
    if (ok) ok = pack_piece(&set, card, card_len, &pack, why, why_cap);
    if (ok) {
        ok = write_zip(dir, p->id, &pack, zip, zip_cap, why, why_cap);
        fileset_free(&pack);
    }
    fileset_free(&set);
    return ok;
}

void install_command_text(const char *game, const char *zip, const char *user_dir, char *out, size_t cap)
{
    if (user_dir[0] != '\0') snprintf(out, cap, "%s --user %s --install %s", game, user_dir, zip);
    else snprintf(out, cap, "%s --install %s", game, zip);
}

int install_zip(const char *game, const char *zip, const char *user_dir, char *why, size_t why_cap)
{
#if defined(_WIN32)
    char command[2 * PATH_LEN + 64];
    install_command_text(game, zip, user_dir, command, sizeof command);
    snprintf(why, why_cap, "install runs the game from a shell here: %s", command);
    return 0;
#else
    const pid_t pid = fork();
    if (pid < 0) {
        snprintf(why, why_cap, "cannot start %s: %s", game, strerror(errno));
        return 0;
    }
    if (pid == 0) {
        if (user_dir[0] != '\0') execl(game, game, "--user", user_dir, "--install", zip, (char *)NULL);
        else execl(game, game, "--install", zip, (char *)NULL);   /* the game's own player folder */
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        snprintf(why, why_cap, "waiting for %s failed", game);
        return 0;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return 1;
    snprintf(why, why_cap, "%s --install stopped with status %d", game, WIFEXITED(status) ? WEXITSTATUS(status) : -1);
    return 0;
#endif
}

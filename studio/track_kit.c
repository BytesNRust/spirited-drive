/* See track_kit.h. */
#include "studio/track_kit.h"
#include "studio/track_kit_object.h"

#include "formats/mod_ini.h"
#include "formats/resource_exchange.h"
#include "formats/road_redraw.h"
#include "formats/road_reshape.h"
#include "formats/tri.h"
#include "formats/track_kit_paths.h"
#include "formats/track_piece.h"
#include "formats/limits.h"
#include "formats/validate.h"
#include "studio/car_kit.h"
#include "studio/fsio.h"
#include "studio/mod_pack.h"

#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define KIT_USAGE "usage: tnfs-studio track kit --from AL|CL|CY|TR1..TR7 --id ID --stem STEM --out DIR [--name NAME] [--data DIR] [--port-data DIR]"
#define BUILD_USAGE "usage: tnfs-studio track build KIT_DIR"

/* the point-to-point tracks of the CD, and the word the card's traits_from says for each; its circuits (track_kit_is_circuit) take none */
static const struct { const char *stem, *traits; } BASES[] = { { "AL", "alpine" }, { "CL", "coastal" }, { "CY", "city" } };

static const char README[] =
    "A track kit: the sources of a track of your own, made from one of the CD's.\n"
    "\n"
    "stage<n>/road/       the road, the scenery and the terrain as tables (TSV)\n"
    "stage<n>/art/        the art banks, their pictures as PNG\n"
    "stage<n>/info.txt, light.txt, masks/   the track's text and the port's light and masks\n"
    "base/                the files the tables and pictures are laid over: do not edit them\n"
    "mod.ini              the card of the track\n"
    "\n"
    "tnfs-studio track build <this folder> makes build/piece/ and build/<id>.zip.\n";

typedef struct {
    const char *from, *id, *stem, *out, *name, *data, *port;
} Args;

static int has_files(const char *dir)
{
    DIR *d = opendir(dir);
    if (d == NULL) return 0;
    int any = 0;
    for (struct dirent *e; !any && (e = readdir(d)) != NULL;) any = strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0;
    closedir(d);
    return any;
}

/* the bytes of `path` into `set` as `name` */
static int add_bytes(const char *path, FileSet *set, const char *name, ExchangeError *err)
{
    size_t size = 0;
    uint8_t *data = fsio_read_file(path, &size, err);
    if (data == NULL) return 0;
    if (!fileset_add_owned(set, name, data, size)) { free(data); exchange_fail(err, "cannot add %s", name); return 0; }
    return 1;
}

/* the PNGs of the folder `dir` into `set` under `prefix` (whatever else a file browser left there is not the track's) */
int track_kit_add_pictures(const char *dir, FileSet *set, const char *prefix, ExchangeError *err)
{
    FileSet tree;
    fileset_init(&tree);
    int ok = fsio_read_tree(dir, &tree, err);
    for (size_t i = 0; ok && i < tree.count; ++i) {
        const size_t n = strlen(tree.file[i].name);
        if (n <= 4 || strcasecmp(tree.file[i].name + n - 4, ".png") != 0) continue;
        char name[PATH_MAX];
        snprintf(name, sizeof name, "%s/%s", prefix, tree.file[i].name);
        ok = fileset_add(set, name, tree.file[i].data, tree.file[i].size);
        if (!ok) exchange_fail(err, "cannot add %s", name);
    }
    fileset_free(&tree);
    return ok;
}

/* ---- track kit */

/* one part of stage `n` (track_kit_cd_root) into the kit's files: its base file and its exchanged folder, or the copy */
static int kit_part(const Args *a, const TrackKitPart *part, const char *from, int n, FileSet *out, ExchangeError *err)
{
    char root[16], rel[PATH_MAX], path[PATH_MAX], name[PATH_MAX];
    track_kit_cd_root(from, n, root, sizeof root);
    snprintf(rel, sizeof rel, part->piece, root);
    if (!fsio_find_ci(part->port ? a->port : a->data, rel, path, sizeof path)) {
        if (part->needed) exchange_fail(err, "no %s in %s: give the CD's folder with --data DIR", rel, a->data);
        return !part->needed;
    }
    snprintf(name, sizeof name, "stage%d/%s", n, part->kit);
    if (part->tree) return track_kit_add_pictures(path, out, name, err);
    if (part->base == NULL) return add_bytes(path, out, name, err);
    size_t size = 0;
    uint8_t *data = fsio_read_file(path, &size, err);
    if (data == NULL) return 0;
    char base[PATH_MAX], prefix[PATH_MAX];
    snprintf(base, sizeof base, "base/%d/%s", n, part->base);
    snprintf(prefix, sizeof prefix, "%s/", name);
    FileSet tables;
    fileset_init(&tables);
    int ok = resource_export(data, size, part->base, NULL, &tables, err);
    if (ok && !(fileset_move_prefixed(out, &tables, prefix) && fileset_add(out, base, data, size))) { exchange_fail(err, "cannot lay %s out", rel); ok = 0; }
    fileset_free(&tables);
    free(data);
    return ok;
}

/* how many stages the CD (or the folder given as it) has of `from` */
static int stages_of(const char *data, const char *from)
{
    int n = 0;
    while (n < TRACK_PIECE_SEGMENTS_MAX) {
        char root[16], rel[64], path[PATH_MAX];
        track_kit_cd_root(from, n + 1, root, sizeof root);
        snprintf(rel, sizeof rel, "SIMDATA/MISC/%s.TRI", root);
        if (!fsio_find_ci(data, rel, path, sizeof path)) break;
        ++n;
        if (track_kit_is_circuit(from)) break;
    }
    return n;
}

static int add_card(const Args *a, const char *stem, const char *from, const char *traits, int stages, int dusk, FileSet *out, ExchangeError *err)
{
    const char *name = a->name != NULL ? a->name : a->id;
    if (strpbrk(name, "\r\n") != NULL || strpbrk(a->id, "\r\n") != NULL) { exchange_fail(err, "the name and the id are one line each"); return 0; }
    char card[MOD_INI_MAX_SIZE], why[160];
    char last[32];   /* a stage races as its track, a circuit says its laps */
    if (track_kit_is_circuit(from)) snprintf(last, sizeof last, "laps=%s", track_kit_circuit_short(from) ? "short" : "long");
    else snprintf(last, sizeof last, "traits_from=%s", traits);
    char looks[4] = "";
    for (int i = 0; i < 3 && from[i] != '\0'; ++i) looks[i] = (char)tolower((unsigned char)from[i]);
    const int n = snprintf(card, sizeof card, "id=%s\nname=%s\nversion=0.1\ntype=track\nstem=%s\nkind=%s\nsegments=%d\nroad=asphalt\nedge=grass\ntimes=%s\n%s\nlooks_like=%s\n",
                           a->id, name, stem, track_kit_is_circuit(from) ? "circuit" : "stage", stages, strcmp(looks, "tr4") == 0 ? "night" : dusk ? "dawn,day,dusk,night" : "day,night", last, looks);
    if (n < 0 || (size_t)n >= sizeof card) { exchange_fail(err, "the card does not fit mod.ini's %d bytes", MOD_INI_MAX_SIZE); return 0; }
    ModInfo info;
    if (!mod_ini_parse((const uint8_t *)card, (size_t)n, &info, why, sizeof why)) { exchange_fail(err, "mod.ini: %s", why); return 0; }
    return fileset_add(out, TRACK_KIT_MOD_INI, (const uint8_t *)card, (size_t)n) &&
           fileset_add(out, TRACK_KIT_README, (const uint8_t *)README, strlen(README));
}

static int make_kit(const Args *a, ExchangeError *err)
{
    const char *traits = NULL, *from = NULL;
    for (size_t i = 0; i < sizeof BASES / sizeof BASES[0]; ++i)
        if (strcasecmp(a->from, BASES[i].stem) == 0) from = BASES[i].stem, traits = BASES[i].traits;
    char circuit[4] = "";
    if (from == NULL && strlen(a->from) == 3) {
        for (int i = 0; i < 3; ++i) circuit[i] = (char)toupper((unsigned char)a->from[i]);
        if (track_kit_is_circuit(circuit)) from = circuit;
    }
    if (from == NULL) { exchange_fail(err, "--from %s: a kit is made from AL, CL or CY, the CD's point-to-point tracks, or TR1..TR7, its circuits", a->from); return 0; }
    char stem[TRACK_PIECE_STEM_MAX + 2] = "";
    for (size_t i = 0; i < sizeof stem - 1 && a->stem[i] != '\0'; ++i) stem[i] = a->stem[i] >= 'a' && a->stem[i] <= 'z' ? (char)(a->stem[i] - 'a' + 'A') : a->stem[i];
    if (strlen(a->stem) > TRACK_PIECE_STEM_MAX || !track_piece_stem_ok(stem)) {
        exchange_fail(err, "--stem %s: 1..%d of A-Z 0-9, not beginning with AL, CL, CY or TR", a->stem, TRACK_PIECE_STEM_MAX);
        return 0;
    }
    if (has_files(a->out)) { exchange_fail(err, "%s has files already: a kit is made into an empty folder", a->out); return 0; }
    const int stages = stages_of(a->data, from);
    if (stages == 0) { exchange_fail(err, "no SIMDATA/MISC/%s1.TRI in %s: give the CD's folder with --data DIR", from, a->data); return 0; }
    FileSet out;
    fileset_init(&out);
    int ok = 1, dusk = 1;
    for (int n = 1; ok && n <= stages; ++n) {
        for (int p = 0; ok && p < TRACK_KIT_PART_COUNT; ++p) ok = kit_part(a, &TRACK_KIT_PARTS[p], from, n, &out, err);
        char base[64];
        snprintf(base, sizeof base, "base/%d/%s", n, TRACK_KIT_PARTS[TRACK_KIT_DUSK].base);
        dusk = dusk && fileset_find(&out, base) != NULL;
    }
    const char *const rally = track_kit_rally_road(from);   /* the CD's folder given may not have it */
    if (ok && rally != NULL && stages_of(a->data, rally) > 0)
        for (int p = 0; ok && p < TRACK_KIT_PART_COUNT; ++p) ok = kit_part(a, &TRACK_KIT_PARTS[p], rally, TRACK_PIECE_RALLY_STAGE, &out, err);
    ok = ok && add_card(a, stem, from, traits, stages, dusk, &out, err) && fsio_write_tree(a->out, &out, 0, err) && car_kit_save_base(a->out, from, err);
    if (ok) printf("track kit %s: %d stages of %s, %zu files; build it with tnfs-studio track build %s\n", a->out, stages, from, out.count, a->out);
    fileset_free(&out);
    return ok;
}

static int parse_kit(int argc, char **argv, Args *a, ExchangeError *err)
{
    memset(a, 0, sizeof *a);
    a->data = "original", a->port = "data";
    const struct { const char *flag; const char **value; } FLAGS[] = { { "--from", &a->from }, { "--id", &a->id },     { "--stem", &a->stem },
                                                                       { "--out", &a->out },   { "--name", &a->name }, { "--data", &a->data },
                                                                       { "--port-data", &a->port } };
    for (int i = 2; i < argc; i += 2) {
        size_t f = 0;
        while (f < sizeof FLAGS / sizeof FLAGS[0] && strcmp(argv[i], FLAGS[f].flag) != 0) ++f;
        if (f == sizeof FLAGS / sizeof FLAGS[0] || i + 1 >= argc) { exchange_fail(err, "%s: %s", argv[i], KIT_USAGE); return 0; }
        *FLAGS[f].value = argv[i + 1];
    }
    if (a->from == NULL || a->id == NULL || a->stem == NULL || a->out == NULL) { exchange_fail(err, KIT_USAGE); return 0; }
    return 1;
}

/* ---- track build */

/* the port's light and places texts with their "track <name>" line naming `root`: the game ignores a file that names another track */
int track_kit_add_named_text(const char *path, FileSet *set, const char *name, const char *root, ExchangeError *err)
{
    size_t size = 0, at = 0;
    uint8_t *data = fsio_read_file(path, &size, err);
    if (data == NULL) return 0;
    while (at < size && !(at + 6 <= size && memcmp(data + at, "track", 5) == 0 && isspace(data[at + 5]))) {   /* the first line that begins with it */
        while (at < size && data[at] != '\n') ++at;
        ++at;
    }
    size_t from = at + 5, to;
    while (from < size && (data[from] == ' ' || data[from] == '\t')) ++from;
    for (to = from; to < size && !isspace(data[to]) && data[to] != '#'; ++to) {}
    if (to <= from || to > size) from = to = size;   /* no such line: as it is */
    const size_t named = from < size ? strlen(root) : 0, len = size - (to - from) + named;
    uint8_t *made = malloc(len > 0 ? len : 1);
    int ok = made != NULL;
    if (ok) {
        memcpy(made, data, from);
        memcpy(made + from, root, named);
        memcpy(made + from + named, data + to, size - to);
        ok = fileset_add_owned(set, name, made, len);
    }
    if (!ok) { free(made); exchange_fail(err, "cannot add %s", name); }
    free(data);
    return ok;
}

/* one part of stage `n` of the kit into the piece's files, under the root `stem`<n> */
static int build_part(const char *kit, const TrackKitPart *part, const char *stem, int n, FileSet *out, ExchangeError *err)
{
    char root[16], rel[PATH_MAX], path[PATH_MAX], source[PATH_MAX];
    snprintf(root, sizeof root, "%s%d", stem, n);
    snprintf(rel, sizeof rel, part->piece, root);
    snprintf(source, sizeof source, "stage%d/%s", n, part->kit);
    if (!fsio_find_ci(kit, source, path, sizeof path)) {
        if (part->needed) exchange_fail(err, "the kit has no %s", source);
        return !part->needed;
    }
    if (part->tree) return track_kit_add_pictures(path, out, rel, err);
    if (part->port) return track_kit_add_named_text(path, out, rel, root, err);
    if (part->base == NULL) return add_bytes(path, out, rel, err);
    char base_rel[PATH_MAX], base_path[PATH_MAX];
    snprintf(base_rel, sizeof base_rel, "base/%d/%s", n, part->base);
    if (!fsio_find_ci(kit, base_rel, base_path, sizeof base_path)) { exchange_fail(err, "the kit has no %s", base_rel); return 0; }
    size_t size = 0, len = 0;
    uint8_t *base = fsio_read_file(base_path, &size, err), *made = NULL;
    if (base == NULL) return 0;
    FileSet tables;
    fileset_init(&tables);
    ImportStats stats;
    int ok = fsio_read_tree(path, &tables, err) && resource_import(base, size, part->base, NULL, &tables, &made, &len, &stats, err) &&
             (strncmp(part->kit, "art/", 4) != 0 || track_kit_objects_into(kit, n, &made, &len, err));
    if (ok && !fileset_add_owned(out, rel, made, len)) { exchange_fail(err, "cannot add %s", rel); ok = 0; }
    if (!ok) free(made);
    if (ok && stats.reassigned > 0) printf("%s: %u pixels moved to the nearest palette colour\n", source, stats.reassigned);
    fileset_free(&tables);
    free(base);
    return ok;
}

/* the built light and places files of `root`, one of `text`'s two functions over each */
typedef char *(*Renumber)(const void *context, const char *text, size_t len, size_t *out_len);

static int renumber_ports(const char *root, FileSet *out, Renumber with, const void *context, ExchangeError *err)
{
    for (int part = 0; part < TRACK_KIT_PART_COUNT; ++part) {
        if (!TRACK_KIT_PARTS[part].port || TRACK_KIT_PARTS[part].tree) continue;
        char rel[PATH_MAX];
        snprintf(rel, sizeof rel, TRACK_KIT_PARTS[part].piece, root);
        for (size_t i = 0; i < out->count; ++i) {
            SetFile *file = &out->file[i];
            if (strcmp(file->name, rel) != 0) continue;
            size_t len = 0;
            char *text = with(context, (const char *)file->data, file->size, &len);
            if (text == NULL) return exchange_fail(err, "out of memory"), 0;
            free(file->data);
            file->data = (uint8_t *)text;
            file->size = len;
        }
    }
    return 1;
}

static char *renumber_spliced(const void *list, const char *text, size_t len, size_t *out_len) { return road_reshape_remap(list, text, len, out_len); }

/* the list's cuts and inserts (formats/road_reshape.h) made on the built road; the light and places files built beside it, keyed by node, follow */
static int splice_road(SetFile *road, const RoadReshapeList *list, const char *root, FileSet *out, ExchangeError *err)
{
    if (list->splice_count == 0) return 1;
    uint8_t *made = NULL;
    size_t made_size = 0;
    if (!road_reshape_splice(road->data, road->size, list, &made, &made_size, err)) return 0;
    free(road->data);
    road->data = made;
    road->size = made_size;
    return renumber_ports(root, out, renumber_spliced, list, err);
}

typedef struct { const RoadRedraw *by; int added; } Redrawn;

static char *renumber_redrawn(const void *context, const char *text, size_t len, size_t *out_len)
{
    const Redrawn *r = context;
    return road_reshape_renumber(text, len, r->by->first, r->by->last, r->added, out_len);
}

/* stage n's stretches drawn anew (formats/road_redraw.h) on the built road; the light and places lines follow, and so do `splices`' cuts and repeats */
static int redraw_road(const char *kit, int n, SetFile *road, RoadReshapeList *splices, const char *root, FileSet *out, ExchangeError *err)
{
    char source[PATH_MAX], path[PATH_MAX];
    snprintf(source, sizeof source, "stage%d/%s", n, KIT_REDRAW_FILE);
    if (!fsio_find_ci(kit, source, path, sizeof path)) return 1;
    size_t len = 0;
    uint8_t *text = fsio_read_file(path, &len, err);
    if (text == NULL) return 0;
    RoadRedrawList list;
    ExchangeError why = { { 0 } };
    int added[ROAD_REDRAWS_MAX] = { 0 }, done[ROAD_REDRAWS_MAX] = { 0 };
    const int ok = road_redraw_parse((const char *)text, len, &list, &why) && road_redraw_apply(&road->data, &road->size, &list, splices, added, &why);
    free(text);
    if (!ok) return exchange_fail(err, "%s: %s", source, why.message), 0;
    for (int step = 0; step < list.count; ++step) {   /* the last stretch first: the earlier ones' nodes keep their numbers */
        int next = -1;
        for (int i = 0; i < list.count; ++i)
            if (!done[i] && (next < 0 || list.redraw[i].first > list.redraw[next].first)) next = i;
        done[next] = 1;
        const Redrawn r = { &list.redraw[next], added[next] };
        if (!renumber_ports(root, out, renumber_redrawn, &r, err)) return 0;
    }
    return 1;
}

/* stage n's reshaped stretches (formats/road_reshape.h), laid over the road just built. The kit's tables, and so track_kit_road, keep the base's
 * nodes: the list is the edit. A kit with no list is left as it is. */
static int reshape_road(const char *kit, const char *stem, int n, FileSet *out, ExchangeError *err)
{
    char source[PATH_MAX], path[PATH_MAX], rel[PATH_MAX], root[16];
    snprintf(source, sizeof source, "stage%d/%s", n, KIT_RESHAPE_FILE);
    snprintf(root, sizeof root, "%s%d", stem, n);
    snprintf(rel, sizeof rel, TRACK_KIT_PARTS[0].piece, root);
    SetFile *road = NULL;
    for (size_t i = 0; i < out->count; ++i)
        if (strcmp(out->file[i].name, rel) == 0) road = &out->file[i];
    if (!fsio_find_ci(kit, source, path, sizeof path)) return road == NULL || redraw_road(kit, n, road, NULL, root, out, err);
    size_t len = 0;
    uint8_t *text = fsio_read_file(path, &len, err);
    if (text == NULL) return 0;
    RoadReshapeList list;
    RoadReshapeReport report;
    ExchangeError why = { { 0 } };
    /* the base's speeds: a segment whose table row differs was set by hand */
    char base_rel[PATH_MAX], base_path[PATH_MAX];
    snprintf(base_rel, sizeof base_rel, "base/%d/%s", n, TRACK_KIT_PARTS[0].base);
    size_t base_size = 0;
    uint8_t *base = fsio_find_ci(kit, base_rel, base_path, sizeof base_path) ? fsio_read_file(base_path, &base_size, err) : NULL;
    if (base == NULL || base_size < TRI_SPEEDS_OFFSET + 3 * TRI_SEGMENT_CAPACITY) {
        exchange_fail(err, "the kit has no %s", base_rel);
        free(text);
        free(base);
        return 0;
    }
    const int ok = road != NULL && road_reshape_parse((const char *)text, len, &list, &why) &&
                   road_reshape_apply(road->data, road->size, &list, base + TRI_SPEEDS_OFFSET, &report, &why);
    free(text);
    free(base);
    if (!ok) { exchange_fail(err, "stage%d/%s", n, why.message); return 0; }
    if (!redraw_road(kit, n, road, &list, root, out, err)) return 0;
    if (!splice_road(road, &list, root, out, &why)) { exchange_fail(err, "stage%d/%s", n, why.message); return 0; }
    if (report.slowed > 0)
        printf("%s: the curve at node %d is tighter than the track's: the computer drivers' speed is lowered on %d segments\n", source, report.tighter_node, report.slowed);
    if (report.kept_node >= 0)
        printf("%s: the curve at node %d is tighter than the track's: the computer drivers keep the speed set by hand there\n", source, report.kept_node);
    return 1;
}

/* the kit's card: a track's, with a stem of its own */
static int kit_card(const char *kit, ModInfo *info, TrackPieceSpec *spec, FileSet *out, ExchangeError *err)
{
    char path[PATH_MAX], why[160];
    if (!fsio_find_ci(kit, TRACK_KIT_MOD_INI, path, sizeof path)) { exchange_fail(err, "%s is not a track kit: it has no mod.ini (tnfs-studio track kit makes one)", kit); return 0; }
    if (!add_bytes(path, out, TRACK_KIT_MOD_INI, err)) return 0;
    const SetFile *card = fileset_find(out, TRACK_KIT_MOD_INI);
    if (!mod_ini_parse(card->data, card->size, info, why, sizeof why)) { exchange_fail(err, "%s: %s", path, why); return 0; }
    Report r;
    report_init(&r);
    const int ok = track_piece_spec(info, spec, &r) && track_piece_stem_ok(info->stem);
    if (!ok) {
        char text[512];
        report_text(&r, VALIDATE_COMPATIBLE, text, sizeof text);
        exchange_fail(err, "%s is not a track's card with a stem of its own: %s", path, text);
    }
    report_free(&r);
    return ok;
}

int track_kit_road(const char *kit, int stage, uint8_t **tri, size_t *size, ExchangeError *err)
{
    FileSet out;
    fileset_init(&out);
    int ok = build_part(kit, &TRACK_KIT_PARTS[0], "X", stage, &out, err) && out.count == 1;   /* "X": the name it would take in the piece */
    if (ok) {
        *tri = out.file[0].data, *size = out.file[0].size;
        out.file[0].data = NULL;
    }
    fileset_free(&out);
    return ok;
}

int track_kit_road_built(const char *kit, int stage, uint8_t **tri, size_t *size, ExchangeError *err)
{
    FileSet out;
    fileset_init(&out);
    int ok = build_part(kit, &TRACK_KIT_PARTS[0], "X", stage, &out, err) && out.count == 1 && reshape_road(kit, "X", stage, &out, err);
    if (ok) {
        *tri = out.file[0].data, *size = out.file[0].size;
        out.file[0].data = NULL;
    }
    fileset_free(&out);
    return ok;
}

/* A kit's track keeps the game's own art file size (FAM.FILE_SIZE, the 1.4 MB its picture editor counts to): the longer file an added track may carry
 * (PIECE.FILE_SIZE) is for what an import converts. */
static int kit_banks_fit(const FileSet *out, ExchangeError *err)
{
    const size_t most = (size_t)limit_find("FAM.FILE_SIZE")->max;
    for (size_t i = 0; i < out->count; ++i) {
        const char *name = out->file[i].name, *dot = strrchr(name, '.');
        if (dot != NULL && strcasecmp(dot, ".fam") == 0 && out->file[i].size > most) {
            exchange_fail(err, "%s is %zu bytes, over the %zu the game reads of a FAM: make its pictures smaller", name, out->file[i].size, most);
            return 0;
        }
    }
    return 1;
}

int track_kit_build_dir(const char *kit, ExchangeError *err)
{
    ModInfo info;
    TrackPieceSpec spec;
    FileSet out;
    fileset_init(&out);
    int ok = kit_card(kit, &info, &spec, &out, err);
    char rally[PATH_MAX], road[64];   /* a circuit's kit may have a rally road as stage 2 */
    snprintf(road, sizeof road, "stage%d/%s", TRACK_PIECE_RALLY_STAGE, TRACK_KIT_PARTS[0].kit);
    const int stages = ok && spec.kind == TRACK_KIND_CIRCUIT && fsio_find_ci(kit, road, rally, sizeof rally) ? TRACK_PIECE_RALLY_STAGE : ok ? spec.segments : 0;
    for (int n = 1; ok && n <= stages; ++n) {
        for (int p = 0; ok && p < TRACK_KIT_PART_COUNT; ++p) ok = build_part(kit, &TRACK_KIT_PARTS[p], info.stem, n, &out, err);
        ok = ok && reshape_road(kit, info.stem, n, &out, err);
    }
    ok = ok && kit_banks_fit(&out, err);
    char dir[PATH_MAX], zip[PATH_MAX];
    snprintf(dir, sizeof dir, "%s/%s", kit, TRACK_KIT_BUILD_PIECE);
    snprintf(zip, sizeof zip, "%s/%s/%s.zip", kit, TRACK_KIT_BUILD, ok ? info.id : "");
    if (ok && fsio_exists(dir) && !fsio_remove_tree(dir)) { exchange_fail(err, "cannot empty %s", dir); ok = 0; }
    ok = ok && fsio_write_tree(dir, &out, 0, err);
    if (ok) {
        char *pack[] = { "mod", "pack", dir, zip, "--force" };
        ok = mod_command(5, pack, err);
    }
    if (ok) printf("built %s and %s\n", dir, zip);
    fileset_free(&out);
    return ok;
}

int track_kit_command(int argc, char **argv, ExchangeError *err)
{
    if (argc >= 2 && strcmp(argv[1], "build") == 0) {
        if (argc != 3) { exchange_fail(err, BUILD_USAGE); return 0; }
        return track_kit_build_dir(argv[2], err);
    }
    Args a;
    return parse_kit(argc, argv, &a, err) && make_kit(&a, err);
}

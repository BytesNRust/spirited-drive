#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* See aw6_import.h. */
#include "aw6_import.h"

#include "formats/le.h"
#include "formats/mod_ini.h"
#include "formats/png.h"
#include "formats/track_kit_paths.h"
#include "formats/track_piece.h"
#include "formats/tri.h"
#include "formats/tri_upgrade.h"
#include "formats/validate.h"
#include "formats/zip.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"
#include "track_kit_project.h"
#include "workspace.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum {
    PATH_CAP = 1024,
    WORD_28_AT = 0x28,
    CARD_W = 208,
    CARD_H = 127,   /* a track's card.png (mod_check.c) */
    CARD_EDGE = 8,
    ID_TRIES = 99,
    STEM_MAX_NUMBER = 999
};

static int refuse(char *why, size_t cap, const char *what, const char *of)
{
    snprintf(why, cap, "%s%s%s", what, of[0] != '\0' ? ": " : "", of);
    return 0;
}

/* `text` as one line of at most `max` bytes, cut between UTF-8 characters */
static void one_line(const char *text, size_t max, char *out, size_t cap)
{
    size_t n = 0;
    for (const unsigned char *c = (const unsigned char *)text; *c != '\0' && n + 1 < cap; ++c) out[n++] = *c < 0x20 ? ' ' : (char)*c;
    if (n > max) n = max;
    if (n < strlen(text))
        while (n > 0 && ((unsigned char)text[n] & 0xC0) == 0x80) --n;
    while (n > 0 && out[n - 1] == ' ') --n;
    out[n] = '\0';
}

/* the file of the CD (or of the port's data) at `rel`, into `set` as `name`; 0 with nothing added when it is not there */
static int add_file(const char *root, const char *rel, FileSet *set, const char *name)
{
    char path[PATH_CAP];
    if (!fsio_find_ci(root, rel, path, sizeof path)) return 0;
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *data = fsio_read_file(path, &size, &err);
    if (data != NULL && fileset_add_owned(set, name, data, size)) return 1;
    free(data);
    return 0;
}

static int cd_has(const char *cd, const char *root)
{
    char rel[64], path[PATH_CAP];
    snprintf(rel, sizeof rel, "SIMDATA/MISC/%s.TRI", root);
    return fsio_find_ci(cd, rel, path, sizeof path);
}

/* the entry's TRI made over the CD track `root`: `chosen` when it is, else the first; NULL when the entry has none */
static const Aw6Tri *tri_of(const Aw6Entry *entry, int chosen, const char *root)
{
    if (strcmp(entry->tri[chosen].base, root) == 0) return &entry->tri[chosen];
    for (int i = 0; i < entry->tri_count; ++i)
        if (strcmp(entry->tri[i].base, root) == 0) return &entry->tri[i];
    return NULL;
}

/* the disc's TRI converted over the CD's `base`, into `set` as `name` */
static int add_converted(const Aw6From *from, const Aw6Entry *entry, const Aw6Tri *source, const char *root, FileSet *set, const char *name, Aw6Report *report, char *why, size_t why_cap)
{
    char path[PATH_CAP], rel[64], base_path[PATH_CAP];
    ExchangeError err = { { 0 } };
    size_t size = 0, base_size = 0, len = 0;
    snprintf(path, sizeof path, "%s/%s/%s", from->aw6, entry->folder, source->file);
    snprintf(rel, sizeof rel, "SIMDATA/MISC/%s.TRI", root);
    uint8_t *data = fsio_read_file(path, &size, &err);
    uint8_t *base = fsio_find_ci(from->cd, rel, base_path, sizeof base_path) ? fsio_read_file(base_path, &base_size, &err) : NULL;
    uint8_t *out = malloc(tri_upgrade_size(TRI_SEGMENT_CAPACITY));
    TriUpgradeReport r = { 0, 0 };
    int ok = 0;
    if (data == NULL) refuse(why, why_cap, "cannot read", path);
    else if (base == NULL || base_size < WORD_28_AT + 4) refuse(why, why_cap, "the game's files have no", rel);
    else if (out == NULL) refuse(why, why_cap, "out of memory", "");
    else {
        const TriUpgradeResult result = tri_upgrade(data, size, le_u32(base + WORD_28_AT), out, tri_upgrade_size(TRI_SEGMENT_CAPACITY), &len, &r);
        if (result != TRI_UPGRADE_OK) refuse(why, why_cap, source->file, tri_upgrade_result_str(result));
        else if (!(ok = fileset_add(set, name, out, len))) refuse(why, why_cap, "cannot add", name);
    }
    free(out);
    free(base);
    free(data);
    if (ok) {
        report->clamped += r.clamped;
        if (r.ring_gap_m > report->ring_gap_m) report->ring_gap_m = r.ring_gap_m;
    }
    return ok;
}

/* the port's light of a CD track for a stage whose road is the disc's: the lines that go by the CD road's nodes are left out, the sun and the snow stay */
static int add_light_without_places(const char *path, FileSet *set, const char *name, const char *stem, ExchangeError *err)
{
    static const char *const BY_NODE[] = { "tunnel", "tunnel_gradient", "tunnel_look", "tunnel_lamp", "brightness", "tone", "lamp", "rows", "paint" };
    FileSet one;
    fileset_init(&one);
    int ok = track_kit_add_named_text(path, &one, name, stem, err);
    const SetFile *f = ok ? fileset_find(&one, name) : NULL;
    uint8_t *kept = f != NULL ? malloc(f->size + 1) : NULL;
    size_t n = 0;
    for (size_t at = 0; kept != NULL && at < f->size;) {
        const uint8_t *end = memchr(f->data + at, '\n', f->size - at);
        const size_t len = end != NULL ? (size_t)(end - (f->data + at)) + 1 : f->size - at;
        char line[64] = "", word[24] = "";
        memcpy(line, f->data + at, len < sizeof line - 1 ? len : sizeof line - 1);
        int by_node = 0;
        if (sscanf(line, "%23s", word) == 1)
            for (size_t i = 0; i < sizeof BY_NODE / sizeof BY_NODE[0]; ++i) by_node |= strcmp(word, BY_NODE[i]) == 0;
        if (!by_node) memcpy(kept + n, f->data + at, len), n += len;
        at += len;
    }
    ok = kept != NULL && fileset_add(set, name, kept, n);
    if (!ok && err->message[0] == '\0') snprintf(err->message, sizeof err->message, "out of memory");
    free(kept);
    fileset_free(&one);
    return ok;
}

/* one stage `n` of the piece `stem` into `set` (names as the piece's, "SIMDATA/..."), its road and art those of the CD track `root`; `dusk` is cleared when the CD has no dusk art */
static int add_stage(const Aw6From *from, const Aw6Entry *entry, int chosen, const char *root, const char *stem, int n, FileSet *set, int *dusk, Aw6Report *report, char *why, size_t why_cap)
{
    char piece_root[16];
    snprintf(piece_root, sizeof piece_root, "%s%d", stem, n);
    int has_dusk = 1;
    const int disc_road = tri_of(entry, chosen, root) != NULL;
    for (int p = 0; p < TRACK_KIT_PART_COUNT; ++p) {
        const TrackKitPart *part = &TRACK_KIT_PARTS[p];
        char rel[PATH_CAP], name[PATH_CAP];
        snprintf(rel, sizeof rel, part->piece, root);
        snprintf(name, sizeof name, part->piece, piece_root);
        if (part->port) {   /* the port's light and masks, where it has them for the CD track; its places (tunnels) are node ranges of the original road */
            char path[PATH_CAP];
            ExchangeError err = { { 0 } };
            if (strcmp(part->kit, "places.txt") == 0 || !fsio_find_ci(from->port, rel, path, sizeof path)) continue;
            const int added = part->tree   ? track_kit_add_pictures(path, set, name, &err)
                              : disc_road ? add_light_without_places(path, set, name, piece_root, &err)
                                          : track_kit_add_named_text(path, set, name, piece_root, &err);
            if (!added) return refuse(why, why_cap, err.message, "");
            continue;
        }
        const Aw6Tri *source = strcmp(part->kit, "road") == 0 ? tri_of(entry, chosen, root) : NULL;
        if (source != NULL) {
            if (!add_converted(from, entry, source, root, set, name, report, why, why_cap)) return 0;
        } else if (!add_file(from->cd, rel, set, name)) {
            if (part->needed) return refuse(why, why_cap, "the game's files have no", rel);
            if (p == TRACK_KIT_DUSK) has_dusk = 0;
        }
    }
    *dusk = *dusk && has_dusk;
    return 1;
}

/* the converted TRI of stage 1 of `set`; 0 when it does not open */
static int stage_one(const FileSet *set, const char *stem, Tri *tri)
{
    char name[TRACK_PIECE_PATH];
    snprintf(name, sizeof name, "SIMDATA/MISC/%s1.TRI", stem);
    const SetFile *f = fileset_find(set, name);
    return f != NULL && tri_open(tri, f->data, f->size) == TRI_OK;
}

static void plot(uint8_t *rgba, int x, int y)
{
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int px = x + dx, py = y + dy;
            if (px >= 0 && px < CARD_W && py >= 0 && py < CARD_H) memcpy(rgba + 4 * ((size_t)py * CARD_W + px), "\xf0\xf0\xf0\xff", 4);
        }
}

/* card.png: the road of `tri` seen from above on a flat background, north up */
int aw6_card_picture(const Tri *tri, FileSet *set)
{
    const uint32_t count = tri->segment_count * TRI_NODES_PER_SEGMENT;
    double lo[2] = { 0, 0 }, hi[2] = { 0, 0 };
    for (uint32_t i = 0; i < count; ++i) {
        TriNode node;
        if (tri_node(tri, i, &node) != TRI_OK) return 0;
        const double at[2] = { node.position.x, node.position.z };
        for (int k = 0; k < 2; ++k) {
            if (i == 0 || at[k] < lo[k]) lo[k] = at[k];
            if (i == 0 || at[k] > hi[k]) hi[k] = at[k];
        }
    }
    const double span[2] = { hi[0] - lo[0], hi[1] - lo[1] }, room[2] = { CARD_W - 2 * CARD_EDGE, CARD_H - 2 * CARD_EDGE };
    double scale = 0;
    for (int k = 0; k < 2; ++k)
        if (span[k] > 0 && (scale == 0 || room[k] / span[k] < scale)) scale = room[k] / span[k];
    uint8_t *rgba = malloc((size_t)CARD_W * CARD_H * 4);
    if (rgba == NULL) return 0;
    for (size_t i = 0; i < (size_t)CARD_W * CARD_H; ++i) memcpy(rgba + 4 * i, "\x20\x28\x30\xff", 4);
    int from[2] = { 0, 0 };
    for (uint32_t i = 0; i < count; ++i) {
        TriNode node;
        (void)tri_node(tri, i, &node);
        const int to[2] = { (int)lround(CARD_W / 2.0 + (node.position.x - (lo[0] + hi[0]) / 2) * scale),
                            (int)lround(CARD_H / 2.0 - (node.position.z - (lo[1] + hi[1]) / 2) * scale) };
        const int steps = i == 0 ? 0 : abs(to[0] - from[0]) > abs(to[1] - from[1]) ? abs(to[0] - from[0]) : abs(to[1] - from[1]);
        for (int s = 0; s <= steps; ++s) plot(rgba, steps == 0 ? to[0] : from[0] + (to[0] - from[0]) * s / steps, steps == 0 ? to[1] : from[1] + (to[1] - from[1]) * s / steps);
        from[0] = to[0], from[1] = to[1];
    }
    uint8_t *png = NULL;
    size_t len = 0;
    const int ok = png_write_rgba(rgba, CARD_W, CARD_H, &png, &len) == PNG_OK && fileset_add(set, "card.png", png, len);
    free(png);
    free(rgba);
    return ok;
}

/* <tracks_dir>/<id> with an id from `name` that no folder has */
static int free_dir(const char *tracks_dir, const char *name, char *id, size_t id_cap, char *dir, size_t dir_cap)
{
    char base[MOD_INI_ID_MAX + 1];
    if (!workspace_id_from_name(name, base, sizeof base, MOD_INI_ID_MAX - 3)) snprintf(base, sizeof base, "aw6-track");
    for (int k = 1; k <= ID_TRIES; ++k) {
        char number[8] = "";
        if (k > 1) snprintf(number, sizeof number, "-%d", k);
        struct stat st;
        if (snprintf(id, id_cap, "%s%s", base, number) >= (int)id_cap || snprintf(dir, dir_cap, "%s/%s", tracks_dir, id) >= (int)dir_cap) return 0;
        if (lstat(dir, &st) != 0) return 1;
    }
    return 0;
}

static int free_stem(const char *tracks_dir, char *stem, size_t cap)
{
    for (int k = 1; k <= STEM_MAX_NUMBER; ++k) {
        snprintf(stem, cap, "AW%03d", k);
        if (!track_kit_stem_taken(tracks_dir, stem)) return 1;
    }
    return 0;
}

int aw6_import(const Aw6From *from, const Aw6Entry *entry, int chosen, const char *tracks_dir, char *dir, size_t dir_cap, Aw6Report *report, char *why, size_t why_cap)
{
    why[0] = '\0';
    memset(report, 0, sizeof *report);
    if (dir_cap > 0) dir[0] = '\0';
    if (chosen < 0 || chosen >= entry->tri_count) return refuse(why, why_cap, "no such track in the entry", "");
    const char *base = entry->tri[chosen].base;
    if (base[0] == '\0') return refuse(why, why_cap, "no CD track is known for", entry->tri[chosen].file);
    const int circuit_base = track_kit_is_circuit(base);
    char family[4] = "", root[16], stem[TRACK_PIECE_STEM_MAX + 1], id[MOD_INI_ID_MAX + 1], making[PATH_CAP];
    snprintf(family, sizeof family, "%.2s", base);
    char title[MOD_INI_NAME_MAX + 1], author[MOD_INI_AUTHOR_MAX + 1];
    one_line(entry->title, MOD_INI_NAME_MAX, title, sizeof title);
    one_line(entry->author, MOD_INI_AUTHOR_MAX, author, sizeof author);
    if (mkdir(tracks_dir, 0755) != 0 && errno != EEXIST) return refuse(why, why_cap, "cannot make the workspace's tracks folder", strerror(errno));
    if (!free_dir(tracks_dir, title, id, sizeof id, dir, dir_cap) || snprintf(making, sizeof making, "%s.making", dir) >= (int)sizeof making)
        return refuse(why, why_cap, "no id is free for", title);
    if (!free_stem(tracks_dir, stem, sizeof stem)) return refuse(why, why_cap, "no stem is free", "");

    FileSet piece;
    fileset_init(&piece);
    int stages = 0, dusk = 1, ok = 1;
    for (int n = 1; ok && n <= (circuit_base ? 1 : TRACK_PIECE_SEGMENTS_MAX); ++n) {
        if (circuit_base) snprintf(root, sizeof root, "%s", base);
        else snprintf(root, sizeof root, "%s%d", family, n);
        if (n > 1 && !cd_has(from->cd, root)) break;
        ok = add_stage(from, entry, chosen, root, stem, n, &piece, &dusk, report, why, why_cap);
        stages = n;
    }

    Tri tri;
    int ring = 0;
    if (ok && !(ok = stage_one(&piece, stem, &tri))) refuse(why, why_cap, "the converted road does not open", "");
    if (ok) ring = tri.circuit_segments != 0;
    if (ok && !(ok = aw6_card_picture(&tri, &piece))) refuse(why, why_cap, "cannot draw the card picture", "");
    if (ok) {
        char *readme = aw6_readme(from->aw6, entry);
        if (readme != NULL) ok = fileset_add(&piece, "README.txt", (const uint8_t *)readme, strlen(readme));
        free(readme);
        if (!ok) refuse(why, why_cap, "cannot add the README", "");
    }

    if (ok) {
        const char *traits = family[0] == 'A' ? "alpine" : family[1] == 'L' ? "coastal" : "city";
        char last[64], ini[1024];
        if (ring) snprintf(last, sizeof last, "laps=%s\n", track_kit_circuit_short(base) ? "short" : "long");
        else if (!circuit_base) snprintf(last, sizeof last, "traits_from=%s\n", traits);
        else last[0] = '\0';
        const char *const track = circuit_base ? base : family;   /* what the zip's patches and lines start from (provenance.h) */
        const int len = snprintf(ini, sizeof ini, "source=aw6\nbase=%s\nid=%s\nname=%s\nauthor=%s\ndescription=\nstem=%s\nkind=%s\nsegments=%d\n%stimes=%s\nclamped=%d\nring_gap_m=%u\n", track, id, title, author, stem,
                                 ring ? "circuit" : "stage", stages, last, dusk ? "dawn,day,dusk" : "day", report->clamped, (unsigned)report->ring_gap_m);
        FileSet out;
        fileset_init(&out);
        ExchangeError err = { { 0 } };
        ok = len > 0 && len < (int)sizeof ini && fileset_add(&out, "project.ini", (const uint8_t *)ini, (size_t)len) && fileset_move_prefixed(&out, &piece, "piece/");
        if (!ok) refuse(why, why_cap, "cannot lay the project out", "");
        else if (!(ok = fsio_write_tree(making, &out, 0, &err))) refuse(why, why_cap, err.message, "");
        else if (!(ok = rename(making, dir) == 0)) refuse(why, why_cap, "cannot make the project", strerror(errno));
        if (!ok) fsio_remove_tree(making);
        fileset_free(&out);
    }
    fileset_free(&piece);
    return ok;
}

/* project.ini's `key` into `value`, "" when it has none */
static void ini_get(const char *ini, const char *key, char *value, size_t cap)
{
    const size_t n = strlen(key);
    value[0] = '\0';
    for (const char *line = ini; line != NULL && *line != '\0'; line = strchr(line, '\n'), line = line != NULL ? line + 1 : NULL)
        if (strncmp(line, key, n) == 0 && line[n] == '=') {
            snprintf(value, cap, "%.*s", (int)strcspn(line + n + 1, "\r\n"), line + n + 1);
            return;
        }
}

static char *read_ini(const char *dir)
{
    char path[PATH_CAP];
    ExchangeError err = { { 0 } };
    size_t size = 0;
    if (snprintf(path, sizeof path, "%s/project.ini", dir) >= (int)sizeof path) return NULL;
    uint8_t *data = fsio_read_file(path, &size, &err);
    char *text = data != NULL ? malloc(size + 1) : NULL;
    if (text != NULL) memcpy(text, data, size), text[size] = '\0';
    free(data);
    return text;
}

int aw6_project_present(const char *dir)
{
    char *ini = read_ini(dir);
    char source[16] = "";
    if (ini != NULL) ini_get(ini, "source", source, sizeof source);
    free(ini);
    return strcmp(source, "aw6") == 0 || strcmp(source, "nfs3") == 0 || strcmp(source, "nfs2") == 0;
}

/* the length of the road of every stage in `piece`, metres */
static double road_metres(const FileSet *piece, const char *stem, int stages)
{
    double metres = 0;
    for (int n = 1; n <= stages; ++n) {
        char name[TRACK_PIECE_PATH];
        snprintf(name, sizeof name, "SIMDATA/MISC/%s%d.TRI", stem, n);
        const SetFile *f = fileset_find(piece, name);
        Tri tri;
        if (f == NULL || tri_open(&tri, f->data, f->size) != TRI_OK) continue;
        TriNode was = { 0 }, node;
        for (uint32_t i = 0; i < tri.segment_count * TRI_NODES_PER_SEGMENT && tri_node(&tri, i, &node) == TRI_OK; ++i, was = node)
            if (i > 0) metres += hypot((double)node.position.x - was.position.x, (double)node.position.z - was.position.z) / 65536.0;
    }
    return metres;
}

/* mod.ini from project.ini, the card's keys only */
static int make_card(const char *ini, const FileSet *piece, char *card, size_t cap, ModInfo *info, char *why, size_t why_cap)
{
    static const char *const KEYS[] = { "id", "name", "stem", "kind", "segments", "laps", "traits_from", "times", "traffic", "police", "police_car" };
    size_t n = 0;
    char value[MOD_INI_DESCRIPTION_MAX + 1], stem[TRACK_PIECE_STEM_MAX + 1], segments[8], author[MOD_INI_AUTHOR_MAX + 1], description[MOD_INI_DESCRIPTION_MAX + 1], licence[MOD_INI_LICENCE_MAX + 1], texts[MOD_INI_MAX_SIZE];
    for (size_t k = 0; k < sizeof KEYS / sizeof KEYS[0]; ++k) {
        ini_get(ini, KEYS[k], value, sizeof value);
        if (value[0] == '\0') continue;
        const int m = snprintf(card + n, cap - n, "%s=%s\n", KEYS[k], value);
        if (m < 0 || (size_t)m >= cap - n) return refuse(why, why_cap, "the card does not fit mod.ini", "");
        n += (size_t)m;
    }
    ini_get(ini, "stem", stem, sizeof stem);
    ini_get(ini, "segments", segments, sizeof segments);
    ini_get(ini, "author", author, sizeof author);
    ini_get(ini, "description", description, sizeof description);
    ini_get(ini, "licence", licence, sizeof licence);
    const double metres = road_metres(piece, stem, atoi(segments));
    if (!mod_ini_text_keys(author, description, texts, sizeof texts)) return refuse(why, why_cap, "the card does not fit mod.ini", "");
    char version[MOD_INI_VERSION_MAX + 1];
    ini_get(ini, "version", version, sizeof version);
    const int m = snprintf(card + n, cap - n, "version=%s\ntype=track\nroad=asphalt\nedge=grass\nlength=%.1f km\n%s%s%s%s", version[0] != '\0' ? version : "0.1", metres / 1000, texts,
                           licence[0] != '\0' ? "licence=" : "", licence, licence[0] != '\0' ? "\n" : "");
    if (m < 0 || (size_t)m >= cap - n) return refuse(why, why_cap, "the card does not fit mod.ini", "");
    return mod_ini_parse((const uint8_t *)card, strlen(card), info, why, why_cap);
}

/* project.ini's text (the caller frees) with the card made from it and the files of piece/ in `piece`; NULL with `why` */
static char *open_project(const char *dir, FileSet *piece, char *card, size_t card_cap, ModInfo *info, char *why, size_t why_cap)
{
    char path[PATH_CAP];
    ExchangeError err = { { 0 } };
    char *ini = read_ini(dir);
    if (ini == NULL) return refuse(why, why_cap, "cannot read", "project.ini"), NULL;
    if (snprintf(path, sizeof path, "%s/piece", dir) >= (int)sizeof path || !fsio_read_tree(path, piece, &err)) refuse(why, why_cap, "cannot read the project's files", err.message);
    else if (make_card(ini, piece, card, card_cap, info, why, why_cap)) return ini;
    free(ini);
    return NULL;
}

static int has_dusk_art(const FileSet *piece, const char *ini);

int aw6_project_open(const char *dir, Aw6Project *out, char *why, size_t why_cap)
{
    why[0] = '\0';
    memset(out, 0, sizeof *out);
    char card[MOD_INI_MAX_SIZE], value[16];
    FileSet piece;
    fileset_init(&piece);
    char *ini = open_project(dir, &piece, card, sizeof card, &out->card, why, why_cap);
    if (ini != NULL) {
        ini_get(ini, "clamped", value, sizeof value);
        out->clamped = atoi(value);
        ini_get(ini, "ring_gap_m", value, sizeof value);
        out->ring_gap_m = (uint32_t)strtoul(value, NULL, 10);
        out->dusk = has_dusk_art(&piece, ini);
    }
    free(ini);
    fileset_free(&piece);
    return ini != NULL;
}

int aw6_project_files(const char *dir, FileSet *out, char *from, size_t from_cap, char *why, size_t why_cap)
{
    why[0] = '\0';
    if (from_cap > 0) from[0] = '\0';
    char card[MOD_INI_MAX_SIZE];
    FileSet piece;
    fileset_init(&piece);
    ModInfo info;
    char *ini = open_project(dir, &piece, card, sizeof card, &info, why, why_cap);
    int ok = ini != NULL;
    if (ok) {
        ini_get(ini, "base", from, from_cap);
        Report report;
        report_init(&report);
        if (!track_piece_check(&info, &piece, NULL, &report)) {
            char text[512];
            report_text(&report, VALIDATE_COMPATIBLE, text, sizeof text);
            ok = refuse(why, why_cap, "the piece is not good", text);
        }
        report_free(&report);
    }
    if (ok && !(ok = fileset_add(out, "mod.ini", (const uint8_t *)card, strlen(card)) && fileset_move_prefixed(out, &piece, ""))) refuse(why, why_cap, "cannot lay the piece out", "");
    free(ini);
    fileset_free(&piece);
    return ok;
}

int aw6_project_build(const char *dir, char *zip, size_t zip_cap, char *why, size_t why_cap)
{
    char path[PATH_CAP], from[8];
    ExchangeError err = { { 0 } };
    FileSet pack;
    fileset_init(&pack);
    int ok = aw6_project_files(dir, &pack, from, sizeof from, why, why_cap);
    if (ok) {
        const SetFile *ini = fileset_find(&pack, "mod.ini");
        ModInfo info;
        ok = mod_ini_parse(ini->data, ini->size, &info, why, why_cap);
        size_t size = 0;
        uint8_t *bytes = ok ? zip_write_stored(&pack, &size) : NULL;
        if (ok && bytes == NULL) ok = refuse(why, why_cap, "the piece does not fit a zip", "");
        if (ok && (snprintf(path, sizeof path, "%s/build", dir) >= (int)sizeof path || (mkdir(path, 0755) != 0 && errno != EEXIST))) ok = refuse(why, why_cap, "cannot make", path);
        if (ok && snprintf(zip, zip_cap, "%s/build/%s.zip", dir, info.id) >= (int)zip_cap) ok = refuse(why, why_cap, "the path is too long", "");
        if (ok && !fsio_write_atomic(zip, bytes, size, &err)) ok = refuse(why, why_cap, err.message, "");
        free(bytes);
    }
    fileset_free(&pack);
    return ok;
}

/* `text` without the spaces at its ends into `out`; 0 when it holds a control character (a line break would be another key) or more than `max` bytes */
static int card_line(const char *text, size_t max, char *out, size_t cap)
{
    for (const unsigned char *c = (const unsigned char *)text; *c != '\0'; ++c)
        if (*c < 0x20) return 0;
    while (*text == ' ') ++text;
    size_t n = strlen(text);
    while (n > 0 && text[n - 1] == ' ') --n;
    if (n > max || n >= cap) return 0;
    memcpy(out, text, n);
    out[n] = '\0';
    return 1;
}

/* `times` ("dusk,day") in the order dawn, day, dusk; 0 when it is empty, holds another word or one twice, or dawn or dusk with no dusk art */
static int card_times(const char *times, int dusk, char *out, size_t cap)
{
    static const char *const WORDS[3] = { "dawn", "day", "dusk" };
    int on[3] = { 0 };
    for (const char *word = times;; word += strcspn(word, ",") + 1) {
        const size_t len = strcspn(word, ",");
        int i = 0;
        while (i < 3 && (strlen(WORDS[i]) != len || strncmp(word, WORDS[i], len) != 0)) ++i;
        if (i == 3 || on[i] || (i != 1 && !dusk)) return 0;
        on[i] = 1;
        if (word[len] == '\0') break;
    }
    size_t n = 0;
    out[0] = '\0';
    for (int i = 0; i < 3; ++i)
        if (on[i]) n += (size_t)snprintf(out + n, cap - n, "%s%s", n > 0 ? "," : "", WORDS[i]);
    return 1;
}

static int has_dusk_art(const FileSet *piece, const char *ini)
{
    char stem[TRACK_PIECE_STEM_MAX + 1], root[16], name[TRACK_PIECE_PATH];
    ini_get(ini, "stem", stem, sizeof stem);
    snprintf(root, sizeof root, "%s1", stem);
    snprintf(name, sizeof name, TRACK_KIT_PARTS[TRACK_KIT_DUSK].piece, root);
    return fileset_find(piece, name) != NULL;
}

/* project.ini's text with `key`'s line holding `value` (a line added when there is none), into `out`; 0 when it does not fit */
static int ini_set(const char *ini, const char *key, const char *value, char *out, size_t cap)
{
    const size_t k = strlen(key);
    size_t n = 0;
    int found = 0;
    for (const char *line = ini; *line != '\0';) {
        const size_t len = strcspn(line, "\n"), step = len + (line[len] == '\n');
        const int mine = strncmp(line, key, k) == 0 && line[k] == '=';
        const int m = mine ? snprintf(out + n, cap - n, "%s=%s\n", key, value) : snprintf(out + n, cap - n, "%.*s\n", (int)len, line);
        if (m < 0 || (size_t)m >= cap - n) return 0;
        n += (size_t)m, found |= mine, line += step;
    }
    if (found) return 1;
    const int m = snprintf(out + n, cap - n, "%s=%s\n", key, value);
    return m >= 0 && (size_t)m < cap - n;
}

int aw6_project_save(const char *dir, const char *name, const char *description, const char *times, char *why, size_t why_cap)
{
    why[0] = '\0';
    char title[MOD_INI_NAME_MAX + 1], text[MOD_INI_DESCRIPTION_MAX + 1], when[MOD_INI_TIMES_MAX + 1], card[MOD_INI_MAX_SIZE], path[PATH_CAP];
    char a[2048], b[2048], c[2048];
    if (!card_line(name, MOD_INI_NAME_MAX, title, sizeof title) || title[0] == '\0') return refuse(why, why_cap, "the name is empty, too long or has a line break", "");
    if (!card_line(description, MOD_INI_DESCRIPTION_MAX, text, sizeof text)) return refuse(why, why_cap, "the description is too long or has a line break", "");
    FileSet piece;
    fileset_init(&piece);
    ModInfo info;
    char *ini = open_project(dir, &piece, card, sizeof card, &info, why, why_cap);
    int ok = ini != NULL;
    if (ok && !(ok = card_times(times, has_dusk_art(&piece, ini), when, sizeof when))) refuse(why, why_cap, "the times of day are some of dawn, day and dusk; dawn and dusk need dusk art", "");
    if (ok && !(ok = ini_set(ini, "name", title, a, sizeof a) && ini_set(a, "description", text, b, sizeof b) && ini_set(b, "times", when, c, sizeof c)))
        refuse(why, why_cap, "project.ini is too long", "");
    if (ok) ok = make_card(c, &piece, card, sizeof card, &info, why, why_cap);
    ExchangeError err = { { 0 } };
    if (ok && !(ok = snprintf(path, sizeof path, "%s/project.ini", dir) < (int)sizeof path && fsio_write_atomic(path, (const uint8_t *)c, strlen(c), &err))) refuse(why, why_cap, err.message, "");
    free(ini);
    fileset_free(&piece);
    return ok;
}

int aw6_project_save_version(const char *dir, const char *version, char *why, size_t why_cap)
{
    why[0] = '\0';
    char text[MOD_INI_VERSION_MAX + 1], card[MOD_INI_MAX_SIZE], path[PATH_CAP], with[2048];
    if (!card_line(version, MOD_INI_VERSION_MAX, text, sizeof text) || text[0] == '\0') return refuse(why, why_cap, "the version is empty, too long or has a line break", "");
    FileSet piece;
    fileset_init(&piece);
    ModInfo info;
    char *ini = open_project(dir, &piece, card, sizeof card, &info, why, why_cap);
    int ok = ini != NULL;
    if (ok && !(ok = ini_set(ini, "version", text, with, sizeof with))) refuse(why, why_cap, "project.ini is too long", "");
    if (ok) ok = make_card(with, &piece, card, sizeof card, &info, why, why_cap);
    ExchangeError err = { { 0 } };
    if (ok && !(ok = snprintf(path, sizeof path, "%s/project.ini", dir) < (int)sizeof path && fsio_write_atomic(path, (const uint8_t *)with, strlen(with), &err))) refuse(why, why_cap, err.message, "");
    free(ini);
    fileset_free(&piece);
    return ok;
}

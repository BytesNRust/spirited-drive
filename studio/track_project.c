/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See track_project.h. */
#include "studio/track_project.h"

#include "formats/mod_ini.h"
#include "formats/png.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum {
    CARD_W = 208,
    CARD_H = 127,   /* a track's card.png (mod_check.c) */
    CARD_EDGE = 8,
};

static void plot(uint8_t *rgba, int x, int y)
{
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int px = x + dx, py = y + dy;
            if (px >= 0 && px < CARD_W && py >= 0 && py < CARD_H) memcpy(rgba + 4 * ((size_t)py * CARD_W + px), "\xf0\xf0\xf0\xff", 4);
        }
}

/* card.png: the road of `tri` seen from above on a flat background, north up */
int track_card_picture(const Tri *tri, FileSet *set)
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

int track_project_begin(const char *project, int force, char *mod, size_t cap, ExchangeError *err)
{
    char ini[1024];
    struct stat st;
    if (snprintf(ini, sizeof ini, "%s/project.ini", project) >= (int)sizeof ini || snprintf(mod, cap, "%s.raw", project) >= (int)cap)
        return exchange_fail(err, "the path is too long"), 0;
    if (!force && stat(ini, &st) == 0) return exchange_fail(err, "%s exists already, a project; --force writes over it", project), 0;
    if (stat(mod, &st) == 0) return exchange_fail(err, "%s is in the way: move or delete it", mod), 0;
    return 1;
}

/* the value of `key`'s line in the project.ini `text`, into `value`; 0 when it has no such line */
static int ini_line(const char *text, size_t size, const char *key, char *value, size_t cap)
{
    const size_t k = strlen(key);
    for (size_t at = 0; at < size;) {
        const char *end = memchr(text + at, '\n', size - at);
        const size_t len = end != NULL ? (size_t)(end - (text + at)) : size - at;
        if (len > k && memcmp(text + at, key, k) == 0 && text[at + k] == '=') {
            snprintf(value, cap, "%.*s", (int)(len - k - 1), text + at + k + 1);
            value[strcspn(value, "\r")] = '\0';
            return 1;
        }
        at += len + 1;
    }
    return 0;
}

/* A project written over (`old` its project.ini) keeps what its user wrote: every line of `old` stays, but for the keys the import itself decides
 * (and the name, when `named`), which take `ini`'s; the keys `old` lacks are added. 0 when it does not fit. */
static int keep_lines(const char *old, size_t old_size, const char *ini, int named, char *out, size_t cap)
{
    static const char *const OWN[] = { "source", "base", "id", "stem", "kind", "segments", "clamped", "ring_gap_m", "name" };
    const size_t own = sizeof OWN / sizeof OWN[0] - (named ? 0 : 1), ini_size = strlen(ini);
    size_t n = 0;
    for (int pass = 0; pass < 2; ++pass) {
        const char *text = pass == 0 ? old : ini;
        const size_t size = pass == 0 ? old_size : ini_size;
        for (size_t at = 0; at < size;) {
            const char *end = memchr(text + at, '\n', size - at);
            const size_t len = end != NULL ? (size_t)(end - (text + at)) : size - at;
            const char *equals = memchr(text + at, '=', len);
            char key[32], value[512];
            const size_t k = equals != NULL ? (size_t)(equals - (text + at)) : 0;
            snprintf(key, sizeof key, "%.*s", (int)k, text + at);
            const char *line = text + at;
            int take = 1, replaced = 0;
            if (pass == 1) take = k > 0 && !ini_line(old, old_size, key, value, sizeof value);
            else
                for (size_t i = 0; i < own; ++i)
                    if (strcmp(key, OWN[i]) == 0 && ini_line(ini, ini_size, key, value, sizeof value)) replaced = 1;
            if (take) {
                const int wrote = replaced ? snprintf(out + n, cap - n, "%s=%s\n", key, value) : snprintf(out + n, cap - n, "%.*s\n", (int)len, line);
                if (wrote < 0 || (size_t)wrote >= cap - n) return 0;
                n += (size_t)wrote;
            }
            at += len + 1;
        }
    }
    return 1;
}

/* project.ini and piece/ of the mod `piece` into `out`; `old` is the project.ini being written over, or NULL */
static int lay_out(FileSet *piece, int game, const char *donor, int named, const uint8_t *old, size_t old_size, FileSet *out, ExchangeError *err)
{
    const SetFile *card = fileset_find(piece, "mod.ini");
    ModInfo info;
    char why[256] = "it has no mod.ini";
    if (card == NULL || !mod_ini_parse(card->data, card->size, &info, why, sizeof why)) return exchange_fail(err, "the converted track is not good: %s", why), 0;
    char name[64], ini[2048], kept[8192], races[MOD_INI_POLICE_MAX + 64];
    Tri tri;
    snprintf(name, sizeof name, "SIMDATA/MISC/%s1.TRI", info.stem);
    const SetFile *road = fileset_find(piece, name);
    if (road == NULL || tri_open(&tri, road->data, road->size) != TRI_OK) return exchange_fail(err, "the converted road does not open"), 0;
    if (!track_card_picture(&tri, piece)) return exchange_fail(err, "cannot draw the card picture"), 0;
    char base[4];
    snprintf(base, sizeof base, "%.*s", strncmp(donor, "TR", 2) == 0 ? 3 : 2, donor);   /* what the zip's patches start from (provenance.h) */
    snprintf(races, sizeof races, "%s%s%s%s%s%s%s%s%s", info.traffic[0] != '\0' ? "traffic=" : "", info.traffic, info.traffic[0] != '\0' ? "\n" : "",
             info.police[0] != '\0' ? "police=" : "", info.police, info.police[0] != '\0' ? "\n" : "",
             info.police_car[0] != '\0' ? "police_car=" : "", info.police_car, info.police_car[0] != '\0' ? "\n" : "");
    const int len = snprintf(ini, sizeof ini,
                             "source=nfs%d\nbase=%s\nid=%s\nname=%s\nauthor=\ndescription=\nstem=%s\nkind=circuit\nsegments=1\nlaps=long\ntimes=day\nclamped=0\nring_gap_m=0\n"
                             "%s%s%s%s%s%s%s",
                             game, base, info.id, info.name, info.stem, info.road[0] != '\0' ? "road=" : "", info.road, info.road[0] != '\0' ? "\n" : "",
                             info.edge[0] != '\0' ? "edge=" : "", info.edge, info.edge[0] != '\0' ? "\n" : "", races);
    const char *text = ini;
    if (len > 0 && len < (int)sizeof ini && old != NULL) text = keep_lines((const char *)old, old_size, ini, named, kept, sizeof kept) ? kept : NULL;
    if (len <= 0 || len >= (int)sizeof ini || text == NULL || !fileset_add(out, "project.ini", (const uint8_t *)text, strlen(text)) || !fileset_move_prefixed(out, piece, "piece/"))
        return exchange_fail(err, "cannot lay the project out"), 0;
    return 1;
}

int track_project_end(int imported, const char *mod, int game, const char *donor, int named, const char *project, int force, ExchangeError *err)
{
    FileSet piece, out;
    fileset_init(&piece);
    fileset_init(&out);
    char path[1024];
    size_t old_size = 0;
    uint8_t *old = NULL;
    ExchangeError none = { { 0 } };   /* no project there yet */
    if (force && snprintf(path, sizeof path, "%s/project.ini", project) < (int)sizeof path) old = fsio_read_file(path, &old_size, &none);
    const int ok = imported && fsio_read_tree(mod, &piece, err) && lay_out(&piece, game, donor, named, old, old_size, &out, err) && fsio_write_tree(project, &out, force, err);
    free(old);
    if (ok) printf("project %s: open its workspace in Studio to build its zip\n", project);
    fileset_free(&piece);
    fileset_free(&out);
    (void)fsio_remove_tree(mod);
    return ok;
}

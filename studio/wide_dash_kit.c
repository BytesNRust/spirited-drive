/* See wide_dash_kit.h. */
#include "studio/wide_dash_kit.h"

#include "formats/mod_check.h"
#include "formats/car_kit_paths.h"
#include "formats/png.h"
#include "formats/wide_dash.h"
#include "studio/car_kit.h"
#include "studio/fsio.h"

#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* what the game reads of a car's wide dash, after its stem (mod_check.c); the first is the picture */
static const char *const PARTS[] = { ".png", ".txt", "_body.png", "_wiper.png", "_wiper1.png", "_wiper2.png", "_wiper3.png", "_wiper4.png", "_mask.png",
                                     "_wiper_side.png", "_wiper_top.png" };
enum { PART_COUNT = sizeof PARTS / sizeof PARTS[0], PART_TXT = 1, PART_DRAWINGS = PART_COUNT - 2 };   /* the last two: the wiper's drawings, small pictures */

/* <kit>/SIMDATA/DASH/<STEM>DH.FSH into `path`, the stem into `stem` */
static int bank_of(const char *kit, char *path, size_t path_cap, char *stem, size_t cap, ExchangeError *err)
{
    char dir[PATH_MAX];
    int found = 0;
    if (fsio_find_ci(kit, "SIMDATA/DASH", dir, sizeof dir)) {
        DIR *d = opendir(dir);
        for (struct dirent *e; d != NULL && !found && (e = readdir(d)) != NULL;) {
            const size_t n = strlen(e->d_name);
            if (n <= 6 || strcasecmp(e->d_name + n - 6, "DH.FSH") != 0 || n - 6 >= cap) continue;
            for (size_t i = 0; i < n - 6; i++) stem[i] = (char)toupper((unsigned char)e->d_name[i]);
            stem[n - 6] = '\0';
            snprintf(path, path_cap, "%s/%s", dir, e->d_name);
            found = 1;
        }
        if (d != NULL) closedir(d);
    }
    if (!found) exchange_fail(err, "%s: the car has no dashboard of its own (SIMDATA/DASH): a wide picture goes over one", kit);
    return found;
}

int wide_dash_kit_stem(const char *kit, char *stem, size_t cap, ExchangeError *err)
{
    char path[PATH_MAX];
    return bank_of(kit, path, sizeof path, stem, cap, err);
}

int wide_dash_kit_template(const char *kit, char *path, size_t cap, ExchangeError *err)
{
    char bank[PATH_MAX], stem[16], to[PATH_MAX];
    if (!bank_of(kit, bank, sizeof bank, stem, sizeof stem, err)) return 0;
    size_t len = 0, png_len = 0;
    uint8_t *fsh = fsio_read_file(bank, &len, err), *png = NULL;
    int ok = fsh != NULL && wide_dash_template(fsh, len, &png, &png_len, err);
    free(fsh);
    snprintf(to, sizeof to, "%s/%s/%s_template.png", kit, car_kit_path(CAR_KIT_SRC_DASH_WIDE), stem);
    ok = ok && fsio_write_atomic(to, png, png_len, err);
    free(png);
    if (ok && path != NULL) snprintf(path, cap, "%s", to);
    return ok;
}

/* a line of `txt` starts with `start` */
static int has_line(const uint8_t *txt, size_t len, const char *start)
{
    const size_t n = strlen(start);
    for (size_t at = 0; txt != NULL && at + n <= len; at++)
        if ((at == 0 || txt[at - 1] == '\n') && memcmp(txt + at, start, n) == 0) return 1;
    return 0;
}

/* `line` added after the text of `*txt` */
static int add_line(uint8_t **txt, size_t *len, const char *line)
{
    const size_t n = strlen(line), gap = *len > 0 && (*txt)[*len - 1] != '\n';
    uint8_t *grown = realloc(*txt, *len + gap + n);
    if (grown == NULL) return 0;
    if (gap) grown[*len] = '\n';
    memcpy(grown + *len + gap, line, n);
    *txt = grown, *len += gap + n;
    return 1;
}

static void part_path(char *out, size_t cap, const char *kit, const char *stem, int part)
{
    snprintf(out, cap, "%s/%s/%s%s", kit, car_kit_path(CAR_KIT_GEN_DASH_WIDE), stem, PARTS[part]);
}

int wide_dash_kit_picture(const char *kit, char *path, size_t cap)
{
    char stem[16];
    ExchangeError err = { { 0 } };
    if (!wide_dash_kit_stem(kit, stem, sizeof stem, &err)) return 0;
    part_path(path, cap, kit, stem, 0);
    return fsio_exists(path);
}

/* the files that sit beside `png` under its name, read; 0 with the reason when one is a picture of the wrong size */
static int read_parts(const char *png, uint8_t *data[PART_COUNT], size_t len[PART_COUNT], ExchangeError *err)
{
    const size_t n = strlen(png);
    if (n < 4 || strcasecmp(png + n - 4, ".png") != 0) return 1;
    for (int i = PART_TXT; i < PART_COUNT; i++) {
        char path[PATH_MAX];
        snprintf(path, sizeof path, "%.*s%s", (int)(n - 4), png, PARTS[i]);
        if (!fsio_exists(path)) continue;
        data[i] = fsio_read_file(path, &len[i], err);
        if (data[i] == NULL) return 0;
        uint32_t w = 0, h = 0;
        if (i >= PART_DRAWINGS) {
            if (png_size(data[i], len[i], &w, &h) != PNG_OK || w > MOD_WIPER_DRAWING_W || h > MOD_WIPER_DRAWING_H) {
                exchange_fail(err, "%s is not a PNG of at most %d x %d", path, MOD_WIPER_DRAWING_W, MOD_WIPER_DRAWING_H);
                return 0;
            }
        } else if (i != PART_TXT && (png_size(data[i], len[i], &w, &h) != PNG_OK || w != WIDE_DASH_W || h != WIDE_DASH_H)) {
            exchange_fail(err, "%s is not a %d x %d PNG", path, WIDE_DASH_W, WIDE_DASH_H);
            return 0;
        }
    }
    return 1;
}

/* the text at `data` (NULL: none) with these wiper lines; 0 out of memory */
static int put_wipers(uint8_t **data, size_t *len, const WiperPoints *points, int count)
{
    size_t n = 0;
    char *const made = wiper_points_write(*data != NULL ? (const char *)*data : "", *data != NULL ? *len : 0, points, count, &n);
    if (made == NULL) return 0;
    free(*data);
    *data = (uint8_t *)made, *len = n;
    return 1;
}

int wide_dash_kit_wipers(const char *kit, WiperPoints out[WIPER_LINES])
{
    char stem[16], path[PATH_MAX];
    ExchangeError err = { { 0 } };
    if (!wide_dash_kit_picture(kit, path, sizeof path) || !wide_dash_kit_stem(kit, stem, sizeof stem, &err)) return 0;
    part_path(path, sizeof path, kit, stem, PART_TXT);
    size_t len = 0;
    uint8_t *const text = fsio_exists(path) ? fsio_read_file(path, &len, &err) : NULL;
    const int count = text != NULL ? wiper_points_read((const char *)text, len, out) : 0;
    free(text);
    return count;
}

int wide_dash_kit_wipers_set(const char *kit, const WiperPoints *points, int count, ExchangeError *err)
{
    char stem[16], path[PATH_MAX];
    if (!wide_dash_kit_stem(kit, stem, sizeof stem, err)) return 0;
    if (!wide_dash_kit_picture(kit, path, sizeof path)) {
        exchange_fail(err, "the car has no wide picture to put wipers on");
        return 0;
    }
    part_path(path, sizeof path, kit, stem, PART_TXT);
    size_t len = 0;
    uint8_t *data = fsio_exists(path) ? fsio_read_file(path, &len, err) : NULL;
    if (data == NULL && fsio_exists(path)) return 0;
    int ok = put_wipers(&data, &len, points, count);
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && fsio_write_atomic(path, data, len, err);
    free(data);
    if (ok) car_kit_lock(kit);
    return ok;
}

int wide_dash_kit_apply(const char *kit, const char *png, ExchangeError *err)
{
    char stem[16], mirror[40], to[PATH_MAX];
    if (!wide_dash_kit_stem(kit, stem, sizeof stem, err)) return 0;
    size_t len = 0;
    uint8_t *source = fsio_read_file(png, &len, err), *data[PART_COUNT] = { NULL };
    size_t lens[PART_COUNT] = { 0 };
    int ok = source != NULL && read_parts(png, data, lens, err), box[4];
    const int *behind = NULL;
    if (ok && has_line(data[PART_TXT], lens[PART_TXT], "behind_mirror=keep")) {
        char bank[PATH_MAX];
        size_t fsh_len = 0;
        uint8_t *fsh = bank_of(kit, bank, sizeof bank, stem, sizeof stem, err) ? fsio_read_file(bank, &fsh_len, err) : NULL;
        if (fsh != NULL && wide_dash_mirror_box(fsh, fsh_len, box)) behind = box;
        ok = fsh != NULL;
        free(fsh);
    }
    ok = ok && wide_dash_apply(source, len, behind, &data[0], &lens[0], mirror, err);
    if (ok && data[PART_TXT] == NULL && mirror[0] != '\0') {
        data[PART_TXT] = (uint8_t *)strdup(mirror), lens[PART_TXT] = strlen(mirror);
        ok = data[PART_TXT] != NULL;
    } else if (ok && mirror[0] != '\0' && has_line(data[PART_TXT], lens[PART_TXT], "behind_mirror=") && !has_line(data[PART_TXT], lens[PART_TXT], "mirror=")) {
        ok = add_line(&data[PART_TXT], &lens[PART_TXT], mirror);   /* a .txt that only marks: the painted mirror's place still goes in */
    }
    WiperPoints kept[WIPER_LINES], own[WIPER_LINES];   /* the Studio's wiper points stay unless the new picture brings its own */
    const int old = ok ? wide_dash_kit_wipers(kit, kept) : 0;
    if (old > 0 && (data[PART_TXT] == NULL || wiper_points_read((const char *)data[PART_TXT], lens[PART_TXT], own) == 0))
        ok = put_wipers(&data[PART_TXT], &lens[PART_TXT], kept, old);
    for (int i = 0; ok && i < PART_COUNT; i++) {
        part_path(to, sizeof to, kit, stem, i);
        if (data[i] != NULL) ok = fsio_write_atomic(to, data[i], lens[i], err);
        else if (fsio_exists(to)) fsio_remove(to);
    }
    for (int i = 0; i < PART_COUNT; i++) free(data[i]);
    free(source);
    if (ok) car_kit_lock(kit);
    return ok;
}

int wide_dash_kit_remove(const char *kit, ExchangeError *err)
{
    char stem[16], path[PATH_MAX];
    if (!wide_dash_kit_stem(kit, stem, sizeof stem, err)) return 0;
    for (int i = 0; i < PART_COUNT; i++) {
        part_path(path, sizeof path, kit, stem, i);
        if (fsio_exists(path) && !fsio_remove(path)) { exchange_fail(err, "cannot remove %s", path); return 0; }
    }
    return 1;
}

int wide_dash_command(int argc, char **argv, ExchangeError *err)
{
    char path[PATH_MAX];
    if (argc == 3 && strcmp(argv[2], "template") == 0) {
        if (!wide_dash_kit_template(argv[1], path, sizeof path, err)) return 0;
        printf("%s: the car's screen on a %d x %d picture, the start of a wide one\n", path, WIDE_DASH_W, WIDE_DASH_H);
        return 1;
    }
    if (argc == 4 && strcmp(argv[2], "apply") == 0) {
        if (!wide_dash_kit_apply(argv[1], argv[3], err)) return 0;
        printf("the car has the wide picture: build it to see it in the game\n");
        return 1;
    }
    if (argc >= 3 && strcmp(argv[2], "wipers") == 0 && (argc - 3) % 6 == 0 && argc - 3 <= 6 * WIPER_LINES) {
        WiperPoints p[WIPER_LINES];
        for (int i = 0; i < (argc - 3) / 6; i++) {
            float *const to[6] = { &p[i].px, &p[i].py, &p[i].rx, &p[i].ry, &p[i].tx, &p[i].ty };
            for (int j = 0; j < 6; j++) *to[j] = strtof(argv[3 + 6 * i + j], NULL);
        }
        return wide_dash_kit_wipers_set(argv[1], p, (argc - 3) / 6, err);
    }
    if (argc == 3 && strcmp(argv[2], "remove") == 0) return wide_dash_kit_remove(argv[1], err);
    exchange_fail(err, "usage: tnfs-studio car wide-dash KIT_DIR template | apply PICTURE.png | wipers [PX PY RX RY TX TY]... | remove");
    return 0;
}

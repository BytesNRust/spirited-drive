/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/od1.h"

#include "formats/car_mask_codec.h"
#include "formats/cfm_build.h"
#include "formats/od1.h"
#include "formats/od1_bank.h"
#include "formats/od1_cockpit.h"
#include "formats/od1_dash.h"
#include "formats/car_piece.h"
#include "formats/slots.h"
#include "formats/od1_mesh.h"
#include "formats/psx_vag.h"
#include "iso/iso9660.h"
#include "studio/car_card.h"
#include "studio/car_new.h"
#include "studio/fsio.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { CARS = 128, CODE = 16, VSM_MOST = 4 << 20 /* the disc's largest is under 100 KB */, NAME = 80 };

#define USAGE                                                                                                       \
    "usage: tnfs-studio od1 list DISC | tnfs-studio od1 import DISC COD PIECE [--donor CAR] [--id ID] [--name NAME] " \
    "[--data DIR] [--port-data DIR] [--force] | tnfs-studio od1 dash DISC COD PIECE [--data DIR] [--force]"

typedef struct {
    IsoImage *iso;      /* NULL: a folder */
    char dir[1024];
} Disc;

static int by_name(const void *a, const void *b) { return strcmp(a, b); }

/* the code of a root file "Z<CODE>.VSM" (whatever its case), "" when the name is not one */
static void code_of(const char *file, char *out)
{
    const size_t n = strlen(file);
    out[0] = '\0';
    if (n < 6 || n - 5 >= CODE || toupper((unsigned char)file[0]) != 'Z' || strcasecmp(file + n - 4, ".VSM") != 0) return;
    memcpy(out, file + 1, n - 5), out[n - 5] = '\0';
}

/* the codes of the disc's cars, sorted; -1 with `err` when the disc cannot be opened */
/* a PlayStation dump's folder holds its image instead of the files: 1 with `image` its path */
static int image_in(const char *dir, char *image, size_t cap)
{
    DIR *d = opendir(dir);
    if (d == NULL) return 0;
    int found = 0;
    for (struct dirent *e; !found && (e = readdir(d)) != NULL;) {
        const char *dot = strrchr(e->d_name, '.');
        if (dot == NULL || (strcasecmp(dot, ".bin") != 0 && strcasecmp(dot, ".iso") != 0)) continue;
        found = snprintf(image, cap, "%s/%s", dir, e->d_name) < (int)cap;
    }
    closedir(d);
    return found;
}

static int car_codes_of_image(Disc *disc, char codes[CARS][NAME])
{
    IsoEntry entries[600];
    const int found = iso_list(disc->iso, "", entries, 600);
    int n = 0;
    for (int i = 0; i < found && i < 600 && n < CARS; i++) {
        if (entries[i].is_dir) continue;
        code_of(entries[i].name, codes[n]);
        if (codes[n][0] != '\0') n++;
    }
    qsort(codes, (size_t)n, NAME, by_name);
    return n;
}

static int car_codes(Disc *disc, const char *path, char codes[CARS][NAME], ExchangeError *err)
{
    char why[160];
    int n = 0;
    if ((disc->iso = iso_open(path, why, sizeof why)) != NULL) {
        return car_codes_of_image(disc, codes);
    } else {
        DIR *d = opendir(path);
        if (d == NULL) return exchange_fail(err, "%s: %s", path, why), -1;
        snprintf(disc->dir, sizeof disc->dir, "%s", path);
        for (struct dirent *e; (e = readdir(d)) != NULL && n < CARS;) {
            code_of(e->d_name, codes[n]);
            if (codes[n][0] != '\0') n++;
        }
        closedir(d);
        char image[1200];
        if (n == 0 && image_in(path, image, sizeof image) && (disc->iso = iso_open(image, why, sizeof why)) != NULL) return car_codes_of_image(disc, codes);
    }
    qsort(codes, (size_t)n, NAME, by_name);
    return n;
}

/* a file of the disc's root, malloc'd */
static uint8_t *read_disc_file(const Disc *disc, const char *file_name, size_t *size, ExchangeError *err)
{
    char path[1200];
    if (disc->iso == NULL) {
        char found[1200];
        if (!fsio_find_ci(disc->dir, file_name, found, sizeof found)) return exchange_fail(err, "no %s", file_name), NULL;
        return fsio_read_file(found, size, err);
    }
    IsoEntry file;
    snprintf(path, sizeof path, "%s", file_name);
    if (!iso_stat(disc->iso, path, &file) || file.is_dir) return exchange_fail(err, "no %s", file_name), NULL;
    uint8_t *data = file.size <= VSM_MOST ? malloc((size_t)file.size + 1) : NULL;
    if (data == NULL || iso_read(disc->iso, &file, 0, data, file.size) != (int64_t)file.size) {
        free(data);
        return exchange_fail(err, "%s cannot be read", file_name), NULL;
    }
    *size = file.size;
    return data;
}

/* the car's archive, malloc'd */
static uint8_t *read_vsm(const Disc *disc, const char *code, size_t *size, ExchangeError *err)
{
    char name[CODE + 8];
    snprintf(name, sizeof name, "Z%s.VSM", code);
    return read_disc_file(disc, name, size, err);
}

/* the member `<code><ext>` of the archive; 0 with `err` naming it when there is none */
static int member_of(const uint8_t *vsm, size_t size, const char *code, const char *ext, const uint8_t **data, size_t *len, ExchangeError *err)
{
    char name[OD1_NAME + CODE];
    snprintf(name, sizeof name, "%s%s", code, ext);
    if (od1_member(vsm, size, name, data, len)) return 1;
    return exchange_fail(err, "no %s in Z%s.VSM", name, code), 0;
}

/* 1 with `out` when `code` is a car (read or not); 0 for the disc's other vehicles (BIGF archives) and the traffic file */
static int check_car(const Disc *disc, const char *code, DiscCar *out, size_t sizes[4])
{
    if (strncasecmp(code, "TRAFF", 5) == 0) return 0;
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *vsm = read_vsm(disc, code, &size, &err);
    if (vsm != NULL && size >= 4 && memcmp(vsm, "BIGF", 4) == 0) return free(vsm), 0;
    memset(out, 0, sizeof *out);
    snprintf(out->code, sizeof out->code, "%s", code);
    snprintf(out->name, sizeof out->name, "Skyline %s", code);
    const uint8_t *mesh, *tex, *pdn, *pbs;
    if (vsm != NULL && od1_members(vsm, size, NULL, 0) == 0) exchange_fail(&err, "not a car archive");
    else if (vsm != NULL && member_of(vsm, size, code, ".por", &mesh, &sizes[0], &err) && member_of(vsm, size, code, ".psh", &tex, &sizes[1], &err) &&
             member_of(vsm, size, code, ".PDN", &pdn, &sizes[2], &err))
        (void)member_of(vsm, size, code, ".PBS", &pbs, &sizes[3], &err);
    if (err.message[0] != '\0' || vsm == NULL) snprintf(out->why, sizeof out->why, "%.*s", (int)sizeof out->why - 1, err.message[0] != '\0' ? err.message : "no archive");
    free(vsm);
    return 1;
}

/* the cars of the disc at `path`; -1 with `err` when it cannot be read */
static int cars_of(const char *path, DiscCar *out, int cap, size_t (*sizes)[4], ExchangeError *err)
{
    static char codes[CARS][NAME];
    Disc disc = { 0 };
    const int n = car_codes(&disc, path, codes, err);
    int count = n < 0 ? -1 : 0, read = 0;
    for (int i = 0; i < n && count < cap; i++) {
        size_t own[4] = { 0 };
        if (!check_car(&disc, codes[i], &out[count], sizes != NULL ? sizes[count] : own)) continue;
        read += out[count].why[0] == '\0';
        count++;
    }
    if (disc.iso != NULL) iso_close(disc.iso);
    if (count >= 0 && read == 0) exchange_fail(err, "%s: no car (give the disc's folder or its image)", path);
    return count;
}

int od1_disc_cars(const char *disc, DiscCar *out, int cap, ExchangeError *err)
{
    const int n = cars_of(disc, out, cap, NULL, err);
    return n > 0 ? n : 0;
}

static int list(const char *path, ExchangeError *err)
{
    static DiscCar cars[CARS];
    static size_t sizes[CARS][4];
    memset(sizes, 0, sizeof sizes);
    const int n = cars_of(path, cars, CARS, sizes, err);
    int read = 0;
    for (int i = 0; i < n; i++) {
        if (cars[i].why[0] != '\0') printf("%-6s  cannot be read: %s\n", cars[i].code, cars[i].why);
        else printf("%-6s  mesh %zu bytes, textures %zu bytes, physics %zu + %zu bytes\n", cars[i].code, sizes[i][0], sizes[i][1], sizes[i][2], sizes[i][3]), read++;
    }
    return read > 0;
}

/* the CFM's two halves of the car: the mesh and bank of `mesh_name` and `bank_name`; 0 with `err` */
static int half(const uint8_t *vsm, size_t size, const char *code, const char *mesh_ext, const char *bank_ext, uint8_t **mesh, size_t *mesh_n,
                uint8_t **bank, size_t *bank_n, ExchangeError *err)
{
    const uint8_t *por, *psh;
    size_t por_n, psh_n;
    if (!member_of(vsm, size, code, mesh_ext, &por, &por_n, err) || !member_of(vsm, size, code, bank_ext, &psh, &psh_n, err)) return 0;
    if ((*mesh = od1_mesh_to_orip(por, por_n, mesh_n)) == NULL) return exchange_fail(err, "%s%s is not a mesh", code, mesh_ext), 0;
    return od1_bank(psh, psh_n, bank, bank_n, err);
}

/* the car's CFM, from its archive */
static uint8_t *build_cfm(const uint8_t *vsm, size_t size, const char *code, size_t *out_size, ExchangeError *err)
{
    uint8_t *child[CFM_CHILDREN] = { 0 }, *out = NULL;
    size_t len[CFM_CHILDREN] = { 0 };
    if (half(vsm, size, code, ".por", ".psh", &child[0], &len[0], &child[1], &len[1], err) &&
        half(vsm, size, code, "L.POR", "L.PSH", &child[2], &len[2], &child[3], &len[3], err) &&
        !cfm_build((const uint8_t *const *)child, len, &out, out_size, err))
        out = NULL;
    for (int i = 0; i < CFM_CHILDREN; i++) free(child[i]);
    return out;
}

/* over the donor's file `rel` of the piece */
static int put_file(const char *piece, const char *rel, const uint8_t *bytes, size_t size, ExchangeError *err)
{
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", piece, rel);
    return fsio_write_file(path, bytes, size, 1, err);
}

/* the donor's paint masks are of the donor's pictures: none of ours */
static void drop_masks(const char *piece, const char *stem)
{
    char path[1400], dir[1400];
    snprintf(dir, sizeof dir, "%s/car_masks/%s", piece, stem);
    DIR *d = opendir(dir);
    if (d == NULL) return;
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        fsio_remove(path);
    }
    closedir(d);
    fsio_prune_empty(dir, piece);
}

typedef struct {
    const char *piece, *stem, *suffix;
    ExchangeError *err;
} Masks;

static int write_mask(void *ctx, const char name[4], const uint8_t *classes, int w, int h)
{
    const Masks *m = ctx;
    uint8_t *png = NULL;
    size_t n = 0;
    if (!car_mask_write_grey(classes, w, h, &png, &n)) return exchange_fail(m->err, "out of memory"), 0;
    char rel[96];
    snprintf(rel, sizeof rel, "car_masks/%s/%.4s%s_mask.png", m->stem, name, m->suffix);
    const int ok = put_file(m->piece, rel, png, n, m->err);
    free(png);
    return ok;
}

/* the car's own masks: its tail lights, from the marker colour of both banks' pictures (the Restomod lights a brake from the mask alone) */
static int put_masks(const uint8_t *vsm, size_t size, const char *code, const char *piece, const char *stem, ExchangeError *err)
{
    static const struct { const char *ext, *suffix; } LEVEL[] = { { ".psh", "" }, { "L.PSH", "_lo" } };
    for (int i = 0; i < 2; i++) {
        const uint8_t *psh;
        size_t n;
        Masks m = { piece, stem, LEVEL[i].suffix, err };
        if (!member_of(vsm, size, code, LEVEL[i].ext, &psh, &n, err) || !od1_bank_lamps(psh, n, write_mask, &m, err)) return 0;
    }
    return 1;
}

static void put_le(uint8_t *p, uint32_t v, int bytes)
{
    for (int i = 0; i < bytes; i++) p[i] = (uint8_t)(v >> (8 * i));
}

/* a sample of the disc's as the piece's `rel`: a 16-bit mono WAV at its own rate. A `loop` (the engine) is closed so it repeats without a click. */
static int put_wav(const char *piece, const char *rel, const PsxVag *v, int loop, ExchangeError *err)
{
    enum { HEAD = 44 };
    const size_t most = v->size / 16 * 28;
    int16_t *pcm = malloc(most * sizeof *pcm + 1);
    uint8_t *wav = malloc(HEAD + most * 2 + 1);
    int ok = 0;
    if (pcm == NULL || wav == NULL) exchange_fail(err, "out of memory");
    else {
        size_t n = psx_vag_decode(v->data, v->size, pcm, most), from = 0;
        while (loop && from < n && pcm[from] == 0) from++;   /* the silence the samples start with would be heard at every turn of the loop */
        n -= from;
        if (loop) n = psx_vag_loop(pcm + from, n);
        memcpy(wav, "RIFF", 4), put_le(wav + 4, (uint32_t)(HEAD - 8 + n * 2), 4), memcpy(wav + 8, "WAVEfmt ", 8);
        put_le(wav + 16, 16, 4), put_le(wav + 20, 1, 2), put_le(wav + 22, 1, 2), put_le(wav + 24, (uint32_t)v->rate, 4);
        put_le(wav + 28, (uint32_t)v->rate * 2, 4), put_le(wav + 32, 2, 2), put_le(wav + 34, 16, 2), memcpy(wav + 36, "data", 4);
        put_le(wav + 40, (uint32_t)(n * 2), 4);
        for (size_t i = 0; i < n; i++) put_le(wav + HEAD + 2 * i, (uint16_t)pcm[from + i], 2);
        ok = put_file(piece, rel, wav, HEAD + n * 2, err);
    }
    free(pcm);
    free(wav);
    return ok;
}

/* the car's own engine and gear change, from its Z<CODE>.VB: low, middle and high revs, then the gear change ("..._shf"). The game pitches one mid-revs loop,
 * so the engine is the middle one. A car without its bank keeps the donor's sounds. */
static int put_sounds(const uint8_t *vb, size_t size, const char *piece, ExchangeError *err)
{
    PsxVag v[8];
    const int n = psx_vag_list(vb, size, v, 8);
    if (n >= 3 && !put_wav(piece, "engine.wav", &v[1], 1, err)) return 0;
    for (int i = 0; i < n; i++) {
        const size_t len = strlen(v[i].name);
        if (len > 3 && strcasecmp(v[i].name + len - 3, "shf") == 0) return put_wav(piece, "shift.wav", &v[i], 0, err);
    }
    return 1;
}

static int import(int argc, char **argv, ExchangeError *err)
{
    const char *path = NULL, *code = NULL, *piece = NULL, *donor = "viper", *id = NULL, *name = NULL, *data = "original", *port = "data";
    int force = 0;
    for (int i = 2; i < argc; ++i) {
        const int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--donor") == 0 && has_value) donor = argv[++i];
        else if (strcmp(argv[i], "--id") == 0 && has_value) id = argv[++i];
        else if (strcmp(argv[i], "--name") == 0 && has_value) name = argv[++i];
        else if (strcmp(argv[i], "--data") == 0 && has_value) data = argv[++i];
        else if (strcmp(argv[i], "--port-data") == 0 && has_value) port = argv[++i];
        else if (strcmp(argv[i], "--force") == 0) force = 1;
        else if (argv[i][0] != '-' && path == NULL) path = argv[i];
        else if (argv[i][0] != '-' && code == NULL) code = argv[i];
        else if (argv[i][0] != '-' && piece == NULL) piece = argv[i];
        else return exchange_fail(err, "unexpected argument '%s'; %s", argv[i], USAGE), 0;
    }
    if (piece == NULL) return exchange_fail(err, USAGE), 0;

    char upper[CODE] = "", stem[CODE + 1], own_id[CODE + 8];
    const size_t n = strlen(code);
    if (n == 0 || n >= CODE) return exchange_fail(err, "'%s' is not a car's code", code), 0;
    for (size_t i = 0; i < n; i++) upper[i] = (char)toupper((unsigned char)code[i]);
    snprintf(stem, sizeof stem, "N%s", upper);
    snprintf(own_id, sizeof own_id, "od1-%s", upper);
    for (char *c = own_id + 4; *c != '\0'; c++) *c = (char)tolower((unsigned char)*c);

    static char codes[CARS][NAME];
    Disc disc = { 0 };
    if (car_codes(&disc, path, codes, err) < 0) return 0;
    size_t size = 0;
    uint8_t *vsm = read_vsm(&disc, upper, &size, err);
    char vb_name[CODE + 8];
    snprintf(vb_name, sizeof vb_name, "Z%s.VB", upper);
    size_t vb_n = 0;
    ExchangeError no_sounds = { { 0 } };
    uint8_t *vb = vsm != NULL ? read_disc_file(&disc, vb_name, &vb_n, &no_sounds) : NULL;
    if (disc.iso != NULL) iso_close(disc.iso);
    if (vsm == NULL) return 0;

    /* everything is read and converted before the piece is made: a car that cannot be read leaves nothing */
    const uint8_t *pdn = NULL, *pbs = NULL;
    size_t pdn_n = 0, pbs_n = 0, cfm_n = 0;
    uint8_t *cfm = NULL;
    int ok = member_of(vsm, size, upper, ".PDN", &pdn, &pdn_n, err) && member_of(vsm, size, upper, ".PBS", &pbs, &pbs_n, err) &&
             (cfm = build_cfm(vsm, size, upper, &cfm_n, err)) != NULL;

    char own_name[CODE + 16];
    snprintf(own_name, sizeof own_name, "Skyline %s", upper);
    char *new_argv[] = { "car", "new", "--template", (char *)donor, "--id", id != NULL ? (char *)id : own_id, "--stem", stem,
                         "--name", name != NULL ? (char *)name : own_name, "--out", (char *)piece, "--data", (char *)data,
                         "--port-data", (char *)port, "--force" };
    const int new_argc = (int)(sizeof new_argv / sizeof new_argv[0]) - (force ? 0 : 1);
    char rel[3][64];
    snprintf(rel[0], sizeof rel[0], "SIMDATA/CARFAMS/%s.CFM", stem);
    snprintf(rel[1], sizeof rel[1], "SIMDATA/CARFAMS/%s.PDN", stem);
    snprintf(rel[2], sizeof rel[2], "SIMDATA/CARSPECS/%s.PBS", stem);
    ok = ok && car_command(new_argc, new_argv, err) && put_file(piece, rel[0], cfm, cfm_n, err) && put_file(piece, rel[1], pdn, pdn_n, err) &&
         put_file(piece, rel[2], pbs, pbs_n, err);
    if (ok) drop_masks(piece, stem);
    ok = ok && put_masks(vsm, size, upper, piece, stem, err) && (vb == NULL || put_sounds(vb, vb_n, piece, err));
    free(vb);
    free(cfm);
    free(vsm);
    return ok;
}

/* the disc's dashboard of `code`, put together */
static Od1Dash *read_dash(const char *path, const char *code, ExchangeError *err)
{
    static char codes[CARS][NAME];
    Disc disc = { 0 };
    if (car_codes(&disc, path, codes, err) < 0) return NULL;
    char name[CODE + 8];
    snprintf(name, sizeof name, "ZD%s.PSH", code);
    size_t size = 0;
    uint8_t *psh = read_disc_file(&disc, name, &size, err);
    if (disc.iso != NULL) iso_close(disc.iso);
    if (psh == NULL) return NULL;
    Od1Dash *dash = malloc(sizeof *dash);
    if (dash == NULL) exchange_fail(err, "out of memory");
    else if (!od1_dash_compose(psh, size, dash, err)) free(dash), dash = NULL;
    free(psh);
    return dash;
}

/* the CD's cockpit bank of the car `stem`, the mph one or the km/h one, malloc'd */
static uint8_t *donor_bank(const char *data, const char *stem, int kmh, size_t *size, ExchangeError *err)
{
    char dir[1200], file[CAR_PIECE_PATH], found[1400];
    snprintf(dir, sizeof dir, "%s/SIMDATA/%s", data, kmh ? "GDASH" : "DASH");
    snprintf(file, sizeof file, "%sDH.FSH", stem);
    if (!fsio_find_ci(dir, file, found, sizeof found)) return exchange_fail(err, "no %s in %s", file, dir), NULL;
    return fsio_read_file(found, size, err);
}

/* `od1 dash`: the piece's own cockpit, the disc's dashboard with what it lacks taken from its dash_from's; all four files or none */
static int dash_command(int argc, char **argv, ExchangeError *err)
{
    const char *path = NULL, *code = NULL, *piece = NULL, *data = "original";
    int force = 0;
    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--data") == 0 && i + 1 < argc) data = argv[++i];
        else if (strcmp(argv[i], "--force") == 0) force = 1;
        else if (argv[i][0] != '-' && path == NULL) path = argv[i];
        else if (argv[i][0] != '-' && code == NULL) code = argv[i];
        else if (argv[i][0] != '-' && piece == NULL) piece = argv[i];
        else return exchange_fail(err, USAGE), 0;
    }
    if (piece == NULL || strlen(code) >= CODE) return exchange_fail(err, USAGE), 0;
    char upper[CODE] = "";
    for (size_t i = 0; code[i] != '\0'; i++) upper[i] = (char)toupper((unsigned char)code[i]);
    const Od1Measures *measures = od1_measures(upper);
    if (measures == NULL) return exchange_fail(err, "there are no measures for the dashboard of '%s' yet", upper), 0;

    ModInfo card;
    if (!car_card_read_info(piece, &card, err)) return 0;
    const int model = car_piece_model_of_word(card.dash_from);
    if (card.stem[0] == '\0' || model < 0)
        return exchange_fail(err, "%s is not a car piece with a stem and a dash_from", piece), 0;
    const char *donor = slot_stems(SLOT_CAR)[model];
    char paths[CAR_PIECE_DASH_FILES][CAR_PIECE_PATH];
    car_piece_dash_paths(card.stem, paths);
    for (int i = 0; !force && i < CAR_PIECE_DASH_FILES; i++) {
        char full[1400];
        snprintf(full, sizeof full, "%s/%s", piece, paths[i]);
        FILE *f = fopen(full, "rb");
        if (f != NULL) return fclose(f), exchange_fail(err, "%s is there already (--force overwrites it)", full), 0;
    }

    Od1Dash *dash = read_dash(path, upper, err);
    if (dash == NULL) return 0;
    Od1Cockpit made[2] = { { 0 } };
    int ok = 1;
    for (int kmh = 0; ok && kmh < 2; kmh++) {
        size_t size = 0;
        uint8_t *bank = donor_bank(data, donor, kmh, &size, err);
        ok = bank != NULL && od1_cockpit(dash, measures, bank, size, kmh, &made[kmh], err);
        free(bank);
    }
    for (int i = 0; ok && i < CAR_PIECE_DASH_FILES; i++) {
        const Od1Cockpit *c = &made[i / 2];
        ok = put_file(piece, paths[i], i % 2 == 0 ? c->fsh : c->fmm, i % 2 == 0 ? c->fsh_size : c->fmm_size, err);
    }
    od1_cockpit_free(&made[0]), od1_cockpit_free(&made[1]);
    free(dash);
    return ok;
}

int od1_command(int argc, char **argv, ExchangeError *err)
{
    if (argc == 3 && strcmp(argv[1], "list") == 0) return list(argv[2], err);
    if (argc >= 2 && strcmp(argv[1], "import") == 0) return import(argc, argv, err);
    if (argc >= 2 && strcmp(argv[1], "dash") == 0) return dash_command(argc, argv, err);
    exchange_fail(err, USAGE);
    return 0;
}

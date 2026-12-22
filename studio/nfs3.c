/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/nfs3.h"

#include "formats/car_piece.h"
#include "formats/car_texture.h"
#include "formats/mod_ini.h"
#include "formats/nfs3.h"
#include "formats/nfs3_fedata.h"
#include "formats/nfs3_model.h"
#include "formats/nfs3_physics.h"
#include "formats/nfs3_sound.h"
#include "formats/png.h"
#include "formats/psx_bigf.h"
#include "iso/iso9660.h"
#include "studio/car_card.h"
#include "studio/car_import.h"
#include "studio/car_new.h"
#include "studio/fsio.h"

#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define CARS_DIR "GAMEDATA/CARMODEL"

enum { CARS = 128, CODE = 64, VIV_MOST = 16 << 20 /* the disc's largest is under 1 MB */, TAG_MASS = 2, TAG_GEARS = 3, TAG_RATIOS = 8, TAG_WHEELBASE = 24 };
enum {
    SLIDES_MOST = 99, SLIDE_BYTES_MOST = 4 << 20 /* the disc's largest is under 1 MB */,
    PHOTO_W = 320 /* the showroom page draws the big one 221 wide */, PHOTO_MIN_H = CAR_PIECE_PHOTO_MIN_H
};

#define USAGE                                                                                                  \
    "usage: tnfs-studio nfs3 list DISC | tnfs-studio nfs3 import DISC COD PIECE [--donor CAR] [--id ID] [--name NAME] " \
    "[--wheel-size PERCENT] [--data DIR] [--port-data DIR] [--force] | " \
    "tnfs-studio nfs3 track DISC TRKnnn PIECE [--donor SLOT] [--id ID] [--name NAME] [--data DIR] [--force]"

typedef struct {
    IsoImage *iso;      /* NULL: a folder */
    char dir[1024];     /* the folder's CARMODEL, as it is spelled */
} Disc;

static int by_code(const void *a, const void *b) { return strcmp(a, b); }

/* The traffic and police cars have numbered folders of their own, under CARMODEL/TRAFFIC: their codes are T000.. and P000.. */
static const struct { char letter; const char *folder, *kind; } OTHERS[] = { { 'T', "TRAFFIC", "traffic" }, { 'P', "TRAFFIC/PURSUIT", "police" } };

/* 1 and its kind of others when `code` is one of them */
static int other_car(const char *code, int *kind)
{
    for (int k = 0; k < 2; k++)
        if (toupper((unsigned char)code[0]) == OTHERS[k].letter && strlen(code) == 4 && strspn(code + 1, "0123456789") == 3) return *kind = k, 1;
    return 0;
}

/* the car's folder under CARMODEL */
static void folder_of(const char *code, char *out, size_t cap)
{
    int k;
    if (other_car(code, &k)) snprintf(out, cap, "%s/0%s", OTHERS[k].folder, code + 1);
    else snprintf(out, cap, "%s", code);
}

/* what a car the disc gives no name is called */
static void unnamed(const char *code, char *out, size_t cap)
{
    int k;
    const int number = strlen(code) == 4 ? atoi(code + 1) : 0;   /* read before `out`, which may be `code`, is written */
    if (other_car(code, &k)) snprintf(out, cap, "NFS III %s %d", OTHERS[k].kind, number);
    else if (out != code) snprintf(out, cap, "%.*s", (int)cap - 1, code);
}

/* the codes of the folder `name` of the others' kind `k`, when it is one of its numbered ones */
static void other_code(int k, const char *name, char codes[CARS][CODE], int *n)
{
    if (*n < CARS && strlen(name) == 4 && name[0] == '0' && strspn(name, "0123456789") == 4)
        snprintf(codes[(*n)++], CODE, "%c%.3s", OTHERS[k].letter, name + 1);
}

static void other_codes(const Disc *disc, int k, char codes[CARS][CODE], int *n)
{
    const int first = *n;
    if (disc->iso == NULL) {
        char found[1200];
        DIR *d = fsio_find_ci(disc->dir, OTHERS[k].folder, found, sizeof found) ? opendir(found) : NULL;
        for (const struct dirent *e = d != NULL ? readdir(d) : NULL; e != NULL; e = readdir(d)) other_code(k, e->d_name, codes, n);
        if (d != NULL) closedir(d);
    } else {
        static IsoEntry entries[CARS];
        char path[256];
        snprintf(path, sizeof path, CARS_DIR "/%s", OTHERS[k].folder);
        const int found = iso_list(disc->iso, path, entries, CARS);
        for (int i = 0; i < found && i < CARS; i++)
            if (entries[i].is_dir) other_code(k, entries[i].name, codes, n);
    }
    qsort(codes + first, (size_t)(*n - first), CODE, by_code);
}

/* the car folders' names into `codes`, sorted, then the traffic and police cars'; how many, or -1 when the disc has no CARMODEL */
static int car_codes(Disc *disc, const char *path, char codes[CARS][CODE], ExchangeError *err)
{
    int n = 0;
    DIR *d = opendir(path);
    if (d != NULL) {
        closedir(d);
        if (!fsio_find_ci(path, CARS_DIR, disc->dir, sizeof disc->dir) || (d = opendir(disc->dir)) == NULL) return -1;
        for (const struct dirent *e = readdir(d); e != NULL && n < CARS; e = readdir(d))
            if (e->d_name[0] != '.' && strlen(e->d_name) < CODE) memcpy(codes[n++], e->d_name, strlen(e->d_name) + 1);
        closedir(d);
    } else {
        char why[200] = "";
        disc->iso = iso_open(path, why, sizeof why);
        if (disc->iso == NULL) { exchange_fail(err, "%s: %s", path, why); return -2; }
        static IsoEntry entries[CARS];
        const int found = iso_list(disc->iso, CARS_DIR, entries, CARS);
        if (found < 0) return -1;
        for (int i = 0; i < found && i < CARS; i++)
            if (entries[i].is_dir) memcpy(codes[n++], entries[i].name, sizeof entries[i].name);
    }
    qsort(codes, (size_t)n, CODE, by_code);
    for (int k = 0; k < 2; k++) other_codes(disc, k, codes, &n);
    return n;
}

/* 1 when the folder holds a car: the others (TRAFFIC, which holds folders of its own) are not listed */
static int has_viv(const Disc *disc, const char *code)
{
    char folder[CODE + 32];
    folder_of(code, folder, sizeof folder);
    char path[1200], found[1200];
    IsoEntry file;
    snprintf(path, sizeof path, "%s%s%s/CAR.VIV", disc->iso != NULL ? CARS_DIR : "", disc->iso != NULL ? "/" : "", folder);
    return disc->iso != NULL ? iso_stat(disc->iso, path, &file) && !file.is_dir : fsio_find_ci(disc->dir, path, found, sizeof found);
}

/* the car's CAR.VIV, malloc'd */
static uint8_t *read_viv(const Disc *disc, const char *code, size_t *size, ExchangeError *err)
{
    char path[1200], folder[CODE + 32];
    folder_of(code, folder, sizeof folder);
    if (disc->iso == NULL) {
        char found[1200];
        snprintf(path, sizeof path, "%s/CAR.VIV", folder);
        if (!fsio_find_ci(disc->dir, path, found, sizeof found)) { exchange_fail(err, "no CAR.VIV"); return NULL; }
        return fsio_read_file(found, size, err);
    }
    IsoEntry file;
    snprintf(path, sizeof path, CARS_DIR "/%s/CAR.VIV", folder);
    if (!iso_stat(disc->iso, path, &file) || file.is_dir) { exchange_fail(err, "no CAR.VIV"); return NULL; }
    uint8_t *data = file.size <= VIV_MOST ? malloc((size_t)file.size + 1) : NULL;
    if (data == NULL || iso_read(disc->iso, &file, 0, data, file.size) != (int64_t)file.size) {
        free(data);
        exchange_fail(err, "CAR.VIV cannot be read");
        return NULL;
    }
    *size = file.size;
    return data;
}

static void list_car(const Disc *disc, const char *code, int *read)
{
    ExchangeError err = { { 0 } };
    size_t size = 0, fce_size = 0, carp_size = 0;
    uint8_t *viv = read_viv(disc, code, &size, &err);
    const uint8_t *fce = NULL, *carp = NULL;
    Nfs3Car car;
    memset(&car, 0, sizeof car);
    if (viv != NULL && !psx_bigf_member(viv, size, "car.fce", &fce, &fce_size)) exchange_fail(&err, "CAR.VIV has no car.fce");
    if (fce != NULL && nfs3_fce_read(fce, fce_size, &car, &err)) {
        printf("%-4s  %d vertices, %d triangles, %d parts", code, car.n_vertices, car.n_triangles, car.n_parts);
        double value = 0;
        if (psx_bigf_member(viv, size, "carp.txt", &carp, &carp_size)) {
            if (nfs3_carp_values(carp, carp_size, TAG_MASS, &value, 1) > 0) printf(", %.0f kg", value);
            /* the count holds reverse and neutral too */
            if (nfs3_carp_values(carp, carp_size, TAG_GEARS, &value, 1) > 0) printf(", %.0f gears", value - 2);
        }
        putchar('\n');
        ++*read;
    } else printf("%-4s  cannot be read: %s\n", code, err.message);
    nfs3_car_free(&car);
    free(viv);
}

static int list(const char *path, ExchangeError *err)
{
    static char codes[CARS][CODE];
    Disc disc = { 0 };
    const int n = car_codes(&disc, path, codes, err);
    int read = 0;
    for (int i = 0; i < n; i++)
        if (has_viv(&disc, codes[i])) list_car(&disc, codes[i], &read);
    if (read == 0 && n != -2) exchange_fail(err, "%s: no car under " CARS_DIR " (give the disc's folder or its .iso)", path);
    if (disc.iso != NULL) iso_close(disc.iso);
    return read > 0;
}

static void entry_read(const Disc *disc, const char *code, Nfs3Entry *out)
{
    ExchangeError err = { { 0 } };
    memset(out, 0, sizeof *out);
    snprintf(out->code, sizeof out->code, "%.*s", (int)sizeof out->code - 1, code);
    unnamed(out->code, out->name, sizeof out->name);
    size_t size = 0, fce_size = 0, eng_size = 0;
    uint8_t *viv = read_viv(disc, code, &size, &err);
    const uint8_t *fce = NULL, *eng = NULL;
    Nfs3Car car;
    memset(&car, 0, sizeof car);
    if (viv != NULL && !psx_bigf_member(viv, size, "car.fce", &fce, &fce_size)) exchange_fail(&err, "CAR.VIV has no car.fce");
    if (fce != NULL && nfs3_fce_read(fce, fce_size, &car, &err) && psx_bigf_member(viv, size, "fedata.eng", &eng, &eng_size))
        nfs3_fedata_read(eng, eng_size, out->name, sizeof out->name, &car);
    snprintf(out->why, sizeof out->why, "%s", err.message);
    nfs3_car_free(&car);
    free(viv);
}

int nfs3_disc_cars(const char *path, Nfs3Entry *out, int cap, ExchangeError *err)
{
    static char codes[CARS][CODE];
    Disc disc = { 0 };
    const int n = car_codes(&disc, path, codes, err);
    int count = 0;
    for (int i = 0; i < n && count < cap; i++)
        if (has_viv(&disc, codes[i])) entry_read(&disc, codes[i], &out[count++]);
    if (count == 0 && n != -2) exchange_fail(err, "%s: no car under " CARS_DIR " (give the disc's folder or its .iso)", path);
    if (disc.iso != NULL) iso_close(disc.iso);
    return count;
}

/* the disc's car `code` as what car import takes, and its carp.txt (malloc'd) for the physics */
/* the CAR.VIV of the disc's car `code` (whatever its case), malloc'd */
static uint8_t *viv_of(const char *path, const char *code, size_t *size, ExchangeError *err)
{
    static char codes[CARS][CODE];
    Disc disc = { 0 };
    const int n = car_codes(&disc, path, codes, err);
    int found = -1;
    for (int i = 0; i < n && found < 0; i++)
        if (strcasecmp(codes[i], code) == 0 && has_viv(&disc, codes[i])) found = i;
    uint8_t *viv = found >= 0 ? read_viv(&disc, codes[found], size, err) : NULL;
    if (found < 0 && n != -2) exchange_fail(err, "%s has no car '%s' (tnfs-studio nfs3 list DISC names them)", path, code);
    if (disc.iso != NULL) iso_close(disc.iso);
    return viv;
}


static int read_model(const char *path, const char *code, Nfs3Model *model, char *name, size_t name_cap, uint8_t **carp_text, size_t *carp_len,
                      ExchangeError *err)
{
    size_t size = 0, fce_size = 0, tga_size = 0, carp_size = 0;
    uint8_t *viv = viv_of(path, code, &size, err);
    if (viv == NULL) return 0;

    const uint8_t *fce = NULL, *tga = NULL, *carp = NULL;
    Nfs3Car car;
    memset(&car, 0, sizeof car);
    int ok = psx_bigf_member(viv, size, "car.fce", &fce, &fce_size) && psx_bigf_member(viv, size, "car00.tga", &tga, &tga_size);
    if (!ok) exchange_fail(err, "%s: CAR.VIV has no car.fce or no car00.tga", code);
    double wheelbase = 0;
    if (ok && !psx_bigf_member(viv, size, "carp.txt", &carp, &carp_size)) ok = 0, exchange_fail(err, "%s: CAR.VIV has no carp.txt", code);
    if (ok) nfs3_carp_values(carp, carp_size, TAG_WHEELBASE, &wheelbase, 1);
    if (ok && (*carp_text = malloc(carp_size + 1)) == NULL) ok = 0, exchange_fail(err, "out of memory");
    if (ok) memcpy(*carp_text, carp, carp_size), *carp_len = carp_size;
    ok = ok && nfs3_fce_read(fce, fce_size, &car, err);
    /* the car's and its colours' names: a car without them keeps its code and the hues */
    const uint8_t *eng = NULL;
    size_t eng_size = 0;
    if (ok && psx_bigf_member(viv, size, "fedata.eng", &eng, &eng_size)) nfs3_fedata_read(eng, eng_size, name, name_cap, &car);
    ok = ok && nfs3_model_make(&car, tga, tga_size, wheelbase, model, err);
    nfs3_car_free(&car);
    free(viv);
    return ok;
}

/* one key of the piece's mod.ini set */
static int card_set(const char *piece, const char *key, const char *value, ExchangeError *err)
{
    char path[PATH_MAX], out[MOD_INI_MAX_SIZE + 1], why[160];
    snprintf(path, sizeof path, "%s/mod.ini", piece);
    size_t size = 0, len = 0;
    uint8_t *text = fsio_read_file(path, &size, err);
    if (text == NULL) return 0;
    const int ok = mod_ini_set((const char *)text, size, key, value, out, sizeof out, &len, NULL, why, sizeof why);
    free(text);
    if (!ok) { exchange_fail(err, "%s: %s", path, why); return 0; }
    return fsio_write_atomic(path, (const uint8_t *)out, len, err);
}

/* carp.txt over the donor's PBS and PDN, the piece's own copies */
static int apply_physics(const char *piece, const char *stem, const uint8_t *carp, size_t carp_len, ExchangeError *err)
{
    char rel[CAR_PIECE_FILES][CAR_PIECE_PATH], pdn_path[PATH_MAX], pbs_path[PATH_MAX];
    car_piece_paths(stem, rel);
    snprintf(pdn_path, sizeof pdn_path, "%s/%s", piece, rel[1]);
    snprintf(pbs_path, sizeof pbs_path, "%s/%s", piece, rel[2]);

    uint8_t pbs[PBS_SIZE], pdn[PDN_SIZE], packed[2 * PBS_SIZE];
    size_t pbs_size = 0, pdn_size = 0, len = 0;
    uint8_t *pbs_file = fsio_read_file(pbs_path, &pbs_size, err);
    uint8_t *pdn_file = pbs_file != NULL ? fsio_read_file(pdn_path, &pdn_size, err) : NULL;
    int ok = pdn_file != NULL;
    if (ok && !(pbs_read(pbs, pbs_file, pbs_size) && pdn_read(pdn, pdn_file, pdn_size))) ok = 0, exchange_fail(err, "%s: the donor's PBS or PDN cannot be read", piece);
    free(pbs_file);
    free(pdn_file);

    double gears[8] = { 0 }, any = 0;   /* a traffic car has none: it keeps the donor's physics */
    if (ok && nfs3_carp_values(carp, carp_len, TAG_RATIOS, gears, 8) == 8) {
        for (int i = 0; i < 8; i++) any += gears[i];
        if (any == 0) {
            fprintf(stderr, "carp.txt: no gearing; the car keeps the donor's physics\n");
            return 1;
        }
    }

    int abs = 0;
    ok = ok && nfs3_physics_apply(carp, carp_len, pbs, pdn, &abs, err);
    if (ok && pbs_pack(pbs, packed, sizeof packed, &len) != QFS_OK) ok = 0, exchange_fail(err, "%s: cannot pack the PBS", piece);
    ok = ok && fsio_write_atomic(pbs_path, packed, len, err);
    if (ok && pdn_pack(pdn, packed, sizeof packed, &len) != QFS_OK) ok = 0, exchange_fail(err, "%s: cannot pack the PDN", piece);
    ok = ok && fsio_write_atomic(pdn_path, packed, len, err);
    return ok && card_set(piece, "abs", abs ? "yes" : "no", err);
}

/* the disc's colours as the card's Color choices: the masks say which texels of the body's one texture they paint, near and far */
static int apply_paints(const char *piece, const char *stem, const Nfs3Model *m, ExchangeError *err)
{
    if (m->paints[0] == '\0') return 1;
    char texture[4], dir[PATH_MAX], near[32], far[32];
    car_texture_entry_name(NFS3_MODEL_MATERIAL, NULL, 0, texture);
    snprintf(dir, sizeof dir, "%s/car_masks/%s", piece, stem);
    snprintf(near, sizeof near, "%.4s_mask.png", texture);
    snprintf(far, sizeof far, "%.4s_lo_mask.png", texture);
    FileSet set;
    fileset_init(&set);
    int ok = fileset_add(&set, near, m->mask, m->mask_len) && fileset_add(&set, far, m->mask, m->mask_len);
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && fsio_write_tree(dir, &set, 1, err);
    fileset_free(&set);
    return ok && card_set(piece, "paints", m->paints, err);
}

/* the disc's file `rel`, malloc'd; NULL when it has none */
static uint8_t *read_disc_file(const char *root, IsoImage *iso, const char *rel, size_t *size)
{
    if (iso == NULL) {
        char found[1200];
        ExchangeError ignored = { { 0 } };
        return fsio_find_ci(root, rel, found, sizeof found) ? fsio_read_file(found, size, &ignored) : NULL;
    }
    IsoEntry file;
    if (!iso_stat(iso, rel, &file) || file.is_dir || file.size > SLIDE_BYTES_MOST) return NULL;
    uint8_t *data = malloc((size_t)file.size + 1);
    if (data != NULL && iso_read(iso, &file, 0, data, file.size) != (int64_t)file.size) free(data), data = NULL;
    *size = file.size;
    return data;
}

uint8_t *nfs3_disc_read(const char *disc, const char *rel, size_t *size, ExchangeError *err)
{
    IsoImage *iso = NULL;
    DIR *d = opendir(disc);
    char why[200] = "";
    if (d != NULL) closedir(d);
    else if ((iso = iso_open(disc, why, sizeof why)) == NULL) return exchange_fail(err, "%s: %s", disc, why), NULL;
    uint8_t *data = read_disc_file(disc, iso, rel, size);
    if (iso != NULL) iso_close(iso);
    if (data == NULL) exchange_fail(err, "%s: no %s on the disc", disc, rel);
    return data;
}

/* `rgb` filling w x h, as a PNG added to `set` under `name` */
static int add_picture(FileSet *set, const char *name, const uint8_t *rgb, int rgb_w, int rgb_h, int w, int h)
{
    uint8_t *cover = malloc((size_t)w * h * 3), *rgba = malloc((size_t)w * h * 4), *png = NULL;
    size_t len = 0;
    int ok = cover != NULL && rgba != NULL;
    if (ok) {
        nfs3_picture_cover(rgb, rgb_w, rgb_h, cover, w, h);
        for (size_t i = 0; i < (size_t)w * h; i++) memcpy(rgba + 4 * i, cover + 3 * i, 3), rgba[4 * i + 3] = 255;
        ok = png_write_rgba(rgba, (uint32_t)w, (uint32_t)h, &png, &len) == PNG_OK && fileset_add(set, name, png, len);
    }
    free(cover), free(rgba), png_free(png);
    return ok;
}

/* the showroom's slide `i` (from 1) of the car, malloc'd; NULL when the disc has none */
static uint8_t *read_slide(const char *path, IsoImage *iso, const char *code, int i, size_t *size)
{
    char rel[128];
    snprintf(rel, sizeof rel, "FEDATA/ART/SHOWCASE/SL%.60s%02d.QFS", code, i);
    for (char *c = rel; *c != '\0'; c++) *c = (char)toupper((unsigned char)*c);
    return read_disc_file(path, iso, rel, size);
}

uint8_t *nfs3_disc_photo(const char *path, const char *code, int *w, int *h)
{
    DIR *d = opendir(path);
    IsoImage *iso = NULL;
    char why[200] = "";
    if (d != NULL) closedir(d);
    else if ((iso = iso_open(path, why, sizeof why)) == NULL) return NULL;
    size_t size = 0;
    uint8_t *slide = read_slide(path, iso, code, 1, &size);
    if (iso != NULL) iso_close(iso);
    uint8_t *rgb = slide != NULL ? nfs3_slide_rgb(slide, size, w, h) : NULL;
    free(slide);
    return rgb;
}

/* the showroom's slides of the car as the piece's photos, the first as its card too; a disc with none leaves the card `car new` made */
static int apply_photos(const char *path, const char *code, const char *piece, ExchangeError *err)
{
    DIR *d = opendir(path);
    IsoImage *iso = NULL;
    char why[200] = "";
    if (d != NULL) closedir(d);
    else if ((iso = iso_open(path, why, sizeof why)) == NULL) return exchange_fail(err, "%s: %s", path, why), 0;

    FileSet set;
    fileset_init(&set);
    char list[MOD_INI_PHOTOS_MAX * (MOD_INI_PHOTO_NAME_MAX + 1)] = "";
    int count = 0, ok = 1;
    size_t listed = 0;
    for (int i = 1; ok && i <= SLIDES_MOST && count < MOD_INI_PHOTOS_MAX; i++) {
        size_t size = 0;
        uint8_t *slide = read_slide(path, iso, code, i, &size);
        if (slide == NULL) break;
        int w = 0, h = 0;
        uint8_t *rgb = nfs3_slide_rgb(slide, size, &w, &h);
        free(slide);
        if (rgb == NULL) continue;
        const int photo_h = (h * PHOTO_W + w / 2) / w;
        char name[32];
        snprintf(name, sizeof name, "photo%d.png", ++count);
        listed += (size_t)snprintf(list + listed, sizeof list - listed, "%s%s", count > 1 ? "," : "", name);
        ok = add_picture(&set, name, rgb, w, h, PHOTO_W, photo_h < PHOTO_MIN_H ? PHOTO_MIN_H : photo_h) &&
             (count > 1 || add_picture(&set, "card.png", rgb, w, h, CAR_CARD_W, CAR_CARD_H));
        free(rgb);
    }
    if (iso != NULL) iso_close(iso);
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && (count == 0 || (fsio_write_tree(piece, &set, 1, err) && card_set(piece, "photos", list, err)));
    fileset_free(&set);
    return ok;
}

static const char *const SOURCE_FILES[] = { "high.obj", "low.obj", "body.mtl", NFS3_MODEL_PICTURE, "wheel.png" };
enum { SOURCE_COUNT = 5 };

/* the converted model in PIECE/nfs3_source, put into the piece by car import and removed */
static int import_model(const char *piece, const char *donor, const char *data, const char *wheel_size, const Nfs3Model *m,
                        ExchangeError *err)
{
    char dir[PATH_MAX], high[PATH_MAX], low[PATH_MAX], scale[32];
    snprintf(dir, sizeof dir, "%s/nfs3_source", piece);
    snprintf(high, sizeof high, "%s/%s", dir, SOURCE_FILES[0]);
    snprintf(low, sizeof low, "%s/%s", dir, SOURCE_FILES[1]);
    snprintf(scale, sizeof scale, "%.4f", m->scale);

    const void *const bytes[SOURCE_COUNT] = { m->high, m->low, NFS3_MODEL_MTL, m->png, m->wheel };
    const size_t sizes[SOURCE_COUNT] = { strlen(m->high), strlen(m->low), strlen(NFS3_MODEL_MTL), m->png_len, m->wheel_len };
    FileSet set;
    fileset_init(&set);
    int ok = 1;
    for (int i = 0; ok && i < SOURCE_COUNT; i++) ok = fileset_add(&set, SOURCE_FILES[i], bytes[i], sizes[i]);
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && fsio_write_tree(dir, &set, 1, err);
    fileset_free(&set);

    char wheel[PATH_MAX];
    snprintf(wheel, sizeof wheel, "%s/%s", dir, SOURCE_FILES[4]);
    char *argv[] = { "car", "import", (char *)piece, "--obj", high, "--low", low, "--wheel", wheel, "--scale", scale, "--donor", (char *)donor,
                     "--data", (char *)data, "--force", "--wheel-size", (char *)wheel_size };
    ok = ok && car_import_run((int)(sizeof argv / sizeof argv[0]), argv, m->ramp, err);

    for (int i = 0; i < SOURCE_COUNT; i++) {
        char path[PATH_MAX];
        snprintf(path, sizeof path, "%s/%s", dir, SOURCE_FILES[i]);
        if (fsio_exists(path)) fsio_remove(path);
    }
    fsio_prune_empty(dir, piece);
    return ok;
}

/* the car's own engine and gear change from car.bnk, over the donor's; a car with no bank, or one that cannot be read, keeps the donor's */
static int apply_sounds(const char *path, const char *piece, const char *code, ExchangeError *err)
{
    static const struct { int patch; const char *file; } SOUNDS[] = { { NFS3_SOUND_ENGINE, CAR_PIECE_ENGINE_WAV },
        { NFS3_SOUND_ENGINE_OFF, CAR_PIECE_ENGINE_OFF_WAV }, { NFS3_SOUND_SHIFT, CAR_PIECE_SHIFT_WAV } };
    size_t size = 0;
    uint8_t *viv = viv_of(path, code, &size, err);
    if (viv == NULL) return 0;
    const uint8_t *bnk = NULL;
    size_t bnk_size = 0;
    FileSet set;
    fileset_init(&set);
    int ok = 1;
    if (psx_bigf_member(viv, size, "car.bnk", &bnk, &bnk_size))
        for (size_t i = 0; ok && i < sizeof SOUNDS / sizeof SOUNDS[0]; i++) {
            uint8_t *wav = NULL;
            size_t wav_len = 0;
            const char *why = nfs3_sound_wav(bnk, bnk_size, SOUNDS[i].patch, &wav, &wav_len);
            if (why != NULL) fprintf(stderr, "car.bnk: %s; the car sounds like its donor\n", why);
            if (wav != NULL) ok = fileset_add(&set, SOUNDS[i].file, wav, wav_len);
            free(wav);
            if (why != NULL || (i == 0 && wav == NULL)) break;   /* the other two go with an engine */
        }
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && (set.count == 0 || fsio_write_tree(piece, &set, 1, err));
    fileset_free(&set);
    free(viv);
    return ok;
}

static int import(int argc, char **argv, ExchangeError *err)
{
    const char *disc = NULL, *code = NULL, *piece = NULL, *donor = "viper", *id = NULL, *name = NULL, *data = "original", *port = "data", *wheel_size = "100";
    int force = 0;
    for (int i = 2; i < argc; ++i) {
        const int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--donor") == 0 && has_value) donor = argv[++i];
        else if (strcmp(argv[i], "--id") == 0 && has_value) id = argv[++i];
        else if (strcmp(argv[i], "--name") == 0 && has_value) name = argv[++i];
        else if (strcmp(argv[i], "--data") == 0 && has_value) data = argv[++i];
        else if (strcmp(argv[i], "--port-data") == 0 && has_value) port = argv[++i];
        else if (strcmp(argv[i], "--wheel-size") == 0 && has_value) wheel_size = argv[++i];
        else if (strcmp(argv[i], "--force") == 0) force = 1;
        else if (argv[i][0] != '-' && disc == NULL) disc = argv[i];
        else if (argv[i][0] != '-' && code == NULL) code = argv[i];
        else if (argv[i][0] != '-' && piece == NULL) piece = argv[i];
        else { exchange_fail(err, "unexpected argument '%s'; %s", argv[i], USAGE); return 0; }
    }
    if (piece == NULL) { exchange_fail(err, USAGE); return 0; }
    char *end;
    const double size = strtod(wheel_size, &end);   /* refused here, before a piece is made */
    if (end == wheel_size || *end != '\0' || !(size >= CAR_IMPORT_WHEEL_SIZE_MIN && size <= CAR_IMPORT_WHEEL_SIZE_MAX)) {
        exchange_fail(err, "--wheel-size '%s' is not a percent between %d and %d", wheel_size, CAR_IMPORT_WHEEL_SIZE_MIN, CAR_IMPORT_WHEEL_SIZE_MAX);
        return 0;
    }

    char stem[CODE + 1] = "N", own_id[CODE + 8] = "nfs3-", own_name[CODE];
    size_t n = strlen(code);
    if (n == 0 || n >= CODE) { exchange_fail(err, "'%s' is not a car's code", code); return 0; }
    for (size_t i = 0; i < n; i++) {
        stem[i + 1] = (char)toupper((unsigned char)code[i]);
        own_id[5 + i] = (char)tolower((unsigned char)code[i]);
        own_name[i] = (char)toupper((unsigned char)code[i]);
    }
    stem[n + 1] = own_id[n + 5] = own_name[n] = '\0';
    unnamed(own_name, own_name, sizeof own_name);

    Nfs3Model model;
    memset(&model, 0, sizeof model);
    uint8_t *carp = NULL;
    size_t carp_len = 0;
    char disc_name[MOD_INI_NAME_MAX + 1] = "";
    if (!read_model(disc, code, &model, disc_name, sizeof disc_name, &carp, &carp_len, err)) return free(carp), 0;
    char *new_argv[] = { "car", "new", "--template", (char *)donor, "--id", id != NULL ? (char *)id : own_id, "--stem", stem,
                         "--name", name != NULL ? (char *)name : disc_name[0] != '\0' ? disc_name : own_name, "--out", (char *)piece, "--data", (char *)data,
                         "--port-data", (char *)port, "--force" };
    const int new_argc = (int)(sizeof new_argv / sizeof new_argv[0]) - (force ? 0 : 1);
    const int ok = car_command(new_argc, new_argv, err) && import_model(piece, donor, data, wheel_size, &model, err) &&
                   apply_paints(piece, stem, &model, err) && apply_photos(disc, code, piece, err) &&
                   apply_sounds(disc, piece, code, err) &&
                   apply_physics(piece, stem, carp, carp_len, err);
    free(carp);
    nfs3_model_free(&model);
    return ok;
}

int nfs3_command(int argc, char **argv, ExchangeError *err)
{
    if (argc == 3 && strcmp(argv[1], "list") == 0) return list(argv[2], err);
    if (argc >= 2 && strcmp(argv[1], "import") == 0) return import(argc, argv, err);
    if (argc >= 2 && strcmp(argv[1], "track") == 0) return nfs3_track_command(argc, argv, err);
    exchange_fail(err, USAGE);
    return 0;
}

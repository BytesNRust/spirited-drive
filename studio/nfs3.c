/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/nfs3.h"

#include "formats/car_real_size.h"
#include "formats/car_piece.h"
#include "formats/car_texture.h"
#include "formats/mod_ini.h"
#include "formats/nfs3.h"
#include "formats/hs_dash.h"
#include "formats/nfs3_dash.h"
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
#include "studio/dash_piece.h"
#include "studio/disc_import.h"
#include "studio/fsio.h"

#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define CARS_DIR "GAMEDATA/CARMODEL"
#define HS_CARS_DIR "DATA/CARS"   /* High Stakes */

enum { CARS = 128, CODE = 64, HS_OTHERS = 32, HS_FIRST = 100 /* High Stakes\' others are T100.., P100..: NFS III\'s start at 000 */, VIV_MOST = 16 << 20 /* the disc's largest is under 1 MB */, TAG_MASS = 2, TAG_GEARS = 3, TAG_RATIOS = 8, TAG_WHEELBASE = 24 };
enum {
    SLIDES_MOST = 99, SLIDE_BYTES_MOST = 4 << 20 /* the disc's largest is under 1 MB */,
    
};

#define USAGE                                                                                                  \
    "usage: tnfs-studio nfs3 list DISC | tnfs-studio nfs3 import DISC COD PIECE [--donor CAR] [--id ID] [--name NAME] " \
    "[--wheel-size PERCENT] [--interior keep|discard] [--glass #RRGGBB|texture] [--glass-png FILE] " \
    "[--data DIR] [--port-data DIR] [--force] | " \
    "tnfs-studio nfs3 dash DISC COD PIECE [--dials SPEED,RPM] [--art DIR] [--force] | " \
    "tnfs-studio nfs3 track DISC TRKnnn|NAME PIECE [--donor SLOT] [--id ID] [--name NAME] [--data DIR] [--force]"

typedef struct {
    IsoImage *iso;      /* NULL: a folder */
    char dir[1024];     /* the folder's cars, as it is spelled */
    const char *root;   /* CARS_DIR or HS_CARS_DIR, the .iso's path to them */
    int high_stakes;
    char others[2][HS_OTHERS][CODE];   /* High Stakes: the folders of its traffic and police cars, in order: their codes' numbers */
    int n_others[2];
} Disc;

static int by_code(const void *a, const void *b) { return strcmp(a, b); }

/* The traffic and police cars have folders of their own, under TRAFFIC: numbered in NFS III (T000.. and P000..), named in High Stakes,
 * where their codes number them in the names' order (T100.. and P100..) */
static const struct { char letter; const char *folder, *kind; } OTHERS[] = { { 'T', "TRAFFIC", "traffic" }, { 'P', "TRAFFIC/PURSUIT", "police" } };

/* 1 and its kind of others when `code` is one of them */
static int other_car(const char *code, int *kind)
{
    for (int k = 0; k < 2; k++)
        if (toupper((unsigned char)code[0]) == OTHERS[k].letter && strlen(code) == 4 && strspn(code + 1, "0123456789") == 3 && code[1] <= '1') return *kind = k, 1;
    return 0;
}

/* the High Stakes folder a numbered code stands for, NULL when it is none */
static const char *hs_other(const Disc *disc, const char *code, int *kind)
{
    if (!disc->high_stakes || !other_car(code, kind)) return NULL;
    const int i = atoi(code + 1) - HS_FIRST;
    return i >= 0 && i < disc->n_others[*kind] ? disc->others[*kind][i] : NULL;
}

/* the car's folder under the disc's cars */
static void folder_of(const Disc *disc, const char *code, char *out, size_t cap)
{
    int k;
    const char *folder = hs_other(disc, code, &k);
    if (folder != NULL) snprintf(out, cap, "%s/%s", OTHERS[k].folder, folder);
    else if (other_car(code, &k) && !disc->high_stakes) snprintf(out, cap, "%s/0%s", OTHERS[k].folder, code + 1);
    else snprintf(out, cap, "%s", code);
}

/* what a car the disc gives no name is called */
static void unnamed(const Disc *disc, const char *code, char *out, size_t cap)
{
    int k;
    const int number = strlen(code) == 4 ? atoi(code + 1) : 0;   /* read before `out`, which may be `code`, is written */
    const char *folder = hs_other(disc, code, &k);
    if (folder != NULL) snprintf(out, cap, "High Stakes %s %s", OTHERS[k].kind, folder);
    else if (other_car(code, &k)) snprintf(out, cap, "NFS III %s %d", OTHERS[k].kind, number);
    else if (out != code) snprintf(out, cap, "%.*s", (int)cap - 1, code);
}

/* the codes of the folder `name` of the others' kind `k`, when it is one of its numbered ones */
static void other_code(int k, const char *name, char codes[CARS][CODE], int *n)
{
    if (*n < CARS && strlen(name) == 4 && name[0] == '0' && strspn(name, "0123456789") == 4)
        snprintf(codes[(*n)++], CODE, "%c%.3s", OTHERS[k].letter, name + 1);
}

/* a High Stakes folder under TRAFFIC that is a car: PURSUIT holds the police's and CHOPPERS the helicopter */
static void hs_folder(Disc *disc, int k, const char *name)
{
    if (disc->n_others[k] < HS_OTHERS && name[0] != '.' && strlen(name) < CODE && strcasecmp(name, "PURSUIT") != 0 && strcasecmp(name, "CHOPPERS") != 0 &&
        strchr(name, '.') == NULL)
        snprintf(disc->others[k][disc->n_others[k]++], CODE, "%s", name);
}

static void hs_codes(Disc *disc, int k, char codes[CARS][CODE], int *n)
{
    disc->n_others[k] = 0;
    if (disc->iso == NULL) {
        char found[1200];
        DIR *d = fsio_find_ci(disc->dir, OTHERS[k].folder, found, sizeof found) ? opendir(found) : NULL;
        for (const struct dirent *e = d != NULL ? readdir(d) : NULL; e != NULL; e = readdir(d)) hs_folder(disc, k, e->d_name);
        if (d != NULL) closedir(d);
    } else {
        static IsoEntry entries[CARS];
        char path[256];
        snprintf(path, sizeof path, HS_CARS_DIR "/%s", OTHERS[k].folder);
        const int found = iso_list(disc->iso, path, entries, CARS);
        for (int i = 0; i < found && i < CARS; i++)
            if (entries[i].is_dir) hs_folder(disc, k, entries[i].name);
    }
    qsort(disc->others[k], (size_t)disc->n_others[k], CODE, by_code);
    for (int i = 0; i < disc->n_others[k] && *n < CARS; i++) snprintf(codes[(*n)++], CODE, "%c%03d", OTHERS[k].letter, HS_FIRST + i);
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
        disc->high_stakes = !fsio_find_ci(path, CARS_DIR, disc->dir, sizeof disc->dir);
        if ((disc->high_stakes && !fsio_find_ci(path, HS_CARS_DIR, disc->dir, sizeof disc->dir)) || (d = opendir(disc->dir)) == NULL) return -1;
        disc->root = disc->high_stakes ? HS_CARS_DIR : CARS_DIR;
        for (const struct dirent *e = readdir(d); e != NULL && n < CARS; e = readdir(d))
            if (e->d_name[0] != '.' && strlen(e->d_name) < CODE) memcpy(codes[n++], e->d_name, strlen(e->d_name) + 1);
        closedir(d);
    } else {
        char why[200] = "";
        disc->iso = iso_open(path, why, sizeof why);
        if (disc->iso == NULL) { exchange_fail(err, "%s: %s", path, why); return -2; }
        static IsoEntry entries[CARS];
        disc->root = CARS_DIR;
        int found = iso_list(disc->iso, disc->root, entries, CARS);
        if (found < 0) disc->high_stakes = 1, found = iso_list(disc->iso, disc->root = HS_CARS_DIR, entries, CARS);
        if (found < 0) return -1;
        for (int i = 0; i < found && i < CARS; i++)
            if (entries[i].is_dir) memcpy(codes[n++], entries[i].name, sizeof entries[i].name);
    }
    qsort(codes, (size_t)n, CODE, by_code);
    for (int k = 0; k < 2; k++)
        if (disc->high_stakes) hs_codes(disc, k, codes, &n);
        else other_codes(disc, k, codes, &n);
    return n;
}

/* 1 when the folder holds a car: the others (TRAFFIC, which holds folders of its own) are not listed */
static int has_viv(const Disc *disc, const char *code)
{
    char folder[CODE + 32];
    folder_of(disc, code, folder, sizeof folder);
    char path[1200], found[1200];
    IsoEntry file;
    snprintf(path, sizeof path, "%s%s%s/CAR.VIV", disc->iso != NULL ? disc->root : "", disc->iso != NULL ? "/" : "", folder);
    return disc->iso != NULL ? iso_stat(disc->iso, path, &file) && !file.is_dir : fsio_find_ci(disc->dir, path, found, sizeof found);
}

/* the car's CAR.VIV, malloc'd */
static uint8_t *read_viv(const Disc *disc, const char *code, size_t *size, ExchangeError *err)
{
    char path[1200], folder[CODE + 32];
    folder_of(disc, code, folder, sizeof folder);
    if (disc->iso == NULL) {
        char found[1200];
        snprintf(path, sizeof path, "%s/CAR.VIV", folder);
        if (!fsio_find_ci(disc->dir, path, found, sizeof found)) { exchange_fail(err, "no CAR.VIV"); return NULL; }
        return fsio_read_file(found, size, err);
    }
    IsoEntry file;
    snprintf(path, sizeof path, "%s/%s/CAR.VIV", disc->root, folder);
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
    if (read == 0 && n != -2) exchange_fail(err, "%s: no car under " CARS_DIR " or " HS_CARS_DIR " (give the disc's folder or its .iso)", path);
    if (disc.iso != NULL) iso_close(disc.iso);
    return read > 0;
}

static void entry_read(const Disc *disc, const char *code, Nfs3Entry *out)
{
    ExchangeError err = { { 0 } };
    memset(out, 0, sizeof *out);
    snprintf(out->code, sizeof out->code, "%.*s", (int)sizeof out->code - 1, code);
    unnamed(disc, out->code, out->name, sizeof out->name);
    out->high_stakes = disc->high_stakes;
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
    if (count == 0 && n != -2) exchange_fail(err, "%s: no car under " CARS_DIR " or " HS_CARS_DIR " (give the disc's folder or its .iso)", path);
    if (disc.iso != NULL) iso_close(disc.iso);
    return count;
}

/* the disc's car `code` as what car import takes, and its carp.txt (malloc'd) for the physics */
/* the CAR.VIV of the disc's car `code` (whatever its case), malloc'd; `title` (may be NULL) gets the name of a car the disc gives none */
static uint8_t *viv_of(const char *path, const char *code, size_t *size, char *title, size_t title_cap, ExchangeError *err)
{
    static char codes[CARS][CODE];
    Disc disc = { 0 };
    const int n = car_codes(&disc, path, codes, err);
    int found = -1;
    for (int i = 0; i < n && found < 0; i++)
        if (strcasecmp(codes[i], code) == 0 && has_viv(&disc, codes[i])) found = i;
    uint8_t *viv = found >= 0 ? read_viv(&disc, codes[found], size, err) : NULL;
    if (found >= 0 && title != NULL) unnamed(&disc, codes[found], title, title_cap);
    if (found < 0 && n != -2) exchange_fail(err, "%s has no car '%s' (tnfs-studio nfs3 list DISC names them)", path, code);
    if (disc.iso != NULL) iso_close(disc.iso);
    return viv;
}


static int read_model(const char *path, const char *code, const Nfs3Interior *interior, Nfs3Model *model, char *name, size_t name_cap,
                      uint8_t **carp_text, size_t *carp_len, ExchangeError *err)
{
    size_t size = 0, fce_size = 0, tga_size = 0, carp_size = 0;
    uint8_t *viv = viv_of(path, code, &size, name, name_cap, err);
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
    if (ok) nfs3_reverse_points(&car, code);
    ok = ok && nfs3_model_make(&car, tga, tga_size, wheelbase, interior, model, err);
    nfs3_car_free(&car);
    free(viv);
    return ok;
}

/* 0 .. 255 from two hex digits, -1 when they are not */
static int hex_byte(const char *s)
{
    int v = 0;
    for (int i = 0; i < 2; i++) {
        const int c = tolower((unsigned char)s[i]);
        if (!isxdigit(c)) return -1;
        v = v * 16 + (isdigit(c) ? c - '0' : c - 'a' + 10);
    }
    return v;
}

/* --interior, --glass and --glass-png (NULL when not given) as what the model takes; `*png` is the picture's bytes, to be freed */
static int interior_of(const char *interior_word, const char *glass, const char *glass_png, Nfs3Interior *out, uint8_t **png, ExchangeError *err)
{
    nfs3_interior_default(out);
    if (interior_word != NULL && strcmp(interior_word, "keep") == 0) out->choice = NFS3_INTERIOR_KEEP;
    else if (interior_word != NULL && strcmp(interior_word, "discard") == 0) out->choice = NFS3_INTERIOR_DISCARD;
    else if (interior_word != NULL)
        return exchange_fail(err, "--interior '%s' is not keep or discard", interior_word), 0;
    if (glass != NULL && strcmp(glass, "texture") == 0) out->texture = 1;
    else if (glass != NULL) {
        int rgb[3] = { -1, -1, -1 };
        for (int k = 0; glass[0] == '#' && strlen(glass) == 7 && k < 3; k++) rgb[k] = hex_byte(glass + 1 + 2 * k);
        if (rgb[0] < 0 || rgb[1] < 0 || rgb[2] < 0) return exchange_fail(err, "--glass '%s' is not #RRGGBB or texture", glass), 0;
        for (int k = 0; k < 3; k++) out->colour[k] = (uint8_t)rgb[k];
        out->texture = 0;
    }
    if (glass_png == NULL) return 1;
    *png = fsio_read_file(glass_png, &out->png_len, err);
    out->png = *png;
    return *png != NULL;
}

/* what became of a High Stakes car's interior, on its card: a later import repeats it from there */
static int card_interior(const char *piece, const Nfs3Model *m, const Nfs3Interior *interior, ExchangeError *err)
{
    if (!m->high_stakes) return 1;
    if (m->open_car && !m->discarded && interior->choice == NFS3_INTERIOR_AUTO)
        fprintf(stderr, "an open car: its interior is kept (--interior discard leaves it out)\n");
    if (!disc_card_set(piece, "interior", m->discarded ? "discard" : "keep", err)) return 0;
    if (!m->discarded) return 1;
    char colour[8];
    snprintf(colour, sizeof colour, "#%02x%02x%02x", interior->colour[0], interior->colour[1], interior->colour[2]);
    return disc_card_set(piece, "glass", interior->png != NULL ? "picture" : interior->texture ? "texture" : colour, err);
}

/* carp.txt over the donor's PBS and PDN, the piece's own copies */
typedef struct { const uint8_t *carp; size_t len; int *abs; } Carp;

static int apply_carp(const void *source, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err)
{
    const Carp *c = source;
    return nfs3_physics_apply(c->carp, c->len, pbs, pdn, c->abs, err);
}

static int apply_physics(const char *piece, const char *stem, const uint8_t *carp, size_t carp_len, ExchangeError *err)
{
    double gears[8] = { 0 }, any = 0;   /* a traffic car has none: it keeps the donor's physics */
    if (nfs3_carp_values(carp, carp_len, TAG_RATIOS, gears, 8) == 8) {
        for (int i = 0; i < 8; i++) any += gears[i];
        if (any == 0) {
            fprintf(stderr, "carp.txt: no gearing; the car keeps the donor's physics\n");
            return 1;
        }
    }
    int abs = 0;
    const Carp source = { carp, carp_len, &abs };
    return disc_physics(piece, stem, apply_carp, &source, err) && disc_card_set(piece, "abs", abs ? "yes" : "no", err);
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

    DiscPhotos photos = { .count = 0 };
    fileset_init(&photos.set);
    int ok = 1;
    for (int i = 1; ok && i <= SLIDES_MOST && photos.count < MOD_INI_PHOTOS_MAX; i++) {
        size_t size = 0;
        uint8_t *slide = read_slide(path, iso, code, i, &size);
        if (slide == NULL) break;
        int w = 0, h = 0;
        uint8_t *rgb = nfs3_slide_rgb(slide, size, &w, &h);
        free(slide);
        if (rgb == NULL) continue;
        ok = disc_photo_add(&photos, rgb, w, h, err) &&
             (photos.count > 1 || disc_picture_add(&photos.set, "card.png", rgb, w, h, CAR_CARD_W, CAR_CARD_H) || (exchange_fail(err, "out of memory"), 0));
        free(rgb);
    }
    if (iso != NULL) iso_close(iso);
    return disc_photos_write(&photos, piece, ok, err);
}

/* the car's own engine and gear change over the donor's: from car.bnk, or a High Stakes car's from ocareng.bnk (the one loop the game
 * plays for an opponent) and careng.bnk; a car with no bank, or one that cannot be read, keeps the donor's */
static int apply_sounds(const char *path, const char *piece, const char *code, ExchangeError *err)
{
    typedef struct { const char *bank; int patch; const char *file; } From;
    static const From NFS3[] = { { "car.bnk", NFS3_SOUND_ENGINE, CAR_PIECE_ENGINE_WAV },
        { "car.bnk", NFS3_SOUND_ENGINE_OFF, CAR_PIECE_ENGINE_OFF_WAV }, { "car.bnk", NFS3_SOUND_SHIFT, CAR_PIECE_SHIFT_WAV } };
    static const From HIGH_STAKES[] = { { "ocareng.bnk", NFS3_SOUND_ENGINE, CAR_PIECE_ENGINE_WAV },
        { "careng.bnk", NFS3_SOUND_SHIFT, CAR_PIECE_SHIFT_WAV } };
    size_t size = 0;
    uint8_t *viv = viv_of(path, code, &size, NULL, 0, err);
    if (viv == NULL) return 0;
    const uint8_t *bnk = NULL;
    size_t bnk_size = 0;
    const int nfs3 = psx_bigf_member(viv, size, "car.bnk", &bnk, &bnk_size);
    const From *from = nfs3 ? NFS3 : HIGH_STAKES;
    const size_t count = nfs3 ? sizeof NFS3 / sizeof NFS3[0] : sizeof HIGH_STAKES / sizeof HIGH_STAKES[0];
    FileSet set;
    fileset_init(&set);
    int ok = 1;
    for (size_t i = 0; ok && i < count && psx_bigf_member(viv, size, from[i].bank, &bnk, &bnk_size); i++) {
        uint8_t *wav = NULL;
        size_t wav_len = 0;
        const char *why = nfs3_sound_wav(bnk, bnk_size, from[i].patch, &wav, &wav_len);
        if (why != NULL) fprintf(stderr, "%s: %s; the car sounds like its donor\n", from[i].bank, why);
        if (wav != NULL) ok = fileset_add(&set, from[i].file, wav, wav_len);
        free(wav);
        if (why != NULL || (i == 0 && wav == NULL)) break;   /* the others go with an engine */
    }
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && (set.count == 0 || fsio_write_tree(piece, &set, 1, err));
    fileset_free(&set);
    free(viv);
    return ok;
}

/* a police car's card says so (police=yes): the game's police leave its player alone. They are the numbered police cars and the race models
 * that come with police equipment */
static int mark_police(const char *piece, const char *code, ExchangeError *err)
{
    static const char *const EQUIPPED[] = { "LCOP", "PELN", "VCOP", "PBMW", "PCAM", "PCOR", "PDIA", "PP91" };   /* and High Stakes' Pursuit cars (PFIR is Pontiac's Firebird, a racer) */
    int k = 0, police = other_car(code, &k) && strcmp(OTHERS[k].kind, "police") == 0;
    for (size_t i = 0; !police && i < sizeof EQUIPPED / sizeof EQUIPPED[0]; i++) police = strcasecmp(code, EQUIPPED[i]) == 0;
    return !police || disc_card_set(piece, "police", "yes", err);
}

static int import(int argc, char **argv, ExchangeError *err)
{
    const char *disc = NULL, *code = NULL, *piece = NULL, *donor = "viper", *id = NULL, *name = NULL, *data = "original", *port = "data", *wheel_size = "100";
    const char *interior_word = NULL, *glass = NULL, *glass_png = NULL;
    int force = 0;
    for (int i = 2; i < argc; ++i) {
        const int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--donor") == 0 && has_value) donor = argv[++i];
        else if (strcmp(argv[i], "--id") == 0 && has_value) id = argv[++i];
        else if (strcmp(argv[i], "--name") == 0 && has_value) name = argv[++i];
        else if (strcmp(argv[i], "--data") == 0 && has_value) data = argv[++i];
        else if (strcmp(argv[i], "--port-data") == 0 && has_value) port = argv[++i];
        else if (strcmp(argv[i], "--wheel-size") == 0 && has_value) wheel_size = argv[++i];
        else if (strcmp(argv[i], "--interior") == 0 && has_value) interior_word = argv[++i];
        else if (strcmp(argv[i], "--glass") == 0 && has_value) glass = argv[++i];
        else if (strcmp(argv[i], "--glass-png") == 0 && has_value) glass_png = argv[++i];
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

    Nfs3Model model;
    memset(&model, 0, sizeof model);
    uint8_t *carp = NULL;
    size_t carp_len = 0;
    char disc_name[MOD_INI_NAME_MAX + 1] = "";
    Nfs3Interior interior;
    uint8_t *picture = NULL;
    if (!interior_of(interior_word, glass, glass_png, &interior, &picture, err) ||
        !read_model(disc, code, &interior, &model, disc_name, sizeof disc_name, &carp, &carp_len, err))
        return free(carp), free(picture), 0;
    char listed[CODE + 8];   /* High Stakes' cars are listed apart */
    snprintf(listed, sizeof listed, "%s%s", model.high_stakes ? "hs-" : "nfs3-", own_id + 5);
    car_real_size(listed, model.stretch);
    char *new_argv[] = { "car", "new", "--template", (char *)donor, "--id", id != NULL ? (char *)id : own_id, "--stem", stem,
                         "--name", name != NULL ? (char *)name : disc_name[0] != '\0' ? disc_name : own_name, "--out", (char *)piece, "--data", (char *)data,
                         "--port-data", (char *)port, "--force" };
    const int new_argc = (int)(sizeof new_argv / sizeof new_argv[0]) - (force ? 0 : 1);
    size_t kept_n = 0;
    uint8_t *kept = disc_card_keep(piece, &kept_n);
    int ok = car_command(new_argc, new_argv, err) && disc_import_model(piece, stem, donor, data, wheel_size, &model, err) &&
                   disc_apply_paints(piece, stem, &model, err) && apply_photos(disc, code, piece, err) &&
                   apply_sounds(disc, piece, code, err) &&
                   card_interior(piece, &model, &interior, err) && apply_physics(piece, stem, carp, carp_len, err) &&
                   mark_police(piece, code, err);
    ok = disc_card_restore(piece, kept, kept_n, err) && ok;
    free(carp);
    free(picture);
    nfs3_model_free(&model);
    return ok;
}

static int make_cockpit(void *ctx, const uint8_t *donor, size_t size, int kmh, CockpitFiles *out, ExchangeError *err)
{
    (void)donor, (void)size;   /* a disc's dashboard stands alone: nothing of the CD's goes into it */
    return nfs3_cockpit(ctx, kmh, out, err);
}

/* High Stakes' painted dials, read off each car's dashboard art against its needles: the disc only says how far a needle turns. Speed in the unit painted,
 * rpm; { rest, end, max } as in HsScale. Good to a few km/h and a couple of hundred rpm. */
static const struct { const char *code; HsDials dials; } HS_DIALS[] = {
    { "B911", { .speed = { .end = 400, .max = 350 }, .rpm = { .end = 8000 }, .kmh = 1 } },
    { "BCAM", { .speed = { .end = 210, .max = 240 }, .rpm = { .end = 6000, .max = 7000 }, .kmh = 1 } },
    { "BMW5", { .speed = { .end = 180 }, .rpm = { .end = 8000 } } },
    { "BZ3R", { .speed = { .end = 175, .max = 180 }, .rpm = { .end = 6300, .max = 8000 } } },
    { "CCAM", { .speed = { .end = 170, .max = 240 }, .rpm = { .end = 6000, .max = 7000 }, .kmh = 1 } },
    { "CCOR", { .speed = { .end = 145, .max = 150 }, .rpm = { .end = 6000, .max = 7000 } } },
    { "ELNI", { .speed = { .end = 220, .hub = { 263, 325, 36, 180, 180 } }, .rpm = { .end = 8000, .hub = { 394, 325, 24, 180, 180 } } } },
    { "FF50", { .speed = { .rest = -25, .end = 205, .max = 360 }, .rpm = { .rest = -500, .end = 8300, .max = 10000 }, .kmh = 1 } },
    { "FM50", { .speed = { .end = 200, .max = 220 }, .rpm = { .end = 7300, .max = 10000 } } },
    { "JXKR", { .speed = { .end = 220, .max = 280 }, .rpm = { .end = 6200, .max = 8000 }, .kmh = 1 } },
    { "LDIA", { .speed = { .end = 335, .max = 360 }, .rpm = { .end = 6900, .max = 9000 }, .kmh = 1 } },
    { "MCF1", { .rpm = { .end = 11000 }, .kmh = 1,
                .figures = { .x = 298, .y = 298, .step = 18, .w = 16, .h = 26, .lit = { 30, 40, 34 }, .dark = { 130, 144, 137 } } } },
    { "MCLK", { .rpm = { .end = 8000 }, .kmh = 1,
                .figures = { .x = 306, .y = 302, .step = 7, .w = 6, .h = 10, .lit = { 20, 20, 12 }, .dark = { 168, 171, 19 } } } },
    { "MSLK", { .speed = { .rest = -10, .end = 235, .max = 260 }, .rpm = { .rest = 300, .end = 5300, .max = 7500 } } },
    { "PBMW", { .speed = { .end = 135, .max = 180 }, .rpm = { .end = 6000, .max = 8000 } } },
    { "PCAM", { .speed = { .end = 170, .max = 240 }, .rpm = { .end = 6000, .max = 7000 }, .kmh = 1 } },
    { "PCOR", { .speed = { .end = 145, .max = 170 }, .rpm = { .end = 6000, .max = 7000 } } },
    { "PDIA", { .speed = { .end = 290, .max = 360 }, .rpm = { .end = 7000, .max = 9000 }, .kmh = 1 } },
    { "PELN", { .speed = { .end = 220, .hub = { 263, 325, 36, 180, 180 } }, .rpm = { .end = 8000, .hub = { 394, 325, 24, 180, 180 } } } },
    { "PFIR", { .speed = { .rest = 10, .end = 170, .max = 200 }, .rpm = { .rest = 400, .end = 6200, .max = 7000 }, .kmh = 1 } },
    { "PP91", { .speed = { .end = 300, .max = 350 }, .rpm = { .end = 5800, .max = 8000 }, .kmh = 1 } },
};

/* NFS III's digital dashboards: the board has no needles to say where anything is, read off each car's art. The rev counter is our needle over the
 * painted arc, whose numbers close up towards the low end. */
static const double MERC_TURN[10] = { 0, 6.6, 14, 24, 35, 49, 63.5, 88, 115, 140 };   /* degrees from the painted 0, each 1000 rpm */
static const struct { const char *code; DashFigures figures; CockpitDial tach; CockpitMarks marks; } DIGITAL_BOARDS[] = {
    { "MERC", { .x = 311, .y = 366, .step = 8, .w = 7, .h = 10, .lit = { 20, 20, 12 }, .dark = { 177, 167, 0 } },
      { .x = 323, .y = 397, .radius = 34, .zero = 185, .per_100 = 140.0 / 9, .sweep = 140 }, { MERC_TURN, 10, 1.0 } },
};

/* "180,8000" (mph and rpm) or "260kmh,8000" */
static int dials_of(const char *text, HsDials *out)
{
    char *end = NULL;
    const long speed = strtol(text, &end, 10);
    out->kmh = strncmp(end, "kmh", 3) == 0;
    if (out->kmh) end += 3;
    if (speed <= 0 || speed > 1000 || *end != ',') return 0;
    const long rpm = strtol(end + 1, &end, 10);
    if (rpm < 1000 || rpm > 30000 || *end != '\0') return 0;
    out->speed.end = (int)speed, out->rpm.end = (int)rpm;
    return 1;
}

static int read_cabin(const uint8_t *viv, size_t size, const char *code, const uint8_t *fce, size_t fce_size, HsDials dials, Nfs3Dash *out, ExchangeError *err)
{
    const uint8_t *tga = NULL;
    size_t tga_size = 0;
    if (!psx_bigf_member(viv, size, "dash00.tga", &tga, &tga_size)) return exchange_fail(err, "'%s' has no dash00.tga beside its cabin", code), 0;
    for (size_t i = 0; i < sizeof HS_DIALS / sizeof HS_DIALS[0]; i++)
        if (strcasecmp(code, HS_DIALS[i].code) == 0) {
            if (dials.speed.end == 0) dials = HS_DIALS[i].dials;
            dials.figures = HS_DIALS[i].dials.figures;
        }
    if (dials.rpm.end == 0)
        return exchange_fail(err, "'%s': what its painted dials end at is not known; say it with --dials SPEED,RPM (180,8000 or 260kmh,8000)", code), 0;
    /* the body seen from inside (a mirror's shell) takes the car's first colour */
    const uint8_t *body = NULL;
    size_t body_size = 0;
    ExchangeError none = { { 0 } };
    Nfs3Car car;
    Nfs3Colour paint;
    int painted = 0;
    if (psx_bigf_member(viv, size, "car.fce", &body, &body_size) && nfs3_fce_read(body, body_size, &car, &none)) {
        painted = car.n_colours > 0;
        if (painted) paint = car.primary[0];
        nfs3_car_free(&car);
    }
    return hs_dash_read(fce, fce_size, tga, tga_size, dials, painted ? &paint : NULL, out, err);
}

/* NFS III's police dashboards have their radio and radar painted: the game's lights go on PELN's painted radar. NULL for every other dashboard,
 * LCOP's and VCOP's too (theirs is under the right panel): they keep the visor piece_dash_write gives */
static const char *radar_place(const char *code) { return strcasecmp(code, "PELN") == 0 ? "92,371" : NULL; }

/* the car's dashboard out of its car.viv: NFS III's dash.qfs, or High Stakes' cabin in 3D; `radar` is the card's radar_detector when it has a place of its own, else NULL */
static int read_dash(const char *path, const char *code, HsDials dials, Nfs3Dash *out, const char **radar, ExchangeError *err)
{
    size_t size = 0, n = 0;
    uint8_t *viv = viv_of(path, code, &size, NULL, 0, err);
    if (viv == NULL) return 0;
    const uint8_t *member = NULL;
    int ok = 0;
    if (psx_bigf_member(viv, size, "dash.qfs", &member, &n)) {
        size_t i = 0;
        while (i < sizeof DIGITAL_BOARDS / sizeof DIGITAL_BOARDS[0] && strcasecmp(code, DIGITAL_BOARDS[i].code) != 0) i++;
        if (i < sizeof DIGITAL_BOARDS / sizeof DIGITAL_BOARDS[0]) {
            ok = nfs3_dash_read_digital(member, n, &DIGITAL_BOARDS[i].figures, &DIGITAL_BOARDS[i].tach, out, err);
            out->tach_marks = &DIGITAL_BOARDS[i].marks;
        } else
            ok = nfs3_dash_read(member, n, out, err);
        *radar = radar_place(code);
    }
    else if (psx_bigf_member(viv, size, "dash.fce", &member, &n))
        ok = read_cabin(viv, size, code, member, n, dials, out, err);
    else
        exchange_fail(err, "'%s' has no dash.qfs and no dash.fce: it has no dashboard of its own", code);
    free(viv);
    return ok;
}

/* beside a High Stakes picture: its cabin has no roof of its own where the mirror was (the game draws the mirror elsewhere in a wide
 * view), so applying it keeps the picture there. A .txt already there keeps its lines. */
static int art_keeps_behind_mirror(const char *art, const char *stem, ExchangeError *err)
{
    static const char line[] = "behind_mirror=keep\n";
    char path[1400];
    snprintf(path, sizeof path, "%s/%s.txt", art, stem);
    size_t len = 0;
    uint8_t *old = fsio_exists(path) ? fsio_read_file(path, &len, err) : NULL;
    if (old == NULL && fsio_exists(path)) return 0;
    char *text = malloc(len + sizeof line + 1);
    int ok = text != NULL;
    if (!ok) exchange_fail(err, "out of memory");
    else {
        if (len > 0) memcpy(text, old, len);
        text[len] = '\0';
        if (strstr(text, "behind_mirror=") == NULL) {
            const size_t gap = len > 0 && text[len - 1] != '\n';
            if (gap) text[len] = '\n';
            memcpy(text + len + gap, line, sizeof line - 1);
            ok = fsio_write_file(path, (const uint8_t *)text, len + gap + sizeof line - 1, 1, err);
        }
    }
    free(old), free(text);
    return ok;
}

/* `nfs3 dash`: the piece's own cockpit, the car's dashboard alone (cockpit_make.h's own places); --data is taken, as import passes it, and not read */
static int dash_command(int argc, char **argv, ExchangeError *err)
{
    const char *path = NULL, *code = NULL, *piece = NULL, *art = NULL;
    int force = 0;
    HsDials dials = { 0 };
    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--data") == 0 && i + 1 < argc) ++i;
        else if (strcmp(argv[i], "--dials") == 0 && i + 1 < argc) {
            if (!dials_of(argv[++i], &dials)) return exchange_fail(err, "--dials takes SPEED,RPM, as 180,8000 or 260kmh,8000, not '%s'", argv[i]), 0;
        }
        else if (strcmp(argv[i], "--art") == 0 && i + 1 < argc) art = argv[++i];
        else if (strcmp(argv[i], "--force") == 0) force = 1;
        else if (argv[i][0] != '-' && path == NULL) path = argv[i];
        else if (argv[i][0] != '-' && code == NULL) code = argv[i];
        else if (argv[i][0] != '-' && piece == NULL) piece = argv[i];
        else return exchange_fail(err, "unexpected argument '%s'; %s", argv[i], USAGE), 0;
    }
    if (piece == NULL) return exchange_fail(err, USAGE), 0;

    Nfs3Dash dash = { 0 };
    const char *radar = NULL;
    if (!read_dash(path, code, dials, &dash, &radar, err)) return 0;
    char stem[64] = "";
    int ok = piece_dash_write(piece, NULL, force, make_cockpit, &dash, stem, sizeof stem, err);
    ok = ok && (radar == NULL || disc_card_set(piece, "radar_detector", radar, err));
    if (ok && dash.figures.w > 0) {
        char at[32];
        snprintf(at, sizeof at, "%d,%d,%d", dash.figures.x, dash.figures.y, dash.figures.step);
        ok = disc_card_set(piece, "speed_digits", at, err);
    }
    if (ok && art != NULL) ok = dash_art_write(art, stem, nfs3_dash_template(&dash), NFS3_ART_W, NFS3_ART_H, err);
    if (ok && art != NULL && dash.mirror_frame) ok = art_keeps_behind_mirror(art, stem, err);
    nfs3_dash_free(&dash);
    return ok;
}

int nfs3_command(int argc, char **argv, ExchangeError *err)
{
    if (argc == 3 && strcmp(argv[1], "list") == 0) return list(argv[2], err);
    if (argc >= 2 && strcmp(argv[1], "import") == 0) return import(argc, argv, err);
    if (argc >= 2 && strcmp(argv[1], "dash") == 0) return dash_command(argc, argv, err);
    if (argc >= 2 && strcmp(argv[1], "track") == 0) return nfs3_track_command(argc, argv, err);
    exchange_fail(err, USAGE);
    return 0;
}

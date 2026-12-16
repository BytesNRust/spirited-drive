/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/nfs3.h"

#include "formats/nfs3.h"
#include "formats/psx_bigf.h"
#include "iso/iso9660.h"
#include "studio/fsio.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CARS_DIR "GAMEDATA/CARMODEL"

enum { CARS = 128, CODE = 64, VIV_MOST = 16 << 20 /* the disc's largest is under 1 MB */, TAG_MASS = 2, TAG_GEARS = 3 };

typedef struct {
    IsoImage *iso;      /* NULL: a folder */
    char dir[1024];     /* the folder's CARMODEL, as it is spelled */
} Disc;

static int by_code(const void *a, const void *b) { return strcmp(a, b); }

/* the car folders' names into `codes`, sorted; how many, or -1 when the disc has no CARMODEL */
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
    return n;
}

/* 1 when the folder holds a car: the others (TRAFFIC, which holds folders of its own) are not listed */
static int has_viv(const Disc *disc, const char *code)
{
    char path[1200], found[1200];
    IsoEntry file;
    snprintf(path, sizeof path, "%s%s%s/CAR.VIV", disc->iso != NULL ? CARS_DIR : "", disc->iso != NULL ? "/" : "", code);
    return disc->iso != NULL ? iso_stat(disc->iso, path, &file) && !file.is_dir : fsio_find_ci(disc->dir, path, found, sizeof found);
}

/* the car's CAR.VIV, malloc'd */
static uint8_t *read_viv(const Disc *disc, const char *code, size_t *size, ExchangeError *err)
{
    char path[1200];
    if (disc->iso == NULL) {
        char found[1200];
        snprintf(path, sizeof path, "%s/CAR.VIV", code);
        if (!fsio_find_ci(disc->dir, path, found, sizeof found)) { exchange_fail(err, "no CAR.VIV"); return NULL; }
        return fsio_read_file(found, size, err);
    }
    IsoEntry file;
    snprintf(path, sizeof path, CARS_DIR "/%s/CAR.VIV", code);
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

int nfs3_command(int argc, char **argv, ExchangeError *err)
{
    if (argc != 3 || strcmp(argv[1], "list") != 0) { exchange_fail(err, "usage: tnfs-studio nfs3 list DISC"); return 0; }
    static char codes[CARS][CODE];
    Disc disc = { 0 };
    const int n = car_codes(&disc, argv[2], codes, err);
    int read = 0;
    for (int i = 0; i < n; i++)
        if (has_viv(&disc, codes[i])) list_car(&disc, codes[i], &read);
    if (read == 0 && n != -2) exchange_fail(err, "%s: no car under " CARS_DIR " (give the disc's folder or its .iso)", argv[2]);
    if (disc.iso != NULL) iso_close(disc.iso);
    return read > 0;
}

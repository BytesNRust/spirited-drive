/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/gt2.h"

#include "formats/gt2_car_model.h"
#include "formats/gt2_cars.h"
#include "formats/gt2_physics.h"
#include "formats/gt2_sound.h"
#include "formats/gt2_vol.h"
#include "formats/mod_ini.h"
#include "iso/iso9660.h"
#include "studio/car_import.h"
#include "studio/car_new.h"
#include "studio/disc_import.h"
#include "studio/fsio.h"

#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define VOL_NAME "GT2.VOL"
#define USAGE                                                                                                 \
    "usage: tnfs-studio gt2 list DISC | tnfs-studio gt2 import DISC CODE PIECE [--donor CAR] [--id ID] "     \
    "[--name NAME] [--wheel-size PERCENT] [--data DIR] [--port-data DIR] [--force]"

typedef struct {
    IsoImage *iso;   /* NULL: a folder, read from `file` */
    IsoEntry entry;
    FILE *file;
    Gt2Vol vol;
    Gt2Cars cars;
} Disc;

static int read_image(void *ctx, uint64_t off, void *buf, size_t n)
{
    Disc *d = ctx;
    return iso_read(d->iso, &d->entry, (int64_t)off, buf, n) == (int64_t)n;
}

static int read_file(void *ctx, uint64_t off, void *buf, size_t n)
{
    Disc *d = ctx;
    return off <= (uint64_t)LONG_MAX && fseek(d->file, (long)off, SEEK_SET) == 0 && fread(buf, 1, n, d->file) == n;
}

static void disc_close(Disc *d)
{
    gt2_cars_free(&d->cars);
    gt2_vol_close(&d->vol);
    if (d->iso != NULL) iso_close(d->iso);
    if (d->file != NULL) fclose(d->file);
}

static uint8_t *get(const Disc *d, const char *path, size_t *len, ExchangeError *err)
{
    const Gt2VolEntry *e = gt2_vol_find(&d->vol, path);
    if (e == NULL) { exchange_fail(err, "the disc has no %s", path); return NULL; }
    return gt2_vol_get(&d->vol, e, len, err);
}

/* the disc's volume and its car tables: the English ones, else the American */
static int disc_open(const char *path, Disc *d, ExchangeError *err)
{
    uint64_t size = 0;
    DIR *dir = opendir(path);
    if (dir != NULL) {
        closedir(dir);
        char found[1200];
        if (fsio_find_ci(path, VOL_NAME, found, sizeof found)) d->file = fopen(found, "rb");
        if (d->file == NULL) return exchange_fail(err, "%s: no " VOL_NAME " (give the disc's folder, its .iso or its .bin)", path), 0;
        const long end = fseek(d->file, 0, SEEK_END) == 0 ? ftell(d->file) : -1;
        size = end > 0 ? (uint64_t)end : 0;
    } else {
        char why[200] = "";
        if ((d->iso = iso_open(path, why, sizeof why)) == NULL) return exchange_fail(err, "%s: %s", path, why), 0;
        if (!iso_stat(d->iso, VOL_NAME, &d->entry) || d->entry.is_dir) return exchange_fail(err, "%s: no " VOL_NAME " on the disc", path), 0;
        size = d->entry.size;
    }
    if (!gt2_vol_open(d->iso != NULL ? read_image : read_file, d, size, &d->vol, err)) return 0;

    static const char *const LANGUAGE[] = { "eng", "usa" };
    char tables_path[GT2_VOL_PATH] = "", strings_path[GT2_VOL_PATH] = "";
    for (int i = 0; i < 2; i++) {
        snprintf(tables_path, sizeof tables_path, "carparam/%s_gtmode_data.dat.gz", LANGUAGE[i]);
        snprintf(strings_path, sizeof strings_path, "carparam/%s_unistrdb.dat.gz", LANGUAGE[i]);
        if (gt2_vol_find(&d->vol, tables_path) != NULL) break;
    }
    size_t tables_len = 0, strings_len = 0;
    uint8_t *tables = get(d, tables_path, &tables_len, err);
    uint8_t *strings = tables != NULL ? get(d, strings_path, &strings_len, err) : NULL;
    const int ok = strings != NULL && gt2_cars_read(tables, tables_len, strings, strings_len, &d->cars, err);
    free(tables), free(strings);
    return ok;
}

static const Gt2VolEntry *car_file(const Disc *d, const char *code, const char *ext)
{
    char path[GT2_VOL_PATH];
    snprintf(path, sizeof path, "carobj/%s.%s.gz", code, ext);
    return gt2_vol_find(&d->vol, path);
}

static int list(const char *path, ExchangeError *err)
{
    Disc d = { 0 };
    int ok = disc_open(path, &d, err), count = 0;
    for (int i = 0; ok && i < d.cars.n_cars; i++) {
        const Gt2Car *c = &d.cars.cars[i];
        if (car_file(&d, c->code, "cdo") == NULL || car_file(&d, c->code, "cdp") == NULL) continue;
        printf("%-5s  %s, %.0f kg, %d gears\n", c->code, c->name, (double)c->mass_kg, c->n_gears);
        count++;
    }
    if (ok && count == 0) ok = 0, exchange_fail(err, "%s: no car with a model", path);
    disc_close(&d);
    return ok;
}

int gt2_disc_cars(const char *path, DiscCar *out, int cap, ExchangeError *err)
{
    Disc d = { 0 };
    int count = 0;
    const int open = disc_open(path, &d, err);
    for (int i = 0; open && i < d.cars.n_cars && count < cap; i++) {
        const Gt2Car *c = &d.cars.cars[i];
        if (car_file(&d, c->code, "cdo") == NULL || car_file(&d, c->code, "cdp") == NULL) continue;
        DiscCar *to = &out[count++];
        memset(to, 0, sizeof *to);
        snprintf(to->code, sizeof to->code, "%.*s", (int)sizeof to->code - 1, c->code);
        snprintf(to->name, sizeof to->name, "%.*s", (int)sizeof to->name - 1, c->name);
    }
    if (open && count == 0) exchange_fail(err, "%s: no car with a model", path);
    disc_close(&d);
    return count;
}

/* the night's picture (.cnp) marks the lamps the day's does not; a car without one keeps the day's */
static void add_night_lamps(const Disc *d, const char *code, Gt2Picture *picture)
{
    static Gt2Picture night;
    ExchangeError ignored = { { 0 } };
    const Gt2VolEntry *e = car_file(d, code, "cnp");
    size_t len = 0;
    uint8_t *cnp = e != NULL ? gt2_vol_get(&d->vol, e, &len, &ignored) : NULL;
    if (cnp != NULL && gt2_picture_read(cnp, len, &night, &ignored))
        for (int p = 0; p < GT2_PALETTES; p++) picture->lights[p] |= night.lights[p];
    free(cnp);
}

/* the disc's car `code` (whatever its case) as what car import takes; `car` gets its record */
static int read_model(const char *path, const char *code, Nfs3Model *model, Gt2Car *car, ExchangeError *err)
{
    Disc d = { 0 };
    if (!disc_open(path, &d, err)) return disc_close(&d), 0;
    const Gt2Car *found = NULL;
    for (int i = 0; i < d.cars.n_cars && found == NULL; i++)
        if (strcasecmp(d.cars.cars[i].code, code) == 0) found = &d.cars.cars[i];
    int ok = found != NULL && car_file(&d, found->code, "cdo") != NULL && car_file(&d, found->code, "cdp") != NULL;
    if (!ok) exchange_fail(err, "%s: the disc has no car with a model of that code (gt2 list prints them)", code);
    uint8_t *cdo = NULL, *cdp = NULL;
    size_t cdo_len = 0, cdp_len = 0;
    Gt2Mesh mesh;
    static Gt2Picture picture;
    memset(&mesh, 0, sizeof mesh);
    if (ok) *car = *found, cdo = gt2_vol_get(&d.vol, car_file(&d, found->code, "cdo"), &cdo_len, err);
    if (cdo != NULL) cdp = gt2_vol_get(&d.vol, car_file(&d, found->code, "cdp"), &cdp_len, err);
    ok = cdp != NULL && gt2_mesh_read(cdo, cdo_len, &mesh, err) && gt2_picture_read(cdp, cdp_len, &picture, err) &&
         (add_night_lamps(&d, found->code, &picture), 1) && gt2_car_model_make(&mesh, &picture, car->tire_radius_m, model, err);
    gt2_mesh_free(&mesh);
    free(cdo), free(cdp);
    disc_close(&d);
    return ok;
}

static int apply_car(const void *source, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err)
{
    return gt2_physics_apply(source, pbs, pdn, err);
}

/* the disc's physics over the donor's; a record that cannot be used leaves the donor's and says why */
static void apply_physics(const char *piece, const char *stem, const Gt2Car *car)
{
    ExchangeError why = { { 0 } };
    if (!disc_physics(piece, stem, apply_car, car, &why)) fprintf(stderr, "%s; the car keeps the donor's physics\n", why.message);
}

/* the car's engine: the mid-revs loop of its sound on or off the throttle, whichever has more of them (the game pitches one loop by the revs). The two of a car
 * with none of its own have two zones: it keeps the donor's sounds, as does one whose file cannot be read. */
static int put_engine(const char *path, int sound_id, const char *piece, ExchangeError *err)
{
    Disc d = { 0 };
    if (!disc_open(path, &d, err)) return disc_close(&d), 0;
    uint8_t *es[2] = { NULL, NULL };
    Gt2Loop loop, best;
    int best_zones = 2;
    for (int i = 0; i < 2; i++) {
        char name[GT2_VOL_PATH];
        snprintf(name, sizeof name, "engine/%05d_%c0.es", sound_id, i ? 'n' : 't');
        const Gt2VolEntry *e = gt2_vol_find(&d.vol, name);
        size_t len = 0;
        ExchangeError ignored = { { 0 } };
        if (e != NULL) es[i] = gt2_vol_get(&d.vol, e, &len, &ignored);
        const int zones = es[i] != NULL ? gt2_sound_loop(es[i], len, &loop) : 0;
        if (zones > best_zones) best = loop, best_zones = zones;
    }
    int ok = 1;
    if (best_zones > 2) {
        const PsxVag v = { "", best.rate, best.data, best.size };
        ok = disc_put_wav(piece, "engine.wav", &v, 1, err);
    }
    free(es[0]), free(es[1]);
    disc_close(&d);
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

    Nfs3Model model;
    memset(&model, 0, sizeof model);
    Gt2Car car;
    memset(&car, 0, sizeof car);
    if (!read_model(disc, code, &model, &car, err)) return 0;
    /* from the disc's own code, five of a-z, 0-9 and '-' */
    char stem[8] = "G", own_id[16], own_name[MOD_INI_NAME_MAX + 1];
    for (int i = 0; car.code[i] != '\0'; i++) stem[i + 1] = car.code[i] == '-' ? 'X' : (char)toupper((unsigned char)car.code[i]);
    snprintf(own_id, sizeof own_id, "gt2-%s", car.code);
    snprintf(own_name, sizeof own_name, "%.*s", (int)sizeof own_name - 1, car.name);
    char *new_argv[] = { "car", "new", "--template", (char *)donor, "--id", id != NULL ? (char *)id : own_id, "--stem", stem,
                         "--name", name != NULL ? (char *)name : own_name, "--out", (char *)piece, "--data", (char *)data,
                         "--port-data", (char *)port, "--force" };
    const int new_argc = (int)(sizeof new_argv / sizeof new_argv[0]) - (force ? 0 : 1);
    const int ok = car_command(new_argc, new_argv, err) && disc_import_model(piece, stem, donor, data, wheel_size, &model, err) &&
                   disc_apply_paints(piece, stem, &model, err) &&
                   put_engine(disc, car.sound_id, piece, err);
    if (ok) apply_physics(piece, stem, &car);
    nfs3_model_free(&model);
    return ok;
}

int gt2_command(int argc, char **argv, ExchangeError *err)
{
    if (argc == 3 && strcmp(argv[1], "list") == 0) return list(argv[2], err);
    if (argc >= 2 && strcmp(argv[1], "import") == 0) return import(argc, argv, err);
    exchange_fail(err, USAGE);
    return 0;
}

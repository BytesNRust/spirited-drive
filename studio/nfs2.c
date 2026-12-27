/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/nfs2.h"

#include "formats/car_real_size.h"
#include "formats/nfs2.h"
#include "formats/nfs2_dash.h"
#include "formats/nfs2_model.h"
#include "formats/nfs2_physics.h"
#include "formats/qfs.h"
#include "iso/iso9660.h"
#include "studio/car_card.h"
#include "studio/car_import.h"
#include "studio/car_new.h"
#include "studio/dash_piece.h"
#include "studio/disc_import.h"
#include "studio/fsio.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define CARDATA "GAMEDATA/SIM/CARDATA/CARDATA.VIV"
#define TEXT_ENG "FEDATA/PC/TEXT/TEXT.ENG"
#define MODELS "GAMEDATA/CARMODEL/PC"

enum { FILE_MOST = 16 << 20 /* the disc's largest here is under 250 KB */ };

#define USAGE                                                                                                  \
    "usage: tnfs-studio nfs2 list DISC\n"                                                                      \
    "       tnfs-studio nfs2 import DISC COD PIECE [--donor CAR] [--id ID] [--name NAME] [--data DIR] [--port-data DIR] [--wheel-size PERCENT] [--force]\n" \
    "       tnfs-studio nfs2 dash DISC COD PIECE [--paint RRGGBB] [--data DIR] [--art DIR] [--force]\n"                     \
    "       tnfs-studio nfs2 track DISC TRnn PIECE"

typedef struct {
    IsoImage *iso;      /* NULL: a folder */
    const char *root;   /* the folder */
} Disc;

/* the disc's file `rel` (any case), malloc'd; NULL when it is not there or cannot be read */
static uint8_t *disc_file(const Disc *disc, const char *rel, size_t *size)
{
    if (disc->iso == NULL) {
        char found[1200];
        ExchangeError err = { { 0 } };
        return fsio_find_ci(disc->root, rel, found, sizeof found) ? fsio_read_file(found, size, &err) : NULL;
    }
    IsoEntry file;
    if (!iso_stat(disc->iso, rel, &file) || file.is_dir || file.size > FILE_MOST) return NULL;
    uint8_t *data = malloc((size_t)file.size + 1);
    if (data == NULL || iso_read(disc->iso, &file, 0, data, file.size) != (int64_t)file.size) {
        free(data);
        return NULL;
    }
    *size = file.size;
    return data;
}

static int disc_has(const Disc *disc, const char *rel)
{
    if (disc->iso == NULL) {
        char found[1200];
        return fsio_find_ci(disc->root, rel, found, sizeof found);
    }
    IsoEntry file;
    return iso_stat(disc->iso, rel, &file) && !file.is_dir;
}

static int is_folder(const char *path)
{
    char found[1200];
    return fsio_find_ci(path, ".", found, sizeof found);
}

static int disc_open(const char *path, Disc *disc, ExchangeError *err)
{
    *disc = (Disc){ NULL, path };
    if (is_folder(path)) return 1;
    char why[200] = "";
    disc->iso = iso_open(path, why, sizeof why);
    if (disc->iso != NULL) return 1;
    exchange_fail(err, "%s: %s", path, why);
    return 0;
}

static void model_path(const char *code, char *out, size_t cap)
{
    char upper[NFS2_CODE];
    for (size_t k = 0; k <= strlen(code); k++) upper[k] = (char)toupper((unsigned char)code[k]);
    snprintf(out, cap, MODELS "/%s.QFS", upper);
}

/* why the car cannot be imported, "" when it can */
static void car_why(const Disc *disc, const Nfs2Car *car, char *why, size_t cap)
{
    char model[64];
    model_path(car->code, model, sizeof model);
    why[0] = '\0';
    if (car->geo == NULL) snprintf(why, cap, "no mesh (%s.geo)", car->code);
    else if (!disc_has(disc, model)) snprintf(why, cap, "no textures (%s)", model);
}

int nfs2_disc_cars(const char *path, DiscCar *out, int cap, ExchangeError *err)
{
    Disc disc;
    if (!disc_open(path, &disc, err)) return 0;
    size_t viv_size = 0, text_size = 0;
    uint8_t *viv = disc_file(&disc, CARDATA, &viv_size), *text = disc_file(&disc, TEXT_ENG, &text_size);
    Nfs2Car cars[NFS2_CARS];
    const int n = viv != NULL ? nfs2_viv_cars(viv, viv_size, cars, NFS2_CARS, err) : 0;
    if (viv == NULL) exchange_fail(err, "%s: no " CARDATA " (give the disc's folder or its .iso)", path);
    const int count = n < cap ? n : cap;
    for (int i = 0; i < count; i++) {
        snprintf(out[i].code, sizeof out[i].code, "%s", cars[i].code);
        if (!nfs2_car_name(text, text == NULL ? 0 : text_size, cars[i].code, out[i].name, sizeof out[i].name)) snprintf(out[i].name, sizeof out[i].name, "%s", cars[i].code);
        car_why(&disc, &cars[i], out[i].why, sizeof out[i].why);
    }
    free(viv);
    free(text);
    if (disc.iso != NULL) iso_close(disc.iso);
    return count;
}

static int list(const char *path, ExchangeError *err)
{
    Disc disc;
    if (!disc_open(path, &disc, err)) return 0;
    size_t viv_size = 0, text_size = 0;
    uint8_t *viv = disc_file(&disc, CARDATA, &viv_size), *text = disc_file(&disc, TEXT_ENG, &text_size);
    Nfs2Car cars[NFS2_CARS];
    const int n = viv != NULL ? nfs2_viv_cars(viv, viv_size, cars, NFS2_CARS, err) : 0;
    if (viv == NULL) exchange_fail(err, "%s: no " CARDATA " (give the disc's folder or its .iso)", path);
    for (int i = 0; i < n; i++) {
        char name[48], why[160];
        if (!nfs2_car_name(text, text == NULL ? 0 : text_size, cars[i].code, name, sizeof name)) snprintf(name, sizeof name, "%s", cars[i].code);
        car_why(&disc, &cars[i], why, sizeof why);
        if (why[0] != '\0') printf("%-4s  cannot be read: %s\n", cars[i].code, why);
        else if (cars[i].dat == NULL) printf("%-4s  %s  mesh %zu bytes, traffic\n", cars[i].code, name, cars[i].geo_size);
        else printf("%-4s  %s  mesh %zu bytes, physics %zu bytes\n", cars[i].code, name, cars[i].geo_size, cars[i].dat_size);
    }
    free(viv);
    free(text);
    if (disc.iso != NULL) iso_close(disc.iso);
    return n > 0;
}

static int apply_dat(const void *dat, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err)
{
    return nfs2_physics_apply(dat, NFS2_DAT_BYTES, pbs, pdn, err);
}

/* the disc's car `code` as car import's model, its .dat and its menu name ("" when it has none) */
static int read_car(const char *path, const char *code, Nfs3Model *model, uint8_t dat[NFS2_DAT_BYTES], int *physics, char *name, size_t cap, ExchangeError *err)
{
    Disc disc;
    if (!disc_open(path, &disc, err)) return 0;
    size_t viv_size = 0, text_size = 0, qfs_size = 0, bank_size = 0;
    uint8_t *viv = disc_file(&disc, CARDATA, &viv_size), *text = disc_file(&disc, TEXT_ENG, &text_size), *qfs = NULL, *bank = NULL;
    Nfs2Car cars[NFS2_CARS];
    const int n = viv != NULL ? nfs2_viv_cars(viv, viv_size, cars, NFS2_CARS, err) : 0;
    if (viv == NULL) exchange_fail(err, "%s: no " CARDATA " (give the disc's folder or its .iso)", path);
    const Nfs2Car *car = NULL;
    for (int i = 0; i < n; i++)
        if (strcasecmp(cars[i].code, code) == 0) car = &cars[i];
    int ok = car != NULL;
    if (n > 0 && car == NULL) exchange_fail(err, "%s: the disc has no car '%s'", path, code);
    if (ok && car->geo == NULL) { exchange_fail(err, "%s: the car has no mesh", code); ok = 0; }
    char rel[64] = "";
    if (ok) {
        model_path(car->code, rel, sizeof rel);
        if ((qfs = disc_file(&disc, rel, &qfs_size)) == NULL) { exchange_fail(err, "%s: the car has no textures (%s)", code, rel); ok = 0; }
    }
    if (ok && (qfs_decompressed_size(qfs, qfs_size, &bank_size) != QFS_OK || bank_size > FILE_MOST || (bank = malloc(bank_size + 1)) == NULL ||
               qfs_decompress(qfs, qfs_size, bank, bank_size) != QFS_OK)) {
        exchange_fail(err, "%s: %s cannot be unpacked", code, rel);
        ok = 0;
    }
    *physics = ok && car->dat != NULL;   /* traffic has none */
    if (*physics) memcpy(dat, car->dat, NFS2_DAT_BYTES);
    Nfs2Geo geo;
    ok = ok && nfs2_geo_read(car->geo, car->geo_size, &geo, err) && nfs2_model_make(&geo, bank, bank_size, model, err);
    if (ok && !nfs2_car_name(text, text == NULL ? 0 : text_size, car->code, name, cap)) name[0] = '\0';
    free(viv), free(text), free(qfs), free(bank);
    if (disc.iso != NULL) iso_close(disc.iso);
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
    const size_t n = strlen(code);
    if (n == 0 || n >= NFS2_CODE) { exchange_fail(err, "'%s' is not a car's code", code); return 0; }
    char stem[NFS2_CODE + 1] = "S", own_id[NFS2_CODE + 6] = "nfs2-", own_name[NFS2_CODE];
    for (size_t i = 0; i < n; i++) {
        stem[i + 1] = own_name[i] = (char)toupper((unsigned char)code[i]);
        own_id[5 + i] = (char)tolower((unsigned char)code[i]);
    }
    stem[n + 1] = own_id[n + 5] = own_name[n] = '\0';

    Nfs3Model model;
    memset(&model, 0, sizeof model);
    char disc_name[48] = "";
    uint8_t dat[NFS2_DAT_BYTES];
    int physics = 0;
    if (!read_car(disc, code, &model, dat, &physics, disc_name, sizeof disc_name, err)) return 0;
    car_real_size(own_id, model.stretch);
    char *new_argv[] = { "car", "new", "--template", (char *)donor, "--id", id != NULL ? (char *)id : own_id, "--stem", stem,
                         "--name", name != NULL ? (char *)name : disc_name[0] != '\0' ? disc_name : own_name, "--out", (char *)piece, "--data", (char *)data,
                         "--port-data", (char *)port, "--force" };
    const int new_argc = (int)(sizeof new_argv / sizeof new_argv[0]) - (force ? 0 : 1);
    const int ok = car_command(new_argc, new_argv, err) && disc_import_model(piece, stem, donor, data, wheel_size, &model, err) &&
                   disc_apply_paints(piece, stem, &model, err);
    nfs3_model_free(&model);
    ExchangeError why = { { 0 } };   /* a .dat that cannot be read leaves the car drivable */
    if (ok && physics && !disc_physics(piece, stem, apply_dat, dat, &why)) fprintf(stderr, "%s; the car keeps the donor's physics\n", why.message);
    return ok;
}

static int make_cockpit(void *ctx, const uint8_t *donor, size_t size, int kmh, CockpitFiles *out, ExchangeError *err)
{
    (void)donor, (void)size;   /* a disc's dashboard stands alone: nothing of the CD's goes into it */
    return nfs2_cockpit(ctx, NULL, 0, kmh, out, err);
}

/* the car's dashboard bank off the disc: DSHnn, nn its place in the menu */
static int read_dash(const char *path, const char *code, Nfs2Dash *out, ExchangeError *err)
{
    const int place = nfs2_menu_place(code);
    if (place < 0) return exchange_fail(err, "'%s' has no dashboard on the disc", code), 0;
    Disc disc;
    if (!disc_open(path, &disc, err)) return 0;
    char rel[64];
    snprintf(rel, sizeof rel, "GAMEDATA/DASHHUD/PC/DSH%02d.QFS", place);
    size_t size = 0;
    uint8_t *qfs = disc_file(&disc, rel, &size);
    const int ok = qfs != NULL ? nfs2_dash_read(qfs, size, out, err) : (exchange_fail(err, "%s: the disc has no dashboard for '%s' (%s)", path, code, rel), 0);
    free(qfs);
    if (disc.iso != NULL) iso_close(disc.iso);
    return ok;
}

static int paint_of(const char *text, uint8_t rgb[3])
{
    if (strlen(text) != 6 || strspn(text, "0123456789abcdefABCDEF") != 6) return 0;
    const unsigned long v = strtoul(text, NULL, 16);
    rgb[0] = (uint8_t)(v >> 16), rgb[1] = (uint8_t)(v >> 8), rgb[2] = (uint8_t)v;
    return 1;
}

/* `nfs2 dash`: the piece's own cockpit, the car's dashboard alone, nothing of the CD's in it (`--data` is taken and not read) */
static int dash_command(int argc, char **argv, ExchangeError *err)
{
    const char *path = NULL, *code = NULL, *piece = NULL, *art = NULL, *paint = NULL;
    int force = 0;
    for (int i = 2; i < argc; ++i) {
        const int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--data") == 0 && has_value) ++i;
        else if (strcmp(argv[i], "--art") == 0 && has_value) art = argv[++i];
        else if (strcmp(argv[i], "--paint") == 0 && has_value) paint = argv[++i];
        else if (strcmp(argv[i], "--force") == 0) force = 1;
        else if (argv[i][0] != '-' && path == NULL) path = argv[i];
        else if (argv[i][0] != '-' && code == NULL) code = argv[i];
        else if (argv[i][0] != '-' && piece == NULL) piece = argv[i];
        else return exchange_fail(err, "unexpected argument '%s'; %s", argv[i], USAGE), 0;
    }
    if (piece == NULL) return exchange_fail(err, USAGE), 0;
    uint8_t rgb[3] = { 0xA0, 0x18, 0x18 };
    if (paint != NULL && !paint_of(paint, rgb)) return exchange_fail(err, "--paint '%s' is not a colour as RRGGBB", paint), 0;
    ModInfo card;
    ExchangeError unread = { { 0 } };   /* a card that cannot be read is told by piece_dash_write */
    if (paint == NULL && car_card_read_info(piece, &card, &unread) && card.paint_count > 0) memcpy(rgb, card.paints[0].rgb, sizeof rgb);
    Nfs2Dash dash;
    if (!read_dash(path, code, &dash, err)) return 0;
    if (strcasecmp(code, "mach") == 0) nfs2_dash_paint(&dash, rgb);   /* its bodywork alone is drawn in green */
    char stem[64] = "";
    int ok = piece_dash_write(piece, NULL, force, make_cockpit, &dash, stem, sizeof stem, err);
    if (ok && art != NULL) ok = dash_art_write(art, stem, nfs2_dash_template(&dash), NFS2_ART_W, NFS2_ART_H, err);
    nfs2_dash_free(&dash);
    return ok;
}

int nfs2_command(int argc, char **argv, ExchangeError *err)
{
    if (argc == 3 && strcmp(argv[1], "list") == 0) return list(argv[2], err);
    if (argc >= 2 && strcmp(argv[1], "import") == 0) return import(argc, argv, err);
    if (argc >= 2 && strcmp(argv[1], "dash") == 0) return dash_command(argc, argv, err);
    if (argc >= 2 && strcmp(argv[1], "track") == 0) return nfs2_track_command(argc, argv, err);
    exchange_fail(err, USAGE);
    return 0;
}

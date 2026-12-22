/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/nfs2.h"

#include "formats/nfs2.h"
#include "iso/iso9660.h"
#include "studio/fsio.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CARDATA "GAMEDATA/SIM/CARDATA/CARDATA.VIV"
#define TEXT_ENG "FEDATA/PC/TEXT/TEXT.ENG"
#define MODELS "GAMEDATA/CARMODEL/PC"

enum { FILE_MOST = 16 << 20 /* the disc's largest here is under 250 KB */ };

#define USAGE "usage: tnfs-studio nfs2 list DISC | nfs2 track DISC TRnn PIECE"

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

static int list(const char *path, ExchangeError *err)
{
    Disc disc = { NULL, path };
    if (!is_folder(path)) {
        char why[200] = "";
        disc.iso = iso_open(path, why, sizeof why);
        if (disc.iso == NULL) return exchange_fail(err, "%s: %s", path, why), 0;
    }
    size_t viv_size = 0, text_size = 0;
    uint8_t *viv = disc_file(&disc, CARDATA, &viv_size), *text = disc_file(&disc, TEXT_ENG, &text_size);
    Nfs2Car cars[NFS2_CARS];
    const int n = viv != NULL ? nfs2_viv_cars(viv, viv_size, cars, NFS2_CARS, err) : 0;
    if (viv == NULL) exchange_fail(err, "%s: no " CARDATA " (give the disc's folder or its .iso)", path);
    for (int i = 0; i < n; i++) {
        char name[48], upper[NFS2_CODE], model[64];
        if (text == NULL || !nfs2_car_name(text, text_size, cars[i].code, name, sizeof name)) snprintf(name, sizeof name, "%s", cars[i].code);
        for (size_t k = 0; k <= strlen(cars[i].code); k++) upper[k] = (char)toupper((unsigned char)cars[i].code[k]);
        snprintf(model, sizeof model, MODELS "/%s.QFS", upper);
        if (cars[i].geo == NULL) printf("%-4s  cannot be read: no mesh (%s.geo)\n", cars[i].code, cars[i].code);
        else if (!disc_has(&disc, model)) printf("%-4s  cannot be read: no textures (%s)\n", cars[i].code, model);
        else printf("%-4s  %s  mesh %zu bytes, physics %zu bytes\n", cars[i].code, name, cars[i].geo_size, cars[i].dat_size);
    }
    free(viv);
    free(text);
    if (disc.iso != NULL) iso_close(disc.iso);
    return n > 0;
}

int nfs2_command(int argc, char **argv, ExchangeError *err)
{
    if (argc == 3 && strcmp(argv[1], "list") == 0) return list(argv[2], err);
    if (argc >= 2 && strcmp(argv[1], "track") == 0) return nfs2_track_command(argc, argv, err);
    exchange_fail(err, USAGE);
    return 0;
}

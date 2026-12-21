/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/od1.h"

#include "formats/od1.h"
#include "iso/iso9660.h"
#include "studio/fsio.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { CARS = 128, CODE = 16, VSM_MOST = 4 << 20 /* the disc's largest is under 100 KB */, NAME = 80 };

#define USAGE "usage: tnfs-studio od1 list DISC"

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
static int car_codes(Disc *disc, const char *path, char codes[CARS][NAME], ExchangeError *err)
{
    char why[160];
    int n = 0;
    if ((disc->iso = iso_open(path, why, sizeof why)) != NULL) {
        IsoEntry entries[600];
        const int found = iso_list(disc->iso, "", entries, 600);
        for (int i = 0; i < found && i < 600 && n < CARS; i++) {
            if (entries[i].is_dir) continue;
            code_of(entries[i].name, codes[n]);
            if (codes[n][0] != '\0') n++;
        }
    } else {
        DIR *d = opendir(path);
        if (d == NULL) return exchange_fail(err, "%s: %s", path, why), -1;
        snprintf(disc->dir, sizeof disc->dir, "%s", path);
        for (struct dirent *e; (e = readdir(d)) != NULL && n < CARS;) {
            code_of(e->d_name, codes[n]);
            if (codes[n][0] != '\0') n++;
        }
        closedir(d);
    }
    qsort(codes, (size_t)n, NAME, by_name);
    return n;
}

/* the car's archive, malloc'd */
static uint8_t *read_vsm(const Disc *disc, const char *code, size_t *size, ExchangeError *err)
{
    char path[1200];
    if (disc->iso == NULL) {
        char found[1200];
        snprintf(path, sizeof path, "Z%s.VSM", code);
        if (!fsio_find_ci(disc->dir, path, found, sizeof found)) return exchange_fail(err, "no Z%s.VSM", code), NULL;
        return fsio_read_file(found, size, err);
    }
    IsoEntry file;
    snprintf(path, sizeof path, "Z%s.VSM", code);
    if (!iso_stat(disc->iso, path, &file) || file.is_dir) return exchange_fail(err, "no Z%s.VSM", code), NULL;
    uint8_t *data = file.size <= VSM_MOST ? malloc((size_t)file.size + 1) : NULL;
    if (data == NULL || iso_read(disc->iso, &file, 0, data, file.size) != (int64_t)file.size) {
        free(data);
        return exchange_fail(err, "Z%s.VSM cannot be read", code), NULL;
    }
    *size = file.size;
    return data;
}

/* the member `<code><ext>` of the archive; 0 with `err` naming it when there is none */
static int member_of(const uint8_t *vsm, size_t size, const char *code, const char *ext, const uint8_t **data, size_t *len, ExchangeError *err)
{
    char name[OD1_NAME + CODE];
    snprintf(name, sizeof name, "%s%s", code, ext);
    if (od1_member(vsm, size, name, data, len)) return 1;
    return exchange_fail(err, "no %s in Z%s.VSM", name, code), 0;
}

/* 1 when the car was read; the disc's other vehicles (BIGF archives) and the traffic file say nothing */
static int list_car(const Disc *disc, const char *code)
{
    if (strncasecmp(code, "TRAFF", 5) == 0) return 0;
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *vsm = read_vsm(disc, code, &size, &err);
    if (vsm != NULL && size >= 4 && memcmp(vsm, "BIGF", 4) == 0) return free(vsm), 0;
    const uint8_t *mesh, *tex, *pdn, *pbs;
    size_t mesh_n = 0, tex_n = 0, pdn_n = 0, pbs_n = 0;
    int ok = 0;
    if (vsm != NULL && od1_members(vsm, size, NULL, 0) == 0) exchange_fail(&err, "not a car archive");
    else if (vsm != NULL && member_of(vsm, size, code, ".por", &mesh, &mesh_n, &err) && member_of(vsm, size, code, ".psh", &tex, &tex_n, &err) &&
             member_of(vsm, size, code, ".PDN", &pdn, &pdn_n, &err) && member_of(vsm, size, code, ".PBS", &pbs, &pbs_n, &err)) {
        printf("%-6s  mesh %zu bytes, textures %zu bytes, physics %zu + %zu bytes\n", code, mesh_n, tex_n, pdn_n, pbs_n);
        ok = 1;
    }
    if (!ok) printf("%-6s  cannot be read: %s\n", code, err.message[0] != '\0' ? err.message : "no archive");
    free(vsm);
    return ok;
}

static int list(const char *path, ExchangeError *err)
{
    static char codes[CARS][NAME];
    Disc disc = { 0 };
    const int n = car_codes(&disc, path, codes, err);
    int read = 0;
    for (int i = 0; i < n; i++) read += list_car(&disc, codes[i]);
    if (read == 0 && n >= 0) exchange_fail(err, "%s: no car (give the disc's folder or its image)", path);
    if (disc.iso != NULL) iso_close(disc.iso);
    return read > 0;
}

int od1_command(int argc, char **argv, ExchangeError *err)
{
    if (argc == 3 && strcmp(argv[1], "list") == 0) return list(argv[2], err);
    exchange_fail(err, USAGE);
    return 0;
}

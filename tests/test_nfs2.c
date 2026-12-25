/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Need for Speed II SE reader on a made-up archive: a BIGF with cars' .dat and .geo members in mixed case, a repeated .dat, a police .dat of another size, and a
 * text file with an index. No byte here comes from a disc. `test_nfs2 write DIR` leaves a made-up disc (a folder and an .iso of it) for tests/studio_nfs2.sh. */
#include "formats/nfs2.h"
#include "formats/qfs.h"
#include "iso_build.h"
#include "nfs2_dash_build.h"
#include "test.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir(p, 0777)
#endif

typedef struct { const char *name; uint32_t size; uint8_t fill; } Member;

static void put_be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8), p[3] = (uint8_t)v; }
static void put_le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

/* a BIGF of `members`, each filled with its own byte; returns its size */
static size_t make_viv(uint8_t *out, size_t cap, const Member *members, int count)
{
    memset(out, 0, cap);
    memcpy(out, "BIGF", 4);
    put_be32(out + 8, (uint32_t)count);
    size_t at = 16, names = 16;
    for (int i = 0; i < count; i++) names += 8 + strlen(members[i].name) + 1;
    size_t data = names;
    for (int i = 0; i < count; i++) {
        put_be32(out + at, (uint32_t)data), put_be32(out + at + 4, members[i].size);
        memcpy(out + at + 8, members[i].name, strlen(members[i].name) + 1);
        at += 8 + strlen(members[i].name) + 1;
        memset(out + data, members[i].fill, members[i].size);
        data += members[i].size;
    }
    put_be32(out + 4, (uint32_t)data);
    return data;
}

static const Member CARS[] = {
    { "f355.dat", 524, 0x11 }, { "F355.geo", 5000, 0x12 }, { "mcf1.DAT", 524, 0x21 }, { "mcf1.geo", 6000, 0x22 },
    { "strd.dat", 524, 0x31 },                                   /* a car with no mesh */
    { "f355.dat", 524, 0x99 },                                   /* the archive repeats its .dat: the first is taken */
    { "pcar.dat", 356, 0x41 }, { "pcar.geo", 2500, 0x42 },       /* a police car: not a playable one */
    { "SBUS.geo", 3000, 0x71 }, { "volw.geo", 2800, 0x72 },     /* traffic: a mesh and no physics */
    { "crat.geo", 500, 0x73 },                                  /* one of the disc's props, no car */
    { "simtune.dat", 232, 0x51 }, { "trafcfg.dat", 452, 0x52 }, { "ab.dat", 524, 0x61 },
};

static size_t make_cars(uint8_t *out, size_t cap) { return make_viv(out, cap, CARS, (int)(sizeof CARS / sizeof CARS[0])); }

/* a TEXT.ENG of 100 index entries whose strings: entry 93 is "McLaren F1", entry 95 "Ferrari 355: F1, Ber\xE9" */
static size_t make_text(uint8_t *out, size_t cap)
{
    memset(out, 0, cap);
    const size_t first = 100 * 12;
    put_le32(out + 8, (uint32_t)first);
    size_t at = first;
    for (int i = 0; i < 100; i++) {
        const char *s = i == 93 ? "McLaren F1" : i == 95 ? "Ferrari 355: F1, Ber\xE9" : "x";
        put_le32(out + (size_t)i * 12 + 8, (uint32_t)at);
        memcpy(out + at, s, strlen(s) + 1);
        at += strlen(s) + 1;
    }
    return at;
}

static const Nfs2Car *find(const Nfs2Car *cars, int n, const char *code)
{
    for (int i = 0; i < n; i++)
        if (strcmp(cars[i].code, code) == 0) return &cars[i];
    return NULL;
}

static void test_cars(void)
{
    static uint8_t viv[40000];
    const size_t size = make_cars(viv, sizeof viv);
    Nfs2Car cars[NFS2_CARS];
    ExchangeError err = { { 0 } };
    const int n = nfs2_viv_cars(viv, size, cars, NFS2_CARS, &err);
    CHECK_EQ_INT(n, 6);   /* ab, f355, mcf1, strd: a 524-byte .dat each; sbus, volw: traffic; the police car, the prop and the tuning files are not cars */
    CHECK_EQ_INT(strcmp(cars[0].code, "ab"), 0);
    CHECK_EQ_INT(strcmp(cars[1].code, "f355"), 0);   /* by code */
    const Nfs2Car *f355 = find(cars, n, "f355"), *mcf1 = find(cars, n, "mcf1"), *strd = find(cars, n, "strd");
    CHECK(f355 != NULL && mcf1 != NULL && strd != NULL);
    if (f355 == NULL || mcf1 == NULL || strd == NULL) return;
    CHECK_EQ_INT(f355->dat_size, NFS2_DAT_BYTES);
    CHECK_EQ_INT(f355->dat[0], 0x11);   /* the first .dat, not the repeat */
    CHECK(f355->geo != NULL && f355->geo_size == 5000 && f355->geo[0] == 0x12);   /* ".geo" in another case */
    CHECK(mcf1->dat != NULL && mcf1->dat[0] == 0x21 && mcf1->geo != NULL && mcf1->geo[0] == 0x22);   /* ".DAT" in another case */
    CHECK(strd->geo == NULL && strd->geo_size == 0);
    const Nfs2Car *sbus = find(cars, n, "sbus");
    CHECK(sbus != NULL && sbus->dat == NULL && sbus->dat_size == 0 && sbus->geo != NULL && sbus->geo_size == 3000 && sbus->geo[0] == 0x71);
    CHECK_EQ_INT(strcmp(cars[3].code, "sbus"), 0);   /* in code order with the others */
    CHECK_EQ_INT(nfs2_viv_cars(viv, size, cars, 2, &err), 2);   /* up to the room it is given */
}

static void test_broken(void)
{
    static uint8_t viv[40000];
    const size_t size = make_cars(viv, sizeof viv);
    Nfs2Car cars[NFS2_CARS];
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs2_viv_cars((const uint8_t *)"junk of a file that is no archive", 33, cars, NFS2_CARS, &err), 0);
    CHECK(err.message[0] != '\0');
    memset(&err, 0, sizeof err);
    CHECK_EQ_INT(nfs2_viv_cars(viv, 20, cars, NFS2_CARS, &err), 0);   /* cut short */
    for (size_t cut = 16; cut < size; cut += 97) {   /* a cut archive never reads outside it (ASan) */
        memset(&err, 0, sizeof err);
        const int n = nfs2_viv_cars(viv, cut, cars, NFS2_CARS, &err);
        for (int i = 0; i < n; i++) {
            if (cars[i].dat != NULL) CHECK(cars[i].dat + cars[i].dat_size <= viv + cut);
            if (cars[i].geo != NULL) CHECK(cars[i].geo + cars[i].geo_size <= viv + cut);
        }
    }
    uint8_t lies[64];
    memset(lies, 0, sizeof lies);
    memcpy(lies, "BIGF", 4);
    put_be32(lies + 8, 1);
    put_be32(lies + 16, 0xFFFFFF00u), put_be32(lies + 20, 524);   /* an offset that points far outside */
    memcpy(lies + 24, "ab.dat", 7);
    memset(&err, 0, sizeof err);
    CHECK_EQ_INT(nfs2_viv_cars(lies, sizeof lies, cars, NFS2_CARS, &err), 0);
}

static void test_names(void)
{
    static uint8_t text[4000];
    const size_t len = make_text(text, sizeof text);
    char name[48];
    CHECK(nfs2_car_name(text, len, "mcf1", name, sizeof name));
    CHECK_EQ_INT(strcmp(name, "McLaren F1"), 0);
    CHECK(nfs2_car_name(text, len, "F355", name, sizeof name));   /* any case; no ':' or ',' and no accent */
    CHECK_EQ_INT(strcmp(name, "Ferrari 355? F1? Bere"), 0);
    CHECK(nfs2_car_name(NULL, 0, "SBUS", name, sizeof name));   /* the disc names no traffic: ours, with or without its text */
    CHECK_EQ_INT(strcmp(name, "NFS II School Bus"), 0);
    CHECK(!nfs2_car_name(text, len, "strd", name, sizeof name));   /* a car whose place is not known */
    CHECK_EQ_INT(name[0], '\0');
    CHECK(!nfs2_car_name(text, 20, "mcf1", name, sizeof name));   /* a file that is too short */
    CHECK(!nfs2_car_name(text, len, "mcf1", name, 0));
    CHECK(nfs2_car_name(text, len, "f355", name, 6));   /* a name that does not fit is cut */
    CHECK_EQ_INT(strlen(name), 5);
    memset(text + 8, 0xFF, 4);   /* an index that claims more than the file has */
    CHECK(!nfs2_car_name(text, len, "mcf1", name, sizeof name));
}

static int write_file(const char *path, const void *data, size_t size)
{
    FILE *to = fopen(path, "wb");
    if (to == NULL) return 0;
    const int ok = fwrite(data, 1, size, to) == size;
    return fclose(to) == 0 && ok;
}

/* the dashboards, packed as the disc keeps them: the F355's (DSH02), the digital one (DSH04) and the Mach III's (DSH05), bodywork in green */
static int write_dashboards(const char *dir)
{
    static const struct { const char *name; int digital; } DASHES[] = { { "DSH02.QFS", 0 }, { "DSH04.QFS", 1 }, { "DSH05.QFS", 0 } };
    static const char *const FOLDERS[] = { "disc/GameData/DashHud", "disc/GameData/DashHud/PC" };
    char path[1024];
    for (size_t i = 0; i < 2; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, FOLDERS[i]);
        if (make_dir(path) != 0) return 0;
    }
    int ok = 1;
    for (size_t i = 0; ok && i < sizeof DASHES / sizeof DASHES[0]; i++) {
        size_t size = 0, packed_size = 0;
        uint8_t *bank = nfs2_dash_bank(DASHES[i].digital, &size), *packed = malloc(qfs_compress_bound(size));
        snprintf(path, sizeof path, "%s/disc/GameData/DashHud/PC/%s", dir, DASHES[i].name);
        ok = packed != NULL && qfs_compress(bank, size, packed, qfs_compress_bound(size), &packed_size) == QFS_OK && write_file(path, packed, packed_size);
        free(bank), free(packed);
    }
    return ok;
}

/* a disc of the made-up cars: the archive, the text and the textures of f355 and mcf1 (strd and ab have none) */
static int write_disc(const char *dir)
{
    static uint8_t viv[40000], text[4000];
    const size_t viv_n = make_cars(viv, sizeof viv), text_n = make_text(text, sizeof text);
    static const char *const FOLDERS[] = { "disc", "disc/GameData", "disc/GameData/Sim", "disc/GameData/Sim/CarData", "disc/GameData/CarModel", "disc/GameData/CarModel/PC",
                                          "disc/FeData", "disc/FeData/PC", "disc/FeData/PC/Text" };
    char path[1024];
    for (size_t i = 0; i < sizeof FOLDERS / sizeof FOLDERS[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, FOLDERS[i]);
        if (make_dir(path) != 0) return 0;
    }
    if (!write_dashboards(dir)) return 0;
    snprintf(path, sizeof path, "%s/disc/GameData/Sim/CarData/CarData.viv", dir);
    if (!write_file(path, viv, viv_n)) return 0;
    snprintf(path, sizeof path, "%s/disc/FeData/PC/Text/Text.eng", dir);
    if (!write_file(path, text, text_n)) return 0;
    snprintf(path, sizeof path, "%s/disc/GameData/CarModel/PC/F355.QFS", dir);
    if (!write_file(path, "qfs", 3)) return 0;
    snprintf(path, sizeof path, "%s/disc/GameData/CarModel/PC/MCF1.QFS", dir);
    if (!write_file(path, "qfs", 3)) return 0;
    snprintf(path, sizeof path, "%s/disc/GameData/CarModel/PC/SBUS.QFS", dir);
    if (!write_file(path, "qfs", 3)) return 0;
    const IsoBuildFile files[] = { { "GAMEDATA/SIM/CARDATA/CARDATA.VIV", viv, viv_n }, { "FEDATA/PC/TEXT/TEXT.ENG", text, text_n },
                                  { "GAMEDATA/CARMODEL/PC/F355.QFS", "qfs", 3 }, { "GAMEDATA/CARMODEL/PC/MCF1.QFS", "qfs", 3 },
                                  { "GAMEDATA/CARMODEL/PC/SBUS.QFS", "qfs", 3 } };
    snprintf(path, sizeof path, "%s/disc.iso", dir);
    return iso_build(path, files, (int)(sizeof files / sizeof files[0]));
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "write") == 0) return write_disc(argv[2]) ? 0 : 1;
    test_cars();
    test_broken();
    test_names();
    return TEST_REPORT();
}

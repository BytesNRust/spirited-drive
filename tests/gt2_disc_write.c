/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up Gran Turismo 2 disc for studio_gt2.sh (nothing of a real one): `gt2_disc_write DIR` writes DIR/disc/GT2.VOL and DIR/disc.iso with
 * one car that has a model, a-emn, and one that the tables name but has none, a-emr. */
#include "iso_build.h"
#include "formats/car_mask_codec.h"
#include "formats/crc32.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

enum { SECTOR = 2048, FILES = 7, NAMES = 13, OFFSETS = FILES + 3, T_CHASSIS = 3, T_ENGINE = 6, T_DRIVE = 13, T_GEAR = 17, T_TIRES_F = 22,
       T_TIRES_R = 23, T_SIZE = 24, T_CAR = 30 };

static void w16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { w16(p, v & 0xffff), w16(p + 2, v >> 16); }

/* a box's four sides and back, textured, over four wheels */
static size_t make_cdo(uint8_t *cdo)
{
    w16(cdo + 8, 1);
    size_t p = 0x10;
    for (int i = 0; i < 4; i++, p += 8) w16(cdo + p, i & 1 ? 3072u : (unsigned)-3072), w16(cdo + p + 2, 1229), w16(cdo + p + 4, i < 2 ? 5120u : (unsigned)-5120);
    p += 0x828;
    w16(cdo + p, 1), p += 28;
    w16(cdo + p, 8), w16(cdo + p + 6, 0), p += 12;
    w16(cdo + p + 2, 5), p += 4 + 44 + 16;
    w16(cdo + p, 16), p += 4;
    for (int i = 0; i < 8; i++, p += 8)
        w16(cdo + p, i & 1 ? 3072u : (unsigned)-3072), w16(cdo + p + 2, i & 2 ? 4096u : 1024u), w16(cdo + p + 4, i & 4 ? 8192u : (unsigned)-8192);
    static const uint8_t FACE[5][4] = { { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 5, 7, 3 }, { 0, 1, 3, 2 }, { 4, 6, 7, 5 } };
    for (int f = 0; f < 5; f++) {
        memcpy(cdo + p, FACE[f], 4), p += 16;
        cdo[p + 4] = 60, cdo[p + 8] = 60, cdo[p + 9] = 60, cdo[p + 11] = 60, p += 12;
    }
    return p;
}

static size_t make_cdp(uint8_t *cdp)
{
    w16(cdp, 2);
    w16(cdp + 0x20 + 2, 0x001F);           /* paint 0, palette 0, colour 1: red */
    w16(cdp + 0x20 + 0x240 + 2, 0x7C00);   /* paint 1's: blue */
    w16(cdp + 0x20 + 4, 0x001F), w16(cdp + 0x20 + 0x240 + 4, 0x001F);   /* colour 2, the lamp's: red in both */
    memset(cdp + 0x43A0, 0x11, 128 * 224);
    memset(cdp + 0x43A0, 0x22, 128 * 10);
    return 0x43A0 + 128 * 224;
}

/* the night's picture: the same, with palette 0's colour 2 marked as a lamp */
static size_t make_cnp(uint8_t *cnp)
{
    const size_t len = make_cdp(cnp);
    w16(cnp + 0x220, 1 << 2);
    return len;
}

static size_t make_tables(uint8_t *tables)
{
    size_t len = 256;
    uint8_t *rec[31] = { 0 };
    static const struct { int t; size_t size; } TABLE[] = { { T_CHASSIS, 0x14 }, { T_ENGINE, 0x4C }, { T_DRIVE, 0x10 }, { T_GEAR, 0x24 },
                                                            { T_TIRES_F, 0x20 }, { T_TIRES_R, 0x0C }, { T_SIZE, 8 }, { T_CAR, 2 * 0x48 } };
    memcpy(tables, "GTDTl", 6);
    w16(tables + 6, 62);
    for (size_t i = 0; i < sizeof TABLE / sizeof TABLE[0]; i++) {
        w32(tables + 8 * (TABLE[i].t + 1), (uint32_t)len);
        w32(tables + 8 * (TABLE[i].t + 1) + 4, (uint32_t)TABLE[i].size);
        rec[TABLE[i].t] = tables + len;
        len += TABLE[i].size;
    }
    for (int c = 0; c < 2; c++) {
        uint8_t *car = rec[T_CAR] + 0x48 * c;
        const char *code = c ? "a-emr" : "a-emn";
        uint32_t id = 0;
        for (const char *s = code; *s; s++) id = id << 6 | (uint32_t)(*s == '-' ? 0 : *s - 'a' + 11);
        w32(car, id);
        w16(car + 0x3E, 1);
        car[0x41] = 97;
    }
    w16(rec[T_CHASSIS] + 0x0C, 2390), w16(rec[T_CHASSIS] + 0x0E, 1500), rec[T_CHASSIS][4] = 55;
    uint8_t *e = rec[T_ENGINE];
    for (int i = 0; i < 16; i++) w16(e + 0x0C + 2 * i, 0xffff);
    w16(e + 0x0C, 900), w16(e + 0x0E, 1300);
    w16(e + 0x0A, 1);   /* its sound: engine/00001_*.es */
    e[0x3B] = 10, e[0x3C] = 40, e[0x4B] = 2, e[0x3A] = 70, w16(e + 0x2E, 100);
    uint8_t *g = rec[T_GEAR];
    g[9] = 5;
    for (int i = 0; i < 6; i++) w16(g + 0x0A + 2 * i, 3000u - 400u * (unsigned)i);
    w16(g + 0x1A, 4100);
    rec[T_SIZE][0] = 16, rec[T_SIZE][1] = 17, rec[T_SIZE][2] = 12;   /* the tyres name the first size */
    return len;
}

static size_t make_strings(uint8_t *strings)
{
    size_t len = 10;
    static const char *const TEXT[] = { "Made Up", "Coupe '97" };
    memcpy(strings + 4, "WSDB", 4);
    w16(strings + 8, 2);
    for (int i = 0; i < 2; i++) {
        const size_t n = strlen(TEXT[i]);
        w16(strings + len, (unsigned)n), len += 2;
        for (size_t k = 0; k <= n; k++, len += 2) w16(strings + len, (unsigned char)TEXT[i][k]);
    }
    w32(strings, (uint32_t)len);
    return len;
}

/* `data` as a gzip file of one stored block (under 64 KB) */
static size_t gzip_stored(const uint8_t *data, size_t n, uint8_t *out)
{
    static const uint8_t HEAD[] = { 0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 0xff };
    memcpy(out, HEAD, sizeof HEAD);
    uint8_t *p = out + sizeof HEAD;
    *p++ = 1, w16(p, (unsigned)n), w16(p + 2, (unsigned)~n & 0xffff), p += 4;
    memcpy(p, data, n), p += n;
    w32(p, crc32_update(0, data, n)), w32(p + 4, (uint32_t)n), p += 8;
    return (size_t)(p - out);
}

/* an engine sound of `zones` loops of 2 KB each, the second at 3800 rpm and 22050 Hz */
static size_t make_es(uint8_t *es, int zones)
{
    static const unsigned RPM[3] = { 1000, 3800, 8000 };
    const size_t data = 2048u * (unsigned)zones;
    memcpy(es, "ENGN", 4);
    w32(es + 8, 0x60), w32(es + 0x10, (uint32_t)data), w32(es + 0x18, (uint32_t)zones);
    for (int k = 0; k < zones; k++) {
        uint8_t *z = es + 0x30 + 16 * k;
        w16(z, RPM[k]), w16(z + 4, k + 1 < zones ? RPM[k] : 32767u), w16(z + 8, 2048), w32(z + 12, 2048u * (unsigned)k);
    }
    for (size_t at = 0; at < data; at += 16) {
        es[0x60 + at] = 0x08;
        for (int i = 2; i < 16; i++) es[0x60 + at + (size_t)i] = i < 9 ? 0x33 : 0xdd;
    }
    return 0x60 + data;
}

/* the sound off the throttle of a car that has none of its own, and the one on it */
static size_t make_no_sound(uint8_t *es) { return make_es(es, 2); }
static size_t make_engine(uint8_t *es) { return make_es(es, 3); }

static uint8_t vol[64 * SECTOR], raw[32 * SECTOR], packed[32 * SECTOR];

static void name(int at, int offset, int flags, const char *n)
{
    uint8_t *e = vol + SECTOR + 32 * at;
    w16(e + 4, (unsigned)offset), e[6] = (uint8_t)flags;
    snprintf((char *)e + 7, 25, "%s", n);
}

static size_t make_vol(void)
{
    static size_t (*const MAKE[FILES])(uint8_t *) = { make_cdo, make_cdp, make_tables, make_strings, make_cnp, make_no_sound, make_engine };
    memcpy(vol, "GTFS", 4);
    w16(vol + 8, OFFSETS), w16(vol + 10, NAMES);
    w32(vol + 16 + 4, SECTOR);
    size_t at = 2 * SECTOR;
    for (int i = 0; i < FILES; i++) {
        memset(raw, 0, sizeof raw);
        size_t n = MAKE[i](raw);
        const uint8_t *bytes = raw;
        if (i < 5) n = gzip_stored(raw, n, packed), bytes = packed;   /* the engine sounds are not packed */
        const size_t used = (n + SECTOR - 1) / SECTOR * SECTOR;
        memcpy(vol + at, bytes, n);
        w32(vol + 16 + 4 * (i + 2), (uint32_t)(at | (used - n)));
        at += used;
    }
    w32(vol + 16 + 4 * (OFFSETS - 1), (uint32_t)at);
    name(0, 0, 1, "carobj");
    name(1, 0, 1, "carparam");
    name(2, 0, 1 | 0x80, "engine");
    name(3, 0, 1, "..");
    name(4, 2, 0, "a-emn.cdo.gz");
    name(5, 3, 0, "a-emn.cdp.gz");
    name(6, 6, 0x80, "a-emn.cnp.gz");
    name(7, 0, 1, "..");
    name(8, 4, 0, "eng_gtmode_data.dat.gz");
    name(9, 5, 0x80, "eng_unistrdb.dat.gz");
    name(10, 0, 1, "..");
    name(11, 7, 0, "00001_n0.es");
    name(12, 8, 0x80, "00001_t0.es");
    return at;
}

/* 0 when the mask `path` has a lamp */
static int has_lamp(const char *path)
{
    static uint8_t png[1 << 20], mask[256 * 256];
    FILE *f = fopen(path, "rb");
    const size_t len = f != NULL ? fread(png, 1, sizeof png, f) : 0;
    if (f != NULL) fclose(f);
    if (!car_mask_parse(png, len, 256, 256, mask)) return 1;
    for (size_t i = 0; i < sizeof mask; i++)
        if (mask[i] >= CAR_MASK_BRAKE && mask[i] < CAR_MASK_MATTE) return 0;
    return 1;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "--has-lamp") == 0) return has_lamp(argv[2]);
    if (argc != 2) return 2;
    const size_t size = make_vol();
    char dir[1024], path[1100];
    snprintf(dir, sizeof dir, "%s/disc", argv[1]);
    snprintf(path, sizeof path, "%s/GT2.VOL", dir);
    mkdir(dir, 0755);
    FILE *f = fopen(path, "wb");
    const int ok = f != NULL && fwrite(vol, 1, size, f) == size;
    if (f == NULL || fclose(f) != 0 || !ok) return 1;
    snprintf(path, sizeof path, "%s/disc.iso", argv[1]);
    const IsoBuildFile file = { "GT2.VOL", vol, size };
    return iso_build(path, &file, 1) ? 0 : 1;
}

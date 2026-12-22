/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GT2.VOL reader on a volume made up here (nothing of the disc). */
#include "formats/gt2_vol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

enum { SECTOR = 2048, FILES = 6, NAMES = 8, SIZE = 6 * SECTOR };

/* "hello gt2\n" as gzip */
static const uint8_t GZ[] = { 0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0xff, 0xcb, 0x48, 0xcd, 0xc9, 0xc9, 0x57, 0x48, 0x2f,
                              0x31, 0xe2, 0x02, 0x00, 0xb6, 0x6b, 0x1f, 0x6b, 0x0a, 0x00, 0x00, 0x00 };

static uint8_t vol[SIZE];

static void le16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void le32(uint8_t *p, uint32_t v) { le16(p, v), le16(p + 2, v >> 16); }

static void name(int at, int offset, int flags, const char *n)
{
    uint8_t *e = vol + SECTOR + 32 * at;
    le16(e + 4, (unsigned)offset), e[6] = (uint8_t)flags;
    snprintf((char *)e + 7, 25, "%s", n);
}

/* root: a.txt, carobj/ (b/ inside it, c.gz), head.bin; offsets: 0 the header, 1 the names, then a.txt, b/d.txt, c.gz */
static void make_vol(void)
{
    memset(vol, 0, sizeof vol);
    memcpy(vol, "GTFS", 4);
    le16(vol + 8, FILES), le16(vol + 10, NAMES);
    const uint32_t offsets[FILES] = { 0, SECTOR, 2 * SECTOR | (SECTOR - 3), 3 * SECTOR | (SECTOR - 2),
                                      4 * SECTOR | (SECTOR - (uint32_t)sizeof GZ), 5 * SECTOR };
    for (int i = 0; i < FILES; i++) le32(vol + 16 + 4 * i, offsets[i]);
    name(0, 2, 0, "a.txt");
    name(1, 0, 1, "carobj");
    name(2, 0, 0x80, "head.bin");
    name(3, 0, 1, "..");
    name(4, 0, 1, "b");
    name(5, 4, 0x80, "c.gz");
    name(6, 0, 1, "..");
    name(7, 3, 0x80, "d.txt");
    memcpy(vol + 2 * SECTOR, "abc", 3);
    memcpy(vol + 3 * SECTOR, "xy", 2);
    memcpy(vol + 4 * SECTOR, GZ, sizeof GZ);
}

static int read_at(void *ctx, uint64_t off, void *buf, size_t n)
{
    const size_t size = *(const size_t *)ctx;
    if (off > size || n > size - off) return 0;
    memcpy(buf, vol + off, n);
    return 1;
}

static void is(const Gt2Vol *v, const char *path, const char *want)
{
    ExchangeError err = { { 0 } };
    const Gt2VolEntry *e = gt2_vol_find(v, path);
    CHECK(e != NULL);
    if (e == NULL) return;
    size_t len = 0;
    uint8_t *got = gt2_vol_get(v, e, &len, &err);
    CHECK(got != NULL && len == strlen(want) && memcmp(got, want, len) == 0);
    free(got);
}

int main(void)
{
    size_t size = SIZE;
    Gt2Vol v;
    ExchangeError err = { { 0 } };
    make_vol();
    CHECK(gt2_vol_open(read_at, &size, size, &v, &err));
    CHECK(v.count == 4);
    is(&v, "a.txt", "abc");
    is(&v, "CarObj/B/d.txt", "xy");
    is(&v, "carobj/c.gz", "hello gt2\n");

    /* a gzip file that is not one, or is cut short, says so */
    vol[4 * SECTOR] = 0;
    size_t len = 1;
    const Gt2VolEntry *c = gt2_vol_find(&v, "carobj/c.gz");
    CHECK(c != NULL && gt2_vol_get(&v, c, &len, &err) == NULL && strstr(err.message, "c.gz") != NULL);
    make_vol();
    vol[4 * SECTOR + sizeof GZ - 4] = 200;   /* the unpacked size is a lie */
    CHECK(c != NULL && gt2_vol_get(&v, c, &len, &err) == NULL);
    make_vol();
    size = 4 * SECTOR + 8;   /* the volume ends inside it */
    CHECK(c != NULL && gt2_vol_get(&v, c, &len, &err) == NULL);
    gt2_vol_close(&v);

    size = SIZE;
    make_vol();
    vol[0] = 'X';
    CHECK(!gt2_vol_open(read_at, &size, size, &v, &err) && v.entries == NULL);
    make_vol();
    le32(vol + 16 + 4 * 2, 40 * SECTOR);   /* a file past the end */
    CHECK(!gt2_vol_open(read_at, &size, size, &v, &err));
    make_vol();
    name(0, FILES - 1, 0, "a.txt");   /* the last offset has no file after it */
    CHECK(!gt2_vol_open(read_at, &size, size, &v, &err));
    make_vol();
    name(2, 0, 0x80, "../../x");   /* a name that is a path */
    CHECK(!gt2_vol_open(read_at, &size, size, &v, &err));
    CHECK(!gt2_vol_open(read_at, &size, 12, &v, &err));

    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}

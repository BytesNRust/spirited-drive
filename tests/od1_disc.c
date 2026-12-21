/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Writes a made-up Over Drivin' PS1 disc for studio_od1.sh: DIR/disc (a folder: a car, a broken one, a file that is not a car) and DIR/disc.iso and
 * DIR/disc.bin (the same files as a plain and as a raw MODE2 image), and DIR/good (one car that converts, for studio_od1_import.sh). */
#include "iso_build.h"
#include "od1_build.h"
#include "od1_fixtures.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

static void write_file(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL || fwrite(data, 1, n, f) != n) exit(2);
    fclose(f);
}

/* each 2048-byte sector of `src` in a raw MODE2 sector of `dst` */
static void raw_copy(const char *src, const char *dst)
{
    FILE *in = fopen(src, "rb"), *out = fopen(dst, "wb");
    if (in == NULL || out == NULL) exit(2);
    uint8_t head[24] = { 0 }, tail[280] = { 0 }, sec[2048];
    size_t got;
    while ((got = fread(sec, 1, sizeof sec, in)) > 0) {
        memset(sec + got, 0, sizeof sec - got);
        fwrite(head, 1, sizeof head, out), fwrite(sec, 1, sizeof sec, out), fwrite(tail, 1, sizeof tail, out);
    }
    fclose(in), fclose(out);
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    char path[1200], iso[1200];
    uint8_t car[512], broken[512];
    const char *const names[] = { "TEST.PDN", "TESTL.POR", "test.por", "test.psh", "TEST.PBS" };
    const char *const data[] = { "phys", "low", "mesh-bytes", "tex", "specs" };
    const size_t car_n = od1_build(car, names, data, 5);
    const char *const names2[] = { "BAD.PDN", "BAD.PBS" };
    const char *const data2[] = { "phys", "specs" };
    const size_t broken_n = od1_build(broken, names2, data2, 2);   /* no mesh */
    snprintf(path, sizeof path, "%s/disc", argv[1]);
    if (mkdir(path, 0777) != 0) return 2;
    const IsoBuildFile files[] = { { "ZTEST.VSM", car, car_n }, { "ZBAD.VSM", broken, broken_n }, { "ZJUNK.VSM", "not an archive", 14 }, { "ZOTHER.VSM", "BIGF....", 8 }, { "ZTRAFFC.VSM", car, car_n }, { "README.TXT", "hi", 2 } };
    for (int i = 0; i < 6; i++) {
        snprintf(iso, sizeof iso, "%s/%s", path, files[i].path);
        write_file(iso, files[i].data, files[i].size);
    }
    snprintf(iso, sizeof iso, "%s/disc.iso", argv[1]);
    if (!iso_build(iso, files, 6)) return 2;
    snprintf(path, sizeof path, "%s/disc.bin", argv[1]);
    raw_copy(iso, path);

    static uint8_t orix[END], psh[512], good[4096];
    od1_build_orix(orix);
    const size_t psh_n = od1_build_psh(psh);
    const char *const names3[] = { "GOOD.por", "GOOD.psh", "GOODL.POR", "GOODL.PSH", "GOOD.PDN", "GOOD.PBS" };
    const void *const data3[] = { orix, psh, orix, psh, "phys", "specs" };
    const size_t sizes3[] = { sizeof orix, psh_n, sizeof orix, psh_n, 4, 5 };
    const size_t good_n = od1_build_sized(good, names3, data3, sizes3, 6);
    snprintf(path, sizeof path, "%s/good", argv[1]);
    if (mkdir(path, 0777) != 0) return 2;
    snprintf(iso, sizeof iso, "%s/ZGOOD.VSM", path);
    write_file(iso, good, good_n);
    return 0;
}

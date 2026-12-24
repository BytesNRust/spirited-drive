/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Writes a made-up Over Drivin' PS1 disc for studio_od1.sh: DIR/disc (a folder: a car, a broken one, a file that is not a car) and DIR/disc.iso and
 * DIR/disc.bin (the same files as a plain and as a raw MODE2 image), and DIR/good (one car that converts, for the import tests). With PDN and PBS (a CD's own, for the tests that make a project of it) the good car has
 * those physics instead of made-up bytes. */
#include "iso_build.h"
#include "od1_build.h"
#include "od1_fixtures.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void write_file(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL || fwrite(data, 1, n, f) != n) exit(2);
    fclose(f);
}

static size_t read_file(const char *path, uint8_t *out, size_t cap)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) exit(2);
    const size_t n = fread(out, 1, cap, f);
    if (n == 0 || n == cap) exit(2);
    fclose(f);
    return n;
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

/* a dashboard's bank: one piece of the board and the wheel's left half, two pixels each */
static size_t build_dashboard(uint8_t *f)
{
    const uint16_t clut[16] = { 0, 0x001F };
    const uint8_t pixels[] = { 0x11, 0x00 };
    const char *const names[] = { "sh01", "ster" };
    memset(f, 0, 512);
    memcpy(f, "SHPP", 4);
    od1_put32(f + 8, 2);
    size_t at = 32;
    for (int i = 0; i < 2; i++) {
        memcpy(f + 16 + 8 * i, names[i], 4), od1_put32(f + 20 + 8 * i, (uint32_t)at);
        at += od1_build_picture(f + at, 2, 1, pixels, clut);
    }
    od1_put32(f + 4, (uint32_t)at);
    return at;
}

int main(int argc, char **argv)
{
    if (argc != 2 && argc != 4) return 2;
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

    static uint8_t orix[END], psh[512], good[8192];
    od1_build_orix(orix);
    const size_t psh_n = od1_build_psh(psh);
    od1_put16(psh + 70, 0x83E0);   /* "Shad" has the tail lights' marker colour */
    const char *const names3[] = { "GOOD.por", "GOOD.psh", "GOODL.POR", "GOODL.PSH", "GOOD.PDN", "GOOD.PBS" };
    static uint8_t pdn[2048] = "phys", pbs[2048] = "specs";
    const size_t pdn_n = argc == 4 ? read_file(argv[2], pdn, sizeof pdn) : 4, pbs_n = argc == 4 ? read_file(argv[3], pbs, sizeof pbs) : 5;
    const void *const data3[] = { orix, psh, orix, psh, pdn, pbs };
    const size_t sizes3[] = { sizeof orix, psh_n, sizeof orix, psh_n, pdn_n, pbs_n };
    const size_t good_n = od1_build_sized(good, names3, data3, sizes3, 6);
    snprintf(path, sizeof path, "%s/good", argv[1]);
    if (mkdir(path, 0777) != 0) return 2;
    snprintf(iso, sizeof iso, "%s/ZGOOD.VSM", path);
    write_file(iso, good, good_n);
    /* the same car in its second colour: "Shad"'s red is blue */
    static uint8_t other[512], second[8192];
    memcpy(other, psh, psh_n);
    od1_put16(other + 68, 0x7C00);
    const void *const data4[] = { orix, other, orix, other, pdn, pbs };
    snprintf(iso, sizeof iso, "%s/ZGOOD.WSM", path);
    write_file(iso, second, od1_build_sized(second, names3, data4, sizes3, 6));
    const char *const vags[] = { "R_low2", "R_MT1", "R_HI3", "R_shf" };
    const int rates[] = { 44070, 44085, 44077, 22050 }, values[] = { 1, 2, 3, 4 };
    static uint8_t vb[8192];
    snprintf(iso, sizeof iso, "%s/ZGOOD.VB", path);
    write_file(iso, vb, od1_build_vb(vb, vags, rates, values, 100, 4));
    static uint8_t load[OD1_LOAD_SIZE];
    for (int i = 0; i < 2; i++) {
        snprintf(iso, sizeof iso, "%s/ZGOODS%d.PSH", path, i);
        write_file(iso, load, od1_build_load(load));
    }
    uint8_t board[512];
    snprintf(iso, sizeof iso, "%s/ZDBCNR.PSH", path);
    write_file(iso, board, build_dashboard(board));
    snprintf(iso, sizeof iso, "%s/ZBAD.VSM", path);
    write_file(iso, broken, broken_n);   /* a car the Import list shows and cannot take */

    /* cab/: a car that has a dashboard of its own on the disc (BCNR is measured, so an import gives it a cockpit) */
    static uint8_t cab[8192];
    const char *const names4[] = { "BCNR.por", "BCNR.psh", "BCNRL.POR", "BCNRL.PSH", "BCNR.PDN", "BCNR.PBS" };
    const size_t cab_n = od1_build_sized(cab, names4, data3, sizes3, 6);
    snprintf(path, sizeof path, "%s/cab", argv[1]);
    if (mkdir(path, 0777) != 0) return 2;
    snprintf(iso, sizeof iso, "%s/ZBCNR.VSM", path);
    write_file(iso, cab, cab_n);
    snprintf(iso, sizeof iso, "%s/ZBCNR.VB", path);
    write_file(iso, vb, od1_build_vb(vb, vags, rates, values, 100, 4));
    snprintf(iso, sizeof iso, "%s/ZDBCNR.PSH", path);
    write_file(iso, board, build_dashboard(board));

    /* nodash/: the same car without its dashboard file (ZDBCNR.PSH) */
    snprintf(path, sizeof path, "%s/nodash", argv[1]);
    if (mkdir(path, 0777) != 0) return 2;
    snprintf(iso, sizeof iso, "%s/ZBCNR.VSM", path);
    write_file(iso, cab, cab_n);
    snprintf(iso, sizeof iso, "%s/ZBCNR.VB", path);
    write_file(iso, vb, od1_build_vb(vb, vags, rates, values, 100, 4));
    return 0;
}

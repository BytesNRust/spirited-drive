/* The originals as kits (dep100 item 6): car_export_kits CD_DIR DATA_DIR OUT_DIR exports every car Export original lists (the 20 with masks and the Warrior with
 * draft ones) and the Probe, which the game has no masks for, as a kit in the
 * current layout, OUT_DIR/<stem>/ (editor/car_export_kit.h). With ART_DIR (the owner's tnfs-masks, only read) each kit also gets the real PSDs in art-source/masks and
 * the masks they make are checked against data/'s with the C reader (tools/car_migrate_art.c); the report is printed. Every body texture
 * with no PSD and no mask in the game's data gets a PSD with an empty mask layer over the texture (track_mask_make_psd.h), so each kit has one to paint every mask in. tools/migrate_originals.py (python, psd-tools) is the optional
 * cross-check. Exit 0 when every car was made and nothing failed. */
#include "car_export_kit.h"
#include "car_migrate_art.h"
#include "formats/png.h"
#include "studio/car_kit.h"
#include "studio/fsio.h"
#include "track_mask_make_psd.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* 1 when the CFM the kit builds is the game's <stem>.CFM */
static int same_cfm(const ExportSource *src, const char *stem, const char *kit, char *why, size_t cap)
{
    char path[EXPORT_PATH], rel[64];
    ExchangeError err = { { 0 } };
    snprintf(rel, sizeof rel, "SIMDATA/CARFAMS/%s.CFM", stem);
    if (!fsio_find_ci(src->cd, rel, path, sizeof path)) return snprintf(why, cap, "the game has no %s", rel), 0;
    size_t want_len = 0, got_len = 0;
    uint8_t *want = fsio_read_file(path, &want_len, &err), *got = NULL;
    if (want == NULL) return snprintf(why, cap, "%s", err.message), 0;
    const int ok = car_kit_cfm_of_dir(kit, &got, &got_len, &err);
    if (!ok) snprintf(why, cap, "the kit does not build: %s", err.message);
    else if (got_len != want_len || memcmp(got, want, want_len) != 0) snprintf(why, cap, "the kit's CFM is not the original's (%zu bytes against %zu)", got_len, want_len);
    const int same = ok && got_len == want_len && memcmp(got, want, want_len) == 0;
    free(want), free(got);
    return same;
}

/* 1 for a texture a mask is painted on: not the shadow, the wheels and tyres, or the palette and the bank's other entries */
static int body_texture(const char *tex)
{
    return tex[0] != '_' && strncmp(tex, "tir", 3) != 0 && strncmp(tex, "tyr", 3) != 0 && strncmp(tex, "rty", 3) != 0 && strcmp(tex, "shad") != 0 && strcmp(tex, "circ") != 0 &&
           strcmp(tex, "whls") != 0;
}

/* the texture `png` as RGBA (malloc'd), NULL when it does not read */
static uint8_t *texture_rgba(const char *png, int *w, int *h)
{
    ExchangeError err = { { 0 } };
    size_t len = 0;
    uint8_t *bytes = fsio_read_file(png, &len, &err), *rgba = NULL;
    PngImage img;
    memset(&img, 0, sizeof img);
    if (bytes == NULL || png_read(bytes, len, &img) != PNG_OK) return free(bytes), NULL;
    const size_t n = (size_t)img.width * img.height;
    rgba = malloc(n * 4);
    for (size_t i = 0; rgba != NULL && i < n; ++i) {
        const uint8_t *c = img.indexed ? &img.palette[3 * img.pixels[i]] : &img.pixels[4 * i];
        rgba[4 * i] = c[0], rgba[4 * i + 1] = c[1], rgba[4 * i + 2] = c[2], rgba[4 * i + 3] = 255;
    }
    *w = (int)img.width, *h = (int)img.height;
    png_free(img.pixels), free(bytes);
    return rgba;
}

/* Every body texture of the kit `kit` (model/near/bank: <tex>, model/far/bank: <tex>_lo) that has no PSD in art-source/masks and no mask in the game's
 * data/car_masks/<folder> gets one with an empty mask layer over the texture (editor/track_mask_make_psd.h), so each kit has a PSD to paint every mask in.
 * The number written, -1 when one could not be made (`why`). */
static int blank_psds(const char *kit, const char *data, const char *folder, char *why, size_t cap)
{
    static const char *const banks[2][2] = { { "model/near/bank", "" }, { "model/far/bank", "_lo" } };
    int written = 0;
    for (int b = 0; b < 2; ++b) {
        char dir[EXPORT_PATH];
        snprintf(dir, sizeof dir, "%s/%s", kit, banks[b][0]);
        DIR *d = opendir(dir);
        if (d == NULL) continue;
        for (struct dirent *e; (e = readdir(d)) != NULL;) {
            const char *us = strchr(e->d_name, '_'), *dot = strrchr(e->d_name, '.');
            if (us == NULL || dot == NULL || strcmp(dot, ".png") != 0 || dot - us - 1 != 4) continue;
            char tex[8], name[16], path[EXPORT_PATH], rel[EXPORT_PATH], found[EXPORT_PATH];
            snprintf(tex, sizeof tex, "%.4s", us + 1);
            if (!body_texture(tex)) continue;
            snprintf(name, sizeof name, "%s%s", tex, banks[b][1]);
            snprintf(path, sizeof path, "%s/art-source/masks/%s.psd", kit, name);
            snprintf(rel, sizeof rel, "car_masks/%s/%s_mask.png", folder, name);
            if (fsio_exists(path) || fsio_find_ci(data, rel, found, sizeof found)) continue;
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            int w = 0, h = 0;
            uint8_t *rgba = texture_rgba(path, &w, &h);
            const int ok = rgba != NULL && track_mask_make_psd(kit, name, rgba, w, h, why, cap);
            if (rgba == NULL) snprintf(why, cap, "%s does not read as a PNG", path);
            free(rgba);
            if (!ok) return closedir(d), -1;
            ++written;
        }
        closedir(d);
    }
    return written;
}

int main(int argc, char **argv)
{
    if (argc != 4 && argc != 5) {
        fprintf(stderr, "usage: car_export_kits CD_DIR DATA_DIR OUT_DIR [ART_DIR]\n");
        return 2;
    }
    MigrateReport report;
    memset(&report, 0, sizeof report);
    ExportSource src;
    snprintf(src.cd, sizeof src.cd, "%s", argv[1]);
    snprintf(src.data, sizeof src.data, "%s", argv[2]);
    mkdir(argv[3], 0777);
    int failed = 0, made = 0;
    for (int i = 0; car_export_car(i) != NULL; ++i) {
        char why[512] = "", name[64], dir[EXPORT_PATH];
        const int bare = car_export_bare(&src, i);   /* a car the game has no masks for (the Probe): a kit with none */
        if (!bare && !car_export_available(&src, i, why, sizeof why)) {
            printf("skipped %s: %s\n", car_export_car(i)->folder, why);
            continue;
        }
        car_export_kit_folder(i, name, sizeof name);   /* the folder is the car's stem, lower case: the one Studio's Export original car makes */
        snprintf(dir, sizeof dir, "%s/%s", argv[3], name);
        if (!car_export_kit(&src, i, dir, why, sizeof why)) {
            printf("FAILED %s: %s\n", car_export_car(i)->folder, why), ++failed;
            continue;
        }
        printf("made %s\n", dir), ++made;
        if (!same_cfm(&src, car_export_car(i)->file, dir, why, sizeof why)) printf("FAILED %s: %s\n", car_export_car(i)->folder, why), ++failed;
        else printf("cfm %s: the kit builds the original's CFM byte for byte\n", car_export_car(i)->file);
        if (argc == 5) migrate_art(dir, car_export_car(i)->file, argv[4], &report);
        const int blank = blank_psds(dir, src.data, car_export_car(i)->folder, why, sizeof why);
        if (blank < 0) printf("FAILED %s: %s\n", car_export_car(i)->folder, why), ++failed;
        else if (blank > 0) printf("psd %s: %d with an empty mask layer (the game has no mask for them)%s\n", car_export_car(i)->file, blank, bare ? ", the car has none" : "");
    }
    printf("%d kits made, %d failed\n", made, failed);
    if (argc == 5) {
        migrate_report_print(&report, stdout);
        failed += report.failure_count;
    }
    return failed != 0;
}

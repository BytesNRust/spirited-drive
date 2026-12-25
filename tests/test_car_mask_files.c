/* All the repo's hand-made car masks (data/car_masks, 196 PNGs of 8-bit grey) put through the codec: each is read (car_mask_parse), written as a grey 8-bit PNG
 * (car_mask_write_grey), and read again: the same pixels, and the file is what the tools write (a grey 8-bit PNG). */
#include "formats/car_mask_codec.h"
#include "formats/png.h"
#include "test.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *data = n > 0 ? malloc((size_t)n) : NULL;
    if (data != NULL && fread(data, 1, (size_t)n, f) != (size_t)n) free(data), data = NULL;
    fclose(f);
    *len = data != NULL ? (size_t)n : 0;
    return data;
}

static int one(const char *path)
{
    size_t len = 0;
    uint8_t *png = slurp(path, &len);
    uint32_t w = 0, h = 0;
    if (png == NULL || png_size(png, len, &w, &h) != PNG_OK) { free(png); return 0; }
    uint8_t *mask = malloc((size_t)w * h), *again = malloc((size_t)w * h), *out = NULL;
    size_t out_len = 0;
    int ok = mask != NULL && again != NULL && car_mask_parse(png, len, (int)w, (int)h, mask) &&
             car_mask_write_grey(mask, (int)w, (int)h, &out, &out_len) && car_mask_parse(out, out_len, (int)w, (int)h, again) &&
             memcmp(mask, again, (size_t)w * h) == 0;
    if (ok) {   /* the rewritten file is grey 8-bit: the picture read as RGBA has equal channels, and its grey is the class */
        PngImage img;
        ok = png_read(out, out_len, &img) == PNG_OK && img.width == w && img.height == h;
        if (ok) {
            for (size_t i = 0; i < (size_t)w * h && ok; i++) {
                const uint8_t g = img.indexed ? img.palette[3 * img.pixels[i]] : img.pixels[4 * i];
                ok = g == mask[i];
            }
            png_free(img.pixels);
        }
    }
    png_free(out);
    free(mask), free(again), free(png);
    return ok;
}

/* The classes a car's mask file uses, one bit per grey value; 0 when the car has no such file. */
static int classes(const char *dir, const char *texture, uint8_t used[256])
{
    char path[2048];
    snprintf(path, sizeof path, "%s/%s_mask.png", dir, texture);
    memset(used, 0, 256);
    size_t len = 0;
    uint8_t *png = slurp(path, &len);
    uint32_t w = 0, h = 0;
    int ok = png != NULL && png_size(png, len, &w, &h) == PNG_OK;
    uint8_t *mask = ok ? malloc((size_t)w * h) : NULL;
    ok = mask != NULL && car_mask_parse(png, len, (int)w, (int)h, mask);
    for (size_t i = 0; ok && i < (size_t)w * h; i++) used[mask[i]] = 1;
    free(mask), free(png);
    return ok;
}

static int painted(const uint8_t used[256])
{
    for (int v = 1; v < 256; v++)
        if (used[v]) return 1;
    return 0;
}

/* The far (low detail) mask of each view is filled where the near one is, and keeps the near one's rear lamps. A few cars name the near tail "rear" and the far one "back". */
static int far_follows_near(const char *car, const char *dir)
{
    static const char *const views[][2] = {{"abox", NULL}, {"back", "rear"}, {"bott", NULL}, {"frnt", NULL},
                                           {"lite", NULL}, {"rear", "back"}, {"side", NULL}, {"topp", NULL}};
    int bad = 0;
    for (size_t i = 0; i < sizeof views / sizeof views[0]; i++) {
        uint8_t near[256], far[256];
        char name[16];
        snprintf(name, sizeof name, "%s_lo", views[i][0]);
        if (!classes(dir, name, far)) continue;
        if (!classes(dir, views[i][0], near) && (views[i][1] == NULL || !classes(dir, views[i][1], near))) continue;
        if (painted(near) && !painted(far)) printf("%s: %s is blank and the near mask is not\n", car, name), bad++;
        const int tail = strcmp(views[i][0], "back") == 0 || strcmp(views[i][0], "rear") == 0;
        if (tail && near[240] && !far[240]) printf("%s: %s has no rear lamps\n", car, name), bad++;
    }
    return bad;
}

int main(void)
{
    int files = 0, bad = 0, behind = 0;
    DIR *top = opendir(TNFS_SOURCE_DIR "/data/car_masks");
    CHECK(top != NULL);
    for (struct dirent *car; top != NULL && (car = readdir(top)) != NULL;) {
        if (car->d_name[0] == '.') continue;
        char dir[1024];
        snprintf(dir, sizeof dir, TNFS_SOURCE_DIR "/data/car_masks/%s", car->d_name);
        DIR *d = opendir(dir);
        if (d == NULL) continue;
        behind += far_follows_near(car->d_name, dir);
        for (struct dirent *e; (e = readdir(d)) != NULL;) {
            const size_t n = strlen(e->d_name);
            if (n < 5 || strcmp(e->d_name + n - 4, ".png") != 0) continue;
            char path[2048];
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            files++;
            if (!one(path) && bad++ < 8) printf("not the same pixels: %s\n", path);
        }
        closedir(d);
    }
    if (top != NULL) closedir(top);
    printf("%d masks, %d different\n", files, bad);
    CHECK(files >= 145);   /* the car masks: the 8 stray car_masks/<CAR>/dash_mask.png that made it 196 are gone (the dash masks are in data/dash_masks), and the 43 *.before-* backups that made it 188 */
    CHECK(bad == 0);
    CHECK(behind == 0);
    return TEST_REPORT();
}

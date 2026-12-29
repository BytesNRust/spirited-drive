/* TNFS_WINDOW_MARKS (window_marks.h): a night race writes the windows and the matrix sign the code lights as green marks and their colour into the masks of a
 * track's boards, never over what is already painted there. Needs the CD (CY1); SKIP 77 without it. */
#include "formats/png.h"
#include "test.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *read_rgba(const char *path, int *w, int *h)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    static uint8_t file[1 << 20];
    const size_t n = fread(file, 1, sizeof file, f);
    fclose(f);
    PngImage img;
    if (png_read(file, n, &img) != PNG_OK) return NULL;
    if (img.indexed) {
        png_free(img.pixels);
        return NULL;
    }
    *w = (int)img.width, *h = (int)img.height;
    return img.pixels;
}

static int is(const uint8_t *t, int r, int g, int b, int a) { return t[0] == r && t[1] == g && t[2] == b && t[3] == a; }

int main(int argc, char **argv)
{
    if (argc < 4) return 2;
    const char *game = argv[1], *data = argv[2], *work = argv[3];
    char run[2000], path[800];
    snprintf(path, sizeof path, "%s/SIMDATA/ETRACKFM/CY1_001.FAM", data);
    FILE *cd = fopen(path, "rb");
    if (cd == NULL) return 77;
    fclose(cd);

    char race[1600];
    snprintf(race, sizeof race, "TNFS_NO_SEND=1 TNFS_WEATHER=clear TNFS_LIGHT_TIME=night TNFS_AUTOPILOT=1 TNFS_FRAMES=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy "
             "TNFS_PREF_DIR='%s/pref' TNFS_WINDOW_MARKS='%s/out' '%s' --data '%s' --user '%s/user' --drive CY1 --car 0 --racers 1 --screenshot '%s/a.ppm' > '%s/log' 2>&1",
             work, work, game, data, work, work, work);
    snprintf(run, sizeof run, "rm -rf '%s' && mkdir -p '%s/user' && printf 'profile=restomod\npsx_dir=\n' > '%s/user/port.cfg' && %s", work, work, work, race);
    CHECK_EQ_INT(system(run), 0);
    int w = 0, h = 0, cw = 0, ch = 0;
    snprintf(path, sizeof path, "%s/out/CY1/scenery_40.png", work);
    uint8_t *mask = read_rgba(path, &w, &h);
    snprintf(path, sizeof path, "%s/out/CY1/scenery_40_color.png", work);
    uint8_t *color = read_rgba(path, &cw, &ch);
    CHECK(mask != NULL && color != NULL);
    if (mask == NULL || color == NULL) return TEST_REPORT();
    CHECK_EQ_INT(w, 63);
    CHECK_EQ_INT(h, 63);
    CHECK_EQ_INT(cw, w);
    CHECK_EQ_INT(ch, h);
    int lit = 0, wrong = 0, first = -1;
    for (int i = 0; i < w * h; i++) {
        const int green = is(mask + 4 * i, 0, 255, 0, 255);
        lit += green;
        if (green && first < 0) first = i;
        wrong += green ? !is(color + 4 * i, 236, 190, 96, 255) : mask[4 * i + 3] != 0 || color[4 * i + 3] != 0;
    }
    CHECK(lit > 0 && lit < w * h / 2);
    CHECK_EQ_INT(wrong, 0);
    snprintf(path, sizeof path, "%s/out/CY1/scenery_07.png", work);   /* the matrix sign */
    int sw = 0, sh = 0;
    uint8_t *sign = read_rgba(path, &sw, &sh);
    CHECK(sign != NULL);

    /* a texel of the windows painted reflective by hand stays as it is, and gets no colour */
    uint8_t *painted = calloc((size_t)w * h, 4);
    CHECK(painted != NULL);
    if (painted == NULL || first < 0) return TEST_REPORT();
    memcpy(painted + 4 * first, (const uint8_t[]){ 255, 255, 255, 255 }, 4);
    uint8_t *png = NULL;
    size_t len = 0;
    CHECK(png_write_rgba(painted, (uint32_t)w, (uint32_t)h, &png, &len) == PNG_OK);
    snprintf(path, sizeof path, "%s/out/CY1/scenery_40.png", work);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL && fwrite(png, 1, len, f) == len);
    if (f != NULL) fclose(f);
    png_free(png);
    CHECK_EQ_INT(system(race), 0);
    uint8_t *mask2 = read_rgba(path, &w, &h);
    snprintf(path, sizeof path, "%s/out/CY1/scenery_40_color.png", work);
    uint8_t *color2 = read_rgba(path, &cw, &ch);
    CHECK(mask2 != NULL && color2 != NULL);
    if (mask2 != NULL && color2 != NULL) {
        CHECK(is(mask2 + 4 * first, 255, 255, 255, 255));
        CHECK_EQ_INT(color2[4 * first + 3], 0);
        int greens = 0;
        for (int i = 0; i < w * h; i++) greens += is(mask2 + 4 * i, 0, 255, 0, 255);
        CHECK_EQ_INT(greens, lit - 1);
    }
    png_free(mask), png_free(color), png_free(sign), png_free(mask2), png_free(color2), free(painted);
    return TEST_REPORT();
}

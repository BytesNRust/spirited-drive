#include "card_photo.h"

#include "formats/png.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CARD_PATH 4200

static int fail(char *why, size_t cap, const char *what, const char *detail)
{
    if (why != NULL && cap > 0) snprintf(why, cap, detail != NULL ? "%s: %s" : "%s", what, detail);
    return 0;
}

int card_photo_render(ModelScene *scene, const Orbit *o, const CarNightState *night, const uint8_t *backdrop, int scale, uint8_t *rgba)
{
    const int s = scale < 1 ? 1 : scale > 3 ? 3 : scale;
    const int w = CARD_PHOTO_W * s, h = CARD_PHOTO_H * s;
    uint8_t *big = s > 1 ? malloc((size_t)w * h * 4) : rgba;
    if (big == NULL) return 0;
    if (!model_scene_render(scene, o, w, h, night, big)) {
        if (big != rgba) free(big);
        return 0;
    }
    for (int y = 0; y < CARD_PHOTO_H; ++y)   /* each card pixel the mean of its s x s: the car where it is drawn (alpha 0 is the clear background), else the backdrop; the card is opaque */
        for (int x = 0; x < CARD_PHOTO_W; ++x) {
            const uint8_t *back = backdrop + 4 * ((size_t)y * CARD_PHOTO_W + x);
            unsigned sum[3] = { 0, 0, 0 };
            for (int j = 0; j < s; ++j)
                for (int i = 0; i < s; ++i) {
                    const uint8_t *from = big + 4 * ((size_t)(y * s + j) * w + x * s + i);
                    if (from[3] == 0) from = back;
                    for (int k = 0; k < 3; ++k) sum[k] += from[k];
                }
            uint8_t *px = rgba + 4 * ((size_t)y * CARD_PHOTO_W + x);   /* at s 1 the same pixel as read above */
            for (int k = 0; k < 3; ++k) px[k] = (uint8_t)((sum[k] + s * s / 2) / (s * s));
            px[3] = 255;
        }
    if (big != rgba) free(big);
    return 1;
}

int card_photo_exists(const char *piece)
{
    char path[CARD_PATH];
    struct stat st;
    return piece != NULL && snprintf(path, sizeof path, "%s/card.png", piece) < (int)sizeof path && stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

int card_photo_write(ModelScene *scene, const Orbit *o, const CarNightState *night, const uint8_t *backdrop, int scale, const char *piece, char *why, size_t why_cap)
{
    if (scene == NULL || o == NULL || backdrop == NULL || piece == NULL) return fail(why, why_cap, "there is no car picture to use", NULL);
    char path[CARD_PATH], tmp[CARD_PATH + 8];
    if (snprintf(path, sizeof path, "%s/card.png", piece) >= (int)sizeof path || snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp)
        return fail(why, why_cap, "the path is too long", piece);
    const size_t pixels = (size_t)CARD_PHOTO_W * CARD_PHOTO_H;
    uint8_t *rgba = malloc(pixels * 4);
    if (rgba == NULL) return fail(why, why_cap, "out of memory", NULL);
    if (!card_photo_render(scene, o, night, backdrop, scale, rgba)) {
        free(rgba);
        return fail(why, why_cap, "the car cannot be drawn at the card's size", NULL);
    }
    uint8_t *png = NULL;
    size_t len = 0;
    const PngResult r = png_write_rgba(rgba, CARD_PHOTO_W, CARD_PHOTO_H, &png, &len);
    free(rgba);
    if (r != PNG_OK) return fail(why, why_cap, "cannot make the picture", png_result_str(r));
    FILE *f = fopen(tmp, "wb");
    const int wrote = f != NULL && fwrite(png, 1, len, f) == len;
    const int closed = f == NULL || fclose(f) == 0;
    png_free(png);
    if (!wrote || !closed || rename(tmp, path) != 0) {
        const int err = errno;
        (void)unlink(tmp);
        return fail(why, why_cap, "cannot write card.png", strerror(err));
    }
    return 1;
}

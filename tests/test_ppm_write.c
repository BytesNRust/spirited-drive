/* The headless screenshots' PPM writers (game/viewer/ppm_write.c): the header, then each pixel through the palette its mask picks. */
#include "game/viewer/track_load.h"
#include "tests/test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 1500, H = 3, N = W * H, PALETTES = 7 };   /* wider than any row buffer a writer might keep */

static uint8_t pal[PALETTES][768];   /* rgb, world, half, lit, then two colour palettes */

static void palettes_fill(void)
{
    for (int p = 0; p < PALETTES; p++)
        for (int i = 0; i < 768; i++) pal[p][i] = (uint8_t)(i * 7 + p * 31 + 1);
}

/* The file's bytes after its header, NULL when the header is not `P6\n<w> <h>\n255\n` */
static uint8_t *body(const char *path, int w, int h, long *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    char head[64];
    snprintf(head, sizeof head, "P6\n%d %d\n255\n", w, h);
    const size_t n = strlen(head);
    char got[64] = { 0 };
    uint8_t *b = NULL;
    if (fread(got, 1, n, f) == n && memcmp(got, head, n) == 0) {
        b = malloc((size_t)w * (size_t)h * 3 + 16);
        *size = b != NULL ? (long)fread(b, 1, (size_t)w * (size_t)h * 3 + 16, f) : 0;
    }
    fclose(f);
    return b;
}

static void plain(const char *path, const uint8_t *px)
{
    CHECK(track_viewer_write_ppm(path, px, W, H, pal[0]));
    long size = 0;
    uint8_t *b = body(path, W, H, &size);
    CHECK(b != NULL);
    CHECK_EQ_INT(size, N * 3);
    int same = 1;
    for (int i = 0; b != NULL && i < N; i++) same &= memcmp(b + 3 * i, pal[0] + 3 * px[i], 3) == 0;
    CHECK(same);
    free(b);
}

/* The palette the split writer must use for mask `m` */
static const uint8_t *expected_palette(uint8_t m, const uint8_t *lit, int colours)
{
    if (m >= 4 && m - 4 < colours) return pal[4 + m - 4];
    if (m == 1) return pal[1];
    if (m == 2) return pal[2];
    if (m >= 3 && lit != NULL) return lit;
    return pal[0];
}

static void split(const char *path, const uint8_t *px, const uint8_t *mask, const uint8_t *lit)
{
    const int colours = 2;
    CHECK(track_viewer_write_ppm_split(path, px, W, H, pal[0], pal[1], pal[2], lit, mask, pal[4], colours));
    long size = 0;
    uint8_t *b = body(path, W, H, &size);
    CHECK(b != NULL);
    CHECK_EQ_INT(size, N * 3);
    int same = 1;
    for (int i = 0; b != NULL && i < N; i++) same &= memcmp(b + 3 * i, expected_palette(mask[i], lit, colours) + 3 * px[i], 3) == 0;
    CHECK(same);
    free(b);
}

static void invert(const void *ctx, uint32_t *px, int x, int y, int n)
{
    (void)ctx, (void)x, (void)y;
    for (int i = 0; i < n; i++) px[i] ^= 0x00ffffffu;
}

/* port (#417): the image's overlay blends its rectangle after the palette, past the right edge clipped, across the writer's chunks */
static void overlaid(const char *path, const uint8_t *px)
{
    const PlatformOverlay o = { 900, 1, W, 1, invert, NULL, NULL };
    const ViewerImage im = { .pixels = px, .rgb = pal[0], .width = W, .height = H, .overlay = &o };
    CHECK(track_viewer_write_ppm_image(path, &im));
    long size = 0;
    uint8_t *b = body(path, W, H, &size);
    CHECK(b != NULL);
    CHECK_EQ_INT(size, N * 3);
    int same = 1;
    for (int i = 0; b != NULL && i < N; i++) {
        const int under = i % W >= o.x && i / W == o.y;
        for (int c = 0; c < 3; c++) same &= b[3 * i + c] == (uint8_t)(pal[0][3 * px[i] + c] ^ (under ? 255 : 0));
    }
    CHECK(same);
    free(b);
}

int main(void)
{
    palettes_fill();
    static uint8_t px[N], mask[N];
    for (int i = 0; i < N; i++) px[i] = (uint8_t)(i * 13 + i / 7), mask[i] = (uint8_t)(i % 9);   /* masks 0..8: past the two colours, 6..8 take mask 3's */
    const char *path = "test_ppm_write.ppm";   /* in ctest's working directory, the build's */
    plain(path, px);
    overlaid(path, px);
    split(path, px, mask, pal[3]);
    split(path, px, mask, NULL);   /* no lit palette: mask 3 goes through rgb */
    CHECK(!track_viewer_write_ppm("no_such_dir/x.ppm", px, W, H, pal[0]));
    remove(path);
    return TEST_REPORT();
}

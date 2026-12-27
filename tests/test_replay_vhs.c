/* port (replay_vhs): the tape's picture and sound */
#include "game/viewer/replay_vhs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

enum { W = 640, H = 480 };

static void run(const PlatformOverlay *o, uint32_t *image)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x += 256) o->blend(o->ctx, image + y * W + x, x, y, W - x < 256 ? W - x : 256);
}

static void paint(uint32_t *image)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) image[y * W + x] = (x / 2) & 1 ? 0xffc02020u : 0xff2020c0u;   /* fine red and blue stripes */
}

static void one_green(const void *ctx, uint32_t *px, int x, int y, int n)
{
    (void)ctx;
    if (y == 100 && x == 0) for (int i = 0; i < n; i++) px[i] = 0xff00ff00u;
}

static int picture(void)
{
    static uint32_t plain[W * H], a[W * H], b[W * H];
    VhsPicture v;
    const PlatformOverlay under = { 0, 0, W, H, one_green, NULL };
    CHECK(vhs_picture(&v, VHS_OFF, 5, W, H, H, NULL) == NULL);
    CHECK(vhs_picture(&v, VHS_OFF, 5, W, H, H, &under) == &under);
    const PlatformOverlay *o = vhs_picture(&v, VHS_STRONG, 5, W, H, H, NULL);
    CHECK(o != NULL && o->x == 0 && o->y == 0 && o->w == W && o->h == H);
    paint(plain), paint(a), paint(b);
    run(o, a), run(o, b);
    CHECK(memcmp(a, b, sizeof a) == 0);            /* the same step, the same picture */
    CHECK(memcmp(a, plain, sizeof a) != 0);
    /* soft chroma: red and blue neighbours come out closer in red than they went in */
    const uint32_t p = a[200 * W + 320], q = a[200 * W + 322];
    CHECK(abs((int)((p >> 16) & 255) - (int)((q >> 16) & 255)) < 0xa0 / 2);
    /* scan lines: every other line darker */
    long even = 0, odd = 0;
    for (int x = 0; x < W; x++) even += (a[200 * W + x] >> 8) & 255, odd += (a[201 * W + x] >> 8) & 255;
    CHECK(odd < even);
    /* a later step moves the noise */
    paint(b);
    run(vhs_picture(&v, VHS_STRONG, 6, W, H, H, NULL), b);
    CHECK(memcmp(a, b, sizeof a) != 0);
    /* PLAY in the top left, the time under it: white letters on the dark stripes */
    int play = 0, time = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W / 3; x++)
            if (((a[y * W + x] >> 8) & 255) > 200) play += y >= H / 8 && y < H / 5, time += y >= H / 5 && y < H / 4;
    CHECK(play > 50 && time > 50);
    /* the overlay underneath runs first */
    paint(b);
    run(vhs_picture(&v, VHS_LIGHT, 5, W, H, H, &under), b);
    CHECK(((b[100 * W + 200] >> 8) & 255) > 120);
    return 0;
}

static long energy(const int16_t *f, int n)
{
    long e = 0;
    for (int i = 0; i < n; i++) e += labs((long)f[2 * i]);
    return e / n;
}

static int sound(void)
{
    enum { N = 4096 };
    static int16_t f[2 * N], g[2 * N];
    VhsSound s = { 0 };
    for (int i = 0; i < 2 * N; i++) f[i] = g[i] = (int16_t)((i / 2) & 1 ? 8000 : -8000);   /* the highest tone */
    vhs_sound(&s, VHS_OFF, f, N);
    CHECK(memcmp(f, g, sizeof f) == 0);
    vhs_sound(&s, VHS_LIGHT, f, N);
    CHECK(energy(f, N) < 6000);                    /* muffled */
    memset(f, 0, sizeof f);
    s = (VhsSound){ 0 };
    vhs_sound(&s, VHS_LIGHT, f, N);
    const long light = energy(f, N);
    memset(g, 0, sizeof g);
    s = (VhsSound){ 0 };
    vhs_sound(&s, VHS_STRONG, g, N);
    CHECK(light > 20 && energy(g, N) > light && energy(g, N) < 1500);   /* a light hiss over silence */
    return 0;
}

/* the recording on screen: a replay file, or the in-race replay seeking (2) or paused (4); not the race (1), not its end (3) */
static int shown(void)
{
    CHECK(vhs_replay_shown(1, 1));
    CHECK(vhs_replay_shown(0, 2) && vhs_replay_shown(0, 4));
    CHECK(!vhs_replay_shown(0, 0) && !vhs_replay_shown(0, 1) && !vhs_replay_shown(0, 3));
    return 0;
}

/* the replay's controls strip (its top row 448 of 480) is left as it is, what the overlay underneath draws there too */
static int strip(void)
{
    static uint32_t plain[W * H], a[W * H];
    VhsPicture v;
    const PlatformOverlay under = { 0, 0, W, H, one_green, NULL };
    CHECK(vhs_clear_from(480, 0) == 448 && vhs_clear_from(960, 0) == 896 && vhs_clear_from(200, 0) == 180);
    CHECK(vhs_clear_from(480, 1) == 480);                             /* the controls hidden: the whole picture */
    paint(plain), paint(a);
    run(vhs_picture(&v, VHS_STRONG, 5, W, H, 448, NULL), a);
    CHECK(memcmp(a + 448 * W, plain + 448 * W, 32 * W * sizeof *a) == 0);
    CHECK(memcmp(a + 447 * W, plain + 447 * W, W * sizeof *a) != 0);
    paint(a);
    run(vhs_picture(&v, VHS_LIGHT, 5, W, H, 100, &under), a);
    CHECK(a[100 * W + 200] == 0xff00ff00u);
    return 0;
}

/* red minus green in the middle of a plain reddish picture of `height` rows under the tape; line 200 of 480 is clear of the band and the letters */
static int chroma(int level, int height)
{
    static uint32_t row[W];
    VhsPicture v;
    const PlatformOverlay *o = vhs_picture(&v, level, 5, W, height, height, NULL);
    for (int x = 0; x < W; x++) row[x] = 0xff905050u;
    for (int x = 0; x < W; x += 256) o->blend(o->ctx, row + x, x, 200 * height / 480, W - x < 256 ? W - x : 256);
    return (int)((row[W / 2] >> 16) & 255) - (int)((row[W / 2] >> 8) & 255);
}

/* the colour is the same at every render scale: 1440 rows averages blocks of 12 and 24 pixels */
static int scales(void)
{
    for (int level = VHS_LIGHT; level <= VHS_STRONG; level++)
        for (int height = 960; height <= 1440; height += 480) CHECK(abs(chroma(level, height) - chroma(level, 480)) <= 2);
    return 0;
}

int main(void)
{
    return picture() || sound() || shown() || strip() || scales();
}

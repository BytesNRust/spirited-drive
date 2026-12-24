/* The sparks' picture (viewer/sparks_draw.h): a landing's burst lights up pixels of warm colours on its road row only, thin, never the transparent entry, and nothing once they are spent. */
#include "game/viewer/sparks_draw.h"
#include "tests/test.h"

#include <string.h>

enum { W = 320, H = 240 };

/* a straight camera for the test: x across, height up, the picture's middle at the burst */
static int to_screen(const int32_t place[3], int32_t camera[3], int32_t screen[2])
{
    camera[0] = place[0], camera[1] = place[1], camera[2] = place[2];
    screen[0] = W / 2 + (place[0] - (10 << 16)) / 4096;
    screen[1] = H / 2 - (place[1] - (2 << 16)) / 4096;
    return 1;
}

static int lit(const uint8_t *pixels, int *colours_ok)
{
    int n = 0;
    for (int i = 0; i < W * H; i++)
        if (pixels[i] != 0) {
            n++;
            if (pixels[i] < 1 || pixels[i] > 3) *colours_ok = 0;
        }
    return n;
}

int main(void)
{
    static Sparks sparks;
    static uint8_t pixels[W * H], palette[768];
    static const uint8_t WARM[3][3] = { { 255, 240, 170 }, { 250, 160, 40 }, { 170, 80, 20 } };
    memcpy(&palette[3], WARM, sizeof WARM);
    memcpy(&palette[255 * 3], WARM[0], 3);   /* the transparent entry holds the best white yellow: not to be picked */
    sparks_clear(&sparks);
    const SparksEmit e = { 0, 100, 7, 1, 40.0f, { 10.0f, 2.0f, 50.0f }, { 0, 1 }, { 1, 0 }, 0, 1.0f };
    const int made = sparks_emit(&sparks, &e);
    CHECK(made > 0);
    const QuadTarget target = { pixels, W, 0, 0, W, H };
    const SparksHost host = { &target, palette, to_screen, H };

    sparks_draw_frame(&host, &sparks, 104);
    sparks_draw_row(8);   /* another row: none of them */
    int ok = 1;
    CHECK_EQ_INT(lit(pixels, &ok), 0);
    sparks_draw_row(7);
    const int n = lit(pixels, &ok);
    CHECK(n > made / 2 && n < made * 12);   /* a few pixels each */
    CHECK(ok);

    memset(pixels, 0, sizeof pixels);
    sparks_draw_frame(&host, &sparks, 100 + SPARKS_TICKS_A_SECOND);
    sparks_draw_row(7);
    CHECK_EQ_INT(lit(pixels, &ok), 0);
    /* a long streak is a solid line: no gap between its pixels */
    sparks_clear(&sparks);
    sparks.p[0] = (Spark){ .x = 0.0f, .y = 2.0f, .z = 50.0f, .vx = 90.0f, .vy = 6.0f, .born = 200, .node = 7, .live = 1, .life = 30 };
    SparkLook look;
    CHECK(sparks_look(&sparks.p[0], 208, &look));
    const int wide = (int)((look.head[0] - look.tail[0]) * 16.0f);   /* the test camera: 16 pixels a metre */
    CHECK(wide > 16 && wide < 64);
    memset(pixels, 0, sizeof pixels);
    sparks_draw_frame(&host, &sparks, 208);
    sparks_draw_row(7);
    CHECK(lit(pixels, &ok) >= wide);
    return TEST_REPORT();
}

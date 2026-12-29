/* credits_pages_draw_item (game/frontend/credits_pages_draw.h): every line of our credits pages but the underlined headers casts the soft drop
 * shadow of the CD's own credits, names and small print alike. With the CD's font, on a plain canvas. Skipped without original/. */
#include "game/frontend/credits_pages_draw.h"
#include "game/sys/resource.h"
#include "game/sys/text.h"
#include "game/sys/video.h"
#include "test.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { W = 200, H = 70, BACK = 215 - 43, CX = 100, Y = 10, INK_BOTTOM = 21 /* graver18's capitals end at this row of the line */ };

static uint8_t canvas[W * H];
static uint8_t pal[768];

uint8_t *video_target(int *w, int *h)
{
    *w = W, *h = H;
    return canvas;
}
void video_get_palette(uint8_t out[768]) { memcpy(out, pal, sizeof pal); }

static void make_palette(void)
{
    int i = 0;
    for (int r = 0; r < 6; r++)
        for (int g = 0; g < 6; g++)
            for (int b = 0; b < 6; b++, i++) pal[3 * i] = (uint8_t)(r * 51), pal[3 * i + 1] = (uint8_t)(g * 51), pal[3 * i + 2] = (uint8_t)(b * 51);
    for (int k = 0; i < 256; i++, k++) pal[3 * i] = pal[3 * i + 1] = pal[3 * i + 2] = (uint8_t)(k * 6);
}

/* the pixels of row y that the drawing changed */
static int touched(int y)
{
    int n = 0;
    for (int x = 0; x < W; x++) n += canvas[y * W + x] != BACK;
    return n;
}

int main(void)
{
    char cd[512], probe[600];
    snprintf(cd, sizeof cd, "%s/original", TNFS_SOURCE_DIR);
    snprintf(probe, sizeof probe, "%s/FRONTEND/ART/FONTS/GRAVER18.FFN", cd);
    if (access(probe, R_OK) != 0) {
        printf("skip (no original/)\n");
        return TEST_REPORT();
    }
    resource_init(cd, 0);
    CHECK(text_init());
    make_palette();
    text_build_styles_from(pal);

    static const struct { CreditsKind kind; int num, den; } BODY[] = { { CREDITS_NAME, 4, 5 }, { CREDITS_NOTE, 3, 5 } };
    for (size_t k = 0; k < sizeof BODY / sizeof BODY[0]; k++) {
        const CreditsItem it = { "HORN", BODY[k].kind, CREDITS_CREAM, CX, Y };
        memset(canvas, BACK, sizeof canvas);
        credits_pages_draw_item(&it);
        int deep = 0;
        for (int y = Y + INK_BOTTOM * BODY[k].num / BODY[k].den + 4; y < H; y++) deep += touched(y);
        const int ink = Y + INK_BOTTOM * BODY[k].num / BODY[k].den;
        CHECK(touched(ink + 1) + touched(ink + 2) > 10);   /* the hard edge */
        CHECK_EQ_INT(deep, 0);   /* the soft shadow is too light to reach further under letters this thin */
    }
    return TEST_REPORT();
}

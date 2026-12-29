/* own_row_text_draw (game/frontend/own_row_text.h): a row of the port's own sub-menus casts the soft drop shadow of Options' rows and of the CD's
 * own sub-menus, and the next row, 21 px below as on Controls Setup, takes none of it away. With the CD's font, on a plain canvas. Skipped without
 * original/. */
#include "game/frontend/own_row_text.h"
#include "game/sys/resource.h"
#include "game/sys/text.h"
#include "game/sys/video.h"
#include "test.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { W = 200, H = 70, BACK = 215 - 43, X = 10, Y = 10, PITCH = 21, INK_BOTTOM = 21 /* graver18's capitals end at this row of the line */ };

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

    memset(canvas, BACK, sizeof canvas);
    own_row_text_draw(pal, TEXT_CREAM, "HORN", X, Y, 1, 1);
    int deep = 0;
    for (int y = Y + INK_BOTTOM + 3; y < H; y++) deep += touched(y);
    CHECK(touched(Y + INK_BOTTOM + 1) + touched(Y + INK_BOTTOM + 2) > 10);   /* the hard edge, rows +1 and +2 */
    CHECK_EQ_INT(deep, 0);   /* the soft one is so light that under letters this thin nothing reaches further */
    static uint8_t alone[W * H];
    memcpy(alone, canvas, sizeof canvas);

    own_row_text_draw(pal, TEXT_CREAM, "CAMERA", X, Y + PITCH, 1, 1);
    int lost = 0;
    for (size_t i = 0; i < sizeof canvas; i++) lost += alone[i] != BACK && canvas[i] == BACK;
    CHECK_EQ_INT(lost, 0);   /* the row below puts no background back over this one */

    /* a small explanatory line, at three quarters: the same shadow as the items */
    memset(canvas, BACK, sizeof canvas);
    own_row_text_draw(pal, TEXT_CREAM, "HORN", X, Y, 3, 4);
    deep = 0;
    for (int y = Y + INK_BOTTOM * 3 / 4 + 4; y < H; y++) deep += touched(y);
    CHECK(touched(Y + INK_BOTTOM * 3 / 4 + 1) + touched(Y + INK_BOTTOM * 3 / 4 + 2) > 10);
    CHECK_EQ_INT(deep, 0);
    return TEST_REPORT();
}

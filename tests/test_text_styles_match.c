/* text_styles_match (game/sys/text.h): whether the text styles were built from a palette, so a screen that draws its words before its fade
 * (the cards' badges in Control Central) builds them from its own palette instead of the previous screen's. */
#include "game/sys/text.h"
#include "test.h"

#include <stdint.h>
#include <string.h>

uint8_t *video_target(int *w, int *h)
{
    *w = *h = 0;
    return 0;
}
void video_get_palette(uint8_t out[768]) { memset(out, 0, 768); }

static void ramp(uint8_t pal[768], int step)
{
    for (int i = 0; i < 256; i++) pal[3 * i] = pal[3 * i + 1] = pal[3 * i + 2] = (uint8_t)(i * step / 4);
}

int main(void)
{
    uint8_t one[768], other[768];
    ramp(one, 4), ramp(other, 2);
    text_build_styles_from(one);
    CHECK(text_styles_match(one));
    CHECK(!text_styles_match(other));
    text_build_styles_from(other);
    CHECK(text_styles_match(other));
    CHECK(!text_styles_match(one));
    return TEST_REPORT();
}

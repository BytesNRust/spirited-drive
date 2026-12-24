/* port (2026-12-06): Control Central's card_overlay op (central.h, card_overlay.h): the gradient strip painted into the screen's picture over
 * the player's, the track's or a tournament's card just drawn, as high as the badge lines the card shows. The card's own title is not touched. */
#include "game/frontend/card_overlay.h"
#include "game/frontend/central.h"
#include "game/frontend/central_glue_private.h"
#include "game/frontend/ea_lib.h"
#include "game/sys/palette.h"
#include "game/sys/text.h"
#include "game/sys/track_registry.h"
#include "game/sys/video.h"

#include <stdint.h>

enum { STOCK_LAST_CAR = 11 };

/* the title the CD's picture carries: a stock car's or track's (an added piece's name is drawn where the stock ones stand) */
static int baked(int32_t kind, int32_t id) { return kind != CARD_OF_CUP && id >= 0 && (kind == CARD_OF_TRACK ? !track_registry_is_added(id) : id <= STOCK_LAST_CAR); }

void cg_card_sides(int32_t kind, int32_t id, int *left, int *right)
{
    *left = *right = 0;
    if (kind == CARD_OF_CAR) cg_car_card_sides(id, left, right);
    else if (kind == CARD_OF_TRACK) cg_track_card_sides(left, right);
    else if (kind == CARD_OF_CUP) cg_cup_card_sides(left, right);
}

const uint8_t *cg_card_palette(uint8_t scratch[768])
{
    int set = 0;
    for (int i = 0; i < 768 && !set; i++) set = cg_screen_palette[i] != 0;
    if (!set) {   /* a screen that never put one: the display's */
        video_get_palette(scratch);
        return scratch;
    }
    if (!text_styles_match(cg_screen_palette)) text_build_styles_from(cg_screen_palette);
    return cg_screen_palette;
}

int32_t cg_card_overlay(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h, int32_t kind, int32_t id)
{
    (void)ctx;
    int32_t pw = 0, ph = 0;
    uint8_t *const px = ea_picture_pixels(ea_screen(), &pw, &ph);
    if (px == NULL) return -1;
    uint8_t scratch[768];
    const uint8_t *const pal = cg_card_palette(scratch);
    int cap = CARD_CAP_H;
    /* the car cards' badges stand in one place on every card (2026-12-09): each picture's baked title differs by a few rows, which moved them */
    const int below = card_overlay_below_of(kind == CARD_OF_CAR, baked(kind, id), px, pw, ph, pal, x, y, w, h, &cap);
    int left = 0, right = 0;
    cg_card_sides(kind, id, &left, &right);
    card_overlay_paint(px, pw, ph, pal, palette_usable(), x, y, w, h, below, cap, left, right);
    return card_overlay_floor(y, h, below, cap);
}

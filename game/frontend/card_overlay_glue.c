/* port (owner 2026-12-06): Control Central's card_overlay op (central.h, card_overlay.h): the gradient strip painted into the screen's picture over
 * the player's or the track's card just drawn, as high as the badge lines the card shows. The card's own title is not touched. */
#include "game/frontend/card_overlay.h"
#include "game/frontend/central.h"
#include "game/frontend/central_glue_private.h"
#include "game/frontend/ea_lib.h"
#include "game/sys/palette.h"
#include "game/sys/track_registry.h"
#include "game/sys/video.h"

#include <stdint.h>

enum { STOCK_LAST_CAR = 11 };

/* the title the CD's picture carries: a stock car's or track's (an added piece's name is drawn where the stock ones stand) */
static int baked(int32_t kind, int32_t id) { return id >= 0 && (kind == CARD_OF_TRACK ? !track_registry_is_added(id) : id <= STOCK_LAST_CAR); }

void cg_card_sides(int32_t kind, int32_t id, int *left, int *right)
{
    *left = *right = 0;
    if (kind == CARD_OF_CAR) cg_car_card_sides(id, left, right);
    else if (kind == CARD_OF_TRACK) cg_track_card_sides(left, right);
}

int32_t cg_card_overlay(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h, int32_t kind, int32_t id)
{
    (void)ctx;
    int32_t pw = 0, ph = 0;
    uint8_t *const px = ea_picture_pixels(ea_screen(), &pw, &ph);
    if (px == NULL) return -1;
    uint8_t pal[768];
    video_get_palette(pal);
    const int fallback = card_overlay_below(kind == CARD_OF_CAR);
    int cap = CARD_CAP_H;
    const int below = baked(kind, id) ? card_overlay_find_below(px, pw, ph, pal, x, y, w, h, fallback, &cap) : fallback;
    int left = 0, right = 0;
    cg_card_sides(kind, id, &left, &right);
    card_overlay_paint(px, pw, ph, pal, palette_usable(), x, y, w, h, below, cap, left, right);
    return card_overlay_floor(y, h, below, cap);
}

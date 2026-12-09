/* port (owner 2026-12-05): Restomod's player car card's badges in Control Central, as the track card's words (card_marks.h): always all three (owner
 * 2026-12-09), in the small yellow text over the card's top left, "ABS: ON", "TC: OFF" (N/A when the car has none), and the colour: the colour
 * selector's own box (the showcase's SETUP panel: 20x12, a black outline, the colour inside, a gap of 6) and the colour's name after it. */
#include "game/frontend/card_marks.h"
#include "game/frontend/central_glue_private.h"
#include "game/frontend/gallery_layout.h"
#include "game/frontend/showcase_variants.h"
#include "game/race/car_paint.h"
#include "game/race/race_models.h"
#include "game/frontend/ea_lib.h"
#include "game/sys/palette.h"
#include "game/sys/text.h"


enum { LINE = 9, SETUP_OFF = 1, SETUP_NOT_OFFERED = 2 };   /* a line's height at half size and a pixel between; cg_setup_get_for's values */

/* a filled box on the screen's picture, both corners in (ea_frame draws only the outline) */
static void box_fill(void *ctx, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t rgb)
{
    (void)ctx;
    int32_t w = 0, h = 0;
    uint8_t *const px = ea_picture_pixels(ea_screen(), &w, &h);
    if (px == NULL) return;
    uint8_t scratch[768];
    const uint8_t index = (uint8_t)palette_nearest(cg_card_palette(scratch), palette_usable(), rgb >> 16 & 0xff, rgb >> 8 & 0xff, rgb & 0xff);
    for (int32_t y = y0 < 0 ? 0 : y0; y <= y1 && y < h; y++)
        for (int32_t x = x0 < 0 ? 0 : x0; x <= x1 && x < w; x++) px[y * w + x] = index;
}

/* the selector's box at (x, y): black outline, the chosen colour inside */
static void swatch(int model, int x, int y)
{
    box_fill(NULL, x, y, x + GL_SETUP_PREVIEW_W - 1, y + GL_SETUP_PREVIEW_H - 1, 0x000000);
    const CarVariantCanvas canvas = { NULL, box_fill, x + 1, y + 1, x + GL_SETUP_PREVIEW_W - 2, y + GL_SETUP_PREVIEW_H - 2 };
    if (car_variant_draw(showcase_variants, showcase_variant_count, model, &canvas)) return;
    const uint8_t *own = car_paint_default(model);   /* no colour on offer (Car colours off): the car's own */
    if (own != NULL) box_fill(NULL, canvas.x0, canvas.y0, canvas.x1, canvas.y1, own[0] << 16 | own[1] << 8 | own[2]);
}

/* owner 2026-12-09: the colour is always on the card, the car's own when none is chosen or on offer; only a car with neither a choice nor a colour of its own has none */
static int colour_shown(int model)
{
    return car_variant_choices(showcase_variants, showcase_variant_count, model) > 1 || car_paint_default(model) != NULL;
}

/* the row a badge line's text starts on so its letters' last row is `lines_below` lines above the lowest allowed one (owner 2026-12-06: the badges
 * stand CARD_MARK_GAP rows above the band, the gradient's last row `floor_row`) */
int cg_mark_line_y(int floor_row, int lines_below)
{
    int top = 0, bottom = 0;
    text_ink_scaled("H", 1, 2, &top, &bottom);
    return floor_row - CARD_MARK_GAP - bottom - lines_below * LINE;
}

/* the x a word's letters start on (`left`) or end on (`right`, the last column) */
int cg_mark_x_left(const char *word, int left)
{
    int first = 0, last = 0;
    return text_ink_x_scaled(word, 1, 2, &first, &last) ? left - first : left;
}
int cg_mark_x_right(const char *word, int right)
{
    int first = 0, last = 0;
    return text_ink_x_scaled(word, 1, 2, &first, &last) ? right - last : right - text_width_scaled(word, 1, 2);
}

static int name_width(const char *s) { return text_width_scaled(s, 1, 2); }

/* the badges now: the ABS and TC words (always both), and the colour chosen (0: the car's own) */
static int badges(int car, int *model, int *chosen, char words[2][CARD_WORD_SIZE])
{
    int transmission, abs, traction;
    cg_setup_get_for(car, &transmission, &abs, &traction);
    *model = (int)race_head_to_head_model((int16_t)car);
    *chosen = car_variant_current(showcase_variants, showcase_variant_count, *model);
    return car_card_words(abs, traction, words);
}

/* owner 2026-12-06 (round 5): the player's card has two rows, the colour's box and name taking both on the left, the words on the right; a side
 * with nothing to show has no gradient */
void cg_car_card_sides(int car, int *left, int *right)
{
    int model, chosen;
    char words[2][CARD_WORD_SIZE];
    *right = badges(car, &model, &chosen, words);
    *left = colour_shown(model) ? 2 : 0;
}

void cg_car_marks(void *ctx, int car, int32_t left, int32_t right, int32_t floor_row)
{
    (void)ctx;
    int model, chosen;
    char words[2][CARD_WORD_SIZE];
    const int count = badges(car, &model, &chosen, words);
    uint8_t scratch[768];
    (void)cg_card_palette(scratch);   /* the styles from the screen's palette: a card is drawn before the fade, after another screen's */
    text_select(TEXT_CREAM);   /* the card's cream, on the gradient */
    /* owner 2026-12-06: the colour's box and name on the left, ABS and TC in a column on the right (`right` is its last column) */
    int column = right + 1;   /* the column's left edge: the widest word's */
    for (int i = 0; i < count; i++) {
        const int x = cg_mark_x_right(words[i], right);
        text_draw_smooth(words[i], x, cg_mark_line_y(floor_row, count - 1 - i), 1, 2);
        if (x < column) column = x;
    }
    if (colour_shown(model)) {
        char name[CAR_CARD_NAME_MAX + 8];
        const int name_x = left + GL_SETUP_PREVIEW_W + GL_SETUP_CHOICE_GAP;
        car_card_colour_name(showcase_variant_name(model, chosen), column - GL_SETUP_CHOICE_GAP - name_x, name_width, name, sizeof name);
        int top = 0, bottom = 0;
        text_ink_scaled("H", 1, 2, &top, &bottom);
        const int rows_top = cg_mark_line_y(floor_row, 1) + top, rows_bottom = cg_mark_line_y(floor_row, 0) + bottom;   /* the two rows' ink */
        const int box_y = (rows_top + rows_bottom + 1 - GL_SETUP_PREVIEW_H) / 2;   /* the box in the middle of both */
        swatch(model, left, box_y);
        text_draw_smooth(name, name_x, box_y + (GL_SETUP_PREVIEW_H - (bottom - top + 1)) / 2 - top, 1, 2);
    }
}

#include "game/frontend/yes_no_box.h"
#include "game/sys/port_log.h"
#include <stdio.h>
#include <string.h>

enum {
    BOX_X = 0x96, BOX_Y = 0xbe, BOX_W = 0x154, BOX_H = 0x64, SHADE = 0x9000, RED = 0xff0000,
    TITLE_STYLE = 2, TITLE_Y = 0x14, LABEL_Y = 0x3c, OPTION_Y = 0xfa, YES = 0, NO = 1,
    SOUND_MOVE = 0x47, SOUND_SELECT = 0x48, BUTTON_RIGHT = 2,
    KEY_SPACE = 0x20, KEY_ENTER = 0xd, KEY_Y = 0x15, KEY_J = 0x24, KEY_N = 0x31, KEY_ESCAPE = 0x1b,
    KEY_LEFT = 0x4b00, KEY_RIGHT = 0x4d00
};

static const int16_t POINTER_Y[2] = { 260, 260 };  /* 00461f50 */

static const char *const ENGLISH[2] = { "Yes", "No" };   /* 004b181c / 004b1828 */
static const char *const GERMAN[2] = { "Ja", "Nein" };   /* 004b1818 / 004b1820 */

/* what a box asks: its two words, the keys of the letters that answer them (0: none), the option selected first, and where the
 * options stand on the screen: the words' left, the pointer sent to them and the sides the pointer is over them between */
typedef struct {
    const char *const *label;
    uint16_t letter[2];
    int start;
    int32_t x[2], pointer[2], left[2], right[2];
} Choice;

/* the pointer over an option: x in [x0, x1], y in [0xf5, 0x118] */
static int over(const DialogPointer *p, int32_t x0, int32_t x1)
{
    return p->x >= x0 && p->x <= x1 && p->y >= 0xf5 && p->y <= 0x118;
}

static void pointer_to(DialogPointer *p, const Choice *c, int option, const YesNoOps *ops)
{
    ops->pointer_warp(ops->ctx, c->pointer[option], POINTER_Y[option]);
    p->x = c->pointer[option], p->y = POINTER_Y[option];
    ops->pointer_mark(ops->ctx, p);
}

/* the box's picture on the screen, then the screen picture at its own place */
static void show(const MessageBannerInputs *in, int32_t picture, const YesNoOps *ops)
{
    const MessageBannerOps *d = ops->draw;
    ops->pointer_hide(ops->ctx);
    d->select(d->ctx, in->screen);
    d->blit(d->ctx, d->picture_shape(d->ctx, picture), BOX_X, BOX_Y);
    d->select_default(d->ctx);
    d->blit_own(d->ctx, d->picture_shape(d->ctx, in->screen));
    d->flip(d->ctx);
    ops->pointer_show(ops->ctx);
}

static void draw_box(const char *title, const Choice *c, const MessageBannerInputs *in, int32_t box, uint8_t *shade,
                     const YesNoOps *ops)
{
    const MessageBannerOps *d = ops->draw;
    d->select(d->ctx, box);
    d->shade_set(d->ctx, shade);
    static const int32_t corners[8] = { 0, 0, BOX_W - 1, 0, BOX_W - 1, BOX_H - 1, 0, BOX_H - 1 };
    d->shade_polygon(d->ctx, 4, corners);
    d->frame(d->ctx, 2, 2, BOX_W - 3, BOX_H - 3, d->colour(d->ctx, RED));
    d->frame(d->ctx, 3, 3, BOX_W - 4, BOX_H - 4, d->colour(d->ctx, RED));
    d->text_styles(d->ctx);
    d->text_select(d->ctx, TITLE_STYLE);
    const char *line_end = strchr(title, '\n');   /* port: a second line after a newline (the close's note on lost changes) */
    if (line_end == NULL) {
        d->text_centred(d->ctx, title, BOX_W / 2, TITLE_Y);
    } else {
        char first[0x80];
        snprintf(first, sizeof first, "%.*s", (int)(line_end - title), title);
        d->text_centred(d->ctx, first, BOX_W / 2, TITLE_Y - 8);
        d->text_centred(d->ctx, line_end + 1, BOX_W / 2, TITLE_Y + 14);
    }
    for (int option = YES; option <= NO; option++) {
        d->text_select(d->ctx, option == NO);
        ops->text_shadowed(ops->ctx, c->label[option], c->x[option] - BOX_X, LABEL_Y);
    }
    show(in, box, ops);
}

/* style 1 is the selection */
static void draw_options(const Choice *c, int selected, const YesNoOps *ops)
{
    const MessageBannerOps *d = ops->draw;
    ops->sound(ops->ctx, SOUND_MOVE);
    ops->pointer_hide(ops->ctx);
    for (int option = YES; option <= NO; option++) {
        d->text_select(d->ctx, option == selected);
        ops->text_boxed(ops->ctx, c->label[option], c->x[option], OPTION_Y);
    }
    ops->pointer_show(ops->ctx);
}

/* 00465f4c: the option answered, -1 for Escape and the right button */
static int choose(const char *title, const Choice *c, DialogPointer *p, const MessageBannerInputs *in, const YesNoOps *ops)
{
    const MessageBannerOps *d = ops->draw;
    int selected = c->start, redraw = 1, keys_armed = 0, buttons_armed = 0, result = -1, done = 0;
    const int32_t saved = d->picture_new(d->ctx, BOX_W, BOX_H, 0);
    const int32_t box = d->picture_new(d->ctx, BOX_W, BOX_H, 0);
    uint8_t shade[MESSAGE_BANNER_SHADE];
    d->shade_table(d->ctx, SHADE, SHADE, SHADE, in->palette, shade);
    ops->pointer_hide(ops->ctx);
    d->select(d->ctx, in->screen);
    d->grab(d->ctx, d->picture_shape(d->ctx, saved), BOX_X, BOX_Y);
    d->grab(d->ctx, d->picture_shape(d->ctx, box), BOX_X, BOX_Y);
    if (p->active) ops->pointer_buttons(ops->ctx, p);  /* its answer dropped */
    else pointer_to(p, c, c->start, ops);
    draw_box(title, c, in, box, shade, ops);
    while (ops->key(ops->ctx) != 0) {
        ops->music_service(ops->ctx);
        ops->pointer_buttons(ops->ctx, p);
    }
    ops->drain(ops->ctx);
    port_log("mark:yes_no\n");   /* port (test harness): the box reads keys from here (one sent before is drained) */
    do {
        if (over(p, c->left[YES], c->right[YES])) {
            if (selected != YES) redraw = 1, selected = YES;
        } else if (over(p, c->left[NO], c->right[NO]) && selected != NO) {
            selected = NO, redraw = 1;
        }
        if (redraw) {
            draw_options(c, selected, ops);
            redraw = 0;
        }
        if (p->active) p->buttons = (int16_t)ops->pointer_buttons(ops->ctx, p);
        if (!p->buttons) buttons_armed = 1;
        if (!p->active && (p->buttons || p->mark_x != p->x || p->mark_y != p->y)) p->active = 1;
        ops->music_service(ops->ctx);
        const uint16_t key = (uint16_t)ops->key(ops->ctx);
        if (key == KEY_SPACE || key == KEY_ENTER || (p->buttons && buttons_armed)) {
            ops->pointer_click(ops->ctx);
            if (keys_armed) {
                ops->sound(ops->ctx, SOUND_SELECT);
                if (p->buttons != BUTTON_RIGHT) result = selected;
                done = 1;
            }
        } else if (key != 0 && keys_armed) {
            if (key == c->letter[YES] || key == c->letter[NO] || key == KEY_ESCAPE) {
                ops->sound(ops->ctx, SOUND_SELECT);
                if (key != KEY_ESCAPE) result = key == c->letter[YES] ? YES : NO;
                done = 1;
            } else if (key == KEY_LEFT || key == KEY_RIGHT) {
                if (p->active) {
                    ops->pointer_poll(ops->ctx, p);
                    ops->pointer_hide(ops->ctx);
                    p->active = 0;
                }
                selected ^= 1;
                pointer_to(p, c, selected, ops);
                redraw = 1;
            }
            keys_armed = 0;
        } else if (key == 0) {
            keys_armed = 1;
        }
    } while (!done);
    show(in, saved, ops);
    d->picture_free(d->ctx, saved);
    d->picture_free(d->ctx, box);
    return result;
}

int yes_no_box(const char *title, int german, DialogPointer *p, const MessageBannerInputs *in, const YesNoOps *ops)
{
    const Choice c = { german ? GERMAN : ENGLISH, { german ? KEY_J : KEY_Y, KEY_N }, NO,
                       { 0xd2, 0x190 }, { 225, 420 } /* 00461f4c */, { 0xbe, 0x17c }, { 0x104, 0x1cc } };
    return choose(title, &c, p, in, ops) == YES;
}

int choice_box(const char *title, const char *const label[2], int start, DialogPointer *p, const MessageBannerInputs *in, const YesNoOps *ops)
{
    enum { MARGIN = 30, AROUND = 15 };   /* of the box's sides to the words; of the words to the pointer's sides */
    const MessageBannerOps *d = ops->draw;
    int32_t w[2];
    d->text_styles(d->ctx);
    for (int option = YES; option <= NO; option++) {
        d->text_select(d->ctx, option == NO);
        w[option] = d->text_width(d->ctx, label[option]);
    }
    const int32_t x0 = BOX_X + MARGIN, x1 = BOX_X + BOX_W - MARGIN - w[NO];
    const Choice c = { label, { 0, 0 }, start, { x0, x1 }, { x0 + w[YES] / 2, x1 + w[NO] / 2 }, { x0 - AROUND, x1 - AROUND },
                       { x0 + w[YES] + AROUND, x1 + w[NO] + AROUND } };
    return choose(title, &c, p, in, ops);
}

#include "game/frontend/yes_no_box.h"
#include "game/platform/platform.h"
#include "game/sys/port_log.h"

#include <stdio.h>

enum {
    BOX_X = 0x96, BOX_Y = 0xbe, BOX_W = 0x154, BOX_H = 0x64, SHADE = 0x9000, RED = 0xff0000,
    TITLE_STYLE = 2, TITLE_Y = 0x14, LABEL_Y = 0x3c, OPTION_Y = 0xfa, YES = 0, NO = 1,
    SOUND_MOVE = 0x47, SOUND_SELECT = 0x48, BUTTON_RIGHT = 2,
    KEY_SPACE = 0x20, KEY_ENTER = 0xd, KEY_Y = 0x15, KEY_J = 0x24, KEY_N = 0x31, KEY_ESCAPE = 0x1b,
    KEY_LEFT = 0x4b00, KEY_RIGHT = 0x4d00,
    /* port: choice_box_port's band under the words, the port's frame at its right end */
    FIELD_H = 0x1c, FIELD_TOP = BOX_H - 4, FIELD_RIGHT = BOX_W - 0x10, FIELD_PAD = 6, FIELD_Y = BOX_H - 1, FIELD_STYLE = 0, GREY = 0x808080,
    WORD_MARGIN = 0x14   /* port: a choice's word selects this far either side of it (the yes/no box's Yes from 0x14 before it) */
};

static const int16_t POINTER_X[2] = { 225, 420 };  /* 00461f4c */
static const int16_t POINTER_Y[2] = { 260, 260 };  /* 00461f50 */
static const int32_t LABEL_X[2] = { 0x3c, 0xfa };    /* in the box */

/* port: where a box's two words go. The yes/no box's are the original's; a choice's words are centred in their halves of the box, whatever their
 * length, and the pointer and the pointer's areas follow them */
typedef struct {
    int32_t x[2];         /* in the box */
    int32_t pointer_x[2]; /* on the screen */
    int32_t over[2][2];   /* on the screen: the pointer's x range that selects each */
} WordPlaces;

static WordPlaces word_places(const char *const label[2], int choosing, const MessageBannerOps *d)
{
    WordPlaces w = { { LABEL_X[0], LABEL_X[1] }, { POINTER_X[0], POINTER_X[1] }, { { 0xbe, 0x104 }, { 0x17c, 0x1cc } } };
    if (!choosing) return w;
    d->text_styles(d->ctx);
    d->text_select(d->ctx, 0);
    for (int option = 0; option < 2; option++) {
        const int32_t centre = BOX_W * (1 + 2 * option) / 4, width = d->text_width(d->ctx, label[option]);
        w.x[option] = centre - width / 2;
        w.pointer_x[option] = BOX_X + centre;
        w.over[option][0] = BOX_X + w.x[option] - WORD_MARGIN;
        w.over[option][1] = BOX_X + w.x[option] + width + WORD_MARGIN;
    }
    return w;
}

static const char *const YES_NO[2] = { "Yes", "No" };     /* 004b1818 / 004b1820 */
static const char *const JA_NEIN[2] = { "Ja", "Nein" };   /* 004b181c / 004b1828 */

/* the pointer over an option: x in [x0, x1], y in [0xf5, 0x118] */
static int over(const DialogPointer *p, int32_t x0, int32_t x1)
{
    return p->x >= x0 && p->x <= x1 && p->y >= 0xf5 && p->y <= 0x118;
}

static void pointer_to(DialogPointer *p, int option, const WordPlaces *w, const YesNoOps *ops)
{
    ops->pointer_warp(ops->ctx, w->pointer_x[option], POINTER_Y[option]);
    p->x = (int16_t)w->pointer_x[option], p->y = POINTER_Y[option];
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

/* port: the band under the words, shaded once more, and the port in a grey frame wide enough for any port */
static void draw_port(const ChoicePort *port, int32_t h, const YesNoOps *ops)
{
    const MessageBannerOps *d = ops->draw;
    const int32_t band[8] = { 4, FIELD_TOP, BOX_W - 5, FIELD_TOP, BOX_W - 5, h - 5, 4, h - 5 };
    d->shade_polygon(d->ctx, 4, band);
    char widest[32], line[32];
    snprintf(widest, sizeof widest, "%s 00000", port->label);
    snprintf(line, sizeof line, "%s %s", port->label, host_port_field_text(port->field));
    const int32_t x0 = FIELD_RIGHT - d->text_width(d->ctx, widest) - 2 * FIELD_PAD;
    d->frame(d->ctx, x0, FIELD_TOP + 3, FIELD_RIGHT, h - 9, d->colour(d->ctx, GREY));
    d->text_select(d->ctx, FIELD_STYLE);
    ops->text_shadowed(ops->ctx, line, x0 + FIELD_PAD, FIELD_Y);
}

static void draw_box(const char *title, const char *const label[2], const WordPlaces *w, const ChoicePort *port, const MessageBannerInputs *in,
                     int32_t box, uint8_t *shade, const YesNoOps *ops)
{
    const MessageBannerOps *d = ops->draw;
    const int32_t h = port != NULL ? BOX_H + FIELD_H : BOX_H;
    d->select(d->ctx, box);
    d->shade_set(d->ctx, shade);
    const int32_t corners[8] = { 0, 0, BOX_W - 1, 0, BOX_W - 1, h - 1, 0, h - 1 };
    d->shade_polygon(d->ctx, 4, corners);
    d->frame(d->ctx, 2, 2, BOX_W - 3, h - 3, d->colour(d->ctx, RED));
    d->frame(d->ctx, 3, 3, BOX_W - 4, h - 4, d->colour(d->ctx, RED));
    d->text_styles(d->ctx);
    d->text_select(d->ctx, TITLE_STYLE);
    d->text_centred(d->ctx, title, BOX_W / 2, TITLE_Y);
    for (int option = YES; option <= NO; option++) {
        d->text_select(d->ctx, option == NO);
        ops->text_shadowed(ops->ctx, label[option], w->x[option], LABEL_Y);
    }
    if (port != NULL) draw_port(port, h, ops);
    show(in, box, ops);
}

/* style 1 is the selection */
static void draw_options(const char *const label[2], const WordPlaces *w, int selected, int moved, const YesNoOps *ops)
{
    const MessageBannerOps *d = ops->draw;
    if (moved) ops->sound(ops->ctx, SOUND_MOVE);   /* port: not when the port's field was redrawn under them */
    ops->pointer_hide(ops->ctx);
    for (int option = YES; option <= NO; option++) {
        d->text_select(d->ctx, option == selected);
        ops->text_boxed(ops->ctx, label[option], BOX_X + w->x[option], OPTION_Y);   /* the yes/no box's: 0xd2, 0x190 (the original's, = BOX_X + LABEL_X) */
    }
    ops->pointer_show(ops->ctx);
}

/* port: the codes typed since the last frame into the port's field: 1 when it changed */
static int type_port(const ChoicePort *port, int *fresh, const YesNoOps *ops)
{
    int changed = 0;
    for (int32_t code; (code = port->typed(ops->ctx)) != 0;) {
        if (code >= '0' && code <= '9') {
            if (*fresh) host_port_field_clear(port->field);
            host_port_field_type(port->field, (int)code);
        } else if (code == PLATFORM_TEXT_BACKSPACE) {
            host_port_field_backspace(port->field);
        } else {
            continue;
        }
        *fresh = 0, changed = 1;
    }
    return changed;
}

/* 00465f4c; port: `choosing` is choice_box's: no letter answers, Escape and the right button give -1, Enter the option selected */
static int ask(const char *title, const char *const label[2], int german, int choosing, const ChoicePort *port, DialogPointer *p,
               const MessageBannerInputs *in, const YesNoOps *ops)
{
    const MessageBannerOps *d = ops->draw;
    int selected = choosing ? YES : NO, redraw = 1;   /* port: a choice starts on its first word, the yes/no box on No */
    int keys_armed = 0, buttons_armed = 0, result = 0, done = 0;
    const int32_t h = port != NULL ? BOX_H + FIELD_H : BOX_H;
    int fresh = 1;   /* port: the first digit replaces the port shown */
    const WordPlaces w = word_places(label, choosing, d);
    const int32_t saved = d->picture_new(d->ctx, BOX_W, h, 0);
    const int32_t box = d->picture_new(d->ctx, BOX_W, h, 0);
    uint8_t shade[MESSAGE_BANNER_SHADE];
    d->shade_table(d->ctx, SHADE, SHADE, SHADE, in->palette, shade);
    ops->pointer_hide(ops->ctx);
    d->select(d->ctx, in->screen);
    d->grab(d->ctx, d->picture_shape(d->ctx, saved), BOX_X, BOX_Y);
    d->grab(d->ctx, d->picture_shape(d->ctx, box), BOX_X, BOX_Y);
    if (p->active) ops->pointer_buttons(ops->ctx, p);  /* its answer dropped */
    else pointer_to(p, selected, &w, ops);
    draw_box(title, label, &w, port, in, box, shade, ops);
    while (ops->key(ops->ctx) != 0) {
        ops->music_service(ops->ctx);
        ops->pointer_buttons(ops->ctx, p);
    }
    if (port != NULL) while (port->typed(ops->ctx) != 0) {}
    ops->drain(ops->ctx);
    port_log("mark:yes_no\n");   /* port (test harness): the box reads keys from here (one sent before is drained) */
    do {
        if (over(p, w.over[YES][0], w.over[YES][1])) {
            if (selected != YES) redraw = 1, selected = YES;
        } else if (over(p, w.over[NO][0], w.over[NO][1]) && selected != NO) {
            selected = NO, redraw = 1;
        }
        if (redraw) {
            draw_options(label, &w, selected, redraw == 1, ops);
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
                if (choosing) result = p->buttons == BUTTON_RIGHT ? -1 : selected;
                else if (p->buttons != BUTTON_RIGHT && selected == YES) result = 1;
                done = 1;
            }
        } else if (key != 0 && keys_armed) {
            if (choosing && key == KEY_ESCAPE) {
                ops->sound(ops->ctx, SOUND_SELECT);
                result = -1, done = 1;
            } else if (choosing && key != KEY_LEFT && key != KEY_RIGHT) {
                /* port: no letter answers a choice */
            } else if ((key == KEY_Y && !german) || (key == KEY_J && german)) {
                ops->sound(ops->ctx, SOUND_SELECT);
                result = 1, done = 1;
            } else if (key == KEY_N || key == KEY_ESCAPE) {
                ops->sound(ops->ctx, SOUND_SELECT);
                done = 1;
            } else if (key == KEY_LEFT || key == KEY_RIGHT) {
                if (p->active) {
                    ops->pointer_poll(ops->ctx, p);
                    ops->pointer_hide(ops->ctx);
                    p->active = 0;
                }
                selected ^= 1;
                pointer_to(p, selected, &w, ops);
                redraw = 1;
            }
            keys_armed = 0;
        } else if (key == 0) {
            keys_armed = 1;
        }
        if (port != NULL && !done && type_port(port, &fresh, ops)) {
            const int moved = selected != NO;
            if (moved) {
                if (p->active) ops->pointer_poll(ops->ctx, p), ops->pointer_hide(ops->ctx), p->active = 0;
                selected = NO;
                pointer_to(p, selected, &w, ops);
            }
            d->select(d->ctx, box);
            d->blit(d->ctx, d->picture_shape(d->ctx, saved), 0, 0);
            draw_box(title, label, &w, port, in, box, shade, ops);
            redraw = moved ? 1 : 2;   /* the words again over the new box; the move's sound only when the selection moved */
        }
    } while (!done);
    show(in, saved, ops);
    d->picture_free(d->ctx, saved);
    d->picture_free(d->ctx, box);
    return result;
}

int yes_no_box(const char *title, int german, DialogPointer *p, const MessageBannerInputs *in, const YesNoOps *ops)
{
    return ask(title, german ? JA_NEIN : YES_NO, german, 0, NULL, p, in, ops);
}

int choice_box(const char *title, const char *const words[2], DialogPointer *p, const MessageBannerInputs *in, const YesNoOps *ops)
{
    return ask(title, words, 0, 1, NULL, p, in, ops);
}

int choice_box_port(const char *title, const char *const words[2], const ChoicePort *port, DialogPointer *p, const MessageBannerInputs *in,
                    const YesNoOps *ops)
{
    return ask(title, words, 0, 1, port, p, in, ops);
}

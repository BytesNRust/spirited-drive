#include "game/frontend/message_banner.h"

#include <string.h>

enum { BANNER_H = 0x3c, BANNER_Y = 0xd2, BANNER_TEXT_Y = 0x12, LINES_MAX = 4, LINE_CAP = 120 };

/* port: the text's lines (split at '\n'; a last newline ends the text, it does not start a line), at most LINES_MAX, each cut to LINE_CAP: how many */
static int split_lines(const char *text, char lines[LINES_MAX][LINE_CAP])
{
    int count = 0;
    for (const char *p = text; count < LINES_MAX && (count == 0 || *p != '\0');) {
        const char *end = strchr(p, '\n');
        size_t n = end != NULL ? (size_t)(end - p) : strlen(p);
        if (n >= LINE_CAP) n = LINE_CAP - 1;
        memcpy(lines[count], p, n);
        lines[count++][n] = '\0';
        if (end == NULL) break;
        p = end + 1;
    }
    return count;
}

/* port: the box's height and top for `count` lines: the exe's for one, and each line past it makes it MESSAGE_BANNER_LINE taller, on the same middle */
static int box_height(int count) { return BANNER_H + (count - 1) * MESSAGE_BANNER_LINE; }
static int box_top(int count) { return BANNER_Y - (count - 1) * MESSAGE_BANNER_LINE / 2; }

size_t message_banner_one_line(const char *text, char *out, size_t size)
{
    size_t n = 0;
    if (size == 0) return 0;
    for (; text[n] != '\0' && n + 1 < size; n++) out[n] = text[n] == '\n' ? ' ' : text[n];
    out[n] = '\0';
    return n;
}

/* 0046667c; port: with the lines of the text, one text call each (one line: the exe's box, unchanged) */
void message_banner_show(const char *text, const MessageBannerInputs *in, const MessageBannerOps *ops)
{
    enum { PAD = 0x14, CENTRE_X = 0x140, SHADE = 0x9000, RED = 0xff0000, STYLE = 2 };
    char lines[LINES_MAX][LINE_CAP];
    const int count = split_lines(text, lines);
    int32_t widest = 0;
    for (int i = 0; i < count; i++) {
        const int32_t each = ops->text_width(ops->ctx, lines[i]);
        if (each > widest) widest = each;
    }
    const int32_t w = (int16_t)(widest + PAD);
    const int32_t H = box_height(count), Y = box_top(count);
    const int32_t half = w / 2;
    const int32_t x = (int16_t)(CENTRE_X - half);
    const int32_t picture = ops->picture_new(ops->ctx, w, H, 0);
    uint8_t shade[MESSAGE_BANNER_SHADE];
    ops->shade_table(ops->ctx, SHADE, SHADE, SHADE, in->palette, shade);
    ops->select(ops->ctx, in->screen);
    ops->grab(ops->ctx, ops->picture_shape(ops->ctx, picture), x, Y);
    ops->select(ops->ctx, picture);
    ops->shade_set(ops->ctx, shade);
    const int32_t box[8] = { 0, 0, w - 1, 0, w - 1, H - 1, 0, H - 1 };
    ops->shade_polygon(ops->ctx, 4, box);
    ops->frame(ops->ctx, 2, 2, w - 3, H - 3, ops->colour(ops->ctx, RED));
    ops->frame(ops->ctx, 3, 3, w - 4, H - 4, ops->colour(ops->ctx, RED));
    ops->text_styles(ops->ctx);
    ops->text_select(ops->ctx, STYLE);
    for (int i = 0; i < count; i++) ops->text_centred(ops->ctx, lines[i], half, BANNER_TEXT_Y + i * MESSAGE_BANNER_LINE);
    ops->select(ops->ctx, in->screen);
    ops->blit(ops->ctx, ops->picture_shape(ops->ctx, picture), x, Y);
    ops->select_default(ops->ctx);
    ops->blit_own(ops->ctx, ops->picture_shape(ops->ctx, in->screen));
    ops->flip(ops->ctx);
    ops->picture_free(ops->ctx, picture);
}

/* 00467214 */
void message_banner_wait(const char *text, int32_t time, int32_t screen, int *pointer_active,
                         int *pointer_buttons, const MessageBannerWaitOps *ops)
{
    enum { W_EXE = 0x1b8, PAD = 0x14, CENTRE_X = 0x140, FOREVER = -1, SETTLE = 10 };
    char lines[LINES_MAX][LINE_CAP];
    const int count = split_lines(text, lines);
    /* port: the area the box covers is as tall as the box and as wide (the exe's width, when the box is not wider: a long line, as the
     * invitation's, made a box wider than the area, and its edges stayed on the screen when the banner went) */
    int32_t widest = 0;
    for (int i = 0; i < count; i++) {
        const int32_t each = ops->text_width(ops->ctx, lines[i]);
        if (each > widest) widest = each;
    }
    const int32_t box_w = (int16_t)(widest + PAD);
    const int32_t W = box_w > W_EXE ? box_w : W_EXE, X = (int16_t)(CENTRE_X - W / 2);
    const int32_t H = box_height(count), Y = box_top(count);
    ops->music_service(ops->ctx);
    const int32_t picture = ops->picture_new(ops->ctx, W, H, 0);
    ops->select(ops->ctx, screen);
    ops->grab(ops->ctx, ops->picture_shape(ops->ctx, picture), X, Y);
    ops->banner(ops->ctx, text);
    if (time != FOREVER) ops->deadline_set(ops->ctx, time);
    ops->select(ops->ctx, screen);
    ops->blit(ops->ctx, ops->picture_shape(ops->ctx, picture), X, Y);
    ops->picture_free(ops->ctx, picture);
    if (time == FOREVER) return;
    *pointer_buttons = 0;
    ops->pointer_show(ops->ctx);
    while (!ops->deadline_passed(ops->ctx) && !ops->key(ops->ctx) && *pointer_buttons == 0) {
        if ((int16_t)*pointer_active != 0) *pointer_buttons = (int16_t)ops->pointer_buttons(ops->ctx);
        ops->music_service(ops->ctx);
    }
    ops->deadline_set(ops->ctx, SETTLE);
    while (!ops->deadline_passed(ops->ctx)) ops->music_service(ops->ctx);
    ops->select_default(ops->ctx);
    ops->blit_own(ops->ctx, ops->picture_shape(ops->ctx, screen));
    ops->flip(ops->ctx);
    ops->select(ops->ctx, screen);
    ops->pointer_show(ops->ctx);
}

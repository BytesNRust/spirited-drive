/* The menus' question box (game/frontend/yes_no_box.h): the original's Yes and No, and the port's with its own two words. */
#include "game/frontend/yes_no_box.h"
#include "test.h"

#include <string.h>

enum { KEY_ENTER = 0xd, KEY_ESCAPE = 0x1b, KEY_Y = 0x15, KEY_N = 0x31, KEY_LEFT = 0x4b00, KEY_RIGHT = 0x4d00 };

static const int32_t *script;   /* the keys read, one a frame; 0 none. The first ends the drain */
static char words[256];
static int buttons;

static int32_t picture_new(void *ctx, int32_t w, int32_t h, int32_t flags) { (void)ctx, (void)w, (void)h, (void)flags; return 1; }
static int32_t picture_shape(void *ctx, int32_t p) { (void)ctx; return p; }
static void picture(void *ctx, int32_t p) { (void)ctx, (void)p; }
static void nothing(void *ctx) { (void)ctx; }
static void shaped(void *ctx, int32_t shape, int32_t x, int32_t y) { (void)ctx, (void)shape, (void)x, (void)y; }
static void table(void *ctx, int32_t r, int32_t g, int32_t b, const uint8_t *palette, uint8_t *shade) { (void)ctx, (void)r, (void)g, (void)b, (void)palette, (void)shade; }
static void shade_set(void *ctx, uint8_t *shade) { (void)ctx, (void)shade; }
static void polygon(void *ctx, int32_t n, const int32_t *xy) { (void)ctx, (void)n, (void)xy; }
static void frame(void *ctx, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t colour) { (void)ctx, (void)x0, (void)y0, (void)x1, (void)y1, (void)colour; }
static int32_t colour(void *ctx, int32_t rgb) { (void)ctx; return rgb; }
static void centred(void *ctx, const char *text, int32_t x, int32_t y) { (void)ctx, (void)text, (void)x, (void)y; }
static int32_t width(void *ctx, const char *text) { (void)ctx; return (int32_t)strlen(text) * 14; }
static int32_t left_edge, right_edge;   /* of the words drawn on the screen */
static void boxed(void *ctx, const char *text, int32_t x, int32_t y)
{
    (void)y;
    if (x < left_edge) left_edge = x;
    if (x + width(ctx, text) > right_edge) right_edge = x + width(ctx, text);
}
static void word(void *ctx, const char *text, int32_t x, int32_t y)
{
    (void)ctx, (void)x, (void)y;
    strncat(words, text, sizeof words - strlen(words) - 1);
    strncat(words, " ", sizeof words - strlen(words) - 1);
}
static void poll_pointer(void *ctx, DialogPointer *p) { (void)ctx, (void)p; }
static int32_t pointer_buttons(void *ctx, DialogPointer *p) { (void)ctx, (void)p; return buttons; }
static void warp(void *ctx, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; }
static void mark(void *ctx, DialogPointer *p) { (void)ctx; p->mark_x = p->x, p->mark_y = p->y; }
static int32_t key(void *ctx) { (void)ctx; return *script++; }

static const MessageBannerOps DRAW = {
    .picture_new = picture_new, .picture_shape = picture_shape, .picture_free = picture, .select = picture, .select_default = nothing,
    .grab = shaped, .blit = shaped, .blit_own = picture, .flip = nothing, .shade_table = table, .shade_set = shade_set, .shade_polygon = polygon,
    .frame = frame, .colour = colour, .text_styles = nothing, .text_select = picture, .text_centred = centred, .text_width = width };
static const YesNoOps OPS = { &DRAW, word, boxed, nothing, poll_pointer, nothing, pointer_buttons, nothing, warp, mark, key, nothing, picture, nothing, NULL };

static int choice(int start, const int32_t *keys)
{
    static const char *const LABEL[2] = { "Continue", "Start again" };
    const MessageBannerInputs in = { 0 };
    DialogPointer p = { 0 };
    script = keys, words[0] = '\0', left_edge = 640, right_edge = 0;
    return choice_box("Tournament in progress:\nrace 2 of 3", LABEL, start, &p, &in, &OPS);
}

static int yes_no(int german, const int32_t *keys)
{
    const MessageBannerInputs in = { 0 };
    DialogPointer p = { 0 };
    script = keys, words[0] = '\0';
    return yes_no_box("Sure ?", german, &p, &in, &OPS);
}

int main(void)
{
    static const int32_t enter[] = { 0, 0, KEY_ENTER }, escape[] = { 0, 0, KEY_ESCAPE }, left[] = { 0, 0, KEY_LEFT, 0, KEY_ENTER };
    static const int32_t right[] = { 0, 0, KEY_RIGHT, 0, KEY_ENTER }, n_then[] = { 0, 0, KEY_N, 0, KEY_ENTER }, y[] = { 0, 0, KEY_Y }, n[] = { 0, 0, KEY_N };
    CHECK_EQ_INT(choice(0, enter), 0);
    CHECK(strstr(words, "Continue ") != NULL && strstr(words, "Start again ") != NULL && strstr(words, "Yes") == NULL);
    CHECK_EQ_INT(choice(1, enter), 1);
    CHECK_EQ_INT(choice(0, right), 1);
    CHECK_EQ_INT(choice(1, left), 0);
    CHECK_EQ_INT(choice(0, escape), -1);
    CHECK_EQ_INT(choice(1, escape), -1);
    CHECK_EQ_INT(choice(0, n_then), 0);   /* no letter answers it */
    /* both words stand inside the box (150 to 489), as far from its left side as from its right */
    CHECK(left_edge > 150 + 4 && right_edge < 489 - 4);
    CHECK_EQ_INT(left_edge - 150, 490 - right_edge);
    /* the original's: No first, Escape is No, the letters answer */
    CHECK_EQ_INT(yes_no(0, enter), 0);
    CHECK(strstr(words, "Yes ") != NULL && strstr(words, "No ") != NULL);
    CHECK_EQ_INT(yes_no(0, left), 1);
    CHECK_EQ_INT(yes_no(0, escape), 0);
    CHECK_EQ_INT(yes_no(0, y), 1);
    CHECK_EQ_INT(yes_no(0, n), 0);
    CHECK_EQ_INT(yes_no(1, enter), 0);
    CHECK(strstr(words, "Ja ") != NULL && strstr(words, "Nein ") != NULL);
    return TEST_REPORT();
}

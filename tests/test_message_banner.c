/* The menus' message banner (game/frontend/message_banner.c): a one-line text gives the exe's box exactly (60 high at y 210, the text at y 18),
 * a text of several lines (split at '\n') a taller one, still centred on the same line, one text call per line. */
#include "game/frontend/message_banner.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

enum { MAX_TEXTS = 8 };

typedef struct {
    int new_w, new_h, grabs, grab_x, grab_y, blit_x, blit_y, texts;
    char text[MAX_TEXTS][80];
    int text_cx[MAX_TEXTS], text_y[MAX_TEXTS];
    int frames, polygon_h, widths;
} Seen;

static int32_t fake_width(void *ctx, const char *text) { ((Seen *)ctx)->widths++; return (int32_t)strlen(text) * 10; }
static int32_t fake_new(void *ctx, int32_t w, int32_t h, int32_t flags)
{
    Seen *s = ctx;
    (void)flags;
    s->new_w = w, s->new_h = h;
    return 7;
}
static int32_t fake_shape(void *ctx, int32_t picture) { (void)ctx; return picture; }
static void fake_shade_table(void *ctx, int32_t r, int32_t g, int32_t b, const uint8_t *pal, uint8_t *table) { (void)ctx, (void)r, (void)g, (void)b, (void)pal, (void)table; }
static void fake_select(void *ctx, int32_t picture) { (void)ctx, (void)picture; }
static void fake_default(void *ctx) { (void)ctx; }
static void fake_grab(void *ctx, int32_t shape, int32_t x, int32_t y)
{
    Seen *s = ctx;
    (void)shape;
    s->grabs++, s->grab_x = x, s->grab_y = y;
}
static void fake_shade_set(void *ctx, uint8_t *table) { (void)ctx, (void)table; }
static void fake_polygon(void *ctx, int32_t count, const int32_t *xy)
{
    (void)count;
    ((Seen *)ctx)->polygon_h = xy[5] + 1;   /* the box's bottom edge */
}
static int32_t fake_colour(void *ctx, int32_t rgb) { (void)ctx; return rgb; }
static void fake_frame(void *ctx, int32_t a, int32_t b, int32_t c, int32_t d, int32_t colour) { (void)ctx, (void)a, (void)b, (void)c, (void)d, (void)colour; }
static void fake_styles(void *ctx) { (void)ctx; }
static void fake_text_select(void *ctx, int32_t style) { (void)ctx, (void)style; }
static void fake_text(void *ctx, const char *text, int32_t cx, int32_t y)
{
    Seen *s = ctx;
    if (s->texts < MAX_TEXTS) {
        snprintf(s->text[s->texts], sizeof s->text[0], "%s", text);
        s->text_cx[s->texts] = cx, s->text_y[s->texts] = y;
    }
    s->texts++;
}
static void fake_blit(void *ctx, int32_t shape, int32_t x, int32_t y)
{
    Seen *s = ctx;
    (void)shape;
    s->blit_x = x, s->blit_y = y;
}
static void fake_blit_own(void *ctx, int32_t shape) { (void)ctx, (void)shape; }
static void fake_flip(void *ctx) { ((Seen *)ctx)->frames++; }
static void fake_free(void *ctx, int32_t picture) { (void)ctx, (void)picture; }

static void show(Seen *s, const char *text)
{
    static const uint8_t palette[768];
    const MessageBannerOps ops = { fake_width, fake_new, fake_shape, fake_shade_table, fake_select, fake_default, fake_grab, fake_shade_set,
                                   fake_polygon, fake_colour, fake_frame, fake_styles, fake_text_select, fake_text, fake_blit, fake_blit_own,
                                   fake_flip, fake_free, s };
    const MessageBannerInputs in = { 1, palette };
    memset(s, 0, sizeof *s);
    message_banner_show(text, &in, &ops);
}

/* the exe's numbers (0046667c): a picture as wide as the text plus 0x14 and 0x3c high, centred on 0x140, at y 0xd2, the text centred at y 0x12 */
static void test_one_line_is_the_exes_box(void)
{
    Seen s;
    show(&s, "Connection Terminated");
    const int w = (int)strlen("Connection Terminated") * 10 + 0x14;
    CHECK_EQ_INT(s.new_w, w);
    CHECK_EQ_INT(s.new_h, 0x3c);
    CHECK_EQ_INT(s.grab_x, 0x140 - w / 2);
    CHECK_EQ_INT(s.grab_y, 0xd2);
    CHECK_EQ_INT(s.blit_x, 0x140 - w / 2);
    CHECK_EQ_INT(s.blit_y, 0xd2);
    CHECK_EQ_INT(s.polygon_h, 0x3c);
    CHECK_EQ_INT(s.texts, 1);
    CHECK(strcmp(s.text[0], "Connection Terminated") == 0);
    CHECK_EQ_INT(s.text_cx[0], w / 2);
    CHECK_EQ_INT(s.text_y[0], 0x12);
    CHECK_EQ_INT(s.frames, 1);
}

static void test_two_lines_are_a_taller_box_on_the_same_centre(void)
{
    Seen s;
    show(&s, "Host's mode: Stock '96.\nYours returns when you leave.");
    const int w = (int)strlen("Yours returns when you leave.") * 10 + 0x14;   /* the longer line */
    const int extra = MESSAGE_BANNER_LINE;
    CHECK_EQ_INT(s.new_w, w);
    CHECK_EQ_INT(s.new_h, 0x3c + extra);
    CHECK_EQ_INT(s.grab_y, 0xd2 - extra / 2);   /* the box grows both ways: its middle stays where the one line's was */
    CHECK_EQ_INT(s.blit_y, 0xd2 - extra / 2);
    CHECK_EQ_INT(s.polygon_h, 0x3c + extra);
    CHECK_EQ_INT(s.texts, 2);
    CHECK(strcmp(s.text[0], "Host's mode: Stock '96.") == 0);
    CHECK(strcmp(s.text[1], "Yours returns when you leave.") == 0);
    CHECK_EQ_INT(s.text_cx[0], w / 2);
    CHECK_EQ_INT(s.text_cx[1], w / 2);
    CHECK_EQ_INT(s.text_y[0], 0x12);
    CHECK_EQ_INT(s.text_y[1], 0x12 + extra);
    CHECK((0xd2 - extra / 2) + (0x3c + extra) <= 480);   /* on the screen */
}

/* a trailing newline or an empty text is still one line: no taller box */
static void test_edges(void)
{
    Seen s;
    show(&s, "One line\n");
    CHECK_EQ_INT(s.new_h, 0x3c);
    CHECK_EQ_INT(s.texts, 1);
    show(&s, "");
    CHECK_EQ_INT(s.new_h, 0x3c);
}

/* the wait: it grabs and gives back the area the box covers, so a taller box needs the taller area, and a wider one the wider (the invitation's
 * line made a box wider than the exe's 0x1b8: its edges stayed on the screen after the banner went) */
typedef struct { int new_w, new_h, grab_x, grab_y, blit_x, blit_y, shown_h; const char *shown; } WaitSeen;
static void w_service(void *ctx) { (void)ctx; }
static int32_t w_new(void *ctx, int32_t w, int32_t h, int32_t flags) { (void)flags; ((WaitSeen *)ctx)->new_w = w, ((WaitSeen *)ctx)->new_h = h; return 3; }
static int32_t w_shape(void *ctx, int32_t p) { (void)ctx; return p; }
static void w_select(void *ctx, int32_t p) { (void)ctx, (void)p; }
static void w_grab(void *ctx, int32_t shape, int32_t x, int32_t y) { (void)shape; ((WaitSeen *)ctx)->grab_x = x, ((WaitSeen *)ctx)->grab_y = y; }
static void w_banner(void *ctx, const char *text) { ((WaitSeen *)ctx)->shown = text; }
static void w_deadline(void *ctx, int32_t t) { (void)ctx, (void)t; }
static void w_blit(void *ctx, int32_t shape, int32_t x, int32_t y) { (void)shape; ((WaitSeen *)ctx)->blit_x = x, ((WaitSeen *)ctx)->blit_y = y; }
static void w_free(void *ctx, int32_t p) { (void)ctx, (void)p; }
static void w_show(void *ctx) { (void)ctx; }
static int32_t w_width(void *ctx, const char *text) { (void)ctx; return (int32_t)strlen(text) * 10; }
static int32_t w_never(void *ctx) { (void)ctx; return 0; }
static void w_default(void *ctx) { (void)ctx; }
static void w_own(void *ctx, int32_t shape) { (void)ctx, (void)shape; }
static void w_flip(void *ctx) { (void)ctx; }

static void test_wait_covers_the_taller_box(void)
{
    WaitSeen s;
    int active = 0, held = 0;
    const MessageBannerWaitOps ops = { w_service, w_new, w_shape, w_select, w_grab, w_banner, w_deadline, w_blit, w_free, w_show, w_never, w_never,
                                       w_never, w_default, w_own, w_flip, w_width, &s };
    memset(&s, 0, sizeof s);
    message_banner_wait("Connection Terminated", -1, 1, &active, &held, &ops);
    CHECK_EQ_INT(s.new_h, 0x3c);
    CHECK_EQ_INT(s.grab_y, 0xd2);
    CHECK_EQ_INT(s.blit_y, 0xd2);
    memset(&s, 0, sizeof s);
    message_banner_wait("Host's mode: Stock '96.\nYours returns when you leave.", -1, 1, &active, &held, &ops);
    CHECK_EQ_INT(s.new_h, 0x3c + MESSAGE_BANNER_LINE);
    CHECK_EQ_INT(s.grab_y, 0xd2 - MESSAGE_BANNER_LINE / 2);
    CHECK_EQ_INT(s.blit_y, 0xd2 - MESSAGE_BANNER_LINE / 2);
    CHECK(s.shown != NULL && strchr(s.shown, '\n') != NULL);   /* the text goes to the box whole */
    /* a box as wide as the exe's area or narrower: the exe's area (0x1b8 at 0x64) */
    memset(&s, 0, sizeof s);
    message_banner_wait("Connection Terminated", -1, 1, &active, &held, &ops);
    CHECK_EQ_INT(s.new_w, 0x1b8);
    CHECK_EQ_INT(s.grab_x, 0x64);
    CHECK_EQ_INT(s.blit_x, 0x64);
}

/* a line wider than the exe's area (fake text: 10 a letter): the area is as wide as the box (the text plus 0x14), centred on 0x140, grabbed and given back alike */
static void test_wait_covers_the_wider_box(void)
{
    WaitSeen s;
    int active = 0, held = 0;
    const MessageBannerWaitOps ops = { w_service, w_new, w_shape, w_select, w_grab, w_banner, w_deadline, w_blit, w_free, w_show, w_never, w_never,
                                       w_never, w_default, w_own, w_flip, w_width, &s };
    memset(&s, 0, sizeof s);
    message_banner_wait("192.168.50.141:9496#1A5N-N4BR-TNP0-KA0P\nCopied.", -1, 1, &active, &held, &ops);   /* 39 letters: 390 + 20 = 410 < 440: not wider yet */
    CHECK_EQ_INT(s.new_w, 0x1b8);
    memset(&s, 0, sizeof s);
    message_banner_wait("192.168.50.141:9496#1A5N-N4BR-TNP0-KA0P and then some more words", -1, 1, &active, &held, &ops);   /* 64 letters: 640 + 20 */
    CHECK_EQ_INT(s.new_w, 660);
    CHECK_EQ_INT(s.grab_x, 0x140 - 660 / 2);
    CHECK_EQ_INT(s.blit_x, s.grab_x);
}

/* the log's marks are one line: a newline would end the mark and a walk would never find the rest */
static void test_one_line_for_the_log(void)
{
    char out[64];
    CHECK_EQ_INT((int)message_banner_one_line("Host's mode: Stock '96.\nYours returns when you leave.", out, sizeof out), 53);
    CHECK(strcmp(out, "Host's mode: Stock '96. Yours returns when you leave.") == 0);
    CHECK_EQ_INT((int)message_banner_one_line("a\nb", out, 3), 2);   /* cut to the room: room for the end */
    CHECK(strcmp(out, "a ") == 0);
    CHECK_EQ_INT((int)message_banner_one_line("x", out, 0), 0);
}

int main(void)
{
    test_one_line_is_the_exes_box();
    test_two_lines_are_a_taller_box_on_the_same_centre();
    test_edges();
    test_wait_covers_the_taller_box();
    test_wait_covers_the_wider_box();
    test_one_line_for_the_log();
    return TEST_REPORT();
}

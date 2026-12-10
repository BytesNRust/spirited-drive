/* The address dialog (game/frontend/addr_box.c): a typed or pasted line taken as an address, a bad one kept with its banner, an empty one
 * forgetting the saved address, Escape leaving, and a long line scrolled inside the field. */
#include "game/frontend/addr_box.h"
#include "game/frontend/pad_keyboard_input.h"
#include "game/platform/platform.h"

#include "tests/test.h"

#include <stdio.h>
#include <string.h>

enum { EVENTS = 400, DRAWN = 16 };

static uint32_t events[EVENTS];
static int event_count, event_at, shows, closes, waits;
static char clip[1200];
static char drawn[DRAWN][300];   /* the texts of the frame being drawn, and of the last one shown */
static int drawn_count;
static char shown[DRAWN][300];
static int shown_count;
static int drawn_style[DRAWN], frames_lit[DRAWN], frame_count;   /* the style of each text, the lit code of each frame, of the last frame drawn */

static void backdrop(void *c, int32_t p) { (void)c, (void)p; drawn_count = frame_count = 0; }
static void panel(void *c, int32_t a, int32_t b, int32_t d, int32_t e) { (void)c, (void)a, (void)b, (void)d, (void)e; }
static void frame(void *c, int32_t a, int32_t b, int32_t d, int32_t e, int32_t l)
{
    (void)c, (void)a, (void)b, (void)d, (void)e;
    if (frame_count < DRAWN) frames_lit[frame_count++] = l;
}
static void text(void *c, int32_t style, const char *t, int32_t x, int32_t y, int32_t n, int32_t d)
{
    (void)c, (void)x, (void)y, (void)n, (void)d;
    if (drawn_count < DRAWN) drawn_style[drawn_count] = style, snprintf(drawn[drawn_count++], sizeof drawn[0], "%s", t);
}
static int32_t text_width(void *c, const char *t, int32_t n, int32_t d) { (void)c; return (int32_t)strlen(t) * 8 * n / d; }
static void show(void *c)
{
    (void)c;
    shows++;
    shown_count = drawn_count;
    memcpy(shown, drawn, sizeof shown);
}
static void wait(void *c) { (void)c; waits++; CHECK(waits < 5000); }
static void close_it(void *c) { (void)c; closes++; }
/* one code a frame, as a player types: the dialog draws between them */
static uint32_t next(void *c)
{
    static int rest;
    (void)c;
    if (rest) return rest = 0, 0;
    rest = 1;
    return event_at < event_count ? events[event_at++] : (uint32_t)PLATFORM_TEXT_ESCAPE;
}
static size_t clipboard(void *c, char *out, size_t n)
{
    (void)c;
    snprintf(out, n, "%s", clip);
    return strlen(out);
}

static const ContentDialogOps DRAW = { backdrop, panel, frame, text, text_width, NULL, show, NULL, NULL, wait, close_it, NULL };
static const AddrBoxOps OPS = { &DRAW, next, clipboard, "Join by address",
                                "Not an address: use IP or IP:PORT.", "No clipboard here.", NULL, NULL, NULL, PADKB_ADDRESS };

static void reset(void)
{
    event_count = event_at = shows = closes = waits = drawn_count = shown_count = 0;
    clip[0] = 0;
}

static void type(const char *s)
{
    for (; *s; s++) events[event_count++] = (uint32_t)(unsigned char)*s;
}
static void key(uint32_t k) { events[event_count++] = k; }

static int on_screen(const char *needle)
{
    for (int i = 0; i < shown_count; i++)
        if (strstr(shown[i], needle) != NULL) return 1;
    return 0;
}

/* the style a line was last drawn in: -1 when no drawn line has `needle` */
static int style_of(const char *needle)
{
    int style = -1;
    for (int i = 0; i < drawn_count; i++)
        if (strstr(drawn[i], needle) != NULL) style = drawn_style[i];
    return style;
}

static void test_typed(void)
{
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    type("10.0.0.5");
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 1);
    CHECK(strcmp(out, "10.0.0.5:9495") == 0);
    CHECK_EQ_INT(closes, 1);
    CHECK(shows > 0);
}

/* the look of the name box: one red frame, the title in the red style, the typed text yellow with an underscore, no field box, no bar */
static void test_looks_like_the_name_box(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    type("10.0.0.5:4000abc");
    key(PLATFORM_TEXT_ENTER);
    key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 0);
    CHECK_EQ_INT(frame_count, 1);
    CHECK_EQ_INT(frames_lit[0], DIALOG_RED_FRAME);
    CHECK(strcmp(drawn[0], "Join by address") == 0);
    CHECK_EQ_INT(drawn_style[0], DIALOG_RED | DIALOG_PLAIN);   /* plain red, no outline */
    CHECK(strncmp(drawn[1], "10.0.0.5:4000abc", 16) == 0);
    CHECK_EQ_INT(drawn_style[1], DIALOG_YELLOW | DIALOG_PLAIN);
    CHECK(strcmp(drawn[2], "_") == 0);
    CHECK_EQ_INT(drawn_style[2], DIALOG_YELLOW | DIALOG_PLAIN);
    for (int i = 0; i < drawn_count; i++) CHECK(strcmp(drawn[i], "|") != 0 && strstr(drawn[i], "Esc") == NULL);   /* no legend line */
}

static void test_start_text_and_edit(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    key(PLATFORM_TEXT_BACKSPACE), key(PLATFORM_TEXT_BACKSPACE), key(PLATFORM_TEXT_BACKSPACE), key(PLATFORM_TEXT_BACKSPACE);
    type("5000");
    key(PLATFORM_TEXT_HOME), key(PLATFORM_TEXT_DELETE), type("1");   /* the first character taken out and put back */
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, "10.0.0.5:4000", out), 1);
    CHECK(strcmp(out, "10.0.0.5:5000") == 0);
    reset();
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, "10.0.0.5:4000", out), 1);
    CHECK(strcmp(out, "10.0.0.5:4000") == 0);
    reset();
    key(PLATFORM_TEXT_END), key(PLATFORM_TEXT_LEFT), key(PLATFORM_TEXT_BACKSPACE), type("1");   /* the third 0 of 4000 taken out, a 1 in its place */
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, "10.0.0.5:4000", out), 1);
    CHECK(strcmp(out, "10.0.0.5:4010") == 0);
}

static void test_bad_stays_with_banner(void)
{
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    type("example.com");
    key(PLATFORM_TEXT_ENTER);   /* refused: the field stays, the banner shows */
    key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 0);
    CHECK_EQ_INT(out[0], 0);
    CHECK(on_screen("Not an address"));
    CHECK(on_screen("example.com"));
    CHECK_EQ_INT(style_of("Not an address"), DIALOG_RED | DIALOG_PLAIN);   /* a refusal is red */
    reset();
    type("1.2.3");
    key(PLATFORM_TEXT_ENTER);
    type(".4");   /* the field kept its text: typing goes on from it */
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 1);
    CHECK(strcmp(out, "1.2.3.4:9495") == 0);
}

static void test_empty_forgets(void)
{
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, "10.0.0.5", out), 1);   /* the saved text left as it was: taken */
    reset();
    key(PLATFORM_TEXT_HOME), key(PLATFORM_TEXT_DELETE), key(PLATFORM_TEXT_DELETE), key(PLATFORM_TEXT_DELETE);
    for (int i = 0; i < 6; i++) key(PLATFORM_TEXT_DELETE);
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, "10.0.0.5", out), 1);
    CHECK_EQ_INT(out[0], 0);   /* taken and empty: the saved address is forgotten */
    reset();
    type("   ");
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 1);
    CHECK_EQ_INT(out[0], 0);
}

static void test_escape(void)
{
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    type("10.0.0.5");
    key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 0);
    CHECK_EQ_INT(out[0], 0);
    CHECK_EQ_INT(closes, 1);
}

static void test_paste(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    snprintf(clip, sizeof clip, "  203.0.113.7:9497\r\n");
    key(PLATFORM_TEXT_PASTE), key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 1);
    CHECK(strcmp(out, "203.0.113.7:9497") == 0);
    reset();   /* an empty clipboard: said so, nothing typed */
    key(PLATFORM_TEXT_PASTE), key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 0);
    CHECK(on_screen("No clipboard"));
    CHECK_EQ_INT(style_of("No clipboard"), DIALOG_YELLOW | DIALOG_PLAIN);   /* a note, not a refusal: stays yellow */
    reset();   /* a paste after typing goes at the caret */
    snprintf(clip, sizeof clip, "7");
    type("10.0.0.");
    key(PLATFORM_TEXT_PASTE), key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 1);
    CHECK(strcmp(out, "10.0.0.7:9495") == 0);
}

static void test_long_line_scrolls(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    for (int i = 0; i < 300; i++) key((uint32_t)('0' + i % 10));   /* more than the field holds: cut at 255 */
    key(PLATFORM_TEXT_ENTER);
    key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 0);
    CHECK(on_screen("Not an address"));
    int widest = 0;
    for (int i = 0; i < shown_count; i++) {
        const int w = (int)strlen(shown[i]);
        if (strchr(shown[i], '<') != NULL && w > widest) widest = w;
    }
    CHECK(widest > 0 && widest < 60);   /* the field's window, with its "<" mark at the left: not all 255 */
}

/* a field's own rule (the Join screen's PORT): the whole line, empty included, goes to `take`; what it refuses stays with the banner */
static int port_take(void *c, const char *t, size_t n, char out[NET_ADDRESS_TEXT])
{
    (void)c;
    if (n > 5) return 0;
    unsigned v = 0;
    for (size_t i = 0; i < n; i++) {
        if (t[i] < '0' || t[i] > '9') return 0;
        v = v * 10 + (unsigned)(t[i] - '0');
    }
    if (n != 0 && (v == 0 || v > 65535)) return 0;
    snprintf(out, NET_ADDRESS_TEXT, "%u", v);
    return 1;
}

static void test_own_rule(void)
{
    static const AddrBoxOps PORT = { &DRAW, next, clipboard, "Port", "Invalid port. Use: 1 to 65535.", "No clipboard here.", NULL, port_take, NULL, PADKB_ADDRESS };
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    type("70000");
    key(PLATFORM_TEXT_ENTER);
    for (int i = 0; i < 5; i++) key(PLATFORM_TEXT_BACKSPACE);
    type("9496");
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&PORT, NULL, out), 1);
    CHECK(strcmp(out, "9496") == 0);
    reset();
    type("70000");
    key(PLATFORM_TEXT_ENTER), key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(addr_box(&PORT, NULL, out), 0);
    CHECK(on_screen("Invalid port"));
    reset();
    key(PLATFORM_TEXT_ENTER);   /* empty: the rule's, here the default */
    CHECK_EQ_INT(addr_box(&PORT, NULL, out), 1);
    CHECK(strcmp(out, "0") == 0);
    reset();
    type("10.0.0.5");   /* not the address rule's: a line the address rule takes is refused */
    key(PLATFORM_TEXT_ENTER), key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(addr_box(&PORT, NULL, out), 0);
}

/* the pad keyboard: a script of the pad's mask, one per poll */
static uint32_t pad_script[16];
static int pad_polls, pad_on;
static int pad_active(void *c) { (void)c; return pad_on; }
static uint32_t pad_mask(void *c) { (void)c; return pad_polls < 16 ? pad_script[pad_polls++] : 0; }
static uint32_t pad_now(void *c) { (void)c; return 5000; }
static uint32_t next_none(void *c) { (void)c; return 0; }
static void test_pad_keyboard(void)
{
    static const AddrBoxPad PAD = { pad_active, pad_mask, pad_now, NULL };
    static const AddrBoxOps PADBOX = { &DRAW, next_none, clipboard, "Port", "Invalid port. Use: 1 to 65535.", "No clipboard here.", NULL, port_take, &PAD, PADKB_ADDRESS };
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    memset(pad_script, 0, sizeof pad_script);
    pad_polls = 0, pad_on = 1;
    pad_script[1] = PADKB_PAD_A;       /* the first cell, '1' */
    pad_script[3] = PADKB_PAD_START;   /* accept */
    CHECK_EQ_INT(addr_box(&PADBOX, NULL, out), 1);
    CHECK(strcmp(out, "1") == 0);
    CHECK(on_screen("1"));

    /* B leaves, nothing taken */
    reset();
    memset(pad_script, 0, sizeof pad_script);
    pad_polls = 0;
    pad_script[1] = PADKB_PAD_B;
    CHECK_EQ_INT(addr_box(&PADBOX, NULL, out), 0);

    /* the last input was not a pad's: no keyboard, no mask read */
    reset();
    pad_polls = 0, pad_on = 0;
    type("5");
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(addr_box(&OPS, NULL, out), 0);   /* the address rule: "5" is no address, then Escape leaves */
    CHECK_EQ_INT(pad_polls, 0);
}

int main(void)
{
    test_pad_keyboard();
    test_own_rule();
    test_typed();
    test_looks_like_the_name_box();
    test_start_text_and_edit();
    test_bad_stays_with_banner();
    test_empty_forgets();
    test_escape();
    test_paste();
    test_long_line_scrolls();
    return TEST_REPORT();
}

/* The Internet game dialog (game/frontend/internet_box.c): two fields, the host's address and the key; a line "IP:PORT#KEY" pasted in the
 * address field split into both; the internet port when the address has none; a bad address or key kept with its banner; Escape leaving. */
#include "game/frontend/internet_box.h"
#include "game/platform/platform.h"

#include "tests/test.h"

#include <stdio.h>
#include <string.h>

enum { EVENTS = 400, DRAWN = 16, PORT = 9496 };

static uint32_t events[EVENTS];
static int event_count, event_at, shows, closes, waits;
static char clip[1200];
static char drawn[DRAWN][300];   /* the texts of the frame being drawn, and of the last one shown */
static int drawn_count, drawn_y[DRAWN];
static char shown[DRAWN][300];
static int shown_count, shown_y[DRAWN];

static void backdrop(void *c, int32_t p) { (void)c, (void)p; drawn_count = 0; }
static void panel(void *c, int32_t a, int32_t b, int32_t d, int32_t e) { (void)c, (void)a, (void)b, (void)d, (void)e; }
static void frame(void *c, int32_t a, int32_t b, int32_t d, int32_t e, int32_t l) { (void)c, (void)a, (void)b, (void)d, (void)e, (void)l; }
static void text(void *c, int32_t style, const char *t, int32_t x, int32_t y, int32_t n, int32_t d)
{
    (void)c, (void)style, (void)x, (void)n, (void)d;
    if (drawn_count < DRAWN) drawn_y[drawn_count] = y, snprintf(drawn[drawn_count++], sizeof drawn[0], "%s", t);
}
static int32_t text_width(void *c, const char *t, int32_t n, int32_t d) { (void)c; return (int32_t)strlen(t) * 8 * n / d; }
static void show(void *c)
{
    (void)c;
    shows++;
    shown_count = drawn_count;
    memcpy(shown, drawn, sizeof shown);
    memcpy(shown_y, drawn_y, sizeof shown_y);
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
static const InternetBoxOps OPS = { &DRAW, next, clipboard, "Internet game", "Host address", "Key", "Not an address: use IP or IP:PORT.",
                                    "Not a key: 16 letters and digits.", "No clipboard here.", NULL };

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

/* the y of the last frame's text that holds needle, -1 when none */
static int y_of(const char *needle)
{
    for (int i = 0; i < shown_count; i++)
        if (strstr(shown[i], needle) != NULL) return shown_y[i];
    return -1;
}
static int on_screen(const char *needle) { return y_of(needle) >= 0; }

/* the caret's row: the "_" drawn on the same line as the field it is in */
static int caret_y(void) { return y_of("_"); }

static void test_typed_both(void)
{
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    type("203.0.113.7");
    key(PLATFORM_TEXT_ENTER);   /* a good address: on to the key */
    type("k7qm2fxd9rtahc4p");   /* any case, no dashes */
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 1);
    CHECK(strcmp(out, "203.0.113.7:9496#K7QM-2FXD-9RTA-HC4P") == 0);   /* the internet port: none was typed */
    CHECK_EQ_INT(closes, 1);
}

static void test_port_kept(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    type("10.0.0.5:15001");
    key(PLATFORM_TEXT_TAB);
    type("K7QM-2FXD-9RTA-HC4P");
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 1);
    CHECK(strcmp(out, "10.0.0.5:15001#K7QM-2FXD-9RTA-HC4P") == 0);
}

/* the look: the title, both labels, the caret on the address line first, then on the key's */
static void test_looks(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    type("1.2.3.4");
    key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 0);
    CHECK(on_screen("Internet game") && on_screen("Host address") && on_screen("Key"));
    CHECK(caret_y() == y_of("1.2.3.4"));
    CHECK(y_of("Key") > y_of("Host address"));
    reset();
    type("1.2.3.4");
    key(PLATFORM_TEXT_DOWN);
    type("AB");
    key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 0);
    CHECK(caret_y() == y_of("AB") && caret_y() != y_of("1.2.3.4"));
}

/* Tab, Up and Down go from one field to the other; each keeps its own text and caret */
static void test_switch_fields(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    type("1.2.3");
    key(PLATFORM_TEXT_TAB);
    type("K7QM-2FXD-9RTA-HC4");
    key(PLATFORM_TEXT_UP);
    type(".4");
    key(PLATFORM_TEXT_DOWN);
    type("P");
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 1);
    CHECK(strcmp(out, "1.2.3.4:9496#K7QM-2FXD-9RTA-HC4P") == 0);
}

/* a whole invitation pasted in the address field: split into both fields at once */
static void test_paste_splits(void)
{
    char out[NET_ADDRESS_TEXT];
    reset();
    snprintf(clip, sizeof clip, "  203.0.113.7:9500#k7qm-2fxd-9rta-hc4p\r\n");
    key(PLATFORM_TEXT_PASTE);
    key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 0);
    CHECK(on_screen("203.0.113.7:9500") && !on_screen("#"));
    CHECK(y_of("k7qm-2fxd-9rta-hc4p") > y_of("203.0.113.7:9500"));
    CHECK(caret_y() == y_of("k7qm-2fxd-9rta-hc4p"));   /* the caret goes with the key */
    reset();
    snprintf(clip, sizeof clip, "203.0.113.7:9500#k7qm-2fxd-9rta-hc4p");
    key(PLATFORM_TEXT_PASTE);
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 1);
    CHECK(strcmp(out, "203.0.113.7:9500#K7QM-2FXD-9RTA-HC4P") == 0);
    reset();   /* typed with a '#': split when Enter is pressed */
    type("1.2.3.4#K7QM2FXD9RTAHC4P");
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 1);
    CHECK(strcmp(out, "1.2.3.4:9496#K7QM-2FXD-9RTA-HC4P") == 0);
    reset();   /* pasted in the key field: the key only */
    snprintf(clip, sizeof clip, "K7QM-2FXD-9RTA-HC4P\n");
    type("1.2.3.4");
    key(PLATFORM_TEXT_TAB), key(PLATFORM_TEXT_PASTE), key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 1);
    CHECK(strcmp(out, "1.2.3.4:9496#K7QM-2FXD-9RTA-HC4P") == 0);
    reset();   /* an empty clipboard: said so */
    key(PLATFORM_TEXT_PASTE), key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 0);
    CHECK(on_screen("No clipboard"));
}

static void test_bad_address(void)
{
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    type("example.com");
    key(PLATFORM_TEXT_ENTER);   /* refused: stays on the address with the banner */
    key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 0);
    CHECK_EQ_INT(out[0], 0);
    CHECK(on_screen("Not an address") && caret_y() == y_of("example.com"));
    reset();   /* Enter on the key with a bad address: back on the address */
    type("1.2.3");
    key(PLATFORM_TEXT_TAB);
    type("K7QM-2FXD-9RTA-HC4P");
    key(PLATFORM_TEXT_ENTER);
    type(".4");
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 1);
    CHECK(strcmp(out, "1.2.3.4:9496#K7QM-2FXD-9RTA-HC4P") == 0);
    reset();   /* an empty address is no address here: nothing saved to forget */
    key(PLATFORM_TEXT_ENTER), key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 0);
    CHECK(on_screen("Not an address"));
}

static void test_bad_key(void)
{
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    type("1.2.3.4");
    key(PLATFORM_TEXT_TAB);
    type("K7QM-2FXD");   /* too short */
    key(PLATFORM_TEXT_ENTER);
    key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 0);
    CHECK(on_screen("Not a key") && caret_y() == y_of("K7QM-2FXD"));
    reset();   /* an empty key: Enter on the address goes to it, Enter on it says so */
    type("1.2.3.4");
    key(PLATFORM_TEXT_ENTER), key(PLATFORM_TEXT_ENTER);
    type("K7QM-2FXD-9RTA-HC4P");
    key(PLATFORM_TEXT_ENTER);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 1);
    CHECK(strcmp(out, "1.2.3.4:9496#K7QM-2FXD-9RTA-HC4P") == 0);
    reset();   /* a bad key after the '#' of a pasted line: the key field holds it, its banner on Enter */
    snprintf(clip, sizeof clip, "1.2.3.4#UUUU");
    key(PLATFORM_TEXT_PASTE), key(PLATFORM_TEXT_ENTER), key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 0);
    CHECK(on_screen("Not a key") && on_screen("UUUU"));
}

static void test_escape(void)
{
    char out[NET_ADDRESS_TEXT] = "junk";
    reset();
    type("10.0.0.5");
    key(PLATFORM_TEXT_TAB);
    type("K7QM-2FXD-9RTA-HC4P");
    key(PLATFORM_TEXT_ESCAPE);
    CHECK_EQ_INT(internet_box(&OPS, PORT, out), 0);
    CHECK_EQ_INT(out[0], 0);
    CHECK_EQ_INT(closes, 1);
}

int main(void)
{
    test_typed_both();
    test_port_kept();
    test_looks();
    test_switch_fields();
    test_paste_splits();
    test_bad_address();
    test_bad_key();
    test_escape();
    return TEST_REPORT();
}

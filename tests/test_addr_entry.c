/* The line the Join box types an address in (game/frontend/addr_entry.c): 255 characters, a caret, a paste, and a window that follows the caret
 * when the line is longer than the box. */
#include "game/frontend/addr_entry.h"

#include "tests/test.h"

#include <string.h>

static void type_all(AddrEntry *e, const char *s)
{
    for (; *s != '\0'; s++) addr_entry_type(e, *s);
}

static void test_typing(void)
{
    AddrEntry e;
    addr_entry_init(&e, "");
    type_all(&e, "10.0.0.5:4000");
    CHECK(strcmp(e.text, "10.0.0.5:4000") == 0);
    CHECK_EQ_INT(e.caret, 13);
    addr_entry_type(&e, 0x07);       /* not text */
    addr_entry_type(&e, 0x80);
    addr_entry_type(&e, '\n');
    addr_entry_type(&e, 0);
    CHECK_EQ_INT(e.len, 13);
    addr_entry_backspace(&e);
    CHECK(strcmp(e.text, "10.0.0.5:400") == 0);
    addr_entry_home(&e);
    addr_entry_backspace(&e);        /* nothing before the first one */
    addr_entry_delete(&e);
    CHECK(strcmp(e.text, "0.0.0.5:400") == 0 && e.caret == 0);
}

static void test_caret(void)
{
    AddrEntry e;
    addr_entry_init(&e, "1.2.3.4");
    CHECK_EQ_INT(e.caret, 7);                       /* a first text: the caret at its end */
    addr_entry_left(&e), addr_entry_left(&e);
    addr_entry_type(&e, '9');
    CHECK(strcmp(e.text, "1.2.39.4") == 0 && e.caret == 6);
    addr_entry_home(&e);
    addr_entry_left(&e);
    CHECK_EQ_INT(e.caret, 0);
    addr_entry_end(&e);
    addr_entry_right(&e);
    CHECK_EQ_INT(e.caret, e.len);
    addr_entry_left(&e);
    addr_entry_delete(&e);
    CHECK(strcmp(e.text, "1.2.39.") == 0);
    addr_entry_delete(&e);                          /* nothing after the last one */
    CHECK(strcmp(e.text, "1.2.39.") == 0);
}

static void test_limit(void)
{
    AddrEntry e;
    addr_entry_init(&e, "");
    for (int i = 0; i < 400; i++) addr_entry_type(&e, '1');
    CHECK_EQ_INT(e.len, ADDR_ENTRY_MAX);
    CHECK_EQ_INT((int)strlen(e.text), ADDR_ENTRY_MAX);
    addr_entry_home(&e);
    addr_entry_type(&e, '2');                       /* full: nothing goes in, also in the middle */
    CHECK_EQ_INT(e.len, ADDR_ENTRY_MAX);
    CHECK_EQ_INT(e.text[0], '1');
    char longer[600];
    memset(longer, '3', sizeof longer - 1), longer[sizeof longer - 1] = 0;
    addr_entry_init(&e, longer);                    /* a first text longer than the line is cut */
    CHECK_EQ_INT(e.len, ADDR_ENTRY_MAX);
    CHECK_EQ_INT(e.caret, ADDR_ENTRY_MAX);
}

static void test_paste(void)
{
    AddrEntry e;
    addr_entry_init(&e, "");
    CHECK_EQ_INT(addr_entry_paste(&e, "  203.0.113.7:15000 \r\n"), 17);   /* the ends trimmed: what a copy brings */
    CHECK(strcmp(e.text, "203.0.113.7:15000") == 0 && e.caret == 17);
    addr_entry_init(&e, "");
    CHECK_EQ_INT(addr_entry_paste(&e, "\n\n  1.2.3.4\nsecond line"), 7);    /* the first line only */
    CHECK(strcmp(e.text, "1.2.3.4") == 0);
    addr_entry_init(&e, "");
    addr_entry_paste(&e, "1.2.\t3.\x01" "4\xc3\xa9");                       /* control and non-ASCII characters dropped, an inner space stays */
    CHECK(strcmp(e.text, "1.2.3.4") == 0);
    addr_entry_init(&e, "5.6");
    addr_entry_home(&e), addr_entry_right(&e);
    CHECK_EQ_INT(addr_entry_paste(&e, "9.9"), 3);                           /* at the caret */
    CHECK(strcmp(e.text, "59.9.6") == 0 && e.caret == 4);
    addr_entry_init(&e, "");
    CHECK_EQ_INT(addr_entry_paste(&e, ""), 0);
    CHECK_EQ_INT(addr_entry_paste(&e, "  \r\n"), 0);
    CHECK_EQ_INT(addr_entry_paste(&e, NULL), 0);
    CHECK_EQ_INT(e.len, 0);
}

static void test_paste_cut(void)
{
    AddrEntry e;
    char big[1000];
    memset(big, '7', sizeof big - 1), big[sizeof big - 1] = 0;
    addr_entry_init(&e, "");
    CHECK_EQ_INT(addr_entry_paste(&e, big), ADDR_ENTRY_MAX);               /* cut at 255 */
    CHECK_EQ_INT(e.len, ADDR_ENTRY_MAX);
    CHECK_EQ_INT((int)strlen(e.text), ADDR_ENTRY_MAX);
    CHECK_EQ_INT(addr_entry_paste(&e, "1"), 0);                            /* full */
    addr_entry_init(&e, "1111111111");
    addr_entry_home(&e);
    CHECK_EQ_INT(addr_entry_paste(&e, big), ADDR_ENTRY_MAX - 10);          /* the room left, the rest after the caret kept */
    CHECK_EQ_INT(e.len, ADDR_ENTRY_MAX);
    CHECK(memcmp(e.text + ADDR_ENTRY_MAX - 10, "1111111111", 10) == 0);
}

static void test_view(void)
{
    AddrEntry e;
    char out[64];
    int col = -1;
    addr_entry_init(&e, "10.0.0.5:4000");
    addr_entry_view(&e, 20, out, &col);              /* it fits: all of it, no marks */
    CHECK(strcmp(out, "10.0.0.5:4000") == 0);
    CHECK_EQ_INT(col, 13);

    addr_entry_init(&e, "0123456789ABCDEFGHIJ");     /* 20 characters in 10 columns: the end, where the caret is, and a mark for the rest */
    addr_entry_view(&e, 10, out, &col);
    CHECK(strcmp(out, "<CDEFGHIJ") == 0);
    CHECK_EQ_INT(col, 9);                            /* the caret's cell after the last character */

    addr_entry_home(&e);                             /* the caret to the start: the window follows it back */
    addr_entry_view(&e, 10, out, &col);
    CHECK(strcmp(out, "012345678>") == 0);
    CHECK_EQ_INT(col, 0);

    for (int i = 0; i < 12; i++) addr_entry_right(&e);   /* and walks right: it never leaves the window, marks on both sides */
    addr_entry_view(&e, 10, out, &col);
    CHECK(strcmp(out, "<56789ABC>") == 0);
    CHECK_EQ_INT(col, 8);

    addr_entry_view(&e, 1, out, &col);               /* a box with no room: still safe */
    CHECK(strlen(out) <= 1);
    addr_entry_view(&e, 0, out, &col);
    CHECK_EQ_INT(out[0], 0);
}

int main(void)
{
    test_typing();
    test_caret();
    test_limit();
    test_paste();
    test_paste_cut();
    test_view();
    return TEST_REPORT();
}

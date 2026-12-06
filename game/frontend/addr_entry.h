/* port: the line the Join box types an address in (not an exe function; the CD's text_entry_edit is a different field, 41 characters, no paste).
 * Up to ADDR_ENTRY_MAX printable ASCII characters, a caret, a paste, and a window of `cols` cells that follows the caret. */
#ifndef TNFS_ADDR_ENTRY_H
#define TNFS_ADDR_ENTRY_H

enum { ADDR_ENTRY_MAX = 255 };

typedef struct {
    char text[ADDR_ENTRY_MAX + 1];
    int len, caret;
    int first;   /* the first character of the window, kept between views */
} AddrEntry;

/* A first text (NULL: none), cut at ADDR_ENTRY_MAX and made of its printable ASCII characters; the caret at its end */
void addr_entry_init(AddrEntry *e, const char *text);

/* One typed character at the caret: printable ASCII (space too: net_address_parse says what is an address); anything else, or a full line,
 * is ignored */
void addr_entry_type(AddrEntry *e, int ch);
void addr_entry_backspace(AddrEntry *e);
void addr_entry_delete(AddrEntry *e);
void addr_entry_left(AddrEntry *e);
void addr_entry_right(AddrEntry *e);
void addr_entry_home(AddrEntry *e);
void addr_entry_end(AddrEntry *e);

/* Pasted text at the caret: the spaces and line ends at both ends trimmed, the first line only, control and non-ASCII characters dropped,
 * cut at the room left. How many characters went in */
int addr_entry_paste(AddrEntry *e, const char *text);

/* What a box of `cols` cells shows (out holds cols + 1): the whole line when it fits with the caret's cell, else the window that keeps the
 * caret in sight, "<" at its left when the line goes on that way and ">" at its right; the caret's cell in *col */
void addr_entry_view(AddrEntry *e, int cols, char *out, int *col);

#endif

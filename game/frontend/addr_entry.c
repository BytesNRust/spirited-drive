/* port: see addr_entry.h */
#include "game/frontend/addr_entry.h"

#include <string.h>

static int printable(int ch) { return ch >= 0x20 && ch <= 0x7e; }

static void insert(AddrEntry *e, char c)
{
    memmove(e->text + e->caret + 1, e->text + e->caret, (size_t)(e->len - e->caret) + 1);
    e->text[e->caret++] = c;
    e->len++;
}

void addr_entry_init(AddrEntry *e, const char *text)
{
    memset(e, 0, sizeof *e);
    for (; text != NULL && *text != '\0' && e->len < ADDR_ENTRY_MAX; text++)
        if (printable((unsigned char)*text)) insert(e, *text);
}

void addr_entry_type(AddrEntry *e, int ch)
{
    if (printable(ch) && e->len < ADDR_ENTRY_MAX) insert(e, (char)ch);
}

void addr_entry_delete(AddrEntry *e)
{
    if (e->caret >= e->len) return;
    memmove(e->text + e->caret, e->text + e->caret + 1, (size_t)(e->len - e->caret));
    e->len--;
}

void addr_entry_backspace(AddrEntry *e)
{
    if (e->caret == 0) return;
    e->caret--;
    addr_entry_delete(e);
}

void addr_entry_left(AddrEntry *e) { if (e->caret > 0) e->caret--; }
void addr_entry_right(AddrEntry *e) { if (e->caret < e->len) e->caret++; }
void addr_entry_home(AddrEntry *e) { e->caret = 0; }
void addr_entry_end(AddrEntry *e) { e->caret = e->len; }

static int blank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

int addr_entry_paste(AddrEntry *e, const char *text)
{
    if (text == NULL) return 0;
    while (blank(*text)) text++;
    int put = 0;
    for (; *text != '\0' && *text != '\r' && *text != '\n' && e->len < ADDR_ENTRY_MAX; text++)
        if (printable((unsigned char)*text)) insert(e, *text), put++;
    while (put > 0 && e->text[e->caret - 1] == ' ' && (*text == '\0' || *text == '\r' || *text == '\n')) {   /* the pasted end's spaces */
        e->caret--;
        addr_entry_delete(e);
        put--;
    }
    return put;
}

void addr_entry_view(AddrEntry *e, int cols, char *out, int *col)
{
    out[0] = '\0';
    *col = 0;
    if (cols <= 0) return;
    if (e->len + 1 <= cols) {
        e->first = 0;
    } else if (cols < 3) {
        e->first = e->caret >= cols ? e->caret - cols + 1 : 0;
    } else {
        if (e->first > 0 && e->caret < e->first + 1) e->first = e->caret > 0 ? e->caret - 1 : 0;
        if (e->caret > e->first + cols - 2) e->first = e->caret - cols + 2;
        if (e->first > e->len + 1 - cols) e->first = e->len + 1 - cols;
        if (e->first < 0) e->first = 0;
    }
    int n = e->len - e->first < cols ? e->len - e->first : cols;
    if (n < 0) n = 0;
    memcpy(out, e->text + e->first, (size_t)n);
    out[n] = '\0';
    if (cols >= 3 && e->len + 1 > cols) {
        if (e->first > 0) out[0] = '<';
        if (e->first + cols < e->len) out[cols - 1] = '>';
    }
    *col = e->caret - e->first;
}

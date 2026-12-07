/* port (dep115): the Join and Watch boxes' dialog for a race over the internet (not an exe function): the address box's panel (addr_box.h)
 * with two fields, the host's address (IP or IP:PORT) and the invitation key (net_invite.h: any case, hyphens optional). Enter on the
 * address goes on to the key, Enter on the key takes both; Tab, Up and Down go from one field to the other. A whole invitation line,
 * "IP:PORT#KEY", pasted (or typed) in the address field is split into the two. Nothing here is saved: the key is never kept. */
#ifndef TNFS_INTERNET_BOX_H
#define TNFS_INTERNET_BOX_H

#include "game/frontend/edition_name_box.h"
#include "game/net/net_address.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const ContentDialogOps *draw;   /* backdrop, panel, frame, text, text_width, show, wait and close are used */
    uint32_t (*next)(void *ctx);    /* the next typed code (platform.h's PLATFORM_TEXT_*, or a character), 0 for none */
    size_t (*clipboard)(void *ctx, char *out, size_t n);   /* the clipboard's text into out (n bytes, terminated): its length, 0 for none */
    const char *title, *address_label, *key_label, *not_address, *not_key, *no_clipboard;   /* the words */
    void *ctx;
} InternetBoxOps;

/* 1: taken, out the canonical "a.b.c.d:port#K7QM-2FXD-9RTA-HC4P" (`port` when the address has none); 0: Escape, out "". The caller
 * closes: this calls draw->close once. */
int internet_box(const InternetBoxOps *o, int port, char out[NET_ADDRESS_TEXT]);

#endif

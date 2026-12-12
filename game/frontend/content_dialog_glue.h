/* port: the address and field boxes (addr_box.h) drawn over the screen as it is: the screen kept as the dialog opens, shown darkened
 * under the panel, put back as it closes. */
#ifndef TNFS_CONTENT_DIALOG_GLUE_H
#define TNFS_CONTENT_DIALOG_GLUE_H

#include "game/net/net_address.h"

#include <stddef.h>
#include <stdint.h>

/* addr_box's (the Join box's address dialog): 1 taken with `out` the canonical address, or "" to forget the saved one; 0 left. `start` its first text */
int32_t glue_address_box(const char *start, char out[NET_ADDRESS_TEXT]);
/* the same dialog for one field of the Join screen, logged as mark:dialog=`mark` (as the others): `start` its first text, `take` the field's
 * own rule (AddrBoxOps.take, called with `ctx`), `refused` the banner of a line it refuses. 1 taken, 0 left with Escape */
int32_t glue_field_box(const char *mark, const char *title, const char *refused, const char *start,
                       int (*take)(void *ctx, const char *text, size_t n, char out[NET_ADDRESS_TEXT]), void *ctx);

#endif

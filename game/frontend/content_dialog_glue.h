/* port (dep59 step 4b, T6): the CONTENT screen's dialogs (edition_name_box.h) drawn over the screen as it is: the screen kept as the
 * dialog opens, shown darkened 45% under the panel, put back as it closes. For the CONTENT screen's glue (T7) to call. */
#ifndef TNFS_CONTENT_DIALOG_GLUE_H
#define TNFS_CONTENT_DIALOG_GLUE_H

#include "game/net/net_address.h"

#include <stddef.h>
#include <stdint.h>

/* content_install_prompt's: 1 Yes (or OK in the standard edition, `edition` NULL), 0 No or Escape */
int32_t glue_content_install_prompt(const char *name, const char *version, const char *edition);

/* edition_name_box's: 1 with `name` (EDITION_NAME_MAX + 1) the new name, 0 left as it was */
int32_t glue_edition_name_box(const char *title, char *name);

/* addr_box's (the Join box's address dialog): 1 taken with `out` the canonical address, or "" to forget the saved one; 0 left. `start` its first text */
int32_t glue_address_box(const char *start, char out[NET_ADDRESS_TEXT]);
/* the same dialog for one field of the Join screen, logged as mark:dialog=`mark` (as the others): `start` its first text, `take` the field's
 * own rule (AddrBoxOps.take, called with `ctx`), `refused` the banner of a line it refuses. 1 taken, 0 left with Escape */
int32_t glue_field_box(const char *mark, const char *title, const char *refused, const char *start,
                       int (*take)(void *ctx, const char *text, size_t n, char out[NET_ADDRESS_TEXT]), void *ctx);

#endif

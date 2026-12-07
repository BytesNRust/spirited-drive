/* port (online): Control Central's INVITE... button (not an exe function): an internet race's host sees it in the players' panel's last
 * box while that box is free, and beside the title once eight players fill the panel; it shows the race's invitation again
 * (ControlCentralOps.invite). */
#ifndef TNFS_CENTRAL_INVITE_H
#define TNFS_CENTRAL_INVITE_H

#include "game/frontend/central_run.h"

#include <stdint.h>

/* where the button stands for `players` players: x0, y0, x1, y1 (the last box when free, beside the title when not) */
typedef struct CentralInviteBox { int16_t x0, y0, x1, y1; } CentralInviteBox;
CentralInviteBox central_invite_box(int players);

int central_invite_shown(CentralRun *r);   /* 1 when the frame has the button: a link game whose host has an invitation */
int central_invite_hit(CentralRun *r);     /* 1 when the button is shown and the pointer is on it */
void central_invite_draw(CentralRun *r);   /* the button on the frame being drawn, lit while it is the item */
void central_invite_open(CentralRun *r);   /* the invitation shown again, the frame drawn again after it */

#endif

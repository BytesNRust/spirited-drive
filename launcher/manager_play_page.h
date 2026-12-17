/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's Play page (notes/work/manager-installer-look, round 19): the profile, the edition and PLAY, and the status block with the project's links under them.
 * Both are drawn straight on the window, at the places of the 960 x 640 design. */
#ifndef TNFS_MANAGER_PLAY_PAGE_H
#define TNFS_MANAGER_PLAY_PAGE_H

#include "manager_ui.h"

/* widgets: mode_stock, mode_restored, mode_restomod, edition (its list: edition_original and edition_<id>) and play */
void manager_play_page(Manager *m);
/* the line that heads what the chosen profile is */
const char *manager_profile_about(const Manager *m);
/* the rule, the four values and the links report_link, feedback_link and star_link, along the window's bottom (y 472 of 640 down) */
void manager_status_block(Manager *m);

#endif

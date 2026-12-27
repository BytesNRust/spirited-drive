/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Tournaments page's widgets (ImGui), over tournaments_model.h: the tournaments on the left with New, Duplicate, Rename and Delete; the
 * shown one's card picture and its Races, Cars and Rules on the right. A PNG picked or
 * dropped is cropped to the card before it is kept. The game's own are shaded: nothing in them changes. Named for the tests (ui_probe.h):
 * tourn<i>, tn_new, tn_duplicate, tn_rename, tn_delete, tn_tab_races, tn_tab_cars, tn_tab_rules, trk<track>, time<race>, weather<race>,
 * laps_down<race>, laps_up<race>, mirror<race>, reverse<race>, rally<race>, race_up<race>, race_down<race>, car<car>, rule<rule>,
 * name_field, name_ok, delete_ok, tn_card, tn_change_picture, tn_default_picture, crop_frame, crop_zoom, crop_ok, crop_cancel. */
#ifndef TNFS_TOURNAMENTS_PAGE_H
#define TNFS_TOURNAMENTS_PAGE_H

#include "tournaments_model.h"

void tournaments_page(TournamentsModel *m);

#endif

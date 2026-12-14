/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Editions page's widgets (ImGui), over editions_model.h: the editions on the left with New, Duplicate, Rename and Delete; the shown
 * edition's Cars, Tracks and Tweaks on the right, each switched on or off and put in order. Named for the tests (ui_probe.h): edition<i>,
 * ed_new, ed_duplicate, ed_rename, ed_delete, tab_cars, tab_tracks, tab_tweaks, rows_all, row<i>, row_up<i>, row_down<i>, name_field,
 * name_ok, delete_ok. */
#ifndef TNFS_EDITIONS_PAGE_H
#define TNFS_EDITIONS_PAGE_H

#include "editions_model.h"

void editions_page(EditionsModel *m, char picked[MOD_INI_ID_MAX + 1], const char *shown, float right);

#endif

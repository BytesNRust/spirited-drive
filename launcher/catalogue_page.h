/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Catalogue page's widgets (ImGui), over catalogue_run.h: a search, the filters and the entries with their pictures and Install. Named for
 * the tests (ui_probe.h): catalogue_search, catalogue_type (its list: catalogue_type_any, _tweak, _car, _track), catalogue_licence,
 * catalogue_cd, install_<id> or update_<id>, replace_yes, replace_no. */
#ifndef TNFS_CATALOGUE_PAGE_H
#define TNFS_CATALOGUE_PAGE_H

#include "manager_ui.h"

void catalogue_page(Manager *m);

#endif

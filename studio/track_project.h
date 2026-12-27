/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A track taken from another game's disc, laid out as a Studio project: project.ini, and piece/ with the track mod the importer made and its card
 * picture. The window's import and the `nfs2 track` / `nfs3 track` commands both end here, so My projects lists, opens and builds what either made. */
#ifndef TNFS_STUDIO_TRACK_PROJECT_H
#define TNFS_STUDIO_TRACK_PROJECT_H

#include "formats/exchange.h"
#include "formats/tri.h"
#include "studio/fsio.h"

#include <stddef.h>

/* card.png of `tri`, its road seen from above, added to `set`. 0 when it cannot be drawn. */
int track_card_picture(const Tri *tri, FileSet *set);

/* Before an import into `project`: refuses one that is there without `force`, and gives in `mod` the folder the importer writes its mod into (beside
 * the project; refused when something is there already). */
int track_project_begin(const char *project, int force, char *mod, size_t cap, ExchangeError *err);

/* After it: with `imported`, writes the mod at `mod` as the project at `project` (`game` 2 or 3, the disc's; `donor` the CD track it was made over).
 * A project written over keeps its lines but for what the import decides (and its name, unless `named`). Removes `mod` either way. 0 when `imported` is 0 (`err` kept) or the project cannot be written. */
int track_project_end(int imported, const char *mod, int game, const char *donor, int named, const char *project, int force, ExchangeError *err);

#endif

/* The project bar: one strip under the menu bar on every open project, the same place whatever the project is. It holds what the panels each had a copy of: Undo and Redo, Check, and
 * Deliver, the menu for what leaves the Studio (a zip, the game's player folder for testing, the game repo). The panels keep what is theirs; the buttons here call the same
 * functions the panels' buttons did, and keep their ui_probe names. */
#ifndef TNFS_TRACK_EDITOR_PROJECT_BAR_H
#define TNFS_TRACK_EDITOR_PROJECT_BAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app.h"

/* the bar along the window's top (below the menu bar), nothing with no project open: drawn before the dock spaces, which take what it leaves */
void project_bar_draw(App *a);

#ifdef __cplusplus
}
#endif

#endif

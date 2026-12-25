/* The step navigator: the steps of a project (Card, Layout, Edges and scenery, Look... for an own track; Card, Model, Look, Handling for a car), one button each in the bar under the
 * menu. A step shows its panels (and the bottom row, Problems, Log and Changes, always) and closes the others of the mode; the Window menu still opens any panel. The
 * active step is kept in the ini beside the closed panels. A project that has not had a step clicked shows every panel, as before. */
#ifndef TNFS_TRACK_EDITOR_STEP_NAV_H
#define TNFS_TRACK_EDITOR_STEP_NAV_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app.h"

/* the active step of this kind of project ("" for none), for --steps print-step */
const char *step_nav_active(const App *a);
/* the step NAME clicked: its panels open, the mode's other panels close; 1, or 0 when the project has no such step. For --steps step:NAME and the buttons. */
int step_nav_select(const App *a, const char *name);
/* the steps as `step N: NAME` lines, the active one marked `*`. For --steps print-step. */
void step_nav_print(const App *a);
/* Window > Reset layout: the active step (if any) is chosen again, so its panels show and its dock is rebuilt */
void step_nav_show(const App *a);   // the active step's view is applied again, as if chosen: a project just opened
void step_nav_reapply(const App *a);
void step_nav_dock(const App *a, const char *name);   // a panel the Window menu opens: docked as a tab of the step's dock when it has no place there, never floating
void step_nav_forget_views(void);   // Window > Reset all views: every step's arrangement is its default again
int step_nav_selects(void);   // how many times a step has been applied
/* 1 once after a step was chosen: the dock is to be rebuilt for it (step_nav_layout) */
int step_nav_layout_due(void);
/* the ini's lines (`Step=KIND:NAME`, `View=KIND-DOCK:NAME=...`) and what to write back, whole lines */
void step_nav_ini_line(const char *line);
int step_nav_ini_count(void);
const char *step_nav_ini_at(int index, char *out, int cap);

#ifdef __cplusplus
}
void step_nav_items(const App *a);   // the step buttons, in the menu bar being drawn
void step_nav_layout(const App *a, unsigned int dock);   // the dock of the active step: main panels in the middle, side ones stacked right, the bottom row under them
void step_nav_front(const App *a);   // each frame, after the panels: the chosen step's front tab, once its dock is in; keeps what the dock shows for its step
#endif

#endif

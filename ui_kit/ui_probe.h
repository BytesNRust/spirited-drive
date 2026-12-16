/* Where the panels' widgets are, for the input script (steps.c ui-click, ui-at, ui-span): a panel names the widget it just drew (ui_probe) and the steps look the name up, then send
 * the mouse there as SDL events, so a test clicks what a person clicks. A name not drawn in the last frame is not found. */
#ifndef TNFS_TRACK_EDITOR_UI_PROBE_H
#define TNFS_TRACK_EDITOR_UI_PROBE_H

#ifdef __cplusplus
extern "C" {
#endif

/* the rectangle of a drawn widget in window pixels; 1, or 0 when no widget of that name was drawn in the last frame */
int ui_probe_find(const char *name, float *x, float *y, float *w, float *h);
/* brings the window of that name to the front (a docked tab shows nothing of its panel until it is), for ui-focus */
void ui_probe_focus(const char *window);
/* the name of the widget that had the keyboard or pad focus in the last frame ("none" when none that was named did), for the Manager's tests */
const char *ui_probe_focused(void);

/* The reason a greyed button, or the text a "(?)", last showed while the pointer was on it (help_marker.h), for steps.c ui-tip: the tooltip waits for the pointer to rest, a test does not */
void why_disabled_keep(const char *text);
void why_disabled_forget(void);
const char *why_disabled_seen(void);   /* the text kept since the last forget, "none" when there was none */

/* The Project panel's first line as last drawn, for steps.c print-project ("not drawn" before it was) */
void project_line_keep(const char *line);
const char *project_line_seen(void);

/* The project bar's Check button as last drawn, for steps.c print-check ("not drawn" before it was) */
void check_line_keep(const char *line);
const char *check_line_seen(void);

/* The project bar's label as last drawn (the name as cut), for steps.c print-label ("not drawn" before it was) */
void project_bar_label_keep(const char *line);
const char *project_bar_label_seen(void);

/* The tests' sabotage (--steps same-ids): every row of the card's photo list (0) or colour list (1) takes one ID, which the sweep (scan) must report; -1 none */
void ui_probe_same_ids(int list);
int ui_probe_row_id(int list, int row);   /* what a row pushes as its ID: `row`, or 0 for the list under sabotage */

#ifdef __cplusplus
}

/* names the last item drawn: scope_name when a scope is set (ui_probe_scope("brightness0")), else name. Cheap: a copy of four floats. */
void ui_probe(const char *name);
void ui_probe_scope(const char *scope);   /* "" ends it */
void ui_probe_rect(const char *name, float x, float y, float w, float h);   /* a rectangle that is no item (a table's column border) */
#endif

#endif

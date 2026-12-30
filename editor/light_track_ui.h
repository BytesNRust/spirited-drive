// What the files of the Track light window's lists share (light_track_panel.cpp, light_lines_panel.cpp, light_rows_panel.cpp); not for the rest of Studio.
#ifndef TNFS_TRACK_EDITOR_LIGHT_TRACK_UI_H
#define TNFS_TRACK_EDITOR_LIGHT_TRACK_UI_H

#include "panels.h"

namespace lt {

void edited(App *a);
void go_there(App *a, unsigned node);
void refused(App *a, const char *why);
LightTrack &file_of(App *a);
int time_of(const App *a);
unsigned last_node(const App *a);
unsigned non_negative(int v);
bool swatch(const char *id, char *hex, size_t cap);
bool optional_number(const char *id, int *has, double *value, const char *format, float width, const char *hint = "");
bool node_box(const char *id, unsigned *node, float width);

// light_lines_panel.cpp
void remove_line(App *a, int kind, int i);
void copy_menu(App *a, int kind, int index, const char *title = "Copy to...");
void copy_modal(App *a);
void lamp_rows(App *a);
void brightness_rows(App *a);
void tone_rows(App *a);

// light_shade_panel.cpp
void shade_rows(App *a);

// light_rows_panel.cpp
void rows_rows(App *a);

}   // namespace lt

#endif

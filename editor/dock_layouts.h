// The dock layouts of a first run and of Reset layout, one per kind of room: ui.cpp builds the dock space and calls these.
#ifndef TNFS_TRACK_EDITOR_DOCK_LAYOUTS_H
#define TNFS_TRACK_EDITOR_DOCK_LAYOUTS_H

#include "imgui.h"

void default_layout(ImGuiID dock);              // a track's first run
void car_layout(ImGuiID dock, bool tweak);      // a car's
void light_layout(ImGuiID dock, bool tweak);    // a track's light window
void masks_layout(ImGuiID dock, bool tweak);    // a car's masks-only window
void kit_layout(ImGuiID dock);                  // a whole track's window
void dock_beside(ImGuiID dock, const char *name, const char *const *neighbours, int n);   // only when `name` has no place in `dock`
bool dock_is_empty(ImGuiID dock);               // no layout yet: a lone leaf with nothing docked in it

#endif

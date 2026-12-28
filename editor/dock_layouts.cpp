// The dock layouts (dock_layouts.h), moved out of ui.cpp.
#include "status_bar.h"
#include "project_bar.h"
#include "step_nav.h"
#include "ui.h"
#include "track_undo.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

extern "C" {
#include "formats/track_gen.h"
#include "formats/mod_ini.h"
#include "app_points.h"
#include "app_select.h"
#include "interact.h"
}
#include "help_marker.h"
#include "perf.h"
#include "physics_popup.h"
#include "panels.h"
#include "ui_probe.h"
#include "shortcut_keys.h"
#include "command_keys.h"
#include "edit_clipboard.h"
#include "viewport.h"

#include <algorithm>
#include <stdlib.h>
#include <stdio.h>
#include "dock_layouts.h"

// the first-run track layout's parts of the window (right column) and of the bottom (Road profile): at least the first, at most the second
const float RIGHT_LEAST = 0.33f, RIGHT_MOST = 0.45f, PROFILE_LEAST = 0.5f, PROFILE_MOST = 0.7f;
const float STRIP_PART = 0.46f;   // the Distance strip's share of the height under the Viewport (what is left of the centre after the bottom row) at most
const float STRIP_DEFAULT_PX = 120.0f;   // the Distance strip's height on a first run (we drag its top border for more); the layout is kept in the ini

// the layout of a first run (no ini): the top view in the middle, the Distance strip as a row under it, then the problems, the project and the points to its right
void default_layout(ImGuiID dock)
{
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->Size);
    // the right column and the Road profile as wide as their panels need (all the Points columns, the profile's combos whole), within limits that keep
    // the view the larger part; the window's width is what DockBuilderSplitNode's ratios are of
    const float wide = ImGui::GetMainViewport()->Size.x;
    const float right_part = std::clamp(points_panel_width() / wide, RIGHT_LEAST, RIGHT_MOST);
    const float profile_part = std::clamp(road_key_panel_width() / (wide * (1.0f - right_part)), PROFILE_LEAST, PROFILE_MOST);
    ImGuiID right = 0, centre = dock, bottom = 0, points = 0, node = 0;
    right = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Right, right_part, nullptr, &centre);
    bottom = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Down, 0.30f, nullptr, &centre);
    const float centre_h = ImGui::GetMainViewport()->Size.y * 0.70f;   // what is left under the bottom row
    const float strip_part = std::clamp(STRIP_DEFAULT_PX / std::max(centre_h, 1.0f), 0.1f, STRIP_PART);
    const ImGuiID strip = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Down, strip_part, nullptr, &centre);   // the Distance strip: a row of its own under the view, as wide as it
    points = ImGui::DockBuilderSplitNode(right, ImGuiDir_Down, 0.55f, nullptr, &right);
    ImGui::DockBuilderDockWindow("Viewport", centre);
    ImGui::DockBuilderDockWindow(PANEL_LIVE, centre);   // a tab beside the top view: the game's picture needs its room
    ImGui::DockBuilderDockWindow(PANEL_PROBLEMS, bottom);
    ImGui::DockBuilderDockWindow(PANEL_LOG, bottom);
    ImGui::DockBuilderDockWindow(PANEL_CHANGES, bottom);   // and Changes: the masks against the game's
    ImGui::DockBuilderDockWindow(PANEL_FILES, bottom);
    const ImGuiID profile = ImGui::DockBuilderSplitNode(bottom, ImGuiDir_Right, profile_part, nullptr, &bottom);   // the Road profile beside them: Node stays in sight
    ImGui::DockBuilderDockWindow(PANEL_ROAD_KEY, profile);
    ImGui::DockBuilderDockWindow(PANEL_DRIVE, bottom);   // and Test drive's
    ImGui::DockBuilderDockWindow(PANEL_STRIP, strip);
    const ImGuiID track = ImGui::DockBuilderSplitNode(right, ImGuiDir_Up, 0.42f, nullptr, &right);   // the road's width and verge material above the project
    ImGui::DockBuilderDockWindow(PANEL_TRACK, track);
    ImGui::DockBuilderDockWindow(PANEL_PROJECT, right);
    ImGui::DockBuilderDockWindow(PANEL_GAMEPLAY, right);   // a tab beside Project
    ImGui::DockBuilderDockWindow(PANEL_SCENERY, right);
    node = ImGui::DockBuilderSplitNode(points, ImGuiDir_Down, 0.45f, nullptr, &points);
    ImGui::DockBuilderDockWindow(PANEL_POINTS, points);
    ImGui::DockBuilderDockWindow(PANEL_NODE, node);
    ImGui::DockBuilderDockWindow(PANEL_TRACK_MASKS, right);   // a tab beside Project: the track's reflective masks
    ImGui::DockBuilderDockWindow(PANEL_KIT_ART, right);      // and the track's own pictures
    ImGui::DockBuilderDockWindow(PANEL_KIT_SKY, right);      // and its sky
    ImGui::DockBuilderFinish(dock);
}

// the layout of a car's first run: its card on the left, the textures and the masks stacked on the right
void car_layout(ImGuiID dock, bool tweak)
{
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->Size);
    ImGuiID left = 0, right = 0;
    left = ImGui::DockBuilderSplitNode(dock, ImGuiDir_Left, 0.4f, nullptr, &right);
    const ImGuiID model = ImGui::DockBuilderSplitNode(right, ImGuiDir_Up, 0.4f, nullptr, &right);   // the car in 3D above its masks, the race and its photo
    if (tweak) {   // an original car: the Tweak panel under its card
        const ImGuiID below = ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.4f, nullptr, &left);
        ImGui::DockBuilderDockWindow(PANEL_TWEAK, below);
    }
    ImGui::DockBuilderDockWindow(PANEL_CAR, left);
    ImGui::DockBuilderDockWindow(PANEL_MODEL, model);
    ImGui::DockBuilderDockWindow(PANEL_MASKS, right);   // the masks, which need the room
    ImGui::DockBuilderDockWindow(PANEL_RACE, right);   // a tab beside Masks
    ImGui::DockBuilderDockWindow(PANEL_PREVIEW, right);
    ImGui::DockBuilderDockWindow(PANEL_CHANGES, right);   // a tab beside them
    ImGui::DockBuilderDockWindow(PANEL_FILES, right);
    ImGui::DockBuilderDockWindow(PANEL_PROBLEMS, right);
    ImGui::DockBuilderDockWindow(PANEL_LOG, right);
    ImGui::DockBuilderFinish(dock);
}

// the layout of the Track light window: the file's controls on the left, the photo on the right
void light_layout(ImGuiID dock, bool tweak)
{
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->Size);
    ImGuiID left = 0, right = 0;
    left = ImGui::DockBuilderSplitNode(dock, ImGuiDir_Left, 0.34f, nullptr, &right);
    ImGuiID photo = 0, compare = 0;
    photo = ImGui::DockBuilderSplitNode(right, ImGuiDir_Left, 0.5f, nullptr, &compare);   // the photo and, beside it, the comparison
    if (tweak) {   // an original track: the Tweak panel under the light's controls
        const ImGuiID below = ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.45f, nullptr, &left);
        ImGui::DockBuilderDockWindow(PANEL_TWEAK, below);
    }
    ImGui::DockBuilderDockWindow(PANEL_LIGHT, left);
    ImGui::DockBuilderDockWindow(PANEL_LIVE, photo);
    ImGui::DockBuilderDockWindow(PANEL_LIGHT_PHOTO, photo);   // a tab beside the live view
    ImGui::DockBuilderDockWindow(PANEL_LIGHT_COMPARE, compare);
    ImGui::DockBuilderDockWindow(PANEL_TRACK_MASKS, compare);   // a tab beside the comparison (only an original track draws it)
    ImGui::DockBuilderDockWindow(PANEL_DRIVE, compare);   // and the Retouch's Drive window
    ImGui::DockBuilderDockWindow(PANEL_CHANGES, compare);
    ImGui::DockBuilderDockWindow(PANEL_PROBLEMS, compare);
    ImGui::DockBuilderDockWindow(PANEL_LOG, compare);
    ImGui::DockBuilderFinish(dock);
}

// the layout of a masks project: its facts on the left, the masks (list and view) and the race on the right
void masks_layout(ImGuiID dock, bool tweak)
{
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->Size);
    ImGuiID left = 0, right = 0, race = 0;
    left = ImGui::DockBuilderSplitNode(dock, ImGuiDir_Left, 0.3f, nullptr, &right);
    race = ImGui::DockBuilderSplitNode(right, ImGuiDir_Down, 0.4f, nullptr, &right);   // the masks list, its changes and the view need room above
    if (tweak) {
        const ImGuiID below = ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.4f, nullptr, &left);
        ImGui::DockBuilderDockWindow(PANEL_TWEAK, below);
    }
    ImGui::DockBuilderDockWindow(PANEL_CAR, left);
    ImGui::DockBuilderDockWindow(PANEL_MASKS, right);   // alone above: the list and the view need the room
    ImGui::DockBuilderDockWindow(PANEL_MODEL, race);
    ImGui::DockBuilderDockWindow(PANEL_RACE, race);
    ImGui::DockBuilderDockWindow(PANEL_PREVIEW, race);
    ImGui::DockBuilderDockWindow(PANEL_CHANGES, race);   // a tab beside them
    ImGui::DockBuilderDockWindow(PANEL_FILES, race);
    ImGui::DockBuilderDockWindow(PANEL_PROBLEMS, race);
    ImGui::DockBuilderDockWindow(PANEL_LOG, race);
    ImGui::DockBuilderFinish(dock);
}

// the layout of a whole track: its card, under it the problems and the log
void kit_layout(ImGuiID dock)
{
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->Size);
    ImGuiID top = dock;
    const ImGuiID below = ImGui::DockBuilderSplitNode(top, ImGuiDir_Down, 0.28f, nullptr, &top);
    ImGui::DockBuilderDockWindow(PANEL_KIT, top);
    ImGui::DockBuilderDockWindow(PANEL_SCENERY, top);
    ImGui::DockBuilderDockWindow(PANEL_KIT_ART, top);
    ImGui::DockBuilderDockWindow(PANEL_KIT_SKY, top);
    ImGui::DockBuilderDockWindow(PANEL_TRACK_MASKS, top);
    ImGui::DockBuilderDockWindow(PANEL_LIGHT, top);
    ImGui::DockBuilderDockWindow(PANEL_GAMEPLAY, top);
    ImGui::DockBuilderDockWindow(PANEL_PROBLEMS, below);
    ImGui::DockBuilderDockWindow(PANEL_LOG, below);
    ImGui::DockBuilderDockWindow(PANEL_DRIVE, below);
    ImGui::DockBuilderDockWindow(PANEL_CHANGES, below);
    ImGui::DockBuilderDockWindow(PANEL_FILES, below);
    ImGui::DockBuilderFinish(dock);
}

// a panel a saved layout has no place for (it was made before the panel was in this dock): docked in the node of the first neighbour that sits in this dock
void dock_beside(ImGuiID dock, const char *name, const char *const *neighbours, int n)
{
    const auto node_of = [dock](const char *window) -> ImGuiID {
        const ImGuiWindowSettings *s = ImGui::FindWindowSettingsByID(ImHashStr(window));
        ImGuiDockNode *node = s != nullptr && s->DockId != 0 ? ImGui::DockBuilderGetNode(s->DockId) : nullptr;
        return node != nullptr && ImGui::DockNodeGetRootNode(node)->ID == dock ? node->ID : 0;
    };
    if (node_of(name) != 0) return;
    for (int i = 0; i < n; ++i)
        if (const ImGuiID node = node_of(neighbours[i])) {
            ImGui::DockBuilderDockWindow(name, node);
            return;
        }
}

// 1 when a dock space has no layout yet: a lone leaf with nothing docked in it (a layout kept in the ini file is built before the first frame)
bool dock_is_empty(ImGuiID dock)
{
    const ImGuiDockNode *node = ImGui::DockBuilderGetNode(dock);
    return node == nullptr || (node->ChildNodes[0] == nullptr && node->Windows.Size == 0);
}

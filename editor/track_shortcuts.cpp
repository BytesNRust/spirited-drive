// The track room's keys (track_shortcuts.h), moved out of ui.cpp.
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
#include "dock_layouts.h"
#include "main_menu.h"

#include <algorithm>
#include "track_shortcuts.h"

// the shortcuts, when no text field has the keyboard
void shortcuts(App *a)
{
    const ImGuiIO &io = ImGui::GetIO();
    if (io.WantTextInput || io.KeyCtrl || io.KeyAlt || io.KeySuper) return;   // Cmd+S and the like are not ours
    const double cx = a->view.width / 2.0, cy = a->view.height / 2.0;
    if (ImGui::IsKeyPressed(ImGuiKey_N, false)) app_add_point(a);
    if (ImGui::IsKeyPressed(ImGuiKey_I, false)) app_insert_point(a);
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_X, false)) {
        // with the Scenery panel on screen and an object chosen in it, the key takes the object, not the road's point
        if (a->scenery_sel >= 0 && a->scenery_sel < a->trace.scenery_count && ImGui::GetFrameCount() - a->scenery_frame <= 1) app_scenery_remove(a, a->scenery_sel);
        else app_remove_selection(a);
    }
    const double rotate_step = io.KeyShift ? ROTATE_KEY_STEP_SHIFT : ROTATE_KEY_STEP;   // [ and ]: the selected points rotate about the first
    if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) app_sel_rotate_by(a, -rotate_step);
    if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) app_sel_rotate_by(a, rotate_step);
    if (ImGui::IsKeyPressed(ImGuiKey_B, false)) app_track_zip(a);
    if (ImGui::IsKeyPressed(ImGuiKey_U, false)) app_install(a);
    if (ImGui::IsKeyPressed(ImGuiKey_F, false)) interact_fit(a);
    if (ImGui::IsKeyPressed(ImGuiKey_Equal, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd, false)) interact_zoom(a, cx, cy, VIEW_ZOOM_STEP);
    if (ImGui::IsKeyPressed(ImGuiKey_Minus, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract, false)) interact_zoom(a, cx, cy, 1 / VIEW_ZOOM_STEP);
    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) interact_nudge(a, -INTERACT_NUDGE, 0);
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) interact_nudge(a, INTERACT_NUDGE, 0);
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) interact_nudge(a, 0, INTERACT_NUDGE);
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) interact_nudge(a, 0, -INTERACT_NUDGE);
}

// Save, Undo and Redo on the platform's command key (command_keys.h)
void track_command_keys(App *a)
{
    const CommandKey key = command_key(ImGui::GetIO().WantTextInput);
    if (key == COMMAND_SAVE) app_save(a);
    else if (key == COMMAND_UNDO) app_undo(a);
    else if (key == COMMAND_REDO) app_redo(a);
    else if (key == COMMAND_COPY) app_copy_points(a);
    else if (key == COMMAND_PASTE) app_paste_points(a);
    else if (key == COMMAND_CUT) app_cut_points(a);
    else if (key == COMMAND_SELECT_ALL) app_select_all_points(a);
}

// a track's edit is one step to undo once it is done: no field typed in, no point dragged, no arrow held
bool track_edit_done()
{
    for (int b = 0; b < ImGuiMouseButton_COUNT; ++b)
        if (ImGui::IsMouseDown(b)) return false;
    return !ImGui::IsAnyItemActive() && !ImGui::IsKeyDown(ImGuiKey_LeftArrow) && !ImGui::IsKeyDown(ImGuiKey_RightArrow)
           && !ImGui::IsKeyDown(ImGuiKey_UpArrow) && !ImGui::IsKeyDown(ImGuiKey_DownArrow);
}

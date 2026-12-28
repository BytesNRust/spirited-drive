// The main menu bar and its popups (main_menu.h), moved out of ui.cpp.
#include <cstring>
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
#include "app_car.h"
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
#include "main_menu.h"


// The File menu holds the actions of the room on screen only (Cars, Tracks, the main menu), New before Open: a car's room has no New track, a track's no Open car.
enum FileItem { FILE_NEW_CAR, FILE_CLONE_CAR, FILE_NEW_TRACK, FILE_OPEN_TRACK, FILE_EXPORT_TRACK, FILE_SETTINGS, FILE_OPEN_CAR, FILE_RECENT, FILE_WORKSPACE, FILE_SEPARATOR, FILE_SAVE, FILE_MAIN, FILE_QUIT };

static const char *file_label(FileItem item)
{
    switch (item) {
    case FILE_NEW_CAR: return "New car...";
    case FILE_CLONE_CAR: return "Clone a car...";
    case FILE_NEW_TRACK: return "New track...";
    case FILE_OPEN_TRACK: return "Open track...";
    case FILE_EXPORT_TRACK: return "Clone a track...";
    case FILE_SETTINGS: return "Settings...";
    case FILE_OPEN_CAR: return "Open car...";
    case FILE_RECENT: return "Open recent";
    case FILE_WORKSPACE: return "Workspace";
    case FILE_SAVE: return "Save";
    case FILE_MAIN: return "Main menu";
    case FILE_QUIT: return "Quit";
    case FILE_SEPARATOR: break;
    }
    return "";
}

static int file_items(const App *a, FileItem out[12])
{
    int n = 0;
    const AppRoom room = app_room(a);
    if (room == APP_ROOM_TRACKS) out[n++] = FILE_NEW_TRACK, out[n++] = FILE_OPEN_TRACK, out[n++] = FILE_EXPORT_TRACK, out[n++] = FILE_RECENT;
    if (room == APP_ROOM_CARS) out[n++] = FILE_NEW_CAR, out[n++] = FILE_CLONE_CAR, out[n++] = FILE_OPEN_CAR, out[n++] = FILE_RECENT;
    if (room == APP_ROOM_HUB) out[n++] = FILE_WORKSPACE, out[n++] = FILE_OPEN_CAR, out[n++] = FILE_OPEN_TRACK;   // a project anywhere on disk, the workspace's or not   // the workspace is for both rooms: its menu is the main menu's, not a room's
    out[n++] = FILE_SETTINGS;   // the game, the workspace and the game repo's folder: asked once, changed here
    if (room == APP_ROOM_HUB) out[n++] = FILE_SEPARATOR;
    if (room != APP_ROOM_HUB) out[n++] = FILE_SAVE, out[n++] = FILE_MAIN;
    out[n++] = FILE_QUIT;
    return n;
}

// Open recent: the room's own projects (cars in Cars, tracks in Tracks)
static char g_edit_menu[200];   // the Edit menu's Undo and Redo as last drawn, "Undo: Remove point 3 | Redo" (empty while the menu is closed)

static void recent_menu(App *a)
{
    const int kind = app_room(a) == APP_ROOM_CARS ? RECENT_CAR : RECENT_TRACK;
    int count = 0;
    for (int i = 0; i < a->recent.count; ++i) count += a->recent.kind[i] == kind;
    if (!ImGui::BeginMenu("Open recent", count > 0)) return;
    for (int i = 0; i < a->recent.count; ++i) {
        if (a->recent.kind[i] != kind) continue;
        ImGui::PushID(i);
        if (ImGui::MenuItem(a->recent.dir[i], nullptr, false, recent_present(a->recent.dir[i], a->recent.kind[i]))) app_ask(a, APP_ACT_RECENT, a->recent.dir[i]);
        ImGui::PopID();
    }
    ImGui::EndMenu();
}

static void workspace_menu(App *a)
{
    if (!ImGui::BeginMenu("Workspace")) return;
    if (ImGui::MenuItem("Choose folder...")) app_workspace_pick(a);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("One folder with cars/ and tracks/ in it: Open and New start there, and the start screen lists what it holds");
    if (a->workspace_default[0] != '\0') {
        if (ImGui::MenuItem("Use the default folder", nullptr, false, strcmp(a->workspace, a->workspace_default) != 0)) app_workspace_clear(a);
    } else if (ImGui::MenuItem("No workspace", nullptr, false, a->workspace[0] != '\0')) app_workspace_clear(a);
    if (a->workspace[0] != '\0') {
        ImGui::Separator();
        ImGui::TextDisabled("%s", a->workspace);
    }
    ImGui::EndMenu();
}

void main_menu(App *a)
{
    edit_clipboard_frame();   // before the menu bar can return: the text field the user was in, and an Edit item under way
    g_edit_menu[0] = '\0';   // set again when the Edit menu is open this frame (print-edit)
    if (!ImGui::BeginMainMenuBar()) return;
    const bool file_open = ImGui::BeginMenu("File");
    if (!file_open) ui_probe("menu_file");   // open, the last item is the menu's own
    if (file_open) {
        FileItem items[12];
        const int n = file_items(a, items);
        for (int i = 0; i < n; ++i) {
            const FileItem item = items[i];
            if (item == FILE_SEPARATOR) ImGui::Separator();
            else if (item == FILE_RECENT) recent_menu(a);
            else if (item == FILE_WORKSPACE) workspace_menu(a);
            else if (item == FILE_SAVE) {
                char save_keys[16];
                shortcut_label(save_keys, sizeof save_keys, SHORTCUT_MAC, "S");   // Save is Cmd+S on a Mac, Ctrl+S elsewhere, a car's and a track's
                if (ImGui::MenuItem("Save", save_keys)) app_save(a);
            } else if (item == FILE_MAIN) {
                char keys[16];
                shortcut_label(keys, sizeof keys, SHORTCUT_MAC, "W");
                if (ImGui::MenuItem("Main menu", keys)) app_ask(a, APP_ACT_MAIN, "");
            } else {
                const bool picked = ImGui::MenuItem(file_label(item));
                if (item == FILE_NEW_CAR) ui_probe("menu_new_car");
                if (!picked) continue;
                if (item == FILE_NEW_CAR) app_ask(a, APP_ACT_NEW_EMPTY_CAR, "");
                else if (item == FILE_CLONE_CAR) app_ask(a, APP_ACT_NEW_CAR, "");
                else if (item == FILE_NEW_TRACK) app_ask(a, APP_ACT_NEW, "");
                else if (item == FILE_OPEN_TRACK) app_ask(a, APP_ACT_OPEN, "");
                else if (item == FILE_EXPORT_TRACK) app_ask(a, APP_ACT_EXPORT_TRACK, "");
                else if (item == FILE_SETTINGS) a->settings_dialog = 1;
                else if (item == FILE_OPEN_CAR) app_ask(a, APP_ACT_OPEN_CAR, "");
                else if (item == FILE_QUIT) app_ask(a, APP_ACT_QUIT, "");
            }
        }
        ImGui::EndMenu();
    }
    const bool edit_open = a->kind != APP_KIND_NONE && ImGui::BeginMenu("Edit");
    if (a->kind != APP_KIND_NONE && !edit_open) ui_probe("menu_edit");
    if (edit_open) {
        char undo_keys[16], redo_keys[24];
        shortcut_label(undo_keys, sizeof undo_keys, SHORTCUT_MAC, "Z");
        shortcut_label(redo_keys, sizeof redo_keys, SHORTCUT_MAC, "Shift+Z");
        char undo_text[96] = "Undo", redo_text[96] = "Redo", what[64];   // a track says what it would take back, "Undo: Remove point 3"
        if (a->kind == APP_KIND_TRACK && !a->light_step) {
            track_undo_label(&a->track_undo, &a->project, &a->trace, 0, what, sizeof what);
            if (what[0] != '\0') snprintf(undo_text, sizeof undo_text, "Undo: %s", what);
            track_undo_label(&a->track_undo, &a->project, &a->trace, 1, what, sizeof what);
            if (what[0] != '\0') snprintf(redo_text, sizeof redo_text, "Redo: %s", what);
        }
        if (a->kind == APP_KIND_LIGHT && app_can_undo(a)) snprintf(undo_text, sizeof undo_text, "Undo: brush stroke");
        snprintf(g_edit_menu, sizeof g_edit_menu, "%s | %s", undo_text, redo_text);
        if (ImGui::MenuItem(undo_text, undo_keys, false, app_can_undo(a))) app_undo(a);
        if (ImGui::MenuItem(redo_text, redo_keys, false, app_can_redo(a))) app_redo(a);
        ImGui::Separator();
        static const struct { const char *label, *key; EditAction action; } CLIPBOARD[] = {
            { "Cut", "X", EDIT_CUT }, { "Copy", "C", EDIT_COPY }, { "Paste", "V", EDIT_PASTE }, { "Select all", "A", EDIT_SELECT_ALL } };
        for (const auto &item : CLIPBOARD) {   // on the text field the user was in: it is given back, the chord typed for it; with none, on a track's points
            char keys[16];
            shortcut_label(keys, sizeof keys, SHORTCUT_MAC, item.key);
            const bool field = edit_clipboard_ready() != 0, points = !field && a->kind == APP_KIND_TRACK && (item.action != EDIT_PASTE || a->clip_points != nullptr);
            static const char *const PROBES[] = { "edit_cut", "edit_copy", "edit_paste", "edit_select_all" };
            const bool chosen = ImGui::MenuItem(item.label, keys, false, (field && !edit_clipboard_busy()) || points);
            ui_probe(PROBES[item.action == EDIT_CUT ? 0 : item.action == EDIT_COPY ? 1 : item.action == EDIT_PASTE ? 2 : 3]);
            if (!chosen) continue;
            if (field) edit_clipboard_do(item.action);
            else if (item.action == EDIT_CUT) app_cut_points(a);
            else if (item.action == EDIT_COPY) app_copy_points(a);
            else if (item.action == EDIT_PASTE) app_paste_points(a);
            else app_select_all_points(a);
        }
        ImGui::EndMenu();
    }
    window_menu(a);
    ImGui::EndMainMenuBar();
}

// "Could not open <folder>": the reason an Open, New or recent gave (a->open_error), with OK; a car that is not one says what was looked at and what is missing
void open_error_popup(App *a)
{
    static const char *const NAME = "Could not open";
    if (a->open_error[0] != '\0' && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    ImGui::SetNextWindowSizeConstraints(ImVec2(360, 0), ImVec2(560, 400));
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
    ImGui::TextUnformatted(a->open_error);
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    const bool ok = ImGui::Button("OK");
    ui_probe("open_error_ok");
    if (ok || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        a->open_error[0] = '\0';
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

// a project being read as it opens: said in the middle of the window, which takes nothing else meanwhile, and closes by itself
void open_wait_popup(App *a)
{
    static const char *const NAME = "Opening";
    const char *const wait = app_open_wait(a);
    if (wait != nullptr && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (wait != nullptr) {
        ImGui::Text("%s %c", wait, "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
        ui_probe("opening_project");
    } else ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// a car kit being built as it opens: the wait is what the person is waiting on, so it is said in the middle of the window, and closes by itself
void car_wait_popup(App *a)
{
    static const char *const NAME = "Opening the car";
    const char *const wait = app_car_wait(a);
    if (wait != nullptr && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (wait != nullptr) ImGui::Text("%s %c", wait, "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
    else ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// the question's buttons: the size of the main screen's Open, only the answer Enter gives in the button colour
static bool answer_button(const char *label, const char *probe, bool primary)
{
    if (!primary) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.22f, 0.25f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.29f, 0.29f, 0.33f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.34f, 0.34f, 0.39f, 1.0f));
    }
    const bool pressed = ImGui::Button(label, ImVec2(96, 32));
    ui_probe(probe);
    if (!primary) ImGui::PopStyleColor(3);
    return pressed;
}

// "Save changes to <project> before ...?": Save, Discard, Cancel (Escape, in main.c, is Cancel; Enter is Save, once the question has been on screen a
// frame, so the Enter that chose a menu item cannot answer it)
void confirm_popup(App *a)
{
    static int age = 0;               // frames the question has been up
    static bool save_failed = false;  // the last Save did not write: the question stays, with the reason
    static const char *shown = nullptr;   // the title of the question that is up
    // leaving Studio is asked every time: with nothing unsaved it is only "Quit Studio?" (Quit / Cancel)
    const bool plain_quit = a->confirm == APP_ACT_QUIT && !app_modified(a);
    const char *const NAME = plain_quit ? "Quit Studio" : "Unsaved changes";
    if (a->confirm == APP_ACT_NONE) {
        age = 0;
        save_failed = false;
    } else if (!ImGui::IsPopupOpen(NAME)) {
        ImGui::OpenPopup(NAME);
        shown = NAME;
    }
    ImGui::SetNextWindowSizeConstraints(ImVec2(360, 0), ImVec2(FLT_MAX, FLT_MAX));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24, 20));
    const bool up = shown != nullptr && ImGui::BeginPopupModal(shown, nullptr, ImGuiWindowFlags_AlwaysAutoResize);   // the name it was opened with, also while it is closed by an answer
    ImGui::PopStyleVar();
    if (!up) return;
    {
        const ImVec2 at = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
        ui_probe_rect("confirm_modal", at.x, at.y, size.x, size.y);
    }
    if (a->confirm == APP_ACT_NONE) {   // answered elsewhere (Escape)
        ImGui::CloseCurrentPopup();
    } else if (plain_quit) {
        ++age;
        ImGui::TextUnformatted("Your changes are saved.");
        ui_probe("confirm_saved");
        ImGui::Dummy(ImVec2(0, 8));
        int answer = -1;
        if (answer_button("Quit", "confirm_quit", true)) answer = APP_ANSWER_DISCARD;   // nothing to save: it goes on
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (answer_button("Cancel", "confirm_cancel", false)) answer = APP_ANSWER_CANCEL;
        if (age > 1 && ImGui::IsKeyPressed(ImGuiKey_Enter, false)) answer = APP_ANSWER_DISCARD;
        if (answer >= 0) {
            app_answer(a, answer);
            ImGui::CloseCurrentPopup();
        }
    } else {
        ++age;
        const char *then = a->confirm == APP_ACT_QUIT ? "quitting" : a->confirm == APP_ACT_NEW || a->confirm == APP_ACT_NEW_AT ? "starting a new track"
                                                                                                                              : a->confirm == APP_ACT_NEW_CAR ? "cloning a car"
                                                                                                                              : a->confirm == APP_ACT_NEW_EMPTY_CAR ? "making a new car"
                                                                                                                              : a->confirm == APP_ACT_EXPORT_TRACK ? "cloning a track"
                                                                                                                              : a->confirm == APP_ACT_LIGHT_AT ? "choosing another light folder"
                                                                                                                                                               : a->confirm == APP_ACT_MAIN ? "going to the main menu"
                                                                                                                                                               : "opening another project";
        ImGui::Text("Save the changes to \"%s\" before %s?", a->kind == APP_KIND_CAR ? a->car.info.id : a->kind == APP_KIND_LIGHT ? "the light file" : a->kind == APP_KIND_KIT ? (strrchr(a->dir, '/') ? strrchr(a->dir, '/') + 1 : a->dir) : a->project.id, then);
        ImGui::Dummy(ImVec2(0, 8));
        int answer = -1;
        if (answer_button("Save", "confirm_save", true)) answer = APP_ANSWER_SAVE;
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (answer_button("Discard", "confirm_discard", false)) answer = APP_ANSWER_DISCARD;
        ImGui::SameLine();
        if (answer_button("Cancel", "confirm_cancel", false)) answer = APP_ANSWER_CANCEL;
        if (age > 1 && ImGui::IsKeyPressed(ImGuiKey_Enter, false)) answer = APP_ANSWER_SAVE;
        if (answer >= 0) {
            app_answer(a, answer);
            save_failed = answer == APP_ANSWER_SAVE && a->confirm != APP_ACT_NONE;
            if (a->confirm == APP_ACT_NONE) ImGui::CloseCurrentPopup();
        }
        if (save_failed) ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%s", a->status);
    }
    ImGui::EndPopup();
}


const char *main_menu_edit_text(void) { return g_edit_menu; }

void ui_print_menu(const App *a)
{
    FileItem items[12];
    const int n = file_items(a, items);
    const AppRoom room = app_room(a);
    printf("room: %s\nfile:", room == APP_ROOM_CARS ? "cars" : room == APP_ROOM_TRACKS ? "tracks" : "hub");
    for (int i = 0; i < n; ++i)
        if (items[i] != FILE_SEPARATOR) printf("%s%s", i == 0 ? " " : " | ", file_label(items[i]));
    printf("\n");
}

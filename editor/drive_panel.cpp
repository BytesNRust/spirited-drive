// The track's Drive window (panels.h): Test drive, the game in its window on the open track as a time trial, with the car and the look picked here.
#include "panels.h"

#include "help_marker.h"
extern "C" {
#include "app_light.h"
}
#include "ui_probe.h"

#include "imgui.h"
#include "imgui_internal.h"   // MarkIniSettingsDirty: the car is kept with the editor's settings

#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const PANEL_DRIVE = "Drive";

namespace {

const ImVec4 BAD_TEXT(1.0f, 0.35f, 0.35f, 1.0f);

void bad_text(const char *text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, BAD_TEXT);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

// the car the player drives: the game's car menu, in its order; the pick is the editor's setting (ui.cpp keeps it in the ini)
void car_combo(App *a)
{
    const ExportCar *now = car_race_menu_car(a->drive_pick);
    ImGui::TextUnformatted("Car");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-FLT_MIN);   // the rest of the line: the tab is narrow beside Road profile at 960 x 600
    if (ImGui::BeginCombo("##drivecar", now != nullptr ? now->label : "")) {
        for (int pick = 0; pick <= EXPORT_WARRIOR_MODEL; ++pick) {   // the eight, then the Warrior's number
            const ExportCar *car = car_race_menu_car(pick);
            if (car != nullptr && ImGui::Selectable(car->label, pick == a->drive_pick)) {
                a->drive_pick = pick;
                ImGui::MarkIniSettingsDirty();
            }
        }
        ImGui::EndCombo();
    }
}

// one line: what the run is doing, or how the last one ended, or why the button refused
void state_line(const App *a, const char *refused)
{
    const RaceJob &j = a->race;
    if (car_race_installing(&j)) {
        ImGui::TextUnformatted("Installing...");
    } else if (car_race_busy(&j)) {
        if (j.piece_track > 0) ImGui::Text("Running: the game took %s as track %d", j.piece, j.piece_track);
        else if (j.piece_track < 0) bad_text(j.piece_line);
        else ImGui::TextUnformatted("Running: the game is loading the track");
    } else if (refused[0] != '\0') {
        bad_text(refused);
    } else if (j.finished && j.piece[0] != '\0' && app_drive_run_here(a)) {
        if (j.ok) ImGui::TextDisabled("%s", j.summary);
        else bad_text(j.summary);
    }
}

// a track Retouch's one Drive: the game on the track at the node looked at, following the edits without Save (app_light.h)
void retouch_drive(App *a)
{
    LightUi &ui = a->light;
    const bool running = app_light_drive_running(a);
    ImGui::BeginDisabled(!ui.open);
    if (ImGui::Button(running ? "Stop" : "Drive")) {
        if (running) app_light_drive_stop(a);
        else app_light_drive(a);
    }
    ui_probe("drive_panel_go");
    ImGui::EndDisabled();
    ImGui::SameLine();
    help_marker("Drive opens the game in a window of its own on this track, with the car at the node the Track light looks at. Every edit of the light reaches it within a second, without Save, "
                "and it starts again when you change the node, time, weather, car, race or look. In the game's window: the + cross shows what the mouse points at, F10 holds the car or "
                "lets it go, F11 copies a brightness line for the node.");
    const RaceLook before = *app_retouch_look(a);
    const int pick_before = a->drive_pick, race_before = a->drive_race;
    car_combo(a);
    static const char *const RACES[] = { "Time trial", "Head to head", "Single race" };
    ImGui::TextUnformatted("Race");
    for (int i = 0; i < 3; ++i) {
        ImGui::SameLine();
        if (ImGui::RadioButton(RACES[i], a->drive_race == i)) a->drive_race = i;
        char probe[24];
        snprintf(probe, sizeof probe, "drive_panel_race_%d", i);
        ui_probe(probe);
    }
    ImGui::TextUnformatted("Time");
    for (int t = 0; t < LT_TIMES; ++t) {
        ImGui::SameLine();
        if (ImGui::RadioButton(light_ui_time_name(t), ui.time == t) && ui.time != t) app_light_select(a, ui.track, t);
        char probe[24];
        snprintf(probe, sizeof probe, "drive_panel_time_%c", light_ui_time_letter(t));
        ui_probe(probe);
    }
    ImGui::TextUnformatted("Weather");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(120.0f);
    if (ImGui::BeginCombo("##retouchweather", light_drive_weather_name(ui.weather))) {
        for (int w = 0; w < LIGHT_DRIVE_WEATHERS; ++w) {
            if (ImGui::Selectable(light_drive_weather_name(w), w == ui.weather)) app_light_set_weather(a, w);
            char probe[40];
            snprintf(probe, sizeof probe, "drive_panel_weather_%s", light_drive_weather_name(w));
            ui_probe(probe);
        }
        ImGui::EndCombo();
    }
    ui_probe("drive_panel_weather");
    race_look_controls(app_retouch_look(a), false);
    if (a->drive_pick != pick_before || a->drive_race != race_before || memcmp(&before, app_retouch_look(a), sizeof before) != 0) app_light_drive_again(a);
    if (running) ImGui::TextDisabled("drive running: %s, node %u", ui.drive.track, ui.drive.node);
    else if (ui.error[0] != '\0') bad_text(ui.error);
}

}   // namespace

void drive_panel(App *a)
{
    static char refused[APP_MSG];   // the last click's refusal, until the next click or another project
    static char refused_dir[APP_PATH];
    if (strcmp(refused_dir, a->dir) != 0) refused[0] = '\0';
    const ImGuiID beside = panels_problems_dock();
    if (beside != 0) ImGui::SetNextWindowDockID(beside, ImGuiCond_FirstUseEver);   // a layout kept from before this window: a tab beside Problems
    const bool open = ImGui::Begin(PANEL_DRIVE);
    if (open && app_live_retouch(a)) retouch_drive(a);
    else if (open) {
        const bool busy = car_race_busy(&a->race);
        ImGui::BeginDisabled(busy || app_install_busy(a));   // nor while Install writes the player folder
        if (ImGui::Button("Drive")) {
            refused[0] = '\0';
            if (!app_test_drive(a)) snprintf(refused, sizeof refused, "%s", a->status);
            snprintf(refused_dir, sizeof refused_dir, "%s", a->dir);
        }
        ui_probe("drive_panel_go");
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!busy);
        if (ImGui::Button("Stop")) app_race_stop(a);
        ImGui::EndDisabled();
        ImGui::SameLine();
        help_marker("Drive builds the track, installs it into a scratch player folder (yours and its mods are not touched) and runs the game on it in its "
                    "window: a time trial with the car picked here. A track with red problems, or too short for a stage, is not run: Problems says why. "
                    "Close the game's window or press Stop to end it.");
        ImGui::BeginDisabled(busy || app_install_busy(a));   // the buttons first, the car under them: the tab is narrow at 960 x 600
        car_combo(a);
        ImGui::EndDisabled();
        state_line(a, refused);
        ImGui::BeginDisabled(busy);
        race_look_controls(&a->race_look);
        ImGui::EndDisabled();
    }
    ImGui::End();
}

// The Drive dialog (app_drive_open): the track and the car of a test drive, each one of the game's or a project of the workspace, the look, and the button. The choice is kept
// per project (<project>/studio/drive.ini); the open project says Tested when its last build is the one a drive ended well on.
namespace {

/* the "Installed" section of a combo: the player's installed pieces, each by its card's name (the id keeps two of one name apart) */
void installed_items(const RaceModTrack *list, int n, char *id, size_t cap, int *own)
{
    if (n > 0) ImGui::SeparatorText("Installed");
    for (int i = 0; i < n; ++i) {
        ImGui::PushID(list[i].id);
        if (ImGui::Selectable(list[i].label, *own == DRIVE_INSTALLED && strcmp(id, list[i].id) == 0)) snprintf(id, cap, "%s", list[i].id), *own = DRIVE_INSTALLED;
        ImGui::PopID();
    }
}

// the open project's side of the choice: its name, not a list (app_drive.c keeps it the open one)
void fixed_piece(const char *label, const char *name, const char *probe)
{
    ImGui::TextUnformatted(label);
    ImGui::SameLine(80.0f);
    ImGui::TextUnformatted(name);
    ui_probe(probe);
}

void dialog_track_combo(App *a)
{
    DriveChoice &c = a->drive;
    const char *now = c.track[0] == '\0' ? "" : c.track_own ? c.track : car_race_track_label(c.track);
    for (int i = 0; c.track_own == DRIVE_INSTALLED && i < a->drive_track_n; ++i)
        if (strcmp(a->drive_tracks[i].id, c.track) == 0) now = a->drive_tracks[i].label;
    ImGui::TextUnformatted("Track");
    ImGui::SameLine(80.0f);
    ImGui::SetNextItemWidth(260.0f);
    if (ImGui::BeginCombo("##dtrack", now, ImGuiComboFlags_HeightLargest)) {
        for (int i = 0; i < car_race_track_count(); ++i) {
            const RaceTrack *t = car_race_track(i);
            if (ImGui::Selectable(t->label, c.track_own == DRIVE_GAME && strcmp(c.track, t->stem) == 0)) snprintf(c.track, sizeof c.track, "%s", t->stem), c.track_own = DRIVE_GAME;
        }
        if (a->workspace_list.tracks > 0) ImGui::SeparatorText("Workspace");
        for (int i = 0; i < a->workspace_list.tracks; ++i)
            if (ImGui::Selectable(a->workspace_list.track[i], c.track_own == DRIVE_WORKSPACE && strcmp(c.track, a->workspace_list.track[i]) == 0)) snprintf(c.track, sizeof c.track, "%s", a->workspace_list.track[i]), c.track_own = DRIVE_WORKSPACE;
        installed_items(a->drive_tracks, a->drive_track_n, c.track, sizeof c.track, &c.track_own);
        ImGui::EndCombo();
    }
}

void dialog_car_combo(App *a)
{
    DriveChoice &c = a->drive;
    const ExportCar *game_car = c.car_own || c.car[0] == '\0' ? nullptr : car_race_menu_car(atoi(c.car));
    const char *now = c.car[0] == '\0' ? "" : c.car_own ? c.car : game_car != nullptr ? game_car->label : "";
    for (int i = 0; c.car_own == DRIVE_INSTALLED && i < a->drive_car_n; ++i)
        if (strcmp(a->drive_cars[i].id, c.car) == 0) now = a->drive_cars[i].label;
    ImGui::TextUnformatted("Car");
    ImGui::SameLine(80.0f);
    ImGui::SetNextItemWidth(260.0f);
    const bool open = ImGui::BeginCombo("##dcar", now, ImGuiComboFlags_HeightLargest);
    if (!open) ui_probe("drive_car");
    if (open) {
        for (int pick = 0; pick <= EXPORT_WARRIOR_MODEL; ++pick) {
            const ExportCar *car = car_race_menu_car(pick);
            char number[8];
            snprintf(number, sizeof number, "%d", pick);
            if (car != nullptr && ImGui::Selectable(car->label, c.car_own == DRIVE_GAME && strcmp(c.car, number) == 0)) snprintf(c.car, sizeof c.car, "%s", number), c.car_own = DRIVE_GAME;
        }
        if (a->workspace_list.cars > 0) ImGui::SeparatorText("Workspace");
        for (int i = 0; i < a->workspace_list.cars; ++i)
            if (ImGui::Selectable(a->workspace_list.car[i], c.car_own == DRIVE_WORKSPACE && strcmp(c.car, a->workspace_list.car[i]) == 0)) snprintf(c.car, sizeof c.car, "%s", a->workspace_list.car[i]), c.car_own = DRIVE_WORKSPACE;
        installed_items(a->drive_cars, a->drive_car_n, c.car, sizeof c.car, &c.car_own);
        ImGui::EndCombo();
    }
}

}   // namespace

void drive_dialog(App *a)
{
    static const char *const NAME = "Drive##drivedialog";   // ##drivedialog: the panel's window is also called Drive
    if (a->drive_dialog && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (!a->drive_dialog) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    const bool building = a->build_again != nullptr;   // said here: a second popup over this one would close it
    const bool busy = car_race_busy(&a->race) || app_install_busy(a) || building;
    ImGui::BeginDisabled(busy);
    const DriveChoice before = a->drive;
    if (a->kind == APP_KIND_CAR) {   // editing a car: it is the one driven, on the track picked; editing a track, the other way round
        dialog_track_combo(a);
        fixed_piece("Car", a->drive.car, "drive_fixed_car");
    } else {
        fixed_piece("Track", a->drive.track, "drive_fixed_track");
        dialog_car_combo(a);
    }
    if (memcmp(&before, &a->drive, sizeof before) != 0) app_drive_refresh(a);   // another track or car: Tested is about that choice
    ImGui::TextUnformatted("Time");
    ImGui::SameLine(80.0f);
    if (ImGui::RadioButton("Day", a->drive.night == 0)) a->drive.night = 0;
    ImGui::SameLine();
    if (ImGui::RadioButton("Night", a->drive.night != 0)) a->drive.night = 1;
    ImGui::TextUnformatted("Race");
    static const char *const RACES[] = { "Time trial", "Head to head", "Single race" };
    for (int i = 0; i < 3; ++i) {
        ImGui::SameLine(i == 0 ? 80.0f : 0.0f);
        if (ImGui::RadioButton(RACES[i], a->drive.race == i)) a->drive.race = i;
        char probe[16];
        snprintf(probe, sizeof probe, "drive_race_%d", i);
        ui_probe(probe);
    }
    race_look_controls(&a->race_look);
    ImGui::EndDisabled();
    if (app_drive_tested(a)) ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "Tested: this build was driven to its end");
    state_line(a, "");
    if (building) ImGui::Text("Building the track... %c", "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
    ImGui::BeginDisabled(busy);
    if (ImGui::Button("Drive")) app_drive_start(a);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!busy || building);
    if (ImGui::Button("Stop")) app_race_stop(a);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Close")) a->drive_dialog = 0;
    ui_probe("drive_close");
    if (a->status[0] != '\0' && strncmp(a->status, "drive:", 6) == 0) bad_text(a->status);
    ImGui::EndPopup();
}

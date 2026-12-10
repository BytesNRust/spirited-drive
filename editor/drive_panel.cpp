// The track's Drive window (panels.h): Test drive, the game in its window on the open track as a time trial, with the car and the look picked here.
#include "panels.h"

#include "help_marker.h"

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

}   // namespace

void drive_panel(App *a)
{
    static char refused[APP_MSG];   // the last click's refusal, until the next click or another project
    static char refused_dir[APP_PATH];
    if (strcmp(refused_dir, a->dir) != 0) refused[0] = '\0';
    const ImGuiID beside = panels_limits_dock();
    if (beside != 0) ImGui::SetNextWindowDockID(beside, ImGuiCond_FirstUseEver);   // a layout kept from before this window: a tab beside Limits
    if (ImGui::Begin(PANEL_DRIVE)) {
        const bool busy = car_race_busy(&a->race);
        ImGui::BeginDisabled(busy || app_install_busy(a));   // nor while Install writes the player folder
        if (ImGui::Button("Test drive")) {
            refused[0] = '\0';
            if (!app_test_drive(a)) snprintf(refused, sizeof refused, "%s", a->status);
            snprintf(refused_dir, sizeof refused_dir, "%s", a->dir);
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!busy);
        if (ImGui::Button("Stop")) app_race_stop(a);
        ImGui::EndDisabled();
        ImGui::SameLine();
        help_marker("Test drive builds the track, installs it into a scratch player folder (yours and its mods are not touched) and runs the game on it in its "
                    "window: a time trial with the car picked here. A track with red problems, or too short for a stage, is not run: Problems says why. "
                    "Close the game's window or press Stop to end it.");
        ImGui::BeginDisabled(busy || app_install_busy(a));   // the buttons first, the car under them: the tab is narrow at 960 x 600
        car_combo(a);
        ImGui::EndDisabled();
        state_line(a, refused);
        ImGui::BeginDisabled(busy);
        race_look_controls(&a->race_look);
        ImGui::EndDisabled();
        const RaceJob &j = a->race;
        if ((j.log != nullptr && j.log_len > 0) || (j.run.log != nullptr && j.run.log_len > 0)) {
            if (ImGui::CollapsingHeader("The game's log###drivelog")) {   // folded: the state line says how it went
                if (ImGui::BeginChild("drivelog", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
                    ImGui::PushTextWrapPos(0.0f);   // wrapped at the panel's edge: a long line of the log is not cut
                    if (j.log != nullptr) ImGui::TextUnformatted(j.log, j.log + j.log_len);
                    if (j.run.log != nullptr) ImGui::TextUnformatted(j.run.log, j.run.log + j.run.log_len);
                    ImGui::PopTextWrapPos();
                }
                ImGui::EndChild();
            }
        }
    }
    ImGui::End();
}

// The Drive dialog (app_drive_open): the track and the car of a test drive, each one of the game's or a project of the workspace, the look, and the button. The choice is kept
// per project (<project>/studio/drive.ini); the open project says Tested when its last build is the one a drive ended well on.
namespace {

void dialog_track_combo(App *a)
{
    DriveChoice &c = a->drive;
    const char *now = c.track[0] == '\0' ? "" : c.track_own ? c.track : car_race_track_label(c.track);
    ImGui::TextUnformatted("Track");
    ImGui::SameLine(80.0f);
    ImGui::SetNextItemWidth(260.0f);
    if (ImGui::BeginCombo("##dtrack", now)) {
        for (int i = 0; i < car_race_track_count(); ++i) {
            const RaceTrack *t = car_race_track(i);
            if (ImGui::Selectable(t->label, !c.track_own && strcmp(c.track, t->stem) == 0)) snprintf(c.track, sizeof c.track, "%s", t->stem), c.track_own = 0;
        }
        if (a->workspace_list.tracks > 0) ImGui::SeparatorText("Workspace");
        for (int i = 0; i < a->workspace_list.tracks; ++i)
            if (ImGui::Selectable(a->workspace_list.track[i], c.track_own && strcmp(c.track, a->workspace_list.track[i]) == 0)) snprintf(c.track, sizeof c.track, "%s", a->workspace_list.track[i]), c.track_own = 1;
        ImGui::EndCombo();
    }
}

void dialog_car_combo(App *a)
{
    DriveChoice &c = a->drive;
    const ExportCar *game_car = c.car_own || c.car[0] == '\0' ? nullptr : car_race_menu_car(atoi(c.car));
    const char *now = c.car[0] == '\0' ? "" : c.car_own ? c.car : game_car != nullptr ? game_car->label : "";
    ImGui::TextUnformatted("Car");
    ImGui::SameLine(80.0f);
    ImGui::SetNextItemWidth(260.0f);
    if (ImGui::BeginCombo("##dcar", now)) {
        for (int pick = 0; pick <= EXPORT_WARRIOR_MODEL; ++pick) {
            const ExportCar *car = car_race_menu_car(pick);
            char number[8];
            snprintf(number, sizeof number, "%d", pick);
            if (car != nullptr && ImGui::Selectable(car->label, !c.car_own && strcmp(c.car, number) == 0)) snprintf(c.car, sizeof c.car, "%s", number), c.car_own = 0;
        }
        if (a->workspace_list.cars > 0) ImGui::SeparatorText("Workspace");
        for (int i = 0; i < a->workspace_list.cars; ++i)
            if (ImGui::Selectable(a->workspace_list.car[i], c.car_own && strcmp(c.car, a->workspace_list.car[i]) == 0)) snprintf(c.car, sizeof c.car, "%s", a->workspace_list.car[i]), c.car_own = 1;
        ImGui::EndCombo();
    }
}

}   // namespace

void drive_dialog(App *a)
{
    static const char *const NAME = "Test drive##drivedialog";   // not "Drive": that is the panel's window
    if (a->drive_dialog && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (!a->drive_dialog) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    const bool busy = car_race_busy(&a->race) || app_install_busy(a);
    ImGui::BeginDisabled(busy);
    const DriveChoice before = a->drive;
    dialog_track_combo(a);
    dialog_car_combo(a);
    if (memcmp(&before, &a->drive, sizeof before) != 0) app_drive_refresh(a);   // another track or car: Tested is about that choice
    ImGui::TextUnformatted("Time");
    ImGui::SameLine(80.0f);
    if (ImGui::RadioButton("Day", a->drive.night == 0)) a->drive.night = 0;
    ImGui::SameLine();
    if (ImGui::RadioButton("Night", a->drive.night != 0)) a->drive.night = 1;
    race_look_controls(&a->race_look);
    ImGui::EndDisabled();
    if (app_drive_tested(a)) ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "Tested: this build was driven to its end");
    state_line(a, "");
    ImGui::BeginDisabled(busy);
    if (ImGui::Button("Test drive")) app_drive_start(a);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!busy);
    if (ImGui::Button("Stop")) app_race_stop(a);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Close")) a->drive_dialog = 0;
    if (a->status[0] != '\0' && strncmp(a->status, "drive:", 6) == 0) bad_text(a->status);
    ImGui::EndPopup();
}

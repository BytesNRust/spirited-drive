#include "project_bar.h"

#include "help_marker.h"
#include "panels.h"
#include "step_nav.h"
#include "ui_probe.h"

#include "imgui.h"
#include "imgui_internal.h"   // BeginViewportSideBar

#include <stdio.h>

namespace {

// a menu item with the reason it is greyed (or its tooltip) on hover, and its probe name
bool deliver_item(const char *label, const char *probe, bool enabled, const char *why, const char *tip)
{
    const bool chosen = ImGui::MenuItem(label, nullptr, false, enabled);
    ui_probe(probe);
    if (!enabled) why_disabled(why);
    else if (tip != nullptr && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip);
    return chosen;
}

// the track's and the kit car's package: Zip makes it, Install for testing puts it in the game's player folder
void package_items(App *a, bool track)
{
    const bool building = track ? (app_install_busy(a) || car_race_installing(&a->race)) : (app_car_building(a) || app_install_busy(a));
    const char *zip_why = track ? "The game is installing a package: Zip waits for it to finish."
                                : app_car_building(a) ? "The car is being built" : "The game is installing a package: Zip waits for it to finish.";
    const char *zip_tip = track ? nullptr : "Make the car from this project's files: build/piece and build/<id>.zip (save what you changed first)";
    if (deliver_item("Zip", track ? "track_build" : "build", !building, zip_why, zip_tip)) app_build(a);
    const char *install_why = track ? (a->zip[0] == '\0' ? "Build first: Install puts the package Build makes in the game's player folder."
                                       : app_install_busy(a) ? "The game is already installing a package."
                                       : car_race_busy(&a->race) ? "A drive is running: Install waits for it to end." : nullptr)
                                    : (app_car_building(a) || app_install_busy(a)) ? (app_install_busy(a) ? "The game is installing the package" : "The car is being built") : nullptr;
    if (deliver_item("Install for testing", track ? "track_install" : "install", install_why == nullptr, install_why,
                     track ? nullptr : "Install the last build in the game (Build first)"))
        app_install(a);
}

void tweak_items(App *a)
{
    if (deliver_item("Zip of the tweak", "tweak_pack", true, nullptr,
                     "Check, then zip what differs from the game into the tweak's build/ folder, to share. Body colors and a track's tunnel and snow facts go to the game repo only"))
        app_tweak_pack(a);
    if (deliver_item("Game repo...", "tweak_apply", true, nullptr,
                     app_repo_data(a)[0] == '\0' ? "Asks for the game repo's folder, once"
                                                 : "Write the changed files into the game repo's data/ (and the colors into core/formats/car_paint.c); nothing is committed"))
        app_tweak_apply_open(a);
}

// what the open project's check says now: the problems a track's road has now, the findings of a kit's last check; -1 when there is nothing to count yet
int problem_total(const App *a, int *red)
{
    *red = 0;
    if (a->kind == APP_KIND_TRACK) {
        if (!a->road_made) return -1;
        for (int i = 0; i < a->problem_count; ++i) *red += a->problems[i].red;
        return a->problem_count;
    }
    if (a->kind == APP_KIND_CAR && app_car_is_kit(a) && a->car_build.checked) {
        *red = (int)car_check_count(&a->car_build.list, CAR_CHECK_ERROR);
        return (int)a->car_build.list.count;
    }
    return -1;
}

// Drive is for a track and a kit car of the workspace (the Drive dialog says the rest)
bool can_drive(const App *a) { return a->kind == APP_KIND_TRACK || (a->kind == APP_KIND_CAR && app_car_is_kit(a)); }

}   // namespace

void project_bar_draw(App *a)
{
    if (a->kind == APP_KIND_NONE) return;
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
    if (ImGui::BeginViewportSideBar("##project_bar", ImGui::GetMainViewport(), ImGuiDir_Up, ImGui::GetFrameHeight(), flags)) {
        if (ImGui::BeginMenuBar()) {
            const bool no_undo = a->kind == APP_KIND_LIGHT;   // the Track light window's changes are not steps to take back: Save writes them
            const char *undo_why = no_undo ? "This project has no undo" : "Nothing to undo";
            const char *redo_why = no_undo ? "This project has no undo" : "Nothing to redo";
            ImGui::BeginDisabled(!app_can_undo(a));
            if (ImGui::SmallButton("Undo")) app_undo(a);
            ui_probe("undo");
            ImGui::EndDisabled();
            why_disabled(app_can_undo(a) ? nullptr : undo_why);
            ImGui::BeginDisabled(!app_can_redo(a));
            if (ImGui::SmallButton("Redo")) app_redo(a);
            ui_probe("redo");
            ImGui::EndDisabled();
            why_disabled(app_can_redo(a) ? nullptr : redo_why);
            ImGui::TextDisabled("|");

            const bool modified = app_modified(a) != 0;
            ImGui::BeginDisabled(!modified);
            if (ImGui::SmallButton("Save")) app_save(a);
            ui_probe("save");
            ImGui::EndDisabled();
            why_disabled(modified ? nullptr : "Nothing to save");
            if (can_drive(a)) {
                if (ImGui::SmallButton("Drive") || ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_R, ImGuiInputFlags_RouteGlobal)) app_drive_open(a);
                ui_probe("drive");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Drive this project in the game: pick the track and the car (Cmd+R)");
            }
            int red = 0;
            const int total = problem_total(a, &red);
            if (total >= 0) {   // the traffic light of Check: the count, red when one is a must-fix, amber for the rest; a click goes to Problems
                const ImVec4 colour = red > 0 ? ImVec4(1.0f, 0.4f, 0.4f, 1.0f) : total > 0 ? ImVec4(1.0f, 0.75f, 0.3f, 1.0f) : ImVec4(0.45f, 0.85f, 0.45f, 1.0f);
                char label[40];
                if (total == 0) snprintf(label, sizeof label, "No problems");
                else snprintf(label, sizeof label, "%d problem%s", total, total == 1 ? "" : "s");
                ImGui::PushStyleColor(ImGuiCol_Text, colour);
                if (ImGui::SmallButton(label)) ImGui::SetWindowFocus(PANEL_PROBLEMS);
                ImGui::PopStyleColor();
                ui_probe("check_count");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("What Check found: click to see it in Problems");
            }
            ImGui::TextDisabled("|");

            if (a->kind == APP_KIND_CAR && app_car_is_kit(a)) {   // the kit's check: what is wrong before a build
                const bool traffic = [&] { const ExportCar *c = app_car_is_original(a) ? car_race_original_of(&a->car) : nullptr; return c != nullptr && c->kind != EXPORT_DRIVABLE; }();
                ImGui::BeginDisabled(app_car_building(a) || app_install_busy(a));
                if (ImGui::SmallButton("Check")) app_check(a);
                ui_probe("check");
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                    ImGui::SetTooltip("%s", app_car_building(a) ? "The car is being built or checked" : traffic ? "Looks for what is wrong with this car's masks and model (nothing is built or installed); a list of findings appears below" : "What is wrong with this kit before a build: the model, its wheels, its masks (save what you changed first)");
            }
            if (app_tweak_active(a)) {
                if (ImGui::SmallButton("Check tweak")) app_tweak_check(a);
                ui_probe("tweak_check");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Make the tweak again from the project and look for what is wrong with it (no game needed)");
            }

            const bool package = a->kind == APP_KIND_TRACK || (a->kind == APP_KIND_CAR && app_car_is_kit(a) && !app_car_is_original(a));
            if (package || app_tweak_active(a)) {
                const bool open = ImGui::BeginMenu("Deliver");
                ui_probe("deliver");
                if (open) {
                    if (package) package_items(a, a->kind == APP_KIND_TRACK);
                    if (app_tweak_active(a)) tweak_items(a);
                    ImGui::EndMenu();
                }
            }
            step_nav_items(a);
            ImGui::EndMenuBar();
        }
    }
    ImGui::End();
}

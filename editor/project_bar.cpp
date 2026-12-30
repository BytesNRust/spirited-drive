#include "project_bar.h"

#include "help_marker.h"
#include "panels.h"
#include "step_nav.h"
#include "ui_probe.h"

extern "C" {
#include "library.h"
}
#include "app_job.h"

#include "imgui.h"
#include "imgui_internal.h"   // BeginViewportSideBar


#include <stdio.h>
#include <string.h>
#include <string>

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
    const char *zip_tip = track ? nullptr : "A table of what the zip holds and where each file comes from, then Write zip: build/<id>.zip (save what you changed first)";
    const bool imported = a->kind == APP_KIND_IMPORT;   // Zip and Install build it
    if (deliver_item("Zip", track ? "track_build" : "build", !building, zip_why, imported ? "A table of what the zip holds and where each file comes from, then Write zip: none of the CD's files goes in it" : zip_tip)) {
        if (track) app_track_zip(a);
        else app_zip_ask(a);   // a car's zip holds files made from the CD's: the table of them comes first
    }
    const char *install_why = track ? (a->zip[0] == '\0' && !imported ? "Zip first (Deliver > Zip): Install puts that zip in the game's player folder."
                                       : app_install_busy(a) ? "The game is already installing a package."
                                       : car_race_busy(&a->race) ? "A drive is running: Install waits for it to end." : nullptr)
                                    : (app_car_building(a) || app_install_busy(a)) ? (app_install_busy(a) ? "The game is installing the package" : "The car is being built") : nullptr;
    if (deliver_item("Install for testing", track ? "track_install" : "install", install_why == nullptr, install_why,
                     track ? nullptr : "Install the last zip in the game (Zip first)"))
        app_install(a);
}

void tweak_items(App *a)
{
    if (deliver_item("Zip of the tweak", "tweak_pack", true, nullptr,
                     "Check, then zip what differs from the game into the tweak's build/ folder, to share. Body colors and a track's tunnel and snow facts go to the game repo only"))
        app_tweak_zip_start(a);
    if (app_developer(a) &&   // developer mode only (Settings)
        deliver_item("Game repo...", "tweak_apply", true, nullptr,
                     app_repo_data(a)[0] == '\0' ? "Asks for the game repo's folder, once"
                                                 : "Write the changed files into the game repo's data/ (and the colors into core/formats/car_paint.c); nothing is committed"))
        app_tweak_apply_open_start(a);
}

// what the open project's check says now: a track's problems are live; for a car or a track tweak, the findings of its last check plus one when its tweak's check failed; -1 when nothing was checked yet
int problem_total(App *a, int *red)
{
    *red = 0;
    if (a->kind == APP_KIND_TRACK) return track_problem_total(a, red);
    if (a->kind == APP_KIND_KIT) {
        if (!a->kit_checked) return -1;
        int notes = 0;
        (void)app_kit_size_notes(a, &notes);
        *red = a->kit_check_why[0] != '\0';
        return *red + notes;
    }
    const bool kit_checked = a->kind == APP_KIND_CAR && app_car_is_kit(a) && a->car_build.checked;
    const bool tweak_checked = app_tweak_active(a) && a->tweak_report[0] != '\0';
    if (!kit_checked && !tweak_checked) return -1;
    int total = 0;
    if (kit_checked) {
        *red = (int)car_check_count(&a->car_build.list, CAR_CHECK_ERROR);
        total = (int)a->car_build.list.count;
    }
    if (tweak_checked && strcmp(a->tweak_report, "ok") != 0) ++*red, ++total;   // the tweak's report says what failed (Problems panel)
    return total;
}

// a car's Check: the kit's check (a kit or a traffic car) and the tweak's (the one that needs no game), run from the one button
bool car_checkable(const App *a) { return app_tweak_active(a) || (a->kind == APP_KIND_CAR && app_car_is_kit(a)); }

// Drive is for a track and a kit car of the workspace (the Drive dialog says the rest)
bool can_drive(const App *a) { return a->kind == APP_KIND_TRACK || a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT || (a->kind == APP_KIND_CAR && app_car_is_kit(a)); }

// the Library's row of the open project, read again only when the project or the count of changes moves (no disk read per frame), and off the window's thread
struct RowRead {
    AppJob job;
    char dir[APP_PATH];
    unsigned seen;
    bool pending, found;
    LibraryRow row;
};

void row_work(void *arg)
{
    RowRead *const w = static_cast<RowRead *>(arg);
    app_job_slow();
    w->found = library_row(w->dir, &w->row) != 0;
}

const LibraryRow *open_row(const App *a)
{
    static RowRead read;
    static LibraryRow row;
    static char of[APP_PATH];
    static bool found;
    const char *dir = a->dir[0] != '\0' ? a->dir : a->original_dir;
    bool running = app_job_running(&read.job) != 0;
    if (!running && !read.pending && (strcmp(read.dir, dir) != 0 || read.seen != library_changes())) {
        snprintf(read.dir, sizeof read.dir, "%s", dir);
        read.seen = library_changes();
        read.pending = true;
        running = app_job_start(&read.job, row_work, &read) != 0;
        if (!running) row_work(&read);   // no thread: here and now
        if (running) running = app_job_running_after(&read.job, 100) != 0;   // a local disk answers in the same frame
    }
    if (!running && read.pending) {
        read.pending = false;
        snprintf(of, sizeof of, "%s", read.dir);
        found = read.found;
        row = read.row;
    }
    return found && strcmp(of, dir) == 0 ? &row : nullptr;   // the same project's last row stays up while it is read again
}

// "name · origin · state", the name cut with "..." so that what follows the label (`rest` wide) stays in the window
void project_label(const App *a, float rest)
{
    const LibraryRow *r = open_row(a);
    if (r == nullptr) return;
    char tail[64];
    snprintf(tail, sizeof tail, " \xc2\xb7 %s \xc2\xb7 %s", library_origin_name(r->origin), library_state_name(r->state));
    const float room = ImGui::GetWindowWidth() - ImGui::GetCursorPosX() - rest - ImGui::CalcTextSize(tail).x - 2.0f * ImGui::GetStyle().ItemSpacing.x;
    std::string name = r->name;
    if (ImGui::CalcTextSize(name.c_str()).x > room) {
        while (name.size() > 3 && ImGui::CalcTextSize((name + "...").c_str()).x > room) {
            do name.pop_back();
            while (!name.empty() && (name.back() & 0xc0) == 0x80);   // never in the middle of a character
        }
        name += "...";
    }
    ImGui::Text("%s%s", name.c_str(), tail);
    ui_probe("project_label");
    project_bar_label_keep((name + tail).c_str());
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s%s", r->name, tail);
}

}   // namespace

void project_bar_draw(App *a)
{
    if (a->kind == APP_KIND_NONE) return;
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
    if (ImGui::BeginViewportSideBar("##project_bar", ImGui::GetMainViewport(), ImGuiDir_Up, ImGui::GetFrameHeight(), flags)) {
        if (ImGui::BeginMenuBar()) {
            static float rest = 0.0f;   // how wide what follows the label was in the last frame
            const bool narrow = ImGui::GetWindowWidth() < 1100.0f;   // near the least width the buttons close up, so that the label, Deliver and every step fit
            if (narrow) {
                const ImGuiStyle &style = ImGui::GetStyle();
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x * 0.5f, style.ItemSpacing.y));
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x * 0.5f, style.FramePadding.y));
            }
            if (ImGui::SmallButton("< Library")) app_ask(a, APP_ACT_MAIN, "");
            ui_probe("to_library");
            project_label(a, rest);
            const float rest_from = ImGui::GetCursorPosX();
            ImGui::TextDisabled("|");
            ImGui::BeginDisabled(!app_can_undo(a));
            if (ImGui::SmallButton("Undo")) app_undo(a);
            ui_probe("undo");
            ImGui::EndDisabled();
            why_disabled(app_can_undo(a) ? nullptr : "Nothing to undo");
            ImGui::BeginDisabled(!app_can_redo(a));
            if (ImGui::SmallButton("Redo")) app_redo(a);
            ui_probe("redo");
            ImGui::EndDisabled();
            why_disabled(app_can_redo(a) ? nullptr : "Nothing to redo");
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
                if (ImGui::IsItemHovered()) ImGui::SetTooltip(a->kind == APP_KIND_CAR && app_car_is_original(a) ? "Drive this car in the game, on the Drive panel's track (Cmd+R)" : "Drive this project in the game: pick the track and the car (Cmd+R)");
            }
            int red = 0;
            const int total = problem_total(a, &red);
            const bool car_check = car_checkable(a);
            const bool track_kit = a->kind == APP_KIND_KIT;
            if (total >= 0 || car_check || track_kit) {   // the one Check: its label is the traffic light (the count, red when one is a must-fix, amber for the rest, "Check" before anything was checked); a track's is live, a car's runs the checks
                const ImVec4 colour = total < 0 ? ImGui::GetStyleColorVec4(ImGuiCol_Text) : red > 0 ? ImVec4(1.0f, 0.4f, 0.4f, 1.0f) : total > 0 ? ImVec4(1.0f, 0.75f, 0.3f, 1.0f) : ImVec4(0.45f, 0.85f, 0.45f, 1.0f);
                char label[40];
                if (total < 0) snprintf(label, sizeof label, "Check");
                else if (total == 0) snprintf(label, sizeof label, "No problems");
                else snprintf(label, sizeof label, "%d problem%s", total, total == 1 ? "" : "s");
                const bool busy = (car_check && (app_car_building(a) || app_install_busy(a))) || (track_kit && app_job_running(&a->build_job));
                ImGui::BeginDisabled(busy);
                char seen[64];
                snprintf(seen, sizeof seen, "%s | %s", label, total < 0 ? "plain" : red > 0 ? "red" : total > 0 ? "amber" : "green");
                check_line_keep(seen);
                ImGui::PushStyleColor(ImGuiCol_Text, colour);
                if (ImGui::SmallButton(label)) {
                    if (car_check) {
                        if (app_car_is_kit(a)) app_check(a);   // first: it says so in the status, which the tweak's thread keeps as it finds it
                        if (app_tweak_active(a)) app_tweak_check_start(a);
                    }
                    if (track_kit) app_kit_check(a);
                    ImGui::SetWindowFocus(PANEL_PROBLEMS);
                }
                ImGui::PopStyleColor();
                ui_probe("check_count");
                if (car_check) { if (a->kind == APP_KIND_CAR) ui_probe("check"); if (app_tweak_active(a)) ui_probe("tweak_check"); }
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                    if (track_kit) ImGui::SetTooltip(busy ? "The track is being built" : "Check this track: build it and see that the game takes it; the findings are in Problems. Click to check again");
                    else if (!car_check) ImGui::SetTooltip("What Check found: click to see it in Problems");
                    else if (busy) ImGui::SetTooltip("The car is being built or checked");
                    else if (app_car_is_kit(a) && app_tweak_active(a)) ImGui::SetTooltip("Check this project (model, wheels, masks) and its tweak (make it again and look for what is wrong, no game needed); the findings are in Problems. Click to check again");
                    else if (app_tweak_active(a)) ImGui::SetTooltip("Check the tweak: make it again and look for what is wrong (no game needed); the findings are in Problems. Click to check again");
                    else ImGui::SetTooltip("Check this project (model, wheels, masks); the findings are in Problems. Click to check again");
                }
            }
            ImGui::TextDisabled("|");

            const bool package = a->kind == APP_KIND_TRACK || a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT || (a->kind == APP_KIND_CAR && app_car_is_kit(a) && !app_car_is_original(a));
            if (package || app_tweak_active(a)) {
                const bool open = ImGui::BeginMenu("Deliver");
                ui_probe("deliver");
                if (open) {
                    if (package) package_items(a, a->kind == APP_KIND_TRACK || a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT);
                    if (app_tweak_active(a)) tweak_items(a);
                    if (app_catalogue_shown() &&
                        deliver_item("Catalogue...", "catalogue", !app_car_building(a), "The car is being built: wait for it to finish.",
                                     "Make the zip and open the mods catalogue's form, to share your mod"))
                        app_catalogue_ask(a);
                    ImGui::EndMenu();
                }
            }
            step_nav_items(a);
            rest = ImGui::GetCursorPosX() - rest_from;
            if (narrow) ImGui::PopStyleVar(2);
            ImGui::EndMenuBar();
        }
    }
    ImGui::End();
}

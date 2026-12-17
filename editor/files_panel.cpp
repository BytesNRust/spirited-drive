// The Files panel: the open project's own files as a tree (editor/project_files.h), each shown in its folder or opened in the system's program for it. The folder is read when the project
// is opened and when the panel is asked to (Refresh): never every frame.
#include "panels.h"

extern "C" {
#include "library.h"
#include "mask_changes.h"
#include "project_files.h"
}

#include "help_marker.h"
#include "ui_probe.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <stdio.h>
#include <string.h>

namespace {

struct Listing {
    std::string root;
    std::vector<ProjectFile> file;
    std::set<std::string> open;   // the folders shown open
    int all = 0;                  // how many there are (more than file.size() when cut), -1 when the folder could not be read
    std::map<std::string, std::string> revert;   // a changed mask of one of the game's own cars -> the game's file
    unsigned masks_generation = 0;
};

Listing listing;
std::string asked;   // the file the Revert question is about

const char *const REVERT_TITLE = "Revert to the game's copy?";

// where the last Compare (the Changes panel) says the file is from; nothing when it does not name it
void origin_mark(const App *a, const char *path, const char *name)
{
    if (!a->compare_have) return;
    const int origin = project_files_origin(a->compare, a->compare_count, a->compare_cd, static_cast<size_t>(a->compare_unchanged), path);
    if (origin == PROJECT_ORIGIN_NONE) return;
    static const char *const WORD[] = { "", "yours", "changed", "CD" };
    ImGui::SameLine();
    if (origin == PROJECT_ORIGIN_YOURS) ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "%s", WORD[origin]);
    else if (origin == PROJECT_ORIGIN_CHANGED) ImGui::TextColored(ImVec4(0.95f, 0.78f, 0.35f, 1.0f), "%s", WORD[origin]);
    else ImGui::TextDisabled("%s", WORD[origin]);
    char probe[PROJECT_FILES_PATH + 32];
    snprintf(probe, sizeof probe, "files_origin_%s_%s", name, WORD[origin]);
    ui_probe(probe);
}

// the masks that are no longer the game's: the car masks and the dash's of one of the game's own cars, against the game's copy (mask_changes.h)
void add_reverts(const App *a, const char *mine, const char *game, bool dash)
{
    MaskChanges c;
    char why[256];
    const size_t root = strlen(a->dir);
    if (strncmp(mine, a->dir, root) != 0 || mine[root] != '/') return;
    if (!(dash ? mask_changes_compare_dash : mask_changes_compare)(mine, game, &c, why, sizeof why)) return;
    for (int i = 0; i < c.count; ++i)
        if (c.item[i].kind == MC_CHANGED) listing.revert[std::string(mine + root + 1) + "/" + c.item[i].file] = std::string(game) + "/" + c.item[i].file;
}

void read_reverts(const App *a)
{
    listing.revert.clear();
    listing.masks_generation = a->mask.generation;
    const ExportCar *oc = a->kind == APP_KIND_CAR ? car_race_original_of(&a->car) : nullptr;
    if (oc == nullptr) return;
    char mine[APP_PATH], game[APP_PATH + 64];
    if (a->car.has_masks_dir) {
        car_project_masks_dir(&a->car, mine, sizeof mine);
        snprintf(game, sizeof game, "%s/car_masks/%s", a->export_src.data, oc->folder);
        add_reverts(a, mine, game, false);
    }
    car_project_dash_dir(&a->car, mine, sizeof mine);
    snprintf(game, sizeof game, "%s/dash_masks/%s", a->export_src.data, oc->file);
    add_reverts(a, mine, game, true);
}

void read_listing(const App *a)
{
    const char *root = a->dir;
    read_reverts(a);
    if (listing.root != root) listing.open.clear();
    listing.root = root;
    listing.file.resize(2000);
    listing.all = project_files_list(root, listing.file.data(), static_cast<int>(listing.file.size()));
    listing.file.resize(listing.all < 0 ? 0 : std::min<size_t>(static_cast<size_t>(listing.all), listing.file.size()));
}

// every folder above `path` is open
bool in_sight(const char *path)
{
    for (const char *s = strchr(path, '/'); s != nullptr; s = strchr(s + 1, '/'))
        if (listing.open.count(std::string(path, static_cast<size_t>(s - path))) == 0) return false;
    return true;
}

}   // namespace

// the question before a mask is put back, and the doing of it: the file there is kept under studio/reverted/
static void revert_popup(App *a, bool ask)
{
    if (ask) ImGui::OpenPopup(REVERT_TITLE);
    if (!ImGui::BeginPopupModal(REVERT_TITLE, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::Text("%s goes back to the game's copy.", asked.c_str());
    ImGui::TextDisabled("Yours is kept in studio/reverted/.");
    if (ImGui::Button("Revert")) {
        const auto game = listing.revert.find(asked);
        char mine[APP_PATH + PROJECT_FILES_PATH + 2], backup[APP_PATH + PROJECT_FILES_PATH + 32], why[APP_MSG];
        snprintf(mine, sizeof mine, "%s/%s", a->dir, asked.c_str());
        snprintf(backup, sizeof backup, "%s/studio/reverted/%s", a->dir, asked.c_str());
        if (game != listing.revert.end() && project_files_revert(mine, game->second.c_str(), backup, why, sizeof why)) {
            snprintf(a->status, sizeof a->status, "%s is the game's again", asked.c_str());
            library_changed();
            read_listing(a);
        } else snprintf(a->status, sizeof a->status, "revert: %s", game == listing.revert.end() ? "the file is no longer a changed mask" : why);
        ImGui::CloseCurrentPopup();
    }
    ui_probe("files_revert_yes");
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ui_probe("files_revert_no");
    ImGui::EndPopup();
}

void files_panel(App *a)
{
    if (ImGui::Begin(PANEL_FILES, nullptr, ImGuiWindowFlags_NoFocusOnAppearing)) {
        if (listing.root != a->dir || listing.masks_generation != a->mask.generation || ImGui::IsWindowAppearing()) read_listing(a);
        if (ImGui::Button("Refresh")) read_listing(a);
        ImGui::SameLine();
        help_marker("The project's own files. What Studio makes from them (build/, studio/) is left out. Show opens the folder with the file selected; Open, on pictures, sounds, texts and data, hands it to the program the system has for it. After a Compare in Changes, the files it names say yours, changed or CD. A mask of one of the game's own cars that was changed can be put back with Revert; a mask made from a PSD is made again at the next Convert PSD.");
        if (listing.all < 0) ImGui::TextDisabled("The project's folder cannot be read");
        else if (static_cast<size_t>(listing.all) > listing.file.size()) ImGui::TextDisabled("Only the first %zu of %d are listed", listing.file.size(), listing.all);
        bool ask = false;
        for (const ProjectFile &f : listing.file) {
            if (!in_sight(f.path)) continue;
            ImGui::PushID(f.path);
            const char *name = strrchr(f.path, '/') != nullptr ? strrchr(f.path, '/') + 1 : f.path;
            char probe[PROJECT_FILES_PATH + 16], full[APP_PATH + PROJECT_FILES_PATH + 2];
            snprintf(full, sizeof full, "%s/%s", a->dir, f.path);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + static_cast<float>(f.depth) * ImGui::GetStyle().IndentSpacing);
            if (f.is_dir) {
                const bool open = listing.open.count(f.path) != 0;
                if (ImGui::SmallButton(open ? "-" : "+")) {
                    if (open) listing.open.erase(f.path);
                    else listing.open.insert(f.path);
                }
                snprintf(probe, sizeof probe, "files_row_%s", f.path);
                ui_probe(probe);
                ImGui::SameLine();
                ImGui::Text("%s/", name);
            } else {
                if (ImGui::SmallButton("Show")) snprintf(a->reveal, sizeof a->reveal, "%s", full);
                snprintf(probe, sizeof probe, "files_show_%s", f.path);
                ui_probe(probe);
                if (project_files_may_open(f.path)) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Open")) snprintf(a->open_file, sizeof a->open_file, "%s", full);
                    snprintf(probe, sizeof probe, "files_open_%s", f.path);
                    ui_probe(probe);
                }
                ImGui::SameLine();
                ImGui::TextUnformatted(name);
                origin_mark(a, f.path, name);
                const auto game = listing.revert.find(f.path);
                if (game != listing.revert.end()) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Revert...")) asked = f.path, ask = true;
                    snprintf(probe, sizeof probe, "files_revert_%s", name);
                    ui_probe(probe);
                }
            }
            ImGui::PopID();
        }
        revert_popup(a, ask);
    }
    ImGui::End();
}

// The Files panel: the open project's own files as a tree (editor/project_files.h), each shown in its folder or opened in the system's program for it. The folder is read when the project
// is opened and when the panel is asked to (Refresh): never every frame.
#include "panels.h"

extern "C" {
#include "project_files.h"
}

#include "help_marker.h"
#include "ui_probe.h"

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
};

Listing listing;

void read_listing(const char *root)
{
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

void files_panel(App *a)
{
    if (ImGui::Begin(PANEL_FILES, nullptr, ImGuiWindowFlags_NoFocusOnAppearing)) {
        if (listing.root != a->dir || ImGui::IsWindowAppearing()) read_listing(a->dir);
        if (ImGui::Button("Refresh")) read_listing(a->dir);
        ImGui::SameLine();
        help_marker("The project's own files. What Studio makes from them (build/, studio/) is left out. Show opens the folder with the file selected; Open, on pictures, sounds, texts and data, hands it to the program the system has for it.");
        if (listing.all < 0) ImGui::TextDisabled("The project's folder cannot be read");
        else if (static_cast<size_t>(listing.all) > listing.file.size()) ImGui::TextDisabled("Only the first %zu of %d are listed", listing.file.size(), listing.all);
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
            }
            ImGui::PopID();
        }
    }
    ImGui::End();
}

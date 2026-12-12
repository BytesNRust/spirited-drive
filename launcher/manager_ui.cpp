// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_ui.h"

#include "help_marker.h"
#include "imgui.h"
#include "text_elided.h"
#include "ui_probe.h"

namespace {

const char *const NAMES[PAGE_COUNT] = { "Play", "Editions", "Installed", "Settings" };
const char *const PROBES[PAGE_COUNT] = { "page_play", "page_editions", "page_installed", "page_settings" };

const float SIDEBAR_CHARS = 16.0f;

void play_bar()
{
    ImGui::BeginDisabled();
    ImGui::Button("Play");
    ImGui::EndDisabled();
    why_disabled("Play comes later.");
    ImGui::Separator();
}

void sidebar(Manager *m)
{
    ImGui::BeginChild("sidebar", ImVec2(ImGui::CalcTextSize("0").x * SIDEBAR_CHARS, 0), ImGuiChildFlags_Borders);
    for (int i = 0; i < PAGE_COUNT; ++i) {
        if (ImGui::Selectable(NAMES[i], m->page == i)) m->page = static_cast<ManagerPage>(i);
        ui_probe(PROBES[i]);
    }
    ImGui::EndChild();
}

void path_line(const char *label, const char *path)
{
    if (path[0] != '\0') text_elided_after(label, path);
    else ImGui::Text("%snot found", label);
}

void page(const Manager *m)
{
    ImGui::BeginChild("page", ImVec2(0, 0));
    ImGui::TextUnformatted(manager_page_name(m->page));
    ImGui::Separator();
    if (m->page == PAGE_SETTINGS) {
        path_line("Player folder: ", m->player_folder);
        path_line("Game: ", m->game);
    } else {
        ImGui::TextDisabled("Nothing here yet.");
    }
    ImGui::EndChild();
}

}   // namespace

const char *manager_page_name(ManagerPage p) { return NAMES[p]; }

void manager_ui_frame(Manager *m)
{
    const ImGuiViewport *view = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(view->WorkPos);
    ImGui::SetNextWindowSize(view->WorkSize);
    ImGui::Begin("Manager", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    play_bar();
    sidebar(m);
    ImGui::SameLine();
    page(m);
    ImGui::End();
}

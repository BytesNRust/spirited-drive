// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_ui.h"

#include "editions_page.h"
#include "help_marker.h"
#include "imgui.h"
#include "text_elided.h"
#include "ui_probe.h"

#include <SDL3/SDL.h>

namespace {

const char *const NAMES[PAGE_COUNT] = { "Play", "Editions", "Installed", "Settings" };
const char *const PROBES[PAGE_COUNT] = { "page_play", "page_editions", "page_installed", "page_settings" };

const float SIDEBAR_CHARS = 16.0f;

const char *const MODE_NAMES[PLAY_MODES] = { "Stock", "Restored", "Restomod" };
const char *const STANDARD = "Standard";
const float EDITION_CHARS = 20.0f;

void edition_row(Manager *m, const char *id, const char *name)
{
    char probe[sizeof("edition_original") + EDITION_ID_MAX];
    SDL_snprintf(probe, sizeof probe, "edition_%s", id[0] != '\0' ? id : "original");
    ImGui::PushID(probe);   // two editions may share a name
    if (ImGui::Selectable(name, SDL_strcmp(m->choice.edition, id) == 0)) SDL_strlcpy(m->choice.edition, id, sizeof m->choice.edition);
    ui_probe(probe);
    ImGui::PopID();
}

// the edition is Restomod's: greyed with the other modes
void edition_combo(Manager *m)
{
    const char *shown = STANDARD;
    for (int i = 0; i < m->edition_count; ++i)
        if (SDL_strcmp(m->choice.edition, m->editions[i].id) == 0) shown = m->editions[i].name;
    ImGui::BeginDisabled(m->choice.mode != PLAY_RESTOMOD);
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("0").x * EDITION_CHARS);
    const bool open = ImGui::BeginCombo("Edition", shown);
    ui_probe("edition");
    if (open) {
        edition_row(m, "", STANDARD);
        for (int i = 0; i < m->edition_count; ++i) edition_row(m, m->editions[i].id, m->editions[i].name);
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    if (m->choice.mode != PLAY_RESTOMOD) why_disabled("Editions are Restomod's.");
}

void play_bar(Manager *m)
{
    static const char *const MODE_PROBES[PLAY_MODES] = { "mode_stock", "mode_restored", "mode_restomod" };
    for (int i = 0; i < PLAY_MODES; ++i) {
        if (ImGui::RadioButton(MODE_NAMES[i], m->choice.mode == i)) m->choice.mode = i;
        ui_probe(MODE_PROBES[i]);
        ImGui::SameLine();
    }
    edition_combo(m);
    ImGui::SameLine();
    const bool no_game = m->game[0] == '\0';
    ImGui::BeginDisabled(no_game || m->running);
    if (ImGui::Button(m->running ? "Running" : "Play")) m->play_asked = 1;
    ui_probe("play");
    ImGui::EndDisabled();
    if (no_game) why_disabled("The game was not found. Start the Manager with --game.");
    if (m->message[0] != '\0') ImGui::TextWrapped("%s", m->message);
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

void page(Manager *m)
{
    if (m->page == PAGE_EDITIONS && m->shown != PAGE_EDITIONS) editions_model_load(m->model);
    m->shown = m->page;
    ImGui::BeginChild("page", ImVec2(0, 0));
    ImGui::TextUnformatted(manager_page_name(m->page));
    ImGui::Separator();
    if (m->page == PAGE_EDITIONS) {
        editions_page(m->model);
    } else if (m->page == PAGE_SETTINGS) {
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
    play_bar(m);
    sidebar(m);
    ImGui::SameLine();
    page(m);
    ImGui::End();
}

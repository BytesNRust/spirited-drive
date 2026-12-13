// See import_popup.h.
#include "import_popup.h"

extern "C" {
#include "aw6_list.h"
#include "sources.h"
}
#include "imgui.h"
#include "ui_probe.h"

#include <stdio.h>
#include <string.h>

namespace {

Aw6List g_list;   // read when the window comes up, freed when it goes
char g_why[200];  // why there is no list

void read_list(App *a)
{
    aw6_list_free(&g_list);
    g_why[0] = '\0';
    if (a->source[SOURCE_AW6][0] == '\0') snprintf(g_why, sizeof g_why, "Choose your Action Ware 6 folder in Settings first: the folder with tracks1 and tracks2.");
    else if (a->workspace[0] == '\0') snprintf(g_why, sizeof g_why, "Choose a workspace first.");
    else if (!a->cd_found) snprintf(g_why, sizeof g_why, "Imported tracks are made over the game's own: choose your CD's folder in Settings first.");
    else if (!aw6_list_open(a->source[SOURCE_AW6], a->export_src.cd, &g_list, g_why, sizeof g_why)) return;
}

// one ticked row a frame, so the window says where it is
void import_one(App *a)
{
    char why[200], tracks[APP_PATH + 16];
    if (!app_workspace_ready(a, why, sizeof why)) {
        snprintf(g_why, sizeof g_why, "%s", why);
        a->import_running = 0;
        return;
    }
    snprintf(tracks, sizeof tracks, "%s/tracks", a->workspace);
    const Aw6From from = { a->source[SOURCE_AW6], a->export_src.cd, a->export_src.data };
    (void)aw6_list_import_next(&g_list, &from, tracks);
    app_workspace_refresh(a);
    a->library_stale = 1;
    if (aw6_list_waiting(&g_list) > 0) return;
    a->import_running = 0;
    int in = 0;
    for (int i = 0; i < g_list.count; ++i) in += strncmp(g_list.row[i].result, "imported", 8) == 0;
    snprintf(a->status, sizeof a->status, "%d track%s imported from Action Ware 6", in, in == 1 ? "" : "s");
}

void rows(App *a)
{
    const ImVec2 size(860.0f, 360.0f);
    if (!ImGui::BeginTable("import", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, size)) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("##chosen", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
    ImGui::TableSetupColumn("Title", ImGuiTableColumnFlags_WidthStretch, 1.4f);
    ImGui::TableSetupColumn("Author", ImGuiTableColumnFlags_WidthStretch, 2.4f);
    ImGui::TableSetupColumn("Base", ImGuiTableColumnFlags_WidthStretch, 0.5f);
    ImGui::TableSetupColumn("Stages", ImGuiTableColumnFlags_WidthStretch, 0.6f);
    ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableHeadersRow();
    for (int i = 0; i < g_list.count; ++i) {
        Aw6Row &r = g_list.row[i];
        const Aw6Entry &e = g_list.scan.entry[r.entry];
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushID(i);
        ImGui::BeginDisabled(r.state[0] != '\0' || r.result[0] != '\0' || a->import_running != 0);
        bool ticked = r.ticked != 0;
        if (ImGui::Checkbox("##tick", &ticked)) r.ticked = ticked;
        char probe[32];
        snprintf(probe, sizeof probe, "import_row_%d", i);
        ui_probe(probe);
        ImGui::EndDisabled();
        ImGui::PopID();
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", e.title);   // a long one takes two lines: read whole
        snprintf(probe, sizeof probe, "import_title_%d", i);
        ui_probe(probe);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s/%s", e.folder, e.tri[r.tri].file);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(e.author);
        snprintf(probe, sizeof probe, "import_author_%d", i);
        ui_probe(probe);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(r.base);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(r.stages);
        ImGui::TableNextColumn();
        const char *state = r.result[0] != '\0' ? r.result : r.state[0] != '\0' ? r.state : "ready";
        ImGui::TextWrapped("%s", state);   // a refusal says why: read whole
    }
    ImGui::EndTable();
}

}   // namespace

void import_popup(App *a)
{
    static const char *const NAME = "Import from Action Ware 6";
    const bool want = a->import_tracks != 0 && a->kind == APP_KIND_NONE && !a->settings_dialog && a->confirm == APP_ACT_NONE && a->open_error[0] == '\0';
    if (want && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (!want) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    if (ImGui::IsWindowAppearing()) read_list(a);
    else if (a->import_running) import_one(a);
    if (g_why[0] != '\0') {
        ImGui::TextUnformatted(g_why);
        ui_probe("import_why");
        if (ImGui::Button("Settings")) a->settings_dialog = 1, a->import_tracks = 0;
        ui_probe("import_settings");
        ImGui::SameLine();
    } else {
        rows(a);
        const int waiting = aw6_list_waiting(&g_list);
        if (a->import_running) ImGui::Text("Importing, %d to go...", waiting);
        else ImGui::TextUnformatted("Imported tracks appear in My projects. Their road cannot be edited.");
        char label[48];
        snprintf(label, sizeof label, "Import %d track%s###go", waiting, waiting == 1 ? "" : "s");
        ImGui::BeginDisabled(waiting == 0 || a->import_running != 0);
        if (ImGui::Button(label)) a->import_running = 1;
        ui_probe("import_go");
        ImGui::EndDisabled();
        ImGui::SameLine();
    }
    ImGui::BeginDisabled(a->import_running != 0);
    if (ImGui::Button("Close") || (!a->import_running && ImGui::IsKeyPressed(ImGuiKey_Escape, false))) a->import_tracks = 0;
    ui_probe("import_close");
    ImGui::EndDisabled();
    if (a->import_tracks == 0) {
        aw6_list_free(&g_list);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

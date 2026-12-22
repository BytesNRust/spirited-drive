// See import_nfs3_tracks.h.
#include "import_nfs3_tracks.h"

extern "C" {
#include "studio/nfs3.h"
#include "nfs3_import.h"
#include "sources.h"
}
#include "imgui.h"
#include "ui_probe.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

namespace {

enum { ROWS = 64 };
const char *const DONORS[] = { "AL1", "AL2", "AL3", "CL1", "CL2", "CL3", "CY1", "CY2", "CY3", "TR1", "TR2", "TR3", "TR4", "TR5", "TR6", "TR7" };

struct Row {
    int number;
    bool ticked, there;          // there: its project is in the workspace
    char result[256];            // what its import did, "" until it was tried
};

Row g_row[ROWS];
int g_count;
bool g_read;
char g_why[200];
int g_donor;

void project_of(const App *a, int number, char *path, size_t cap) { snprintf(path, cap, "%s/tracks/nfs3-trk%03d", a->workspace, number); }

void read_tracks(App *a)
{
    g_read = true;
    g_count = 0;
    g_why[0] = '\0';
    const char *const disc = a->source[SOURCE_NFS3];
    if (disc[0] == '\0') snprintf(g_why, sizeof g_why, "Choose your Need for Speed III folder in Settings first: the disc, or the folder that holds GAMEDATA.");
    else if (a->workspace[0] == '\0') snprintf(g_why, sizeof g_why, "Choose a workspace first.");
    else if (!a->cd_found) snprintf(g_why, sizeof g_why, "Imported tracks are made over the game's own: choose your CD's folder in Settings first.");
    else {
        ExchangeError err = {};
        int numbers[ROWS];
        const int found = nfs3_disc_tracks(disc, numbers, ROWS, &err);
        if (found == 0) snprintf(g_why, sizeof g_why, "%.199s", err.message);
        for (g_count = 0; g_count < found; ++g_count) {
            char ini[APP_PATH + 48];
            project_of(a, numbers[g_count], ini, sizeof ini - 8);
            strcat(ini, "/project.ini");
            struct stat st;
            g_row[g_count] = Row{ numbers[g_count], false, stat(ini, &st) == 0, "" };
        }
    }
}

int waiting()
{
    int n = 0;
    for (int i = 0; i < g_count; ++i) n += g_row[i].ticked && !g_row[i].there && g_row[i].result[0] == '\0';
    return n;
}

void rows(const App *a)
{
    if (!ImGui::BeginTable("nfs3trk", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, ImVec2(860.0f, 360.0f))) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("##chosen", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
    ImGui::TableSetupColumn("Track", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableHeadersRow();
    for (int i = 0; i < g_count; ++i) {
        Row &r = g_row[i];
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushID(i);
        ImGui::BeginDisabled(r.there || r.result[0] != '\0' || a->import_running != 0);
        ImGui::Checkbox("##tick", &r.ticked);
        char probe[32];
        snprintf(probe, sizeof probe, "nfs3trk_row_%d", i);
        ui_probe(probe);
        ImGui::EndDisabled();
        ImGui::PopID();
        ImGui::TableNextColumn();
        ImGui::Text("NFS III TRK%03d", r.number);
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", r.result[0] != '\0' ? r.result : r.there ? "already in My projects" : "ready");
    }
    ImGui::EndTable();
}

}   // namespace

void nfs3_tracks_free()
{
    g_read = false;
    g_count = 0;
}

void nfs3_tracks_import_one(App *a)
{
    char why[200], tracks[APP_PATH + 16];
    if (!app_workspace_ready(a, why, sizeof why)) {
        snprintf(g_why, sizeof g_why, "%s", why);
        a->import_running = 0;
        return;
    }
    for (int i = 0; i < g_count; ++i) {
        Row &r = g_row[i];
        if (!r.ticked || r.there || r.result[0] != '\0') continue;
        snprintf(tracks, sizeof tracks, "%s/tracks", a->workspace);
        if (nfs3_project_import(a->source[SOURCE_NFS3], r.number, DONORS[g_donor], a->export_src.cd, tracks, why, sizeof why))
            snprintf(r.result, sizeof r.result, "imported");
        else snprintf(r.result, sizeof r.result, "%s", why);
        app_workspace_refresh(a);
        a->library_stale = 1;
        break;
    }
    if (waiting() > 0) return;
    a->import_running = 0;
    int in = 0;
    for (int i = 0; i < g_count; ++i) in += strcmp(g_row[i].result, "imported") == 0;
    snprintf(a->status, sizeof a->status, "%d track%s imported from Need for Speed III", in, in == 1 ? "" : "s");
}

void nfs3_tracks_tab(App *a)
{
    if (!g_read) read_tracks(a);
    if (g_why[0] != '\0') {
        ImGui::TextUnformatted(g_why);
        ui_probe("import_why");
        if (ImGui::Button("Settings")) a->settings_dialog = 1, a->import_tracks = 0;
        ui_probe("import_settings");
        ImGui::SameLine();
        return;
    }
    rows(a);
    ImGui::BeginDisabled(a->import_running != 0);
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::BeginCombo("Ground and roadside from", DONORS[g_donor])) {
        for (int i = 0; i < IM_ARRAYSIZE(DONORS); ++i)
            if (ImGui::Selectable(DONORS[i], i == g_donor)) g_donor = i;
        ImGui::EndCombo();
    }
    ui_probe("nfs3trk_donor");
    ImGui::EndDisabled();
    const int n = waiting();
    if (a->import_running) ImGui::Text("Importing, %d to go...", n);
    else ImGui::TextUnformatted("Imported tracks are circuits with the disc's road; they appear in My projects.");
    char label[48];
    snprintf(label, sizeof label, "Import %d track%s###go", n, n == 1 ? "" : "s");
    ImGui::BeginDisabled(n == 0 || a->import_running != 0);
    if (ImGui::Button(label)) a->import_running = 1;
    ui_probe("nfs3trk_go");
    ImGui::EndDisabled();
    ImGui::SameLine();
}

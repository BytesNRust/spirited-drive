// See import_nfs_tracks.h.
#include "import_nfs_tracks.h"
#include "app_job.h"

extern "C" {
#include "studio/hs_track.h"
#include "studio/nfs2.h"
#include "studio/nfs3.h"
#include "nfs_import.h"
#include "sources.h"
}
#include "imgui.h"
#include "ui_probe.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

namespace {

enum { ROWS = 64 };
const char *const DONORS[] = { "AL1", "AL2", "AL3", "CL1", "CL2", "CL3", "CY1", "CY2", "CY3", "TR1", "TR2", "TR3", "TR4", "TR5", "TR6", "TR7" };

struct Row {
    int game, number;            // NFS_II, NFS_III or NFS_HS
    bool ticked, there;          // there: its project is in the workspace
    bool refused;                // the disc's track cannot be imported
    char result[256];            // what its import did, "" until it was tried
    bool over;                   // it came in and goes over itself
};

Row g_row[ROWS];
int g_count;
bool g_read;
char g_why[200], g_note[200];    // why there is no list; why one of the two discs gave none
int g_donor;

int source_of(int game) { return game == NFS_II ? SOURCE_NFS2 : SOURCE_NFS3; }

// "High Stakes Park"
void hs_title(int number, char *name, size_t cap)
{
    const char *const folder = hs_track_folder(number);
    snprintf(name, cap, "High Stakes %s", folder != nullptr ? folder : "");
    for (char *c = name + strlen("High Stakes ") + 1; *c != '\0'; ++c) *c = static_cast<char>(tolower(static_cast<unsigned char>(*c)));
}

void add_disc(const App *a, int game)
{
    const char *const disc = a->source[source_of(game)];
    if (disc[0] == '\0') return;
    ExchangeError err = {};
    int numbers[ROWS], refused[ROWS] = {};
    int found = game == NFS_II ? nfs2_disc_tracks(disc, numbers, refused, ROWS - g_count, &err) : nfs3_disc_tracks(disc, numbers, ROWS - g_count, &err);
    if (found == 0 && game == NFS_III) {   // the III folder may hold a High Stakes disc
        ExchangeError hs = {};
        found = hs_disc_tracks(disc, numbers, ROWS - g_count, &hs);
        if (found > 0) game = NFS_HS;
    }
    if (found == 0) snprintf(g_note, sizeof g_note, "%.199s", err.message);
    for (int i = 0; i < found; ++i) {
        char id[24], ini[APP_PATH + 48];
        nfs_project_id(game, numbers[i], id, sizeof id);
        snprintf(ini, sizeof ini, "%s/tracks/%s/project.ini", a->workspace, id);
        struct stat st;
        g_row[g_count++] = Row{ game, numbers[i], false, stat(ini, &st) == 0, refused[i] != 0, "", false };
    }
}

void read_tracks(App *a)
{
    g_read = true;
    g_count = 0;
    g_why[0] = g_note[0] = '\0';
    if (a->source[SOURCE_NFS2][0] == '\0' && a->source[SOURCE_NFS3][0] == '\0')
        snprintf(g_why, sizeof g_why, "Choose your Need for Speed II SE, III or High Stakes folder in Settings first: the disc, or the folder that holds GAMEDATA or DATA.");
    else if (a->workspace[0] == '\0') snprintf(g_why, sizeof g_why, "Choose a workspace first.");
    else if (!a->cd_found) snprintf(g_why, sizeof g_why, "Imported tracks are made over the game's own: choose your CD's folder in Settings first.");
    else {
        add_disc(a, NFS_II);
        add_disc(a, NFS_III);
        if (g_count == 0) snprintf(g_why, sizeof g_why, "%s", g_note);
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
    if (!ImGui::BeginTable("nfstrk", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, ImVec2(860.0f, 360.0f))) return;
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
        ImGui::BeginDisabled(r.there || r.refused || r.result[0] != '\0' || a->import_running != 0);
        ImGui::Checkbox("##tick", &r.ticked);
        char probe[32];
        snprintf(probe, sizeof probe, "nfstrk_row_%d", i);
        ui_probe(probe);
        ImGui::EndDisabled();
        ImGui::PopID();
        ImGui::TableNextColumn();
        ImGui::BeginDisabled(r.refused);   // shaded: it cannot be imported
        if (r.game == NFS_II) ImGui::Text("NFS II TR%02d", r.number);
        else if (r.game == NFS_HS) {
            char name[32];
            hs_title(r.number, name, sizeof name);
            ImGui::TextUnformatted(name);
        } else {
            char name[32];
            nfs3_track_name(r.number, name, sizeof name);
            ImGui::TextUnformatted(name);
        }
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", r.result[0] != '\0' ? r.result : r.there ? "already in My projects" : r.refused ? "cannot be imported" : "ready");
        if (r.over) {
            ImGui::TextWrapped("The ground where it crosses may look or drive wrong.");
            char warn[32];
            snprintf(warn, sizeof warn, "nfstrk_warn_%d", i);
            ui_probe(warn);
        }
        ImGui::EndDisabled();
    }
    ImGui::EndTable();
}

}   // namespace

void nfs_tracks_free()
{
    g_read = false;
    g_count = 0;
}

// the ticked track being imported, in a thread (app_job.h), over its own copy of the row and paths
struct NfsImport {
    AppJob job;
    Row row;
    char disc[APP_PATH], cd[APP_PATH], tracks[APP_PATH + 16];
    int donor;
    bool pending;   // started, its result not taken yet
};
static NfsImport g_nfs;

static void nfs_import_work(void *arg)
{
    NfsImport &j = *static_cast<NfsImport *>(arg);
    Row &r = j.row;
    char why[200];
    int over = 0;
    app_job_slow();
    if (nfs_project_import(r.game, j.disc, r.number, DONORS[j.donor], j.cd, j.tracks, &over, why, sizeof why))
        snprintf(r.result, sizeof r.result, "imported");
    else snprintf(r.result, sizeof r.result, "%s", why);
    r.over = over != 0;
}

void nfs_tracks_close()
{
    app_job_wait(&g_nfs.job);
    g_nfs.pending = false;
}

void nfs_tracks_import_one(App *a)
{
    char why[200];
    if (g_nfs.pending) {
        if (app_job_running(&g_nfs.job)) return;
        g_nfs.pending = false;
        for (int i = 0; i < g_count; ++i)
            if (g_row[i].game == g_nfs.row.game && g_row[i].number == g_nfs.row.number) g_row[i] = g_nfs.row;
        app_workspace_refresh(a);
        a->library_stale = 1;
    }
    if (!app_workspace_ready(a, why, sizeof why)) {
        snprintf(g_why, sizeof g_why, "%s", why);
        a->import_running = 0;
        return;
    }
    for (int i = 0; i < g_count; ++i) {
        const Row &r = g_row[i];
        if (!r.ticked || r.there || r.result[0] != '\0') continue;
        g_nfs.row = r;
        snprintf(g_nfs.disc, sizeof g_nfs.disc, "%s", a->source[source_of(r.game)]);
        snprintf(g_nfs.cd, sizeof g_nfs.cd, "%s", a->export_src.cd);
        snprintf(g_nfs.tracks, sizeof g_nfs.tracks, "%s/tracks", a->workspace);
        g_nfs.donor = g_donor;
        g_nfs.pending = app_job_start(&g_nfs.job, nfs_import_work, &g_nfs);
        if (g_nfs.pending) return;
        snprintf(g_why, sizeof g_why, "the import could not start");
        break;
    }
    a->import_running = 0;
    int in = 0;
    for (int i = 0; i < g_count; ++i) in += strcmp(g_row[i].result, "imported") == 0;
    snprintf(a->status, sizeof a->status, "%d track%s imported from your Need for Speed discs", in, in == 1 ? "" : "s");
}

void nfs_tracks_tab(App *a)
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
    if (g_note[0] != '\0') ImGui::TextWrapped("%s", g_note);
    ImGui::BeginDisabled(a->import_running != 0);
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::BeginCombo("Ground and roadside from", DONORS[g_donor])) {
        for (int i = 0; i < IM_ARRAYSIZE(DONORS); ++i)
            if (ImGui::Selectable(DONORS[i], i == g_donor)) g_donor = i;
        ImGui::EndCombo();
    }
    ui_probe("nfstrk_donor");
    ImGui::EndDisabled();
    const int n = waiting();
    if (a->import_running) ImGui::Text("Importing, %d to go... %c", n, "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
    else ImGui::TextUnformatted("Imported tracks are circuits with the disc's road; they appear in My projects.");
    char label[48];
    snprintf(label, sizeof label, "Import %d track%s###go", n, n == 1 ? "" : "s");
    ImGui::BeginDisabled(n == 0 || a->import_running != 0);
    if (ImGui::Button(label)) a->import_running = 1;
    ui_probe("nfstrk_go");
    ImGui::EndDisabled();
    ImGui::SameLine();
}

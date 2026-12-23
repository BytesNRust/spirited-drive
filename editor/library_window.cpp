// The start screen (panels.h): what Studio shows with nothing open. The Library's table of the workspace's projects (library.h), the doors that start one, and the recent lists.
#include "panels.h"
#include "help_marker.h"
#include "library_thumbs.h"
#include "path_elide.h"
#include "ui_probe.h"
#include "ui.h"

#include "imgui.h"

extern "C" {
#include "duplicate.h"
#include "library.h"
#include "library_job.h"
#include "trash.h"
}

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The workspace row of the main menu: the folder with a Change... button, or the one line offering to choose it (a (?), and Not now: put aside, never shown again)
static void workspace_row(App *a)
{
    if (a->workspace[0] == '\0') {
        if (!app_workspace_offer(a)) return;
        ImGui::Dummy(ImVec2(0, 8));
        if (ImGui::Button("Choose workspace...")) app_workspace_pick(a);
        ImGui::SameLine();
        help_marker("A workspace is one folder with your cars and tracks in it (cars/ and tracks/ inside).\nOpen and New start there and this screen lists what it holds.\nYou can also set it later in File > Workspace.");
        ImGui::SameLine();
        if (ImGui::SmallButton("Not now")) app_workspace_put_aside(a);
        return;
    }
    ImGui::Dummy(ImVec2(0, 8));
    ImGui::TextDisabled("Workspace");
    ImGui::SameLine();
    const float room = ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize("Change...").x - 3 * ImGui::GetStyle().ItemSpacing.x - 2 * ImGui::GetStyle().FramePadding.x;
    const float glyph = ImGui::CalcTextSize("M").x;
    char shown[APP_PATH];
    path_elide(a->workspace, glyph > 0 ? (int)(room / glyph) : 40, shown, sizeof shown);   // the whole path, cut in the middle when it does not fit; the tooltip has all of it
    ImGui::TextUnformatted(shown);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", a->workspace);
    ImGui::SameLine();
    if (ImGui::SmallButton("Change...")) app_workspace_pick(a);
}

// The Library: the projects of the workspace as one table (library.h), scanned when the start screen comes up and when the workspace changes. A tweak row's Open goes to the same
// Edit tweak opening as the list's (app_tweak_open_row on the original it is a tweak of).
static LibraryRow g_library[LIBRARY_MAX];
static int g_library_n = 0, g_library_pick = -1, g_library_filter = 0, g_library_origin = 0, g_library_seen = -1000;
static char g_library_search[64], g_library_for[APP_PATH];
static char g_library_why[200], g_library_copy[APP_PATH];   // why the chosen row was not duplicated; the copy to choose after the next scan

static LibraryJob *g_library_job;
static int g_library_reading = 0;   // a scan was started and its rows are not here yet

// the rows of a scan that ended: the recent ones first, the copy just made chosen
static void library_take(App *a)
{
    if (!g_library_reading || !library_job_poll(g_library_job, g_library, LIBRARY_MAX, &g_library_n)) return;
    g_library_reading = 0;
    const char *recent[RECENT_MAX];
    for (int i = 0; i < a->recent.count; ++i) recent[i] = a->recent.dir[i];
    library_sort_recent(g_library, g_library_n, recent, a->recent.count);
    g_library_pick = -1;
    for (int i = 0; i < g_library_n; ++i)
        if (strcmp(g_library[i].dir, g_library_copy) == 0) g_library_pick = i;
    g_library_copy[0] = g_library_why[0] = '\0';
    library_thumbs_clear();
}

// The workspace is read in a thread (library_job.h). The same workspace keeps its rows while it is read again; another one's go at once
static void library_refresh(App *a)
{
    if (strcmp(g_library_for, a->workspace) != 0) g_library_n = 0, g_library_pick = -1, library_thumbs_clear();
    snprintf(g_library_for, sizeof g_library_for, "%s", a->workspace);
    if (g_library_job == NULL) g_library_job = library_job_new();
    if (a->workspace[0] == '\0' || g_library_job == NULL) {
        g_library_n = 0, g_library_pick = -1, g_library_reading = 0;
        return;
    }
    library_job_start(g_library_job, a->workspace);
    g_library_reading = 1;
    library_job_wait(g_library_job, 100);   // most workspaces are there at once: no "reading" for one frame
}

// until its rows are taken, and only while the screen that takes them is up (a project opened meanwhile leaves the scan to end by itself)
int library_window_reading(void) { return g_library_reading && ImGui::GetFrameCount() - g_library_seen <= 1; }

static bool library_shown(const LibraryRow &r)
{
    if (g_library_filter == 1 && r.kind != LIBRARY_KIND_CAR) return false;
    if (g_library_filter == 2 && r.kind != LIBRARY_KIND_TRACK) return false;
    if (g_library_origin != 0 && r.origin != g_library_origin - 1) return false;   // 0 is All origins, then LIBRARY_ORIGIN_* in order
    if (g_library_search[0] == '\0') return true;
    char hay[2 * LIBRARY_NAME], needle[sizeof g_library_search];
    snprintf(hay, sizeof hay, "%s %s", r.name, r.id);
    snprintf(needle, sizeof needle, "%s", g_library_search);
    for (char *c = hay; *c != '\0'; ++c) *c = static_cast<char>(tolower(static_cast<unsigned char>(*c)));
    for (char *c = needle; *c != '\0'; ++c) *c = static_cast<char>(tolower(static_cast<unsigned char>(*c)));
    return strstr(hay, needle) != nullptr;
}

// opens a row by what it is: a car or a track by its folder, a tweak by the original it replaces
static void library_open(App *a, const LibraryRow &r)
{
    if (r.origin != LIBRARY_ORIGIN_RETOUCH || r.copy) {
        app_ask(a, r.kind == LIBRARY_KIND_CAR ? APP_ACT_OPEN_CAR_AT : APP_ACT_OPEN_AT, r.dir);
        return;
    }
    app_tweak_list_refresh(a);
    for (int i = 0; i < a->tweak_rows; ++i) {
        if (a->tweak_row[i].has && strcmp(a->tweak_row[i].id, r.id) == 0 && app_tweak_open_row(a, i)) return;
    }
    snprintf(a->status, sizeof a->status, "%s: the game's files for this tweak are not found", r.id);
}

// Delete asks, then moves the project's folder to the system trash (trash.h); Escape or Cancel keeps it
static void library_delete_popup(App *a, const LibraryRow &r)
{
    if (!ImGui::BeginPopupModal("Delete project", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;
    ImGui::Text("Move \"%s\" to the trash?", r.name);
    ImGui::TextDisabled("%s", r.dir);
    if (r.origin == LIBRARY_ORIGIN_RETOUCH && !r.copy) {
        ImGui::Text("Its edits are in its %s project, which stays and then shows as its own row: delete that row too to drop them.", r.kind == LIBRARY_KIND_CAR ? "car" : "track");
        ui_probe("library_delete_note");
    }
    ImGui::Spacing();
    const bool yes = ImGui::Button("Move to trash");
    ui_probe("library_delete_yes");
    ImGui::SameLine();
    const bool no = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    ui_probe("library_delete_no");
    if (yes) {
        char why[200], real[PATH_MAX];
#ifdef _WIN32   // core/win_posix.h, which has realpath, is put in front of the C files only
        const bool whole = _fullpath(real, r.dir, sizeof real) != nullptr;
#else
        const bool whole = realpath(r.dir, real) != nullptr;
#endif
        if (!whole) snprintf(real, sizeof real, "%s", r.dir);   // Recent keeps real paths; asked before the folder moves
        if (trash_move(r.dir, why, sizeof why)) {
            for (int i = a->recent.count - 1; i >= 0; --i)
                if (strcmp(a->recent.dir[i], real) == 0) app_recent_remove(a, i);
            snprintf(a->status, sizeof a->status, "%s is in the trash", r.name);
        } else snprintf(a->status, sizeof a->status, "%s was not deleted: %s", r.name, why);
        g_library_for[0] = '\0';   // scanned again at the next frame
    }
    if (yes || no) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// the four ways to start a project (design §3): Retouch, Clone and New open the one wizard (wizard_popup.cpp); Import has its own (import_popup.cpp)
static void origin_buttons(App *a)
{
    if (ImGui::Button("Retouch an original...")) {
        a->tweak_list = 1;
        a->tweak_pick = -1;
        a->wizard.open = 0;
        app_tweak_list_refresh(a);
    }
    ui_probe("door_tweak");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Change one of the game's own cars or tracks: its masks, its colors, its light. It replaces the original and never changes the race. Nothing goes into the game until you apply it to the game repo");
    ImGui::SameLine();
    if (ImGui::Button("Clone...")) app_wizard_open(a, WIZARD_CLONE, WIZARD_CAR, 0);
    ui_probe("origin_clone");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("A copy of one of the game's cars or tracks, or of one of your own, that appears beside it");
    ImGui::SameLine();
    if (ImGui::Button("New...")) app_wizard_open(a, WIZARD_NEW, WIZARD_TRACK, 0);
    ui_probe("origin_new");
    ImGui::SameLine();
    if (ImGui::Button("Import...")) a->import_tracks = 1;
    ui_probe("origin_import");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Tracks from your own copy of Action Ware 6, cars and tracks from your own Need for Speed III or II SE disc, or cars from Over Drivin' Skyline (Settings > Sources)");
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize("Settings").x);
    if (ImGui::SmallButton("Settings")) a->settings_dialog = 1;
    ui_probe("library_settings");
}

// the Origin filter's list: All origins, then the Library's own names of them
static void origin_filter()
{
    ImGui::SetNextItemWidth(140.0f);
    const bool open = ImGui::BeginCombo("##origin", g_library_origin == 0 ? "All origins" : library_origin_name(g_library_origin - 1));
    ui_probe("library_origin");
    if (!open) return;
    static const char *const probe[] = { "all", "new", "retouch", "clone", "imported" };
    for (int i = 0; i <= LIBRARY_ORIGIN_IMPORTED + 1; ++i) {
        char id[40];
        if (ImGui::Selectable(i == 0 ? "All origins" : library_origin_name(i - 1), g_library_origin == i)) g_library_origin = i;
        snprintf(id, sizeof id, "library_origin_%s", probe[i]);
        ui_probe(id);
    }
    ImGui::EndCombo();
}

static void library_view(App *a, SDL_Renderer *ren, float total)
{
    if (ImGui::GetFrameCount() - g_library_seen > 1 || strcmp(g_library_for, a->workspace) != 0 || a->library_stale) library_refresh(a), a->library_stale = 0;   // the screen was away (a project was open) or the workspace changed
    library_take(a);
    g_library_seen = ImGui::GetFrameCount();
    ImGui::SeparatorText("My projects");
    if (a->workspace[0] == '\0') {
        muted_wrapped("No workspace: choose one above.");
        return;
    }
    ImGui::SetNextItemWidth(120.0f);
    ImGui::Combo("##filter", &g_library_filter, "All\0Cars\0Tracks\0");
    ui_probe("library_filter");
    ImGui::SameLine();
    origin_filter();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(200.0f);
    ImGui::InputTextWithHint("##search", "search", g_library_search, sizeof g_library_search);
    ui_probe("library_search");
    if (g_library_reading) {
        muted_wrapped("Reading the workspace...");
        ui_probe("library_reading");
    }
    if (g_library_n == 0) {
        if (!g_library_reading) muted_wrapped("No projects yet.");
        return;
    }
    const float height = ImGui::GetContentRegionAvail().y > 260.0f ? 220.0f : 140.0f;
    if (ImGui::BeginTable("library", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, ImVec2(total, height))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        const ImVec2 thumb(56.0f, 30.0f);   // the card's 309 x 166
        ImGui::TableSetupColumn("##card", ImGuiTableColumnFlags_WidthFixed, thumb.x);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("Kind", ImGuiTableColumnFlags_WidthStretch, 0.7f);
        ImGui::TableSetupColumn("Origin", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableHeadersRow();
        for (int i = 0; i < g_library_n; ++i) {
            const LibraryRow &r = g_library[i];
            if (!library_shown(r)) continue;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            char probe[160];
            if (const ImTextureID card = library_thumb(ren, i, r.dir)) {
                ImGui::Image(card, thumb);
                snprintf(probe, sizeof probe, "library_thumb_%s", r.id);
                ui_probe(probe);
            }
            ImGui::TableNextColumn();
            ImGui::PushID(i);
            ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
            const bool clicked = ImGui::Selectable(r.name, g_library_pick == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0.0f, thumb.y));
            ImGui::PopStyleVar();
            if (clicked) {
                g_library_pick = i;
                g_library_why[0] = '\0';
                if (ImGui::IsMouseDoubleClicked(0)) library_open(a, r);
            }
            snprintf(probe, sizeof probe, "library_row_%s", r.id);
            ui_probe(probe);
            ImGui::PopID();
            ImGui::TableNextColumn();
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (thumb.y - ImGui::GetTextLineHeight()) / 2);
            ImGui::TextUnformatted(library_kind_name(r.kind));
            ImGui::TableNextColumn();
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (thumb.y - ImGui::GetTextLineHeight()) / 2);
            ImGui::TextUnformatted(library_origin_name(r.origin));
            ImGui::TableNextColumn();
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (thumb.y - ImGui::GetTextLineHeight()) / 2);
            ImGui::TextUnformatted(library_state_name(r.state));
        }
        ImGui::EndTable();
    }
    if (g_library_pick >= 0 && g_library_pick < g_library_n && !library_shown(g_library[g_library_pick])) g_library_pick = -1;   // the filters hide the chosen row: its buttons go with it
    if (g_library_pick >= 0 && g_library_pick < g_library_n) {
        const LibraryRow &r = g_library[g_library_pick];
        if (ImGui::Button("Open")) library_open(a, r);
        ui_probe("library_open");
        ImGui::SameLine();
        if (r.origin != LIBRARY_ORIGIN_RETOUCH) {   // a Retouch's files are its car's or track's: there is nothing of its own to copy
            if (ImGui::Button("Duplicate")) {
                if (project_duplicate(r.dir, g_library_copy, sizeof g_library_copy, g_library_why, sizeof g_library_why)) g_library_for[0] = '\0';
                else g_library_copy[0] = '\0';
            }
            ui_probe("library_duplicate");
            ImGui::SameLine();
        }
        if (ImGui::Button("Delete...")) ImGui::OpenPopup("Delete project");
        ui_probe("library_delete");
        ImGui::SameLine();
        ImGui::TextDisabled("%s", r.dir);
        char detail[320];
        library_detail(&r, detail, sizeof detail);
        ImGui::TextUnformatted(detail);
        ui_probe("library_detail");
        if (g_library_why[0] != '\0') {
            ImGui::TextWrapped("Not duplicated: %s", g_library_why);
            ui_probe("library_duplicate_why");
        }
        library_delete_popup(a, r);
    }
}

// a recent project outside the default workspace: the table above does not have it
static bool recent_outside(const App *a, int i)
{
    return !recent_inside(a->recent.dir[i], a->workspace);
}

// whether the start screen still has its Recent lists: with no workspace they are all there is; with the default one, for what was opened elsewhere
static bool recent_wanted(const App *a)
{
    if (a->workspace[0] == '\0') return true;
    if (strcmp(a->workspace, a->workspace_default) != 0) return false;
    for (int i = 0; i < a->recent.count; ++i)
        if (recent_outside(a, i)) return true;
    return false;
}

// the recent projects of one kind that no table lists (all of them with no workspace, else those outside it), each removable with a right click, and a
// button that forgets those shown
static void recent_list(App *a, int kind, float width)
{
    int shown = 0;
    int remove = -1;
    for (int i = 0; i < a->recent.count; ++i) {
        if (a->recent.kind[i] != kind || (a->workspace[0] != '\0' && !recent_outside(a, i))) continue;
        ++shown;
        const bool there = recent_present(a->recent.dir[i], a->recent.kind[i]);
        ImGui::PushID(1000 + i);
        ImGui::BeginDisabled(!there);   // a folder that is gone is greyed
        if (ImGui::Selectable(leaf(a->recent.dir[i]), false, 0, ImVec2(width, 0))) app_ask(a, APP_ACT_RECENT, a->recent.dir[i]);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s%s\nRight click: remove from Recent", a->recent.dir[i], there ? "" : "\nnot found: the folder was moved or deleted");
        if (ImGui::BeginPopupContextItem("recent item")) {
            if (ImGui::MenuItem("Remove from Recent")) remove = i;
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (remove >= 0) app_recent_remove(a, remove);
    if (shown == 0) muted_wrapped("Nothing opened yet.");
    else if (ImGui::SmallButton(kind == RECENT_CAR ? "Clear recent cars" : "Clear recent tracks")) app_recent_clear(a, kind);
}

void start_screen(App *a, SDL_Renderer *ren)
{
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking |
                                   ImGuiWindowFlags_NoBringToFrontOnFocus;
    if (ImGui::Begin("Start", nullptr, flags)) {
        const float width = ImGui::GetContentRegionAvail().x, total = width < 800.0f ? width : 800.0f;
        ImGui::SetCursorPosX((width - total) / 2 + ImGui::GetStyle().WindowPadding.x);
        ImGui::BeginGroup();
        ImGui::Dummy(ImVec2(0, 18));
        ImGui::SetWindowFontScale(1.6f);
        ImGui::TextUnformatted("Spirited Drive Studio");
        ImGui::SetWindowFontScale(1.0f);
        muted_wrapped("Make cars and tracks for Spirited Drive.");
        if (a->tweak_list == 0) first_run_row(a);   // the first start: where the CD's files are, before the doors (with the Retouch window up it is that window's)
        workspace_row(a);
        ImGui::Dummy(ImVec2(0, 10));
        origin_buttons(a);
        library_view(a, ren, total);
        if (recent_wanted(a)) {   // a chosen workspace's table above holds what was opened
            const float half = total / 2 - 16;
            ImGui::SeparatorText("Recent");
            if (ImGui::BeginTable("recent", 2, ImGuiTableFlags_SizingStretchSame, ImVec2(total, 0))) {
                ImGui::TableNextColumn();
                recent_list(a, RECENT_CAR, half);
                ImGui::TableNextColumn();
                recent_list(a, RECENT_TRACK, half);
                ImGui::EndTable();
            }
        }
        if (a->status[0] != '\0') {
            ImGui::Dummy(ImVec2(0, 10));
            muted_wrapped("%s", a->status);
        }
        ImGui::EndGroup();
    }
    ImGui::End();
}

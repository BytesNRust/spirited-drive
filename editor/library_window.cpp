// The start screen (panels.h): what Studio shows with nothing open. The Library's table of the workspace's projects (library.h), the doors that start one, and the recent lists.
#include "panels.h"
#include "manager_fonts.h"
#include "help_marker.h"
#include "library_thumbs.h"
#include "photo_thumbs.h"
#include "path_elide.h"
#include "ui_probe.h"
#include "ui.h"

#include "imgui.h"

extern "C" {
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
static bool g_library_continue = false;   // the first row is the project opened last
static bool g_library_list = false;   // the table, not the cards
static ImVec4 g_accent;   // the theme's button color: on this screen only Open wears it, the rest are grey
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
    g_library_continue = g_library_n > 0 && a->recent.count > 0 && library_row_is(&g_library[0], recent[0]);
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
int library_window_reading(void) { return ((g_library_reading || library_thumbs_pending()) && ImGui::GetFrameCount() - g_library_seen <= 1) || photo_thumbs_pending(); }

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
    const TweakRow *row = nullptr;
    for (int i = 0; i < a->tweak_rows && row == nullptr; ++i) {
        if (a->tweak_row[i].has && strcmp(a->tweak_row[i].id, r.id) == 0) row = &a->tweak_row[i];
    }
    if (row != nullptr && row->usable && app_tweak_open_row_window(a, (int)(row - a->tweak_row))) return;
    if (a->create.busy || a->open_error[0] != '\0') return;   // one is being made, or the open has said why itself
    const char *why = row == nullptr ? "the game's files for this tweak are not found" : !row->usable ? row->why : a->status;
    char said[APP_MSG];
    snprintf(said, sizeof said, "Could not open %s: %s", r.id, why);
    snprintf(a->open_error, sizeof a->open_error, "%s", said);
    snprintf(a->status, sizeof a->status, "%s", said);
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

// one of the doors of the left column: a drawn icon, the action's name and what it is for
static bool door(const char *id, const char *name, const char *line, int icon)
{
    const ImVec2 p = ImGui::GetCursorScreenPos(), s(ImGui::GetContentRegionAvail().x, 56);
    const bool hit = ImGui::Button(id, s);
    ImDrawList *d = ImGui::GetWindowDrawList();
    const ImU32 ink = ImGui::GetColorU32(ImGuiCol_Text), accent = ImGui::GetColorU32(ImGuiCol_CheckMark), dim = ImGui::GetColorU32(ImGuiCol_Text, 0.62f);
    const float x = p.x + 24, y = p.y + 28;
    if (icon == 0) {   // new: a plus
        d->AddLine(ImVec2(x - 9, y), ImVec2(x + 9, y), accent, 3);
        d->AddLine(ImVec2(x, y - 9), ImVec2(x, y + 9), accent, 3);
    } else if (icon == 1) {   // retouch: a pencil
        d->AddLine(ImVec2(x - 5, y + 5), ImVec2(x + 9, y - 9), accent, 5);
        d->AddTriangleFilled(ImVec2(x - 11, y + 11), ImVec2(x - 8, y + 2), ImVec2(x - 2, y + 8), accent);
    } else if (icon == 2) {   // clone: two sheets
        d->AddRect(ImVec2(x - 9, y - 9), ImVec2(x + 3, y + 3), accent, 2.0f, 0, 2.0f);
        d->AddRect(ImVec2(x - 3, y - 3), ImVec2(x + 9, y + 9), accent, 2.0f, 0, 2.0f);
    } else {   // import: an arrow into a tray
        d->AddLine(ImVec2(x, y - 10), ImVec2(x, y + 3), accent, 3);
        d->AddTriangleFilled(ImVec2(x - 6, y), ImVec2(x + 6, y), ImVec2(x, y + 7), accent);
        d->AddLine(ImVec2(x - 9, y + 11), ImVec2(x + 9, y + 11), accent, 3);
    }
    d->AddText(ImVec2(p.x + 46, p.y + 10), ink, name);
    d->AddText(ImVec2(p.x + 46, p.y + 32), dim, line);
    return hit;
}

// the four ways to start a project (design §3): Retouch, Clone and New open the one wizard (wizard_popup.cpp); Import has its own (import_popup.cpp)
static void left_column(App *a)
{
    ImGui::PushFont(manager_font_display(), (float)UI_FONT_TITLE);
    ImGui::TextUnformatted("Spirited Drive");
    ImGui::PopFont();
    ImGui::TextColored(ImGui::GetStyleColorVec4(ImGuiCol_CheckMark), "Studio");
    ImGui::Dummy(ImVec2(0, 12));
    if (door("##new", "New", "A car or a track", 0)) app_wizard_open(a, WIZARD_NEW, WIZARD_TRACK, 0);
    ui_probe("origin_new");
    if (door("##retouch", "Retouch an original", "Change a CD car or track", 1)) {
        a->tweak_list = 1;
        a->tweak_pick = -1;
        a->wizard.open = 0;
        app_tweak_list_refresh(a);
    }
    ui_probe("door_tweak");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Change one of the game's own cars or tracks: its masks, its colors, its light. It replaces the original and never changes the race. Nothing goes into the game until you apply it to the game repo");
    if (door("##clone", "Clone", "Start from an existing one", 2)) app_wizard_open(a, WIZARD_CLONE, WIZARD_CAR, 0);
    ui_probe("origin_clone");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("A copy of one of the game's cars or tracks, or of one of your own, that appears beside it");
    ImGui::BeginDisabled(!a->cd_found);   // what is imported is made over the CD's files: shaded until the CD is there
    if (door("##import", "Import", "From other games", 3)) a->import_tracks = 1;
    ImGui::EndDisabled();
    ui_probe("origin_import");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Tracks from your own copy of Action Ware 6, cars and tracks from your own Need for Speed III or II SE disc, or cars from Over Drivin' Skyline (Settings > Sources)");
    const float foot = ImGui::GetWindowHeight() - ImGui::GetFrameHeight() - ImGui::GetStyle().WindowPadding.y;
    if (foot > ImGui::GetCursorPosY()) ImGui::SetCursorPosY(foot);
    if (ImGui::Button("Settings", ImVec2(ImGui::GetContentRegionAvail().x, 0))) a->settings_dialog = 1;
    ui_probe("library_settings");
}

static ImVec4 state_colour(int state)
{
    if (state == LIBRARY_STATE_DRAFT) return ImVec4(0.84f, 0.64f, 0.27f, 1.0f);
    if (state == LIBRARY_STATE_PACKED) return ImVec4(0.41f, 0.63f, 0.84f, 1.0f);
    return ImVec4(0.41f, 0.70f, 0.47f, 1.0f);
}

// a project with no card picture: a car's side, or a track's plan
static void placeholder(ImDrawList *d, ImVec2 p, ImVec2 s, int kind)
{
    const ImU32 line = IM_COL32(120, 120, 126, 255);
    const float x = p.x + s.x / 2, y = p.y + s.y / 2, u = s.y / 100.0f;
    if (kind == LIBRARY_KIND_CAR) {
        const ImVec2 body[] = { { -68, 14 }, { -66, -2 }, { -38, -6 }, { -16, -24 }, { 18, -24 }, { 42, -5 }, { 66, 0 }, { 68, 14 } };
        ImVec2 at[8];
        for (int i = 0; i < 8; ++i) at[i] = ImVec2(x + body[i].x * u, y + body[i].y * u);
        d->AddPolyline(at, 8, line, ImDrawFlags_Closed, 2.0f);
        for (int side = -1; side <= 1; side += 2) {
            const float wx = 40.0f * (float)side;
            d->AddCircleFilled(ImVec2(x + wx * u, y + 15 * u), 11 * u, IM_COL32(32, 32, 36, 255));
            d->AddCircle(ImVec2(x + wx * u, y + 15 * u), 11 * u, line, 0, 2.0f);
        }
    } else {
        d->AddBezierCubic(ImVec2(x - 55 * u, y + 20 * u), ImVec2(x - 70 * u, y - 45 * u), ImVec2(x - 5 * u, y - 30 * u), ImVec2(x, y - 5 * u), line, 3.0f);
        d->AddBezierCubic(ImVec2(x, y - 5 * u), ImVec2(x + 10 * u, y + 30 * u), ImVec2(x + 70 * u, y - 55 * u), ImVec2(x + 58 * u, y + 12 * u), line, 3.0f);
        d->AddBezierCubic(ImVec2(x + 58 * u, y + 12 * u), ImVec2(x + 45 * u, y + 45 * u), ImVec2(x - 45 * u, y + 45 * u), ImVec2(x - 55 * u, y + 20 * u), line, 3.0f);
    }
}

// `card` centred in the box `s` at `p`, in its own shape (a track's picture is not as wide as a car's card)
static void fitted(ImTextureID card, ImVec2 p, ImVec2 s, const char *probe)
{
    float w = s.x, h = s.y;
    SDL_GetTextureSize(reinterpret_cast<SDL_Texture *>(card), &w, &h);
    const float k = w * s.y > h * s.x ? s.x / w : s.y / h;
    const ImVec2 size(w * k, h * k);
    ImGui::SetCursorScreenPos(ImVec2(p.x + (s.x - size.x) * 0.5f, p.y + (s.y - size.y) * 0.5f));
    ImGui::Image(card, size);
    if (probe != nullptr) ui_probe(probe);
}

// the project's card picture in the box `s` at `p`, or the placeholder; `probe` it as the row's thumbnail when there is one
static void picture(SDL_Renderer *ren, int row, const LibraryRow &r, ImVec2 p, ImVec2 s, const char *probe)
{
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->AddRectFilled(p, ImVec2(p.x + s.x, p.y + s.y), IM_COL32(32, 32, 36, 255), 4.0f);
    const ImTextureID card = library_thumb(ren, row, r);
    if (!card) {
        placeholder(d, p, s, r.kind);
        return;
    }
    fitted(card, p, s, probe);
}

static void state_line(const LibraryRow &r)
{
    ImGui::TextColored(state_colour(r.state), "%s", library_state_name(r.state));
    ImGui::SameLine();
    ImGui::TextDisabled("%s  %s", library_kind_name(r.kind), library_origin_name(r.origin));
}

static void choose(App *a, int i)
{
    g_library_pick = i;
    g_library_why[0] = '\0';
    if (ImGui::GetIO().MouseClickedLastCount[0] == 2) library_open(a, g_library[i]);   // the card answers on the release, when the click is no longer "double clicked"
}

// the project opened last, offered to go on with
static void continue_card(App *a, SDL_Renderer *ren)
{
    if (!g_library_continue || g_library_n == 0) return;
    const int at = 0;
    const LibraryRow &r = g_library[at];
    ImGui::TextDisabled("CONTINUE");
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.11f, 0.11f, 0.125f, 1.0f));
    if (ImGui::BeginChild("continue", ImVec2(0, 80), 0, ImGuiWindowFlags_NoScrollbar)) {
        const ImVec2 p = ImGui::GetCursorScreenPos(), s(119, 64);
        picture(ren, at, r, ImVec2(p.x + 8, p.y + 8), s, nullptr);
        ImGui::SetCursorPos(ImVec2(s.x + 24, 20));
        ImGui::BeginGroup();
        ImGui::TextUnformatted(r.name);
        state_line(r);
        ImGui::EndGroup();
        ImGui::SetCursorPos(ImVec2(ImGui::GetWindowWidth() - 112, 24));
        ImGui::PushStyleColor(ImGuiCol_Button, g_accent);
        if (ImGui::Button("Open", ImVec2(96, 32))) library_open(a, r);
        ImGui::PopStyleColor();
        ui_probe("library_continue");
        if (ImGui::IsWindowHovered() && ImGui::IsMouseDoubleClicked(0)) library_open(a, r);
    }
    ImGui::EndChild();
    ui_probe("library_continue_card");
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, 4));
}

static void library_cards(App *a, SDL_Renderer *ren, float height)
{
    if (ImGui::BeginChild("cards", ImVec2(0, height))) {
        const float gap = 16.0f, room = ImGui::GetContentRegionAvail().x;
        const int columns = room + gap >= 192 + gap ? (int)((room + gap) / (192 + gap)) : 1;
        const float w = (room - gap * (columns - 1)) / columns, h = w * 166 / 309;   // the card's 309 x 166
        const float tall = h + 4 + 2 * ImGui::GetTextLineHeightWithSpacing();
        const ImVec2 origin = ImGui::GetCursorPos();
        int n = 0;
        for (int i = 0; i < g_library_n; ++i) {
            const LibraryRow &r = g_library[i];
            if (!library_shown(r)) continue;
            const ImVec2 at(origin.x + (n % columns) * (w + gap), origin.y + (n / columns) * (tall + gap));
            ++n;
            ImGui::SetCursorPos(at);
            if (!ImGui::IsRectVisible(ImVec2(w, tall))) {   // a card out of view reads no picture
                ImGui::Dummy(ImVec2(w, tall));
                continue;
            }
            const ImVec2 p = ImGui::GetCursorScreenPos();
            char probe[160];
            ImGui::PushID(i);
            ImGui::SetNextItemAllowOverlap();
            if (ImGui::InvisibleButton("card", ImVec2(w, tall))) choose(a, i);
            const bool over = ImGui::IsItemHovered();
            snprintf(probe, sizeof probe, "library_row_%s", r.id);
            ui_probe(probe);
            snprintf(probe, sizeof probe, "library_thumb_%s", r.id);
            picture(ren, i, r, p, ImVec2(w, h), probe);
            if (over || g_library_pick == i) ImGui::GetWindowDrawList()->AddRect(p, ImVec2(p.x + w, p.y + h), ImGui::GetColorU32(ImGuiCol_CheckMark), 4.0f, 0, 2.0f);
            ImGui::PushClipRect(p, ImVec2(p.x + w, p.y + tall), true);
            ImGui::SetCursorPos(ImVec2(at.x, at.y + h + 4));
            ImGui::TextUnformatted(r.name);
            ImGui::SetCursorPos(ImVec2(at.x, at.y + h + 4 + ImGui::GetTextLineHeightWithSpacing()));
            state_line(r);
            ImGui::PopClipRect();
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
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

// All / Cars / Tracks as chips, each with how many the workspace holds of it (the origin and the search leave the numbers as they are)
static void kind_chips()
{
    static const char *const name[] = { "All", "Cars", "Tracks" }, *const probe[] = { "all", "cars", "tracks" };
    int count[3] = { g_library_n, 0, 0 };
    for (int i = 0; i < g_library_n; ++i) ++count[g_library[i].kind == LIBRARY_KIND_TRACK ? 2 : 1];
    for (int i = 0; i < 3; ++i) {
        char label[40], id[48];
        snprintf(label, sizeof label, "%s %d###kind_%s", name[i], count[i], probe[i]);
        const bool chosen = g_library_filter == i;
        if (i > 0) ImGui::SameLine();
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 12.0f);
        if (chosen) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button(label)) g_library_filter = i;
        if (chosen) ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        snprintf(id, sizeof id, "library_kind_%s", probe[i]);
        ui_probe(id);
        snprintf(id, sizeof id, "library_count_%s_%d", probe[i], count[i]);
        ui_probe(id);
    }
}

// the same turning bar as the other waits, in a slot as wide as the widest of its four
static void reading_note()
{
    const float x = ImGui::GetCursorPosX(), wide = ImGui::CalcTextSize("Reading the workspace... \\").x;
    ImGui::TextDisabled("Reading the workspace... %c", "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
    ui_probe("library_reading");
    ImGui::SameLine(x + wide);
    ImGui::NewLine();
}

static void library_view(App *a, SDL_Renderer *ren)
{
    ImGui::SeparatorText("My projects");
    if (a->workspace[0] == '\0') {
        muted_wrapped("No workspace: choose one above.");
        return;
    }
    kind_chips();
    ImGui::SameLine();
    origin_filter();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(200.0f);
    ImGui::InputTextWithHint("##search", "search", g_library_search, sizeof g_library_search);
    ui_probe("library_search");
    ImGui::SameLine();
    if (ImGui::Button(g_library_list ? "Cards" : "List")) g_library_list = !g_library_list;
    ui_probe("library_view_list");
    if (g_library_reading && g_library_n > 0) {   // read again: beside the filters, so the cards stay where they are
        ImGui::SameLine();
        reading_note();
    }
    if (g_library_n == 0) {
        if (!g_library_reading) {
            muted_wrapped("No projects yet.");
            return;
        }
        const ImVec2 room = ImGui::GetContentRegionAvail(), text = ImGui::CalcTextSize("Reading the workspace... |");
        ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX() + (room.x - text.x) / 2, ImGui::GetCursorPosY() + (room.y - text.y) / 2));
        reading_note();
        return;
    }
    // what is left, less the chosen project's buttons and lines
    float below = g_library_pick >= 0 ? 3 * ImGui::GetFrameHeightWithSpacing() : 0;
    if (a->status[0] != '\0')   // the status line under the library (start_screen): the page itself must not scroll
        below += 10 + ImGui::CalcTextSize(a->status, nullptr, false, ImGui::GetContentRegionAvail().x).y + 2 * ImGui::GetStyle().ItemSpacing.y;
    float height = ImGui::GetContentRegionAvail().y - below;
    if (height < 140.0f) height = 140.0f;
    if (!g_library_list) library_cards(a, ren, height);
    else if (ImGui::BeginTable("library", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, ImVec2(0, height))) {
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
            if (const ImTextureID card = library_thumb(ren, i, r)) {
                const ImVec2 at = ImGui::GetCursorScreenPos();
                snprintf(probe, sizeof probe, "library_thumb_%s", r.id);
                fitted(card, at, thumb, probe);
                ImGui::SetCursorScreenPos(at);
                ImGui::Dummy(thumb);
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
        ImGui::PushStyleColor(ImGuiCol_Button, g_accent);
        if (ImGui::Button("Open")) library_open(a, r);
        ImGui::PopStyleColor();
        ui_probe("library_open");
        ImGui::SameLine();
        if (r.origin != LIBRARY_ORIGIN_RETOUCH) {   // a Retouch's files are its car's or track's: there is nothing of its own to copy
            if (ImGui::Button("Duplicate")) {
                g_library_why[0] = '\0';
                app_duplicate_start(a, r.dir);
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

// one of the two steps of the first start: its number in a blue disc, what it is, and under it the row that does it
static void step_head(const char *n, const char *title, const char *probe)
{
    ImGui::Dummy(ImVec2(0, 8));
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float r = ImGui::GetTextLineHeight() * 0.75f;
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->AddCircleFilled(ImVec2(p.x + r, p.y + r), r, ImGui::GetColorU32(ImGuiCol_CheckMark));
    const ImVec2 t = ImGui::CalcTextSize(n);
    d->AddText(ImVec2(p.x + r - t.x / 2, p.y + r - t.y / 2), IM_COL32(12, 12, 16, 255), n);
    ImGui::Dummy(ImVec2(2 * r, 2 * r));
    ui_probe(probe);
    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + r - ImGui::GetTextLineHeight() / 2);
    ImGui::TextUnformatted(title);
}

void start_screen(App *a, SDL_Renderer *ren)
{
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking |
                                   ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::PushFont(manager_font_body(), (float)UI_FONT_BODY);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    const bool open = ImGui::Begin("Start", nullptr, flags);
    ImGui::PopStyleVar();
    if (open) {
        g_accent = ImGui::GetStyleColorVec4(ImGuiCol_Button);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.22f, 0.25f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.29f, 0.29f, 0.33f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.34f, 0.34f, 0.39f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.10f, 0.115f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 16));
        if (ImGui::BeginChild("left", ImVec2(264, 0), ImGuiChildFlags_AlwaysUseWindowPadding)) left_column(a);
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::SameLine(0, 0);
        if (ImGui::BeginChild("right", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding)) {
            if (a->opening.copied) {
                a->opening.copied = 0;
                if (a->opening.ok) snprintf(g_library_copy, sizeof g_library_copy, "%s", a->opening.copy), g_library_for[0] = '\0';
                else snprintf(g_library_why, sizeof g_library_why, "%s", a->opening.copy_why);
            }
            if (ImGui::GetFrameCount() - g_library_seen > 1 || strcmp(g_library_for, a->workspace) != 0 || a->library_stale) library_refresh(a), a->library_stale = 0;   // the screen was away (a project was open) or the workspace changed
            library_take(a);
            library_thumbs_cd(a->export_src.cd);
            library_thumbs_collect(ren);
            g_library_seen = ImGui::GetFrameCount();
            // The first start (no project yet), two steps: where the CD's files are (with the Retouch window up it is that window's), then the workspace, there
            // already or to choose. With projects to show they are not steps: only what is missing is asked
            const bool offered = app_workspace_offer(a) != 0, first = !g_library_reading && g_library_n == 0;
            const bool asked = first && a->tweak_list == 0 && !a->cd_found && !a->cd_put_aside;
            if (asked) step_head("1", "Your Need for Speed SE CD", "first_step_1");
            if (a->tweak_list == 0) first_run_row(a);
            if (asked || (first && offered)) step_head("2", "Your workspace", "first_step_2");
            if (asked || a->workspace[0] == '\0') workspace_row(a);
            continue_card(a, ren);
            if (!offered) library_view(a, ren);   // with the workspace still to choose there is nothing to list
            if (recent_wanted(a) && (a->workspace[0] != '\0' || a->recent.count > 0)) {   // a chosen workspace's projects above hold what was opened
                const float half = ImGui::GetContentRegionAvail().x / 2 - 16;
                ImGui::SeparatorText("Recent");
                ui_probe("recent_lists");
                if (ImGui::BeginTable("recent", 2, ImGuiTableFlags_SizingStretchSame)) {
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
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
    }
    ImGui::End();
    ImGui::PopFont();
}

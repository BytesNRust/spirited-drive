// The start screen and the car's panels (panels.h): what Studio shows with nothing open, and what it shows of an open car (read only for now).
#include "panels.h"
#include "help_marker.h"
#include "ui_probe.h"
#include "handling_panel.h"
#include "physics_popup.h"
#include "path_elide.h"
#include "sheet_ui.h"
#include "sound_listen.h"
#include "ui_probe.h"

#include "imgui.h"
#include "library_thumbs.h"

extern "C" {
#include "car_export.h"
#include "command_keys.h"
#include "car_race.h"
#include "step_nav.h"
#include "app_sheet.h"
#include "car_photos.h"
#include "formats/car_piece.h"
#include "formats/car_paint.h"
#include "duplicate.h"
#include "library.h"
#include "trash.h"
}

#include <ctype.h>
#include <float.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const PANEL_CAR = "Car", *const PANEL_MASKS = "Masks", *const PANEL_RACE = "Drive###Race";   // shown "Drive"; the ### id keeps it apart from the track editor's Drive, which shares the ini (ImGui keys a window's settings by the part after ###: a layout saved with the old "Race" window keeps this one in its dock, checked by hand with an ini the old build wrote)

namespace {

void muted_wrapped(const char *format, ...) IM_FMTARGS(1);
void muted_wrapped(const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

// the last component of a folder path
const char *leaf(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash != nullptr && slash[1] != '\0' ? slash + 1 : path;
}

}   // namespace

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
static int g_library_n = 0, g_library_pick = -1, g_library_filter = 0, g_library_seen = -1000;
static char g_library_search[64], g_library_for[APP_PATH];
static char g_library_why[200], g_library_copy[APP_PATH];   // why the chosen row was not duplicated; the copy to choose after the next scan

static void library_refresh(App *a)
{
    g_library_n = a->workspace[0] != '\0' ? library_scan(a->workspace, g_library, LIBRARY_MAX) : 0;
    const char *recent[RECENT_MAX];
    for (int i = 0; i < a->recent.count; ++i) recent[i] = a->recent.dir[i];
    library_sort_recent(g_library, g_library_n, recent, a->recent.count);
    snprintf(g_library_for, sizeof g_library_for, "%s", a->workspace);
    g_library_pick = -1;
    for (int i = 0; i < g_library_n; ++i)
        if (strcmp(g_library[i].dir, g_library_copy) == 0) g_library_pick = i;
    g_library_copy[0] = g_library_why[0] = '\0';
    library_thumbs_clear();
}

static bool library_shown(const LibraryRow &r)
{
    if (g_library_filter == 1 && r.kind != LIBRARY_KIND_CAR) return false;
    if (g_library_filter == 2 && r.kind != LIBRARY_KIND_TRACK) return false;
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
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Tracks from your own copy of Action Ware 6 (Settings > Sources)");
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize("Settings").x);
    if (ImGui::SmallButton("Settings")) a->settings_dialog = 1;
    ui_probe("library_settings");
}

static void library_view(App *a, SDL_Renderer *ren, float total)
{
    if (ImGui::GetFrameCount() - g_library_seen > 1 || strcmp(g_library_for, a->workspace) != 0 || a->library_stale) library_refresh(a), a->library_stale = 0;   // the screen was away (a project was open) or the workspace changed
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
    ImGui::SetNextItemWidth(200.0f);
    ImGui::InputTextWithHint("##search", "search", g_library_search, sizeof g_library_search);
    ui_probe("library_search");
    if (g_library_n == 0) {
        muted_wrapped("No projects yet.");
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

namespace {

const ImVec4 BAD_TEXT(1.0f, 0.35f, 0.35f, 1.0f);

void problem_text(const char *text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, BAD_TEXT);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

// the first problem of `field` (and of colour `paint` when the field is the colors), or nullptr
const CarEditProblem *problem_for(const CarEditProblem *list, int count, int field, int paint = -1)
{
    for (int i = 0; i < count; ++i)
        if (list[i].field == field && (field != CE_PAINTS || list[i].paint == paint)) return &list[i];
    return nullptr;
}

// one row of the card: its label, a text box (red when the field has a problem), and the problem under it
void text_row(App *a, int field, const CarEditProblem *problems, int count)
{
    const CarEditProblem *bad = problem_for(problems, count, field);
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(car_edit_label(field));
    ImGui::TableSetColumnIndex(1);
    char buf[CE_VALUE_MAX];
    snprintf(buf, sizeof buf, "%s", a->edit.now.value[field]);
    ImGui::PushID(field);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (bad != nullptr) ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.45f, 0.10f, 0.10f, 1.0f));
    if (ImGui::InputText("##v", buf, sizeof buf)) car_edit_set(&a->edit, field, buf);
    ui_probe_scope("card"), ui_probe(car_edit_label(field)), ui_probe_scope("");   // the card row by its label ("card_Name")
    if (bad != nullptr) ImGui::PopStyleColor();
    ImGui::PopID();
    if (bad != nullptr) problem_text(bad->text);
}

// a row with a few words to choose from; "" is `none` (the card gives no line)
void word_row(App *a, int field, const char *none, const char *const *words, int word_count, const CarEditProblem *problems, int count)
{
    const CarEditProblem *bad = problem_for(problems, count, field);
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(car_edit_label(field));
    ImGui::TableSetColumnIndex(1);
    const char *now = a->edit.now.value[field];
    ImGui::PushID(field);
    const bool sound = field == CE_SOUND_FROM;   // its row also has «Listen»
    ImGui::SetNextItemWidth(sound ? -(ImGui::CalcTextSize("Listen").x + 2 * ImGui::GetStyle().FramePadding.x + ImGui::GetStyle().ItemSpacing.x) : -FLT_MIN);
    if (bad != nullptr) ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.45f, 0.10f, 0.10f, 1.0f));
    if (ImGui::BeginCombo("##w", now[0] != '\0' ? now : none)) {
        if (none != nullptr) {
            if (ImGui::Selectable(none, now[0] == '\0')) car_edit_set(&a->edit, field, "");
            if (field == CE_LICENCE) ui_probe("licence_none");
        }
        for (int i = 0; i < word_count; ++i) {
            if (ImGui::Selectable(words[i], strcmp(now, words[i]) == 0)) car_edit_set(&a->edit, field, words[i]);
            if (field == CE_LICENCE) {
                char probe[24];
                snprintf(probe, sizeof probe, "licence_%d", i);
                ui_probe(probe);
            }
            if (!sound) continue;
            char probe[24];
            snprintf(probe, sizeof probe, "sound_from_%s", words[i]);
            ui_probe(probe);
            if (strcmp(now, words[i]) == 0) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    if (sound) ui_probe("sound_from_box");
    if (field == CE_LICENCE) ui_probe("licence_box");
    if (bad != nullptr) ImGui::PopStyleColor();
    if (sound) {
        ImGui::SameLine();
        ImGui::BeginDisabled(now[0] == '\0' || bad != nullptr || !a->cd_found);
        if (ImGui::Button("Listen")) sound_listen_start(a, now);
        ui_probe("listen_engine");
        ImGui::EndDisabled();
    }
    ImGui::PopID();
    if (bad != nullptr) problem_text(bad->text);
}

// the Showcase photos: the pictures the game's Car Showcase shows for this car, in order (the card's photos= line, an undo step each)
void photos_section(App *a, const CarEditProblem *problems, int count)
{
    char names[MOD_INI_PHOTOS_MAX][MOD_INI_PHOTO_NAME_MAX + 1];
    const int n = car_photos_split(a->edit.now.value[CE_PHOTOS], names, MOD_INI_PHOTOS_MAX);
    char photos_dir[APP_PATH];
    app_photos_dir(a, photos_dir, sizeof photos_dir);
    ImGui::PushID("showcase_photos");   // the rows' ids must not meet the Colors rows' (both number their rows from 0)
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Showcase photos");
    ImGui::SameLine();
    help_marker("The pictures of this car in the game's Car Showcase, in this order. Add photo... copies a PNG (100x60 to 1280x960; 450x254 fits the page) into the car's folder "
                "under a safe name and lists it on the card (photos=). Save writes the line, and removes the copies you took off the list.");
    ImGui::Separator();
    if (n == 0) {
        muted_wrapped("No photos");
        ImGui::SameLine();
        help_marker("With no showcase photos the game's Car Showcase shows only the card photo.");
    }
    for (int i = 0; i < n; ++i) {
        uint32_t w = 0, h = 0;
        const bool there = car_photos_size(photos_dir, names[i], &w, &h) != 0;
        ImGui::PushID(ui_probe_row_id(0, i));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(names[i]);
        ImGui::SameLine();
        if (there) ImGui::TextDisabled("%ux%u", (unsigned)w, (unsigned)h);
        else {
            ImGui::TextColored(BAD_TEXT, "missing");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The car's folder has no PNG of this name");
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(i == 0);
        if (ImGui::SmallButton("Up")) app_photo_move(a, i, -1);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(i == n - 1);
        if (ImGui::SmallButton("Down")) app_photo_move(a, i, 1);
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::SmallButton("Remove")) app_photo_remove(a, i);
        { char name[24]; snprintf(name, sizeof name, "photo%d_remove", i); ui_probe(name); }
        ImGui::PopID();
    }
    const CarEditProblem *bad = problem_for(problems, count, CE_PHOTOS);
    if (bad != nullptr) problem_text(bad->text);
    const bool full = n >= MOD_INI_PHOTOS_MAX;
    ImGui::BeginDisabled(full);
    if (ImGui::Button("Add photo...")) a->photo_dialog = 1;
    ImGui::EndDisabled();
    if (full && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("A card keeps up to %d photos", MOD_INI_PHOTOS_MAX);
    ImGui::PopID();
}

// the car's own sounds (pieces 2, 3): WAVs in its folder, in place of Sound from's engine and gear change; engine_off.wav only beside engine.wav
void engine_section(App *a)
{
    static const struct { const char *label, *file, *without, *choose, *remove; } ROWS[APP_SOUNDS] = {
        { "Under load", "engine.wav", "Sound from's", "engine_choose", "engine_remove" },
        { "Off the throttle", "engine_off.wav", "the sound under load", "engine_off_choose", "engine_off_remove" },
        { "Gear change", "shift.wav", "Sound from's", "shift_choose", "shift_remove" },
    };
    ImGui::PushID("own_engine");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Own sounds");
    ImGui::SameLine();
    help_marker("Optional. Under load and off the throttle: loops of this car's engine, recorded at mid revs, pitched by the game with the revs. Gear change: its click, "
                "played once, heard from the driver's seat. PCM WAV, 8000 to 48000 Hz, 1/20 to 10 seconds. Choose... copies the file into the car's folder at once; "
                "Remove deletes that copy. Sound from still gives the other sounds. Listen plays the engine.");
    ImGui::Separator();
    for (int k = 0; k < APP_SOUNDS; ++k) {
        const bool has = app_engine_has(a, k) != 0;
        ImGui::PushID(k);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(ROWS[k].label);
        ImGui::SameLine(ImGui::CalcTextSize("Off the throttle   ").x + ImGui::GetStyle().WindowPadding.x);
        ImGui::TextDisabled("%s", has ? ROWS[k].file : ROWS[k].without);
        ImGui::SameLine();
        ImGui::BeginDisabled(k == APP_SOUND_ENGINE_OFF && !app_engine_has(a, APP_SOUND_ENGINE));
        if (ImGui::SmallButton("Choose...")) a->engine_dialog = k + 1;
        ui_probe(ROWS[k].choose);
        ImGui::EndDisabled();
        if (has) {
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove")) app_engine_remove(a, k);
            ui_probe(ROWS[k].remove);
        }
        ImGui::PopID();
    }
    ImGui::PopID();
}

void colors_section(App *a, const CarEditProblem *problems, int count)
{
    CarEditState &s = a->edit.now;
    ImGui::PushID("colors");
    ImGui::SeparatorText("Colors");
    if (s.paint_count == 0) {
        muted_wrapped("No colors of its own");
        ImGui::SameLine();
        help_marker("A car with no colors of its own is offered the game's standard ones.");
    }
    for (int i = 0; i < s.paint_count; ++i) {
        ModPaint &p = s.paints[i];
        const CarEditProblem *bad = problem_for(problems, count, CE_PAINTS, i);
        ImGui::PushID(ui_probe_row_id(1, i));
        float rgb[3] = { p.rgb[0] / 255.0f, p.rgb[1] / 255.0f, p.rgb[2] / 255.0f };
        if (ImGui::ColorEdit3("##rgb", rgb, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {
            const uint8_t next[3] = { (uint8_t)(rgb[0] * 255.0f + 0.5f), (uint8_t)(rgb[1] * 255.0f + 0.5f), (uint8_t)(rgb[2] * 255.0f + 0.5f) };
            car_edit_paint_rgb(&a->edit, i, next);
        }
        ImGui::SameLine();
        char name[sizeof p.name];
        snprintf(name, sizeof name, "%s", p.name);
        ImGui::SetNextItemWidth(150);
        if (bad != nullptr) ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.45f, 0.10f, 0.10f, 1.0f));
        if (ImGui::InputText("##name", name, sizeof name)) car_edit_paint_name(&a->edit, i, name);
        { char scope[16]; snprintf(scope, sizeof scope, "colour%d", i); ui_probe_scope(scope); ui_probe("name"); }
        if (bad != nullptr) ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::TextDisabled("#%02x%02x%02x", p.rgb[0], p.rgb[1], p.rgb[2]);
        ImGui::SameLine();
        ImGui::BeginDisabled(i == 0);
        if (ImGui::SmallButton("Up")) car_edit_paint_move(&a->edit, i, -1);
        ui_probe("up");
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(i == s.paint_count - 1);
        if (ImGui::SmallButton("Down")) car_edit_paint_move(&a->edit, i, 1);
        ui_probe("down");
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::SmallButton("Remove")) car_edit_paint_remove(&a->edit, i);
        ui_probe("remove");
        ui_probe_scope("");
        ImGui::PopID();
        if (bad != nullptr) problem_text(bad->text);
        if (i >= s.paint_count) break;   // the one just removed
    }
    const int most = app_car_is_original(a) ? CAR_PAINT_MAX : MOD_INI_PAINTS_MAX;   // the game offers up to 8 colors for one of its own cars
    const bool full = s.paint_count >= most;
    ImGui::BeginDisabled(full);
    const bool add_colour = ImGui::Button("Add color");
    ui_probe("add_color");
    if (add_colour) {
        char name[sizeof s.paints[0].name];
        snprintf(name, sizeof name, "Color %d", s.paint_count + 1);
        const uint8_t grey[3] = { 128, 128, 128 };
        car_edit_paint_add(&a->edit, name, grey);
    }
    ImGui::EndDisabled();
    if (full && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip(most < MOD_INI_PAINTS_MAX ? "The game offers up to %d colors for one of its own cars" : "A card keeps up to %d colors", most);
    ImGui::PopID();
}

}   // namespace

void car_shortcuts(App *a)
{
    const CommandKey key = command_key(ImGui::GetIO().WantTextInput);   // a text box has its own Cmd+Z while it has the keyboard
    if (key == COMMAND_SAVE) app_save(a);
    else if (key == COMMAND_UNDO) app_undo(a);   // the car's one history: the newest change, the card's or the mask's
    else if (key == COMMAND_REDO) app_redo(a);
}

// the facts of a masks project, read only: there is no card to edit
static void masks_project_facts(const App *a)
{
    const CarProject &c = a->car;
    ImGui::SetWindowFontScale(1.25f);
    ImGui::TextUnformatted(c.info.name);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::Text("project %s   masks car_masks/%s", c.kit, c.folder);
    ImGui::SameLine();
    help_marker("There is no card to edit and nothing to Save here: the masks are the PNG files in car_masks/.\n"
                "Adjust them in your picture editor; Show PSD folder (in Masks) finds them.");
    muted_wrapped("%s", c.root);
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.78f, 0.35f, 1.0f));
    ImGui::TextWrapped("Made from the game's files: for your own use, do not share.");
    ImGui::PopStyleColor();
    ImGui::Spacing();
    if (ImGui::BeginTable("facts", 2, ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("key", ImGuiTableColumnFlags_WidthFixed, 120);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
        const char *rows[][2] = { { "kind", "masks (a traffic or police car: it has no specs of its own, so it cannot be driven)" },
                                  { "car file", leaf(c.cfm) },
                                  { "masks", c.has_masks_dir ? "" : "none" } };
        for (const auto &row : rows) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(row[0]);
            ImGui::TableSetColumnIndex(1);
            if (strcmp(row[0], "masks") == 0 && c.has_masks_dir) {
                char rel[128];
                car_project_masks_rel(&c, rel, sizeof rel);
                ImGui::Text("%d in %s", c.mask_count, rel);
            }
            else ImGui::TextWrapped("%s", row[1]);
        }
        ImGui::EndTable();
    }
}

// the Card, Handling and Sound steps each show their own rows; with no step chosen (or another one, from the Window menu) the panel shows them all
enum CarView { VIEW_ALL, VIEW_CARD, VIEW_HANDLING, VIEW_SOUND };

static CarView car_view(const App *a)
{
    const char *step = step_nav_active(a);
    return strcmp(step, "Card") == 0 ? VIEW_CARD : strcmp(step, "Handling") == 0 ? VIEW_HANDLING : strcmp(step, "Sound") == 0 ? VIEW_SOUND : VIEW_ALL;
}

static CarView field_view(int field)
{
    return field == CE_ABS || field == CE_TRACTION ? VIEW_HANDLING : field == CE_SOUND_FROM ? VIEW_SOUND : VIEW_CARD;
}

void car_panel(App *a)
{
    if (ImGui::Begin(PANEL_CAR)) {
        if (a->car.masks_only) {
            masks_project_facts(a);
            ImGui::End();
            return;
        }
        const CarProject &c = a->car;
        const ModInfo &m = c.info;
        const ExportCar *own_car = app_car_is_original(a) ? car_race_original_of(&c) : nullptr;
        const bool traffic = own_car != nullptr && own_car->kind != EXPORT_DRIVABLE;   // a traffic or police car: the game uses only its masks
        CarEditProblem problems[CE_PROBLEMS_MAX];
        const int count = car_edit_problems(&a->edit, problems, CE_PROBLEMS_MAX);
        const bool modified = car_edit_modified(&a->edit);
        ImGui::SetWindowFontScale(1.25f);
        ImGui::Text("%s%s", m.name, modified ? " *" : "");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::Text("project %s   internal name %s   id %s", c.kit, m.stem, m.id);
        muted_wrapped("%s", c.root);
        ImGui::Spacing();
        if (traffic) help_marker("A traffic or police car has no card, specs, colors or showcase photos in the game: it only wears its masks. Retouch them in Masks (Update masks from PSD) and apply them to the game repo from the Tweak panel; "
                                 "there is nothing to Save here. Drive and In-game photo (Drive) run it as traffic in the City, Coastal or Alpine stages only.");
        else help_marker("File > Save (Cmd+S) writes only mod.ini, and only the lines you changed.\nEvery other line and every other file stays as it is; the showcase photos you add are copied into the folder, and Save removes the copies you took off the list.");
        if (a->cdisk.card_changed) {   // another program wrote mod.ini while the card has unsaved changes here
            ImGui::TextColored(ImVec4(0.95f, 0.78f, 0.35f, 1.0f), "Changed on disk");
            ImGui::SameLine();
            if (ImGui::Button("Reload")) app_card_reload(a);
            ImGui::SameLine();
            if (ImGui::Button("Keep mine")) app_card_keep_mine(a);
            ImGui::SameLine();
            help_marker("Another program wrote mod.ini while the card has unsaved changes here. Reload takes the file's card and drops the changes; "
                        "Keep mine keeps them, and Save writes them over the file.");
        }
        if (count > 0) {
            ImGui::PushStyleColor(ImGuiCol_Text, BAD_TEXT);
            ImGui::Text("%d problem%s: Save is blocked", count, count == 1 ? "" : "s");
            ImGui::PopStyleColor();
        } else if (a->status[0] != '\0') {
            muted_wrapped("%s", a->status);
        }
        ImGui::Separator();
        if (traffic) {   // nothing of the card, the physics, the colors or the photos applies: only the masks
            ImGui::TextDisabled("Masks only: this %s car has no card, colors or photos in the game", own_car->kind == EXPORT_POLICE ? "police" : "traffic");
            ImGui::End();
            return;
        }
        const CarEditProblem *card = problem_for(problems, count, CE_CARD);
        if (card != nullptr) problem_text(card->text);
        const CarView view = car_view(a);
        const bool card_rows = view == VIEW_ALL || view == VIEW_CARD, handling_rows = view == VIEW_ALL || view == VIEW_HANDLING, sound_rows = view == VIEW_ALL || view == VIEW_SOUND;
        for (int i = 0; view != VIEW_ALL && i < count; ++i) {   // a problem in a row of another step still blocks Save: it is told here
            if (problems[i].field == CE_CARD || field_view(problems[i].field) == view) continue;
            problem_text(problems[i].text);   // the text starts with its row's name
            ui_probe("hidden_problem");
        }
        const bool own_card = app_car_is_original(a);   // the game's own car: its card is the game's, only the Colors go to the game repo
        if (own_card) {
            ImGui::TextUnformatted("Card: the game's own");
            ImGui::SameLine();
            help_marker("An original car's card is the game's own: it is shown, not edited (the lines it does not have are not shown), and it is not installed. Only its Colors travel: Deliver > Game repo (Tweak panel) writes them into this car's row of the colors table "
                        "(core/formats/car_paint.c) of the game repo; the game then offers them in its Color box.");
        }
        ImGui::BeginDisabled(own_card);
        if (ImGui::BeginTable("mod.ini", 2, ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("key", ImGuiTableColumnFlags_WidthFixed, 120);
            ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
            static const char *const YES_NO[] = { "yes", "no" };
            const int fields[] = { CE_VERSION, CE_YEAR, CE_POWER, CE_WEIGHT, CE_MAKE, CE_MODEL, CE_COUNTRY, CE_CATEGORY, CE_AUTHOR, CE_DESCRIPTION };
            for (int f : fields)
                if (card_rows && (!own_card || a->edit.now.value[f][0] != '\0')) text_row(a, f, problems, count);   // the game's own card shows the lines it has: an empty box would look unfinished
            const char *licences[8];
            int licence_count = 0;
            while (licence_count < 8 && mod_ini_licence(licence_count) != nullptr) licences[licence_count] = mod_ini_licence(licence_count), ++licence_count;
            if (card_rows && (!own_card || a->edit.now.value[CE_LICENCE][0] != '\0')) word_row(a, CE_LICENCE, "Not given", licences, licence_count, problems, count);
            if (handling_rows) {
                word_row(a, CE_ABS, "Default (the car's own file)", YES_NO, 2, problems, count);
                word_row(a, CE_TRACTION, "Default (the car's own file)", YES_NO, 2, problems, count);
            }
            if (sound_rows) {
                const char *words[16];
                const int word_count = car_edit_sound_words(words, 16);
                word_row(a, CE_SOUND_FROM, nullptr, words, word_count, problems, count);
            }
            if (handling_rows) physics_row(a);
            ImGui::EndTable();
        }
        ImGui::EndDisabled();
        if (sound_rows && !own_card) engine_section(a);
        if (card_rows) {
            colors_section(a, problems, count);
            ImGui::BeginDisabled(own_card);
            photos_section(a, problems, count);
            ImGui::EndDisabled();
        }
        if (handling_rows && !own_card && app_car_is_kit(a)) handling_section(a);
    }
    ImGui::End();
}

void masks_panel(App *a, ImTextureID tex)
{
    static char shown[APP_PATH] = "";   // the project whose Masks tab was brought forward: a masks project just opened shows its masks
    static int wait = 0;                // frames to let the dock layout settle first: a focus given in the frame that builds it is lost
    if (strcmp(shown, a->dir) != 0) {
        snprintf(shown, sizeof shown, "%s", a->dir);
        wait = 3;
    }
    if (wait > 0 && --wait == 0 && a->car.masks_only) ImGui::SetNextWindowFocus();   // (a car's own front tab is Preview)
    const bool open = ImGui::Begin(PANEL_MASKS);
    a->mask.focus = open && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);   // the keyboard's + - 0 zoom the view
    if (open) {
        const CarProject &c = a->car;
        const bool original = car_race_original_of(&c) != nullptr;   // an exported original car (or its masks): one of the game's own
        if (c.built || c.masks_only) ImGui::Text("Car file: %s", leaf(c.cfm));
        else ImGui::Text("Car file: %s (not built yet)", leaf(c.cfm));
        char rel[CAR_PROJECT_NAME + 16];   // art-generated/car_masks for a kit, car_masks/<folder> for the other shapes
        car_project_masks_rel(&c, rel, sizeof rel);
        ImGui::Spacing();
        {   // our PSDs of this car, turned into the masks above (the C reader, and the dash's when the folder has a dash.psd)
            char psd[APP_PATH];
            const bool found = app_psd_psd_dir(a, psd, sizeof psd);
            const bool busy = app_psd_busy(a);
            char edited[200];
            const int n_edited = app_psd_edited(a, edited, sizeof edited);   // PNGs Studio keeps (edited by hand, or not made by it and older than their PSD)
            ImGui::BeginDisabled(!found || busy);
            if (ImGui::Button("Update masks from PSD")) {
                if (n_edited > 0) ImGui::OpenPopup("Replace edited masks?");   // asks before replacing what was edited by hand
                else app_psd_start(a);
            }
            ui_probe("psd_convert");
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                if (busy) ImGui::SetTooltip("Converting: the masks are replaced when every PSD has been read");
                else if (!found) ImGui::SetTooltip("No folder named %s in %s", c.folder, a->psd_root[0] != '\0' ? a->psd_root : "the PSD folder (--psd-root)");
                else {   // wrapped: the PSD folder's path is long
                    ImGui::BeginTooltip();
                    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36.0f);
                    ImGui::Text("Reads the PSDs in %s (the car's art-source/masks) and writes the mask PNGs of this car (art-generated/car_masks, and the dash's).\n"
                                "Only the PSDs newer than their PNG are converted. The PSDs are never written.\n"
                                "A PNG edited by hand is not replaced without asking first.", psd);
                    ImGui::PopTextWrapPos();
                    ImGui::EndTooltip();
                }
            }
            if (ImGui::BeginPopupModal("Replace edited masks?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
                if (n_edited == 0 || busy) ImGui::CloseCurrentPopup();   // nothing left to ask about (a conversion ran meanwhile)
                ImGui::TextWrapped("%s edited by hand (or not made by Studio from the PSD): %s.", n_edited == 1 ? "This mask is" : "These masks are", edited);
                ImGui::TextWrapped("Replace %s with what the PSD makes (the changes made by hand are lost), or keep %s as %s.", n_edited == 1 ? "it" : "them", n_edited == 1 ? "it" : "them", n_edited == 1 ? "it is" : "they are");
                if (ImGui::Button("Replace")) app_psd_regenerate(a), ImGui::CloseCurrentPopup();
                ui_probe("psd_replace");
                ImGui::SameLine();
                if (ImGui::Button("Keep")) app_psd_start(a), ImGui::CloseCurrentPopup();   // the other PSDs are converted, the edited PNGs stay
                ui_probe("psd_keep");
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();   // nothing is converted
                ui_probe("psd_cancel");
                ImGui::EndPopup();
            }
            if (n_edited > 0) {
                ImGui::SameLine();
                char kept[300];
                snprintf(kept, sizeof kept, "Kept as they are (edited by hand, or not made by Studio from the PSD): %s.\nUpdate masks from PSD asks before replacing them.", edited);
                help_marker(kept);
            }
            if (a->dash_stale[0] != '\0') {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.69f, 0.13f, 1.0f));
                ImGui::TextWrapped("%s", a->dash_stale);
                ImGui::PopStyleColor();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("The PSD was painted after the mask the game uses was made: Update masks from PSD makes the masks again.");
            }
            if (busy) {
                ImGui::SameLine();
                ImGui::TextUnformatted("Converting...");
                ImGui::SameLine();
                if (ImGui::Button("Stop")) app_psd_stop(a);
            }
            ImGui::Spacing();
        }
        const bool kit = app_car_is_kit(a);   // a kit's masks are made from its PSDs: art-source/masks is edited, art-generated/car_masks is Studio's
        if (!c.has_masks_dir) ImGui::Text("Masks of the car (%s): none yet", rel);
        else ImGui::Text("Masks of the car (%s): %d", rel, c.mask_count);
        if (kit) {
            ImGui::SameLine();
            help_marker("These PNGs are made from the PSDs: do not edit them, a conversion replaces them.\n"
                        "The PSDs are what you edit; Show PSD folder shows them (art-source/masks).");
        }
        if (c.has_masks_dir || kit) {
            ImGui::SameLine();
            if (ImGui::Button("Show PSD folder")) app_reveal_masks(a);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", kit ? "Show art-source/masks in the Finder: the PSDs you edit.\nart-generated/car_masks is made from them and is not edited."
                                            : "Show the folder in the Finder");
        }
        if (c.has_masks_dir && original) {   // only one of the game's own cars has its masks in the game's source tree; a mod car's stay in its mod
            char repo[256];
            car_export_repo_path(c.folder, repo, sizeof repo);
            ImGui::SameLine();
            char help[320];
            snprintf(help, sizeof help, "In the game's source tree these files are %s:\ncopy them there to change the game's masks.", repo);
            help_marker(help);
        }
        ImGui::Spacing();
        mask_view_section(a, tex);
    }
    ImGui::End();
}

// Test in race and Race photo of an original car's project: the preset, the track, the buttons, the look and the picture (the game's log is in Log)
void race_panel(App *a, ImTextureID photo, ImTextureID sheet)
{
    static int seen = 0, wait = 0;   // a new photo brings the tab forward (after the dock layout has settled: a focus given in the frame that builds it is lost)
    if (a->race.photo_serial != seen) {
        seen = a->race.photo_serial;
        if (!a->dash.active) wait = 3;   // the Preview's dash photos are looked at there
    }
    if (wait > 0 && --wait == 0) ImGui::SetNextWindowFocus();
    if (ImGui::Begin(PANEL_RACE)) {
        const ExportCar *car = car_race_original_of(&a->car);
        const bool busy = app_race_busy(a) || app_sheet_busy(a);
        const bool traffic = car != nullptr && car->kind != EXPORT_DRIVABLE;
        if (car == nullptr && app_car_is_kit(a)) {   // a kit car drives from the Drive window, with a track picked
            if (ImGui::Button("Drive...")) app_drive_open(a);
            ui_probe("race_drive_kit");
        } else if (car == nullptr) {
            ImGui::TextDisabled("Drive: the game's own cars only");
            ImGui::SameLine();
            help_marker("Drive runs the game with this project's masks in front of its own, so it needs a project of one of the game's cars. "
                        "Open one from Edit tweak.");
        } else {
            ImGui::BeginDisabled(busy);
            ImGui::TextUnformatted("Time");
            ImGui::SameLine();
            if (ImGui::RadioButton("Day", a->race_night == 0)) a->race_night = 0;
            ImGui::SameLine();
            if (ImGui::RadioButton("Night", a->race_night == 1)) a->race_night = 1;
            ImGui::SameLine();
            ImGui::TextUnformatted("  Track");
            ImGui::SameLine();
            const RaceTrack *now = car_race_track(a->race_track);
            RaceModTrack mods[RACE_MOD_TRACKS];   // the tracks installed in the player's folder, listed after the game's own
            const int mod_count = race_mods_scan(a->user, mods, RACE_MOD_TRACKS);
            const char *shown = now != nullptr ? now->label : "";
            for (int i = 0; a->race_mod[0] != '\0' && i < mod_count; ++i)
                if (strcmp(mods[i].id, a->race_mod) == 0) shown = mods[i].label;
            ImGui::SetNextItemWidth(190);
            if (ImGui::BeginCombo("##track", shown)) {
                for (int i = 0; i < car_race_track_count(); ++i) {
                    const RaceTrack *tr = car_race_track(i);
                    const bool off = traffic && !tr->stage;   // the circuits have no traffic
                    ImGui::BeginDisabled(off);
                    if (ImGui::Selectable(tr->label, a->race_mod[0] == '\0' && a->race_track == i)) a->race_track = i, a->race_mod[0] = '\0';
                    ImGui::EndDisabled();
                    if (off && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("A circuit has no traffic");
                }
                if (mod_count > 0) ImGui::SeparatorText("Installed tracks");
                for (int i = 0; i < mod_count; ++i) {
                    ImGui::PushID(mods[i].id);
                    ImGui::BeginDisabled(traffic);
                    if (ImGui::Selectable(mods[i].label, strcmp(a->race_mod, mods[i].id) == 0)) snprintf(a->race_mod, sizeof a->race_mod, "%s", mods[i].id);
                    ImGui::EndDisabled();
                    if (traffic && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("An installed track has no traffic here");
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The night is each track's own; Rusty Springs is the reference");
            if (a->race_night && a->race_mod[0] == '\0' && now != nullptr && strcmp(now->stem, "TR4") == 0) ImGui::TextDisabled("Lost Vegas has no time of day: it stays as it is");
            ImGui::EndDisabled();
            char note[500];   // Test in race: who drives what, and where a traffic car is
            car_race_note(car, now != nullptr && a->race_mod[0] == '\0' ? now->stem : "", note, sizeof note);
            char help[800];   // the detail, behind the (?) beside the buttons: no loose explanation in the panel
            const int n = snprintf(help, sizeof help, "The game runs on a scratch player folder, with this project's masks. The car wears the colour chosen in Preview when the game's catalogue has it; then, in a drive, the rivals wear the game's own liveries too (the photo has no rivals).%s%s%s",
                                   traffic ? " A traffic or police car: City, Coastal or Alpine stages only." : "", note[0] != '\0' ? "\n\nDrive: " : "", note);
            if (n < 0 || static_cast<size_t>(n) >= sizeof help) snprintf(help + sizeof help - 4, 4, "...");
            const bool wrong_track = traffic && (a->race_mod[0] != '\0' || (now != nullptr && !now->stage));   // a traffic car runs only in the City, Coastal and Alpine stages
            if (wrong_track) ImGui::TextColored(ImVec4(0.95f, 0.78f, 0.35f, 1.0f), "A traffic or police car runs only in City, Coastal or Alpine: choose one of those tracks");
            ImGui::BeginDisabled(busy || wrong_track);
            const bool drive_now = ImGui::Button("Drive");
            ui_probe("test_drive");
            if (drive_now) app_race_drive(a);
            ImGui::SameLine();
            ImGui::BeginDisabled(a->race_mod[0] != '\0');
            const bool photo_now = ImGui::Button("In-game photo");
            ui_probe("in_game_photo");
            if (photo_now) app_race(a, 1);
            ImGui::SameLine();
            const bool ab_now = ImGui::Button("A/B with the original");
            ui_probe("ab_original");
            if (ab_now) app_ab_start(a);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Your car's photo, then the same photo of the game's own car: flip between them with Space");
            ImGui::EndDisabled();
            if (a->race_mod[0] != '\0' && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("The photo is of the game's own tracks");
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!busy);
            if (ImGui::Button("Stop")) app_sheet_busy(a) ? app_sheet_stop(a) : app_race_stop(a);
            ImGui::EndDisabled();
            ImGui::SameLine();
            help_marker(help);
            if (!traffic) {   // a car you drive has a cockpit: the photo may be taken from the driver's seat, the dash lit by its gauge light (dep98)
                static const char *const VIEWS[] = { "Follow the car", "Cockpit" };
                static const char *const GAUGES[] = { "Default (from the car)", "0  white (the exe's)", "1  green", "2  red", "3  orange", "4  blue", "5  from the car's dash colours" };
                RaceLook &look = a->race_look;
                ImGui::BeginDisabled(busy);
                int view = look.cockpit ? 1 : 0;
                ImGui::SetNextItemWidth(170.0f);
                if (ImGui::Combo("View##racephoto", &view, VIEWS, 2)) look.cockpit = view;
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Race photo from behind the car, or from the driver's seat (the dash, with this project's dash_masks)");
                if (look.cockpit) {
                    int gauge = look.gauge_set ? look.gauge_light + 1 : 0;
                    ImGui::SetNextItemWidth(220.0f);
                    if (ImGui::Combo("Gauge light##racephoto", &gauge, GAUGES, 7)) look.gauge_set = gauge > 0, look.gauge_light = gauge > 0 ? gauge - 1 : 0;
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                        ImGui::SetTooltip("The colour the lit gauges take at night. 5 takes it from the project's dash_masks/dash_color.png; Default is the game's own setting (Restomod: 5). Use Night to see it");
                }
                ImGui::EndDisabled();
            }
            sheet_row(a, busy);
            ImGui::BeginDisabled(busy);
            race_look_controls(&a->race_look);
            ImGui::EndDisabled();
        }
        if (busy) ImGui::TextUnformatted("Running...");
        else if (a->race.summary[0] != '\0') {
            if (a->race.ok) muted_wrapped("%s", a->race.summary);
            else problem_text(a->race.summary);
        }
        if (a->sheet.count > 0 && sheet != 0) {   // a sheet takes the place of the single photo
            const ImVec2 room = ImGui::GetContentRegionAvail();
            const ImVec2 size = sheet_size(a);
            const float sw = size.x, sh = size.y;
            const float w = room.x < sw ? room.x : sw;   // the pane's width, however low it is: a sheet is wide, the pane scrolls
            ImGui::Image(sheet, ImVec2(w, w * sh / sw));
        } else if (a->race.photo != nullptr && photo != 0) {   // the picture, as big as the window leaves room for beside the log's few lines
            const ImVec2 room = ImGui::GetContentRegionAvail();
            const float pw = static_cast<float>(a->race.photo_w), ph = static_cast<float>(a->race.photo_h);   // 640 x 480, or 1280 x 960
            float w = room.x < pw ? room.x : pw;
            const float high = room.y - 90.0f > 120.0f ? room.y - 90.0f : 120.0f;
            if (w * ph / pw > high) w = high * pw / ph;
            ImGui::Image(photo, ImVec2(w, w * ph / pw));
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Click for a large view");
            if (ImGui::IsItemClicked()) a->photo_view_open = 1;
        }
        const RaceJob &j = a->race;
        const int notes = (j.log != nullptr ? car_race_count_notes(j.log, j.log_len) : 0) + (j.run.log != nullptr ? car_race_count_notes(j.run.log, j.run.log_len) : 0);
        if (notes > 0) ImGui::TextDisabled("%d mask%s not in this project: the game uses its own (the game's log is in Log)", notes, notes == 1 ? "" : "s");
    }
    ImGui::End();
}

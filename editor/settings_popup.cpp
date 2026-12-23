// Where Studio is told about the player's files. The first start asks only for the TNFS CD's folder, and only when none was found (first_run_row, put aside with Not now, remembered); the game is asked
// at the first Drive. File > Settings holds the places afterwards: the game, the workspace, the sources (the CD and the other games') and, in developer mode, the game repo's data/.
#include "panels.h"

#include "help_marker.h"
#include "path_elide.h"
#include "ui_probe.h"

#include "app_drive_settings.h"

extern "C" {
#include "car_race.h"
#include "sources.h"
}

#include <stdio.h>
#include <string.h>

namespace {

const float VALUE_ROOM = 300.0f;   // the pixels a value (a path) has in Settings, then its buttons

// the Locate dialog's answer: the app (or program) the user picked, none when it was cancelled
void game_located(void *userdata, const char *const *list, int)
{
    if (list != NULL && list[0] != NULL) app_set_game(static_cast<App *>(userdata), list[0]);
}

void locate_game(App *a)
{
    const char *driver = SDL_GetCurrentVideoDriver();
    if (driver != NULL && strcmp(driver, "dummy") == 0) return;   // a headless run has no one to answer the system's dialog: it would wait for ever
#if defined(__APPLE__)
    const char *from = "/Applications";
#else
    const char *from = NULL;   // where the system's dialog starts
#endif
    SDL_ShowOpenFileDialog(game_located, a, NULL, NULL, 0, from, false);   // its .app, or its program
}

// one row: the label, the value (cut in the middle when it does not fit, the tooltip has it whole) and its buttons are the caller's
void value_line(const char *label, const char *value, const char *none)
{
    ImGui::TextDisabled("%s", label);
    ImGui::SameLine(150.0f);
    const char *shown = value[0] != '\0' ? value : none;
    char cut[APP_PATH];
    const float glyph = ImGui::CalcTextSize("M").x;
    path_elide(shown, glyph > 0 ? (int)(VALUE_ROOM / glyph) : 40, cut, sizeof cut);   // a fixed room: the window sizes itself to its content, so the room left is the content's own
    ImGui::TextUnformatted(cut);
    if (ImGui::IsItemHovered() && value[0] != '\0') ImGui::SetTooltip("%s", value);
}

// the folder dialog for a source: its answer may come on another thread, so it is left here and taken by the next frame
struct Picked {
    SDL_AtomicInt ready;
    int which;
    char dir[APP_PATH];
} g_picked;

void source_picked(void *userdata, const char *const *list, int)
{
    if (list == NULL || list[0] == NULL || SDL_GetAtomicInt(&g_picked.ready)) return;
    g_picked.which = (int)(intptr_t)userdata;
    snprintf(g_picked.dir, sizeof g_picked.dir, "%s", list[0]);
    SDL_SetAtomicInt(&g_picked.ready, 1);
}

void choose_source(int which)
{
    const char *driver = SDL_GetCurrentVideoDriver();
    if (driver != NULL && strcmp(driver, "dummy") == 0) return;   // a headless run has no one to answer
    SDL_ShowOpenFolderDialog(source_picked, (void *)(intptr_t)which, NULL, NULL, false);
}

void take_picked(App *a)
{
    if (!SDL_GetAtomicInt(&g_picked.ready)) return;
    SourceCheck c;
    source_check(g_picked.which, g_picked.dir, &c);
    app_source_set(a, g_picked.which, c.root[0] != '\0' ? c.root : g_picked.dir);
    SDL_SetAtomicInt(&g_picked.ready, 0);
}

// under a source's folder: the verdict, and what Studio does with the folder when the verdict does not say it
void verdict_lines(const App *a, int which, const char *dir, const SourceCheck &c)
{
    ImGui::TextDisabled("%s", c.text);
    ui_probe("source_why");
    if (which != SOURCE_TNFS) return;
    if (a->cd_found && strcmp(a->export_src.cd, dir) == 0) {
        if (c.state == SOURCE_WRONG) ImGui::TextDisabled("Studio reads its files anyway.");
        return;
    }
    if (c.state == SOURCE_OK || c.state == SOURCE_USABLE) ImGui::TextDisabled("Studio does not use it: %s.", a->cd_given ? "it was started with --cd" : "it has no SIMDATA/CARFAMS folder");
    if (a->cd_found) {
        ImGui::TextDisabled("Studio is using %s", a->export_src.cd);
        ui_probe("source_instead");
    }
}

// Settings > Sources: a row each, with the verdict under it. The check hashes files: made when the window opens and when a path changes, never per frame
void sources_rows(App *a, bool opened)
{
    static SourceCheck check[SOURCE_COUNT];
    static char checked[SOURCE_COUNT][APP_PATH];
    static const char *const HELP[SOURCE_COUNT] = {
        "The folder with the files of your Need for Speed SE (PC) CD. Studio reads the original cars and tracks from it. Required to retouch or copy them.",
        "Your copy of Action Ware 6 (1996): the folder with tracks1 and tracks2. Optional: Import... in My projects makes projects from its tracks.",
        "Your copy of Need for Speed III. Optional: Import... in My projects makes projects from its cars.",
        "Your copy of Over Drivin' Skyline Memorial (PlayStation): the folder with its image (.bin or .iso) or its files. Optional: Import... makes projects from its cars.",
        "Your copy of Need for Speed II SE. Optional: Import... in My projects makes projects from its cars and tracks.",
        "Your copy of Gran Turismo 2 (PlayStation): the folder with GT2.VOL, or the disc's image (.iso or .bin). Optional: Import... makes projects from its cars." };
    take_picked(a);
    ImGui::SeparatorText("Sources");
    for (int i = 0; i < SOURCE_COUNT; ++i) {
        const char *path = a->source[i];
        if (i == SOURCE_TNFS && path[0] == '\0' && a->cd_found) path = a->export_src.cd;   // none chosen: the one in use, found by itself or --cd
        value_line(source_title(i), path, i == SOURCE_TNFS ? "not set (required)" : "not set (optional)");
        ImGui::PushID(i);
        ImGui::SameLine();
        if (ImGui::SmallButton("Choose...")) choose_source(i);
        ui_probe(i == SOURCE_TNFS ? "source_tnfs" : i == SOURCE_AW6 ? "source_aw6" : i == SOURCE_NFS3 ? "source_nfs3" : i == SOURCE_NFS2 ? "source_nfs2" : i == SOURCE_GT2 ? "source_gt2" : "source_od1");
        ImGui::SameLine();
        ImGui::BeginDisabled(a->source[i][0] == '\0');
        if (ImGui::SmallButton("Clear")) app_source_set(a, i, "");
        ImGui::EndDisabled();
        ImGui::SameLine();
        help_marker(HELP[i]);
        ImGui::PopID();
        if (opened || strcmp(checked[i], path) != 0) {
            snprintf(checked[i], sizeof checked[i], "%s", path);
            source_check(i, path, &check[i]);
        }
        if (path[0] == '\0') continue;
        ImGui::Indent(150.0f);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + VALUE_ROOM + 100.0f);
        verdict_lines(a, i, path, check[i]);
        ImGui::PopTextWrapPos();
        ImGui::Unindent(150.0f);
    }
}

}   // namespace

// the first start's question, above the doors: where the CD's files are (only while none are found; Not now puts it aside for good)
void first_run_row(App *a)
{
    take_picked(a);
    if (a->cd_found || a->cd_put_aside) return;
    ImGui::Dummy(ImVec2(0, 8));
    ImGui::TextWrapped("Where are the files of your Need for Speed SE CD? Studio reads the original cars and tracks from them.");
    if (ImGui::Button("Choose the CD folder...")) choose_source(SOURCE_TNFS);
    ui_probe("cd_choose");
    ImGui::SameLine();
    help_marker("The folder with the CD's files (NFS_WIN.EXE, SIMDATA, FRONTEND). You can change it later in File > Settings.");
    ImGui::SameLine();
    if (ImGui::SmallButton("Not now")) app_cd_put_aside(a);
    ui_probe("cd_not_now");
    const char *picked = a->source[SOURCE_TNFS];   // a folder chosen and still no CD: say why
    if (picked[0] == '\0') return;
    static SourceCheck why;
    static char checked[APP_PATH];
    if (strcmp(checked, picked) != 0) {
        snprintf(checked, sizeof checked, "%s", picked);
        source_check(SOURCE_TNFS, picked, &why);
    }
    ImGui::TextWrapped("%s: %s", picked, why.text);
    ui_probe("cd_why");
    if (why.state != SOURCE_WRONG) ImGui::TextWrapped("It has no SIMDATA/CARFAMS folder, so Studio cannot read it.");
}

// Settings > Drive settings. Whether Studio has settings of its own is looked at when the window opens, after a button and when the game it opened closes, never per frame
static void drive_settings_rows(App *a, bool appearing)
{
    static bool own = false;
    static int was_open = 0;
    const int open = app_drive_settings_poll();
    if (appearing || (was_open && !open)) own = car_race_studio_own() != 0;
    was_open = open;
    ImGui::Separator();
    ImGui::TextUnformatted("Drive settings");
    ImGui::SameLine();
    help_marker("The game settings the test drives and the Live view use: graphics, the options, controls and sound. They are Studio's: the installed game is only read.\n"
                "Until you change something, here or in a drive, they are the installed game's.");
    ImGui::Text("The drives use %s.", own ? "Studio's own settings" : "the installed game's settings");
    ImGui::BeginDisabled(open != 0);
    if (ImGui::SmallButton(open ? "The game is open##drive" : "Change in the game...##drive") && app_drive_settings_open(a)) own = true, was_open = 1;
    ui_probe("settings_drive_change");
    ImGui::SameLine();
    ImGui::BeginDisabled(!own);
    if (ImGui::SmallButton("Use the installed game's##drive")) app_drive_settings_installed(a), own = car_race_studio_own() != 0;
    ui_probe("settings_drive_installed");
    ImGui::EndDisabled();
    ImGui::TextUnformatted("Copy from the installed game's");
    static const char *const MODES[] = { "Stock##drive", "Restored##drive", "Restomod##drive" }, *const PROBES[] = { "settings_drive_stock", "settings_drive_restored", "settings_drive_restomod" };
    for (int i = CAR_RACE_MODE_STOCK; i <= CAR_RACE_MODE_RESTOMOD; ++i) {
        ImGui::SameLine();
        if (ImGui::SmallButton(MODES[i])) app_drive_settings_copy(a, i), own = car_race_studio_own() != 0;
        ui_probe(PROBES[i]);
    }
    ImGui::EndDisabled();
}

void settings_popup(App *a)
{
    static const char *const NAME = "Settings";
    if (a->settings_dialog && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    ImGui::SetNextWindowSize(ImVec2(620, 0), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (!a->settings_dialog) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    value_line("Game", app_game_found(a) ? a->game : "", "not found");
    ImGui::SameLine();
    if (ImGui::SmallButton("Locate...##game")) locate_game(a);
    ui_probe("settings_game");
    ImGui::SameLine();
    help_marker("Spirited Drive's app: Studio runs it for the drives, the photos and Install.");
    value_line("Workspace", a->workspace, "none");
    ImGui::SameLine();
    if (ImGui::SmallButton("Choose...##workspace")) app_workspace_pick(a);
    ui_probe("settings_workspace");
    ImGui::SameLine();
    help_marker("One folder with your cars/, tracks/ and tweaks/ in it.\nUntil you choose one it is Spirited Drive Studio in your Documents, made with your first project.");
    sources_rows(a, ImGui::IsWindowAppearing());
    drive_settings_rows(a, ImGui::IsWindowAppearing());
    ImGui::Separator();
    bool developer = app_developer(a) != 0;
    ImGui::BeginDisabled(a->repo_arg[0] != '\0');   // a --port-data on the command line holds it on for the run
    if (ImGui::Checkbox("Developer mode", &developer)) app_developer_set(a, developer);
    ImGui::EndDisabled();
    ui_probe("settings_developer");
    ImGui::SameLine();
    help_marker("For people who work on the game itself: shows the game repo's row here and Deliver > Game repo, which writes a tweak into the repo's data/. Off, Studio shows only what making a mod needs.");
    if (developer) {
    value_line("Game repo", app_repo_data(a), "not set");
    ImGui::SameLine();
    if (ImGui::SmallButton("Choose...##repo")) app_repo_data_pick(a);
    ui_probe("settings_repo");
    ImGui::SameLine();
    ImGui::BeginDisabled(app_repo_data(a)[0] == '\0');
    if (ImGui::SmallButton("Clear##repo")) app_repo_data_set(a, "");
    ImGui::EndDisabled();
    ImGui::SameLine();
    help_marker("The game repo's data/ folder: where Deliver > Game repo writes a tweak (the colors go into core/formats/car_paint.c beside it). Nothing is committed. Apply asks for it the first time.");
    }
    if (a->status[0] != '\0') {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", a->status);
        ImGui::PopStyleColor();
    }
    ImGui::Spacing();
    if (ImGui::Button("Close") || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) a->settings_dialog = 0;
    ui_probe("settings_close");
    if (!a->settings_dialog) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// The panels of the mode on screen (ui_panels.h): which are open, the Window menu that closes and opens them, and what print-panels says of them.
#include "ui_panels.h"
#include "ui.h"
#include "help_marker.h"
#include "main_menu.h"
#include "panels.h"
#include "step_nav.h"
#include "shortcut_keys.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <initializer_list>
#include <stdio.h>
#include <string.h>

// the panels the Window menu has closed: not drawn at all, so their place in the dock is kept by the layout and reopening puts them back; kept in the ini
enum { CLOSED_MAX = 32, CLOSED_NAME = 48 };
static char g_closed[CLOSED_MAX][CLOSED_NAME];
static int g_closed_n;

bool panel_open(const char *name)
{
    for (int i = 0; i < g_closed_n; ++i)
        if (strcmp(g_closed[i], name) == 0) return false;
    return true;
}

void panel_set_open(const char *name, bool open)
{
    for (int i = 0; i < g_closed_n; ++i) {
        if (strcmp(g_closed[i], name) != 0) continue;
        if (open) memcpy(g_closed[i], g_closed[--g_closed_n], CLOSED_NAME);   // out of the set: the last one takes its place
        return;
    }
    if (!open && g_closed_n < CLOSED_MAX && strlen(name) < CLOSED_NAME) snprintf(g_closed[g_closed_n++], CLOSED_NAME, "%s", name);
}

int ui_closed_count(void) { return g_closed_n; }
const char *ui_closed_name(int index) { return g_closed[index]; }
void ui_panels_open_all(void) { g_closed_n = 0; }

namespace {

const char *const TRACK_PANELS[] = { "Viewport", PANEL_TRACK, PANEL_PROJECT, PANEL_POINTS, PANEL_NODE, PANEL_ROAD_KEY, PANEL_PROBLEMS, PANEL_LOG, PANEL_CHANGES, PANEL_STRIP, PANEL_DRIVE, PANEL_TRACK_MASKS, PANEL_GAMEPLAY, PANEL_LIGHT, PANEL_SCENERY, PANEL_LIVE, PANEL_KIT_ART, PANEL_KIT_SKY, PANEL_FILES };

// the panels of the mode on screen, as the Window menu lists them
int mode_panels(const App *a, const char *out[], int cap)
{
    if (a->kind == APP_KIND_TRACK) {
        const int n = (int)(sizeof TRACK_PANELS / sizeof TRACK_PANELS[0]);
        for (int i = 0; i < n && i < cap; ++i) out[i] = TRACK_PANELS[i];
        return n < cap ? n : cap;
    }
    if (a->kind == APP_KIND_LIGHT) {
        const char *const light[] = { PANEL_LIGHT, PANEL_LIGHT_PHOTO, PANEL_LIGHT_COMPARE, PANEL_LIVE, PANEL_TRACK_MASKS, PANEL_TWEAK, PANEL_CHANGES, PANEL_PROBLEMS, PANEL_LOG, PANEL_DRIVE };
        const int n = a->original_dir[0] != '\0' ? 10 : 3;   // the live view, the masks, the tweak and the Drive window are an original track's
        int kept = 0;
        for (int i = 0; i < n && kept < cap; ++i)
            if (a->original_dir[0] == '\0' || light[i] != PANEL_LIGHT_PHOTO) out[kept++] = light[i];   // a Retouch's Live view took the photo's place
        return kept;
    }
    if (a->kind == APP_KIND_IMPORT) {
        const char *const import[] = { PANEL_KIT, PANEL_LIVE, PANEL_CHANGES, PANEL_FILES, PANEL_PROBLEMS, PANEL_LOG };
        const int n = (int)(sizeof import / sizeof import[0]);
        for (int i = 0; i < n && i < cap; ++i) out[i] = import[i];
        return n < cap ? n : cap;
    }
    if (a->kind == APP_KIND_KIT) {
        const char *const kit[] = { PANEL_KIT, PANEL_SCENERY, PANEL_KIT_ART, PANEL_KIT_SKY, PANEL_TRACK_MASKS, PANEL_LIGHT, PANEL_GAMEPLAY, PANEL_LIVE, PANEL_DRIVE, PANEL_CHANGES, PANEL_FILES, PANEL_PROBLEMS, PANEL_LOG, "Viewport", PANEL_POINTS, PANEL_NODE, PANEL_ROAD_KEY, PANEL_STRIP };
        const int n = (int)(sizeof kit / sizeof kit[0]);
        for (int i = 0; i < n && i < cap; ++i) out[i] = kit[i];
        return n < cap ? n : cap;
    }
    if (a->kind != APP_KIND_CAR) return 0;
    const char *const all[] = { PANEL_CAR, PANEL_MODEL, PANEL_RACE, PANEL_PREVIEW, PANEL_MASKS, PANEL_CHANGES, PANEL_FILES, PANEL_PROBLEMS, PANEL_LOG };
    int n = 0;
    for (const char *name : all)
        if (n < cap) out[n++] = name;
    if (app_tweak_active(a) && n < cap) out[n++] = PANEL_TWEAK;
    return n;
}

// the panels this kind of project has not got: the Window menu shades them, with the reason, and never hides them
int off_panels(const App *a, const char *out[], const char **why)
{
    int n = 0;
    if (a->kind == APP_KIND_CAR && !app_tweak_active(a)) {
        out[n++] = PANEL_TWEAK;
        *why = "Only a retouch of an original car has it";
    } else if (a->kind == APP_KIND_LIGHT && a->original_dir[0] == '\0') {
        for (const char *name : { PANEL_LIVE, PANEL_DRIVE, PANEL_TRACK_MASKS, PANEL_TWEAK, PANEL_CHANGES, PANEL_PROBLEMS, PANEL_LOG }) out[n++] = name;
        *why = "Only the light of an original track has it";
    }
    return n;
}

}   // namespace

// the project whose Pictures or Sky the author opened from the Window menu: off the Look step they are drawn only then, since showing one writes into the project
char g_pictures_asked[APP_PATH], g_sky_asked[APP_PATH];

namespace {

// a click on a panel's item in the Window menu
void panel_from_menu(const App *a, const char *name)
{
    const bool open = !panel_open(name);
    panel_set_open(name, open);
    if (open) step_nav_dock(a, name);
    if (open && strcmp(name, PANEL_KIT_ART) == 0) snprintf(g_pictures_asked, sizeof g_pictures_asked, "%s", a->dir);
    if (open && strcmp(name, PANEL_KIT_SKY) == 0) snprintf(g_sky_asked, sizeof g_sky_asked, "%s", a->dir);
}

}   // namespace

// the Window menu: Reset this view, Reset all views, then the mode's panels, each a toggle: ticked when the panel is open, a click closes it or opens it again (docked where it was)
void window_menu(const App *a)
{
    if (a->kind == APP_KIND_NONE || !ImGui::BeginMenu("Window")) return;
    char keys[24];
    shortcut_label(keys, sizeof keys, SHORTCUT_MAC, "Shift+L");
    if (ImGui::MenuItem("Reset this view", keys)) ui_reset_layout();
    if (ImGui::MenuItem("Reset all views")) ui_reset_views();
    ImGui::Separator();
    const char *names[UI_PANELS_MAX];
    const int n = mode_panels(a, names, UI_PANELS_MAX);
    for (int i = 0; i < n; ++i)
        if (ImGui::MenuItem(names[i], nullptr, panel_open(names[i]))) panel_from_menu(a, names[i]);
    const char *why = nullptr;
    const int off = off_panels(a, names, &why);
    for (int i = 0; i < off; ++i) {
        ImGui::BeginDisabled();
        ImGui::MenuItem(names[i], nullptr, false);
        ImGui::EndDisabled();
        help_marker(why);
    }
    ImGui::EndMenu();
}

// Reset layout's last step, in the frame its countdown ends: the mode's panels uncollapsed (DockBuilderDockWindow has docked the floating ones)
void uncollapse_panels(const App *a)
{
    const char *names[UI_PANELS_MAX];
    const int n = mode_panels(a, names, UI_PANELS_MAX);
    for (int i = 0; i < n; ++i) ImGui::SetWindowCollapsed(names[i], false);
}

// the frame after Reset layout: in each dock node with tabs, the one a first run has in front (a panel that exists does not take the front by appearing,
// as on a first run, so it is chosen here)
void front_tabs(const App *a)
{
    const char *const track[] = { PANEL_PROBLEMS, PANEL_NODE }, *const car[] = { PANEL_PREVIEW, PANEL_CAR }, *const masks[] = { PANEL_MASKS, PANEL_PREVIEW };
    const char *const *names = a->kind == APP_KIND_TRACK ? track : a->car.masks_only ? masks : car;
    if (a->kind == APP_KIND_NONE || a->kind == APP_KIND_LIGHT || a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT) return;   // no tabs
    for (int i = 0; i < 2; ++i) ImGui::SetWindowFocus(names[i]);  
}

int ui_mode_panels(const App *a, const char *out[], int cap) { return mode_panels(a, out, cap); }

void ui_panel_set_open(const char *name, int open) { panel_set_open(name, open != 0); }
int ui_panel_is_open(const char *name) { return panel_open(name) ? 1 : 0; }

int ui_panel_toggle(const App *a, int index)
{
    const char *names[UI_PANELS_MAX];
    const int n = mode_panels(a, names, UI_PANELS_MAX);
    if (index < 0 || index >= n) return 0;
    panel_from_menu(a, names[index]);
    return 1;
}

// a window the user docks, as the Window menu lists them: not a popup, a child, a tooltip or a no-docking window (the menu bar, the dock space, Start, the photo's window)
static bool is_panel_window(const ImGuiWindow *w)
{
    const ImGuiWindowFlags not_panel = ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Popup | ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_Modal;
    return (w->Flags & not_panel) == 0 && !w->IsFallbackWindow && strncmp(w->Name, "Debug", 5) != 0 && strncmp(w->Name, "##", 2) != 0;
}

void ui_print_panels(const App *a)
{
    const char *names[UI_PANELS_MAX];
    const int n = mode_panels(a, names, UI_PANELS_MAX);
    for (int i = 0; i < n; ++i) {
        const ImGuiWindow *w = ImGui::FindWindowByName(names[i]);
        printf("panel %d: %s: %s, %s, %s\n", i, names[i], panel_open(names[i]) ? "open" : "closed", w != nullptr && w->Active ? "drawn" : "not drawn", w != nullptr && w->DockId != 0 ? "docked" : "floating");
        if (w != nullptr && w->Active) printf("size: %s: %.0f x %.0f\n", names[i], static_cast<double>(w->Size.x), static_cast<double>(w->Size.y));
    }
    const char *off_names[UI_PANELS_MAX], *why = nullptr;
    const int off = off_panels(a, off_names, &why);
    for (int i = 0; i < off; ++i) printf("shaded: %s (%s)\n", off_names[i], why);
    printf("unlisted:");   // panels drawn this frame that the Window menu does not list
    const ImGuiContext *g = ImGui::GetCurrentContext();
    for (const ImGuiWindow *w : g->Windows) {
        if (!w->Active || !is_panel_window(w)) continue;
        bool listed = false;
        for (int i = 0; i < n; ++i) listed |= strcmp(names[i], w->Name) == 0;
        if (!listed) printf(" [%s]", w->Name);
    }
    printf("\n");
    printf("front:");   // the panels whose content is on screen: a tab behind another is "drawn" above and not here
    for (int i = 0; i < n; ++i) {
        const ImGuiWindow *w = ImGui::FindWindowByName(names[i]);
        if (w != nullptr && w->Active && (!w->DockIsActive || w->DockTabIsVisible)) printf(" [%s]", names[i]);
    }
    printf("\n");
    printf("widths:");   // each drawn panel's width in pixels, so a layout that squeezes one (the laptop's 854 px window) is a test failure
    for (int i = 0; i < n; ++i) {
        const ImGuiWindow *w = ImGui::FindWindowByName(names[i]);
        if (w != nullptr && w->Active) printf(" [%s %.0f]", names[i], w->Size.x);
    }
    printf("\n");
}

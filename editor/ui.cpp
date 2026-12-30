// The editor's interface layer (ui.h): Dear ImGui with docking over the SDL renderer: the dock space, the shortcuts and the panels (panels.cpp);
// the top view is viewport.cpp's.
#include "photo_thumbs.h"
#include "status_bar.h"
#include "project_bar.h"
#include "step_nav.h"
#include "ui.h"
#include "manager_fonts.h"
#include "track_undo.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

extern "C" {
#include "formats/track_gen.h"
#include "formats/mod_ini.h"
#include "app_points.h"
#include "app_select.h"
#include "interact.h"
}
#include "help_marker.h"
#include "import_popup.h"
#include "wizard_popup.h"
#include "perf.h"
#include "physics_popup.h"
#include "panels.h"
#include "light_shade.h"
#include "ui_textures.h"
#include "ui_probe.h"
#include "ui_theme.h"
#include "shortcut_keys.h"
#include "command_keys.h"
#include "edit_clipboard.h"
#include "viewport.h"
#include "dock_layouts.h"
#include "track_shortcuts.h"
#include "main_menu.h"

#include <algorithm>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string>
#include <string.h>

static char g_ini[APP_PATH];
static App *g_app;              // the app the frames draw, for the editor's settings in the ini
static int g_drive_read = -1;   // the Drive car the ini had ([StudioSettings][Editor] DriveCar=N), until ui_settings_to gives it to the app

// the panels the Window menu has closed: not drawn at all, so their place in the dock is kept by the layout and reopening puts them back; kept in the ini
enum { CLOSED_MAX = 32, CLOSED_NAME = 48 };
static char g_closed[CLOSED_MAX][CLOSED_NAME];
static int g_closed_n;

static bool panel_open(const char *name)
{
    for (int i = 0; i < g_closed_n; ++i)
        if (strcmp(g_closed[i], name) == 0) return false;
    return true;
}

static void panel_set_open(const char *name, bool open)
{
    for (int i = 0; i < g_closed_n; ++i) {
        if (strcmp(g_closed[i], name) != 0) continue;
        if (open) memcpy(g_closed[i], g_closed[--g_closed_n], CLOSED_NAME);   // out of the set: the last one takes its place
        return;
    }
    if (!open && g_closed_n < CLOSED_MAX && strlen(name) < CLOSED_NAME) snprintf(g_closed[g_closed_n++], CLOSED_NAME, "%s", name);
}

// The editor's own settings, kept in the ImGui ini beside the layout: the car Test drive gives the player, and the panels the Window menu closed.
static void *settings_open(ImGuiContext *, ImGuiSettingsHandler *, const char *name)
{
    return strcmp(name, "Editor") == 0 ? reinterpret_cast<void *>(1) : nullptr;
}

// the docks the steps and the modes build: a layout file written by another version of them is dropped (its windows would sit where the new docks do not expect them)
static const int LAYOUT_VERSION = 2;

static bool layout_file_current(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == nullptr) return false;
    char line[256];
    bool current = false;
    while (!current && fgets(line, sizeof line, f) != nullptr) current = strncmp(line, "LayoutVersion=", 14) == 0 && atoi(line + 14) == LAYOUT_VERSION;
    fclose(f);
    return current;
}

static void settings_line(ImGuiContext *, ImGuiSettingsHandler *, void *, const char *line)
{
    int pick = -1, view = 0;
    if (sscanf(line, "DriveCar=%d", &pick) == 1 && car_race_menu_car(pick) != nullptr) g_drive_read = pick;   // a number past the menu keeps the default
    if (strncmp(line, "Closed=", 7) == 0) panel_set_open(line + 7, false);
    step_nav_ini_line(line);
    int light = NIGHT_LIGHT_DEFAULT;
    float tint[3] = { NIGHT_TINT_DEFAULT, NIGHT_TINT_DEFAULT, NIGHT_TINT_DEFAULT };
    night_pref_get(&light, tint);   // the light and tint so far: a line sets one of them, the other stays
    int read_light = 0;
    float read_tint[3];
    if (sscanf(line, "NightLight=%d", &read_light) == 1) night_pref_set(read_light, tint);   // the Preview's Night view: the light at the car (clamped) ...
    else if (sscanf(line, "NightTint=%f,%f,%f", &read_tint[0], &read_tint[1], &read_tint[2]) == 3) night_pref_set(light, read_tint);   // ... and its tint
    if (sscanf(line, "LightView=%d", &view) == 1) light_photo_view_pref_set(view);   // clamped: a damaged line gives the default
    if (sscanf(line, "LightHud=%d", &view) == 1) light_photo_hud_pref_set(view);
}

static void settings_write(ImGuiContext *, ImGuiSettingsHandler *handler, ImGuiTextBuffer *out)
{
    const int pick = g_app != nullptr ? g_app->drive_pick : g_drive_read;   // before ui_settings_to (an early exit): what the ini had
    int light = 0;
    float tint[3];
    const bool night = night_pref_get(&light, tint) != 0;
    const int view = light_photo_view_pref(), hud = light_photo_hud_pref();
    out->appendf("[%s][Editor]\nLayoutVersion=%d\n", handler->TypeName, LAYOUT_VERSION);   // always: a layout file without it is from an earlier layout and is not read
    if (pick >= 0) out->appendf("DriveCar=%d\n", pick);
    for (int i = 0; i < g_closed_n; ++i) out->appendf("Closed=%s\n", g_closed[i]);
    for (int i = 0; i < step_nav_ini_count(); ++i) {
        char line[1024];
        out->appendf("%s\n", step_nav_ini_at(i, line, sizeof line));
    }
    if (night) out->appendf("NightLight=%d\nNightTint=%.3f,%.3f,%.3f\n", light, tint[0], tint[1], tint[2]);
    if (view != LIGHT_VIEW_DEFAULT) out->appendf("LightView=%d\n", view);
    if (hud) out->appendf("LightHud=1\n");
    out->append("\n");
}
static bool g_had_layout;   // the ini file was there at the start: its layout is the user's, not ours to replace
static SDL_Window *g_win;
static const float PANE_LEAST_PX = 90.0f;   // no window or pane is made smaller than this by a splitter: the Viewport and the Distance strip can neither vanish
static int g_win_w = 960, g_win_h = 600;   // the window's default size (ui_window_default)
static int g_reset_in, g_save_in;   // frames until Reset layout rebuilds the dock (the window's new size in first), and until the layout file is rewritten
enum { RESET_AFTER_FRAMES = 3, SAVE_AFTER_FRAMES = 2 };

int ui_card_photo(App *a)
{
    return model_panel_card_photo(a);
}

void ui_camera_nudge(void)
{
    model_panel_nudge();
}

int ui_model_save_picture(const char *path)
{
    return model_panel_save_picture(path);
}

int ui_model_rebuilds(void)
{
    return model_panel_rebuilds();
}

void ui_model_state(int *big, int *docked, int *scale, int *soft)
{
    model_panel_state(big, docked, scale, soft);
}

void ui_camera(int *yaw, int *pitch, int *dist)
{
    model_panel_camera(yaw, pitch, dist);
}

int ui_card_backdrop(App *a, int kind, int r, int g, int b, int bottom)
{
    return model_panel_backdrop(a, kind, r, g, b, bottom);
}

void ui_card_backdrop_file(const char *path)
{
    model_panel_backdrop_file(path);
}

const char *ui_card_backdrop_path(void)
{
    return model_panel_backdrop_path();
}

int ui_car_reading(App *a) { return model_panel_reading(a); }
int ui_card_view(App *a, int card, int as_card)
{
    return model_panel_card_view(a, card != 0, as_card != 0);
}

static int g_errors;
static char g_first_error[256];

static void imgui_error(ImGuiContext *, void *, const char *msg)
{
    if (g_errors++ == 0) snprintf(g_first_error, sizeof g_first_error, "%s", msg);
    fprintf(stderr, "imgui error: %s\n", msg);
}

int ui_error_count(void)
{
    return g_errors;
}

const char *ui_error_first(void)
{
    return g_first_error;
}

void ui_fault(void)
{
    ImGui::EndDisabled();   // none was begun: ImGui's "Calling EndDisabled() too many times!"
}

void ui_font_print(FILE *out)
{
    char line[128];
    manager_fonts_report(line, sizeof line);
    fprintf(out, "%s\n", line);
}

void ui_double_click_by_frames(void)
{
    ImGui::GetIO().MouseDoubleClickTime = 30.0f;
    ImGui::GetIO().MouseSingleClickDelay = 31.0f;   // ImGui wants it over the double-click time
}

int ui_open(SDL_Window *win, SDL_Renderer *ren, const char *ini, char *why, size_t why_cap)
{
    IMGUI_CHECKVERSION();
    if (ImGui::CreateContext() == nullptr) {
        snprintf(why, why_cap, "ImGui: no context");
        return 0;
    }
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    ImGuiStyle &style = ImGui::GetStyle();   // the lines between docked panels: wide and lit enough to be seen and taken (dragging one resizes its panels)
    style.DockingSeparatorSize = 6.0f;
    style.Colors[ImGuiCol_Separator] = ImVec4(0.30f, 0.34f, 0.43f, 1.0f);
    ImGui::GetCurrentContext()->ErrorCallback = imgui_error;   // the context's own hook for the recoverable errors (imgui_internal.h)
    io.ConfigErrorRecoveryEnableAssert = false;                // the callback reports the error; an assert after it would abort the sanitizer builds before the run can say it failed
    g_win = win;
    ImGuiSettingsHandler settings;
    settings.TypeName = "StudioSettings";
    settings.TypeHash = ImHashStr("StudioSettings");
    settings.ReadOpenFn = settings_open;
    settings.ReadLineFn = settings_line;
    settings.WriteAllFn = settings_write;
    ImGui::AddSettingsHandler(&settings);
    if (ini != nullptr) {
        snprintf(g_ini, sizeof g_ini, "%s", ini);
        io.IniFilename = g_ini;
        io.IniSavingRate = 1.0e9f;   // not on a timer: the layout file (the panels, the tables' column widths) is written when a mouse button is let go (ui_frame), and when the window closes
        g_had_layout = layout_file_current(g_ini);
        if (!g_had_layout) remove(g_ini);   // an earlier layout's file: dropped, or ImGui would read it at the first frame
    } else {
        io.IniFilename = nullptr;
    }
    if (ini != nullptr && g_had_layout) ImGui::LoadIniSettingsFromDisk(g_ini);   // now, not at the first frame: the settings are the app's before it runs anything
    ui_theme_apply();
    // the Manager's two faces, for the start screen (without them ImGui's own draws there, and print-font says so); the panels keep ImGui's own, which their
    // sizes were set with
    ImFont *const plain = io.Fonts->AddFontDefault();
    const float plain_size = ImGui::GetStyle().FontSizeBase;
    manager_fonts_load();
    io.FontDefault = plain;
    ImGui::GetStyle().FontSizeBase = plain_size;
    ImGui::GetStyle().WindowMinSize = ImVec2(PANE_LEAST_PX, PANE_LEAST_PX);   // a splitter stops here: the Viewport and the Distance strip (and every dock) keep this much
    if (!ImGui_ImplSDL3_InitForSDLRenderer(win, ren)) {
        snprintf(why, why_cap, "ImGui: the SDL backend did not start");
        ImGui::DestroyContext();
        return 0;
    }
    if (!ImGui_ImplSDLRenderer3_Init(ren)) {
        snprintf(why, why_cap, "ImGui: the renderer backend did not start");
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        return 0;
    }
    return 1;
}

void ui_settings_to(App *a)
{
    g_app = a;
    if (g_drive_read >= 0) a->drive_pick = g_drive_read;
    g_drive_read = -1;
    int light = 0;
    float tint[3];
    if (night_pref_get(&light, tint)) {   // the Preview's Night light and tint the ini had (the command line, which comes after, wins)
        a->night.light = light;
        for (int i = 0; i < 3; ++i) a->night.tint[i] = tint[i];
    }
}

void ui_close(void)
{
    import_popup_close();
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

void ui_model_big(int on)
{
    model_panel_big(on != 0);
}

void ui_model_render_scale(int scale)
{
    model_panel_render_scale(scale);
}

void ui_model_soft(int on)
{
    model_panel_soft(on != 0);
}

void ui_model_look_state(int *look, int *shine)
{
    model_panel_look_state(look, shine);
}

void ui_model_shine(int level)
{
    model_panel_shine(level);
}

void ui_window_default(int w, int h)
{
    g_win_w = w, g_win_h = h;
}

static bool g_keep_layout;
void ui_keep_layout(void) { g_keep_layout = true; }

void ui_reset_layout(void)
{
    if (g_win != nullptr) {
        SDL_RestoreWindow(g_win);   // out of full screen or maximized first: a size is not taken there
        SDL_SetWindowSize(g_win, g_win_w, g_win_h);
        SDL_SetWindowPosition(g_win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    g_closed_n = 0;   // Reset layout shows every panel again
    model_panel_reset_layout();
    g_reset_in = RESET_AFTER_FRAMES;
}

void ui_reset_views(void)
{
    step_nav_forget_views();
    ui_reset_layout();   // the one in sight is rebuilt now
}

int ui_layout_busy(void)
{
    return g_reset_in > 0 || g_save_in > 0 ? 1 : 0;
}

void ui_model_orbit(double yaw, double pitch, int dist)
{
    model_panel_preset(yaw, pitch, dist);
}

int ui_popup_open(void)
{
    return ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) ? 1 : 0;
}

namespace {

SDL_Keycode pressed_keys[SDL_SCANCODE_COUNT];   // the keys that went down and were not seen up since, by scancode

// A key's up can be lost (the focus gone with it down, or a window ImGui does not know): ImGui would hold it for good, and a held
// Backspace wipes what is typed into a field. What the keyboard says is up is let go.
void release_lost_keys()
{
    const bool *state = SDL_GetKeyboardState(nullptr);
    for (int sc = 0; sc < SDL_SCANCODE_COUNT; ++sc) {
        if (pressed_keys[sc] == 0 || state[sc]) continue;
        SDL_Event up;
        SDL_zero(up);
        up.type = SDL_EVENT_KEY_UP;
        up.key.windowID = (SDL_WindowID)(intptr_t)ImGui::GetMainViewport()->PlatformHandle;
        up.key.key = pressed_keys[sc];
        up.key.scancode = (SDL_Scancode)sc;
        up.key.mod = SDL_GetModState();
        ImGui_ImplSDL3_ProcessEvent(&up);
        pressed_keys[sc] = 0;
    }
}

}

void ui_event(const SDL_Event *ev)
{
    if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.which != UI_SCRIPT_KEYBOARD && ev->key.scancode < SDL_SCANCODE_COUNT) pressed_keys[ev->key.scancode] = ev->key.key;
    ImGui_ImplSDL3_ProcessEvent(ev);
}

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

// the project whose Pictures or Sky the author opened from the Window menu: off the Look step they are drawn only then, since showing one writes into the project
char g_pictures_asked[APP_PATH], g_sky_asked[APP_PATH];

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

namespace {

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

}   // namespace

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

void ui_print_edit_menu(void)
{
    printf("edit menu: %s\n", main_menu_edit_text()[0] != '\0' ? main_menu_edit_text() : "closed");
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


static int drawing = 1;
void ui_set_drawing(int on) { drawing = on; }

void ui_frame(SDL_Renderer *ren, App *a)
{
    photo_thumbs_collect(ren);
    dash_own_textures(ren, a);
    wide_wipers_textures(ren, a);
    static bool track_laid_out = false, car_laid_out[4] = { false, false, false, false }, light_laid_out[2] = { false, false };   // by the dock: [masks * 2 + tweak]
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    release_lost_keys();
    ImGui::NewFrame();
    {   // the Track light window's view is kept in the ini: a change marks it for saving
        static int seen_view = LIGHT_VIEW_DEFAULT, seen_hud = 0;
        if (light_photo_view_pref() != seen_view || light_photo_hud_pref() != seen_hud) {
            seen_view = light_photo_view_pref(), seen_hud = light_photo_hud_pref();
            ImGui::MarkIniSettingsDirty();
        }
    }
    if (a->kind != APP_KIND_NONE && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_L, ImGuiInputFlags_RouteGlobal)) ui_reset_layout();
    if (a->kind != APP_KIND_NONE && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_W, ImGuiInputFlags_RouteGlobal)) app_ask(a, APP_ACT_MAIN, "");   // Cmd+W: the main menu
    const bool reset = g_reset_in > 0 && a->kind != APP_KIND_NONE && --g_reset_in == 0;   // Reset layout's countdown ends: this frame rebuilds the dock (it counts only with a project open, so a reset asked on the start screen is not lost)
    if (reset) step_nav_reapply(a);   // the active step shows its panels again, and its dock is rebuilt below
    {   // a project just opened shows its step's view, so the lit button and the screen agree
        static const char *const env = getenv("TNFS_STUDIO_OPEN_STEP");   // "off": a test of the panels themselves, with all of them as the room's layout has them
        static const bool open_step = env == nullptr || strcmp(env, "off") != 0;
        static std::string shown;
        static int in;   // a frame later: the bars above and below the dock space take their room from the second frame a project is up
        static int chosen;   // step_nav_selects() while no project was opening: a step chosen since then is not applied over
        std::string now;
        if (a->kind != APP_KIND_NONE) now = std::to_string(a->kind) + ':' + a->dir + '\n' + a->original_dir;
        if (now != shown) {
            shown = now;
            in = now.empty() ? 0 : 2;
        }
        if (in > 0 && --in == 0 && !reset && open_step && !g_keep_layout && step_nav_selects() == chosen) step_nav_show(a);
        if (in == 0) chosen = step_nav_selects();
    }
    g_app = a;
    a->drive_window[0] = '\0';
    if (g_win != nullptr) {   // the Test drive's game (a window 854 wide) opens beside this one: to its right, or at the display's right edge when there is no room, so this window's left side stays in view
        int wx = 0, wy = 0, ww = 0, wh = 0;
        SDL_Rect room = { 0, 0, 0, 0 };
        SDL_GetWindowPosition(g_win, &wx, &wy);
        SDL_GetWindowSize(g_win, &ww, &wh);
        if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(g_win), &room)) {
            int x = wx + ww + 8;
            if (x + 854 > room.x + room.w) x = room.x + room.w - 854;
            if (x < room.x) x = room.x;
            snprintf(a->drive_window, sizeof a->drive_window, "%d,%d", x, wy > room.y ? wy : room.y);
        }
    }
    if (a->kind == APP_KIND_CAR) {   // the Preview's Night light and tint are the editor's: kept for the next car and the next run (the ini is written when marked)
        int light = 0;
        float tint[3] = { 0, 0, 0 };
        const NightSettings &n = a->night;
        if (!night_pref_get(&light, tint) || light != n.light || tint[0] != n.tint[0] || tint[1] != n.tint[1] || tint[2] != n.tint[2]) {
            night_pref_set(n.light, n.tint);
            ImGui::MarkIniSettingsDirty();
        }
    }
    a->tmask_now = ImGui::GetTime();   // the window's clock, every frame, on any project: --steps poll-wait reads it (a car's never moved it)
    main_menu(a);
    project_bar_draw(a);   // under the menu bar, on every open project: Undo, Redo, Check and Deliver
    status_bar_draw(a);   // along the bottom, on every screen: the dock spaces and the start screen take what it leaves
    if (a->kind == APP_KIND_TRACK) {   // the track editor, as it was; its dock space keeps the layout of the first Studio
        const ImGuiID dock = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());
        if (step_nav_layout_due()) {
            track_laid_out = true;
            step_nav_layout(a, dock);   // a step was chosen: its own dock
        } else if (!track_laid_out || reset) {
            track_laid_out = true;
            if (reset || !g_had_layout || dock_is_empty(dock)) default_layout(dock);
            static const char *const NEAR_FILES[] = { PANEL_PROBLEMS, PANEL_LOG, PANEL_CHANGES };
            dock_beside(dock, PANEL_FILES, NEAR_FILES, 3);   // a layout saved before the track's docks had the panel
        }
        app_sel_sync(a);   // the selected set agrees with the points and with `selected` before anything reads it
        if (a->confirm == APP_ACT_NONE) shortcuts(a), track_command_keys(a);   // the keys edit nothing while the question is up
        if (panel_open("Viewport")) viewport_panel(a);
        if (panel_open(PANEL_PROJECT)) project_panel(a);
        if (panel_open(PANEL_TRACK)) track_panel(a);
        if (panel_open(PANEL_GAMEPLAY)) gameplay_panel(a);
        if (panel_open(PANEL_SCENERY)) scenery_panel(a, ren);
        if (panel_open(PANEL_POINTS)) points_panel(a);
        if (panel_open(PANEL_PROBLEMS)) problems_panel(a);
        if (panel_open(PANEL_LOG)) log_panel(a);
        if (panel_open(PANEL_CHANGES)) changes_panel(a);
        if (panel_open(PANEL_FILES)) files_panel(a);
        if (panel_open(PANEL_DRIVE)) drive_panel(a);
        if (panel_open(PANEL_LIVE)) live_view_panel(a, ren);
        else app_live_stop(a);   // closed from the Window menu: the game ends
        if (panel_open(PANEL_STRIP)) strip_panel(a);
        if (panel_open(PANEL_NODE)) node_panel(a);
        if (panel_open(PANEL_ROAD_KEY)) road_key_window(a);
        a->light_step = strcmp(step_nav_active(a), "Light") == 0;
        if (a->light_step && panel_open(PANEL_LIGHT)) {   // the Light step only: opening it is what makes the project's light file
            app_light_own_sync(a);
            light_shade_textures(ren, a);
            light_panel(a);
        }
        app_track_masks_load(a);   // the masks of an own track: scanned and made from the PSDs once per open, and again when a PSD is saved
        if (!app_zip_busy(a)) app_track_masks_poll(a);
        if (panel_open(PANEL_TRACK_MASKS)) track_masks_panel(a, track_mask_texture(ren, a));
        // showing it is what unpacks the project's art: on the Look step, or once the Window menu asked for it
        if (panel_open(PANEL_KIT_ART) && (strcmp(step_nav_active(a), "Look") == 0 || strcmp(g_pictures_asked, a->dir) == 0)) kit_art_panel(a, kit_art_texture(ren, a));
        if (panel_open(PANEL_KIT_SKY) && (strcmp(step_nav_active(a), "Look") == 0 || strcmp(g_sky_asked, a->dir) == 0)) kit_sky_panel(a);
        if (track_edit_done()) app_track_commit(a);
    } else if (a->kind == APP_KIND_CAR) {   // a car has a dock space of its own: each kind keeps its layout
        const bool masks = a->car.masks_only;   // a masks project keeps a layout of its own: it shows fewer windows
        const bool tweak = app_tweak_active(a);   // and so does one of the game's own cars: its Tweak panel has a place
        static const char *const DOCKS[4] = { "StudioCarDock", "StudioTweakCarDock", "StudioMasksDock", "StudioTweakMasksDock" };
        const int which = (masks ? 2 : 0) + (tweak ? 1 : 0);
        const ImGuiID dock = ImGui::DockSpaceOverViewport(ImHashStr(DOCKS[which]), ImGui::GetMainViewport());
        bool &laid_out = car_laid_out[which];
        if (step_nav_layout_due()) {
            laid_out = true;
            step_nav_layout(a, dock);
        } else if (!laid_out || reset) {
            laid_out = true;
            if (reset || dock_is_empty(dock)) (masks ? masks_layout : car_layout)(dock, tweak);
        }
        static const char *const NEAR_FILES[] = { PANEL_PROBLEMS, PANEL_LOG, PANEL_CHANGES };
        dock_beside(dock, PANEL_FILES, NEAR_FILES, 3);   // a layout saved before the car docks had the panel
        if (a->confirm == APP_ACT_NONE) car_shortcuts(a);
        if (panel_open(PANEL_CAR)) car_panel(a);
        if (tweak && panel_open(PANEL_TWEAK)) tweak_panel(a);
        uint64_t perf = perf_begin();
        if (panel_open(PANEL_MODEL)) model_panel(a, ren);
        perf_end(PERF_MODEL, perf), perf = perf_begin();
        if (panel_open(PANEL_MASKS)) masks_panel(a, mask_texture(ren, a));
        perf_end(PERF_MASKS, perf);
        const ImTextureID photo = photo_texture(ren, a);
        if (a->race_front) {
            a->race_front = 0;
            panel_set_open(PANEL_RACE, true);
            ImGui::SetNextWindowFocus();
            app_race_drive(a);
        }
        if (panel_open(PANEL_RACE)) race_panel(a, photo, sheet_texture(ren, a));
        photo_view_panel(a, photo);
        dash_own_window(a);
        wide_wipers_window(a);
        perf = perf_begin();
        if (panel_open(PANEL_PREVIEW)) preview_panel(a, ren);
        perf_end(PERF_PREVIEW, perf);
        if (panel_open(PANEL_CHANGES)) changes_panel(a);
        if (panel_open(PANEL_FILES)) files_panel(a);
        if (panel_open(PANEL_PROBLEMS)) problems_panel(a);
        if (panel_open(PANEL_LOG)) log_panel(a);
    } else if (a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT) {   // a whole track or an imported one: its card, under it the problems and the log
        if (a->confirm == APP_ACT_NONE && a->kind == APP_KIND_KIT) car_shortcuts(a);   // the road's edits
        const ImGuiID dock = ImGui::DockSpaceOverViewport(ImHashStr("StudioKitDock"), ImGui::GetMainViewport());
        static bool kit_laid_out;
        if (step_nav_layout_due()) {
            kit_laid_out = true;
            step_nav_layout(a, dock);
        } else if (!kit_laid_out || reset) {
            kit_laid_out = true;
            if (reset || dock_is_empty(dock)) kit_layout(dock);
            static const char *const NEAR_CHANGES[] = { PANEL_PROBLEMS, PANEL_LOG, PANEL_KIT };
            dock_beside(dock, PANEL_CHANGES, NEAR_CHANGES, 3);   // a layout saved before this dock had the panel
            dock_beside(dock, PANEL_FILES, NEAR_CHANGES, 3);
            dock_beside(dock, PANEL_DRIVE, NEAR_CHANGES, 3);
            static const char *const NEAR_LIVE[] = { PANEL_KIT };
            dock_beside(dock, PANEL_LIVE, NEAR_LIVE, 1);   // a tab beside the track's card
        }
        if (panel_open(PANEL_KIT)) kit_panel(a);
        if (a->kind == APP_KIND_KIT && strcmp(step_nav_active(a), "Layout") == 0) 
            kit_layout_panels(a, panel_open("Viewport"), panel_open(PANEL_POINTS), panel_open(PANEL_NODE), panel_open(PANEL_ROAD_KEY));   // its own plan and points: that step only
        if (a->kind == APP_KIND_KIT && strcmp(step_nav_active(a), "Layout") == 0 && panel_open(PANEL_STRIP)) kit_profile_panel(a);
        if (panel_open(PANEL_LIVE)) live_view_panel(a, ren);
        else app_live_stop(a);
        if (a->kind == APP_KIND_KIT && panel_open(PANEL_SCENERY)) kit_scenery_panel(a);
        if (a->kind == APP_KIND_KIT && panel_open(PANEL_DRIVE)) drive_panel(a);
        if (a->kind == APP_KIND_KIT) {   // an import's files are sealed: no pictures, masks or light to show
            if (panel_open(PANEL_KIT_ART)) kit_art_panel(a, kit_art_texture(ren, a));
            if (panel_open(PANEL_KIT_SKY)) kit_sky_panel(a);
            if (panel_open(PANEL_GAMEPLAY)) gameplay_panel(a);
            app_track_masks_load(a);   // the masks of the stage on show: scanned and made from the PSDs once, and again when a PSD is saved
            if (!app_zip_busy(a)) app_track_masks_poll(a);
            if (panel_open(PANEL_TRACK_MASKS)) track_masks_panel(a, track_mask_texture(ren, a));
            a->light_step = strcmp(step_nav_active(a), "Light") == 0;
            if (a->light_step && panel_open(PANEL_LIGHT)) {   // the Light step only: opening it is what makes a stage's light file
                app_light_own_sync(a);
                light_shade_textures(ren, a);
                light_panel(a);
            }
        }
        if (panel_open(PANEL_PROBLEMS)) problems_panel(a);
        if (panel_open(PANEL_LOG)) log_panel(a);
        if (panel_open(PANEL_CHANGES)) changes_panel(a);   // after them: the tabs are made in this order, and Problems stays the one in front
        if (panel_open(PANEL_FILES)) files_panel(a);
    } else if (a->kind == APP_KIND_LIGHT) {   // the Track light window has a dock space of its own
        const bool tweak = app_tweak_active(a);
        const ImGuiID dock = ImGui::DockSpaceOverViewport(ImHashStr(tweak ? "StudioTweakTrackDock" : "StudioLightDock"), ImGui::GetMainViewport());
        if (step_nav_layout_due()) {
            light_laid_out[tweak] = true;
            step_nav_layout(a, dock);
        } else if (!light_laid_out[tweak] || reset) {
            light_laid_out[tweak] = true;
            if (reset || dock_is_empty(dock)) light_layout(dock, tweak);
        }
        if (a->original_dir[0] != '\0') {   // before any photo of this frame starts: they show the PNGs these two leave
            app_track_masks_load(a);   // the masks of an original track: scanned and made from the PSDs once per open
            if (!app_zip_busy(a)) app_track_masks_poll(a);   // and again when a PSD is saved
        }
        if (a->confirm == APP_ACT_NONE) light_shortcuts(a);
        if (panel_open(PANEL_LIGHT)) {
            light_shade_textures(ren, a);
            light_panel(a);
        }
        if (tweak && panel_open(PANEL_TWEAK)) tweak_panel(a);
        if (!app_live_retouch(a) && panel_open(PANEL_LIGHT_PHOTO)) light_photo_panel(a, light_texture(ren, a));
        if (a->original_dir[0] != '\0') {
            static const char *const NEAR_LIVE[] = { PANEL_LIGHT_PHOTO };
            dock_beside(dock, PANEL_LIVE, NEAR_LIVE, 1);   // a layout saved before the Retouch had the view
            if (strcmp(step_nav_active(a), "Light") == 0) app_live_auto(a);
            if (panel_open(PANEL_LIVE)) live_view_panel(a, ren);
            else app_live_stop(a);
            static const char *const NEAR_DRIVE[] = { PANEL_LIGHT_COMPARE };
            dock_beside(dock, PANEL_DRIVE, NEAR_DRIVE, 1);   // and before it had the Drive window
            if (panel_open(PANEL_DRIVE)) drive_panel(a);
        }
        ImTextureID compare[LIGHT_COMPARE_SLOTS];
        light_compare_textures(ren, a, compare);
        if (panel_open(PANEL_LIGHT_COMPARE)) light_compare_panel(a, compare);
        if (a->original_dir[0] != '\0') {
            if (panel_open(PANEL_TRACK_MASKS)) track_masks_panel(a, track_mask_texture(ren, a));
            if (panel_open(PANEL_CHANGES)) changes_panel(a);
            if (panel_open(PANEL_PROBLEMS)) problems_panel(a);
            if (panel_open(PANEL_LOG)) log_panel(a);
        }
    } else {
        start_screen(a, ren);
    }
    if (reset) {
        uncollapse_panels(a);
        g_save_in = SAVE_AFTER_FRAMES;   // the panels dock in this frame's Begin: the file is written once they are in
    } else if (g_save_in > 0) {
        if (g_save_in == SAVE_AFTER_FRAMES) front_tabs(a);
        if (--g_save_in == 0 && g_ini[0] != '\0') ImGui::SaveIniSettingsToDisk(g_ini);
    }
    step_nav_front(a);
    if (g_ini[0] != '\0' && ImGui::GetCurrentContext()->SettingsDirtyTimer > 0.0f &&
        (ImGui::IsMouseReleased(ImGuiMouseButton_Left) || ImGui::IsMouseReleased(ImGuiMouseButton_Right)))
        ImGui::SaveIniSettingsToDisk(g_ini);   // something in the layout changed (a drag of a panel, of a table's column border): written now that the mouse is let go, never every frame
    confirm_popup(a);
    drive_dialog(a);
    ab_window(a, ab_texture(ren, a));
    tweak_dialogs(a);
    zip_dialog(a);
    catalogue_panel(a);
    wizard_popup(a);
    import_popup(a, ren);
    physics_popup(a);
    settings_popup(a);
    open_error_popup(a);
    open_wait_popup(a);
    car_wait_popup(a);
    if (ImGui::GetCurrentContext()->DebugDrawIdConflictsId != 0) imgui_error(nullptr, nullptr, "two items share an ID (ImGui's red box): a row of a list needs its own PushID");   // only for the item under the mouse: the scan step moves it over the window
    ImGui::Render();
    if (drawing) ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), ren);
}

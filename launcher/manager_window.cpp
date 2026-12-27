// SPDX-License-Identifier: GPL-3.0-or-later
#include "handheld.h"
#include "manager_window.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "ui_probe.h"
#include "manager_draw.h"
#include "manager_fonts.h"
#include "ui_theme.h"

#include <stdio.h>

namespace {
SDL_Window *g_win;
SDL_Renderer *g_ren;

// the dialog's answer may come on another thread: it is left here for the next events
SDL_AtomicInt g_picked_ready;
char g_picked[INSTALL_PATH_MAX];

void SDLCALL zip_picked(void *, const char *const *files, int)
{
    if (files == nullptr || files[0] == nullptr || SDL_GetAtomicInt(&g_picked_ready)) return;
    SDL_strlcpy(g_picked, files[0], sizeof g_picked);
    SDL_SetAtomicInt(&g_picked_ready, 1);
}

SDL_AtomicInt g_game_ready;
char g_game[PLAY_GAME_MAX];

void SDLCALL game_picked(void *, const char *const *files, int)
{
    if (files == nullptr || files[0] == nullptr || SDL_GetAtomicInt(&g_game_ready)) return;
    SDL_strlcpy(g_game, files[0], sizeof g_game);
    SDL_SetAtomicInt(&g_game_ready, 1);
}

// a dialog that could not be shown answers with no list at all (a cancel is an empty one): 1 the CD's, 2 the data folder's
SDL_AtomicInt g_no_chooser;
#ifdef __linux__   // Linux with neither a desktop portal nor zenity
const char *const NO_CD_CHOOSER = "No file chooser: sudo apt install zenity (Fedora: sudo dnf install zenity), or drop the CD folder or .ISO on this window.";
const char *const NO_DATA_CHOOSER = "No file chooser: sudo apt install zenity (Fedora: sudo dnf install zenity), then try again.";
#else
const char *const NO_CD_CHOOSER = "No file chooser could be opened: drop the CD folder or .ISO on this window.";
const char *const NO_DATA_CHOOSER = "No file chooser could be opened: the data folder stays where it is.";
#endif

SDL_AtomicInt g_data_ready;
char g_data[INSTALL_PATH_MAX];

void SDLCALL data_picked(void *, const char *const *files, int)
{
    if (files == nullptr) SDL_SetAtomicInt(&g_no_chooser, 2);
    if (files == nullptr || files[0] == nullptr || SDL_GetAtomicInt(&g_data_ready)) return;
    SDL_strlcpy(g_data, files[0], sizeof g_data);
    SDL_SetAtomicInt(&g_data_ready, 1);
}

SDL_AtomicInt g_cd_ready;
char g_cd[INSTALL_PATH_MAX];

void SDLCALL cd_picked(void *, const char *const *files, int)
{
    if (files == nullptr) SDL_SetAtomicInt(&g_no_chooser, 1);
    if (files == nullptr || files[0] == nullptr || SDL_GetAtomicInt(&g_cd_ready)) return;
    SDL_strlcpy(g_cd, files[0], sizeof g_cd);
    SDL_SetAtomicInt(&g_cd_ready, 1);
}
}

void manager_window_pick_data(void) { SDL_ShowOpenFolderDialog(data_picked, nullptr, g_win, nullptr, false); }

void manager_window_pick_cd(int image)
{
    static const SDL_DialogFileFilter FILTERS[] = { { "ISO image", "iso" } };
    if (image) SDL_ShowOpenFileDialog(cd_picked, nullptr, g_win, FILTERS, 1, nullptr, false);
    else SDL_ShowOpenFolderDialog(cd_picked, nullptr, g_win, nullptr, false);
}

// the style at scale 1, kept so a scale change starts from it and not from the last one
static ImGuiStyle g_base_style;
static float g_scale = 1.0f;
static int g_full_screen = 0;   // on a handheld the window covers the screen

static void set_scale(float scale)
{
    g_scale = scale < 1.0f && !g_full_screen ? 1.0f : scale;   // a handheld's screen may be smaller than the design
    ImGuiStyle &style = ImGui::GetStyle();
    style = g_base_style;
    style.ScaleAllSizes(g_scale);
    style.FontScaleDpi = g_scale;
}

// the new scale, and the spot each window's focus moves from (Left, Right...) in step with the layout: else the first move after the change starts from where the item was
static void rescale(float scale)
{
    const float was = g_scale;
    set_scale(scale);
    const float ratio = g_scale / was;
    if (ratio == 1.0f) return;
    for (ImGuiWindow *w : ImGui::GetCurrentContext()->Windows)
        for (ImRect &r : w->NavRectRel) {
            r.Min.x *= ratio, r.Min.y *= ratio, r.Max.x *= ratio, r.Max.y *= ratio;
            // what is placed from the right edge (Play) does not move out with the scale: a rectangle left outside the window makes ImGui drop the focus
            const float out = r.Max.x - (w->Size.x - ImGui::GetStyle().WindowPadding.x);
            if (out > 0.0f) r.Min.x -= out, r.Max.x -= out;
        }
}

static float g_display_scale = 1.0f;
static int g_pad_mode = 0;   // a pad button was the last input, until the mouse moves; the size does not change (the design fills the window)

// The window goes no smaller than 640 x 480 at its scale (the pages fit down to it); a screen that cannot hold that gets all of it.
static const float MINIMUM_W = 640.0f, MINIMUM_H = 480.0f;

static void apply_minimum(void)
{
    SDL_Rect area = {};
    int w = (int)(MINIMUM_W * g_scale), h = (int)(MINIMUM_H * g_scale);
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(g_win), &area) && area.w > 0 && area.h > 0) w = SDL_min(w, area.w), h = SDL_min(h, area.h);
    SDL_SetWindowMinimumSize(g_win, w, h);
}

// The window's content scale: what the display asks (150 %) over what SDL already gives the window as pixel density (a Retina Mac's points are scaled by the OS, so 1).
static void apply_display_scale(bool first)
{
    const float density = SDL_GetWindowPixelDensity(g_win);
    const float display = SDL_GetWindowDisplayScale(g_win);
    g_display_scale = density > 0.0f && display > 0.0f ? display / density : 1.0f;
    rescale(g_display_scale);
    if (first && !g_full_screen && g_display_scale > 1.0f) {
        int w = 0, h = 0;
        SDL_GetWindowSize(g_win, &w, &h);
        SDL_SetWindowSize(g_win, (int)(w * g_display_scale), (int)(h * g_display_scale));
    }
    if (!g_full_screen) apply_minimum();
}

// full screen: the whole design grows or shrinks with the screen (the menu and the pages all follow the style's scale)
static void apply_fit(void)
{
    int w = 0, h = 0;
    SDL_GetWindowSize(g_win, &w, &h);
    const float fit = handheld_fit(w, h);
    if (fit != g_scale) rescale(fit);
}

static void set_pad_mode(int on)
{
    if (on == g_pad_mode) return;
    g_pad_mode = on;
}

// the left stick past the dead zone ImGui's navigation uses, so a worn stick's drift does not take the mouse's mode away
static bool left_stick_pushed(const SDL_GamepadAxisEvent &e)
{
    return (e.axis == SDL_GAMEPAD_AXIS_LEFTX || e.axis == SDL_GAMEPAD_AXIS_LEFTY) && SDL_abs(e.value) > 8000;
}
// a whole file's first line, or empty: the firmware's board names (Linux; elsewhere there is no such file)
static void first_line(const char *path, char *out, size_t cap)
{
    out[0] = '\0';
    FILE *f = fopen(path, "r");
    if (f == nullptr) return;
    if (fgets(out, (int)cap, f) != nullptr) out[strcspn(out, "\r\n")] = '\0';
    fclose(f);
}

static bool on_handheld(void)
{
    char vendor[64], product[64];
    first_line("/sys/class/dmi/id/board_vendor", vendor, sizeof vendor);
    first_line("/sys/class/dmi/id/product_name", product, sizeof product);
    SDL_Rect area = {};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area);
    const HandheldFacts facts = { SDL_getenv("TNFS_HANDHELD"), SDL_getenv("RECOMPLAUNCHER_MODE"), SDL_getenv("SteamDeck"), vendor, product, SDL_GetCurrentVideoDriver(), area.w, area.h };
    return handheld_screen(&facts) != 0;
}

int manager_window_full_screen(void) { return g_full_screen; }
int manager_window_pad_mode(void) { return g_pad_mode; }
float manager_window_scale(void) { return g_scale; }

int manager_window_open(const char *title, char *why, size_t why_cap)
{
    g_full_screen = on_handheld();
    g_win = SDL_CreateWindow(title, (int)DESIGN_W, (int)DESIGN_H, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (g_full_screen ? SDL_WINDOW_FULLSCREEN : 0));
    g_ren = g_win != nullptr ? SDL_CreateRenderer(g_win, nullptr) : nullptr;
    if (g_ren == nullptr) {
        snprintf(why, why_cap, "%s", SDL_GetError());
        SDL_DestroyWindow(g_win);
        return 0;
    }
    SDL_SetRenderVSync(g_ren, 1);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;   // a pad hot-plugged after the start is read too (SDL_INIT_GAMEPAD in main)
    ui_theme_apply_brand();
    if (!manager_fonts_load()) {
        snprintf(why, why_cap, "a font did not load");
        return 0;
    }
    g_base_style = ImGui::GetStyle();
    if (g_full_screen) apply_fit();
    else apply_display_scale(true);
    if (!ImGui_ImplSDL3_InitForSDLRenderer(g_win, g_ren) || !ImGui_ImplSDLRenderer3_Init(g_ren)) {
        snprintf(why, why_cap, "ImGui: a backend did not start");
        return 0;
    }
    return 1;
}

void manager_window_close(void)
{
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(g_ren);
    SDL_DestroyWindow(g_win);
}

void manager_window_pick_zip(void)
{
    static const SDL_DialogFileFilter FILTERS[] = { { "Mod (zip)", "zip" } };
    SDL_ShowOpenFileDialog(zip_picked, nullptr, g_win, FILTERS, 1, nullptr, false);
}

void manager_window_pick_picture(void)
{
    static const SDL_DialogFileFilter FILTERS[] = { { "Picture (PNG)", "png" } };
    SDL_ShowOpenFileDialog(zip_picked, nullptr, g_win, FILTERS, 1, nullptr, false);
}

void manager_window_pick_game(void) { SDL_ShowOpenFolderDialog(game_picked, nullptr, g_win, nullptr, false); }   // the folder; the program in it is found after

void manager_window_no_chooser(int data) { (data ? data_picked : cd_picked)(nullptr, nullptr, 0); }

void manager_window_drop(const char *path)
{
    SDL_Event ev = {};
    ev.type = SDL_EVENT_DROP_FILE;
    ev.drop.windowID = SDL_GetWindowID(g_win);
    ev.drop.data = path;
    SDL_PushEvent(&ev);
}

void manager_window_resize(int w, int h) { SDL_SetWindowSize(g_win, w, h); }

void manager_window_size(int *w, int *h) { SDL_GetWindowSize(g_win, w, h); }

SDL_Texture *manager_window_picture(const char *path)
{
    SDL_Surface *const s = SDL_LoadPNG(path);
    SDL_Texture *const t = s != nullptr ? SDL_CreateTextureFromSurface(g_ren, s) : nullptr;
    SDL_DestroySurface(s);
    return t;
}

SDL_Texture *manager_window_background(void)
{
    static const unsigned char PNG[] = {
#include "manager_background.inc"
    };
    SDL_IOStream *const io = SDL_IOFromConstMem(PNG, sizeof PNG);
    SDL_Surface *const s = io != nullptr ? SDL_LoadPNG_IO(io, true) : nullptr;
    SDL_Texture *const t = s != nullptr ? SDL_CreateTextureFromSurface(g_ren, s) : nullptr;
    SDL_DestroySurface(s);
    return t;
}

SDL_Texture *manager_window_rgb(const uint8_t *rgb, int w, int h)
{
    SDL_Surface *const s = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGB24, const_cast<uint8_t *>(rgb), w * 3);
    SDL_Texture *const t = s != nullptr ? SDL_CreateTextureFromSurface(g_ren, s) : nullptr;
    SDL_DestroySurface(s);
    return t;
}

int manager_window_events(Manager *m)
{
    int open = 1;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        ImGui_ImplSDL3_ProcessEvent(&ev);
        if (ev.type == SDL_EVENT_DROP_FILE && ev.drop.data != nullptr && !m->installing && m->relocate != RELOCATE_RUNNING) SDL_strlcpy(m->zip, ev.drop.data, sizeof m->zip);
        if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) set_pad_mode(1);
        if (ev.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && left_stick_pushed(ev.gaxis)) set_pad_mode(1);
        if (ev.type == SDL_EVENT_MOUSE_MOTION || ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) set_pad_mode(0);
        if (ev.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED && !g_full_screen) apply_display_scale(false);
        if (ev.type == SDL_EVENT_QUIT || ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) open = 0;
    }
    if (SDL_GetAtomicInt(&g_picked_ready)) {
        if (!m->installing) SDL_strlcpy(m->zip, g_picked, sizeof m->zip);
        SDL_SetAtomicInt(&g_picked_ready, 0);
    }
    const int none = SDL_SetAtomicInt(&g_no_chooser, 0);
    if (none != 0) SDL_strlcpy(m->message, none == 2 ? NO_DATA_CHOOSER : NO_CD_CHOOSER, sizeof m->message);
    if (SDL_GetAtomicInt(&g_data_ready)) {
        SDL_strlcpy(m->data_picked, g_data, sizeof m->data_picked);
        SDL_SetAtomicInt(&g_data_ready, 0);
    }
    if (SDL_GetAtomicInt(&g_cd_ready)) {
        SDL_strlcpy(m->cd_source, g_cd, sizeof m->cd_source);
        m->message[0] = '\0';
        SDL_SetAtomicInt(&g_cd_ready, 0);
    }
    if (SDL_GetAtomicInt(&g_game_ready)) {
        SDL_strlcpy(m->picked_game, g_game, sizeof m->picked_game);
        SDL_SetAtomicInt(&g_game_ready, 0);
    }
    return open;
}

static int g_fade_on = 0;
static int g_scene = -1;           // the page, assistant step and installing of the last frame; -1 before the first
static Uint64 g_fade_from = 0;     // SDL_GetTicks() when the page changed; 0: no fade running
const Uint64 FADE_MS = 220;        // the old page fading out takes the first half, the new one fading in the second
static SDL_Texture *g_now, *g_old; // the frame drawn last, and the page that is going: render targets, made only while fading is on
static int g_tex_w, g_tex_h;
static int g_fade_alpha = 0;       // the fading picture's opacity on the last frame, 0 when none
static int g_fade_phase = 0;       // 1 the old page fading out, 2 the new one fading in, 0 none

static Uint64 g_fade_steps = 0;    // frames drawn with the fade on, when the clock is stepped (on = 2): a scripted run's frames do not depend on how fast the machine draws them

void manager_window_fade(int on) { g_fade_on = on; }

// the fade's clock: milliseconds. Stepped by 16 per frame in a scripted run (a loaded machine draws a frame in more than the fade's whole 220 ms), else the real one
static Uint64 fade_clock(void) { return g_fade_on == 2 ? g_fade_steps * 16 : SDL_GetTicks(); }
int manager_window_fade_alpha(void) { return g_fade_alpha; }
int manager_window_fade_phase(void) { return g_fade_phase; }

static SDL_Texture *make_target(int w, int h)
{
    SDL_Texture *const t = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
    if (t != nullptr) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}

// before the frame is drawn: on a change of scene (the page, the assistant's step, and the screens that take the window: the copy's progress and its final
// question, the data moving) the picture still in g_now is the old page: kept, and the fade starts. 1 when the frame is to be drawn into g_now.
static int fade_begin(Manager *m)
{
    g_fade_alpha = g_fade_phase = 0;
    if (!g_fade_on) return 0;
    int w = 0, h = 0;
    SDL_GetCurrentRenderOutputSize(g_ren, &w, &h);
    if (g_now == nullptr || w != g_tex_w || h != g_tex_h) {   // first frame, or the window changed size: nothing old to show
        SDL_DestroyTexture(g_now);
        SDL_DestroyTexture(g_old);
        g_now = make_target(w, h);
        g_old = make_target(w, h);
        g_tex_w = w, g_tex_h = h;
        g_fade_from = 0;
        g_scene = -1;
    }
    if (g_now == nullptr || g_old == nullptr) return 0;
    const int scene = (((int)m->page * 64 + m->assist_step * 2 + (m->installing != 0)) * 8 + (int)m->copy.state) * 4 + (int)m->relocate;
    if (g_scene >= 0 && scene != g_scene) {
        SDL_SetRenderTarget(g_ren, g_old);
        SDL_SetRenderScale(g_ren, 1.0f, 1.0f);
        SDL_SetTextureAlphaMod(g_now, 255);
        SDL_RenderTexture(g_ren, g_now, nullptr, nullptr);
        g_fade_from = fade_clock();
    }
    g_scene = scene;
    SDL_SetRenderTarget(g_ren, g_now);
    return 1;
}

// the frame is in g_now: to the window, the old page fading out to black (the first half) or the new one fading in from it
static void fade_present(void)
{
    SDL_SetRenderTarget(g_ren, nullptr);
    SDL_SetRenderScale(g_ren, 1.0f, 1.0f);
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    g_fade_steps++;
    const Uint64 passed = g_fade_from != 0 ? fade_clock() - g_fade_from : FADE_MS;
    if (passed >= FADE_MS) g_fade_from = 0;
    SDL_Texture *show = g_now;
    int alpha = 255;
    if (g_fade_from != 0 && passed < FADE_MS / 2) show = g_old, alpha = (int)(255 - 255 * passed / (FADE_MS / 2)), g_fade_phase = 1;
    else if (g_fade_from != 0) alpha = (int)(255 * (passed - FADE_MS / 2) / (FADE_MS / 2)), g_fade_phase = 2;
    g_fade_alpha = g_fade_from != 0 ? alpha : 0;
    SDL_SetTextureAlphaMod(show, (Uint8)alpha);
    SDL_RenderTexture(g_ren, show, nullptr, nullptr);
    SDL_SetTextureAlphaMod(show, 255);
}

void manager_window_frame(Manager *m)
{
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    if (g_full_screen) apply_fit();
    ImGui::NewFrame();
    manager_ui_frame(m);
    ImGui::Render();
    const int fading = fade_begin(m);
    SDL_SetRenderScale(g_ren, 1.0f, 1.0f);
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    // the window is in points and the picture in pixels (a Retina Mac): the backend does not scale the vertices, SDL does
    SDL_SetRenderScale(g_ren, ImGui::GetIO().DisplayFramebufferScale.x, ImGui::GetIO().DisplayFramebufferScale.y);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), g_ren);
    if (fading) fade_present();
}

void manager_window_present(void) { SDL_RenderPresent(g_ren); }

void manager_window_font_line(char *out, size_t cap) { manager_fonts_report(out, cap); }

SDL_Renderer *manager_window_renderer(void) { return g_ren; }

int manager_window_find(const char *name, float *x, float *y)
{
    float w = 0, h = 0;
    if (!ui_probe_find(name, x, y, &w, &h)) return 0;
    *x += w / 2;
    *y += h / 2;
    return 1;
}

void manager_window_type(const char *text)
{
    SDL_Event ev = {};
    ev.type = SDL_EVENT_TEXT_INPUT;
    ev.text.windowID = SDL_GetWindowID(g_win);
    ev.text.text = text;
    SDL_PushEvent(&ev);
}

void manager_window_mouse(float x, float y, int button)
{
    SDL_Event ev = {};
    if (button == 0) {
        ev.type = SDL_EVENT_MOUSE_MOTION;
        ev.motion.windowID = SDL_GetWindowID(g_win);
        ev.motion.x = x, ev.motion.y = y;
    } else {
        ev.type = button > 0 ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        ev.button.windowID = SDL_GetWindowID(g_win);
        ev.button.button = SDL_BUTTON_LEFT;
        ev.button.down = button > 0;
        ev.button.clicks = 1;
        ev.button.x = x, ev.button.y = y;
    }
    SDL_PushEvent(&ev);
}

int manager_window_key(const char *name, int down)
{
    const SDL_Scancode code = SDL_GetScancodeFromName(name);
    if (code == SDL_SCANCODE_UNKNOWN) return 0;
    SDL_Event ev = {};
    ev.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    ev.key.windowID = SDL_GetWindowID(g_win);
    ev.key.scancode = code;
    ev.key.key = SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false);
    ev.key.down = down != 0;
    SDL_PushEvent(&ev);
    return 1;
}

// the tests' virtual pad: what a real one sends through SDL, so the Manager reads it as it reads a person's
static SDL_Joystick *g_pad = nullptr;

int manager_window_pad_plug(void)
{
    if (g_pad != nullptr) return 1;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");   // the test window is never the one in front
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Test pad";
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    g_pad = id != 0 ? SDL_OpenJoystick(id) : nullptr;
    return g_pad != nullptr;
}

int manager_window_pad_button(const char *name, int down)
{
    static const struct { const char *name; int button; } BUTTONS[] = {
        { "a", SDL_GAMEPAD_BUTTON_SOUTH }, { "b", SDL_GAMEPAD_BUTTON_EAST }, { "start", SDL_GAMEPAD_BUTTON_START },
        { "l1", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER }, { "r1", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER },
        { "up", SDL_GAMEPAD_BUTTON_DPAD_UP }, { "down", SDL_GAMEPAD_BUTTON_DPAD_DOWN },
        { "left", SDL_GAMEPAD_BUTTON_DPAD_LEFT }, { "right", SDL_GAMEPAD_BUTTON_DPAD_RIGHT },
    };
    if (g_pad == nullptr) return 0;
    // the left stick held down: a full push, or the drift of a worn one
    const int push = SDL_strcmp(name, "stick_down") == 0 ? 32767 : SDL_strcmp(name, "stick_drift") == 0 ? 3000 : 0;
    if (push != 0) return SDL_SetJoystickVirtualAxis(g_pad, SDL_GAMEPAD_AXIS_LEFTY, down ? (Sint16)push : 0);
    for (const auto &b : BUTTONS)
        if (SDL_strcmp(b.name, name) == 0) return SDL_SetJoystickVirtualButton(g_pad, b.button, down != 0);
    return 0;
}

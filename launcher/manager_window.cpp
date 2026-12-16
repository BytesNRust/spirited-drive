// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_window.h"

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "ui_probe.h"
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
}

// The window's content scale: what the display asks (150 %) over what SDL already gives the window as pixel density (a Retina Mac's points are scaled by the OS, so 1).
static void apply_display_scale(bool first)
{
    const float density = SDL_GetWindowPixelDensity(g_win);
    const float display = SDL_GetWindowDisplayScale(g_win);
    const float scale = density > 0.0f && display > 0.0f ? display / density : 1.0f;
    manager_fonts_scale(scale);
    if (first && manager_fonts_scale_now() > 1.0f) {
        int w = 0, h = 0;
        SDL_GetWindowSize(g_win, &w, &h);
        SDL_SetWindowSize(g_win, (int)(w * manager_fonts_scale_now()), (int)(h * manager_fonts_scale_now()));
    }
}

int manager_window_open(const char *title, char *why, size_t why_cap)
{
    g_win = SDL_CreateWindow(title, 960, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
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
    ui_theme_apply_manager();
    if (!manager_fonts_load()) {
        snprintf(why, why_cap, "a font did not load");
        return 0;
    }
    apply_display_scale(true);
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

void manager_window_pick_game(void)
{
#ifdef _WIN32
    static const SDL_DialogFileFilter FILTERS[] = { { "Program", "exe" } };
    SDL_ShowOpenFileDialog(game_picked, nullptr, g_win, FILTERS, 1, nullptr, false);
#else
    SDL_ShowOpenFileDialog(game_picked, nullptr, g_win, nullptr, 0, nullptr, false);
#endif
}

void manager_window_drop(const char *path)
{
    SDL_Event ev = {};
    ev.type = SDL_EVENT_DROP_FILE;
    ev.drop.windowID = SDL_GetWindowID(g_win);
    ev.drop.data = path;
    SDL_PushEvent(&ev);
}

SDL_Texture *manager_window_picture(const char *path)
{
    SDL_Surface *const s = SDL_LoadPNG(path);
    SDL_Texture *const t = s != nullptr ? SDL_CreateTextureFromSurface(g_ren, s) : nullptr;
    SDL_DestroySurface(s);
    return t;
}

static SDL_Texture *texture_from_png(const unsigned char *png, size_t size)
{
    SDL_IOStream *const io = SDL_IOFromConstMem(png, size);
    SDL_Surface *const s = io != nullptr ? SDL_LoadPNG_IO(io, true) : nullptr;
    SDL_Texture *const t = s != nullptr ? SDL_CreateTextureFromSurface(g_ren, s) : nullptr;
    SDL_DestroySurface(s);
    return t;
}

SDL_Texture *manager_window_icon(void)
{
    static const unsigned char PNG[] = {
#include "manager_icon.inc"
    };
    return texture_from_png(PNG, sizeof PNG);
}

SDL_Texture *manager_window_logo(void)
{
    static const unsigned char PNG[] = {
#include "manager_logo.inc"
    };
    return texture_from_png(PNG, sizeof PNG);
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
        if (ev.type == SDL_EVENT_DROP_FILE && ev.drop.data != nullptr && !m->installing) SDL_strlcpy(m->zip, ev.drop.data, sizeof m->zip);
        if (ev.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) apply_display_scale(false);
        if (ev.type == SDL_EVENT_QUIT || ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) open = 0;
    }
    if (SDL_GetAtomicInt(&g_picked_ready)) {
        if (!m->installing) SDL_strlcpy(m->zip, g_picked, sizeof m->zip);
        SDL_SetAtomicInt(&g_picked_ready, 0);
    }
    if (SDL_GetAtomicInt(&g_game_ready)) {
        SDL_strlcpy(m->picked_game, g_game, sizeof m->picked_game);
        SDL_SetAtomicInt(&g_game_ready, 0);
    }
    return open;
}

void manager_window_frame(Manager *m)
{
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    manager_ui_frame(m);
    ImGui::Render();
    SDL_SetRenderScale(g_ren, 1.0f, 1.0f);
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    // the window is in points and the picture in pixels (a Retina Mac): the backend does not scale the vertices, SDL does
    SDL_SetRenderScale(g_ren, ImGui::GetIO().DisplayFramebufferScale.x, ImGui::GetIO().DisplayFramebufferScale.y);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), g_ren);
}

void manager_window_present(void) { SDL_RenderPresent(g_ren); }

void manager_window_font_line(char *out, size_t cap)
{
    manager_fonts_report(out, (int)cap);
    const ImGuiConfigFlags nav = ImGui::GetIO().ConfigFlags;
    const size_t used = SDL_strlen(out);
    if (used < cap) SDL_snprintf(out + used, cap - used, " nav %s%s", (nav & ImGuiConfigFlags_NavEnableKeyboard) != 0 ? "keyboard" : "", (nav & ImGuiConfigFlags_NavEnableGamepad) != 0 ? "+gamepad" : "");
}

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

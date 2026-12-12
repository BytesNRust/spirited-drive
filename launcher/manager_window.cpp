// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_window.h"

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "ui_probe.h"
#include "ui_theme.h"

#include <stdio.h>

namespace {
SDL_Window *g_win;
SDL_Renderer *g_ren;
}

int manager_window_open(const char *title, char *why, size_t why_cap)
{
    g_win = SDL_CreateWindow(title, 960, 640, SDL_WINDOW_RESIZABLE);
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
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ui_theme_apply();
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

int manager_window_events(void)
{
    int open = 1;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        ImGui_ImplSDL3_ProcessEvent(&ev);
        if (ev.type == SDL_EVENT_QUIT || ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) open = 0;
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
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), g_ren);
}

void manager_window_present(void) { SDL_RenderPresent(g_ren); }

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

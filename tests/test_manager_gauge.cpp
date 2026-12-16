// SPDX-License-Identifier: GPL-3.0-or-later
// The Manager's progress screen (launcher/manager_gauge.h), drawn by SDL's software renderer into a surface the test reads: the rev counter fills to
// the fraction, the texts follow their values, and a click on CANCEL is told once. No window.
#include "manager_fonts.h"
#include "manager_gauge.h"

#include "imgui.h"
#include "imgui_impl_sdlrenderer3.h"
#include "ui_probe.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {
const int W = 960, H = 640;
SDL_Surface *g_screen;
SDL_Renderer *g_ren;
SDL_Texture *g_art;
int g_failed;

void check(bool ok, const char *what)
{
    if (ok) return;
    printf("FAILED: %s\n", what);
    g_failed++;
}

int frame(float fraction, const char *file, long done, long total)
{
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui::NewFrame();
    const int pressed = manager_gauge_draw(g_art, fraction, file, done, total);
    ImGui::Render();
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), g_ren);
    SDL_RenderPresent(g_ren);
    return pressed;
}

// the screen's picture once it is settled
SDL_Surface *shot(float fraction, const char *file, long done, long total)
{
    frame(fraction, file, done, total);
    frame(fraction, file, done, total);
    return SDL_DuplicateSurface(g_screen);
}

bool same(SDL_Surface *a, SDL_Surface *b, int x0, int y0, int x1, int y1)
{
    for (int y = y0; y < y1; y++)
        if (memcmp(static_cast<const char *>(a->pixels) + y * a->pitch + x0 * 4, static_cast<const char *>(b->pixels) + y * b->pitch + x0 * 4,
                   static_cast<size_t>(x1 - x0) * 4) != 0)
            return false;
    return true;
}

// a point inside the counter's filling at `t` of its sweep: clear of the needle's hub and the numbers
void sweep_point(float t, int *x, int *y)
{
    const float a = (145.0f + 240.0f * t) * 3.14159265f / 180.0f;
    *x = 465 + static_cast<int>(lroundf(cosf(a) * 154.0f));
    *y = 345 + static_cast<int>(lroundf(sinf(a) * 154.0f));
}

bool same_at(SDL_Surface *a, SDL_Surface *b, float t)
{
    int x = 0, y = 0;
    sweep_point(t, &x, &y);
    return same(a, b, x - 2, y - 2, x + 3, y + 3);
}

// the colour of the screen at x, y
void colour_at(SDL_Surface *s, int x, int y, Uint8 *r, Uint8 *g, Uint8 *b)
{
    Uint8 a = 0;
    SDL_ReadSurfacePixel(s, x, y, r, g, b, &a);
}

void art_shown()
{
    SDL_Surface *const s = shot(0.0f, "", 0, 371);
    Uint8 r = 0, g = 0, b = 0;
    colour_at(s, 300, 85, &r, &g, &b);
    check(r > 200 && g > 180 && b > 150, "the art's header rule (cream) is on the screen");
    SDL_DestroySurface(s);
}

void cancel_at_rest()
{
    SDL_Surface *const s = shot(0.0f, "", 0, 371);
    bool yellow = false;
    for (int y = 570; y < 602; y++)
        for (int x = 840; x < 940; x++) {
            Uint8 r = 0, g = 0, b = 0;
            colour_at(s, x, y, &r, &g, &b);
            yellow = yellow || (r > 220 && g > 190 && b < 80);
        }
    check(!yellow, "CANCEL is not lit before the pointer or the keys reach it");
    SDL_DestroySurface(s);
}

void counter_fills()
{
    SDL_Surface *const none = shot(0.0f, "", 0, 371), *const half = shot(0.5f, "", 0, 371), *const full = shot(1.0f, "", 0, 371);
    check(!same_at(none, half, 0.25f), "half way, a quarter of the sweep is filled");
    check(same_at(none, half, 0.75f), "half way, three quarters of the sweep are not filled");
    check(!same_at(none, full, 0.75f), "full, three quarters of the sweep are filled");
    check(!same(none, full, 425, 420, 505, 470), "the percentage under the hub follows the fraction");
    SDL_Surface *const below = shot(-3.0f, "", 0, 371), *const above = shot(7.0f, "", 0, 371);
    check(same(below, none, 0, 0, W, H), "a fraction under 0 draws as 0");
    check(same(above, full, 0, 0, W, H), "a fraction over 1 draws as 1");
    SDL_DestroySurface(none), SDL_DestroySurface(half), SDL_DestroySurface(full), SDL_DestroySurface(below), SDL_DestroySurface(above);
}

void bottom_texts()
{
    SDL_Surface *const short_name = shot(0.5f, "A.QFS", 1, 371), *const other_mb = shot(0.5f, "A.QFS", 212, 371);
    SDL_Surface *const long_name = shot(0.5f, "FRONTEND/SHOW/A_VERY_LONG_FOLDER_NAME/AND_ANOTHER_ONE_INSIDE_IT/AND_A_THIRD_ONE_WITH_THE_SAME/"
                                              "LENGTH_AS_THE_OTHERS/CARS_OF_THE_SHOWROOM_WITH_A_NAME_THAT_NEVER_ENDS.QFS", 1, 371);
    check(!same(short_name, other_mb, 0, 580, 500, 620), "the megabytes done are written");
    check(!same(short_name, long_name, 0, 580, 500, 620), "the file's name is written");
    check(same(short_name, long_name, 820, 560, W, H), "a long name stops before CANCEL");
    SDL_DestroySurface(short_name), SDL_DestroySurface(other_mb), SDL_DestroySurface(long_name);
}

void cancel()
{
    ImGuiIO &io = ImGui::GetIO();
    check(frame(0.5f, "A.QFS", 1, 371) == 0, "no click, no cancel");
    float x = 0, y = 0, w = 0, h = 0;
    if (!ui_probe_find("gauge_cancel", &x, &y, &w, &h)) {
        check(false, "CANCEL is drawn");
        return;
    }
    check(x + w <= W && y + h <= H && y > 550, "CANCEL is in the bottom panel");
    int pressed = 0;
    io.AddMousePosEvent(x + w / 2, y + h / 2);
    pressed += frame(0.5f, "A.QFS", 1, 371);
    io.AddMouseButtonEvent(0, true);
    pressed += frame(0.5f, "A.QFS", 1, 371);
    io.AddMouseButtonEvent(0, false);
    pressed += frame(0.5f, "A.QFS", 1, 371);
    pressed += frame(0.5f, "A.QFS", 1, 371);
    check(pressed == 1, "a click on CANCEL is told once");
}
}

int main(void)
{
    if (!SDL_Init(0)) return 1;
    g_screen = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_ARGB8888);
    g_ren = g_screen != nullptr ? SDL_CreateSoftwareRenderer(g_screen) : nullptr;
    if (g_ren == nullptr) {
        printf("no renderer: %s\n", SDL_GetError());
        return 1;
    }
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(W, H);
    io.DeltaTime = 1.0f / 60.0f;
    if (!manager_fonts_load() || !ImGui_ImplSDLRenderer3_Init(g_ren)) return 1;
    g_art = manager_gauge_art(g_ren);
    check(g_art != nullptr, "the art is in the program");
    art_shown();
    cancel_at_rest();
    counter_fills();
    bottom_texts();
    cancel();
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyTexture(g_art);
    SDL_DestroyRenderer(g_ren);
    SDL_DestroySurface(g_screen);
    SDL_Quit();
    if (g_failed == 0) printf("manager_gauge: ok\n");
    return g_failed == 0 ? 0 : 1;
}

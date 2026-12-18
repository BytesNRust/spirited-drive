// SPDX-License-Identifier: GPL-3.0-or-later
// The layout is in the art's own points (960 x 640, tools/manager_art.py), scaled whole to the window and centred in it.
#include "highlight_sound.h"
#include "manager_gauge.h"

#include "imgui.h"
#include "manager_draw.h"
#include "manager_fonts.h"
#include "path_elide.h"
#include "ui_probe.h"

#include <math.h>
#include <stdio.h>

namespace {
const float ART_W = 960.0f, ART_H = 640.0f;
const float LEFT = 16.0f, PANEL_TOP = 548.0f;
// the rev counter of the art and its sweep (turned 5 degrees to the left); the filling stays inside its ticks
const float HUB_X = 465.0f, HUB_Y = 345.0f, FILL_R = 204.7f, FIRST_DEG = 145.0f, SWEEP_DEG = 240.0f, TO_RAD = 3.14159265f / 180.0f;
const int STEPS = 120;
const ImU32 CREAM = IM_COL32(0xE8, 0xD0, 0xB0, 255), BLACK = IM_COL32(0, 0, 0, 255);
const ImU32 YELLOW = IM_COL32(0xFF, 0xE2, 0x58, 255);

// cream up to the middle of the counter, then orange to red, see-through: the numbers read under it
ImU32 fill_colour(float t)
{
    static const struct { float at, r, g, b; } STOPS[] = {
        { 0.0f, 0xF4, 0xDC, 0xC0 }, { 0.42f, 0xF4, 0xDC, 0xC0 }, { 0.62f, 0xF0, 0xA8, 0x10 }, { 1.0f, 0xD8, 0x48, 0x00 } };
    int i = 0;
    while (i < 2 && t > STOPS[i + 1].at) i++;
    const float k = SDL_clamp((t - STOPS[i].at) / (STOPS[i + 1].at - STOPS[i].at), 0.0f, 1.0f);
    return IM_COL32(static_cast<int>(STOPS[i].r + (STOPS[i + 1].r - STOPS[i].r) * k), static_cast<int>(STOPS[i].g + (STOPS[i + 1].g - STOPS[i].g) * k),
                    static_cast<int>(STOPS[i].b + (STOPS[i + 1].b - STOPS[i].b) * k), 140);
}

struct Screen {
    ImDrawList *d;
    ImVec2 at;   // the art's corner in the window
    float s;     // window pixels per point of the art

    ImVec2 to(float x, float y) const { return ImVec2(at.x + x * s, at.y + y * s); }
    float width(ImFont *font, float size, const char *text) const { return font->CalcTextSizeA(size * s, 1e6f, 0.0f, text).x / s; }
    // `text` with its top left corner at x, y, over a black shadow
    void write(ImFont *font, float size, float x, float y, const char *text, ImU32 colour = CREAM) const
    {
        d->AddText(font, size * s, to(x + shadow_of(size), y + shadow_of(size)), BLACK, text);
        d->AddText(font, size * s, to(x, y), colour, text);
    }
};

// The art in tiles: SDL's software renderer (a machine with no GPU) draws nothing of a textured triangle as large as the window.
void picture(const Screen &sc, SDL_Texture *art)
{
    const int cols = 4, rows = 4;
    for (int y = 0; y < rows; y++)
        for (int x = 0; x < cols; x++) {
            const ImVec2 a(static_cast<float>(x) / cols, static_cast<float>(y) / rows), b(static_cast<float>(x + 1) / cols, static_cast<float>(y + 1) / rows);
            sc.d->AddImage(reinterpret_cast<ImTextureID>(art), sc.to(ART_W * a.x, ART_H * a.y), sc.to(ART_W * b.x, ART_H * b.y), a, b);
        }
}

void filling(const Screen &sc, float fraction)
{
    const int n = static_cast<int>(ceilf(STEPS * fraction));
    if (n <= 0) return;
    const ImVec2 white = ImGui::GetFontTexUvWhitePixel(), hub = sc.to(HUB_X, HUB_Y);
    sc.d->PrimReserve(n * 3, n * 3);
    for (int i = 0; i < n; i++) {
        const float t0 = fraction * static_cast<float>(i) / n, t1 = fraction * static_cast<float>(i + 1) / n;
        const float a0 = (FIRST_DEG + SWEEP_DEG * t0) * TO_RAD, a1 = (FIRST_DEG + SWEEP_DEG * t1) * TO_RAD;
        const ImU32 colour = fill_colour((t0 + t1) * 0.5f);
        const ImVec2 p[3] = { hub, sc.to(HUB_X + cosf(a0) * FILL_R, HUB_Y + sinf(a0) * FILL_R), sc.to(HUB_X + cosf(a1) * FILL_R, HUB_Y + sinf(a1) * FILL_R) };
        for (const ImVec2 &v : p) {
            sc.d->PrimWriteIdx(static_cast<ImDrawIdx>(sc.d->_VtxCurrentIdx));
            sc.d->PrimWriteVtx(v, white, colour);
        }
    }
}

// the file being copied, its start and end kept when it is too long for `room` points
void file_name(ImFont *font, const Screen &sc, const char *file, float room, char *out, size_t cap)
{
    int max = static_cast<int>(SDL_strlen(file));
    SDL_strlcpy(out, file, cap);
    while (max > PATH_ELIDE_LEAST && sc.width(font, UI_FONT_BODY, out) > room) path_elide(file, --max, out, cap);
}

bool cancel_button(const Screen &sc)
{
    ImFont *const display = manager_font_display();
    const float size = 24.0f, w = sc.width(display, size, "CANCEL"), x = 936.0f - w, y = 586.0f - size / 2;
    ImGui::SetCursorScreenPos(sc.to(x - 8.0f, y - 6.0f));
    const bool pressed = ImGui::InvisibleButton("gauge_cancel", ImVec2((w + 16.0f) * sc.s, (size + 12.0f) * sc.s), ImGuiButtonFlags_EnableNav);
    ui_probe("gauge_cancel");
    const bool lit = ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
    if (lit) highlight_sound_lit("cancel");
    sc.write(display, size, x, y, "CANCEL", lit ? YELLOW : CREAM);
    return pressed;
}
}

SDL_Texture *manager_gauge_art(SDL_Renderer *renderer)
{
    static const unsigned char PNG[] = {
#include "manager_dashboard.inc"
    };
    SDL_IOStream *const io = SDL_IOFromConstMem(PNG, sizeof PNG);
    SDL_Surface *const s = io != nullptr ? SDL_LoadPNG_IO(io, true) : nullptr;
    SDL_Texture *const t = s != nullptr ? SDL_CreateTextureFromSurface(renderer, s) : nullptr;
    SDL_DestroySurface(s);
    return t;
}

int manager_gauge_draw(SDL_Texture *art, float fraction, const char *file, long done_mb, long total_mb)
{
    const float f = fraction > 0.0f ? SDL_min(fraction, 1.0f) : 0.0f;   // not a number draws as 0 too
    const ImGuiViewport *const view = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(view->WorkPos);
    ImGui::SetNextWindowSize(view->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##gauge", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                                     | ImGuiWindowFlags_NoBackground);
    Screen sc;
    sc.d = ImGui::GetWindowDrawList();
    sc.s = SDL_min(view->WorkSize.x / ART_W, view->WorkSize.y / ART_H);
    sc.at = ImVec2(view->WorkPos.x + (view->WorkSize.x - ART_W * sc.s) * 0.5f, view->WorkPos.y + (view->WorkSize.y - ART_H * sc.s) * 0.5f);
    const ImVec2 end(view->WorkPos.x + view->WorkSize.x, view->WorkPos.y + view->WorkSize.y);
    sc.d->AddRectFilled(view->WorkPos, end, IM_COL32(0x30, 0, 0, 255));
    if (art != nullptr) picture(sc, art);
    filling(sc, f);

    // the bottom panel, over the whole width
    sc.d->AddRectFilled(ImVec2(view->WorkPos.x, sc.to(0.0f, PANEL_TOP).y), end, IM_COL32(0x18, 0, 0, 150));
    sc.d->AddRectFilled(ImVec2(view->WorkPos.x, sc.to(0.0f, PANEL_TOP).y), ImVec2(end.x, sc.to(0.0f, PANEL_TOP + 2.0f).y), BLACK);

    ImFont *const display = manager_font_display(), *const body = ImGui::GetFont();
    sc.write(display, 64.0f, LEFT - 3.0f, 93.0f, "SETUP");   // the size, colour and place of every page title
    char line[256];
    snprintf(line, sizeof line, "%d%%", static_cast<int>(f * 100.0f + 0.001f));
    ImFontBaked *const big = display->GetFontBaked(40.0f * sc.s);
    sc.write(display, 40.0f, HUB_X - sc.width(display, 40.0f, line) * 0.5f, 458.0f - big->Ascent / sc.s, line);
    sc.write(display, 24.0f, LEFT, 562.0f, "COPYING CD DATA");
    char megabytes[48];
    snprintf(megabytes, sizeof megabytes, "%ld / %ld MB", done_mb, total_mb);
    // CANCEL starts left of 800: the name leaves room for the megabytes before it
    file_name(body, sc, file, 800.0f - LEFT - 24.0f - 24.0f - sc.width(body, UI_FONT_BODY, megabytes), line, sizeof line);
    sc.write(body, UI_FONT_BODY, LEFT, 596.0f, line);
    sc.write(body, UI_FONT_BODY, LEFT + (line[0] != '\0' ? sc.width(body, UI_FONT_BODY, line) + 24.0f : 0.0f), 596.0f, megabytes);
    const bool pressed = cancel_button(sc);

    ImGui::End();
    ImGui::PopStyleVar(2);
    return pressed ? 1 : 0;
}

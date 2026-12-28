/* The wide dashboard picture's wipers: the window where each blade is placed with three clicks on the picture (pivot, tip at rest, tip at the top). */
#include "panels.h"

#include "app.h"
#include "app_wide_dash.h"
#include "help_marker.h"
#include "imgui.h"
#include "ui_probe.h"

extern "C" {
#include "formats/png.h"
#include "studio/fsio.h"
#include "studio/wide_dash_kit.h"
}

#include <SDL3/SDL.h>
#include <stdlib.h>

namespace {

SDL_Texture *g_picture;
unsigned g_changes;

ImVec2 on_screen(ImVec2 at, float scale, float x, float y) { return ImVec2(at.x + x * scale, at.y + y * scale); }

void dot(ImDrawList *draw, ImVec2 at, ImU32 colour)
{
    const float r = ImGui::GetFontSize() * 0.3f;
    draw->AddCircleFilled(at, r, colour);
    draw->AddCircle(at, r, IM_COL32(0, 0, 0, 255));
}

void canvas(App *a)
{
    const float room = ImGui::GetContentRegionAvail().x;
    const ImVec2 at = ImGui::GetCursorScreenPos(), size(room, room * 576.0f / 1344.0f);
    const float scale = room / 1344.0f;
    ImGui::InvisibleButton("wipers_canvas", size);
    ui_probe("wipers_canvas");
    if (ImGui::IsItemClicked()) {
        const ImVec2 m = ImGui::GetIO().MousePos;
        app_wide_wipers_click(a, (m.x - at.x) / scale, (m.y - at.y) / scale);
    }
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 end(at.x + size.x, at.y + size.y);
    draw->AddRectFilled(at, end, IM_COL32(90, 130, 170, 255));   // what the road shows through
    if (g_picture != nullptr) draw->AddImage(reinterpret_cast<ImTextureID>(g_picture), at, end);
    static const ImU32 COLOUR[WIPER_LINES] = { IM_COL32(255, 220, 0, 255), IM_COL32(255, 90, 90, 255) };
    for (int i = 0; i < a->wipers.count; i++) {
        const WiperPoints &p = a->wipers.p[i];
        const ImVec2 pivot = on_screen(at, scale, p.px, p.py), rest = on_screen(at, scale, p.rx, p.ry), top = on_screen(at, scale, p.tx, p.ty);
        draw->AddLine(pivot, rest, COLOUR[i], 2.0f);
        draw->AddLine(pivot, top, COLOUR[i], 1.0f);
        dot(draw, pivot, COLOUR[i]), dot(draw, rest, COLOUR[i]), dot(draw, top, COLOUR[i]);
    }
    for (int i = 0; i < a->wipers.clicks; i++)
        dot(draw, on_screen(at, scale, a->wipers.next[2 * i], a->wipers.next[2 * i + 1]), IM_COL32(255, 255, 255, 255));
}

}   // namespace

void wide_wipers_textures(SDL_Renderer *ren, App *a)
{
    if (!a->wipers.open || a->wipers.changes == g_changes) return;
    g_changes = a->wipers.changes;
    if (g_picture != nullptr) SDL_DestroyTexture(g_picture);
    g_picture = nullptr;
    char path[APP_PATH + 64];
    if (!wide_dash_kit_picture(a->dir, path, sizeof path)) return;
    size_t len = 0;
    ExchangeError err = {};
    uint8_t *file = fsio_read_file(path, &len, &err);
    PngImage img;
    if (file != nullptr && png_read(file, len, &img) == PNG_OK) {
        if (!img.indexed && img.width <= 4096 && img.height <= 4096) {
            const int w = static_cast<int>(img.width), h = static_cast<int>(img.height);
            g_picture = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
            if (g_picture != nullptr) {
                SDL_UpdateTexture(g_picture, nullptr, img.pixels, 4 * w);
                SDL_SetTextureBlendMode(g_picture, SDL_BLENDMODE_BLEND);
            }
        }
        png_free(img.pixels);
    }
    free(file);
}

void wide_wipers_window(App *a)
{
    if (!a->wipers.open) return;
    const ImGuiViewport *view = ImGui::GetMainViewport();
    const float wide = view->WorkSize.x * 0.7f;
    ImGui::SetNextWindowSize(ImVec2(wide, wide * 576.0f / 1344.0f + ImGui::GetFontSize() * 7), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(view->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    bool open = true;
    if (ImGui::Begin("Wipers###WideWipers", &open, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings)) {
        static const char *const NEXT[] = { "pivot", "tip at rest", "tip at the top" };
        ImGui::AlignTextToFramePadding();
        if (a->wipers.count < WIPER_LINES) ImGui::Text("Blade %d: click the %s", a->wipers.count + 1, NEXT[a->wipers.clicks]);
        else ImGui::TextUnformatted("Two blades placed");
        ImGui::SameLine();
        help_marker("Three clicks place a blade: its pivot, its tip at rest and its tip at the top of the sweep. One or two blades. The arm drawn is "
                    "<CAR>_wiper_side.png (and _wiper_top.png) beside the wide picture you choose. Try it with Drive in the dash and rain.");
        ImGui::SameLine();
        if (ImGui::SmallButton("Clear")) app_wide_wipers_clear(a);
        ui_probe("wipers_clear");
        if (!a->wipers.drawing) ImGui::TextDisabled("No wiper drawing: the game keeps its own wipers");
        canvas(a);
        ImGui::TextWrapped("%s", a->status);
    }
    ImGui::End();
    if (!open) a->wipers.open = 0;
}

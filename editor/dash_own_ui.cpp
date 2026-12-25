/* The car page's own dashboard: its section, and the window where the dials, wheel and mirror are placed on the picture. */
#include "panels.h"

#include "app.h"
#include "app_dash_own.h"
#include "help_marker.h"
#include "imgui.h"
#include "ui_probe.h"

extern "C" {
#include "formats/png.h"
#include "studio/fsio.h"
}

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>

namespace {

SDL_Texture *g_tex[2];
int g_w[2], g_h[2];
unsigned g_changes;

void texture_read(SDL_Renderer *ren, const App *a, int which)
{
    if (g_tex[which] != nullptr) SDL_DestroyTexture(g_tex[which]);
    g_tex[which] = nullptr;
    g_w[which] = g_h[which] = 0;
    char path[APP_PATH + 64];
    app_dash_own_path(a, which, path, sizeof path);
    size_t len = 0;
    ExchangeError err = {};
    uint8_t *file = fsio_read_file(path, &len, &err);
    PngImage img;
    if (file != nullptr && png_read(file, len, &img) == PNG_OK) {
        if (!img.indexed && img.width <= 4096 && img.height <= 4096) {
            g_w[which] = static_cast<int>(img.width), g_h[which] = static_cast<int>(img.height);
            g_tex[which] = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, g_w[which], g_h[which]);
            if (g_tex[which] != nullptr) {
                SDL_UpdateTexture(g_tex[which], nullptr, img.pixels, 4 * g_w[which]);
                SDL_SetTextureBlendMode(g_tex[which], SDL_BLENDMODE_BLEND);
            }
        }
        png_free(img.pixels);
    }
    free(file);
}

struct Canvas {
    ImVec2 at;
    float scale;   // screen pixels per picture pixel
};

ImVec2 on_screen(const Canvas &c, const int *p) { return ImVec2(c.at.x + p[0] * c.scale, c.at.y + p[1] * c.scale); }

int within(float v, int most) { return v < 0 ? 0 : v > static_cast<float>(most) ? most : static_cast<int>(v + 0.5f); }

// a point of the picture to drag; true when it was let go after moving
bool handle(const Canvas &c, const char *name, int *p, ImU32 colour, const char *label)
{
    const float r = ImGui::GetFontSize() * 0.55f;
    const ImVec2 at = on_screen(c, p);
    ImGui::SetCursorScreenPos(ImVec2(at.x - r, at.y - r));
    ImGui::InvisibleButton(name, ImVec2(2 * r, 2 * r));
    ui_probe(name);
    static float x, y;   // where the drag has the point, unrounded
    if (ImGui::IsItemActivated()) x = static_cast<float>(p[0]), y = static_cast<float>(p[1]);
    if (ImGui::IsItemActive()) {
        const ImVec2 by = ImGui::GetIO().MouseDelta;
        x += by.x / c.scale, y += by.y / c.scale;
        p[0] = within(x, 639), p[1] = within(y, 479);
    }
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 now = on_screen(c, p);
    draw->AddCircleFilled(now, r * 0.6f, colour);
    draw->AddCircle(now, r * 0.6f, IM_COL32(0, 0, 0, 255));
    if (ImGui::IsItemHovered() || ImGui::IsItemActive()) ImGui::SetTooltip("%s", label);
    return ImGui::IsItemDeactivated();
}

bool dial(const Canvas &c, const char *which, int *p, ImU32 colour)
{
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddLine(on_screen(c, p), on_screen(c, p + 2), colour, 2.0f);
    draw->AddLine(on_screen(c, p), on_screen(c, p + 4), colour, 1.0f);
    static const char *const PART[] = { "centre", "zero", "max" };
    static const char *const SAYS[] = { "the needle's centre", "the painted 0", "the painted last mark" };
    bool moved = false;
    for (int i = 0; i < 3; i++) {
        char name[32], label[64];
        snprintf(name, sizeof name, "own_%s_%s", which, PART[i]);
        snprintf(label, sizeof label, "%s: %s", which, SAYS[i]);
        moved |= handle(c, name, p + 2 * i, colour, label);
    }
    return moved;
}

bool canvas(App *a)
{
    DashPoints &p = a->dash_own.p;
    const float room = ImGui::GetContentRegionAvail().x;
    const float w = room < 200.0f ? 200.0f : room;
    const Canvas c = { ImGui::GetCursorScreenPos(), w / 640.0f };
    const ImVec2 size(w, 480.0f * c.scale), end(c.at.x + size.x, c.at.y + size.y);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(c.at, end, IM_COL32(90, 130, 170, 255));   // what the road shows through
    if (g_tex[DASH_OWN_SCREEN] != nullptr) draw->AddImage(reinterpret_cast<ImTextureID>(g_tex[DASH_OWN_SCREEN]), c.at, end);
    if (g_tex[DASH_OWN_WHEEL] != nullptr) {
        const ImVec2 hub = on_screen(c, p.wheel);
        const float hw = g_w[DASH_OWN_WHEEL] * c.scale * 0.5f, hh = g_h[DASH_OWN_WHEEL] * c.scale * 0.5f;
        draw->PushClipRect(c.at, end, true);
        draw->AddImage(reinterpret_cast<ImTextureID>(g_tex[DASH_OWN_WHEEL]), ImVec2(hub.x - hw, hub.y - hh), ImVec2(hub.x + hw, hub.y + hh));
        draw->PopClipRect();
    }
    bool moved = dial(c, "speed", p.speedo, IM_COL32(255, 220, 0, 255));
    moved |= dial(c, "tach", p.tach, IM_COL32(255, 90, 90, 255));
    moved |= handle(c, "own_wheel", p.wheel, IM_COL32(80, 255, 80, 255), "the middle of the wheel");
    if (p.has_mirror) {
        draw->AddRect(on_screen(c, p.mirror), on_screen(c, p.mirror + 2), IM_COL32(255, 255, 255, 255));
        moved |= handle(c, "own_mirror_a", p.mirror, IM_COL32(255, 255, 255, 255), "the mirror's top left corner");
        moved |= handle(c, "own_mirror_b", p.mirror + 2, IM_COL32(255, 255, 255, 255), "the mirror's bottom right corner");
    }
    ImGui::SetCursorScreenPos(c.at);
    ImGui::Dummy(size);
    return moved;
}

bool values(App *a)
{
    DashPoints &p = a->dash_own.p;
    bool changed = false;
    ImGui::PushItemWidth(ImGui::GetFontSize() * 7);
    ImGui::InputInt("Speed at the last mark", &p.speed, 10, 20);
    changed |= ImGui::IsItemDeactivatedAfterEdit();
    ImGui::SameLine();
    if (ImGui::Combo("##unit", &p.kmh, "mph\0km/h\0")) changed = true;
    ImGui::InputInt("Rpm at the last mark", &p.rpm, 500, 1000);
    changed |= ImGui::IsItemDeactivatedAfterEdit();
    ImGui::PopItemWidth();
    if (p.speed < 10) p.speed = 10;
    if (p.rpm < 1000) p.rpm = 1000;
    bool mirror = p.has_mirror != 0, lever = p.donor_lever != 0;
    if (ImGui::Checkbox("Own mirror box", &mirror)) p.has_mirror = mirror, changed = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Gear lever of the donor car", &lever)) p.donor_lever = lever, changed = true;
    return changed;
}

}   // namespace

void dash_own_textures(SDL_Renderer *ren, App *a)
{
    if (!a->dash_own.open || a->dash_own.changes == g_changes) return;
    g_changes = a->dash_own.changes;
    texture_read(ren, a, DASH_OWN_SCREEN);
    texture_read(ren, a, DASH_OWN_WHEEL);
}

void dash_own_section(App *a)
{
    app_dash_own_refresh(a);
    ImGui::PushID("dash_own");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Your own dashboard");
    ImGui::SameLine();
    help_marker("Optional. A dashboard drawn by you: a 640 x 480 picture, see-through where the road shows (RGBA), and a picture of the steering "
                "wheel. Choose both, then Place points... to put the dials, wheel and mirror on it and Make dashboard.");
    ImGui::Separator();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", a->dash_own.has[DASH_OWN_SCREEN] ? "Dashboard picture" : "No dashboard picture");
    ImGui::SameLine();
    if (ImGui::SmallButton("Choose...##screen")) a->dash_own.dialog = 1 + DASH_OWN_SCREEN;
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", a->dash_own.has[DASH_OWN_WHEEL] ? "Wheel picture" : "No wheel picture");
    ImGui::SameLine();
    if (ImGui::SmallButton("Choose...##wheel")) a->dash_own.dialog = 1 + DASH_OWN_WHEEL;
    if (ImGui::SmallButton("Place points...")) a->dash_own.open = 1, a->dash_own.changes++;
    ui_probe("own_points");
    ImGui::PopID();
}

void dash_own_window(App *a)
{
    if (!a->dash_own.open) return;
    const ImGuiViewport *view = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(view->WorkSize.x * 0.6f, view->WorkSize.x * 0.6f * 0.75f + ImGui::GetFontSize() * 12), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(view->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    bool open = true;
    if (ImGui::Begin("Your own dashboard###DashOwn", &open, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextWrapped("Drag the dots. Yellow: speedometer, red: tachometer (needle's centre, painted 0, last mark). Green: the wheel's middle. "
                           "White: the mirror's corners.");
        bool changed = canvas(a);
        changed |= values(a);
        if (changed) app_dash_own_save(a);
        ImGui::BeginDisabled(!a->dash_own.has[DASH_OWN_SCREEN] || !a->dash_own.has[DASH_OWN_WHEEL]);
        if (ImGui::Button("Make dashboard")) app_dash_own_make(a, 0);
        ui_probe("own_make");
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextWrapped("%s", a->status);
        if (a->dash_own.ask && !ImGui::IsPopupOpen("Replace the dashboard?")) ImGui::OpenPopup("Replace the dashboard?");
        if (ImGui::BeginPopupModal("Replace the dashboard?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
            ImGui::TextUnformatted("The car already has a dashboard of its own. Make replaces it.");
            if (ImGui::Button("Replace")) app_dash_own_make(a, 1), ImGui::CloseCurrentPopup();
            ui_probe("own_replace");
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) a->dash_own.ask = 0, ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }
    ImGui::End();
    if (!open) a->dash_own.open = a->dash_own.ask = 0;
}

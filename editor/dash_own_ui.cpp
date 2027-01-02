/* The car page's own dashboard: its section, and the window where the dials, wheel and mirror are placed on the picture. */
#include "colour_edit.h"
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

ImU32 colour_of(const uint8_t *rgb) { return IM_COL32(rgb[0], rgb[1], rgb[2], 255); }

// a box of the picture: `p` is x, y, w, h
void box(const Canvas &c, const int *p, ImU32 colour)
{
    const int end[2] = { p[0] + p[2], p[1] + p[3] };
    ImGui::GetWindowDrawList()->AddRectFilled(on_screen(c, p), on_screen(c, end), colour);
}

// the corner that sizes a box of x, y, w, h
bool corner(const Canvas &c, const char *name, int *p, int least_w, int least_h, ImU32 colour, const char *label)
{
    int at[2] = { p[0] + p[2], p[1] + p[3] };
    const bool moved = handle(c, name, at, colour, label);
    p[2] = at[0] - p[0] < least_w ? least_w : at[0] - p[0];
    p[3] = at[1] - p[1] < least_h ? least_h : at[1] - p[1];
    return moved;
}

// the speed in figures: three boxes, moved by the first, spaced by the second, sized by the first's corner
bool figures(const Canvas &c, DashPoints &p)
{
    int *f = p.figures;
    for (int i = 0; i < 3; i++) {
        const int one[4] = { f[0] + i * f[4], f[1], f[2], f[3] };
        box(c, one, colour_of(p.figures_rgb[0]));
    }
    const ImU32 dot = IM_COL32(80, 200, 255, 255);
    bool moved = handle(c, "own_figures_at", f, dot, "the speed's figures");
    int second[2] = { f[0] + f[4], f[1] };
    moved |= handle(c, "own_figures_step", second, dot, "where the second figure starts");
    f[4] = second[0] - f[0] < 1 ? 1 : second[0] - f[0] > 64 ? 64 : second[0] - f[0];
    moved |= corner(c, "own_figures_size", f, 5, 9, dot, "the size of one figure");
    return moved;
}

bool rev_bar(const Canvas &c, DashPoints &p)
{
    int *b = p.revbar;
    box(c, b, colour_of(p.revbar_rgb[0]));
    const int red[4] = { b[0] + b[2] * 5 / 6, b[1], b[2] - b[2] * 5 / 6, b[3] };
    box(c, red, colour_of(p.revbar_rgb[1]));
    const ImU32 dot = IM_COL32(255, 140, 0, 255);
    bool moved = handle(c, "own_revbar_at", b, dot, "the rev bar");
    moved |= corner(c, "own_revbar_size", b, 8, 1, dot, "the size of the rev bar");
    return moved;
}

// one colour of a row of them; true once the pick is over
bool colour_pick(const char *label, uint8_t *rgb)
{
    float v[3] = { rgb[0] / 255.0f, rgb[1] / 255.0f, rgb[2] / 255.0f };
    if (colour_edit(label, v, ImGuiColorEditFlags_NoInputs))
        for (int i = 0; i < 3; i++) rgb[i] = static_cast<uint8_t>(v[i] * 255.0f + 0.5f);
    return ImGui::IsItemDeactivatedAfterEdit();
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
    bool moved = false;
    // figures and the bar stand in for their needle: its dots go
    if (p.has_figures) moved |= figures(c, p);
    else moved |= dial(c, "speed", p.speedo, IM_COL32(255, 220, 0, 255));
    if (p.has_revbar) moved |= rev_bar(c, p);
    else moved |= dial(c, "tach", p.tach, IM_COL32(255, 90, 90, 255));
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
    bool in_figures = p.has_figures != 0, as_bar = p.has_revbar != 0;
    if (ImGui::Checkbox("Speed in figures", &in_figures)) p.has_figures = in_figures, changed = true;
    ui_probe("own_figures");
    if (in_figures) {
        ImGui::SameLine();
        changed |= colour_pick("Lit##figures", p.figures_rgb[0]);
        ImGui::SameLine();
        changed |= colour_pick("Unlit##figures", p.figures_rgb[1]);
    }
    if (ImGui::Checkbox("Revs as a bar", &as_bar)) p.has_revbar = as_bar, changed = true;
    ui_probe("own_revbar");
    if (as_bar) {
        ImGui::SameLine();
        changed |= colour_pick("Lit##revbar", p.revbar_rgb[0]);
        ImGui::SameLine();
        changed |= colour_pick("Red zone##revbar", p.revbar_rgb[1]);
        ImGui::SameLine();
        changed |= colour_pick("Unlit##revbar", p.revbar_rgb[2]);
    }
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
    if (ImGui::SmallButton("Place points...")) app_dash_own_open(a);
    ui_probe("own_points");
    ImGui::PopID();
}

void dash_own_window(App *a)
{
    if (!a->dash_own.open) return;
    const ImGuiViewport *view = ImGui::GetMainViewport();
    // as wide as lets the picture and the controls under it stand in the window's height
    const float under = ImGui::GetFontSize() * 17, fits = (view->WorkSize.y - under) / 0.75f;
    const float wide = fits < view->WorkSize.x * 0.6f ? fits : view->WorkSize.x * 0.6f;
    ImGui::SetNextWindowSize(ImVec2(wide, wide * 0.75f + under), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(view->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    bool open = true;
    if (ImGui::Begin("Your own dashboard###DashOwn", &open, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextWrapped("Drag the dots. Yellow: speedometer, red: tachometer (needle's centre, painted 0, last mark). Green: the wheel's middle. "
                           "White: the mirror's corners. Blue: the speed in figures. Orange: the rev bar.");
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

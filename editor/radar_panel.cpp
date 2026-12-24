#include "radar_panel.h"

extern "C" {
#include "formats/radar_dash.h"
#include "studio/dash_piece.h"
}
#include "help_marker.h"
#include "ui_probe.h"

#include "imgui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

namespace {

struct Shown {
    std::string dir, value;
    std::vector<uint8_t> bank, rgba;
    char why[APP_MSG] = "";
    SDL_Texture *tex = nullptr;
    int frame = -2;   // the last one the view was drawn: the bank is read again when the view comes back
    bool drawn = false;
};

Shown shown;

// the car's cockpit bank, read once when the view opens
void load(App *a)
{
    shown.dir = a->dir;
    shown.bank.clear();
    shown.drawn = false;
    ExchangeError err = {};
    size_t size = 0;
    uint8_t *bank = piece_dash_bank(a->dir, a->export_src.cd, a->car.info.stem, a->car.info.dash_from, &size, &err);
    if (bank != nullptr) shown.bank.assign(bank, bank + size);
    else snprintf(shown.why, sizeof shown.why, "No dashboard to show: %s", err.message);
    free(bank);
}

// the picture with the detector as `value` has it; drawn again only when that changes
bool picture(SDL_Renderer *ren, const char *value)
{
    if (shown.bank.empty()) return false;
    if (shown.drawn && shown.value == value) return true;
    RadarBox at = { RADAR_DASH, 0, 0 }, own;
    radar_box_parse(value, &at);   // one that is no value shows the dash's own, as the game does
    shown.rgba.resize(static_cast<size_t>(RADAR_SCREEN_W) * RADAR_SCREEN_H * 4);
    if (!radar_dash_picture(shown.bank.data(), shown.bank.size(), at, shown.rgba.data(), &own)) {
        snprintf(shown.why, sizeof shown.why, "No dashboard to show: the car's is not a cockpit with a detector");
        shown.bank.clear();
        return false;
    }
    if (shown.tex == nullptr) shown.tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, RADAR_SCREEN_W, RADAR_SCREEN_H);
    if (shown.tex != nullptr) SDL_UpdateTexture(shown.tex, nullptr, shown.rgba.data(), RADAR_SCREEN_W * 4);
    shown.value = value;
    return shown.drawn = shown.tex != nullptr;
}

}   // namespace

void radar_view(App *a, SDL_Renderer *ren)
{
    const int frame = ImGui::GetFrameCount();
    if (frame - shown.frame > 1 || shown.dir != a->dir) load(a);
    shown.frame = frame;

    const char *value = a->edit.now.value[CE_RADAR];
    bool hidden = strcmp(value, "off") == 0;
    bool visor = strcmp(value, "visor") == 0;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Radar detector");
    ImGui::SameLine(0.0f, 24.0f);
    if (ImGui::Checkbox("Hidden", &hidden)) car_edit_set(&a->edit, CE_RADAR, hidden ? "off" : "");
    ui_probe("radar_hidden");
    ImGui::SameLine();
    if (ImGui::Checkbox("On the visor", &visor)) car_edit_set(&a->edit, CE_RADAR, visor ? "visor" : "");
    ui_probe("radar_visor");
    ImGui::SameLine();
    if (ImGui::Button("Default##radar")) car_edit_set(&a->edit, CE_RADAR, "");
    ui_probe("radar_default");
    ImGui::SameLine();
    help_marker("Click or drag on the dashboard to place this car's radar detector: its lights go there, in a box of their own.\n"
                "Default leaves them where the dashboard has them; Hidden shows none.\n"
                "On the visor shows the outside view's radar above the windshield instead, for a dashboard with no room for them.");
    ImGui::Separator();

    if (!picture(ren, a->edit.now.value[CE_RADAR])) {
        ImGui::TextWrapped("%s", shown.why);
        return;
    }
    const ImVec2 room = ImGui::GetContentRegionAvail();
    float w = room.x, h = w * RADAR_SCREEN_H / RADAR_SCREEN_W;
    if (h > room.y && room.y > 0) h = room.y, w = h * RADAR_SCREEN_W / RADAR_SCREEN_H;
    if (w < 1.0f || h < 1.0f) return;
    const ImVec2 from = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##dash_place", ImVec2(w, h));
    ui_probe("radar_dash");
    ImGui::GetWindowDrawList()->AddImage(reinterpret_cast<ImTextureID>(shown.tex), from, ImVec2(from.x + w, from.y + h));
    if (!ImGui::IsItemActive()) return;
    const ImVec2 at = ImGui::GetIO().MousePos;
    const float x = (at.x - from.x) * RADAR_SCREEN_W / w, y = (at.y - from.y) * RADAR_SCREEN_H / h;
    char text[RADAR_TEXT_MAX];
    snprintf(text, sizeof text, "%d,%d", static_cast<int>(x < 0 ? 0 : x > RADAR_SCREEN_W - 1 ? RADAR_SCREEN_W - 1 : x),
             static_cast<int>(y < 0 ? 0 : y > RADAR_SCREEN_H - 1 ? RADAR_SCREEN_H - 1 : y));
    car_edit_set(&a->edit, CE_RADAR, text);
}

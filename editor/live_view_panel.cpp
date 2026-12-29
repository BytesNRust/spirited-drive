// The track's Live view window (panels.h): the game's picture of the open track (live_view.h), behind the selected point, changed as the track is.
#include "panels.h"
extern "C" {
#include "app_light.h"
}

#include "help_marker.h"
#include "ui_probe.h"

#include "live/live_frame.h"
#include "car_race.h"

#include "imgui.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

const char *const PANEL_LIVE = "Live view";

namespace {

const ImVec4 BAD_TEXT(1.0f, 0.35f, 0.35f, 1.0f);
const int LOG_TAIL = 8;   // lines of the game's output shown when it failed
const float CLICK_PIXELS = 4.0f;   // a press that moved less than this is a click

SDL_Texture *texture;
int texture_w, texture_h;

void log_tail(const char *log)
{
    if (log == nullptr || log[0] == '\0') return;
    const char *at = log + strlen(log);
    for (int lines = 0; at > log && lines <= LOG_TAIL; --at)
        if (at[-1] == '\n' && ++lines > LOG_TAIL) break;
    ImGui::TextWrapped("%s", at);
}

// the game's newest frame into the texture
void take_frame(App *a, SDL_Renderer *ren)
{
    static uint8_t *rgb;
    const size_t cap = (size_t)LIVE_FRAME_W * LIVE_FRAME_H * 3;
    if (rgb == nullptr) rgb = static_cast<uint8_t *>(malloc(cap));
    int w = 0, h = 0;
    if (rgb == nullptr || !live_client_frame(&a->live.client, rgb, cap, &w, &h)) return;
    if (texture == nullptr || w != texture_w || h != texture_h) {
        if (texture != nullptr) SDL_DestroyTexture(texture);
        texture = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, w, h);
        texture_w = w, texture_h = h;
    }
    if (texture != nullptr && SDL_UpdateTexture(texture, nullptr, rgb, w * 3)) a->live_picture = 1;
}

// where the car stands on the road, at the selected point
void car_place(App *a)
{
    ImGui::BeginDisabled(!a->live_car_shown);
    ImGui::SetNextItemWidth(180.0f);
    ImGui::SliderFloat("##live_across", &a->live_across, -10.0f, 10.0f, "across the road: %.1f m", ImGuiSliderFlags_AlwaysClamp);
    ui_probe("live_across");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(180.0f);
    ImGui::SliderFloat("##live_turn", &a->live_turn, -180.0f, 180.0f, "turned: %.0f degrees", ImGuiSliderFlags_AlwaysClamp);
    ui_probe("live_turn");
    ImGui::SameLine();
    if (ImGui::Button("Straighten")) a->live_across = a->live_turn = 0.0f;
    ui_probe("live_straighten");
    ImGui::EndDisabled();
}

// what the track is shown in: the time changes at once, the others start the view again at the same point
void conditions(App *a)
{
    static const char *const TIMES[] = { "Day", "Dawn", "Dusk", "Night" };   // LIGHT_TIME_*'s order
    static const int SHOWN[] = { 1, 0, 2, 3 };                               // the list's: dawn first
    static const char *const WEATHERS[] = { "Clear", "Fog", "Rain", "Storm" };
    LiveConditions c = a->live_conditions;
    char probe[24];
    bool changed = false;
    ImGui::SetNextItemWidth(110.0f);
    const bool times = ImGui::BeginCombo("##live_time", TIMES[c.time & 3]);
    if (!times) ui_probe("live_time");
    for (int i = 0; times && i < 4; ++i) {
        if (ImGui::Selectable(TIMES[SHOWN[i]], SHOWN[i] == c.time)) c.time = SHOWN[i], changed = true;
        snprintf(probe, sizeof probe, "live_time_%d", SHOWN[i]);
        ui_probe(probe);
    }
    if (times) ImGui::EndCombo();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110.0f);
    const bool weathers = ImGui::BeginCombo("##live_weather", WEATHERS[c.weather & 3]);
    if (!weathers) ui_probe("live_weather");
    for (int i = 0; weathers && i < 4; ++i) {
        if (ImGui::Selectable(WEATHERS[i], i == c.weather)) c.weather = i, changed = true;
        snprintf(probe, sizeof probe, "live_weather_%d", i);
        ui_probe(probe);
    }
    if (weathers) ImGui::EndCombo();
    ImGui::SameLine();
    bool mirror = c.mirror != 0, rally = c.rally != 0;
    if (ImGui::Checkbox("Mirror", &mirror)) c.mirror = mirror, changed = true;
    ui_probe("live_mirror");
    ImGui::SameLine();
    const bool no_rally = a->kind == APP_KIND_TRACK || (a->live.state == LIVE_VIEW_RUNNING && !a->live.rally_art);   // no rally art: the game does not offer it either
    if (no_rally) rally = false;
    ImGui::BeginDisabled(no_rally);
    if (ImGui::Checkbox("Rally", &rally)) c.rally = rally, changed = true;
    ui_probe("live_rally");
    ImGui::EndDisabled();
    if (changed) app_live_conditions(a, &c);
}

// the camera, and the car in the picture (none unless asked for)
void camera_and_car(App *a)
{
    if (ImGui::Button("Next camera")) app_live_camera(a);
    ui_probe("live_camera");
    ImGui::SameLine();
    bool shown = a->live_car_shown != 0;
    if (ImGui::Checkbox("Show car", &shown)) a->live_car_shown = shown;
    ui_probe("live_show_car");
    ImGui::SameLine();
    bool lamps = a->live_car_shown != 0 && !a->live_headlights_off;
    ImGui::BeginDisabled(!a->live_car_shown);
    if (ImGui::Checkbox("Headlights", &lamps)) a->live_headlights_off = !lamps;
    ui_probe("live_headlights");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(220.0f);
    const ExportCar *now = car_race_menu_car(a->live_car);
    const bool open = ImGui::BeginCombo("##live_car", now != nullptr ? now->label : "", ImGuiComboFlags_HeightLargest);
    if (!open) return ui_probe("live_car");
    for (int pick = 0; pick <= EXPORT_WARRIOR_MODEL; ++pick) {
        const ExportCar *car = car_race_menu_car(pick);
        if (car != nullptr && ImGui::Selectable(car->label, pick == a->live_car) && pick != a->live_car) app_live_car(a, pick);
        char probe[24];
        snprintf(probe, sizeof probe, "live_car_%d", pick);
        if (car != nullptr) ui_probe(probe);
    }
    ImGui::EndCombo();
}

}   // namespace

void live_view_panel(App *a, SDL_Renderer *ren)
{
    live_view_hold(&a->live, ImGui::IsMouseDown(ImGuiMouseButton_Left));   // a drag: the light waits for the release
    const bool own = a->kind == APP_KIND_TRACK;
    if (ImGui::Begin(PANEL_LIVE)) {
        const bool up = a->live.state == LIVE_VIEW_INSTALLING || a->live.state == LIVE_VIEW_RUNNING;
        if (!up) {
            if (ImGui::Button(a->live.state == LIVE_VIEW_FAILED ? "Restart" : "Start")) app_live_start(a);
            ui_probe("live_start");
        } else {
            if (ImGui::Button("Stop")) app_live_stop(a);
            ui_probe("live_stop");
            ImGui::SameLine();
            ImGui::BeginDisabled(!a->live_free);
            if (ImGui::Button(own ? "Follow the point" : "Follow the road")) app_live_follow(a);
            ui_probe("live_follow");
            ImGui::EndDisabled();
            if (!own && !app_live_retouch(a)) {
                ImGui::SameLine();
                if (ImGui::Button("Show changes")) app_live_start(a);
                ui_probe("live_reload");
            }
        }
        ImGui::SameLine();
        help_marker(app_live_retouch(a) ? "The game draws the original track here with your light, saved or not. Move along the road with the slider or click a part of it in the picture. Drag the picture to look around, right drag to move, Shift and a right drag to raise or lower the camera, the wheel to come closer, Shift and the wheel to go along the middle of the road; Follow the road goes back to the view along the road. A mask or picture saved again is shown by itself. With the car shown, Headlights turns its lights on and off; with no car there are none."
                    : own ? "The game draws the open track here, from behind the selected point. A click on the picture selects that part of the road. Drag it to look around the selected point, right drag to move, Shift and a right drag to raise or lower the camera, the wheel to come closer, Shift and the wheel to go along the road, point by point; Follow the point goes back behind it. Changes show as you make them; the light is made again when you let go. With the car shown, Headlights turns its lights on and off; with no car there are none."
                        : "The game draws this track here, as it is built. Move along the road with the slider or click a part of it in the picture. Drag the picture to look around, right drag to move, Shift and a right drag to raise or lower the camera, the wheel to come closer, Shift and the wheel to go along the middle of the road; Follow the road goes back to the view along the road. The road, its objects and pictures saved show by themselves; Show changes builds the track again for what was edited outside Studio. With the car shown, Headlights turns its lights on and off; with no car there are none.");
        if (up) conditions(a), camera_and_car(a), car_place(a);
        if (!own && a->live.state == LIVE_VIEW_RUNNING && a->live.client.nodes > 1) {
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::SliderInt("##live_along", &a->live_along, 0, a->live.client.nodes - 1, "along the road: %d") && app_live_retouch(a)) app_light_set_node(a, a->live_along);
            ui_probe("live_along");
        }
        if (a->live.state == LIVE_VIEW_INSTALLING) ImGui::TextUnformatted("Installing the track...");
        if (a->live.state == LIVE_VIEW_FAILED) {
            ImGui::PushStyleColor(ImGuiCol_Text, BAD_TEXT);
            ImGui::TextWrapped("%s", a->live.why);
            ImGui::PopStyleColor();
            log_tail(a->live.client.run.log != nullptr ? a->live.client.run.log : a->live.install.run.log);
        }
        if (a->live.state == LIVE_VIEW_RUNNING || (a->live_picture && (a->live.state == LIVE_VIEW_INSTALLING || a->build_again != NULL))) {   /* the last picture stays while the track is built and loaded again */
            if (a->live.state == LIVE_VIEW_RUNNING) take_frame(a, ren);
            if (a->live.stale) {
                ImGui::SameLine();
                ImGui::TextDisabled("light updating");
            }
            ImVec2 room = ImGui::GetContentRegionAvail();
            if (app_live_retouch(a)) room.y -= light_band_height(a);   // the band and the brush go under the picture
            if (a->live_picture && texture != nullptr && room.x > 0 && room.y > 0) {
                const float fit_w = room.x / (float)texture_w, fit_h = room.y / (float)texture_h, scale = fit_w < fit_h ? fit_w : fit_h;
                ImGui::Image((ImTextureID)(intptr_t)texture, ImVec2((float)texture_w * scale, (float)texture_h * scale));
                ui_probe("live_picture");
                // the camera: a drag turns it around the selected point, a right or middle drag moves it (with Shift only up and down), the wheel brings it closer
                ImGui::SetCursorScreenPos(ImGui::GetItemRectMin());
                ImGui::InvisibleButton("##live_camera", ImVec2((float)texture_w * scale, (float)texture_h * scale), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
                const ImGuiIO &io = ImGui::GetIO();
                if (ImGui::IsItemActive() && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) {
                    if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, CLICK_PIXELS)) app_live_turn(a, io.MouseDelta.x, io.MouseDelta.y);
                    else if (ImGui::IsMouseDragging(ImGuiMouseButton_Right, CLICK_PIXELS) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle, CLICK_PIXELS)) {
                        if (io.KeyShift) app_live_lift(a, io.MouseDelta.y);
                        else app_live_pan(a, io.MouseDelta.x, io.MouseDelta.y);
                    }
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);   // the wheel zooms, it does not scroll the window
                    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelX);
                    // with Shift it goes along the road; a Mac then sends the wheel as a sideways one
                    if (io.KeyShift) app_live_rail(a, io.MouseWheel != 0 ? io.MouseWheel : io.MouseWheelH);
                    else if (io.MouseWheel != 0) app_live_zoom(a, io.MouseWheel);
                }
                // a click, not a drag: what is drawn there is selected
                if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < CLICK_PIXELS * CLICK_PIXELS) {
                    const ImVec2 at = ImGui::GetMousePos(), from = ImGui::GetItemRectMin();
                    app_live_pick(a, (int)((at.x - from.x) / scale), (int)((at.y - from.y) / scale));
                }
            } else {
                ImGui::TextUnformatted("Loading the track...");
            }
        }
        if (app_live_retouch(a)) light_band_draw(a);
    }
    ImGui::End();
}

#include "popup_panel.h"

extern "C" {
#include "app_car.h"
#include "car_race.h"
#include "tweak.h"
}
#include "help_marker.h"
#include "ui_probe.h"

#include <stdio.h>
#include <string.h>

static bool shown;             // the Pop-up headlights box is on
static int shown_frame = -2;   // the last frame the rows were drawn: the clicks are for it
static int angle = 30, hinge;  // of a car with no face marked yet: the card holds them with its faces
static char why[200];          // why the card's lids cannot be drawn

// a car with a card; a traffic or police car has only its masks
static bool has_popup(const App *a) { return !a->car.masks_only; }

// the lids the game draws on the open car: its card's, else, for one of the game's own cars, the game's car_popup file (read when the path changes or `again`), else ""
static const char *shown_value(const App *a, bool again)
{
    static char read[APP_PATH + 64], game[CAR_POPUP_TEXT_MAX];
    if (a->edit.now.value[CE_POPUP][0] != '\0') return a->edit.now.value[CE_POPUP];
    const ExportCar *own = app_car_is_original(a) ? car_race_original_of(&a->car) : nullptr;
    if (own == nullptr) return "";
    char path[APP_PATH + 64];
    snprintf(path, sizeof path, "%s/car_popup/%s.txt", a->export_src.data, own->folder);
    if (again || strcmp(path, read) != 0) {
        snprintf(read, sizeof read, "%s", path);
        if (!tweak_popup_read(path, game, sizeof game)) game[0] = '\0';
    }
    return game;
}

static CarPopup shown_popup(const App *a, bool again)
{
    CarPopup popup = {};
    if (!car_popup_parse(shown_value(a, again), &popup)) popup.angle = angle, popup.hinge = hinge;
    return popup;
}

static void store(App *a, const CarPopup *popup)
{
    char value[CAR_POPUP_TEXT_MAX] = "";
    if (popup->count == 0 || car_popup_format(popup, value, sizeof value)) car_edit_set(&a->edit, CE_POPUP, value);
}

// one of the lid's two sides in percent of the face: its place (the size stays) and its size (the place stays)
static bool lid_axis(int side[2], const char *const id[2], const char *const format[2], const char *const probe[2])
{
    int at = side[0], size = side[1] - side[0];
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7);
    bool changed = ImGui::DragInt(id[0], &at, 0.5f, 0, 100 - size, format[0], ImGuiSliderFlags_AlwaysClamp);
    ui_probe(probe[0]);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7);
    changed |= ImGui::DragInt(id[1], &size, 0.5f, 1, 100 - at, format[1], ImGuiSliderFlags_AlwaysClamp);
    ui_probe(probe[1]);
    if (changed) side[0] = at, side[1] = at + size;
    return changed;
}

// the lid as a rectangle inside each face, else the whole face
static void lid_row(App *a, CarPopup *popup)
{
    ImGui::BeginDisabled(popup->count == 0);
    bool inside = popup->has_box != 0;
    bool changed = ImGui::Checkbox("Lid inside the face", &inside);
    ui_probe("popup_box");
    if (changed) {
        popup->has_box = inside ? 1 : 0;
        popup->box[0] = popup->box[2] = 20;
        popup->box[1] = popup->box[3] = 80;
        popup->lamp_name[0] = '\0';
    }
    if (inside) {
        static const char *const across_id[2] = { "##lid_x", "##lid_w" }, *const across[2] = { "across %d%%", "width %d%%" }, *const across_probe[2] = { "popup_x", "popup_w" };
        static const char *const along_id[2] = { "##lid_y", "##lid_h" }, *const along[2] = { "along %d%%", "length %d%%" }, *const along_probe[2] = { "popup_y", "popup_h" };
        changed |= lid_axis(&popup->box[0], across_id, across, across_probe);
        changed |= lid_axis(&popup->box[2], along_id, along, along_probe);
    }
    if (changed) {
        a->night.raised = 1;   // a lid lying flush does not show where it is
        store(a, popup);
    }
    ImGui::EndDisabled();
}

void popup_toggle(App *a)
{
    if (!has_popup(a)) return;
    ImGui::SameLine();
    ImGui::Checkbox("Pop-up headlights", &shown);
    ui_probe("popup_header");
}

void popup_section(App *a)
{
    if (!shown || !has_popup(a)) return;
    const bool opened = ImGui::GetFrameCount() - shown_frame > 1;
    shown_frame = ImGui::GetFrameCount();
    help_marker("Lids that rise with the headlights, drawn on a car that has none: click the faces of each lid on the car (again to take one off).\n"
                "Lid inside the face: the lid is a rectangle within each face. Across: from the car's middle outwards. Along: from the rear forwards.\n"
                "Angle: how far they open. Hinge: from the lid's rear edge (0) to its front edge (100). Only the look: the car drives the same.");
    CarPopup popup = shown_popup(a, opened);
    ImGui::AlignTextToFramePadding();
    ImGui::Text("%d face%s", popup.count, popup.count == 1 ? "" : "s");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7);
    bool changed = ImGui::DragInt("##angle", &popup.angle, 0.3f, CAR_POPUP_ANGLE_MIN, CAR_POPUP_ANGLE_MAX, "angle %d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7);
    changed |= ImGui::DragInt("##hinge", &popup.hinge, 0.5f, 0, 100, "hinge %d", ImGuiSliderFlags_AlwaysClamp);
    if (changed) {
        angle = popup.angle, hinge = popup.hinge;
        if (popup.count > 0) store(a, &popup);
    }
    ImGui::SameLine();
    ImGui::Checkbox("Headlights up", reinterpret_cast<bool *>(&a->night.raised));
    ui_probe("popup_up");
    ImGui::SameLine();
    ImGui::BeginDisabled(popup.count == 0);
    if (ImGui::Button("Clear")) car_edit_set(&a->edit, CE_POPUP, "");
    ui_probe("popup_clear");
    ImGui::EndDisabled();
    lid_row(a, &popup);
    if (why[0] != '\0') ImGui::TextWrapped("%s", why);
}

bool popup_apply(const App *a, ModelScene *scene)
{
    CarPopup popup;
    const bool drawn = has_popup(a) && car_popup_parse(shown_value(a, false), &popup);
    if (!drawn) why[0] = '\0';
    const int made = model_scene_popup(scene, drawn ? &popup : nullptr, why, sizeof why);
    if (made > 0) why[0] = '\0';
    return made > 0;
}

void popup_picture(App *a, const ModelScene *scene, int w, int h, ImVec2 from, ImVec2 to, bool clicked)
{
    if (ImGui::GetFrameCount() != shown_frame || !has_popup(a) || to.x <= from.x || to.y <= from.y) return;
    CarPopup popup = shown_popup(a, false);
    if (clicked) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const int face = model_scene_pick(scene, static_cast<int>((mouse.x - from.x) * static_cast<float>(w) / (to.x - from.x)),
                                          static_cast<int>((mouse.y - from.y) * static_cast<float>(h) / (to.y - from.y)));
        if (face >= 0) {
            int i = 0;
            while (i < popup.count && popup.face[i] < face) ++i;   // kept in order: the card's text has its runs
            if (i < popup.count && popup.face[i] == face) {
                memmove(&popup.face[i], &popup.face[i + 1], static_cast<size_t>(popup.count - i - 1) * sizeof popup.face[0]);
                --popup.count;
                store(a, &popup);
            } else if (popup.count < CAR_POPUP_FACES_MAX) {
                memmove(&popup.face[i + 1], &popup.face[i], static_cast<size_t>(popup.count - i) * sizeof popup.face[0]);
                popup.face[i] = static_cast<uint16_t>(face);
                ++popup.count;
                store(a, &popup);
            }
        }
    }
    ImDrawList *draw = ImGui::GetWindowDrawList();
    for (int i = 0; i < popup.count; ++i) {
        int32_t xy[8];
        const int corners = model_scene_face(scene, popup.face[i], xy);
        if (corners == 0) continue;
        ImVec2 p[4];
        for (int k = 0; k < corners; ++k)
            p[k] = ImVec2(from.x + static_cast<float>(xy[2 * k]) * (to.x - from.x) / static_cast<float>(w), from.y + static_cast<float>(xy[2 * k + 1]) * (to.y - from.y) / static_cast<float>(h));
        draw->AddPolyline(p, corners, IM_COL32(255, 200, 60, 255), ImDrawFlags_Closed, 2.0f);
    }
}

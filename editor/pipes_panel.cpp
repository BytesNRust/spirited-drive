#include "pipes_panel.h"

extern "C" {
#include "app_car.h"
#include "car_race.h"
#include "tweak.h"
}
#include "help_marker.h"
#include "pipes_view.h"
#include "ui_probe.h"

#include <stdio.h>
#include <string.h>

static bool shown;             // the Exhaust pipes box is on
static int shown_frame = -2;   // the last frame the rows were drawn: the markers are for it

// a car with a card; a traffic or police car has only its masks
static bool has_pipes(const App *a) { return !a->car.masks_only; }

// the pipes the game takes for the open car: its card's, else (one of the game's own cars) the game's car_pipes file, else the default. `again`: the file is read anew.
static CarPipes shown_pipes(const App *a, bool again)
{
    static char read[APP_PATH + 64];
    static CarPipes game;
    if (a->edit.now.value[CE_PIPES][0] != '\0') return car_edit_pipes(&a->edit);
    const ExportCar *own = app_car_is_original(a) ? car_race_original_of(&a->car) : nullptr;
    if (own == nullptr) return car_edit_pipes(&a->edit);
    char path[APP_PATH + 64], value[CAR_PIPES_TEXT_MAX];
    snprintf(path, sizeof path, "%s/car_pipes/%s.txt", a->export_src.data, own->folder);
    if (again || strcmp(path, read) != 0) {
        snprintf(read, sizeof read, "%s", path);
        game = car_pipes_default();
        if (tweak_pipes_read(path, value, sizeof value)) car_pipes_parse(value, &game);
    }
    return game;
}

void pipes_toggle(App *a)
{
    if (!has_pipes(a)) return;
    ImGui::SameLine();
    ImGui::Checkbox("Exhaust pipes", &shown);
    ui_probe("pipes_header");
}

bool pipes_section(App *a)
{
    if (!shown || !has_pipes(a)) return false;
    const bool opened = ImGui::GetFrameCount() - shown_frame > 1;
    shown_frame = ImGui::GetFrameCount();
    help_marker("Where the vapour of a standing car comes out, in metres: side from the car's centre line (+ right), up from the ground under the rear wheels, back from the rear axle.\n"
                "Drag a numbered marker on the Model view, or the numbers here. A car takes 1 to 4.");
    CarPipes pipes = shown_pipes(a, opened);
    static const struct {
        const char *id, *format;
        float low, high;
    } AXES[3] = { { "##x", "side %.2f", -CAR_PIPES_SIDE_MAX, CAR_PIPES_SIDE_MAX },
                  { "##y", "up %.2f", 0.0f, CAR_PIPES_UP_MAX },
                  { "##z", "back %.2f", CAR_PIPES_BACK_MIN, CAR_PIPES_BACK_MAX } };
    bool changed = false;
    int removed = -1;
    for (int i = 0; i < pipes.count; ++i) {
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%d", i + 1);
        for (int k = 0; k < 3; ++k) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 5.5f);
            changed |= ImGui::DragFloat(AXES[k].id, &pipes.at[i][k], 0.01f, AXES[k].low, AXES[k].high, AXES[k].format, ImGuiSliderFlags_AlwaysClamp);
        }
        if (pipes.count > 1) {
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove")) removed = i;
            char probe[32];
            snprintf(probe, sizeof probe, "pipes_remove_%d", i);
            ui_probe(probe);
        }
        ImGui::PopID();
    }
    if (removed >= 0) {
        memmove(pipes.at[removed], pipes.at[removed + 1], static_cast<size_t>(pipes.count - removed - 1) * sizeof pipes.at[0]);
        --pipes.count, changed = true;
    }
    if (pipes.count < CAR_PIPES_MAX) {
        if (ImGui::Button("Add")) {   // the last one mirrored: a car's second pipe is mostly the other side's
            memcpy(pipes.at[pipes.count], pipes.at[pipes.count - 1], sizeof pipes.at[0]);
            float &x = pipes.at[pipes.count][0];
            x = x != 0.0f ? -x : 0.3f;
            ++pipes.count, changed = true;
        }
        ui_probe("pipes_add");
        ImGui::SameLine();
    }
    if (changed) car_edit_set_pipes(&a->edit, &pipes);
    if (ImGui::Button("Default")) car_edit_set(&a->edit, CE_PIPES, "");   // the card says nothing: one pipe at the usual place
    ui_probe("pipes_default");
    return opened;
}

void pipes_markers(App *a, const Orbit *o, int w, int h, ImVec2 from, ImVec2 to, ImVec2 at, ImVec2 area)
{
    static int dragged = -1;
    static float start[3];
    if (ImGui::GetFrameCount() - shown_frame > 1 || to.x <= from.x || to.y <= from.y) return;
    CarPipes pipes = shown_pipes(a, false);
    const ImVec2 back = ImGui::GetCursorScreenPos();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const float half = ImGui::GetFontSize() * 0.7f;
    for (int i = 0; i < pipes.count; ++i) {
        int32_t model[3], screen[2];
        pipes_view_model(pipes.at[i], model);
        if (!pipes_view_project(o, w, h, model, screen)) continue;
        const ImVec2 p(from.x + static_cast<float>(screen[0]) * (to.x - from.x) / static_cast<float>(w), from.y + static_cast<float>(screen[1]) * (to.y - from.y) / static_cast<float>(h));
        if (p.x < at.x || p.y < at.y || p.x > at.x + area.x || p.y > at.y + area.y) continue;
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos(ImVec2(p.x - half, p.y - half));
        ImGui::InvisibleButton("##pipe", ImVec2(half * 2, half * 2));
        char probe[32], label[8];
        snprintf(probe, sizeof probe, "pipe_marker_%d", i);
        ui_probe(probe);
        if (ImGui::IsItemActivated()) dragged = i, memcpy(start, pipes.at[i], sizeof start);
        if (ImGui::IsItemActive() && dragged == i) {
            const ImVec2 by = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.0f);
            if (by.x != 0.0f || by.y != 0.0f) {
                pipes_view_drag(o, w, h, start, by.x * static_cast<float>(w) / (to.x - from.x), by.y * static_cast<float>(h) / (to.y - from.y), pipes.at[i]);
                car_edit_set_pipes(&a->edit, &pipes);
            }
        }
        draw->AddCircleFilled(p, half, ImGui::IsItemHovered() || ImGui::IsItemActive() ? IM_COL32(255, 200, 60, 255) : IM_COL32(230, 120, 30, 230));
        draw->AddCircle(p, half, IM_COL32(0, 0, 0, 255));
        snprintf(label, sizeof label, "%d", i + 1);
        const ImVec2 size = ImGui::CalcTextSize(label);
        draw->AddText(ImVec2(p.x - size.x / 2, p.y - size.y / 2), IM_COL32(0, 0, 0, 255), label);
        ImGui::PopID();
    }
    ImGui::SetCursorScreenPos(back);
    ImGui::Dummy(ImVec2(0, 0));
}

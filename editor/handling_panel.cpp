// See handling_panel.h. A slider writes the file when it is let go, never while it is dragged.
#include "handling_panel.h"

#include "car_physics_from.h"
#include "help_marker.h"
#include "imgui.h"
#include "ui_probe.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const KEYS[CH_COUNT] = {
    "power", "idle_rpm", "rpm_fall", "rpm_rise", "rpm_drop", "rpm_catch_up", "engine_brake",
    "gears", "final_drive", "shift_ticks", "shift_all",
    "ratio_r", "ratio1", "ratio2", "ratio3", "ratio4", "ratio5", "ratio6",
    "drive1", "drive2", "drive3", "drive4", "drive5", "drive6",
    "shift1", "shift2", "shift3", "shift4", "shift5",
    "front_drive", "front_brake", "mass", "drag", "grip_front", "grip_rear",
};

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void load(App *a)
{
    if (a->handling != nullptr || a->handling_tried) return;
    a->handling_tried = 1;
    a->handling = car_handling_open(a->car.root, a->handling_why, sizeof a->handling_why);
    for (int id = 0; id < CH_COUNT; ++id)
        a->handling_ranged[id] = a->handling != nullptr && a->export_src.cd[0] != '\0' && car_handling_range(a->export_src.cd, id, &a->handling_range[id][0], &a->handling_range[id][1]);
}

// the car the Physics from box names, as a group's starting point
static void reset_button(App *a, int group)
{
    const char *words[CAR_PHYSICS_WORDS];
    const int n = car_physics_words(words, CAR_PHYSICS_WORDS);
    const char *word = a->physics_chosen && a->physics_pick >= 0 && a->physics_pick < n ? words[a->physics_pick] : nullptr;
    char label[64], probe[32];
    snprintf(label, sizeof label, "Reset to %s", word != nullptr ? word : "...");
    ImGui::BeginDisabled(word == nullptr);
    if (ImGui::SmallButton(label)) {
        size_t size = 0;
        char why[APP_MSG];
        char *specs = car_physics_table(a->export_src.cd, car_physics_stem(word), 0, &size, why, sizeof why);
        if (specs == nullptr || (!car_handling_reset_group(a->handling, group, specs, size, why, sizeof why) && why[0] != '\0'))
            snprintf(a->status, sizeof a->status, "Handling: %s", why);
        free(specs);
    }
    snprintf(probe, sizeof probe, "handling_reset%d", group);
    ui_probe(probe);
    ImGui::EndDisabled();
    why_disabled(word == nullptr ? "Pick a car in Physics from first" : nullptr);
}

static void setting_row(App *a, int id)
{
    double value;
    if (!car_handling_get(a->handling, id, &value)) return;
    static int held = -1;   // the slider under the mouse and what it shows before it is written
    static double held_value;
    const CarHandlingInfo *info = car_handling_info(id);
    if (held == id) value = held_value;
    ImGui::PushID(id);
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(info->label);
    ImGui::TableSetColumnIndex(1);
    const bool ranged = a->handling_ranged[id] != 0;
    const double lo = a->handling_range[id][0], hi = a->handling_range[id][1];
    const bool outside = ranged && (value < lo - 1e-6 || value > hi + 1e-6);
    const bool percent = id == CH_POWER || id == CH_FINAL_DRIVE || id == CH_FRONT_DRIVE || id == CH_FRONT_BRAKE || id == CH_GRIP_FRONT || id == CH_GRIP_REAR;
    char format[12];
    snprintf(format, sizeof format, "%%.%df%s", info->decimals, percent ? " %%" : "");
    ImGui::SetNextItemWidth(-(ImGui::CalcTextSize("(?)").x + ImGui::GetStyle().ItemSpacing.x));
    if (outside) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.72f, 0.2f, 1.0f));
    ImGui::SliderScalar("##value", ImGuiDataType_Double, &value, &info->min, &info->max, format, ImGuiSliderFlags_AlwaysClamp);
    if (outside) ImGui::PopStyleColor();
    char probe[32];
    snprintf(probe, sizeof probe, "handling_%s", KEYS[id]);
    ui_probe(probe);
    if (ImGui::IsItemActive()) held = id, held_value = value;
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        char why[APP_MSG];
        if (car_handling_set(a->handling, id, value, why, sizeof why)) {
            if (!a->handling_noticed) snprintf(a->status, sizeof a->status, "Handling changed: replays recorded with this car before will not play the same");
            a->handling_noticed = 1;
        } else if (why[0] != '\0')
            snprintf(a->status, sizeof a->status, "Handling: %s", why);
    }
    if (ImGui::IsItemDeactivated()) held = -1;
    if (ranged && info->max > info->min) {   // where the eight cars of the game are, faint over the slider
        const ImVec2 from = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
        const float w = to.x - from.x, span = (float)(info->max - info->min);
        const float x0 = from.x + w * clamp01((float)(lo - info->min) / span), x1 = from.x + w * clamp01((float)(hi - info->min) / span);
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(x0, to.y - 3.0f), ImVec2(x1 > x0 + 2.0f ? x1 : x0 + 2.0f, to.y), IM_COL32(120, 200, 255, 110));
    }
    char help[512];
    if (ranged) {
        char range[96];
        snprintf(range, sizeof range, format, lo);
        snprintf(help, sizeof help, "%s\nThe eight cars of the game: %s to ", info->help, range);
        snprintf(range, sizeof range, format, hi);
        snprintf(help + strlen(help), sizeof help - strlen(help), "%s.", range);
    } else
        snprintf(help, sizeof help, "%s", info->help);
    ImGui::SameLine();
    help_marker(help);
    ImGui::PopID();
}

static void group_rows(App *a, int group)
{
    if (group == CH_GROUP_GEARBOX) {
        setting_row(a, CH_GEARS);
        setting_row(a, CH_FINAL_DRIVE);
        setting_row(a, CH_SHIFT_TICKS);
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(1);
        bool each = a->handling_each_gear != 0;
        if (ImGui::Checkbox("Each gear's own shift point", &each)) a->handling_each_gear = each ? 1 : 0;
        ui_probe("handling_each_gear");
        if (a->handling_each_gear)
            for (int id = CH_SHIFT_1; id <= CH_SHIFT_5; ++id) setting_row(a, id);
        else
            setting_row(a, CH_SHIFT_RPM);
        for (int id = CH_RATIO_R; id <= CH_DRIVE_6; ++id) setting_row(a, id);
        return;
    }
    for (int id = 0; id < CH_COUNT; ++id)
        if (car_handling_info(id)->group == group) setting_row(a, id);
}

void handling_section(App *a)
{
    load(a);
    ImGui::Separator();
    ImGui::TextUnformatted("Handling");
    ImGui::SameLine();
    help_marker("The numbers the game drives this car with, written into specs/specs.tsv as each slider is let go. Undo takes a change back. The game changes some of them in arcade mode and with the automatic box. "
                "The 1995 physics has no suspension model: no springs, dampers or ride height.");
    if (a->handling == nullptr) {
        ImGui::TextWrapped("%s. Physics from copies a car's numbers into this one.", a->handling_why);
        return;
    }
    for (int group = 0; group < CH_GROUPS; ++group) {
        char probe[32];
        ImGui::PushID(group);
        const bool open = ImGui::CollapsingHeader(car_handling_group_name(group), ImGuiTreeNodeFlags_DefaultOpen);
        snprintf(probe, sizeof probe, "handling_group%d", group);
        ui_probe(probe);
        if (open) {
            reset_button(a, group);
            if (ImGui::BeginTable("settings", 2)) {
                ImGui::TableSetupColumn("key", ImGuiTableColumnFlags_WidthFixed, 170);
                ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
                group_rows(a, group);
                ImGui::EndTable();
            }
        }
        ImGui::PopID();
    }
}

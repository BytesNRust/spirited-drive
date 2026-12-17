// See handling_panel.h. A slider writes the file when it is let go, never while it is dragged.
#include "handling_panel.h"

#include "car_physics_from.h"
#include "help_marker.h"
#include "panels.h"
#include "imgui.h"
#include "ui_probe.h"

#include <math.h>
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

const char *handling_key(int setting) { return setting == CH_COUNT ? "curve" : KEYS[setting]; }

void handling_load(App *a)
{
    if (a->handling != nullptr || a->handling_tried) return;
    a->handling_tried = 1;
    a->handling = car_handling_open(a->car.root, a->handling_why, sizeof a->handling_why);
    if (a->handling != nullptr) car_handling_load_base(a->handling, a->car.root, a->export_src.cd);
    for (int id = 0; id < CH_COUNT; ++id)
        a->handling_ranged[id] = a->handling != nullptr && a->export_src.cd[0] != '\0' && car_handling_range(a->export_src.cd, id, &a->handling_range[id][0], &a->handling_range[id][1]);
    a->handling_curve_n = a->handling != nullptr && a->export_src.cd[0] != '\0' ? car_handling_curve_range(a->export_src.cd, a->handling_curve_lo, a->handling_curve_hi, CAR_HANDLING_CURVE) : 0;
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

// after a write: the session's note about the replays, or why it was refused
static void written(App *a, int changed, const char *why)
{
    if (changed) {
        if (!a->handling_noticed) snprintf(a->status, sizeof a->status, "Handling changed: replays recorded with this car before will not play the same");
        a->handling_noticed = 1;
    } else if (why[0] != '\0')
        snprintf(a->status, sizeof a->status, "Handling: %s", why);
}

static const ImU32 BASE_COLOUR = IM_COL32(110, 220, 120, 255);   // the car this one was cloned from

// the torque curve: drawn over with the mouse, written when it is let go
static void curve_plot(App *a)
{
    static int held[CAR_HANDLING_CURVE], last = -1, top_held = 0;
    static bool drawing = false;
    int torque[CAR_HANDLING_CURVE], start = 0;
    const int n = car_handling_curve(a->handling, torque, CAR_HANDLING_CURVE, &start);
    if (n < 2) return;
    int most = 1;
    for (int i = 0; i < n; ++i) most = torque[i] > most ? torque[i] : most;
    for (int i = 0; i < a->handling_curve_n && i < n; ++i) most = a->handling_curve_hi[i] > most ? a->handling_curve_hi[i] : most;
    int base[CAR_HANDLING_CURVE];
    const int bn = car_handling_base_curve(a->handling, base, CAR_HANDLING_CURVE);
    bool as_base = bn > 0;
    for (int i = 0; i < bn; ++i) most = base[i] > most ? base[i] : most;
    for (int i = 0; bn > 0 && i < n; ++i) as_base = as_base && torque[i] == base[i < bn ? i : bn - 1];
    const int top = drawing ? top_held : ((most * 6 / 5 + 49) / 50) * 50;   // it does not move while the mouse draws

    ImGui::AlignTextToFramePadding();
    ImGui::Text("Torque curve, %d to %d rpm, up to %d", start, start + (n - 1) * CAR_HANDLING_RPM_STEP, top);
    ImGui::SameLine();
    help_marker(bn > 0 ? "The torque at every 200 rpm. Drag over the plot to draw it; Power scales the whole curve. The green line is the base car's, the faint band is the eight cars of the game, amber points are outside it."
                       : "The torque at every 200 rpm. Drag over the plot to draw it; Power scales the whole curve. The faint band is the eight cars of the game, amber points are outside it.");
    if (bn > 0) {
        ImGui::SameLine();
        ImGui::BeginDisabled(as_base);
        if (ImGui::SmallButton("Base curve")) {
            char why[APP_MSG];
            written(a, car_handling_curve_to_base(a->handling, why, sizeof why), why);
        }
        ui_probe("handling_base_curve");
        ImGui::EndDisabled();
        why_disabled(as_base ? "Already the base car's curve" : nullptr);
    }

    const ImVec2 from = ImGui::GetCursorScreenPos(), size(ImGui::GetContentRegionAvail().x, 140.0f);
    ImGui::InvisibleButton("##curve", size);
    ui_probe("handling_curve");
    const ImVec2 to(from.x + size.x, from.y + size.y);
    if (ImGui::IsItemActivated()) {
        for (int i = 0; i < n; ++i) held[i] = torque[i];
        drawing = true, last = -1, top_held = top;
    }
    if (drawing && ImGui::IsItemActive()) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const int i = (int)lroundf(clamp01((mouse.x - from.x) / size.x) * (float)(n - 1));
        const int v = (int)lroundf((1.0f - clamp01((mouse.y - from.y) / size.y)) * (float)top);
        const int was = last < 0 ? i : last, at_was = last < 0 ? v : held[last];
        for (int k = was < i ? was : i; k <= (was < i ? i : was); ++k)   // a fast stroke skips points: they take the line between
            held[k] = i == was ? v : at_was + (v - at_was) * (k - was) / (i - was);
        last = i;
    }
    if (drawing && ImGui::IsItemDeactivated()) {
        char why[APP_MSG];
        written(a, car_handling_set_curve(a->handling, held, n, why, sizeof why), why);
        drawing = false;
    }

    const int *shown = drawing ? held : torque;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(from, to, ImGui::GetColorU32(ImGuiCol_FrameBg));
    const auto at = [&](int i, int v) { return ImVec2(from.x + size.x * (float)i / (float)(n - 1), to.y - size.y * clamp01((float)v / (float)top)); };
    for (int i = 0; i + 1 < a->handling_curve_n && i + 1 < n; ++i)
        draw->AddQuadFilled(at(i, a->handling_curve_hi[i]), at(i + 1, a->handling_curve_hi[i + 1]), at(i + 1, a->handling_curve_lo[i + 1]), at(i, a->handling_curve_lo[i]), IM_COL32(120, 200, 255, 40));
    for (int i = 0; i + 1 < bn && i + 1 < n; ++i) draw->AddLine(at(i, base[i]), at(i + 1, base[i + 1]), BASE_COLOUR, 1.5f);
    for (int i = 0; i < n; ++i) {
        const bool outside = i < a->handling_curve_n && (shown[i] < a->handling_curve_lo[i] || shown[i] > a->handling_curve_hi[i]);
        if (i + 1 < n) draw->AddLine(at(i, shown[i]), at(i + 1, shown[i + 1]), IM_COL32(230, 230, 230, 255), 1.5f);
        draw->AddCircleFilled(at(i, shown[i]), 2.5f, outside ? IM_COL32(255, 184, 51, 255) : IM_COL32(120, 200, 255, 255));
    }
}

static void setting_row(App *a, int id)
{
    double value;
    if (!car_handling_get(a->handling, id, &value)) return;
    static int held = -1;   // the slider under the mouse and what it shows before it is written
    static double held_value;
    double base = 0;
    const bool has_base = car_handling_base(a->handling) != nullptr;
    const bool based = has_base && car_handling_base_get(a->handling, id, &base);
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
    const float after = ImGui::CalcTextSize("(?)").x + ImGui::GetStyle().ItemSpacing.x
                        + (has_base ? ImGui::CalcTextSize("Base").x + 2 * ImGui::GetStyle().FramePadding.x + ImGui::GetStyle().ItemSpacing.x : 0.0f);
    ImGui::SetNextItemWidth(-after);
    if (outside) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.72f, 0.2f, 1.0f));
    ImGui::SliderScalar("##value", ImGuiDataType_Double, &value, &info->min, &info->max, format, ImGuiSliderFlags_AlwaysClamp);
    if (outside) ImGui::PopStyleColor();
    char probe[32];
    snprintf(probe, sizeof probe, "handling_%s", KEYS[id]);
    ui_probe(probe);
    if (ImGui::IsItemActive()) held = id, held_value = value;
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        char why[APP_MSG];
        written(a, car_handling_set(a->handling, id, value, why, sizeof why), why);
    }
    if (ImGui::IsItemDeactivated()) held = -1;
    if (ranged && info->max > info->min) {   // where the eight cars of the game are, faint over the slider
        const ImVec2 from = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
        const float w = to.x - from.x, span = (float)(info->max - info->min);
        const float x0 = from.x + w * clamp01((float)(lo - info->min) / span), x1 = from.x + w * clamp01((float)(hi - info->min) / span);
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(x0, to.y - 3.0f), ImVec2(x1 > x0 + 2.0f ? x1 : x0 + 2.0f, to.y), IM_COL32(120, 200, 255, 110));
    }
    if (based && info->max > info->min) {   // where the base car is
        const ImVec2 from = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
        const float x = from.x + (to.x - from.x) * clamp01((float)((base - info->min) / (info->max - info->min)));
        ImGui::GetWindowDrawList()->AddLine(ImVec2(x, from.y), ImVec2(x, to.y), BASE_COLOUR, 2.0f);
    }
    char help[640];
    if (ranged) {
        char range[96];
        snprintf(range, sizeof range, format, lo);
        snprintf(help, sizeof help, "%s\nThe eight cars of the game: %s to ", info->help, range);
        snprintf(range, sizeof range, format, hi);
        snprintf(help + strlen(help), sizeof help - strlen(help), "%s.", range);
    } else
        snprintf(help, sizeof help, "%s", info->help);
    char text[64] = "";
    if (based) {
        snprintf(text, sizeof text, format, base);
        snprintf(help + strlen(help), sizeof help - strlen(help), "\nThe base car (%s): %s.", car_handling_base(a->handling), text);
    }
    ImGui::SameLine();
    help_marker(help);
    if (based) {
        const bool same = car_handling_at_base(a->handling, id) != 0;
        ImGui::SameLine();
        ImGui::BeginDisabled(same);
        if (ImGui::SmallButton("Base")) {
            char why[APP_MSG];
            written(a, car_handling_to_base(a->handling, id, why, sizeof why), why);
        }
        snprintf(probe, sizeof probe, "handling_base_%s", KEYS[id]);
        ui_probe(probe);
        ImGui::EndDisabled();
        why_disabled(same ? "Already as the base car has it" : nullptr);
    }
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
    handling_load(a);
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
            if (group == CH_GROUP_ENGINE) curve_plot(a);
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

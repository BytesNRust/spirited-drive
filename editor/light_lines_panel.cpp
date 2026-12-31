// The Track light window's line lists: the Lamps, Brightness and Tone, and their "Copy to..." (light_track_panel.cpp shows them).
#include "panels.h"
#include "light_track_ui.h"

#include "help_marker.h"
#include "light_strip_bar.h"
#include "table_fit.h"
#include "ui_probe.h"
#include <imgui_internal.h>   // GetActiveID
#include "light_strip.h"
extern "C" {
#include "light_rows.h"
}

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace lt;

// drops the i-th line of a kind at the time shown; a refusal shows its reason
void lt::remove_line(App *a, int kind, int i)
{
    char why[LT_WHY];
    if (light_track_remove(&file_of(a), time_of(a), kind, i, why, sizeof why)) edited(a);
    else refused(a, why);
}

namespace {

// ---- Lamps -------------------------------------------------------------------------------------------------------------------------------------------------------------------

// the lamp's strip: none (the lamp stands as it did before strips), all, left, right or road; a run of points the file has (pA pB) is shown as it is and kept until another is chosen
bool lamp_strip_combo(LightTrackLamp *l)
{
    struct Choice { const char *label; unsigned mask; };
    static const Choice CHOICES[] = { { "all", LT_ALL_POINTS }, { "left", LT_STRIP_LEFT }, { "right", LT_STRIP_RIGHT }, { "road", LT_STRIP_ROAD } };
    char custom[48] = "";
    const char *shown = "none";
    if (l->has_strip) {
        shown = nullptr;
        for (const Choice &c : CHOICES)
            if (c.mask == (l->mask & LT_ALL_POINTS)) shown = c.label;
        if (shown == nullptr) {
            light_strip_text(l->mask, custom, sizeof custom);
            shown = custom[0] != '\0' ? custom : "points";
        }
    }
    bool changed = false;
    ImGui::SetNextItemWidth(table_fit_cell());
    if (ImGui::BeginCombo("##strip", shown)) {
        if (ImGui::Selectable("none", !l->has_strip) && l->has_strip) l->has_strip = 0, l->mask = 0, changed = true;
        ui_probe("strip_none");
        for (const Choice &c : CHOICES) {
            if (ImGui::Selectable(c.label, l->has_strip && c.mask == (l->mask & LT_ALL_POINTS))) l->has_strip = 1, l->mask = c.mask, changed = true;
            char name[16];
            snprintf(name, sizeof name, "strip_%s", c.label);
            ui_probe(name);
        }
        ImGui::EndCombo();
    }
    ui_probe("strip");
    return changed;
}

// a night file has hundreds of lamps: the list is folded, with its count, and scrolls inside its own box
// ---- Copy to... ----------------------------------------------------------------------------------------------------------------------------------------------------------

// whether line `index` of the open time is one the last Copy to... made or changed (until the file is edited again)
bool copy_marked(const App *a, int kind, int index)
{
    const LightUi &ui = a->light;
    if (ui.copy_mark_kind != kind || ui.copy_mark_edits != ui.file_edits || !((ui.copy_mark_times >> time_of(a)) & 1u)) return false;
    unsigned key[3];
    return light_track_copy_key(&ui.session.file, kind, time_of(a), index, key) && memcmp(key, ui.copy_mark_key, sizeof key) == 0;
}

// a tint over the row just drawn (from `top` to the cursor) when it is a copied line
void copy_tint(const App *a, int kind, int index, ImVec2 top)
{
    if (!copy_marked(a, kind, index)) return;
    const ImVec2 end(top.x + ImGui::GetContentRegionAvail().x, ImGui::GetCursorScreenPos().y);
    ImGui::GetWindowDrawList()->AddRectFilled(top, end, IM_COL32(255, 190, 60, 40));
}

}   // namespace

// the "Copy to..." button of a row and its menu: the other times, each with a mark (nothing: the line would be added; "has it": the same line is there; "differs": the same key with another value), then
// All others. The marks are worked out while the menu is open, in memory.
void lt::copy_menu(App *a, int kind, int index, const char *title)
{
    char button[32];
    snprintf(button, sizeof button, "%s###copybutton", title);
    if (ImGui::SmallButton(button)) ImGui::OpenPopup("##copyto");
    ui_probe("copy");
    if (!ImGui::BeginPopup("##copyto")) return;
    LightTrackCopyPlan plan;
    char why[LT_WHY];
    const int here = time_of(a);
    const bool planned = light_track_copy_plan(&file_of(a), kind, here, index, 0xfu, &plan, why, sizeof why) != 0;
    for (int t = 0; t < LT_TIMES; ++t) {
        if (t == here) continue;
        const char *name = light_ui_time_name(t);
        if (ImGui::Selectable(name, false, ImGuiSelectableFlags_None, ImVec2(120, 0)) && planned) {
            app_light_copy(a, kind, index, 1u << t, 0);
            ImGui::CloseCurrentPopup();
        }
        char probe[24];
        snprintf(probe, sizeof probe, "copy_%s", name);
        ui_probe(probe);
        if (!planned) continue;
        ImGui::SameLine();
        if (plan.to[t].action == LT_COPY_SAME) ImGui::TextDisabled("has it");
        else if (plan.to[t].action == LT_COPY_CLASH) ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.2f, 1.0f), "differs");
    }
    ImGui::Separator();
    if (ImGui::Selectable("All others") && planned) {
        app_light_copy(a, kind, index, 0xfu & ~(1u << here), 0);
        ImGui::CloseCurrentPopup();
    }
    ui_probe("copy_all");
    ImGui::EndPopup();
}

namespace {

const char *kind_word(int kind) { return kind == LT_COPY_RETOUCHES ? "retouches" : kind == LT_BRIGHTNESS ? "brightness" : kind == LT_TONE ? "tone" : kind == LT_ROWS ? "rows" : kind == LT_PAINT ? "paint" : "lamp"; }

}   // namespace

// the window that asks only when a copy would change a line that is there: Replace changes those and adds the rest, Skip only adds, Cancel touches nothing
void lt::copy_modal(App *a)
{
    LightUi &ui = a->light;
    static const char TITLE[] = "Copy to other moments";
    if (!ui.copy_pending) return;
    if (!ImGui::IsPopupOpen(TITLE)) ImGui::OpenPopup(TITLE);
    if (!ImGui::BeginPopupModal(TITLE, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;
    char key[64];
    light_track_copy_key_text(&file_of(a), ui.copy_plan.kind, ui.copy_plan.from_time, ui.copy_plan.index, key, sizeof key);
    ImGui::Text("Copy %s %s", kind_word(ui.copy_plan.kind), key);
    char mine[64];
    light_track_copy_value_text(&file_of(a), ui.copy_plan.kind, ui.copy_plan.from_time, ui.copy_plan.index, mine, sizeof mine);
    for (int t = 0; t < LT_TIMES; ++t) {
        const LightTrackCopyTime &to = ui.copy_plan.to[t];
        char theirs[64];
        if (to.action == LT_COPY_CLASH && ui.copy_plan.kind == LT_COPY_RETOUCHES)
            ImGui::Text("  %s: differs at %d painted node%s and %d node%s of Rows values", light_ui_time_name(t), to.clash, to.clash == 1 ? "" : "s", to.overlaps, to.overlaps == 1 ? "" : "s");
        else if (to.action == LT_COPY_CLASH && ui.copy_plan.kind == LT_PAINT) ImGui::Text("  %s: %d node%s painted differently", light_ui_time_name(t), to.clash, to.clash == 1 ? "" : "s");
        else if (to.action == LT_COPY_CLASH && light_track_copy_value_text(&file_of(a), ui.copy_plan.kind, t, to.clash, theirs, sizeof theirs))
            ImGui::Text("  %s: %s  ->  %s", light_ui_time_name(t), theirs, mine);
        else if (to.action == LT_COPY_ADD) ImGui::Text("  %s: will be added", light_ui_time_name(t));
        else if (to.action == LT_COPY_SAME) ImGui::TextDisabled("  %s: has it", light_ui_time_name(t));
    }
    if (ImGui::Button("Replace")) app_light_copy_answer(a, 1), ImGui::CloseCurrentPopup();
    ui_probe("copy_replace");
    ImGui::SameLine();
    if (ImGui::Button("Skip")) app_light_copy_answer(a, 2), ImGui::CloseCurrentPopup();
    ui_probe("copy_skip");
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) app_light_copy_answer(a, 3), ImGui::CloseCurrentPopup();
    ui_probe("copy_cancel");
    ImGui::EndPopup();
}

void lt::lamp_rows(App *a)
{
    LightTrack &f = file_of(a);
    char why[LT_WHY];
    const int count = light_track_count(&f, time_of(a), LT_LAMP);
    help_marker("A lamp lights the road around its node: its light in percent, its colour (empty: the game's), its radius in nodes (empty: the game's). A lamp is allowed at every time, not "
                "only at night (a neon, a shop window). The game takes 2048 at most. Its strip is the part of the road it stands over: all, left, right or road (none: where it stood before strips). A run of points typed in the file is kept as it is.");
    int remove = -1;
    if (count > 0 && ImGui::BeginChild("##lamplist", ImVec2(0, 220), ImGuiChildFlags_Borders)) {
        static const FitColumn lamp_cols[7] = { { "", 48.0f }, { "Node", 40.0f }, { "Light %", 0.0f }, { "Colour", 0.0f }, { "Radius", 0.0f }, { "Strip", 70.0f }, { "", 64.0f } };   // Remove first, then what each cell needs; the last is Copy to...
        if (table_fit_begin("##lamps", lamp_cols, 7, 0.0f)) {
            ImGui::TableHeadersRow();
            // a night file has hundreds of lamps and each row is found by its number in the file: only the rows in view are drawn
            ImGuiListClipper clipper;
            clipper.Begin(count, ImGui::GetFrameHeight() + 2.0f * ImGui::GetStyle().CellPadding.y);
            while (clipper.Step())
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                LightTrackLamp l;
                if (!light_track_get_lamp(&f, time_of(a), i, &l)) continue;
                bool changed = false;
                ImGui::PushID(i);
                { char scope[16]; snprintf(scope, sizeof scope, "lamp%d", i); ui_probe_scope(scope); }
                ImGui::TableNextRow();
                if (copy_marked(a, LT_LAMP, i)) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(255, 190, 60, 60));
                ImGui::TableSetColumnIndex(1);
                changed = node_box("##node", &l.node, table_fit_cell()) || changed;
                ui_probe("node");
                go_there(a, l.node);
                ImGui::TableSetColumnIndex(2);
                {
                    int v = static_cast<int>(l.percent);
                    ImGui::SetNextItemWidth(table_fit_cell());
                    if (ImGui::InputInt("##pct", &v, 0, 0)) l.percent = non_negative(v), changed = true;
                    ui_probe("pct");
                }
                ImGui::TableSetColumnIndex(3);
                {
                    char hex[8] = "ffffff";
                    if (l.has_colour && strlen(l.colour) >= 6) snprintf(hex, sizeof hex, "%.6s", l.colour);
                    if (swatch("##colour", hex, sizeof hex)) l.has_colour = 1, snprintf(l.colour, sizeof l.colour, "%s", hex), changed = true;
                }
                ImGui::TableSetColumnIndex(4);
                {
                    double r = static_cast<double>(l.radius);
                    int has = l.has_radius;
                    if (optional_number("##radius", &has, &r, "%.0f", table_fit_cell())) l.has_radius = has, l.radius = has ? non_negative(static_cast<int>(r)) : 0, changed = true;
                }
                ImGui::TableSetColumnIndex(5);
                changed = lamp_strip_combo(&l) || changed;
                ImGui::TableSetColumnIndex(6);
                copy_menu(a, LT_LAMP, i);
                ImGui::TableSetColumnIndex(0);
                if (ImGui::Button("Remove")) remove = i;
                ui_probe("remove");
                ui_probe_scope("");
                ImGui::PopID();
                if (changed) {
                    if (light_track_set_lamp(&f, time_of(a), i, &l, why, sizeof why)) { edited(a); a->light.resort = 1; }
                    else refused(a, why);
                }
            }
            table_fit_end();
        }
    }
    if (count > 0) ImGui::EndChild();
    if (remove >= 0) remove_line(a, LT_LAMP, remove);
    const bool add_lamp = ImGui::Button("Add lamp");
    ui_probe("add_lamp");
    if (add_lamp) {
        LightTrackLamp l;
        memset(&l, 0, sizeof l);
        l.node = static_cast<unsigned>(a->light.node);
        l.percent = 100;
        l.inside = light_track_in_tunnel(&f, l.node);   // added on a tunnel's row: it stands under the roof
        if (light_track_set_lamp(&f, time_of(a), -1, &l, why, sizeof why)) edited(a);
        else refused(a, why);
    }
}

namespace {

// ---- Retouches ---------------------------------------------------------------------------------------------------------------------------------------------------------------

// a line's strip on one button, its bar in a popup under it: the list's lines take one row each
bool strip_button(unsigned *mask)
{
    char text[48];
    if (!light_strip_text(*mask, text, sizeof text)) snprintf(text, sizeof text, "none");
    char label[64];
    snprintf(label, sizeof label, "%s###stripbutton", text);
    if (ImGui::Button(label, ImVec2(52.0f, 0.0f))) ImGui::OpenPopup("##strippop");
    ui_probe("strip");
    ImGui::SetNextWindowSize(ImVec2(300.0f, 0.0f));
    if (!ImGui::BeginPopup("##strippop")) return false;
    const bool changed = light_strip_bar("##strip", mask);
    ImGui::EndPopup();
    return changed;
}

}   // namespace

void lt::brightness_rows(App *a)
{
    LightTrack &f = file_of(a);
    char why[LT_WHY];
    const int count = light_track_count(&f, time_of(a), LT_BRIGHTNESS);
    help_marker("Brightness: from node, to node, percent. The light of those nodes is multiplied by the percent (100 is as it is), over the strip of the row you pick: All, Left, Right, "
                "Road, or points dragged on the bar (C is the centre point, then the ten points out to each side). Light is kept per point and blended, so the edges of one strip "
                "are soft. A later line over the same nodes is applied after an earlier one.");
    const bool add_bright = ImGui::Button("Add brightness");
    ui_probe("add_brightness");
    if (add_bright) {
        const unsigned node = static_cast<unsigned>(a->light.node), last = last_node(a);
        const LightTrackBrightness b = { node, node + 50 < last ? node + 50 : last, 100, LT_ALL_POINTS };
        if (light_track_set_brightness(&f, time_of(a), -1, &b, why, sizeof why)) edited(a);
        else refused(a, why);
    }
    int remove = -1;
    for (int i = 0; i < count; ++i) {
        LightTrackBrightness b;
        if (!light_track_get_brightness(&f, time_of(a), i, &b)) continue;
        int v[3] = { static_cast<int>(b.from), static_cast<int>(b.to), static_cast<int>(b.percent) };
        bool changed = false;
        ImGui::PushID(i);
        const ImVec2 row_top = ImGui::GetCursorScreenPos();
        { char scope[24]; snprintf(scope, sizeof scope, "%s%d", "brightness", i); ui_probe_scope(scope); }
        ImGui::SetNextItemWidth(38.0f);
        changed = ImGui::InputInt("##from", &v[0], 0, 0) || changed;
        ui_probe("from");
        go_there(a, b.from);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(38.0f);
        changed = ImGui::InputInt("##to", &v[1], 0, 0) || changed;
        go_there(a, b.to);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(32.0f);
        changed = ImGui::InputInt("##pct", &v[2], 0, 0) || changed;
        ImGui::SameLine();
        changed = strip_button(&b.mask) || changed;
        ImGui::SameLine();
        if (ImGui::SmallButton("x")) remove = i;
        ui_probe("remove");
        ImGui::SameLine();
        copy_menu(a, LT_BRIGHTNESS, i, "Copy");
        ui_probe_scope("");
        copy_tint(a, LT_BRIGHTNESS, i, row_top);
        ImGui::PopID();
        if (changed) {
            if (b.mask == 0) {   // nothing picked: the strip stays the old one until a point is
                refused(a, "pick at least one point of the row");
                continue;
            }
            b.from = non_negative(v[0]), b.to = non_negative(v[1]), b.percent = non_negative(v[2]);
            if (light_track_set_brightness(&f, time_of(a), i, &b, why, sizeof why)) { edited(a); a->light.resort = 1; }
            else refused(a, why);
        }
    }
    if (remove >= 0) remove_line(a, LT_BRIGHTNESS, remove);
}

void lt::tone_rows(App *a)
{
    LightTrack &f = file_of(a);
    char why[LT_WHY];
    const int count = light_track_count(&f, time_of(a), LT_TONE);
    help_marker("Tone: nodes from..to are seen through a colour at a strength 0 to 100, over the strip of the row you pick (as Brightness). A track has 16 different colour and strength "
                "pairs per time at most, and each is exact: a polygon takes it when all four of its corners have it.");
    int remove = -1;
    for (int i = 0; i < count; ++i) {
        LightTrackTone t;
        if (!light_track_get_tone(&f, time_of(a), i, &t)) continue;
        int v[3] = { static_cast<int>(t.from), static_cast<int>(t.to), static_cast<int>(t.percent) };
        bool changed = false;
        ImGui::PushID(i);
        const ImVec2 row_top = ImGui::GetCursorScreenPos();
        { char scope[24]; snprintf(scope, sizeof scope, "%s%d", "tone", i); ui_probe_scope(scope); }
        ImGui::SetNextItemWidth(70.0f);
        changed = ImGui::InputInt("##from", &v[0], 0, 0) || changed;
        ui_probe("from");
        go_there(a, t.from);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70.0f);
        changed = ImGui::InputInt("##to", &v[1], 0, 0) || changed;
        go_there(a, t.to);
        ImGui::SameLine();
        changed = swatch("##colour", t.colour, sizeof t.colour) || changed;
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70.0f);
        changed = ImGui::InputInt("##pct", &v[2], 0, 0) || changed;
        ImGui::SameLine();
        if (ImGui::Button("Remove")) remove = i;
        ui_probe("remove");
        ImGui::SameLine();
        copy_menu(a, LT_TONE, i);
        changed = light_strip_bar("##strip", &t.mask) || changed;
        ui_probe_scope("");
        copy_tint(a, LT_TONE, i, row_top);
        ImGui::Separator();
        ImGui::PopID();
        if (changed) {
            if (t.mask == 0) {
                refused(a, "pick at least one point of the row");
                continue;
            }
            t.from = non_negative(v[0]), t.to = non_negative(v[1]), t.percent = non_negative(v[2]);
            if (light_track_set_tone(&f, time_of(a), i, &t, why, sizeof why)) { edited(a); a->light.resort = 1; }
            else refused(a, why);
        }
    }
    if (remove >= 0) remove_line(a, LT_TONE, remove);
    const bool add_tone = ImGui::Button("Add tone");
    ui_probe("add_tone");
    if (add_tone) {
        const unsigned node = static_cast<unsigned>(a->light.node), last = last_node(a);
        LightTrackTone t;
        memset(&t, 0, sizeof t);
        t.from = node, t.to = node + 50 < last ? node + 50 : last, t.mask = LT_ALL_POINTS, t.percent = 50;
        snprintf(t.colour, sizeof t.colour, "ffe080");
        if (light_track_set_tone(&f, time_of(a), -1, &t, why, sizeof why)) edited(a);
        else refused(a, why);
    }
}


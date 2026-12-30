// The Track light window's lists on the new one-file-a-track format (light_track.h): the Sun of the time, the Tunnels (the track's tunnel facts with the time's look of each), the
// Lamps, and the Retouches (Brightness and Tone, each over a node range and a strip of the row). Every edit goes through the model, which checks the whole file with the game's
// rules: a refused value shows the rule in the window's error line and changes nothing. Called from light_panel.cpp. Here: the Sun, the Tunnels and the tab
// bar; the Lamps, Brightness and Tone are in light_lines_panel.cpp, the Rows in light_rows_panel.cpp.
#include "panels.h"
#include "light_track_ui.h"

#include "help_marker.h"
#include "light_strip_bar.h"
#include "table_fit.h"
#include "ui_probe.h"
#include <imgui_internal.h>   // GetActiveID
#include "light_strip.h"
extern "C" {
#include "light_band.h"
#include "light_rows.h"
}

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace lt {

// a change of the lists: the widget that made it names it, so the keys of one number and a slider's drag are one Undo
void edited(App *a)
{
    a->light.gesture = ImGui::GetActiveID();
    app_light_touch(a);
    a->light.gesture = 0;
}

// a line's node number clicked: the photo goes there (the Rows list does the same with its node)
void go_there(App *a, unsigned node)
{
    if (ImGui::IsItemActivated()) app_light_set_node(a, static_cast<long>(node));
}

void refused(App *a, const char *why)
{
    snprintf(a->light.error, sizeof a->light.error, "%s", why);
}

LightTrack &file_of(App *a)
{
    return a->light.session.file;
}

int time_of(const App *a)
{
    return a->light.time;   // 0..3 = LT_TIME_A..N
}

unsigned last_node(const App *a)
{
    return a->light.session.nodes > 0 ? a->light.session.nodes - 1 : 0;
}

unsigned non_negative(int v)
{
    return static_cast<unsigned>(v < 0 ? 0 : v);
}

// "RRGGBB" to three floats 0..1; false for anything else
bool hex_to_rgb(const char *hex, float rgb[3])
{
    if (strlen(hex) != 6) return false;
    char *end = nullptr;
    const unsigned long v = strtoul(hex, &end, 16);
    if (*end != '\0') return false;
    rgb[0] = static_cast<float>((v >> 16) & 0xff) / 255.0f;
    rgb[1] = static_cast<float>((v >> 8) & 0xff) / 255.0f;
    rgb[2] = static_cast<float>(v & 0xff) / 255.0f;
    return true;
}

void rgb_to_hex(const float rgb[3], char *out, size_t cap)
{
    unsigned c[3];
    for (int k = 0; k < 3; ++k) c[k] = static_cast<unsigned>(rgb[k] * 255.0f + 0.5f) & 0xff;
    snprintf(out, cap, "%02x%02x%02x", c[0], c[1], c[2]);
}

// a colour swatch that opens the picker; true when the colour changed (`hex` then holds six digits)
bool swatch(const char *id, char *hex, size_t cap)
{
    float rgb[3] = { 1, 1, 1 };
    hex_to_rgb(hex, rgb);
    if (!ImGui::ColorEdit3(id, rgb, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_PickerHueWheel)) return false;
    rgb_to_hex(rgb, hex, cap);
    return true;
}

// an optional number: an empty box is "not set" (the value is the default's), a number sets it. The box keeps what is typed while it is being edited. True when the value changed.
bool optional_number(const char *id, int *has, double *value, const char *format, float width, const char *hint)
{
    static char kept[24];        // what is typed in the box being edited (one box at a time is)
    static ImGuiID editing = 0;
    char text[24];
    const ImGuiID me = ImGui::GetID(id);
    if (editing == me) snprintf(text, sizeof text, "%s", kept);
    else if (*has) snprintf(text, sizeof text, format, *value);
    else text[0] = '\0';
    ImGui::SetNextItemWidth(width);
    const bool typed = ImGui::InputTextWithHint(id, hint, text, sizeof text, ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll);
    if (ImGui::IsItemActive()) editing = me, snprintf(kept, sizeof kept, "%s", text);
    else if (editing == me) editing = 0;
    if (!typed) return false;
    if (text[0] == '\0') {
        const bool was = *has != 0;
        *has = 0;
        return was;
    }
    char *end = nullptr;
    const double v = strtod(text, &end);
    if (end == text || *end != '\0') return false;   // "-" or "1." on the way to a number
    if (*has && *value == v) return false;
    *has = 1, *value = v;
    return true;
}

bool node_box(const char *id, unsigned *node, float width)
{
    int v = static_cast<int>(*node);
    ImGui::SetNextItemWidth(width);
    if (!ImGui::InputInt(id, &v, 0, 0)) return false;
    *node = non_negative(v);
    return true;
}

}   // namespace lt

namespace {

using namespace lt;

// ---- Sun ---------------------------------------------------------------------------------------------------------------------------------------------------------------------

// the compass: north up, the arrow the way the light comes from (a long one for a low sun)
void sun_dial(const LightTrackSun &s)
{
    const float size = 76.0f;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(size, size));
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 mid(origin.x + size * 0.5f, origin.y + size * 0.5f);
    const float r = size * 0.5f - 3.0f;
    draw->AddCircle(mid, r, ImGui::GetColorU32(ImGuiCol_Border), 32);
    draw->AddText(ImVec2(mid.x - 3.0f, origin.y - 2.0f), ImGui::GetColorU32(ImGuiCol_TextDisabled), "N");
    if (!s.has_azimuth) return;
    const float az = static_cast<float>(s.azimuth) * 0.01745329f;
    const float el = s.has_elevation ? static_cast<float>(s.elevation) * 0.01745329f : 0.35f;
    const float len = r * (0.25f + 0.75f * cosf(el < 0 ? 0.0f : el));
    const ImVec2 tip(mid.x + sinf(az) * len, mid.y - cosf(az) * len);
    draw->AddLine(mid, tip, ImGui::GetColorU32(ImVec4(1.0f, 0.8f, 0.2f, 1.0f)), 2.5f);
    draw->AddCircleFilled(tip, 4.0f, ImGui::GetColorU32(ImVec4(1.0f, 0.8f, 0.2f, 1.0f)));
}

// one of the sun's numbers: a slider while it is set, "Auto" (the generator's own) while not
bool sun_part(const char *label, int *has, double *value, float lo, float hi, const char *format, float auto_value, const char *auto_unit)
{
    char auto_text[32];   // what "auto" is: the generator's own value, as the game takes it at this time ("auto: 90 deg"); auto_unit is a printf text, a percent sign doubled
    char auto_format[40];
    snprintf(auto_text, sizeof auto_text, "%.0f", static_cast<double>(auto_value));
    snprintf(auto_format, sizeof auto_format, "auto: %s %s", auto_text, auto_unit);
    bool changed = false;
    ImGui::PushID(label);
    ui_probe_scope(label);
    bool set = *has != 0;
    const bool ticked = ImGui::Checkbox("##set", &set);
    ui_probe("tick");
    if (ticked) {
        *has = set ? 1 : 0;
        if (set) *value = auto_value;
        changed = true;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!set);
    float v = static_cast<float>(*value);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::SliderFloat("##v", &v, lo, hi, set ? format : auto_format)) *value = static_cast<double>(v), changed = true;
    ui_probe("slider");
    ImGui::EndDisabled();
    ui_probe_scope("");
    ImGui::PopID();
    return changed;
}

void sun_rows(App *a)
{
    LightTrack &f = file_of(a);
    char why[LT_WHY];
    LightTrackSun s;
    memset(&s, 0, sizeof s);
    const int existing = light_track_get_sun(&f, time_of(a), &s);
    help_marker("The light's direction (compass: north up, the arrow points to where the light comes from), its height above the horizon, and the shadow strength: the light left in "
                "full shadow, in percent (100 is no shadow). A part that is not ticked is the generator's own (the direction from the sky's glow). At night this is the moon, with no shadow "
                "by default. Shadows fall only in a clear race, never in fog, rain, storm or snow. The picture follows every change.");
    bool changed = false;
    sun_dial(s);
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::TextUnformatted("Direction");
    LightTrackSun autos;   // the generator's own sun at this time: shown as "auto" and where a ticked part starts
    light_track_sun_auto(time_of(a), &autos);
    changed = sun_part("azimuth", &s.has_azimuth, &s.azimuth, 0.0f, 360.0f, "%.0f deg", static_cast<float>(autos.azimuth), "deg") || changed;
    ImGui::TextUnformatted("Height");
    changed = sun_part("elevation", &s.has_elevation, &s.elevation, -90.0f, 90.0f, "%.0f deg", static_cast<float>(autos.elevation), "deg") || changed;
    ImGui::TextUnformatted("Shadow strength");
    changed = sun_part("shadow", &s.has_shadow, &s.shadow, 0.0f, 100.0f, "%.0f %%", static_cast<float>(autos.shadow), "%%") || changed;
    ImGui::EndGroup();
    if (changed) {
        if (!s.has_azimuth && !s.has_elevation && !s.has_shadow) {   // everything auto again: the time has no sun line (the generator's own)
            if (existing && !light_track_remove(&f, time_of(a), LT_SUN, 0, why, sizeof why)) refused(a, why);
            else if (existing) edited(a);
            return;
        }
        if (light_track_set_sun(&f, time_of(a), &s, why, sizeof why)) edited(a);
        else refused(a, why);
    }
}

// ---- Tunnels -----------------------------------------------------------------------------------------------------------------------------------------------------------------

bool look_is_empty(const LightTrackLook &v)
{
    return !v.has_light && !v.has_colour && !v.has_lamps && !v.has_lamp_colour && !v.has_reach && !v.has_walls;
}

// writes a look the row edited at `time`: a new line when `index` is -1, a line with nothing left in it is dropped
void put_look(App *a, int time, int index, const LightTrackLook &v)
{
    char why[LT_WHY];
    LightTrack &f = file_of(a);
    if (look_is_empty(v) && v.has_nodes) {
        if (index >= 0 && !light_track_remove(&f, time, LT_LOOK, index, why, sizeof why)) return refused(a, why);
        return edited(a);
    }
    if (light_track_set_look(&f, time, index, &v, why, sizeof why)) edited(a);
    else refused(a, why);
}

// a cell of the Tunnels table: the look's value `which` (0 Light %, 1 Lamps %, 2 Reach, 3 Colour, 4 Walls %) at one time; true when it changed. A hall takes no Light % or Colour.
// `inherited`: the colour a look with none of its own shows (the default row's at this time, as factors; white when it has none either); `xname` names the reset button for the tests
bool value_cell(LightTrackLook &v, int which, bool hall, bool open_time, const LightTrackShown &shown, const char *xname)
{
    if (open_time) ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, IM_COL32(60, 90, 140, 80));
    if (hall && (which == 0 || which == 3 || which == 4)) {
        ImGui::TextDisabled("--");
        return false;
    }
    if (which != 3) {   // an empty cell shows, grey, what the game uses there: the default row's value, else its own
        int *const has = which == 0 ? &v.has_light : which == 1 ? &v.has_lamps : which == 2 ? &v.has_reach : &v.has_walls;
        double *const value = which == 0 ? &v.light : which == 1 ? &v.lamps : which == 2 ? &v.reach : &v.walls;
        const double used = which == 0 ? shown.light : which == 1 ? shown.lamps : which == 2 ? shown.reach : shown.walls;
        char hint[24];
        snprintf(hint, sizeof hint, which == 2 ? "%.2g" : light_track_cell_format(used), used);
        return optional_number("##value", has, value, which == 2 ? "%g" : light_track_cell_format(*value), table_fit_cell(), hint);
    }
    bool changed = false;
    float rgb[3] = { shown.rgb[0], shown.rgb[1], shown.rgb[2] };
    if (v.has_colour) light_track_colour_rgb(v.colour, rgb);   // its own, whatever form the file wrote (RRGGBB or r/g/b, with a strength)
    const bool taken = !v.has_colour;   // the default row's, not its own: shaded
    const bool picked = ImGui::ColorEdit3("##value", rgb, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_PickerHueWheel);
    // shaded by a veil over the swatch: a faded Alpha round ColorEdit3 also draws its picker faint, which looks dead
    if (taken) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(ImGuiCol_WindowBg, 0.55f));
    if (picked) {
        char hex[8];
        rgb_to_hex(rgb, hex, sizeof hex);
        v.has_colour = 1, snprintf(v.colour, sizeof v.colour, "%s", hex), changed = true;
    }
    if (!v.has_colour && ImGui::IsItemHovered()) {
        char hex[8];
        rgb_to_hex(shown.rgb, hex, sizeof hex);
        ImGui::SetTooltip("Default colour (%s): this tunnel takes the default row's. Pick one to give it its own.", hex);
    }
    if (v.has_colour) {
        ImGui::SameLine();
        if (ImGui::SmallButton("x")) v.has_colour = 0, changed = true;
        ui_probe(xname);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Back to the default colour");
    }
    return changed;
}

// whether a value acts on nothing: Reach, and a hall's Lamps, only act on the pools under lamp textures (a plain tunnel's Lamps also sets the car's blink)
bool cell_inert(App *a, int which, bool nodes, unsigned from, unsigned to, bool hall)
{
    if (which != 2 && !(which == 1 && hall)) return false;
    if (nodes) return !light_pools_in(&a->light.pools, from, to);
    LightTrackTunnel t;   // the default row: every tunnel of the track
    for (int i = 0; light_track_get_tunnel(&file_of(a), i, &t); ++i)
        if (light_pools_in(&a->light.pools, t.from, t.to)) return false;
    return a->light.pools.known != 0;
}

// the four value cells of a row (Dawn, Day, Dusk, Night): the look of that time is read, the cell edited, and the look written at that time. `look[t]` is the look's index there (-1: none yet; the row's nodes
// make a new one), `nodes` 0 for the default row.
void value_cells(App *a, const int look[LT_TIMES], bool nodes, unsigned from, unsigned to, bool hall, int first_column)
{
    static const char *const CELL[LT_TIMES] = { "dawn", "day", "dusk", "night" };
    static const char *const XCELL[LT_TIMES] = { "dawn_x", "day_x", "dusk_x", "night_x" };
    LightTrack &f = file_of(a);
    LightTrackShown shown[LT_TIMES];
    for (int t = 0; t < LT_TIMES; ++t) {
        light_track_shown_default(&f, t, &shown[t]);
        if (!nodes) shown[t].rgb[0] = shown[t].rgb[1] = shown[t].rgb[2] = 1.0f;   // the default row's own box, with no colour
    }
    const bool inert = cell_inert(a, a->light.tunnel_show, nodes, from, to, hall);
    for (int t = 0; t < LT_TIMES; ++t) {
        LightTrackLook v;
        memset(&v, 0, sizeof v);
        if (look[t] >= 0) light_track_get_look(&f, t, look[t], &v);
        else if (nodes) v.has_nodes = 1, v.from = from, v.to = to;
        ImGui::TableSetColumnIndex(first_column + t);
        ImGui::PushID(t);
        ImGui::BeginDisabled(inert);
        const bool changed = value_cell(v, a->light.tunnel_show, hall, t == time_of(a), shown[t], XCELL[t]);
        ui_probe(CELL[t]);
        ImGui::EndDisabled();
        ImGui::PopID();
        if (changed) put_look(a, t, look[t], v);
    }
}

// The `snow_map` lines: in the snow a road texture slot is drawn as another. A row each, Remove first (reachable in a narrow panel).
void snow_map_rows(App *a)
{
    LightTrack &f = file_of(a);
    char why[LT_WHY], probe[32];
    LightTrackSnowMap m;
    for (int i = 0; light_track_get_snow_map(&f, i, &m); i++) {
        ImGui::PushID(i);
        const bool gone = ImGui::Button("Remove##snowmap");
        snprintf(probe, sizeof probe, "snowmap%d_remove", i);
        ui_probe(probe);
        ImGui::SameLine();
        bool typed = node_box("##snowmap_from", &m.from, 60.0f);
        snprintf(probe, sizeof probe, "snowmap%d_from", i);
        ui_probe(probe);
        ImGui::SameLine();
        ImGui::TextUnformatted("drawn as");
        ImGui::SameLine();
        typed = node_box("##snowmap_to", &m.to, 60.0f) || typed;
        snprintf(probe, sizeof probe, "snowmap%d_to", i);
        ui_probe(probe);
        ImGui::PopID();
        if (gone) {
            if (light_track_remove(&f, LT_TIME_FACTS, LT_SNOW_MAP, i, why, sizeof why)) edited(a);
            else refused(a, why);
            return;   // the rows moved up: draw them next frame
        }
        if (typed) {
            if (m.from >= LT_SNOW_SLOTS) m.from = LT_SNOW_SLOTS - 1;
            if (m.to >= LT_SNOW_SLOTS) m.to = LT_SNOW_SLOTS - 1;
            if (light_track_set_snow_map(&f, i, &m, why, sizeof why)) edited(a);
            else refused(a, why);
        }
    }
}

void tunnel_rows(App *a)
{
    LightTrack &f = file_of(a);
    char why[LT_WHY];
    help_marker("The track's tunnels: where each is (nodes) and what it is (a tunnel, or a hall: a roofed straight lit by its own lamps) are the same at every time. The four columns are Dawn, Day, Dusk and Night: "
                "the value chosen above (Light %: percent of full light inside; Lamps %: the lamps' strength as a percent of the time's, 0 a tunnel with no lighting, the car does not blink going through it, and at night the dark in it is the open night's times Light %, outside what the headlights reach; "
                "Reach: the lamp pools' reach, in nodes; Colour: the only tint inside at dawn, day and dusk (the time's own orange is taken back there; the night's stays); Walls %: the walls' light as a percent of the road's, 50 to 400, 128 when no row says) of that tunnel at that time. An empty cell takes the default row's, else the game's own, and shows that value in grey (a shaded colour box). A hall takes only Lamps and Reach. Gradient (nodes, 0 to 8) is where the light falls inside each mouth: it is the tunnel's own, one for all four times. To copy a value to another time, "
                "type it there. The time that is open is tinted. A tunnel moved or removed takes its looks of all four times with it.");
    LightTrackLookRow rows[2 * LT_MAX_PER_TIME];
    const int count = light_track_look_rows(&f, rows, 2 * LT_MAX_PER_TIME);
    int default_look[LT_TIMES];
    light_track_default_looks(&f, default_look);
    ImGui::TextUnformatted("Show");
    static const char *const SHOW[5] = { "Light %", "Lamps %", "Reach", "Colour", "Walls %" };
    static const char *const SHOW_PROBE[5] = { "show_light", "show_lamps", "show_reach", "show_colour", "show_walls" };
    for (int k = 0; k < 5; ++k) {
        ImGui::SameLine();
        ImGui::RadioButton(SHOW[k], &a->light.tunnel_show, k);
        ui_probe(SHOW_PROBE[k]);
    }
    int remove_row = -1;
    const int marked = a->light.tunnel_mark != 0 ? light_band_row_of(&f, a->light.tunnel_mark - 1) : -1;
    float marked_y = -1.0f;
    // the table scrolls across when the panel is narrow; its height is its rows' (a scrolling table would otherwise take what is left of the window)
    const float row_h = ImGui::GetFrameHeight() + 2.0f * ImGui::GetStyle().CellPadding.y;
    const float table_height = row_h * static_cast<float>(count + 2) + ImGui::GetStyle().ScrollbarSize + 2.0f;
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(2.0f, ImGui::GetStyle().CellPadding.y));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2.0f, ImGui::GetStyle().FramePadding.y));   // the cells' boxes and buttons are as wide as their text and 4 px
    // the columns fill the panel; From/To fit a node, Kind its combo, Gradient its header; a drag of a header's border changes a width and it is kept (table_fit.h)
    FitColumn tunnel_cols[9] = { { "", 46.0f }, { "From", 32.0f }, { "To", 32.0f }, { "Kind", 62.0f }, { nullptr, 0.0f }, { nullptr, 26.0f }, { nullptr, 0.0f }, { nullptr, 0.0f }, { "Gradient", 0.0f } };
    for (int t = 0; t < LT_TIMES; ++t) tunnel_cols[4 + t].label = light_ui_time_name(t);
    if (a->light.tunnel_show == 3) for (int t = 0; t < LT_TIMES; ++t) tunnel_cols[4 + t].need = 44.0f;   // Colour: a swatch and its x button in the cell (the table scrolls across when the panel is narrower)
    const bool tunnel_table = table_fit_begin("##tunnels", tunnel_cols, 9, table_height);
    if (!tunnel_table) ImGui::PopStyleVar(2);
    if (tunnel_table) {
        ImGui::TableHeadersRow();
        // the default row: the look of every tunnel with no row of its own
        ImGui::PushID("default");
        ui_probe_scope("tunneldefault");
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(3);
        ImGui::TextDisabled("default");
        value_cells(a, default_look, false, 0, 0, false, 4);
        ui_probe_scope("");
        ImGui::PopID();
        for (int r = 0; r < count; ++r) {
            LightTrackTunnel t = { rows[r].from, rows[r].to, rows[r].lit, 0, 0 };
            const bool fact = rows[r].tunnel >= 0;
            if (fact) light_track_get_tunnel(&f, rows[r].tunnel, &t);
            bool tunnel_changed = false;
            char scope[16];
            snprintf(scope, sizeof scope, "tunnel%d", r);
            ImGui::PushID(r);
            ImGui::TableNextRow();
            if (r == marked) {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, IM_COL32(150, 110, 220, 90));
                ImGui::TableSetColumnIndex(0);
                const ImVec2 row_at = ImGui::GetCursorScreenPos();
                marked_y = row_at.y;
                char mark_probe[32];
                snprintf(mark_probe, sizeof mark_probe, "tunnel_marked_%d", r);
                ui_probe_rect(mark_probe, row_at.x, row_at.y, table_fit_cell(), ImGui::GetFrameHeight());
            }
            ui_probe_scope(scope);
            ImGui::TableSetColumnIndex(0);
            if (ImGui::Button("Remove")) remove_row = r;
            ui_probe("remove");
            ImGui::TableSetColumnIndex(1);
            if (fact) tunnel_changed = node_box("##from", &t.from, table_fit_cell()) || tunnel_changed, ui_probe("from"), go_there(a, t.from);
            else ImGui::Text("%u", t.from);
            ImGui::TableSetColumnIndex(2);
            if (fact) tunnel_changed = node_box("##to", &t.to, table_fit_cell()) || tunnel_changed, ui_probe("to"), go_there(a, t.to);
            else ImGui::Text("%u", t.to);
            ImGui::TableSetColumnIndex(3);
            if (fact) {
                ImGui::SetNextItemWidth(table_fit_cell());
                if (ImGui::BeginCombo("##kind", t.lit ? "hall" : "tunnel")) {
                    if (ImGui::Selectable("tunnel", !t.lit) && t.lit) t.lit = 0, tunnel_changed = true;
                    ui_probe("kind_tunnel");
                    if (ImGui::Selectable("hall", t.lit != 0) && !t.lit) t.lit = 1, tunnel_changed = true;
                    ui_probe("kind_hall");
                    ImGui::EndCombo();
                }
                ui_probe("kind");
            } else {
                ImGui::TextDisabled("inside");
            }
            value_cells(a, rows[r].look, true, rows[r].from, rows[r].to, fact && rows[r].lit != 0, 4);
            ImGui::TableSetColumnIndex(8);
            if (rows[r].tunnel >= 0 && !t.lit) {   // the nodes inside each mouth over which the light falls (0: a straight cut); the same at every moment and at both mouths
                int g = t.has_gradient ? t.gradient : LT_DEFAULT_GRADIENT;
                ImGui::SetNextItemWidth(table_fit_cell());
                if (ImGui::InputInt("##gradient", &g, 0, 0)) t.has_gradient = 1, t.gradient = g < 0 ? 0 : g > LT_MAX_GRADIENT ? LT_MAX_GRADIENT : g, tunnel_changed = true;
                ui_probe("gradient");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Gradient: the nodes inside each mouth over which the light falls from the open road's to the tunnel's.\n0 is a straight cut. It is the same at every moment and at both mouths.");
            }
            ui_probe_scope("");
            ImGui::PopID();
            if (tunnel_changed) {   // the nodes move with the looks of all four times, all or nothing
                if (light_track_move_tunnel(&f, rows[r].tunnel, &t, why, sizeof why)) edited(a), a->light.resort = 1;
                else refused(a, why);
            }
        }
        table_fit_end();
        ImGui::PopStyleVar(2);
    }
    if (a->light.tunnel_goto && marked_y >= 0.0f) {   // the section scrolls to the row the band's click asked for, once
        ImGui::SetScrollFromPosY(marked_y - ImGui::GetWindowPos().y, 0.5f);
        a->light.tunnel_goto = 0;
    }
    if (remove_row >= 0) {   // a tunnel and its looks of the four times, or a row that is only looks
        const LightTrackLookRow &r = rows[remove_row];
        const int ok = r.tunnel >= 0 ? light_track_remove_tunnel(&f, r.tunnel, why, sizeof why) : light_track_remove_looks(&f, r.from, r.to, why, sizeof why);
        if (ok) edited(a);
        else refused(a, why);
    }
    const bool add_tunnel = ImGui::Button("Add tunnel");
    ui_probe("add_tunnel");
    if (add_tunnel) {
        const unsigned node = static_cast<unsigned>(a->light.node), last = last_node(a);
        const LightTrackTunnel t = { node, node + 50 < last ? node + 50 : last, 0, 0, 0 };
        if (light_track_set_tunnel(&f, -1, &t, why, sizeof why)) edited(a);
        else refused(a, why);
    }
    ImGui::SameLine();
    int snow = 0;
    light_track_get_snow(&f, &snow);
    bool white = snow != 0;
    const bool toggled = ImGui::Checkbox("Snow track", &white);
    ui_probe("snow_track");
    if (toggled) {
        if (light_track_set_snow(&f, white ? 1 : 0, why, sizeof why)) edited(a);
        else refused(a, why);
    }
    ImGui::SameLine();
    help_marker("A snow track can be raced on snow: a white, slippery road in bad weather. Tunnels and this box change how the track drives: on an added track, "
                "a change to them starts its records anew (the old ones are kept). Add snow texture: in the snow, the road texture slot on the left of a row "
                "is drawn with the pictures of the slot on the right (slots 0..143: segment type times 3, plus 0, 1 or 2 for its textures A, B, C).");
    ImGui::SameLine();
    const bool add = ImGui::Button("Add snow texture");
    ui_probe("add_snow_map");
    if (add) {
        const LightTrackSnowMap none = { 0, 0 };
        if (light_track_set_snow_map(&f, -1, &none, why, sizeof why)) edited(a);
        else refused(a, why);
    }
    snow_map_rows(a);
}

// the lines the window does not edit that the game would refuse, kept as they are
void bad_lines(const App *a)
{
    const LightTrack &f = a->light.session.file;
    const int bad = light_track_first_bad(&f);
    if (bad == 0) return;
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.35f, 0.35f, 1.0f));
    ImGui::TextWrapped("Line %d of the file is one the game would refuse (%s): it is kept as it is, and the game makes this track's light as before until it is fixed.", bad,
                       f.lines[bad - 1].why != nullptr ? f.lines[bad - 1].why : "not well-formed");
    ImGui::PopStyleColor();
}

}   // namespace

// the lists in the order of their first node, once the field being typed in is let go (a row that moves under the cursor would lose it)
void put_in_order(App *a)
{
    if (!a->light.resort || ImGui::IsAnyItemActive()) return;
    a->light.resort = 0;
    LightTrack &f = file_of(a);
    int moved = 0;
    static const int KINDS[] = { LT_TUNNEL, LT_LAMP, LT_BRIGHTNESS, LT_TONE };
    for (const int kind : KINDS) { const int n = light_track_sort(&f, time_of(a), kind); moved += n > 0 ? n : 0; }
    if (moved > 0) a->light.gesture = LIGHT_UNDO_JOIN, app_light_touch(a), a->light.gesture = 0;
}

// the sub-tabs are tight, so that the six with their counts fit the panel's width; the bar keeps the padding it began with
static void push_tab_style(void)
{
    const ImGuiStyle &style = ImGui::GetStyle();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(3.0f, style.FramePadding.y));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(2.0f, style.ItemInnerSpacing.y));
}

// one section under its sub-tab, scrolling below the tabs; 0 when another tab is chosen
static bool section_tab(App *a, const char *label, const char *probe, void (*rows)(App *), ImGuiTabItemFlags flags)
{
    push_tab_style();
    const bool open = ImGui::BeginTabItem(label, nullptr, flags);
    ui_probe(probe);
    ImGui::PopStyleVar(2);
    if (!open) return false;
    if (ImGui::BeginChild("##section")) rows(a);
    ImGui::EndChild();
    ImGui::EndTabItem();
    return true;
}

void light_track_rows(App *a)
{
    if (ImGui::GetActiveID() == 0) light_undo_seal(&a->light.session.undo);   // the same box clicked again later is another change
    bad_lines(a);
    const LightTrack &f = file_of(a);
    const struct { const char *name, *id; int count; void (*rows)(App *); } sections[] = {
        { time_of(a) == LT_TIME_N ? "Moon" : "Sun", "sun", 0, sun_rows },
        { "Tunnels", "tunnels", light_track_count(&f, LT_TIME_FACTS, LT_TUNNEL), tunnel_rows },
        { "Lamps", "lamps", light_track_count(&f, time_of(a), LT_LAMP), lamp_rows },
        { "Brightness", "brightness", light_track_count(&f, time_of(a), LT_BRIGHTNESS), brightness_rows },
        { "Tone", "tone", light_track_count(&f, time_of(a), LT_TONE), tone_rows },
        { "Rows", "rows", light_track_count(&f, time_of(a), LT_ROWS), rows_rows },
        { "Shade", "shade", light_track_count(&f, LT_TIME_FACTS, LT_GAIN) + light_track_count(&f, LT_TIME_FACTS, LT_PAINTED), shade_rows },
    };
    bool rows_open = false;
    push_tab_style();
    const bool bar = ImGui::BeginTabBar("##lightsections", ImGuiTabBarFlags_FittingPolicyScroll);
    ImGui::PopStyleVar(2);
    if (bar) {
        for (const auto &s : sections) {
            if (s.rows == shade_rows && a->light.session.engine != 2) continue;   // the second light engine's own
            char label[64], probe[32];
            if (s.count <= 0) snprintf(label, sizeof label, "%s###%s", s.name, s.id);
            else snprintf(label, sizeof label, "%s (%d)###%s", s.name, s.count, s.id);
            snprintf(probe, sizeof probe, "tab_%s", s.id);
            ImGui::PushID(s.id);
            const bool open = section_tab(a, label, probe, s.rows, a->light.tunnel_goto && s.rows == tunnel_rows ? ImGuiTabItemFlags_SetSelected : 0);
            ImGui::PopID();
            if (s.rows == rows_rows) rows_open = open;
        }
        ImGui::EndTabBar();
    }
    if (!rows_open) a->light.rows_at = 0;
    put_in_order(a);
    copy_modal(a);
}

// The editor's side panels (panels.h).
#include "panels.h"
#include "step_nav.h"
#include "curve_panel.h"
#include "slope_panel.h"
#include "help_marker.h"
#include "ui_probe.h"
#include "path_elide.h"

#include "imgui.h"
#include <algorithm>
#include <SDL3/SDL.h>

#include <float.h>
#include <math.h>
#include <stdio.h>

extern "C" {
#include "app_points.h"
#include "app_select.h"
#include "point_ops.h"
#include "formats/mod_ini.h"
#include "formats/track_gen.h"
#include "interact.h"
#include "shortcut_keys.h"
}

const char *const PANEL_LOG = "Log", *const PANEL_CHANGES = "Changes", *const PANEL_FILES = "Files", *const PANEL_POINTS = "Points", *const PANEL_LIMITS = "Limits", *const PANEL_PROBLEMS = "Problems", *const PANEL_NODE = "Point", *const PANEL_PROJECT = "Project", *const PANEL_TRACK = "Track", *const PANEL_GAMEPLAY = "Gameplay", *const PANEL_SCENERY = "Scenery",
                  *const PANEL_ROAD_KEY = "Road profile";   // the window's title, and the start of its header ("Road profile at point 3")

namespace {

const ImVec4 BAD_TEXT(1.0f, 0.35f, 0.35f, 1.0f), WARN_TEXT(1.0f, 0.69f, 0.13f, 1.0f), OK_TEXT(0.47f, 0.86f, 0.55f, 1.0f);
const float POINT_COL_NUMBER = 28;   // the Points table's # column
// the Points table's other columns: header, and the widest value it usually shows (a column is never narrower than either)
const int POINT_COLS = 7;
const char *const POINT_HEADERS[POINT_COLS] = { "x (m)", "z (m)", "h (m)", "w (m)", "bank (\xc2\xb0)", "dist m", "turn" };
const char *const POINT_SAMPLES[POINT_COLS] = { "-1234.5", "-1234.5", "-123.4", "30.00", "-60.0", "12345", "R 12.3\xc2\xb0" };
const float ROTATE_DRAG_SPEED = 0.25f;   // degrees a pixel of drag on Rotate points
const int POINTS_MIN_ROWS = 4;   // the Points table shows at least these rows: in a short window the panel scrolls instead
const int PATH_MAX_SHOWN = 1024;   // a path line's buffer (APP_PATH and more: elided, it is shorter)
const int PROBLEM_ROWS = 200;   // the nodes listed in Problems; the count says how many more

}   // namespace

// `label` and a path on one line: a path too long for the panel keeps its start and end with "..." between (path_elide), the whole of it on hover
static void path_line(const char *label, const char *path, bool dim)
{
    const float room = ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(label).x;
    const float glyph = ImGui::CalcTextSize("0").x;   // the font's width per character (Studio's is monospaced)
    char shown[PATH_MAX_SHOWN];
    path_elide(path, glyph > 0 ? static_cast<int>(room / glyph) : static_cast<int>(strlen(path)), shown, sizeof shown);
    if (dim) ImGui::TextDisabled("%s%s", label, shown);
    else ImGui::Text("%s%s", label, shown);
    if (strcmp(shown, path) != 0 && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", path);
}

static ImGuiID points_dock = 0;   // the dock node Points is in, where a layout kept from before the Node window puts it as a tab

// the Points table's columns' least widths (need) and their sum with the # column, the cells' padding and the borders: the table's least inner width
static float points_table_inner(float need[POINT_COLS])
{
    const ImGuiStyle &st = ImGui::GetStyle();
    float inner = POINT_COL_NUMBER + 2 * st.CellPadding.x + 8;
    for (int c = 0; c < POINT_COLS; ++c) {
        need[c] = fmaxf(ImGui::CalcTextSize(POINT_HEADERS[c]).x, ImGui::CalcTextSize(POINT_SAMPLES[c]).x);
        inner += need[c] + 2 * st.CellPadding.x;
    }
    return inner;
}

float points_panel_width()
{
    float need[POINT_COLS];
    const ImGuiStyle &st = ImGui::GetStyle();
    return points_table_inner(need) + 2 * st.ScrollbarSize + 2 * st.WindowPadding.x;   // the table's scroll bar and the panel's own (a short window scrolls it)
}

// The road's bank at point i (column 5): the key's own, or (dimmed) what the keys around make it; amber over TRACE_BANK_WARN_DEG, red over the most the
// generator builds. Typing or dragging sets a key, right-click clears it.
static void bank_cell(App *a, int i, int *shown)
{
    ImGui::TableSetColumnIndex(5);
    const int key = track_trace_key_find(a->trace.keys, a->trace.key_count, i);
    const bool keyed = key >= 0 && (a->trace.keys[key].has & TRACE_KEY_BANK);
    double degrees = keyed ? a->trace.keys[key].bank_deg : (a->road_made && a->point_bank != NULL && i < a->point_count ? a->point_bank[i] : 0.0);
    const double lo = -TRACE_BANK_INPUT_MAX_DEG, hi = TRACE_BANK_INPUT_MAX_DEG;
    const double size = fabs(degrees);
    const bool red = size > TRACE_BANK_MAX_DEG, amber = !red && size > TRACE_BANK_WARN_DEG;
    const ImVec4 colour = red ? BAD_TEXT : amber ? WARN_TEXT : ImGui::GetStyleColorVec4(keyed ? ImGuiCol_Text : ImGuiCol_TextDisabled);
    ImGui::PushStyleColor(ImGuiCol_Text, (red || amber) && !keyed ? ImVec4(colour.x, colour.y, colour.z, 0.6f) : colour);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::DragScalar("##b", ImGuiDataType_Double, &degrees, 0.25f, &lo, &hi, "%.1f", ImGuiSliderFlags_AlwaysClamp)) {
        a->selected = *shown = i;
        a->scenery_sel = -1;
        app_set_point_bank(a, i, degrees);
    }
    ImGui::PopStyleColor();
    road_reach_hover(a, i, TRACE_KEY_BANK);
    if (ImGui::IsItemHovered()) {
        const char *what = keyed ? "A bank set on this point. Right-click to let it inherit again." : "Inherited from the points around. Drag or type to bank the road here.";
        const char *limit = red ? "Over %g\xc2\xb0: the track can't be built." : amber ? "Over %g\xc2\xb0: it may not look right in the game." : "";
        ImGui::BeginTooltip();
        ImGui::TextUnformatted(what);
        ImGui::TextUnformatted("Positive banks the road for a right-hand curve.");
        if (limit[0] != '\0') ImGui::TextColored(red ? BAD_TEXT : WARN_TEXT, limit, red ? TRACE_BANK_MAX_DEG : TRACE_BANK_WARN_DEG);
        ImGui::EndTooltip();
    }
    if (keyed && ImGui::BeginPopupContextItem("##clearbank")) {
        if (ImGui::MenuItem("Inherit again (clear this bank)")) app_clear_point_bank(a, i);
        road_extend_menu(a, i, TRACE_KEY_BANK);
        ImGui::EndPopup();
    }
}

// with several points selected: «Rotate points [ 0.0° ] about point N», a field that rotates them about the first while it is dragged or typed,
// back to 0 when let go (the points stay where it left them: one undo step)
static void rotate_row(App *a)
{
    static float degrees = 0;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Rotate points");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("-180.0\xc2\xb0").x + 2 * ImGui::GetStyle().FramePadding.x);
    if (ImGui::DragFloat("##rotate", &degrees, ROTATE_DRAG_SPEED, -180.0f, 180.0f, "%.1f\xc2\xb0", ImGuiSliderFlags_AlwaysClamp)) app_sel_rotate_live(a, degrees);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rotates the selected points about the first of them. The view does not turn. Keys: [ and ] (Shift: 5\xc2\xb0).");
    if (ImGui::IsItemDeactivated()) {
        app_sel_rotate_end(a);
        degrees = 0;
    }
    ImGui::SameLine();
    ImGui::Text("about point %d", sel_first(&a->sel));
}

// Mirror and Reverse on the selected run (app_points.h); without a run (a gap in the selection) they are dimmed and say why
static void group_row(App *a)
{
    const int first = sel_first(&a->sel), count = sel_count(&a->sel), run = count >= 2 && sel_last(&a->sel) - first + 1 == count;
    const char *why = "Select a run of points without gaps (Shift+click its last point).";
    ImGui::BeginDisabled(!run);
    if (ImGui::Button("Mirror L/R")) app_mirror_points(a, 0);
    ui_probe("mirror_lr");
    why_disabled(run ? nullptr : why);
    if (run) ImGui::SetItemTooltip("%s", "Reflects the selected points about the road's heading at the first of them: the run turns the other way, "
                                         "its sides change over.");
    ImGui::SameLine();
    if (ImGui::Button("Mirror F/B")) app_mirror_points(a, 1);
    ui_probe("mirror_fb");
    why_disabled(run ? nullptr : why);
    if (run) ImGui::SetItemTooltip("%s", "Reflects the selected points about the line square to the road at the first of them: the run folds back.");
    ImGui::SameLine();
    if (ImGui::Button("Reverse")) app_reverse_points(a);
    ui_probe("reverse");
    why_disabled(run ? nullptr : why);
    if (run) ImGui::SetItemTooltip("%s", "The selected points are travelled the other way, from where the first of them is (all points: the road is driven "
                                         "the other way); its sides change over.");
    ImGui::EndDisabled();
}

void points_panel(App *a)
{
    static int shown = -2;   // the selection the table last scrolled to
    if (ImGui::Begin(PANEL_POINTS)) {
        points_dock = ImGui::GetWindowDockID();
        if (ImGui::Button("Add (N)")) app_add_point(a);
        ImGui::SameLine();
        ImGui::BeginDisabled(a->selected < 0);
        const char *const pick = "Select a point first (click it in the Viewport or in the table).";
        if (ImGui::Button("Insert (I)")) app_insert_point(a);
        ui_probe("points_insert");
        why_disabled(a->selected < 0 ? pick : nullptr);
        ImGui::SameLine();
        if (ImGui::Button("Remove (Del)")) app_remove_selection(a);
        ui_probe("points_remove");
        why_disabled(a->selected < 0 ? pick : nullptr);
        ImGui::EndDisabled();
        const int picked = app_sel_count(a);
        if (picked > 1) ImGui::TextDisabled("%d points, %d selected", a->trace.count, picked);
        else ImGui::TextDisabled("%d points", a->trace.count);
        ImGui::SameLine();
        bool circuit = a->trace.closed != 0;
        if (ImGui::Checkbox("Circuit", &circuit)) a->trace.closed = circuit ? 1 : 0, a->dirty = 1;
        ui_probe("circuit_toggle");
        ImGui::SameLine();
        help_marker("The road closes into a loop, the last point joined to the first, and is raced over laps. Off: a stage from the first point to the last.");
        if (picked > 1) rotate_row(a), group_row(a);
        // the table takes the rest of the panel, but never fewer than POINTS_MIN_ROWS rows
        const ImGuiStyle &st = ImGui::GetStyle();
        const float row = ImGui::GetFrameHeight() + 2 * st.CellPadding.y;
        const float least = (POINTS_MIN_ROWS + 1) * row + st.ScrollbarSize + 2;   // the rows, the header, a sideways scroll bar, the borders
        curve_rows(a, least);   // a block that starts folded when it would leave the table less than `least`
        slope_rows(a);
        const bool scroll_to_selected = a->selected != shown;
        const float room = ImGui::GetContentRegionAvail().y;
        // the columns never narrower than their header or a value: a narrow panel scrolls the table sideways, a wide one stretches them (each by its need,
        // so none gets less than it). The vertical scroll bar's width is left out, or the stretched table would scroll sideways by that much.
        float need[POINT_COLS];
        const float inner = points_table_inner(need);
        const float wide = ImGui::GetContentRegionAvail().x - st.ScrollbarSize;
        if (ImGui::BeginTable("points", 8, ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders,
                              ImVec2(0, room > least ? room : least), wide > inner ? wide : inner)) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, POINT_COL_NUMBER);
            for (int c = 0; c < POINT_COLS; ++c) ImGui::TableSetupColumn(POINT_HEADERS[c], ImGuiTableColumnFlags_WidthStretch, need[c]);   // x, z, h, w, bank, dist m, turn
            ImGui::TableHeadersRow();
            shown = a->selected;   // the table is drawn: it has scrolled to what was selected from elsewhere
            ImGuiListClipper clipper;
            clipper.Begin(a->trace.count);
            if (scroll_to_selected && a->selected >= 0) clipper.IncludeItemByIndex(a->selected);
            while (clipper.Step()) {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                    ImGui::PushID(i);
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    char label[16];
                    snprintf(label, sizeof label, "%d", i);
                    if (ImGui::Selectable(label, sel_has(&a->sel, i))) {   // as a click in the Viewport: Shift a range, Cmd one more or one less
                        const ImGuiIO &io = ImGui::GetIO();
                        app_sel_click(a, i, io.KeyShift ? SEL_RANGE : io.KeyCtrl ? SEL_TOGGLE : SEL_ONE);
                        shown = a->selected;   // chosen here: the table does not scroll to it
                    }
                    if (scroll_to_selected && i == a->selected) ImGui::SetScrollHereY();
                    TracePoint &p = a->trace.points[i];
                    const double lo = -TRACE_COORD_MAX, hi = TRACE_COORD_MAX;
                    ImGui::TableSetColumnIndex(1);
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::DragScalar("##x", ImGuiDataType_Double, &p.x, 0.5f, &lo, &hi, "%.1f", ImGuiSliderFlags_AlwaysClamp)) {
                        a->selected = shown = i;
                        a->scenery_sel = -1;
                        a->dirty = 1;
                    }
                    ImGui::TableSetColumnIndex(2);
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::DragScalar("##z", ImGuiDataType_Double, &p.z, 0.5f, &lo, &hi, "%.1f", ImGuiSliderFlags_AlwaysClamp)) {
                        a->selected = shown = i;
                        a->scenery_sel = -1;
                        a->dirty = 1;
                    }
                    // the point's height above the start (a tenth of a metre): dragging or typing sets it, as the profile in the Distance strip does
                    ImGui::TableSetColumnIndex(3);
                    double height = p.h;
                    const double h_lo = -TRACE_HEIGHT_MAX_M, h_hi = TRACE_HEIGHT_MAX_M;
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::DragScalar("##h", ImGuiDataType_Double, &height, 0.1f, &h_lo, &h_hi, "%.1f", ImGuiSliderFlags_AlwaysClamp)) {
                        a->selected = shown = i;
                        a->scenery_sel = -1;
                        app_set_point_height(a, i, height);
                    }
                    // the road's width at the point: the key's own, or (dimmed) what the keys before and after make it; typing or dragging sets a key, right-click clears it
                    ImGui::TableSetColumnIndex(4);
                    const int key = track_trace_key_find(a->trace.keys, a->trace.key_count, i);
                    const bool keyed = key >= 0 && (a->trace.keys[key].has & TRACE_KEY_WIDTH);
                    const int lanes = app_point_lanes(a, i);
                    const bool by_lanes = lanes == TRACK_GEN_LANES_1_2 || lanes == TRACK_GEN_LANES_2_1;   // a lane stretch sets the width: the cell is locked
                    double metres = keyed ? a->trace.keys[key].width_m
                                          : (a->road_made && a->point_width != NULL && i < a->point_count ? a->point_width[i] : project_road_metres(a->trace.width));
                    if (by_lanes) metres = 3 * TRACK_GEN_LANE / 8.0;   // three lanes of 5 m
                    const double road_lo = TRACE_ROAD_MIN_M, road_hi = TRACE_ROAD_MAX_M;
                    if (!keyed) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    ImGui::BeginDisabled(by_lanes);
                    if (ImGui::DragScalar("##w", ImGuiDataType_Double, &metres, 0.25f, &road_lo, &road_hi, "%.2f", ImGuiSliderFlags_AlwaysClamp)) {
                        a->selected = shown = i;
                        a->scenery_sel = -1;
                        app_set_point_width(a, i, metres);
                    }
                    ImGui::EndDisabled();
                    if (!keyed) ImGui::PopStyleColor();
                    road_reach_hover(a, i, TRACE_KEY_WIDTH);
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                        if (by_lanes) ImGui::SetTooltip("Set by the lanes (%d+%d, 5 m each). Change the lanes in Road profile to set a width here.", (lanes >> 4) & 0xf, lanes & 0xf);
                        else ImGui::SetTooltip("%s", keyed ? "A width set on this point. Right-click to let it inherit again." : "Inherited from the points before. Drag or type to set this point's width.");
                    }
                    if (keyed && ImGui::BeginPopupContextItem("##clear")) {
                        if (ImGui::MenuItem("Inherit again (clear this width)")) app_clear_point_width(a, i);
                        road_extend_menu(a, i, TRACE_KEY_WIDTH);
                        ImGui::EndPopup();
                    }
                    bank_cell(a, i, &shown);
                    // read-only: the distance along the curve from the start, and the turn at the node nearest the point
                    ImGui::TableSetColumnIndex(6);
                    if (a->road_made && a->point_dist != NULL && i < a->point_count) ImGui::Text("%.0f", a->point_dist[i]);
                    else ImGui::TextDisabled("-");
                    ImGui::TableSetColumnIndex(7);
                    if (a->road_made && a->point_turn != NULL && i < a->point_count) {
                        char turn[16];
                        track_trace_turn_text(a->point_turn[i], turn, sizeof turn);
                        ImGui::TextUnformatted(turn);
                    } else {
                        ImGui::TextDisabled("-");
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndTable();
        }
    }
    ImGui::End();
}

static ImGuiID limits_dock = 0;   // the dock node Limits is in, where a layout kept from before the Problems window puts it as a tab

ImGuiID panels_limits_dock(void)
{
    return limits_dock;
}

void limits_panel(App *a)
{
    if (ImGui::Begin(PANEL_LIMITS)) {
        limits_dock = ImGui::GetWindowDockID();
        const int nodes = app_node_count(a);
        char text[48];
        snprintf(text, sizeof text, "%d / %d points", nodes, (int)TRACK_GEN_MAX_NODES);
        ImGui::ProgressBar((float)nodes / (float)TRACK_GEN_MAX_NODES, ImVec2(-FLT_MIN, 0), text);
        ImGui::Text("length %.0f m (%.2f km)", TRACE_METRES(a->length), TRACE_METRES(a->length) / 1000.0);
        const char *refusal = app_road_refusal(a);   // the road not made, or the generator refuses it: Build's words
        if (refusal != NULL) {
            ImGui::PushStyleColor(ImGuiCol_Text, BAD_TEXT);
            ImGui::TextWrapped("%s", refusal);
            ImGui::PopStyleColor();
        } else if (a->summary_count == 0 && !a->stage_short) {
            ImGui::TextColored(OK_TEXT, "limits: all good");
        }
        if (a->road_made && a->stage_short) {   // the road as a whole: too short for a stage's race
            ImGui::PushStyleColor(ImGuiCol_Text, BAD_TEXT);
            ImGui::TextWrapped("%s", a->stage_text);
            ImGui::PopStyleColor();
        }
        // a line per rule some node breaks, red first: the nodes themselves are in Problems
        for (int i = 0; a->road_made && i < a->summary_count; ++i)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, a->summary[i].red ? BAD_TEXT : WARN_TEXT);
            ImGui::TextWrapped("%s", a->summary[i].text);
            ui_probe("limits_warning");
            ImGui::PopStyleColor();
        }
    }
    ImGui::End();
}

// the finding line just drawn, as a link to the step where it is fixed
static void finding_step_link(App *a, CarCheckPlace place)
{
    const char *step = place == CAR_CHECK_MODEL ? "Model" : place == CAR_CHECK_LOOK ? "Look" : nullptr;
    if (step == nullptr) return;
    ui_probe(place == CAR_CHECK_MODEL ? "check_model" : "check_look");
    if (!ImGui::IsItemHovered()) return;
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImGui::SetTooltip("Click to open the %s step", step);
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) step_nav_select(a, step);
}

// the Problems panel of a car or a Track light project: the kit's check findings (a line each, red for an error, amber for a warning) and a tweak's Check answer
static void project_problems(App *a)
{
    bool any = false;
    if (a->kind == APP_KIND_CAR && app_car_is_kit(a) && a->car_build.checked) {
        for (size_t i = 0; i < a->car_build.list.count; i++) {
            const CarCheckItem &f = a->car_build.list.item[i];
            ImGui::PushStyleColor(ImGuiCol_Text, f.severity == CAR_CHECK_ERROR ? BAD_TEXT : WARN_TEXT);
            ImGui::TextWrapped("%s: %s", f.severity == CAR_CHECK_ERROR ? "error" : "warning", f.text);
            ImGui::PopStyleColor();
            finding_step_link(a, f.place);
            any = true;
        }
    }
    if (a->kind == APP_KIND_KIT) {   // a picture sized differently in two banks of a stage: the race wants one size for all its looks
        int count = 0;
        const KitSizeNote *notes = app_kit_size_notes(a, &count);
        for (int i = 0; i < count; i++) {
            char text[APP_MSG];
            kit_art_size_text(&notes[i], text, sizeof text);
            ImGui::PushStyleColor(ImGuiCol_Text, WARN_TEXT);
            ImGui::TextWrapped("warning: %s", text);
            if (i == 0) ui_probe("kit_art_size_note");
            ImGui::PopStyleColor();
            any = true;
        }
    }
    if (app_tweak_active(a) && a->tweak_report[0] != '\0') {
        ImGui::TextColored(strcmp(a->tweak_report, "ok") == 0 ? OK_TEXT : BAD_TEXT, "Check: %s", a->tweak_report);
        any = true;
    }
    if (!any) {
        ImGui::TextDisabled("No problems");
        ImGui::SameLine();
        help_marker("Problems lists what Check found: the car project's findings, or a tweak's answer. Press Check in the bar under the menu to fill it.");
    }
}

void problems_panel(App *a)
{
    if (a->kind != APP_KIND_TRACK) {
        if (ImGui::Begin(PANEL_PROBLEMS)) project_problems(a);
        ImGui::End();
        return;
    }
    if (limits_dock != 0) ImGui::SetNextWindowDockID(limits_dock, ImGuiCond_FirstUseEver);
    if (ImGui::Begin(PANEL_PROBLEMS)) {
        const char *refusal = app_road_refusal(a);   // what Build would refuse that no red row says: first, in Build's words
        if (refusal != NULL) {
            ImGui::PushStyleColor(ImGuiCol_Text, BAD_TEXT);
            ImGui::TextWrapped("%s", refusal);
            ImGui::PopStyleColor();
        }
        if (a->road_made && a->stage_short) {   // the road as a whole first: a stage this short has no race
            ImGui::PushStyleColor(ImGuiCol_Text, BAD_TEXT);
            ImGui::TextWrapped("%s", a->stage_text);
            ImGui::PopStyleColor();
        }
        char art[APP_MSG];
        const bool art_line = app_tarmac_art_note(a, art, sizeof art);   // tarmac shoulders on an art that is not Studio's current generic: said, nothing changed
        if (art_line) {
            ImGui::PushStyleColor(ImGuiCol_Text, WARN_TEXT);
            ImGui::TextWrapped("%s", art);
            ImGui::PopStyleColor();
        }
        char lanes[APP_MSG];
        const bool lanes_line = app_lane_width_note(a, lanes, sizeof lanes);   // a width key inside a lane stretch: ignored, said
        if (lanes_line) {
            ImGui::PushStyleColor(ImGuiCol_Text, WARN_TEXT);
            ImGui::TextWrapped("%s", lanes);
            ImGui::PopStyleColor();
        }
        char custom[APP_MSG];
        const bool custom_line = app_barrier_custom_note(a, custom, sizeof custom);   // a barrier set apart from the fence: amber, built as asked
        if (custom_line) {
            ImGui::PushStyleColor(ImGuiCol_Text, WARN_TEXT);
            ImGui::TextWrapped("%s", custom);
            ImGui::PopStyleColor();
        }
        char scenery[APP_MSG];
        const bool scenery_line = app_scenery_note(a, scenery, sizeof scenery);   // an object Build would refuse
        if (scenery_line) {
            ImGui::PushStyleColor(ImGuiCol_Text, BAD_TEXT);
            ImGui::TextWrapped("%s", scenery);
            ImGui::PopStyleColor();
        }
        char on_road[APP_MSG];
        const bool road_line = app_scenery_road_note(a, on_road, sizeof on_road);   // an object on the road: amber, built as asked
        if (road_line) {
            ImGui::PushStyleColor(ImGuiCol_Text, WARN_TEXT);
            ImGui::TextWrapped("%s", on_road);
            ImGui::PopStyleColor();
        }
        if (refusal == NULL && (!a->road_made || (a->problem_count == 0 && !a->stage_short)) && !art_line && !lanes_line && !custom_line && !scenery_line && !road_line) ImGui::TextDisabled("No problems");
        // red rows first, then amber, each by node (track_trace_problems); a click centres the Viewport on the node
        for (int i = 0; i < a->problem_count && i < PROBLEM_ROWS; ++i) {
            const TraceProblem &p = a->problems[i];
            char label[TRACE_PROBLEM_TEXT];
            track_trace_problem_text(&p, label, sizeof label);
            // a row is as tall as its text wrapped to the panel (a long one was cut at the panel's edge): the selectable is the row, the text drawn over it
            const float wrap = ImGui::GetContentRegionAvail().x;
            const ImVec2 at = ImGui::GetCursorScreenPos();
            const float height = ImGui::CalcTextSize(label, nullptr, false, wrap).y;
            ImGui::PushID(p.node);
            if (ImGui::Selectable("##problem", false, 0, ImVec2(0, height))) {   // the node is shown in Node and the Viewport goes to it
                app_select_node(a, p.node);
                a->view.cx = a->nodes[p.node].position[0] / 65536.0;
                a->view.cz = a->nodes[p.node].position[2] / 65536.0;
            }
            if (i == 0) ui_probe("problem_row0");
            ImGui::PopID();
            ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), at, ImGui::GetColorU32(p.red ? BAD_TEXT : WARN_TEXT), label, nullptr, wrap);
        }
        if (a->problem_count > PROBLEM_ROWS) ImGui::TextDisabled("and %d more", a->problem_count - PROBLEM_ROWS);
    }
    ImGui::End();
}

static ImGuiID node_dock = 0;   // the dock node Node is in, where a layout kept from before the Road key window puts it as a tab

// Node with several points selected: how many, which, and the stretch of road from the first to the last
static void selection_summary(const App *a)
{
    char which[96];
    sel_describe(&a->sel, which, sizeof which);
    ImGui::Text("%d points selected: %s", sel_count(&a->sel), which);
    const int first = sel_first(&a->sel), last = sel_last(&a->sel);
    if (a->road_made && a->point_dist != NULL && last < a->point_count)
        ImGui::Text("stretch: %.0f m along the road (points %d to %d)", a->point_dist[last] - a->point_dist[first], first, last);
}

void node_panel(App *a)
{
    if (points_dock != 0) ImGui::SetNextWindowDockID(points_dock, ImGuiCond_FirstUseEver);
    if (ImGui::Begin(PANEL_NODE)) {
        node_dock = ImGui::GetWindowDockID();
        app_recompute(a);   // a point added or removed in Points this frame: the road and its figures first
        app_sync_selection(a);
        const int n = a->node;
        if (app_sel_count(a) > 1) {
            selection_summary(a);
        } else if (!a->road_made || n < 0 || n >= a->node_count) {
            ImGui::TextDisabled("Select a point");
        } else {
            char turn[16];
            track_trace_turn_text(track_trace_signed_turn(a->nodes, n), turn, sizeof turn);
            ImGui::Text("point %d of %d", n, a->node_count - 1);
            ImGui::Text("x %.1f m   z %.1f m", TRACE_METRES(a->nodes[n].position[0] / 65536.0), TRACE_METRES(a->nodes[n].position[2] / 65536.0));
            ImGui::Text("distance from the start: %.1f m", a->node_dist != NULL ? a->node_dist[n] : 0.0);
            ImGui::Text("turn: %s", turn);
            const double right_half = a->nodes[n].width_r > 0 ? a->nodes[n].width_r : a->nodes[n].width;   // a lane stretch's halves differ (step 4)
            ImGui::Text("road width: %.2f m", (a->nodes[n].width + right_half) / (2 * TRACE_WIDTH_PER_METRE));
            const int lanes = a->nodes[n].lanes != 0 ? a->nodes[n].lanes : TRACK_GEN_LANES_1_1;
            ImGui::Text("lanes: %d+%d", (lanes >> 4) & 0xf, lanes & 0xf);
            {   // the bank, in the limit's colour; R or L for the curve it suits
                const double b = a->nodes[n].bank, size = fabs(b);
                char bank[24];
                if (size < 0.05) snprintf(bank, sizeof bank, "level");
                else snprintf(bank, sizeof bank, "%c %.1f\xc2\xb0", b > 0 ? 'R' : 'L', size);
                if (size > TRACE_BANK_MAX_DEG) ImGui::TextColored(BAD_TEXT, "bank: %s", bank);
                else if (size > TRACE_BANK_WARN_DEG) ImGui::TextColored(WARN_TEXT, "bank: %s", bank);
                else ImGui::Text("bank: %s", bank);
            }
            ImGui::Text("shoulder surface: left %s, right %s", a->nodes[n].side[TRACK_GEN_LEFT].tarmac ? "asphalt" : "off-road",
                        a->nodes[n].side[TRACK_GEN_RIGHT].tarmac ? "asphalt" : "off-road");
            ImGui::Text("to the previous point: %.2f m", track_trace_step(a->nodes, n));
            if (n + 1 < a->node_count) ImGui::Text("to the next point: %.2f m", track_trace_step(a->nodes, n + 1));
            else ImGui::TextDisabled("to the next point: -");
            for (int i = 0; i < a->problem_count; ++i) {   // the limits it breaks, worded as in Problems
                if (a->problems[i].node != n) continue;
                char text[TRACE_PROBLEM_TEXT];
                track_trace_problem_text(&a->problems[i], text, sizeof text);
                ImGui::PushStyleColor(ImGuiCol_Text, a->problems[i].red ? BAD_TEXT : WARN_TEXT);
                ImGui::TextWrapped("%s", text);
                ImGui::PopStyleColor();
            }
        }
        if (!a->trace.closed && app_sel_count(a) == 1 && a->selected == a->trace.count - 1 && a->trace.count >= 3) {   // the last point: how far the end is from the start
            char gap[160];
            pts_end_gap_text(pts_end_gap(a->trace.points, a->trace.count), a->road_made ? a->node_count : 0, gap, sizeof gap);
            ImGui::TextWrapped("%s", gap);
        }
    }
    ImGui::End();
}

static ImGuiID project_dock = 0;   // the dock node Project is in, where a layout kept from before the Track window puts it as a tab

// the road's width in metres, tarmac edge to edge; the trace keeps the byte, a whole one: a quarter of a metre
void track_panel(App *a)
{
    if (project_dock != 0) ImGui::SetNextWindowDockID(project_dock, ImGuiCond_FirstUseEver);
    if (ImGui::Begin(PANEL_TRACK)) {
        double road = project_road_metres(a->trace.width);
        const double lo = project_road_metres(PROJECT_WIDTH_MIN), hi = project_road_metres(PROJECT_WIDTH_MAX);
        ImGui::TextUnformatted("Road width (m)");
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::DragScalar("##road", ImGuiDataType_Double, &road, 0.25f, &lo, &hi, "%.2f m", ImGuiSliderFlags_AlwaysClamp)) {
            const double width = round(project_width_from_road(road));
            if (width != a->trace.width) {
                a->trace.width = width;
                a->dirty = 1;
            }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", PROJECT_ROAD_TIP);
    }
    ImGui::End();
}

// a row of the Gameplay step: its name, the "(?)" after it, the widget on the line under it
static void gameplay_label(const char *label, const char *probe, const char *help)
{
    ImGui::Spacing();
    ImGui::TextUnformatted(label);
    ImGui::SameLine();
    help_marker(help);
    ui_probe(probe);
    ImGui::SetNextItemWidth(std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 24));   // a word or two: not the width of the window
}

// one of a few words for a key of the card: `words` as project.ini has them, `names` as the window shows them; `probes` name each choice for the tests
static void gameplay_combo(const char *id, const char *probe, char *value, size_t cap, const char *const *words, const char *const *names, const char *const *probes, int count)
{
    int now = 0;
    for (int i = 0; i < count; ++i)
        if (strcmp(value, words[i]) == 0) now = i;
    const bool open = ImGui::BeginCombo(id, names[now]);
    ui_probe(probe);
    if (!open) return;
    for (int i = 0; i < count; ++i) {
        if (ImGui::Selectable(names[i], i == now)) snprintf(value, cap, "%s", words[i]);
        ui_probe(probes[i]);
    }
    ImGui::EndCombo();
}

// the verge's material, mod.ini's edge=: dirt is not offered, its third surface keeps the off-road flag of the race before (race_sim.c KEEP(surfaces)), so it drives
// differently by what was raced first; a project.ini that already says dirt keeps showing it
static void ground_combo(App *a)
{
    if (ImGui::BeginCombo("##edge", a->project.edge)) {
        for (int i = 0; PROJECT_EDGES[i] != NULL; ++i) {
            const bool is_dirt = strcmp(PROJECT_EDGES[i], "dirt") == 0;
            const bool current = strcmp(a->project.edge, PROJECT_EDGES[i]) == 0;
            if (is_dirt && !current) continue;
            if (ImGui::Selectable(PROJECT_EDGES[i], current) && !current) {
                snprintf(a->project.edge, sizeof a->project.edge, "%s", PROJECT_EDGES[i]);
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", project_edge_help(PROJECT_EDGES[i]));
        }
        ImGui::EndCombo();
    }
}

static void times_boxes(App *a)
{
    static const char *const WORDS[4] = { "dawn", "day", "dusk", "night" };
    static const char *const NAMES[4] = { "Dawn", "Day", "Dusk", "Night" };
    static const char *const PROBES[4] = { "gp_time_dawn", "gp_time_day", "gp_time_dusk", "gp_time_night" };
    const char *now = a->project.times[0] != '\0' ? a->project.times : "day";   // unset: the day alone
    bool on[4];
    for (int i = 0; i < 4; ++i) on[i] = strstr(now, WORDS[i]) != NULL;
    bool changed = false;
    for (int i = 0; i < 4; ++i) {
        if (i > 0) ImGui::SameLine();
        bool box = on[i];
        if (ImGui::Checkbox(NAMES[i], &box)) on[i] = box, changed = true;
        ui_probe(PROBES[i]);
    }
    if (!changed || !(on[0] || on[1] || on[2] || on[3])) return;   // one time of day at least
    char list[sizeof a->project.times];
    int n = 0;
    list[0] = '\0';
    for (int i = 0; i < 4; ++i)
        if (on[i]) n += snprintf(list + n, sizeof list - (size_t)n, "%s%s", n > 0 ? "," : "", WORDS[i]);
    snprintf(a->project.times, sizeof a->project.times, "%s", strcmp(list, "day") == 0 ? "" : list);
}

// port (studio P2): a yes/no key of the track's own, "" being what the ground and "races as" give it
static void own_combo(const char *id, const char *probe, const char *yes_probe, const char *no_probe, char *value, size_t cap)
{
    static const char *const WORDS[] = { "", "yes", "no" }, *const NAMES[] = { "As above", "Yes", "No" };
    const char *const probes[] = { "gp_own_as_above", yes_probe, no_probe };
    gameplay_combo(id, probe, value, cap, WORDS, NAMES, probes, 3);
}

// the track's own traffic, police, verge, sounds and dust, over what the off-road ground and "races as" give; closed until one is set
static void own_traits(App *a)
{
    Project *p = &a->project;
    const bool set = p->traffic[0] != '\0' || p->police[0] != '\0' || p->ground[0] != '\0' || p->sound_gravel[0] != '\0' || p->sound_water[0] != '\0' || p->rally_dust[0] != '\0';
    ImGui::Spacing();
    ImGui::SetNextItemOpen(set, ImGuiCond_Appearing);
    const bool open = ImGui::CollapsingHeader(a->trace.closed ? "Verge, sounds and dust" : "Traffic, verge, sounds and dust");
    ui_probe("gp_own");
    if (!open) return;
    if (!a->trace.closed) {
        gameplay_label("Traffic", "gp_traffic_help", "Traffic cars in a head-to-head. As above: what \"Races as\" gives (none without it).");
        own_combo("##traffic", "gp_traffic", "gp_traffic_yes", "gp_traffic_no", p->traffic, sizeof p->traffic);
        gameplay_label("Police", "gp_police_help", "The police car in a head-to-head. As above: what \"Races as\" gives (none without it).");
        own_combo("##police", "gp_police", "gp_police_yes", "gp_police_no", p->police, sizeof p->police);
    }
    static const char *const GROUNDS[] = { "", "verge", "dirt", "sand", "grass" }, *const GROUND_NAMES[] = { "As above", "Verge", "Dirt", "Sand", "Grass" },
                             *const GROUND_PROBES[] = { "gp_ground_as_above", "gp_ground_verge", "gp_ground_dirt", "gp_ground_sand", "gp_ground_grass" };
    gameplay_label("Verge behaviour", "gp_ground_help", "How the ground beside the road behaves. As above: what the off-road ground and \"Races as\" give.");
    gameplay_combo("##ground", "gp_ground", p->ground, sizeof p->ground, GROUNDS, GROUND_NAMES, GROUND_PROBES, 5);
    gameplay_label("Gravel sound", "gp_gravel_help", "The sound of gravel off the road. As above: yes when the off-road ground is gravel.");
    own_combo("##gravel", "gp_gravel", "gp_gravel_yes", "gp_gravel_no", p->sound_gravel, sizeof p->sound_gravel);
    gameplay_label("Water sound", "gp_water_help", "The sound of water off the road. As above: yes when the off-road ground is water.");
    own_combo("##water", "gp_water", "gp_water_yes", "gp_water_no", p->sound_water, sizeof p->sound_water);
    gameplay_label("Rally dust", "gp_dust_help", "The dust of a rally track. As above: yes when the off-road ground is sand.");
    own_combo("##dust", "gp_dust", "gp_dust_yes", "gp_dust_no", p->rally_dust, sizeof p->rally_dust);
}

// why the value typed will not be saved, under its box
static void key_refusal(const char *key, const char *value)
{
    char why[APP_MSG];
    if (project_key_ok(key, value, why, sizeof why)) return;
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", why);
    ImGui::PopTextWrapPos();
}

// port (P12): a stage's start and run-off (they move what a road needs, so the road is measured again)
static void line_box(App *a, const char *key, const char *id, const char *probe, const char *hint, char *value, size_t cap)
{
    if (ImGui::InputTextWithHint(id, hint, value, cap, ImGuiInputTextFlags_CharsDecimal)) a->dirty = 1;
    ui_probe(probe);
    key_refusal(key, value);
}

// the lines of the race, the same for a drawn track and a whole one (`more` ends the start's help)
static void start_label(const char *probe, const char *more)
{
    char help[240];
    snprintf(help, sizeof help, "The road point of the grid's front row, from 32 (where the CD's tracks start, when left empty) to 2000%s. A point is 6 m of road.", more);
    gameplay_label("Start", probe, help);
}

static void run_off_label(const char *probe)
{
    gameplay_label("Road after the finish", probe, "The road points left after the finish, from 60 to 2000; left empty, 181 (1.1 km), as the CD's tracks. A point is 6 m of road.");
}

static void splits_label(const char *probe)
{
    gameplay_label("Split points (%)", probe,
                   "Where the four split times before the finish fall, in percent of what is raced (of the lap on a circuit), each above the one before. "
                   "Left empty: 20, 40, 60, 80.");
}

// mod.ini's "20,40,60,80" as four boxes' texts
static void split_parts(const char *list, char part[4][3])
{
    for (int k = 0; k < 4; ++k) {
        const size_t n = strcspn(list, ",");
        snprintf(part[k], 3, "%.*s", (int)n, list);
        list += list[n] == ',' ? n + 1 : n;
    }
}

// and back: all four empty is the key left out
static void split_join(const char part[4][3], char *out, size_t cap)
{
    if (part[0][0] == '\0' && part[1][0] == '\0' && part[2][0] == '\0' && part[3][0] == '\0') out[0] = '\0';
    else snprintf(out, cap, "%s,%s,%s,%s", part[0], part[1], part[2], part[3]);
}

// a box for each split point; true when one changed this frame, `left` when an edited one was left
static bool split_row(const char *const *ids, const char *const *probes, char part[4][3], bool *left)
{
    static const char *const HINTS[4] = { "20", "40", "60", "80" };
    bool changed = false;
    for (int k = 0; k < 4; ++k) {
        if (k > 0) ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 3.0f);
        changed |= ImGui::InputTextWithHint(ids[k], HINTS[k], part[k], 3, ImGuiInputTextFlags_CharsDecimal);
        ui_probe(probes[k]);
        if (left != nullptr) *left |= ImGui::IsItemDeactivatedAfterEdit();
    }
    return changed;
}

// the four split points of a drawn track, kept as mod.ini's list
static void split_boxes(Project *p)
{
    static const char *const IDS[4] = { "##split1", "##split2", "##split3", "##split4" }, *const PROBES[4] = { "gp_split_1", "gp_split_2", "gp_split_3", "gp_split_4" };
    char part[4][3];
    split_parts(p->splits, part);
    if (split_row(IDS, PROBES, part, nullptr)) split_join(part, p->splits, sizeof p->splits);
    key_refusal("splits", p->splits);
}

// port (P12): where the race starts and finishes and takes its split times; closed until one is set
static void race_lines(App *a)
{
    Project *p = &a->project;
    ImGui::Spacing();
    ImGui::SetNextItemOpen(p->start[0] != '\0' || p->run_off[0] != '\0' || p->splits[0] != '\0', ImGuiCond_Appearing);
    const bool open = ImGui::CollapsingHeader(a->trace.closed ? "Split points" : "Start, finish and split points");
    ui_probe("gp_lines");
    if (!open) return;
    if (!a->trace.closed) {
        start_label("gp_start_help", "");
        line_box(a, "start", "##start", "gp_start", "32", p->start, sizeof p->start);
        run_off_label("gp_run_off_help");
        line_box(a, "run_off", "##run_off", "gp_run_off", "181", p->run_off, sizeof p->run_off);
    }
    splits_label("gp_splits_help");
    split_boxes(p);
}

// the lines boxes of a whole track: typed here, written into the kit's mod.ini when the box is left, what the game refuses said under them and not kept
namespace {
struct KitLines {
    char dir[sizeof App::dir] = "";
    char start[8] = "", run_off[8] = "", split[4][3] = { "", "", "", "" };
    char why[APP_MSG] = "";
    char seen[64] = "";   // the card's three keys as the boxes were last read from it

    static void keys_of(const ModInfo &m, char *out, size_t cap) { snprintf(out, cap, "%s|%s|%s", m.start, m.run_off, m.splits); }
    bool stale(const App *a) const
    {
        char now[sizeof seen];
        keys_of(a->kit_info, now, sizeof now);
        return strcmp(dir, a->dir) != 0 || strcmp(seen, now) != 0;
    }

    void load(const App *a)
    {
        const ModInfo &m = a->kit_info;
        snprintf(dir, sizeof dir, "%s", a->dir);
        snprintf(start, sizeof start, "%s", m.start);
        snprintf(run_off, sizeof run_off, "%s", m.run_off);
        split_parts(m.splits, split);
        why[0] = '\0';
        keys_of(m, seen, sizeof seen);
    }
};
}

static bool kit_line_box(const char *id, const char *probe, const char *hint, char *value, size_t cap)
{
    ImGui::InputTextWithHint(id, hint, value, cap, ImGuiInputTextFlags_CharsDecimal);
    ui_probe(probe);
    return ImGui::IsItemDeactivatedAfterEdit();
}

// port (P12): a whole track's Gameplay step: where its stages start and finish and where the split times fall
static void kit_gameplay(App *a)
{
    static KitLines lines;
    if (lines.stale(a)) lines.load(a);
    const bool circuit = strcmp(a->kit_info.kind, "circuit") == 0;
    const char *key = nullptr;
    char value[24] = "";
    if (!circuit) {
        start_label("kit_gp_start_help", ", on every stage");
        if (kit_line_box("##kit_start", "kit_gp_start", "32", lines.start, sizeof lines.start)) key = "start", snprintf(value, sizeof value, "%s", lines.start);
        run_off_label("kit_gp_run_off_help");
        if (kit_line_box("##kit_run_off", "kit_gp_run_off", "181", lines.run_off, sizeof lines.run_off)) key = "run_off", snprintf(value, sizeof value, "%s", lines.run_off);
    }
    splits_label("kit_gp_splits_help");
    static const char *const IDS[4] = { "##kit_split1", "##kit_split2", "##kit_split3", "##kit_split4" },
                             *const PROBES[4] = { "kit_gp_split_1", "kit_gp_split_2", "kit_gp_split_3", "kit_gp_split_4" };
    bool split_done = false;
    split_row(IDS, PROBES, lines.split, &split_done);
    if (split_done) {
        key = "splits";
        split_join(lines.split, value, sizeof value);
    }
    // a box left with others still empty: nothing to write yet (four percentages or none)
    int filled = 0;
    for (const char *part : lines.split) filled += part[0] != '\0';
    const bool partial = filled > 0 && filled < 4;
    if (partial) ImGui::TextDisabled("Kept once all four are filled, or all empty.");
    if (key != nullptr && !(partial && strcmp(key, "splits") == 0)) {
        if (app_kit_card_set(a, key, value, lines.why, sizeof lines.why)) lines.why[0] = '\0';
    }
    if (lines.why[0] != '\0') {
        ImGui::Spacing();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Not kept: %s", lines.why);
        ImGui::PopTextWrapPos();
        ui_probe("kit_gp_refused");
    }
}

void gameplay_panel(App *a)
{
    if (ImGui::Begin(PANEL_GAMEPLAY)) {
        if (a->kind == APP_KIND_KIT) {
            kit_gameplay(a);
            ImGui::End();
            return;
        }
        ImGui::TextUnformatted(a->trace.closed ? "Kind: circuit" : "Kind: stage (A to B), 1 stage");
        ImGui::SameLine();
        help_marker("A stage from A to B or a circuit raced over laps, chosen with the Circuit box of the Layout step. A stage is one part.");
        if (a->trace.closed) {
            gameplay_label("Laps", "gp_laps_help", "The lap counts the race menu offers: long 4, 8 or 16; short 2, 6 or 12.");
            const bool brief = strcmp(a->project.laps, "short") == 0;
            if (ImGui::RadioButton("Long", !brief)) a->project.laps[0] = '\0';
            ui_probe("gp_laps_long");
            ImGui::SameLine();
            if (ImGui::RadioButton("Short", brief)) snprintf(a->project.laps, sizeof a->project.laps, "short");
            ui_probe("gp_laps_short");
        }

        static const char *const ROADS[] = { "asphalt", "dirt" }, *const ROAD_NAMES[] = { "Asphalt", "Dirt" }, *const ROAD_PROBES[] = { "gp_road_asphalt", "gp_road_dirt" };
        gameplay_label("Road", "gp_road_help", "What the road is. It changes no grip today: it only enters the track's records.");
        gameplay_combo("##road", "gp_road", a->project.road, sizeof a->project.road, ROADS, ROAD_NAMES, ROAD_PROBES, 2);

        gameplay_label("Off-road ground", "gp_edge_help",
                       "What the car drives on off the road: its grip and drag, the sound (gravel, water) and the dust (sand). It does not change how the track looks: "
                       "the picture is the track's art. Hover a choice for what it does.");
        ground_combo(a);

        static const char *const BASES[] = { "", "city", "coastal", "alpine" }, *const BASE_NAMES[] = { "None", "City", "Coastal", "Alpine" },
                                 *const BASE_PROBES[] = { "gp_base_none", "gp_base_city", "gp_base_coastal", "gp_base_alpine" };
        if (!a->trace.closed) {   // a circuit races as no track of the CD's
            gameplay_label("Races as", "gp_base_help",
                           "The CD's track it races as: traffic and police in a head-to-head, that track's verges stage by stage, and City 3's half-side models. None: no traffic.");
            gameplay_combo("##base", "gp_base", a->project.traits_from, sizeof a->project.traits_from, BASES, BASE_NAMES, BASE_PROBES, 4);
        }

        own_traits(a);
        race_lines(a);

        gameplay_label("Times of day", "gp_times_help", "The times of day it takes; with several, its page shows a Time of day row that steps through them.");
        times_boxes(a);

        gameplay_label("Length", "gp_length_help", "The length its page shows, as written (14.2 km). Left empty, the length of the road you drew.");
        char drawn[32];
        snprintf(drawn, sizeof drawn, "%.1f km", a->length / 1000);
        ImGui::InputTextWithHint("##length", drawn, a->project.length, sizeof a->project.length);
        ui_probe("gp_length");

        if (app_records_change(a)) {
            ImGui::Spacing();
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted("Once saved, this starts the track's records anew on an installed copy (the old ones are kept).");
            ImGui::PopTextWrapPos();
            ui_probe("gp_records_note");
        }
    }
    ImGui::End();
}

// mod.ini's name= is printable ASCII: nothing else gets into the box
static int plain_text_only(ImGuiInputTextCallbackData *data)
{
    return data->EventChar < 0x20 || data->EventChar > 0x7e;
}

// the card of an own track (mod.ini's name, author, description and licence), saved with project.ini and written into the piece by Zip
static void card_fields(App *a)
{
    Project *p = &a->project;
    gameplay_label("Name", "card_name_help", "The name players see in the menus: plain letters, digits and signs (no accents).");
    ImGui::InputText("##card_name", p->name, MOD_INI_NAME_MAX + 1, ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_CallbackCharFilter, plain_text_only);
    ui_probe("card_name");
    gameplay_label("Author", "card_author_help", "Your name or nickname, shown with the track.");
    ImGui::InputText("##card_author", p->author, MOD_INI_AUTHOR_MAX + 1);
    ui_probe("card_author");
    gameplay_label("Description", "card_description_help", "A line or two about the track, shown with it in the catalogue.");
    ImGui::InputText("##card_description", p->description, sizeof p->description);
    ui_probe("card_description");
    gameplay_label("Licence", "card_licence_help", "What others may do with your track. Left out, the card says nothing; sending to the catalogue asks for one.");
    const bool open = ImGui::BeginCombo("##card_licence", p->licence[0] != '\0' ? p->licence : "Not given");
    ui_probe("card_licence");
    if (!open) return;
    if (ImGui::Selectable("Not given", p->licence[0] == '\0')) p->licence[0] = '\0';
    ui_probe("card_lic_none");
    for (int i = 0; mod_ini_licence(i) != nullptr; ++i) {
        char probe[24];
        snprintf(probe, sizeof probe, "card_lic_%d", i);
        if (ImGui::Selectable(mod_ini_licence(i), strcmp(p->licence, mod_ini_licence(i)) == 0)) snprintf(p->licence, sizeof p->licence, "%s", mod_ini_licence(i));
        ui_probe(probe);
    }
    ImGui::EndCombo();
}

ImGuiID panels_project_dock(void)
{
    return project_dock;
}

void project_panel(App *a)
{
    const bool open = ImGui::Begin(PANEL_PROJECT);
    project_dock = ImGui::GetWindowDockID();   // also while it is a hidden tab
    if (open) {
        char line[160];
        snprintf(line, sizeof line, "%s%s  internal name %s", a->project.id, app_modified(a) ? " *" : "", a->project.stem);   // " *": unsaved changes, as the window's title and the car's name have it
        ImGui::TextUnformatted(line);
        project_line_keep(line);
        path_line("art ", a->project.art, false);
        path_line("", a->dir, false);
        ImGui::Separator();
        card_fields(a);
        ImGui::Separator();
        char save[32], save_keys[16];
        shortcut_label(save_keys, sizeof save_keys, SHORTCUT_MAC, "S");
        snprintf(save, sizeof save, "Save (%s)", save_keys);
        if (ImGui::Button(save)) app_save(a);
        if (app_install_busy(a)) {   // the game's installer runs in the background: the window goes on (its own line: beside the buttons it runs off at 960 x 600)
            ImGui::TextUnformatted("Installing...");
            ImGui::SameLine();
            if (ImGui::SmallButton("Stop##install")) app_install_stop(a);
        }
        if (a->zip[0] != '\0') path_line("package ", a->zip, false);
        if (a->art_note[0] != '\0') {
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("%s", a->art_note);
            ImGui::PopStyleColor();
        }
        if (app_game_found(a)) {
            path_line("game ", a->game, false);
        } else {
            ImGui::TextWrapped("game not found: File > Settings...");
        }
        path_line("installs into ", a->user[0] != '\0' ? a->user : "the game's player folder", true);
        ImGui::TextWrapped("%s", a->status);
    }
    ImGui::End();
}

void road_key_window(App *a)
{
    if (node_dock != 0) ImGui::SetNextWindowDockID(node_dock, ImGuiCond_FirstUseEver);
    if (ImGui::Begin(PANEL_ROAD_KEY, nullptr, ImGuiWindowFlags_NoFocusOnAppearing)) road_key_panel(a);   // it does not take the front from Node
    ImGui::End();
}

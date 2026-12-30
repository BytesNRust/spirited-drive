// The light band under the Track light window's photo (light_band.h): the whole road, or a stretch of it, a cell per node and point. Over it a ruler with the node numbers, the tunnels (bars)
// and the lamps (dots); the photo's node is a line, and with no tool picked a click on a cell takes the photo there. With one, a drag paints the cells (light_brush.h) into the file's `paint`
// lines (Undo takes a stroke back), and the right button drags the band along. Cells a `rows`, `brightness` or `paint` line wrote are outlined.
#include "panels.h"
#include "help_marker.h"
#include "ui_probe.h"

extern "C" {
#include "light_track_copy.h"
#include "light_band.h"
#include "light_brush.h"
#include "light_clip.h"
}

#include "imgui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

namespace {

constexpr const char *ROW_LABEL[LT_POINTS] = { "10", "9", "8", "7", "6", "C", "1", "2", "3", "4", "5" };
constexpr float ROW_H = 13.0f, RULER_H = 18.0f, LABEL_W = 22.0f;
constexpr ImU32 TUNNEL = IM_COL32(150, 110, 220, 255);
constexpr ImU32 ROWS_EDGE = IM_COL32(255, 191, 51, 255), BRIGHT_EDGE = IM_COL32(70, 170, 255, 255), PAINT_EDGE = IM_COL32(90, 220, 110, 255);

struct Cells {
    std::vector<unsigned char> out, marks;
    std::vector<LightBandTunnel> tunnel;   // per node
    const unsigned char *made;
    unsigned serial, photo, nodes;
    int time;
};
Cells g_cells;
LightBandView g_view;
char g_view_of[16];        // the track and road the view is of
unsigned g_view_nodes;
bool g_dragged;            // this press moved the band: letting go does not move the photo

LightBrush g_brush = { LIGHT_BRUSH_LIGHTEN, 32, 255, 2, 0, 1 };
bool g_painting_on;        // a tool is picked: the left button paints
LightStroke g_stroke;      // of the press that is going on; s.weight is null between presses
int g_stroke_time;
char g_stroke_track[16];   // the track the stroke is on
char *g_before;            // the file's text when it began, for Undo
size_t g_before_size;

bool g_selecting;          // the Select tool: the left button marks a stretch
bool g_has_sel;            // one is marked (nodes and rows of the band), on the track g_view_of
LightSel g_sel;
unsigned g_anchor_node;    // where the press that marks it began
int g_anchor_row;
LightClip g_clip;          // the copy: values, so it pastes at another time of day too
bool g_band_keys;          // the last click was on the band or its tools: Cmd+X, C, V and Delete are the band's

const unsigned char *made_of(const App *a, unsigned *nodes)
{
    const LightUi &ui = a->light;
    if (!ui.open || !ui.session.has_file) return nullptr;
    *nodes = ui.session.file.nodes;
    if (*nodes == 0) return nullptr;
    const char letter = light_ui_time_letter(ui.time);
    if (light_photo_made_rows(&ui.photo, ui.session.track, letter, *nodes - 1) == nullptr) return nullptr;
    return light_photo_made_rows(&ui.photo, ui.session.track, letter, 0);
}

// computed from what is in memory, again when the file, the photo, the time or the track changed
const Cells &cells_of(const App *a, const unsigned char *made, unsigned nodes)
{
    Cells &c = g_cells;
    const LightUi &ui = a->light;
    if (c.made == made && c.serial == ui.edit_serial && c.photo == static_cast<unsigned>(ui.photo.serial) && c.nodes == nodes && c.time == ui.time) return c;
    c.made = made, c.serial = ui.edit_serial, c.photo = static_cast<unsigned>(ui.photo.serial), c.nodes = nodes, c.time = ui.time;
    c.out.resize(static_cast<size_t>(nodes) * LT_POINTS);
    c.marks.resize(c.out.size());
    light_band_cells(&ui.session.file, ui.time, made, nodes, c.out.data(), c.marks.data());
    c.tunnel.resize(nodes);
    light_band_tunnels(&ui.session.file, ui.time, nodes, c.tunnel.data());
    return c;
}

float node_x(float left, double node) { return left + static_cast<float>((node - g_view.first) * g_view.px); }

void ruler(const App *a, ImDrawList *dl, ImVec2 at, float width, unsigned nodes)
{
    const LightTrack &f = a->light.session.file;
    const float base = at.y + RULER_H;
    const unsigned step = light_band_step(g_view.px, 40.0);
    for (unsigned n = static_cast<unsigned>(g_view.first) / step * step; n < nodes && node_x(at.x, n) < at.x + width; n += step) {
        const float x = node_x(at.x, n);
        if (x < at.x) continue;
        char label[16];
        snprintf(label, sizeof label, "%u", n);
        dl->AddText(ImVec2(x + 2, at.y), ImGui::GetColorU32(ImGuiCol_TextDisabled), label);
        dl->AddLine(ImVec2(x, base - 5), ImVec2(x, base), ImGui::GetColorU32(ImGuiCol_TextDisabled));
    }
    LightTrackTunnel t;
    for (int i = 0; light_track_get_tunnel(&f, i, &t); ++i) {
        const float x0 = node_x(at.x, t.from), x1 = node_x(at.x, t.to + 1.0);
        if (x1 > at.x && x0 < at.x + width) dl->AddRectFilled(ImVec2(x0 > at.x ? x0 : at.x, base - 4), ImVec2(x1 < at.x + width ? x1 : at.x + width, base - 1), TUNNEL);
    }
    LightTrackPainted p;
    for (int i = 0; a->light.session.engine == 2 && light_track_get_painted(&f, i, &p); ++i) {   // left as painted: over the tunnel's bar
        const float x0 = node_x(at.x, p.from), x1 = node_x(at.x, p.to + 1.0);
        if (x1 > at.x && x0 < at.x + width) dl->AddRectFilled(ImVec2(x0 > at.x ? x0 : at.x, base - 4), ImVec2(x1 < at.x + width ? x1 : at.x + width, base - 1), IM_COL32(240, 150, 60, 255));
    }
    LightTrackLamp l;
    for (int i = 0; light_track_get_lamp(&f, a->light.time, i, &l); ++i) {
        const float x = node_x(at.x, l.node + 0.5);
        if (x >= at.x && x < at.x + width) dl->AddCircleFilled(ImVec2(x, base - 7), 2.5f, IM_COL32(255, 230, 90, 255));
    }
}

// what a cell shows: the row's byte, or in a tunnel the light the game gives it there, in the tunnel's colour
int shown(const Cells &c, unsigned node, int point)
{
    int no_data = 0;
    return light_band_drawn(c.tunnel.data(), c.out.data(), node, point, &no_data);
}

ImU32 cell_colour(const Cells &c, unsigned node, int point)
{
    const int v = shown(c, node, point);
    const LightBandTunnel &t = c.tunnel[node];
    if (!t.inside) return IM_COL32(v, v, v, 255);
    return IM_COL32(static_cast<int>(v * t.cast[0] + 0.5f), static_cast<int>(v * t.cast[1] + 0.5f), static_cast<int>(v * t.cast[2] + 0.5f), 255);
}

void grid(const Cells &c, ImDrawList *dl, ImVec2 at, float width)
{
    const unsigned nodes = c.nodes;
    const unsigned first = static_cast<unsigned>(g_view.first);
    for (int row = 0; row < LT_POINTS; ++row) {
        const int point = light_band_row_point[row];
        const float y0 = at.y + row * ROW_H, y1 = y0 + ROW_H;
        if (g_view.px >= 1.0) {   // a node wide enough to draw
            for (unsigned n = first; n < nodes && node_x(at.x, n) < at.x + width; ++n) {
                const float x0 = node_x(at.x, n), x1 = node_x(at.x, n + 1.0);
                dl->AddRectFilled(ImVec2(x0 > at.x ? x0 : at.x, y0), ImVec2(x1 < at.x + width ? x1 : at.x + width, y1), cell_colour(c, n, point));
            }
        } else {   // several nodes a pixel: the one in the middle of each pixel, runs of one colour as one rectangle
            int from = 0;
            ImU32 shade = 0;   // no cell is transparent: 0 is "none yet"
            for (int x = 0; x <= static_cast<int>(width); ++x) {
                const ImU32 v = x < static_cast<int>(width) ? cell_colour(c, light_band_node_at(&g_view, x + 0.5, nodes), point) : 0;
                if (v == shade) continue;
                if (shade != 0) dl->AddRectFilled(ImVec2(at.x + from, y0), ImVec2(at.x + x, y1), shade);
                from = x, shade = v;
            }
        }
        for (unsigned n = first; n < nodes && node_x(at.x, n) < at.x + width;) {   // an outline round each run of nodes the same lines wrote
            const int mark = c.marks[static_cast<size_t>(n) * LT_POINTS + point];
            unsigned end = n + 1;
            while (end < nodes && c.marks[static_cast<size_t>(end) * LT_POINTS + point] == mark) end++;
            if (mark != 0 && node_x(at.x, end) > at.x) {
                const float x0 = node_x(at.x, n), x1 = node_x(at.x, end);
                dl->AddRect(ImVec2(x0 > at.x ? x0 : at.x, y0), ImVec2(x1 < at.x + width ? x1 : at.x + width, y1), (mark & LIGHT_BAND_PAINT) != 0 ? PAINT_EDGE : (mark & LIGHT_BAND_ROWS) != 0 ? ROWS_EDGE : BRIGHT_EDGE);
            }
            n = end;
        }
        if (g_view.px < 20.0) continue;
        for (unsigned n = first; n < nodes && node_x(at.x, n) < at.x + width; ++n) {
            const int v = shown(c, n, point);
            const ImU32 bg = cell_colour(c, n, point);
            const int lum = (77 * ((bg >> IM_COL32_R_SHIFT) & 255) + 150 * ((bg >> IM_COL32_G_SHIFT) & 255) + 29 * ((bg >> IM_COL32_B_SHIFT) & 255)) >> 8;
            char label[8];
            snprintf(label, sizeof label, "%d", v);
            const float x = node_x(at.x, n) + (static_cast<float>(g_view.px) - ImGui::GetFont()->CalcTextSizeA(10.0f, 1000.0f, 0.0f, label).x) * 0.5f;
            if (x >= at.x) dl->AddText(ImGui::GetFont(), 10.0f, ImVec2(x, y0 + 1.5f), lum > 128 ? IM_COL32(0, 0, 0, 255) : IM_COL32(255, 255, 255, 255), label);
        }
    }
}

// a line down the whole band at each tunnel's mouths, over the cells
void mouths(const App *a, ImDrawList *dl, ImVec2 at, float width)
{
    LightTrackTunnel t;
    for (int i = 0; light_track_get_tunnel(&a->light.session.file, i, &t); ++i)
        for (const float x : { node_x(at.x, t.from), node_x(at.x, t.to + 1.0) })
            if (x >= at.x && x <= at.x + width) dl->AddRectFilled(ImVec2(x - 1, at.y), ImVec2(x + 1, at.y + LT_POINTS * ROW_H), TUNNEL);
}

// the dab under the mouse, and the lines of the nodes it changed
void paint_to(App *a, unsigned node, int row)
{
    unsigned lo, hi;
    if (!light_stroke_to(&g_stroke, node, row, &lo, &hi)) return;
    std::vector<LightTrackPaint> v(hi - lo + 1);
    for (unsigned n = lo; n <= hi; n++) {
        v[n - lo].node = n;
        light_stroke_offsets(&g_stroke, n, v[n - lo].value);
    }
    char why[LT_WHY] = "";
    if (light_track_set_paint(&a->light.session.file, g_stroke_time, v.data(), static_cast<int>(v.size()), why, sizeof why)) app_light_touch_kept(a);
    else snprintf(a->light.error, sizeof a->light.error, "%s", why);
}

int row_at(float y, float top)
{
    const int row = static_cast<int>((y - top) / ROW_H);
    return row < 0 ? 0 : row >= LT_POINTS ? LT_POINTS - 1 : row;
}

// the press is over: what the stroke changed is kept for Undo
void finish_stroke(App *a)
{
    if (g_stroke.weight != nullptr && g_before != nullptr && strcmp(g_stroke_track, a->light.session.track) == 0 && g_stroke.nodes == a->light.session.file.nodes)
        light_undo_push(&a->light.session.undo, &g_stroke, g_stroke_time, g_before, g_before_size, &a->light.session.file);
    else
        free(g_before);
    g_before = nullptr;
    light_stroke_end(&g_stroke);
}

int circuit_of(const App *a) { return strncmp(a->light.session.track, "TR", 2) == 0 || app_kit_circuit(a); }

enum ClipDo { CLIP_CUT, CLIP_COPY, CLIP_PASTE, CLIP_DELETE };

bool clip_can(int what) { return g_has_sel && (what != CLIP_PASTE || g_clip.nodes > 0); }

// one button or key: the copy, and what it does to the file as one Undo step
void clip_do(App *a, int what)
{
    unsigned nodes = 0;
    const unsigned char *made = made_of(a, &nodes);
    if (made == nullptr || !clip_can(what) || g_sel.to >= nodes) return;
    LightTrack *const f = &a->light.session.file;
    if (what == CLIP_CUT || what == CLIP_COPY) {
        if (!light_clip_copy(&g_clip, f, a->light.time, made, nodes, &g_sel)) return;
        if (what == CLIP_COPY) return;
    }
    size_t size = 0, now_size = 0;
    char *const before = light_track_format(f, &size);
    if (before == nullptr) return;
    char why[LT_WHY] = "";
    const bool ok = what == CLIP_PASTE ? light_clip_paste(f, a->light.time, made, nodes, &g_clip, g_sel.from, circuit_of(a), why, sizeof why) != 0
                                       : light_clip_delete(f, a->light.time, made, nodes, &g_sel, why, sizeof why) != 0;
    char *const now = light_track_format(f, &now_size);
    const bool changed = now != nullptr && strcmp(before, now) != 0;
    free(now);
    if (!ok) snprintf(a->light.error, sizeof a->light.error, "%s", why);
    if (!changed) {
        free(before);
        return;
    }
    light_undo_keep(&a->light.session.undo, before, size, f, 0);
    app_light_touch_kept(a);
}

// Cmd+X, C, V, Delete (a Mac's delete key is Backspace) and Esc, while the band has the focus and nothing is typed in
void clip_keys(App *a)
{
    if (!g_selecting || !g_band_keys || !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) || ImGui::GetIO().WantTextInput) return;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) g_has_sel = false;
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_X)) clip_do(a, CLIP_CUT);
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_C)) clip_do(a, CLIP_COPY);
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_V)) clip_do(a, CLIP_PASTE);
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false)) clip_do(a, CLIP_DELETE);
}

// the press marks from where it began to where it is
void mark(unsigned node, int r0, int r1)
{
    g_has_sel = true;
    g_sel.from = node < g_anchor_node ? node : g_anchor_node;
    g_sel.to = node > g_anchor_node ? node : g_anchor_node;
    g_sel.r0 = r0, g_sel.r1 = r1;
}

void frame_cells(ImDrawList *dl, ImVec2 at, float width, unsigned from, unsigned to, int r0, int r1, ImU32 colour, const char *probe)
{
    double left, right;
    if (node_x(at.x, to + 1.0) <= at.x || node_x(at.x, from) >= at.x + width) return;
    light_band_frame(node_x(at.x, from), node_x(at.x, to + 1.0), 3.0, at.x, at.x + width, &left, &right);
    const ImVec2 a((float)left, at.y + r0 * ROW_H), b((float)right, at.y + (r1 + 1) * ROW_H);
    dl->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), IM_COL32(0, 0, 0, 255));
    dl->AddRect(a, b, colour);
    ui_probe_rect(probe, a.x, a.y, b.x - a.x, b.y - a.y);
}

// the marked stretch, and where the copy would land from its first node
void selection(const App *a, const Cells &c, ImDrawList *dl, ImVec2 at, float width)
{
    if (!g_selecting || !g_has_sel || g_sel.to >= c.nodes) return;
    frame_cells(dl, at, width, g_sel.from, g_sel.to, g_sel.r0, g_sel.r1, IM_COL32(255, 255, 255, 255), "light_selection");
    if (g_clip.nodes == 0) return;
    const unsigned n = light_clip_lands(&g_clip, g_sel.from, c.nodes, circuit_of(a)), end = g_sel.from + n;
    const ImU32 landing = IM_COL32(255, 120, 200, 255);
    if (n == 0) return;
    frame_cells(dl, at, width, g_sel.from, (end < c.nodes ? end : c.nodes) - 1, g_clip.r0, g_clip.r1, landing, "light_landing");
    if (end > c.nodes) frame_cells(dl, at, width, 0, end - c.nodes - 1, g_clip.r0, g_clip.r1, landing, "light_landing_wrapped");
}

// "Copy retouches to...": the paint and the Rows lines of the time on screen to the other times of this track, each marked "has it" or "differs", asking first when one is made otherwise (the Track light panel's window)
void copy_retouches_menu(App *a)
{
    const LightTrack &f = a->light.session.file;
    const bool none = light_track_count(&f, a->light.time, LT_PAINT) + light_track_count(&f, a->light.time, LT_ROWS) == 0;
    ImGui::BeginDisabled(none);
    if (ImGui::SmallButton("Copy retouches to...")) ImGui::OpenPopup("##copyretouches");
    ui_probe("light_paint_copy");
    ImGui::EndDisabled();
    why_disabled(none ? "No retouches at this time of day" : nullptr);
    if (!ImGui::BeginPopup("##copyretouches")) return;
    LightTrackCopyPlan plan;
    char why[LT_WHY];
    const bool planned = light_track_copy_plan(&f, LT_COPY_RETOUCHES, a->light.time, 0, 0xfu, &plan, why, sizeof why) != 0;
    for (int t = 0; t < LT_TIMES; ++t) {
        if (t == a->light.time) continue;
        const char *name = light_ui_time_name(t);
        if (ImGui::Selectable(name, false, ImGuiSelectableFlags_None, ImVec2(120, 0))) app_light_copy(a, LT_COPY_RETOUCHES, 0, 1u << t, 0);
        char probe[32];
        snprintf(probe, sizeof probe, "paint_copy_%s", name);
        ui_probe(probe);
        if (!planned || (plan.to[t].action != LT_COPY_SAME && plan.to[t].action != LT_COPY_CLASH)) continue;
        ImGui::SameLine();
        const bool same = plan.to[t].action == LT_COPY_SAME;
        if (same) ImGui::TextDisabled("has it");
        else ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.2f, 1.0f), "differs");
        snprintf(probe, sizeof probe, "paint_copy_%s_%s", same ? "has" : "differs", name);
        ui_probe(probe);
    }
    ImGui::Separator();
    if (ImGui::Selectable("All others")) app_light_copy(a, LT_COPY_RETOUCHES, 0, 0xfu & ~(1u << a->light.time), 0);
    ui_probe("paint_copy_all");
    ImGui::EndPopup();
}

// the cells a dab under the pointer would reach
void footprint(const Cells &c, ImDrawList *dl, ImVec2 at, float width)
{
    const ImGuiIO &io = ImGui::GetIO();
    unsigned n0, n1;
    int r0, r1;
    light_brush_footprint(&g_brush, light_band_node_at(&g_view, io.MousePos.x - at.x, c.nodes), row_at(io.MousePos.y, at.y), c.nodes, &n0, &n1, &r0, &r1);
    double left, right;
    light_band_frame(node_x(at.x, n0), node_x(at.x, n1 + 1.0), 5.0, at.x, at.x + width, &left, &right);
    const ImVec2 a((float)left, at.y + r0 * ROW_H), b((float)right, at.y + (r1 + 1) * ROW_H);
    dl->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), IM_COL32(0, 0, 0, 255));   // black round white: seen on a white cell as on a dark one
    dl->AddRect(a, b, IM_COL32(255, 255, 255, 255));
    ui_probe_rect("light_brush_footprint", a.x, a.y, b.x - a.x, b.y - a.y);
}

enum ToolIcon { ICON_LOOK, ICON_SELECT, ICON_LIGHTEN, ICON_DARKEN, ICON_FLATTEN, ICON_SMOOTH, ICON_ERASE, ICON_CUT, ICON_COPY, ICON_PASTE, ICON_DELETE };

// A tool's icon in a square of side `s` at `p`, drawn with lines so that it is sharp at every UI scale
void tool_icon(ImDrawList *d, ImVec2 p, float s, int icon, ImU32 ink)
{
    const auto at = [&](float x, float y) { return ImVec2(p.x + s * x, p.y + s * y); };
    const float t = s / 14.0f;
    const auto line = [&](float x0, float y0, float x1, float y1) { d->AddLine(at(x0, y0), at(x1, y1), ink, t); };
    const auto box = [&](float x0, float y0, float x1, float y1) { d->AddRect(at(x0, y0), at(x1, y1), ink, t, 0, t); };
    switch (icon) {
    case ICON_LOOK:   // a hand
        for (int f = 0; f < 4; f++) line(0.36f + 0.12f * f, f == 0 || f == 3 ? 0.32f : 0.22f, 0.36f + 0.12f * f, 0.58f);
        line(0.22f, 0.48f, 0.38f, 0.66f);
        d->AddRectFilled(at(0.34f, 0.55f), at(0.76f, 0.80f), ink, s * 0.1f);
        break;
    case ICON_SELECT:   // a dashed frame
        for (int k = 0; k < 3; k++) {
            const float a = 0.20f + 0.23f * k, b = a + 0.13f;
            line(a, 0.22f, b, 0.22f), line(a, 0.78f, b, 0.78f), line(0.20f, a + 0.02f, 0.20f, b + 0.02f), line(0.80f, a + 0.02f, 0.80f, b + 0.02f);
        }
        break;
    case ICON_LIGHTEN:
    case ICON_DARKEN:   // a sun with a plus or a minus beside it
        d->AddCircle(at(0.40f, 0.56f), s * 0.13f, ink, 0, t);
        for (int k = 0; k < 8; k++) {
            const float c = cosf(0.785398f * k), n = sinf(0.785398f * k);
            line(0.40f + 0.20f * c, 0.56f + 0.20f * n, 0.40f + 0.29f * c, 0.56f + 0.29f * n);
        }
        line(0.65f, 0.24f, 0.89f, 0.24f);
        if (icon == ICON_LIGHTEN) line(0.77f, 0.12f, 0.77f, 0.36f);
        break;
    case ICON_FLATTEN:   // a level line under two arrows
        line(0.18f, 0.66f, 0.82f, 0.66f);
        for (float x : { 0.34f, 0.66f }) line(x, 0.22f, x, 0.54f), line(x, 0.54f, x - 0.09f, 0.44f), line(x, 0.54f, x + 0.09f, 0.44f);
        break;
    case ICON_SMOOTH:   // a wave
        d->AddBezierCubic(at(0.14f, 0.56f), at(0.34f, 0.08f), at(0.62f, 0.94f), at(0.86f, 0.44f), ink, t * 1.3f);
        break;
    case ICON_ERASE:   // an eraser
        d->AddQuad(at(0.18f, 0.58f), at(0.52f, 0.20f), at(0.82f, 0.44f), at(0.48f, 0.80f), ink, t);
        line(0.35f, 0.39f, 0.65f, 0.63f), line(0.30f, 0.82f, 0.82f, 0.82f);
        break;
    case ICON_CUT:   // scissors
        d->AddCircle(at(0.26f, 0.72f), s * 0.10f, ink, 0, t), d->AddCircle(at(0.74f, 0.72f), s * 0.10f, ink, 0, t);
        line(0.32f, 0.64f, 0.70f, 0.18f), line(0.68f, 0.64f, 0.30f, 0.18f);
        break;
    case ICON_COPY:   // two sheets
        box(0.20f, 0.16f, 0.60f, 0.66f), box(0.40f, 0.34f, 0.80f, 0.84f);
        break;
    case ICON_PASTE:   // a clipboard
        box(0.24f, 0.22f, 0.76f, 0.84f);
        d->AddRectFilled(at(0.37f, 0.14f), at(0.63f, 0.30f), ink, t);
        line(0.34f, 0.48f, 0.66f, 0.48f), line(0.34f, 0.64f, 0.66f, 0.64f);
        break;
    default:   // a bin
        line(0.20f, 0.28f, 0.80f, 0.28f), line(0.40f, 0.18f, 0.60f, 0.18f);
        line(0.28f, 0.28f, 0.34f, 0.84f), line(0.72f, 0.28f, 0.66f, 0.84f), line(0.34f, 0.84f, 0.66f, 0.84f);
        line(0.44f, 0.40f, 0.45f, 0.72f), line(0.56f, 0.40f, 0.55f, 0.72f);
    }
}

// The toolbox: one strip of square buttons, the tools first and then what acts on the selection; on hover each says what it is
void toolbox(App *a)
{
    static const struct { const char *name, *hint, *probe; int tool; } TOOLS[] = {
        { "Look", "a click takes the view there", "light_brush_look", -1 },
        { "Select", "drag over cells, or on the ruler for every row", "light_select", -1 },
        { "Lighten", "paint more light", "light_brush_lighten", LIGHT_BRUSH_LIGHTEN },
        { "Darken", "paint less light", "light_brush_darken", LIGHT_BRUSH_DARKEN },
        { "Flatten", "take the cells to a value", "light_brush_flatten", LIGHT_BRUSH_FLATTEN },
        { "Smooth", "blur the light along the road", "light_brush_smooth", LIGHT_BRUSH_SMOOTH },
        { "Erase", "take the paint out", "light_brush_erase", LIGHT_BRUSH_ERASE },
        { "Cut (Cmd+X)", "copy the selection and take its retouches out", "light_clip_cut", -1 },
        { "Copy (Cmd+C)", "copy the selected cells", "light_clip_copy", -1 },
        { "Paste (Cmd+V)", "put the copy from the marked node on", "light_clip_paste", -1 },
        { "Delete (Delete key)", "take the paint and the Rows values out", "light_clip_delete", -1 } };
    const float side = floorf(ImGui::GetFrameHeight() * 1.25f);
    ImDrawList *d = ImGui::GetWindowDrawList();
    for (int i = 0; i < 11; i++) {
        const int what = i - ICON_CUT;   // Cut, Copy, Paste and Delete act at once; the rest are the tool in use
        if (i > 0) {
            const float gap = i == ICON_LIGHTEN || i == ICON_CUT ? side * 0.4f : 2.0f;
            if (ImGui::GetItemRectMax().x + gap + side < ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x) ImGui::SameLine(0.0f, gap);   // a narrow window takes a second line
        }
        const bool in_use = i == ICON_LOOK ? !g_painting_on && !g_selecting : i == ICON_SELECT ? g_selecting : what < 0 && g_painting_on && g_brush.tool == TOOLS[i].tool;
        const bool can = what < 0 || (g_selecting && clip_can(what));
        ImGui::BeginDisabled(!can);
        if (in_use) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        ImGui::PushID(i);
        const bool hit = ImGui::Button("##tool", ImVec2(side, side));
        ImGui::PopID();
        if (in_use) ImGui::PopStyleColor();
        ui_probe(TOOLS[i].probe);
        if (ImGui::IsItemActivated()) g_band_keys = true;
        tool_icon(d, ImGui::GetItemRectMin(), side, i, ImGui::GetColorU32(ImGuiCol_Text));
        if (in_use) d->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(ImGuiCol_CheckMark), ImGui::GetStyle().FrameRounding, 0, 2.0f);
        ImGui::EndDisabled();
        char tip[160];
        const char *const not_now = can ? "" : !g_selecting || !g_has_sel ? ". Mark cells with Select first" : ". Nothing copied yet";
        snprintf(tip, sizeof tip, "%s: %s%s", TOOLS[i].name, TOOLS[i].hint, not_now);
        why_disabled(tip);
        if (!hit) continue;
        if (what >= 0) clip_do(a, what);
        else g_painting_on = TOOLS[i].tool >= 0, g_selecting = i == ICON_SELECT, g_brush.tool = TOOLS[i].tool >= 0 ? TOOLS[i].tool : g_brush.tool;
    }
    ImGui::AlignTextToFramePadding();
    const char *name = g_selecting ? "Select" : "Look";
    for (const auto &tool : TOOLS)
        if (g_painting_on && tool.tool == g_brush.tool) name = tool.name;
    ImGui::TextUnformatted(name);
    ui_probe("light_tool_name");
}

// the tools, and the settings of the one picked
void toolbar(App *a)
{
    toolbox(a);
    if (!g_painting_on) return;
    ImGui::SameLine();
    // each slider says what it is inside itself, and they share the row: the photo's window is narrow
    const bool value = g_brush.tool != LIGHT_BRUSH_ERASE && g_brush.tool != LIGHT_BRUSH_SMOOTH, flat = g_brush.tool == LIGHT_BRUSH_FLATTEN;
    const ImGuiStyle &st = ImGui::GetStyle();
    const float soft_w = ImGui::GetFrameHeight() + st.ItemInnerSpacing.x + ImGui::CalcTextSize("Soft").x;
    const float each = (ImGui::GetContentRegionAvail().x - soft_w - (value ? 3.0f : 2.0f) * st.ItemSpacing.x) / (value ? 3.0f : 2.0f);
    const float w = each < ImGui::GetFontSize() * 9 ? each : ImGui::GetFontSize() * 9;
    if (value) {
        ImGui::SetNextItemWidth(w);
        ImGui::SliderInt(flat ? "##value" : "##strength", flat ? &g_brush.value : &g_brush.strength, flat ? 0 : 1, 255, flat ? "to %d" : "strength %d", ImGuiSliderFlags_AlwaysClamp);
        ui_probe(flat ? "light_brush_value" : "light_brush_strength");
        ImGui::SameLine();
    }
    ImGui::SetNextItemWidth(w);
    ImGui::SliderInt("##nodes", &g_brush.nodes, 0, 50, "\xc2\xb1%d nodes", ImGuiSliderFlags_AlwaysClamp);
    ui_probe("light_brush_nodes");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(w);
    ImGui::SliderInt("##points", &g_brush.points, 0, 5, "\xc2\xb1%d points", ImGuiSliderFlags_AlwaysClamp);
    ui_probe("light_brush_points");
    ImGui::SameLine();
    bool soft = g_brush.soft != 0;
    if (ImGui::Checkbox("Soft", &soft)) g_brush.soft = soft ? 1 : 0;
    ui_probe("light_brush_soft");
}

// the mouse over the cells: the wheel zooms about it, a drag moves along, a click takes the photo there, a tooltip says the cell; with a tool picked the left button paints and the
// other two move along
void mouse(App *a, const Cells &c, ImVec2 at, float width)
{
    ImGuiIO &io = ImGui::GetIO();
    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
    const double x = io.MousePos.x - at.x;
    if (ImGui::IsItemHovered()) {
        if (io.MouseWheel != 0) light_band_zoom(&g_view, x, pow(1.25, io.MouseWheel), c.nodes, width);
        const int row = static_cast<int>((io.MousePos.y - at.y) / ROW_H);
        if (row >= 0 && row < LT_POINTS) {
            const unsigned n = light_band_node_at(&g_view, x, c.nodes);
            const size_t i = static_cast<size_t>(n) * LT_POINTS + light_band_row_point[row];
            const LightBandTunnel &t = c.tunnel[n];
            int no_data = 0;
            const int drawn = light_band_drawn(c.tunnel.data(), c.out.data(), n, light_band_row_point[row], &no_data);
            const char *const why = no_data ? "\n0 = no data, drawn lit" : "";
            if (t.inside) ImGui::SetTooltip("node %u, point %s: %d (made %d)\nRow %d x tunnel %.3g%% = %d%s", n, ROW_LABEL[row], c.out[i], c.made[i], no_data ? 255 : c.out[i], t.percent, drawn, why);
            else ImGui::SetTooltip("node %u, point %s: %d (made %d)%s", n, ROW_LABEL[row], c.out[i], c.made[i], why);
        }
    }
    if (ImGui::IsItemActivated()) {
        g_dragged = false;
        finish_stroke(a);
        unsigned nodes = 0;
        const unsigned char *made = made_of(a, &nodes);
        g_stroke_time = a->light.time;
        if (g_painting_on && ImGui::IsMouseDown(ImGuiMouseButton_Left) && made != nullptr && light_stroke_begin(&g_stroke, &g_brush, &a->light.session.file, g_stroke_time, made, nodes)) {
            snprintf(g_stroke_track, sizeof g_stroke_track, "%s", a->light.session.track);
            g_before = light_track_format(&a->light.session.file, &g_before_size);
        }
    }
    if (g_painting_on) {
        if (ImGui::IsItemActive() && g_stroke.weight != nullptr && g_stroke.nodes == c.nodes && g_stroke_time == a->light.time)
            paint_to(a, light_band_node_at(&g_view, x, c.nodes), row_at(io.MousePos.y, at.y));
        if (ImGui::IsItemActive() && (ImGui::IsMouseDragging(ImGuiMouseButton_Right) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle))) light_band_pan(&g_view, io.MouseDelta.x, c.nodes, width);
        if (ImGui::IsItemDeactivated()) finish_stroke(a);
        return;
    }
    if (g_selecting) {
        const unsigned n = light_band_node_at(&g_view, x, c.nodes);
        const int row = row_at(io.MousePos.y, at.y);
        if (ImGui::IsItemActivated() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) g_anchor_node = n, g_anchor_row = row;
        if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) mark(n, row < g_anchor_row ? row : g_anchor_row, row > g_anchor_row ? row : g_anchor_row);
        if (ImGui::IsItemActive() && (ImGui::IsMouseDragging(ImGuiMouseButton_Right) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle))) light_band_pan(&g_view, io.MouseDelta.x, c.nodes, width);
        return;
    }
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        light_band_pan(&g_view, io.MouseDelta.x, c.nodes, width);
        g_dragged = true;
    }
    if (ImGui::IsItemDeactivated() && !g_dragged) {
        const unsigned n = light_band_node_at(&g_view, x, c.nodes);
        app_light_set_node(a, static_cast<long>(n));
        // in a tunnel the Tunnels tab opens on its row
        a->light.tunnel_mark = light_band_row_of(&a->light.session.file, n) >= 0 ? n + 1 : 0;
        a->light.tunnel_goto = a->light.tunnel_mark != 0;
    }
}

}   // namespace

float light_band_height(const App *a)
{
    unsigned nodes = 0;
    if (made_of(a, &nodes) == nullptr) return 0.0f;
    return 2.0f * ImGui::GetFrameHeightWithSpacing() + RULER_H + LT_POINTS * ROW_H + 2.0f * ImGui::GetStyle().ItemSpacing.y;
}

void light_band_draw(App *a)
{
    unsigned nodes = 0;
    const unsigned char *made = made_of(a, &nodes);
    if (made == nullptr) return;
    const Cells &c = cells_of(a, made, nodes);
    const float width = ImGui::GetContentRegionAvail().x - LABEL_W;
    if (width < 50.0f) return;
    if (strcmp(g_view_of, a->light.session.track) != 0 || g_view_nodes != nodes) {
        snprintf(g_view_of, sizeof g_view_of, "%s", a->light.session.track);
        g_view_nodes = nodes;
        g_has_sel = false;
        light_band_whole(&g_view, nodes, width);
    }
    light_band_fit(&g_view, nodes, width);
    if (ImGui::SmallButton("Whole track")) light_band_whole(&g_view, nodes, width);
    ui_probe("light_band_whole");
    ImGui::SameLine();
    help_marker("The light of every point of the road along the track, as the track's file leaves it: the game's made rows, then the Rows, Brightness and paint lines. An orange outline is a Rows line, a "
                "blue one a Brightness line, a green one a paint line. Inside a tunnel a cell shows what the game draws there, the row's light x the tunnel's Light % in its colour, between purple lines at its mouths; the Tunnels tab changes a whole tunnel or a stretch of it, and the band retouches single points on top. Not in the cells: walls %, the lamps (dots on the ruler), tones, headlights and the night's darkness. The wheel zooms, a drag moves along, "
                "with no tool picked a click puts the photo there, and in a tunnel also opens Tunnels on its row. With one, a drag paints: Lighten and Darken give a stroke "
                "its strength at the centre, Flatten takes the cells to a value, Erase takes the paint out, Smooth blurs the light along the road (a step, a tunnel's mouth) over the nodes the brush reaches; nodes and points are the brush's reach each way, Soft fades it to the edge. The right button moves "
                "along while a tool is picked. Select marks a stretch (a drag over cells, or on the ruler for every row; a click for one cell): Cut, Copy, Paste and Delete (Cmd+X, C, V, Delete) act on it, Esc drops it. Paste puts the copied values from the marked node on, over what is there, on the rows they were copied from, "
                "shown by a pink frame; at another time of day too. Inside a tunnel the value copied is the row's own, not the one the cell shows. Delete takes the paint and the Rows values out. The white frame is what a dab there would reach. Undo (Cmd+Z) takes the last stroke back, up to 32; Copy retouches to... puts this time of day's paint and Rows values at this track's other times; Copy to... in the Track light panel takes single lines, also to other tracks. "
                "Save keeps the paint, Revert drops it.");
    ImGui::SameLine();
    copy_retouches_menu(a);

    // a click anywhere takes the keys from the band; the band, its ruler and its tools take them back below
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right)) g_band_keys = false;
    toolbar(a);

    ImDrawList *dl = ImGui::GetWindowDrawList();
    const ImVec2 top = ImGui::GetCursorScreenPos();
    const ImVec2 at(top.x + LABEL_W, top.y + RULER_H);
    for (int row = 0; row < LT_POINTS; ++row) dl->AddText(ImVec2(top.x, at.y + row * ROW_H), ImGui::GetColorU32(ImGuiCol_Text), ROW_LABEL[row]);
    ruler(a, dl, ImVec2(at.x, top.y), width, nodes);
    grid(c, dl, at, width);
    mouths(a, dl, at, width);
    const float cursor = node_x(at.x, a->light.node + 0.5);
    if (cursor >= at.x && cursor < at.x + width) dl->AddLine(ImVec2(cursor, top.y), ImVec2(cursor, at.y + LT_POINTS * ROW_H), IM_COL32(255, 60, 60, 255), 1.5f);

    ImGui::SetCursorScreenPos(at);
    ImGui::InvisibleButton("##band", ImVec2(width, LT_POINTS * ROW_H), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    ui_probe("light_band");
    if (ImGui::IsItemActivated()) g_band_keys = true;
    const bool over = ImGui::IsItemHovered() || ImGui::IsItemActive();
    mouse(a, c, at, width);
    ImGui::SetCursorScreenPos(ImVec2(at.x, top.y));   // a drag on the ruler marks every row of a stretch
    ImGui::InvisibleButton("##ruler", ImVec2(width, RULER_H));
    ui_probe("light_ruler");
    if (g_selecting && ImGui::IsItemActive()) {
        const unsigned n = light_band_node_at(&g_view, ImGui::GetIO().MousePos.x - at.x, nodes);
        if (ImGui::IsItemActivated()) g_anchor_node = n, g_band_keys = true;
        mark(n, 0, LT_POINTS - 1);
    }
    ImGui::SetCursorScreenPos(ImVec2(top.x, at.y + LT_POINTS * ROW_H));
    ImGui::Dummy(ImVec2(0, 0));
    if (g_painting_on && over) footprint(c, dl, at, width);
    clip_keys(a);
    selection(a, c, dl, at, width);
}

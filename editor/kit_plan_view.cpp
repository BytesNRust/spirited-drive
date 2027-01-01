// The plan of a whole track's stage: its road, edges and scenery drawn, and what the mouse picks and drags in it.
#include "kit_panel_internal.h"
extern "C" {
#include "formats/road_reshape.h"
#include "kit_reshape.h"
}
#include "panels.h"
#include "step_nav.h"
#include "ui_probe.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace kit_ui {

// the view that shows the whole stage, with a margin
void plan_line(ImDrawList *list, const View &v, const ImVec2 &origin, const KitPlanPoint *points, int count, bool closed, ImU32 colour, float width)
{
    static ImVec2 screen[TRI_NODE_CAPACITY];
    for (int i = 0; i < count; ++i) {
        double x, y;
        view_to_screen(&v, points[i].x, points[i].z, &x, &y);
        screen[i] = ImVec2(origin.x + (float)x, origin.y + (float)y);
    }
    list->AddPolyline(screen, count, colour, closed ? ImDrawFlags_Closed : ImDrawFlags_None, width);
}

// each run of nodes with `bit` of KitPlan::light as a wide band under the road's line
void plan_band(ImDrawList *list, const View &v, const ImVec2 &origin, const KitPlan &p, int bit, ImU32 colour, float width)
{
    for (int i = 0, from = -1; i <= p.nodes; ++i) {
        const bool in = i < p.nodes && (p.light[i] & bit) != 0;
        if (in && from < 0) from = i;
        if (!in && from >= 0) plan_line(list, v, origin, p.centre + from, std::min(i - from + 1, p.nodes - from), false, colour, width), from = -1;
    }
}

// Drive from here and the live view start at the picked node
void follow_pick(App *a, const KitPlan &p)
{
    static KitNumbering cuts;
    cuts.list.splice_count = std::min(p.splices, (int)ROAD_SPLICE_MAX);
    std::copy(p.splice, p.splice + cuts.list.splice_count, cuts.list.splice);
    cuts.redraws = p.redraws;
    std::copy(p.redraw, p.redraw + p.redraws, cuts.redraw);
    unsigned built;
    a->live_along = (int)kit_reshape_built_node(&cuts, (unsigned)a->kit_from, (unsigned)p.nodes, &built);
}

// the Layout step: point `i` picked, its node the picked one; with Shift the stretch grows to it
void select_point(App *a, int i, bool grow)
{
    const KitPoints *points = a->kit_points;
    const KitPlan *p = a->kit_plan;
    if (points == NULL || p == NULL || i < 0 || i >= points->count) return;
    const int node = points->node[i];
    a->kit_point_sel = i;
    a->kit_to = grow ? std::max(a->kit_to, node) : node;
    a->kit_from = grow ? std::min(a->kit_from, node) : node;
    follow_pick(a, *p);
}

// a click in the plan picks the nearest node within reach; with Shift the pick grows to it
void pick_node(App *a, const KitPlan &p, const View &v, ImVec2 origin, ImVec2 mouse, bool grow)
{
    int best = -1;
    double reach = 12.0 * 12.0;
    for (int i = 0; i < p.nodes; ++i) {
        double x, y;
        view_to_screen(&v, p.centre[i].x, p.centre[i].z, &x, &y);
        const double dx = origin.x + x - mouse.x, dy = origin.y + y - mouse.y, d = dx * dx + dy * dy;
        if (d <= reach) best = i, reach = d;
    }
    if (best < 0) return;
    if (grow) a->kit_from = std::min(a->kit_from, best), a->kit_to = std::max(a->kit_to, best);
    else a->kit_from = a->kit_to = best;
    a->kit_point_sel = -1;
    follow_pick(a, p);
}

// the Edges and scenery step's mouse in the plan: an object is picked by pressing on it and moves with a drag; a click elsewhere places one, when asked to.
// 1 while an object is held, so that the drag does not move the view
bool scenery_mouse(App *a, const KitPlan &p, const View &v, ImVec2 origin)
{
    static int held = -1;
    static double off_x, off_z;   // from the pointer to the held object
    const ImGuiIO &io = ImGui::GetIO();
    double x, z;
    view_to_world(&v, io.MousePos.x - origin.x, io.MousePos.y - origin.y, &x, &z);
    if (ImGui::IsItemActivated()) {
        held = -1;
        double reach = 8.0 * 8.0;
        for (int i = 0; i < p.marks; ++i) {
            double sx, sy;
            view_to_screen(&v, p.mark[i].x, p.mark[i].z, &sx, &sy);
            const double dx = origin.x + sx - io.MousePos.x, dy = origin.y + sy - io.MousePos.y, d = dx * dx + dy * dy;
            if (d <= reach) held = i, reach = d, off_x = p.mark[i].x - x, off_z = p.mark[i].z - z;
        }
        if (held >= 0) app_kit_scenery_select(a, held, 0);
    }
    const bool holding = held >= 0;
    if (ImGui::IsItemDeactivated()) {
        const bool click = io.MouseDragMaxDistanceSqr[0] < 16;
        if (holding && !click) app_kit_scenery_move(a, held, x + off_x, z + off_z);
        else if (!holding && click) {
            if (a->kit_place) app_kit_scenery_add(a, x, z);
            else a->kit_sel = -1;
        }
        held = -1;
    }
    return holding;
}

// the round handle in the middle of a picked stretch of 5 nodes or more: dragged, the road between the stretch's ends follows it.
// 1 while it is held, so that the drag does not move the view; the road it would make is drawn meanwhile
bool reshape_handle(App *a, const KitPlan &p, const View &v, ImVec2 origin, ImDrawList *list)
{
    static bool held = false;
    static double from_x, from_z;
    const int first = a->kit_from, last = a->kit_to, at = (first + last) / 2;
    if (last - first < 4 || last >= p.nodes) return held = false;
    const ImGuiIO &io = ImGui::GetIO();
    double x, z, hx, hy;
    view_to_world(&v, io.MousePos.x - origin.x, io.MousePos.y - origin.y, &x, &z);
    view_to_screen(&v, p.centre[at].x, p.centre[at].z, &hx, &hy);
    const ImVec2 handle(origin.x + (float)hx, origin.y + (float)hy);
    if (ImGui::IsItemActivated()) {
        const float dx = handle.x - io.MousePos.x, dy = handle.y - io.MousePos.y;
        held = dx * dx + dy * dy <= 8.0f * 8.0f;
        from_x = x, from_z = z;
    }
    const bool dragged = held && io.MouseDragMaxDistanceSqr[0] >= 16;
    if (held && ImGui::IsItemDeactivated()) {
        held = false;
        if (dragged) app_kit_reshape_drag(a, first, at, last, x - from_x, z - from_z);
        return true;
    }
    const RoadReshape shown = { first, at, last, x - from_x, z - from_z, 0, 0, 0 };
    ImVec2 before;
    for (int i = first; dragged && i <= last; ++i) {
        const double w = road_reshape_weight(&shown, i);
        double sx, sy;
        view_to_screen(&v, p.centre[i].x + w * shown.dx, p.centre[i].z + w * shown.dz, &sx, &sy);
        const ImVec2 now(origin.x + (float)sx, origin.y + (float)sy);
        if (i > first) list->AddLine(before, now, PLAN_PICKED, 2.0f);
        before = now;
    }
    list->AddCircleFilled(dragged ? io.MousePos : handle, 5, PLAN_PICKED);
    ui_probe_rect("kit_reshape_handle", handle.x - 4, handle.y - 4, 8, 8);
    return held;
}

// the Layout step's handles: a press picks the point under the mouse, a drag moves it and the road between its neighbours follows (drawn meanwhile).
// 1 while one is held, so that the drag does not move the view
bool point_handles(App *a, const KitPlan &p, const View &v, ImVec2 origin, ImDrawList *list)
{
    static int held = -1;
    static double from_x, from_z;
    const KitPoints *points = a->kit_points;
    if (points == NULL) return held = -1, false;
    const ImGuiIO &io = ImGui::GetIO();
    const auto screen = [&](double x, double z) {
        double sx, sy;
        view_to_screen(&v, x, z, &sx, &sy);
        return ImVec2(origin.x + (float)sx, origin.y + (float)sy);
    };
    double x, z;
    view_to_world(&v, io.MousePos.x - origin.x, io.MousePos.y - origin.y, &x, &z);
    if (ImGui::IsItemActivated()) {
        held = -1;
        float reach = 8.0f * 8.0f;
        for (int i = 0; i < points->count; ++i) {
            const int node = points->node[i];
            if (node >= p.nodes) continue;
            const ImVec2 at = screen(p.centre[node].x, p.centre[node].z);
            const float dx = at.x - io.MousePos.x, dy = at.y - io.MousePos.y, d = dx * dx + dy * dy;
            if (d <= reach) held = i, reach = d;
        }
        if (held >= 0) select_point(a, held, io.KeyShift), from_x = x, from_z = z;
    }
    const bool holding = held >= 0;
    const bool movable = holding && kit_points_movable(points, held);
    const bool dragged = movable && io.MouseDragMaxDistanceSqr[0] >= 16;
    if (holding && ImGui::IsItemDeactivated()) {
        const int i = held;
        held = -1;
        if (dragged) app_kit_point_move(a, i, x - from_x, z - from_z);
        return true;
    }
    if (dragged) {
        const RoadReshape shown = { points->node[held - 1], points->node[held], points->node[held + 1], x - from_x, z - from_z, 0, 0, 0 };
        double bx = 0, bz = 0, cx = 0, cz = 0;
        for (int i = shown.first; i <= shown.last && i < p.nodes; ++i) {
            const double w = road_reshape_weight(&shown, i), nx = p.centre[i].x + w * shown.dx, nz = p.centre[i].z + w * shown.dz;
            if (i > shown.first) {
                const int limit = i > shown.first + 1 ? kit_road_limit(bx, bz, cx, cz, nx, nz) : KIT_ROAD_EASY;
                list->AddLine(screen(cx, cz), screen(nx, nz), limit == KIT_ROAD_LIMIT ? PLAN_CUT : limit == KIT_ROAD_TIGHT ? PLAN_TIGHT : PLAN_PICKED, 2.0f);
            }
            bx = cx, bz = cz, cx = nx, cz = nz;
        }
    }
    for (int i = 0; i < points->count; ++i) {
        const int node = points->node[i];
        if (node >= p.nodes) continue;
        const ImVec2 at = screen(p.centre[node].x, p.centre[node].z);
        if (i != a->kit_point_sel) {
            list->AddCircleFilled(at, 3.5f, PLAN_ROAD);
            continue;
        }
        list->AddCircleFilled(dragged ? io.MousePos : at, 5, PLAN_PICKED);
        if (kit_points_movable(points, i)) ui_probe_rect("kit_point_handle", at.x - 4, at.y - 4, 8, 8);
    }
    return holding;
}

// the stage's road from its nodes, the terrain's outline and the scenery: drag to move, wheel to zoom
void plan_view(App *a)
{
    const int stages = kit_art_stages(a->dir);
    if (a->kit_plan == NULL) app_kit_plan_show(a, 1);
    for (int i = 1; stages > 1 && i <= stages; ++i) {
        char label[24], probe[32];
        kit_art_stage_name(app_kit_circuit(a), i, label, sizeof label);
        std::snprintf(probe, sizeof probe, "kit_plan_stage%d", i);
        if (i > 1) ImGui::SameLine();
        if (ImGui::RadioButton(label, a->kit_plan != NULL && a->kit_plan->stage == i)) app_kit_plan_show(a, i);
        ui_probe(probe);
    }
    const KitPlan *p = a->kit_plan;
    if (p == NULL || p->nodes == 0) {
        ImGui::TextDisabled("The road of this stage cannot be shown: the status bar says why.");
        return;
    }
    const bool objects = std::strcmp(step_nav_active(a), "Edges and scenery") == 0;
    const bool layout = std::strcmp(step_nav_active(a), "Layout") == 0;
    const bool card = !objects && !layout;
    if (card) stretch_rows(a, *p);
    if (objects) edge_rows(a, *p);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImVec2 size = ImGui::GetContentRegionAvail();
    if (size.x < 1) return;   // no height left is a scroll, not no plan
    size.y = std::max(size.y, ImGui::GetFontSize() * 16);   // with the sections open the window scrolls; the plan stays usable
    View &v = a->kit_view;
    ImGui::InvisibleButton("kit_plan", size);
    ui_probe("kit_plan");
    const bool resized = v.width != (int)size.x || v.height != (int)size.y;   // the saved layout settles after the first frame
    v.width = (int)size.x, v.height = (int)size.y;
    if (v.scale <= 0 || (resized && !a->kit_view_moved)) kit_plan_fit(p, &v, v.width, v.height);
    const ImGuiIO &io = ImGui::GetIO();
    ImDrawList *list = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + size.x, origin.y + size.y);
    list->PushClipRect(origin, end, true);
    list->AddRectFilled(origin, end, PLAN_BACKGROUND);
    const bool holding = objects && scenery_mouse(a, *p, v, origin);
    static bool reshaping = false, pointing = false;
    if (ImGui::IsItemActivated()) reshaping = false;
    if (ImGui::IsItemActive() && !holding && !reshaping && !pointing && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0))
        {
        double x0, z0, x1, z1;   // the world under the mouse stays under it
        view_to_world(&v, 0, 0, &x0, &z0);
        view_to_world(&v, io.MouseDelta.x, io.MouseDelta.y, &x1, &z1);
        v.cx -= x1 - x0, v.cz -= z1 - z0, a->kit_view_moved = 1;
    }
    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);   // over the plan the wheel zooms; the window under it does not scroll
    if (ImGui::IsItemHovered() && io.MouseWheel != 0)   // about the middle of the view
        a->kit_view_moved = 1, v.scale = std::min(std::max(v.scale * std::pow(VIEW_ZOOM_STEP, (double)io.MouseWheel), (double)KIT_PLAN_SCALE_MIN), (double)VIEW_SCALE_MAX);
    const bool drawing = layout && a->kit_drawing && a->kit_draw_stage == p->stage;
    if (!objects && !reshaping && !pointing && ImGui::IsItemDeactivated() && io.MouseDragMaxDistanceSqr[0] < 16) {
        if (!drawing) pick_node(a, *p, v, origin, io.MousePos, io.KeyShift);
        else if (a->kit_draw_count < ROAD_REDRAW_POINTS_MAX) {
            double *const at = a->kit_draw[a->kit_draw_count++];
            view_to_world(&v, io.MousePos.x - origin.x, io.MousePos.y - origin.y, &at[0], &at[1]);
            std::snprintf(a->status, sizeof a->status, "point %d of %d at x %.0f, z %.0f", a->kit_draw_count, ROAD_REDRAW_POINTS_MAX, at[0], at[1]);
        }
    }
    const float half = std::min(std::max((float)v.scale * 1.5f, 1.0f), 3.0f);   // a mark is small when the whole stage is in view: the road stays readable
    for (int i = 0; i < p->marks; ++i) {
        double x, y;
        view_to_screen(&v, p->mark[i].x, p->mark[i].z, &x, &y);
        const ImVec2 at(origin.x + (float)x, origin.y + (float)y);
        list->AddRectFilled(ImVec2(at.x - half, at.y - half), ImVec2(at.x + half, at.y + half), PLAN_SCENERY);
    }
    plan_line(list, v, origin, p->left, p->nodes, p->circuit != 0, PLAN_EDGE, 1);
    plan_line(list, v, origin, p->right, p->nodes, p->circuit != 0, PLAN_EDGE, 1);
    plan_band(list, v, origin, *p, KIT_PLAN_ROOF, PLAN_ROOF, 15);   // wider: shows as an edge beside the light file's tunnel
    plan_band(list, v, origin, *p, KIT_PLAN_TUNNEL, PLAN_TUNNEL, 9);
    plan_line(list, v, origin, p->centre, p->nodes, p->circuit != 0, PLAN_ROAD, 2);
    for (int i = 0; i < p->nodes; ++i) {
        if ((p->light[i] & KIT_PLAN_LAMP) == 0) continue;
        double x, y;
        view_to_screen(&v, p->centre[i].x, p->centre[i].z, &x, &y);
        list->AddCircleFilled(ImVec2(origin.x + (float)x, origin.y + (float)y), half + 1, PLAN_LAMP);
    }
    if (p->splices > 0 || p->redraws > 0) plan_line(list, v, origin, p->built, p->built_nodes, false, PLAN_BUILT, 1);
    for (int s = 0; s < p->splices; ++s) {   // a cut's nodes, or those a repeat copies
        const RoadSplice &c = p->splice[s];
        const int from = c.nodes < 0 ? c.at : c.at - c.nodes, count = std::abs(c.nodes);
        plan_line(list, v, origin, p->centre + from, std::min(count + 1, p->nodes - from), false, c.nodes < 0 ? PLAN_CUT : PLAN_REPEATED, 4);
    }
    for (int i = 0; i < p->nodes; ++i) {   // the edited stretches, then the picked one over them
        const bool picked = !objects && i >= a->kit_from && i <= a->kit_to;
        if (!picked && !p->changed[i]) continue;
        double x0, y0, x1, y1;
        const int next = i + 1 < p->nodes ? i + 1 : (p->circuit ? 0 : i);
        view_to_screen(&v, p->centre[i].x, p->centre[i].z, &x0, &y0);
        view_to_screen(&v, p->centre[next].x, p->centre[next].z, &x1, &y1);
        const ImVec2 from(origin.x + (float)x0, origin.y + (float)y0), to(origin.x + (float)x1, origin.y + (float)y1);
        list->AddLine(from, to, picked ? PLAN_PICKED : PLAN_EDITED, picked ? 5.0f : 3.0f);
        if (picked && a->kit_from == a->kit_to) list->AddCircle(from, 6, PLAN_PICKED, 0, 2);
    }
    if (objects && a->kit_sel >= 0 && a->kit_sel < p->marks) {
        double x, y;
        view_to_screen(&v, p->mark[a->kit_sel].x, p->mark[a->kit_sel].z, &x, &y);
        const ImVec2 at(origin.x + (float)x, origin.y + (float)y);
        list->AddCircle(at, 7, PLAN_PICKED, 0, 2);
        ui_probe_rect("kit_mark", at.x - 8, at.y - 8, 16, 16);
        if (holding && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) list->AddCircleFilled(io.MousePos, 4, PLAN_PICKED);
    }
    if (layout) {
        for (int i = 1; i + 1 < p->nodes; ++i) {   // where the road is near what a move refuses
            const int limit = kit_road_limit(p->centre[i - 1].x, p->centre[i - 1].z, p->centre[i].x, p->centre[i].z, p->centre[i + 1].x, p->centre[i + 1].z);
            if (limit != KIT_ROAD_EASY) plan_line(list, v, origin, p->centre + i - 1, 3, false, limit == KIT_ROAD_LIMIT ? PLAN_CUT : PLAN_TIGHT, 2);
        }
        pointing = !drawing && point_handles(a, *p, v, origin, list);
        if (!drawing && !pointing) reshaping = reshape_handle(a, *p, v, origin, list) || (reshaping && ImGui::IsItemDeactivated());
    }
    if (drawing) {   // the points clicked, joined from the stretch's first node to its last
        const auto on_screen = [&](double x, double z) {
            double sx, sy;
            view_to_screen(&v, x, z, &sx, &sy);
            return ImVec2(origin.x + (float)sx, origin.y + (float)sy);
        };
        ImVec2 from = on_screen(p->centre[a->kit_draw_first].x, p->centre[a->kit_draw_first].z);
        for (int i = 0; i <= a->kit_draw_count; ++i) {
            const ImVec2 to = i < a->kit_draw_count ? on_screen(a->kit_draw[i][0], a->kit_draw[i][1]) : on_screen(p->centre[a->kit_draw_last].x, p->centre[a->kit_draw_last].z);
            list->AddLine(from, to, PLAN_BUILT, 1);
            if (i < a->kit_draw_count) list->AddCircleFilled(to, 4, PLAN_PICKED);
            from = to;
        }
    }
    char text[128];
    std::snprintf(text, sizeof text, "%d nodes, %d scenery objects. Drag to move, wheel to zoom.%s", p->nodes, p->marks, v.turned ? " North is to the right." : "");
    list->AddText(ImVec2(origin.x + 8, origin.y + 8), PLAN_EDGE, text);
    list->PopClipRect();
}

}   // namespace kit_ui

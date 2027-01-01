// What the panels of a whole track (kit_panel.cpp and the files split from it) share.
#ifndef TNFS_TRACK_EDITOR_KIT_PANEL_INTERNAL_H
#define TNFS_TRACK_EDITOR_KIT_PANEL_INTERNAL_H

#include "panels.h"
#include "imgui.h"

namespace kit_ui {

const ImU32 PLAN_BACKGROUND = IM_COL32(18, 20, 24, 255), PLAN_ROAD = IM_COL32(200, 204, 212, 255), PLAN_EDGE = IM_COL32(110, 116, 128, 255), PLAN_SCENERY = IM_COL32(90, 200, 90, 255), PLAN_EDITED = IM_COL32(230, 150, 50, 255),
            PLAN_PICKED = IM_COL32(80, 170, 255, 255), PLAN_CUT = IM_COL32(235, 80, 70, 255), PLAN_TIGHT = IM_COL32(240, 210, 60, 255),
            PLAN_REPEATED = IM_COL32(190, 110, 255, 255), PLAN_BUILT = IM_COL32(120, 220, 120, 160), PLAN_TUNNEL = IM_COL32(60, 110, 170, 255),
            PLAN_ROOF = IM_COL32(170, 120, 60, 255),
            PLAN_LAMP = IM_COL32(255, 220, 90, 255);


// the plan of the stage on show
void plan_view(App *a);
void select_point(App *a, int i, bool grow);   // the Layout step: point `i` picked; with Shift the stretch grows to it

// what is typed for the picked stretch
void stretch_rows(App *a, const KitPlan &p);
void edge_rows(App *a, const KitPlan &p);
void stretch_ends(App *a, const KitPlan &p, float width);
void stretch_width(App *a, const KitPlan &p, float width);
void splice_buttons(App *a, const KitPlan &p);
void redraw_buttons(App *a, const KitPlan &p);
void mirror_buttons(App *a);
void drive_button(App *a);
void road_profile_rows(App *a, const KitPlan &p, float width);

}   // namespace kit_ui

#endif

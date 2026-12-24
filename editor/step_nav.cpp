#include "step_nav.h"

#include "help_marker.h"
#include "panels.h"
#include "car_race.h"
#include "ui.h"
#include "ui_probe.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <initializer_list>
#include <map>
#include <stdio.h>
#include <string.h>

namespace {

enum { STEPS_MAX = 8, PANELS_MAX = 8, KINDS = 4, STEP_NAME_MAX = 24 };

enum StepState { STEP_NORMAL, STEP_EMPTY, STEP_OFF };

struct Step {
    const char *name;
    StepState state;      // EMPTY: it shows nothing yet (coming); OFF: this kind of project has none, it cannot be chosen
    const char *why;      // what the "(?)" of an empty or off step says
    const char *panels[PANELS_MAX];   // null-ended: the first main_n in the middle (tabs), the next side_n stacked in a column to the right, the rest tabs beside the bottom row
    int main_n = 0, side_n = 0;
    const char *front = nullptr;   // the panel whose tab shows when the step is chosen (null: the first of each node)
};

struct Steps {
    const char *kind = "";   // the key of the active step in the ini
    Step step[STEPS_MAX];
    int count = 0;
    void add(const char *name, int main_n, int side_n, std::initializer_list<const char *> panels)
    {
        Step &s = step[count++];
        s.name = name;
        s.state = STEP_NORMAL;
        s.why = "";
        s.front = nullptr;
        int n = 0;
        for (const char *p : panels)
            if (p != nullptr && n < PANELS_MAX - 1) s.panels[n++] = p;   // null: a panel this project has not got (a tweak's, in a car that is not one)
        s.panels[n] = nullptr;
        s.main_n = main_n < n ? main_n : n;
        s.side_n = main_n + side_n < n ? side_n : n - s.main_n;
    }
    void add_empty(const char *name, const char *why) { add(name, 0, 0, {}); step[count - 1].state = STEP_EMPTY; step[count - 1].why = why; }
    void add_off(const char *name, const char *why) { add(name, 0, 0, {}); step[count - 1].state = STEP_OFF; step[count - 1].why = why; }
};

// the steps of this project and the panels each one shows; a masks project, and a Track light window that is not an original track's, have no steps
void steps_of(const App *a, Steps *out)
{
    if (a->kind == APP_KIND_TRACK) {
        out->kind = "track";
        out->add("Card", 1, 2, { "Viewport", PANEL_PROJECT, PANEL_TRACK });
        out->add("Layout", 2, 2, { "Viewport", PANEL_LIVE, PANEL_POINTS, PANEL_NODE, PANEL_STRIP, PANEL_ROAD_KEY, PANEL_DRIVE });
        out->step[out->count - 1].front = "Viewport";
        out->add("Edges and scenery", 1, 1, { "Viewport", PANEL_SCENERY, PANEL_ROAD_KEY });
        out->step[out->count - 1].front = PANEL_ROAD_KEY;   // the step that sets the road profile
        out->add("Look", 1, 1, { "Viewport", PANEL_TRACK_MASKS });
        out->add("Light", 1, 1, { "Viewport", PANEL_LIGHT });
        out->add("Gameplay", 1, 0, { PANEL_GAMEPLAY });
    } else if (a->kind == APP_KIND_CAR && !a->car.masks_only) {
        out->kind = "car";
        const bool tweak = app_tweak_active(a);
        const ExportCar *original = app_car_is_original(a) ? car_race_original_of(&a->car) : nullptr;
        if (original != nullptr && original->kind != EXPORT_DRIVABLE) {   // a traffic or police car: the game uses only its masks
            out->add("Look", 1, 2, { PANEL_MASKS, PANEL_RACE, PANEL_PREVIEW });
            return;
        }
        out->add("Card", 1, 1, { PANEL_CAR, tweak ? PANEL_TWEAK : nullptr });
        out->add("Model", 1, 1, { PANEL_MODEL, PANEL_PREVIEW });
        out->add("Look", 1, 2, { PANEL_MASKS, PANEL_RACE, PANEL_PREVIEW });
        if (tweak) out->add_off("Handling", "A tweak keeps the original car's handling.");
        else out->add("Handling", 1, 0, { PANEL_CAR });
        if (!tweak) out->add("Sound", 1, 0, { PANEL_CAR });
    } else if (a->kind == APP_KIND_IMPORT) {
        out->kind = "import";
        out->add("Card", 2, 0, { PANEL_KIT, PANEL_LIVE });
        out->step[out->count - 1].front = PANEL_KIT;
        out->add_off("Layout", "The road of an imported track stays as in its file. Its name, description and times of day are changed on the Card step.");
    } else if (a->kind == APP_KIND_KIT) {
        out->kind = "kit";
        out->add("Card", 2, 0, { PANEL_KIT, PANEL_LIVE });
        out->step[out->count - 1].front = PANEL_KIT;
        out->add_off("Layout", "A whole copy's road is reshaped and its walls and shoulders edited on the Card step, its objects on the Scenery step.");
        out->add("Scenery", 2, 1, { PANEL_KIT, PANEL_LIVE, PANEL_SCENERY });
        out->step[out->count - 1].front = PANEL_KIT;
        out->add("Look", 3, 0, { PANEL_KIT_ART, PANEL_TRACK_MASKS, PANEL_KIT_SKY });
        out->add("Light", 1, 0, { PANEL_LIGHT });
        out->add("Gameplay", 1, 0, { PANEL_GAMEPLAY });
    } else if (a->kind == APP_KIND_LIGHT && a->original_dir[0] != '\0') {
        out->kind = "light";
        out->add("Card", 1, 0, { PANEL_TWEAK });
        out->add_off("Layout", "A tweak keeps the original track's road.");
        out->add("Look", 1, 0, { PANEL_TRACK_MASKS });
        out->add("Light", 1, 1, { PANEL_LIGHT_PHOTO, PANEL_LIGHT, PANEL_LIGHT_COMPARE });
    }
}

// the panels every step keeps: the bottom row
bool always(const char *name)
{
    return strcmp(name, PANEL_PROBLEMS) == 0 || strcmp(name, PANEL_LOG) == 0 || strcmp(name, PANEL_CHANGES) == 0 || strcmp(name, PANEL_FILES) == 0;
}

struct Kept {
    char kind[12];
    char name[STEP_NAME_MAX];
};
Kept kept[KINDS];
int kept_n;
bool forget_sizes;   // Reset layout: the next rebuild takes the default sizes, not the ones dragged
bool layout_due;   // a step was chosen (or Window > Reset layout kept one): the next frame rebuilds the dock for it
const char *front_panel;   // the step's front tab, chosen front_in frames after its dock is built (a new node has no tabs until then)
int front_in;

const char *kept_for(const char *kind)
{
    for (int i = 0; i < kept_n; ++i)
        if (strcmp(kept[i].kind, kind) == 0) return kept[i].name;
    return "";
}

void keep(const char *kind, const char *name)
{
    for (int i = 0; i < kept_n; ++i) {
        if (strcmp(kept[i].kind, kind) != 0) continue;
        snprintf(kept[i].name, sizeof kept[i].name, "%s", name);
        return;
    }
    if (kept_n >= KINDS) return;
    snprintf(kept[kept_n].kind, sizeof kept[kept_n].kind, "%s", kind);
    snprintf(kept[kept_n++].name, sizeof kept[0].name, "%s", name);
}

// the step kept for this project's kind, when this project can take it: an off step (a tweak's Handling, kept from an own car) or one it has not got is none
const char *active_of(const Steps &steps)
{
    const char *name = kept_for(steps.kind);
    for (int i = 0; i < steps.count; ++i)
        if (strcmp(steps.step[i].name, name) == 0) return steps.step[i].state == STEP_OFF ? "" : name;
    return "";
}

}   // namespace

const char *step_nav_active(const App *a)
{
    Steps steps;
    steps_of(a, &steps);
    return active_of(steps);
}

int step_nav_select(const App *a, const char *name)
{
    Steps steps;
    steps_of(a, &steps);
    for (int i = 0; i < steps.count; ++i) {
        if (strcmp(steps.step[i].name, name) != 0) continue;
        if (steps.step[i].state == STEP_OFF) return 0;
        const char *listed[UI_PANELS_MAX];
        const int n = ui_mode_panels(a, listed, UI_PANELS_MAX);
        for (int k = 0; k < n; ++k) {
            bool shown = always(listed[k]);
            for (int p = 0; !shown && steps.step[i].panels[p] != nullptr; ++p) shown = strcmp(steps.step[i].panels[p], listed[k]) == 0;
            ui_panel_set_open(listed[k], shown);
        }
        keep(steps.kind, name);
        layout_due = true;
        return 1;
    }
    return 0;
}

void step_nav_print(const App *a)
{
    Steps steps;
    steps_of(a, &steps);
    const char *active = active_of(steps);
    for (int i = 0; i < steps.count; ++i)
        printf("step %d: %s%s%s\n", i, steps.step[i].name, steps.step[i].state == STEP_EMPTY ? " (empty)" : steps.step[i].state == STEP_OFF ? " (off)" : "",
               strcmp(steps.step[i].name, active) == 0 ? " *" : "");
    if (steps.count == 0) printf("steps: none\n");
    fflush(stdout);
}

void step_nav_reapply(const App *a)
{
    forget_sizes = true;
    char active[STEP_NAME_MAX];
    snprintf(active, sizeof active, "%s", step_nav_active(a));   // a copy: the name is the kept one's own storage, and keep() writes it (snprintf on its own buffer is undefined: glibc empties it)
    if (active[0] != '\0') step_nav_select(a, active);
}

int step_nav_layout_due(void)
{
    const bool due = layout_due;
    layout_due = false;
    return due ? 1 : 0;
}

void step_nav_ini_line(const char *line)
{
    if (strncmp(line, "Step=", 5) != 0) return;
    const char *colon = strchr(line + 5, ':');
    if (colon == nullptr || colon - (line + 5) >= static_cast<long>(sizeof kept[0].kind)) return;
    char kind[12];
    snprintf(kind, sizeof kind, "%.*s", static_cast<int>(colon - (line + 5)), line + 5);
    keep(kind, colon + 1);
}

int step_nav_ini_count(void) { return kept_n; }

const char *step_nav_ini_at(int index, char *out, int cap)
{
    snprintf(out, static_cast<size_t>(cap), "%s:%s", kept[index].kind, kept[index].name);
    return out;
}

void step_nav_items(const App *a)
{
    Steps steps;
    steps_of(a, &steps);
    if (steps.count == 0) return;
    const char *active = active_of(steps);
    ImGui::TextDisabled("|");
    for (int i = 0; i < steps.count; ++i) {
        const Step &st = steps.step[i];
        const bool on = strcmp(st.name, active) == 0;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (st.state == STEP_OFF) ImGui::BeginDisabled();
        if (ImGui::SmallButton(st.name)) step_nav_select(a, st.name);
        if (st.state == STEP_OFF) ImGui::EndDisabled();
        char probe[40];
        snprintf(probe, sizeof probe, "step_%s", st.name);
        ui_probe(probe);
        why_disabled(st.why);   // the reason on the button itself, an empty or off step only
        if (on) ImGui::PopStyleColor();
        if (st.state != STEP_NORMAL) {
            ImGui::SameLine(0, 2);
            help_marker(st.why);
        }
    }
}

// The sizes the player dragged, in pixels (a docked row keeps its pixels when the window's size is set): the bottom row's height and the side column's
// width, read from the dock as it stands before the step rebuilds it (a step with no side column keeps the last one). A dock split another way (a first
// run's, the library's) has none to read.
struct Sizes { float bottom = 0.0f, side = 0.0f; };   // 0: the default share
Sizes sizes_of(ImGuiID dock)
{
    static std::map<ImGuiID, Sizes> kept_sizes;
    if (forget_sizes) kept_sizes.erase(dock);
    Sizes &s = kept_sizes[dock];
    const ImGuiDockNode *root = ImGui::DockBuilderGetNode(dock);
    if (!forget_sizes && root != nullptr && root->SplitAxis == ImGuiAxis_Y && root->ChildNodes[1] != nullptr) {
        const ImGuiDockNode *top = root->ChildNodes[0];
        s.bottom = root->ChildNodes[1]->Size.y;
        if (top->SplitAxis == ImGuiAxis_X && top->ChildNodes[1] != nullptr) s.side = top->ChildNodes[1]->Size.x;
    }
    forget_sizes = false;
    return s;
}

// the dock of the active step: its main panels in the middle, the side ones stacked to the right, the bottom row (and the step's other panels) under them
void step_nav_layout(const App *a, unsigned int dock)
{
    Steps steps;
    steps_of(a, &steps);
    const char *active = active_of(steps);
    const Step *st = nullptr;
    for (int i = 0; i < steps.count; ++i)
        if (strcmp(steps.step[i].name, active) == 0) st = &steps.step[i];
    if (st == nullptr) return;
    front_panel = st->front;
    front_in = front_panel != nullptr ? 3 : 0;
    const Sizes sizes = sizes_of(dock);
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->Size);
    ImGuiID middle = dock, bottom = dock, side = 0;
    if (st->main_n > 0) bottom = ImGui::DockBuilderSplitNode(middle, ImGuiDir_Down, sizes.bottom > 0.0f ? sizes.bottom / ImGui::GetMainViewport()->Size.y : 0.28f, nullptr, &middle);
    if (st->side_n > 0) side = ImGui::DockBuilderSplitNode(middle, ImGuiDir_Right, sizes.side > 0.0f ? sizes.side / ImGui::GetMainViewport()->Size.x : 0.35f, nullptr, &middle);
    for (int i = 0; i < st->main_n; ++i) ImGui::DockBuilderDockWindow(st->panels[i], middle);
    for (int i = 0; i < st->side_n; ++i) {   // a column: each takes an equal part of what is left, from the top
        const ImGuiID part = i < st->side_n - 1 ? ImGui::DockBuilderSplitNode(side, ImGuiDir_Up, 1.0f / static_cast<float>(st->side_n - i), nullptr, &side) : side;
        ImGui::DockBuilderDockWindow(st->panels[st->main_n + i], part);
    }
    for (int i = st->main_n + st->side_n; i < PANELS_MAX && st->panels[i] != nullptr; ++i) ImGui::DockBuilderDockWindow(st->panels[i], bottom);
    ImGui::DockBuilderDockWindow(PANEL_PROBLEMS, bottom);
    ImGui::DockBuilderDockWindow(PANEL_LOG, bottom);
    ImGui::DockBuilderDockWindow(PANEL_CHANGES, bottom);
    ImGui::DockBuilderDockWindow(PANEL_FILES, bottom);
    ImGui::DockBuilderFinish(dock);
}

void step_nav_front(void)
{
    if (front_in == 0) return;
    // a tab follows the focused window, one window a frame: the panel first, then the Viewport, so the keyboard stays with the road
    if (--front_in == 1) ImGui::SetWindowFocus(front_panel);
    else if (front_in == 0) ImGui::SetWindowFocus("Viewport");
}

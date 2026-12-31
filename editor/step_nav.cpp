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
#include <stdlib.h>
#include <string.h>
#include <string>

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
        out->add("Look", 4, 1, { "Viewport", PANEL_KIT_ART, PANEL_KIT_SKY, PANEL_LIVE, PANEL_TRACK_MASKS });
        out->step[out->count - 1].front = PANEL_KIT_ART;
        out->add("Light", 2, 1, { "Viewport", PANEL_LIVE, PANEL_LIGHT });
        out->step[out->count - 1].front = PANEL_LIVE;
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
        out->add("Card", 2, 0, { PANEL_KIT, PANEL_LIVE, PANEL_DRIVE });
        out->step[out->count - 1].front = PANEL_KIT;
        out->add("Layout", 2, 2, { "Viewport", PANEL_LIVE, PANEL_POINTS, PANEL_NODE, PANEL_STRIP, PANEL_ROAD_KEY, PANEL_DRIVE });
        out->step[out->count - 1].front = "Viewport";
        out->add("Edges and scenery", 2, 1, { PANEL_KIT, PANEL_LIVE, PANEL_SCENERY });
        out->step[out->count - 1].front = PANEL_KIT;
        out->add("Look", 4, 0, { PANEL_KIT_ART, PANEL_TRACK_MASKS, PANEL_KIT_SKY, PANEL_LIVE });
        out->add("Light", 1, 1, { PANEL_LIVE, PANEL_LIGHT });
        out->step[out->count - 1].front = PANEL_LIVE;
        out->add("Gameplay", 1, 0, { PANEL_GAMEPLAY });
    } else if (a->kind == APP_KIND_LIGHT && a->original_dir[0] != '\0') {
        out->kind = "light";
        out->add("Card", 1, 0, { PANEL_TWEAK });
        out->add_off("Layout", "A tweak keeps the original track's road.");
        out->add("Look", 2, 0, { PANEL_TRACK_MASKS, PANEL_LIVE });
        out->add("Light", 1, 1, { PANEL_LIVE, PANEL_LIGHT, PANEL_LIGHT_COMPARE, PANEL_DRIVE });
        out->step[out->count - 1].front = PANEL_LIVE;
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
int selects;   // steps applied so far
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

// Each step remembers its own arrangement: the dock's splits, tabs and front tabs and which panels are open, written as text and kept in the ini, one a kind, dock and step.
// A node is [name|*name] (tabs, * the one in front) or X<n>(left)(right) / Y<n>(top)(bottom); floating open panels follow as ~[name|name].
// n is the pixels of the side away from the dock's central node (the part that takes a window's new size, so the others keep their pixels): the left or top one; a small
// x or y when the central node is there and n the right or bottom one. C<n> / R<n> are columns / rows with no central node in them, n the first's share in 1/100000.
std::map<std::string, std::string> views;
std::string shown_key;   // the view the dock shows now: what is in it at the end of a frame is what that step remembers
ImGuiID shown_dock;
int shown_settling;      // frames after a rebuild before the dock is read back

ImGuiID dock_of(const char *panel)
{
    if (const ImGuiWindow *w = ImGui::FindWindowByName(panel)) return w->DockId;
    const ImGuiWindowSettings *s = ImGui::FindWindowSettingsByID(ImHashStr(panel));
    return s != nullptr ? s->DockId : 0;
}

ImGuiID tab_of(const char *panel) { return ImHashStr("#TAB", 0, ImHashStr(panel)); }

bool has_central(const ImGuiDockNode *node)
{
    return node != nullptr && (node->IsCentralNode() || has_central(node->ChildNodes[0]) || has_central(node->ChildNodes[1]));
}

std::string node_text(const ImGuiDockNode *node, const char *const *panels, int n, bool *placed)
{
    if (node->ChildNodes[0] != nullptr) {
        const std::string a = node_text(node->ChildNodes[0], panels, n, placed), b = node_text(node->ChildNodes[1], panels, n, placed);
        if (a.empty() || b.empty()) return a + b;   // a side with nothing open takes no room
        const float first = node->ChildNodes[0]->Size[node->SplitAxis], second = node->ChildNodes[1]->Size[node->SplitAxis];
        const bool x = node->SplitAxis == ImGuiAxis_X, in_first = has_central(node->ChildNodes[0]), in_second = has_central(node->ChildNodes[1]);
        char head[16];
        if (in_first) snprintf(head, sizeof head, "%c%d", x ? 'x' : 'y', static_cast<int>(second));   // beside the central node: the other side's pixels
        else if (in_second) snprintf(head, sizeof head, "%c%d", x ? 'X' : 'Y', static_cast<int>(first));
        else snprintf(head, sizeof head, "%c%d", x ? 'C' : 'R', first + second > 0 ? static_cast<int>((first + 0.5f) * 100000.0f / (first + second)) : 50000);   // columns or rows away from it: the first one's share, in 1/100000
        return head + ("(" + a + ")(" + b + ")");
    }
    std::string out;
    for (int i = 0; i < n; ++i) {
        if (!ui_panel_is_open(panels[i]) || dock_of(panels[i]) != node->ID) continue;
        placed[i] = true;
        out += out.empty() ? "[" : "|";
        if (node->SelectedTabId == tab_of(panels[i])) out += "*";
        out += panels[i];
    }
    return out.empty() ? out : out + "]";
}

std::string view_text(const App *a, ImGuiID dock)
{
    const ImGuiDockNode *root = ImGui::DockBuilderGetNode(dock);
    if (root == nullptr) return "";
    const char *panels[UI_PANELS_MAX];
    const int n = ui_mode_panels(a, panels, UI_PANELS_MAX);
    bool placed[UI_PANELS_MAX] = {};
    std::string out = node_text(root, panels, n, placed), floating;
    if (out.empty()) return out;
    for (int i = 0; i < n; ++i)
        if (!placed[i] && ui_panel_is_open(panels[i])) floating += (floating.empty() ? "" : "|") + std::string(panels[i]);
    return floating.empty() ? out : out + "~[" + floating + "]";
}

// the names of a [..] list at `p`, docked into `node` (0: only opened); returns past the ]
const char *leaf_read(const char *p, ImGuiID node, ImGuiID *front)
{
    while (*p != '\0' && *p != ']') {
        ++p;   // [ or |
        const bool in_front = *p == '*';
        if (in_front) ++p;
        const size_t len = strcspn(p, "|]");
        const std::string name(p, len);
        ui_panel_set_open(name.c_str(), 1);
        if (node != 0) ImGui::DockBuilderDockWindow(name.c_str(), node);
        if (in_front && front != nullptr) *front = tab_of(name.c_str());
        p += len;
    }
    return *p == ']' ? p + 1 : p;
}

const char *node_read(const char *p, ImGuiID node)
{
    if (*p == '[') {
        ImGuiID front = 0;
        p = leaf_read(p, node, &front);
        if (front != 0) ImGui::DockBuilderGetNode(node)->SelectedTabId = front;
        return p;
    }
    if (*p == '\0' || strchr("XYxyCR", *p) == nullptr) return p;   // strchr finds the end of the string too
    const char kind = *p;
    const bool x = kind == 'X' || kind == 'x' || kind == 'C';
    char *end = nullptr;
    const long number = strtol(p + 1, &end, 10);
    // imgui gives the split node's central flag to the side away from the split's direction, so the direction is chosen to keep it where it was
    const bool keeps_first = kind == 'x' || kind == 'y';
    const ImGuiDir dir = x ? (keeps_first ? ImGuiDir_Right : ImGuiDir_Left) : (keeps_first ? ImGuiDir_Down : ImGuiDir_Up);
    const float room = ImGui::DockBuilderGetNode(node)->Size[x ? ImGuiAxis_X : ImGuiAxis_Y] - ImGui::GetStyle().DockingSeparatorSize;
    float share;   // of the side at the split's direction
    if (kind == 'C' || kind == 'R') share = static_cast<float>(number) / 100000.0f;
    else share = (static_cast<float>(number) + (keeps_first ? -0.5f : 0.5f)) / ImMax(room, 1.0f);   // imgui cuts the fraction off
    ImGuiID first = 0, second = 0;
    ImGui::DockBuilderSplitNode(node, dir, ImClamp(share, 0.05f, 0.95f), keeps_first ? &second : &first, keeps_first ? &first : &second);
    p = end;
    if (*p == '(') p = node_read(p + 1, first);
    if (*p == ')') ++p;
    if (*p == '(') p = node_read(p + 1, second);
    if (*p == ')') ++p;
    return p;
}

// The step's panels as a view ends with them, "^|name|name|": a saved view without one of the step's panels in it was made before the step had that panel
std::string step_panels_text(const Step &st)
{
    std::string out = "^|";
    for (int i = 0; i < PANELS_MAX && st.panels[i] != nullptr; ++i) out += std::string(st.panels[i]) + "|";
    return out;
}

// a panel the step got after the view was saved: opened where the step's default puts it, as a tab beside one of its group (middle, side column, bottom row)
void panel_add(const Step &st, int index, ImGuiID dock)
{
    const int first = index < st.main_n ? 0 : index < st.main_n + st.side_n ? st.main_n : st.main_n + st.side_n;
    const int last = index < st.main_n ? st.main_n : index < st.main_n + st.side_n ? st.main_n + st.side_n : PANELS_MAX;
    const auto node_of = [dock](const char *panel) -> ImGuiID {
        ImGuiDockNode *node = ImGui::DockBuilderGetNode(dock_of(panel));
        return node != nullptr && ui_panel_is_open(panel) && ImGui::DockNodeGetRootNode(node)->ID == dock ? node->ID : 0;
    };
    ImGuiID target = 0;
    for (int i = first; target == 0 && i < last && st.panels[i] != nullptr; ++i)
        if (i != index) target = node_of(st.panels[i]);
    if (target == 0 && first >= st.main_n + st.side_n) target = node_of(PANEL_PROBLEMS);
    ImGuiDockNode *central = ImGui::DockBuilderGetCentralNode(dock);
    if (target == 0 && central != nullptr) {
        ImGuiID middle = central->ID;
        if (first == 0) target = middle;
        else target = ImGui::DockBuilderSplitNode(middle, first == st.main_n ? ImGuiDir_Right : ImGuiDir_Down, first == st.main_n ? 0.35f : 0.28f, nullptr, &middle);
    }
    ui_panel_set_open(st.panels[index], 1);
    if (target != 0) ImGui::DockBuilderDockWindow(st.panels[index], target);
}

// the dock as the step left it: every panel of the mode closed, then the ones the view names opened where they were
void view_restore(const App *a, const Step &st, ImGuiID dock, const std::string &view)
{
    const char *panels[UI_PANELS_MAX];
    const int n = ui_mode_panels(a, panels, UI_PANELS_MAX);
    for (int i = 0; i < n; ++i) ui_panel_set_open(panels[i], 0);
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->WorkSize);   // the dock space's own size: with the window's, the sides beside the central node would grow a little at each restore
    const char *p = node_read(view.c_str(), dock);
    if (*p == '~') leaf_read(p + 1, 0, nullptr);
    const size_t mark = view.find('^');
    const std::string known = mark == std::string::npos ? "" : view.substr(mark);
    for (int i = 0; !view.empty() && i < PANELS_MAX && st.panels[i] != nullptr; ++i) {
        bool listed = false;
        for (int k = 0; !listed && k < n; ++k) listed = strcmp(panels[k], st.panels[i]) == 0;
        if (listed && !ui_panel_is_open(st.panels[i]) && known.find("|" + std::string(st.panels[i]) + "|") == std::string::npos) panel_add(st, i, dock);
    }
    ImGui::DockBuilderFinish(dock);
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
        ++selects;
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

void step_nav_show(const App *a)
{
    Steps steps;
    steps_of(a, &steps);
    char active[STEP_NAME_MAX];
    snprintf(active, sizeof active, "%s", active_of(steps));   // a copy: the name may be the kept one's own storage, and keep() writes it (snprintf on its own buffer is undefined: glibc empties it)
    if (active[0] == '\0' && steps.count > 0) snprintf(active, sizeof active, "%s", steps.step[0].name);   // nothing remembered: the first step
    if (active[0] != '\0') step_nav_select(a, active);
}

void step_nav_reapply(const App *a)
{
    forget_sizes = true;
    if (step_nav_active(a)[0] != '\0') step_nav_show(a);   // none chosen yet: the first run's dock is what Reset gives back
}

void step_nav_dock(const App *a, const char *name)
{
    if (shown_key.empty() || ImGui::DockBuilderGetNode(shown_dock) == nullptr) return;
    const auto node_in_dock = [](const char *window) -> ImGuiID {
        const ImGuiWindow *w = ImGui::FindWindowByName(window);
        ImGuiDockNode *node = w != nullptr && w->DockId != 0 ? ImGui::DockBuilderGetNode(w->DockId) : nullptr;
        return node != nullptr && ImGui::DockNodeGetRootNode(node)->ID == shown_dock ? node->ID : 0;
    };
    if (node_in_dock(name) != 0) return;   // the step has a place for it already
    const char *panels[UI_PANELS_MAX];
    const int n = ui_mode_panels(a, panels, UI_PANELS_MAX);
    ImGuiID target = 0;
    for (int i = 0; target == 0 && i < n; ++i)   // a tab of the side column first, so the road stays in sight
        if (ui_panel_is_open(panels[i]) && strcmp(panels[i], "Viewport") != 0 && !always(panels[i]) && strcmp(panels[i], name) != 0) target = node_in_dock(panels[i]);
    if (target == 0) target = node_in_dock(PANEL_PROBLEMS);
    if (target == 0) {
        const ImGuiDockNode *central = ImGui::DockBuilderGetCentralNode(shown_dock);
        if (central != nullptr) target = central->ID;
    }
    if (target != 0) ImGui::DockBuilderDockWindow(name, target);
}

void step_nav_forget_views(void)
{
    views.clear();
    ImGui::MarkIniSettingsDirty();
}

int step_nav_selects(void) { return selects; }

int step_nav_layout_due(void)
{
    const bool due = layout_due;
    layout_due = false;
    return due ? 1 : 0;
}

void step_nav_ini_line(const char *line)
{
    if (strncmp(line, "View=", 5) == 0) {
        const char *eq = strchr(line + 5, '=');
        if (eq != nullptr) views[std::string(line + 5, eq)] = eq + 1;
        return;
    }
    if (strncmp(line, "Step=", 5) != 0) return;
    const char *colon = strchr(line + 5, ':');
    if (colon == nullptr || colon - (line + 5) >= static_cast<long>(sizeof kept[0].kind)) return;
    char kind[12];
    snprintf(kind, sizeof kind, "%.*s", static_cast<int>(colon - (line + 5)), line + 5);
    keep(kind, colon + 1);
}

int step_nav_ini_count(void) { return kept_n + static_cast<int>(views.size()); }

const char *step_nav_ini_at(int index, char *out, int cap)
{
    if (index < kept_n) snprintf(out, static_cast<size_t>(cap), "Step=%s:%s", kept[index].kind, kept[index].name);
    else {
        auto it = views.begin();
        std::advance(it, index - kept_n);
        snprintf(out, static_cast<size_t>(cap), "View=%s=%s", it->first.c_str(), it->second.c_str());
    }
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
    char key[64];
    snprintf(key, sizeof key, "%s-%08X:%s", steps.kind, dock, active);
    if (forget_sizes) views.erase(key);   // Reset layout: the step's default again
    shown_key = key;
    shown_dock = dock;
    shown_settling = 4;
    const Sizes sizes = sizes_of(dock);
    const auto kept_view = views.find(key);
    if (kept_view != views.end()) {
        front_in = 0;
        view_restore(a, *st, dock, kept_view->second);
        return;
    }
    front_panel = st->front;
    front_in = front_panel != nullptr ? 3 : 0;
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->Size);
    ImGuiID middle = dock, bottom = dock, side = 0;
    const float sep = ImGui::GetStyle().DockingSeparatorSize;   // a split gives the right or bottom side what the truncated other side leaves of the size less this: the half pixel keeps a carried size from gaining or losing one
    if (st->main_n > 0) bottom = ImGui::DockBuilderSplitNode(middle, ImGuiDir_Down, sizes.bottom > 0.0f ? (sizes.bottom - 0.5f) / (ImGui::GetMainViewport()->Size.y - sep) : 0.28f, nullptr, &middle);
    if (st->side_n > 0) side = ImGui::DockBuilderSplitNode(middle, ImGuiDir_Right, sizes.side > 0.0f ? (sizes.side - 0.5f) / (ImGui::GetMainViewport()->Size.x - sep) : 0.35f, nullptr, &middle);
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

// the end of a frame: what the dock shows is what its step remembers
static void view_keep(const App *a)
{
    if (shown_key.empty()) return;
    if (shown_settling > 0) {
        --shown_settling;
        return;
    }
    const ImGuiDockNode *root = ImGui::DockBuilderGetNode(shown_dock);
    Steps steps;
    steps_of(a, &steps);
    char key[64];
    snprintf(key, sizeof key, "%s-%08X:%s", steps.kind, shown_dock, active_of(steps));
    if (root == nullptr || root->LastFrameAlive != ImGui::GetFrameCount() || shown_key != key) return;   // another project's dock is up
    std::string now = view_text(a, shown_dock);
    for (int i = 0; !now.empty() && i < steps.count; ++i)
        if (strcmp(steps.step[i].name, active_of(steps)) == 0) now += step_panels_text(steps.step[i]);
    if (now.empty() || views[shown_key] == now) return;
    views[shown_key] = now;
    ImGui::MarkIniSettingsDirty();
}

void step_nav_front(const App *a)
{
    view_keep(a);
    if (front_in == 0) return;
    // a tab follows the focused window, one window a frame: the panel first, then the Viewport, so the keyboard stays with the road
    if (--front_in == 1) ImGui::SetWindowFocus(front_panel);
    else if (front_in == 0) ImGui::SetWindowFocus("Viewport");
}

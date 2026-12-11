#include "step_nav.h"

#include "help_marker.h"
#include "panels.h"
#include "car_race.h"
#include "ui.h"
#include "ui_probe.h"

#include "imgui.h"

#include <initializer_list>
#include <stdio.h>
#include <string.h>

namespace {

enum { STEPS_MAX = 8, PANELS_MAX = 8, KINDS = 4, NAME_MAX = 24 };

enum StepState { STEP_NORMAL, STEP_EMPTY, STEP_OFF };

struct Step {
    const char *name;
    StepState state;      // EMPTY: it shows nothing yet (coming); OFF: this kind of project has none, it cannot be chosen
    const char *why;      // what the "(?)" of an empty or off step says
    const char *panels[PANELS_MAX];   // null-ended
};

struct Steps {
    const char *kind = "";   // the key of the active step in the ini
    Step step[STEPS_MAX];
    int count = 0;
    void add(const char *name, std::initializer_list<const char *> panels)
    {
        Step &s = step[count++];
        s.name = name;
        s.state = STEP_NORMAL;
        s.why = "";
        int n = 0;
        for (const char *p : panels) s.panels[n++] = p;
        s.panels[n] = nullptr;
    }
    void add_empty(const char *name, const char *why) { add(name, {}); step[count - 1].state = STEP_EMPTY; step[count - 1].why = why; }
    void add_off(const char *name, const char *why) { add(name, {}); step[count - 1].state = STEP_OFF; step[count - 1].why = why; }
};

// the steps of this project and the panels each one shows; a masks project, and a Track light window that is not an original track's, have no steps
void steps_of(const App *a, Steps *out)
{
    if (a->kind == APP_KIND_TRACK) {
        out->kind = "track";
        out->add("Card", { "Viewport", PANEL_PROJECT, PANEL_TRACK });
        out->add("Layout", { "Viewport", PANEL_POINTS, PANEL_NODE, PANEL_STRIP, PANEL_ROAD_KEY, PANEL_DRIVE });
        out->add("Sides", { "Viewport", PANEL_ROAD_KEY, PANEL_LIMITS });
        out->add("Look", { "Viewport", PANEL_TRACK_MASKS });
        out->add_empty("Light", "The track's light will be set here. For now it is in the Light window of a tweak.");
        out->add_empty("Gameplay", "Gameplay settings of the track (laps, traffic, rivals) will be set here. Coming.");
    } else if (a->kind == APP_KIND_CAR && !a->car.masks_only) {
        out->kind = "car";
        const bool tweak = app_tweak_active(a);
        const ExportCar *original = app_car_is_original(a) ? car_race_original_of(&a->car) : nullptr;
        if (original != nullptr && original->kind != EXPORT_DRIVABLE) {   // a traffic or police car: the game uses only its masks
            out->add("Look", { PANEL_MASKS, PANEL_RACE, PANEL_PREVIEW });
            return;
        }
        out->add("Card", { PANEL_CAR, tweak ? PANEL_TWEAK : nullptr });
        out->add("Model", { PANEL_MODEL, PANEL_PREVIEW });
        out->add("Look", { PANEL_MASKS, PANEL_RACE, PANEL_PREVIEW });
        if (tweak) out->add_off("Handling", "A tweak keeps the original car's handling.");
        else out->add("Handling", { PANEL_CAR });
        if (!tweak) out->add_empty("Sound", "The car's sound will be set here. Coming.");
    } else if (a->kind == APP_KIND_LIGHT && a->original_dir[0] != '\0') {
        out->kind = "light";
        out->add("Card", { PANEL_TWEAK });
        out->add_off("Layout", "A tweak keeps the original track's road.");
        out->add("Look", { PANEL_TRACK_MASKS });
        out->add("Light", { PANEL_LIGHT, PANEL_LIGHT_PHOTO, PANEL_LIGHT_COMPARE });
    }
}

// the panels every step keeps: the bottom row
bool always(const char *name)
{
    return strcmp(name, PANEL_PROBLEMS) == 0 || strcmp(name, PANEL_LOG) == 0 || strcmp(name, PANEL_CHANGES) == 0;
}

struct Kept {
    char kind[12];
    char name[NAME_MAX];
};
Kept kept[KINDS];
int kept_n;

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
        const char *listed[16];
        const int n = ui_mode_panels(a, listed, 16);
        for (int k = 0; k < n; ++k) {
            bool shown = always(listed[k]);
            for (int p = 0; !shown && steps.step[i].panels[p] != nullptr; ++p) shown = strcmp(steps.step[i].panels[p], listed[k]) == 0;
            ui_panel_set_open(listed[k], shown);
        }
        keep(steps.kind, name);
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

void step_nav_reset(void) { kept_n = 0; }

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

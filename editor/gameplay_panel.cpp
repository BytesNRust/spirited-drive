// The Gameplay step of a track: the card's keys (panels.h). Split out of panels.cpp; no behaviour change.
#include "panels.h"
#include "help_marker.h"
#include "ui_probe.h"

#include "imgui.h"
#include <algorithm>

#include <stdio.h>
#include <string.h>

extern "C" {
#include "formats/mod_ini.h"
#include "library.h"
#include "police_cars.h"
}

// a row of the Gameplay step: its name, the "(?)" after it, the widget on the line under it
void gameplay_label(const char *label, const char *probe, const char *help)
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

// port (police_car): the added police cars a track's police look like, one box each: the workspace's police=yes cars, then what the card names that is
// none of them. True when a box changed `list`.
static bool police_cars_boxes(App *a, char *list, size_t cap)
{
    enum { ROWS = 64 };
    static PoliceCarRow rows[ROWS];
    static int count = 0;
    static unsigned seen = 0;
    static char of[APP_PATH] = "";
    if (ImGui::IsWindowAppearing() || seen != library_changes() || strcmp(of, a->workspace) != 0) {   // read when it may have changed, not every frame
        count = police_cars_scan(a->workspace, rows, ROWS);
        seen = library_changes();
        snprintf(of, sizeof of, "%s", a->workspace);
    }
    gameplay_label("Police cars", "gp_police_car_help",
                   "The added police cars this track's police look like in a head-to-head, when the game's Police car setting is Default; several are shared out "
                   "between them. None ticked: the original. Listed: the cars of My projects marked as police. A player needs the car installed.");
    bool changed = false;
    int at = 0;
    const auto box = [&](const char *id, const char *name) {
        char label[160], probe[32];
        bool on = police_list_has(list, id) != 0;
        snprintf(label, sizeof label, "%s##police_car_%s", name, id);
        snprintf(probe, sizeof probe, "gp_police_car_%d", at++);
        ImGui::BeginDisabled(!on && police_list_count(list) >= MOD_INI_POLICE_CARS);
        if (ImGui::Checkbox(label, &on)) changed = police_list_set(list, cap, id, on) != 0 || changed;
        ui_probe(probe);
        ImGui::EndDisabled();
    };
    for (int i = 0; i < count; ++i) box(rows[i].id, rows[i].name);
    char named[MOD_INI_POLICE_MAX + 1];
    snprintf(named, sizeof named, "%s", list);
    for (char *id = strtok(named, ","); id != nullptr; id = strtok(nullptr, ",")) {
        bool listed = false;
        for (int i = 0; i < count; ++i) listed = listed || strcmp(rows[i].id, id) == 0;
        if (listed) continue;
        char name[96];
        snprintf(name, sizeof name, "%s (not in My projects)", id);
        box(id, name);
    }
    if (at == 0) ImGui::TextDisabled("No police car in My projects.");
    return changed;
}

// the track's own traffic, police, verge, sounds and dust, over what the off-road ground and "races as" give; closed until one is set
static void own_traits(App *a)
{
    Project *p = &a->project;
    const bool set = p->traffic[0] != '\0' || p->police[0] != '\0' || p->police_car[0] != '\0' || p->ground[0] != '\0' || p->sound_gravel[0] != '\0' || p->sound_water[0] != '\0' || p->rally_dust[0] != '\0';
    ImGui::Spacing();
    ImGui::SetNextItemOpen(set, ImGuiCond_Appearing);
    const bool open = ImGui::CollapsingHeader("Traffic, verge, sounds and dust");
    ui_probe("gp_own");
    if (!open) return;
    const bool ring = a->trace.closed;
    gameplay_label("Traffic", "gp_traffic_help", ring ? "Traffic cars in a head-to-head, and in a race of 8 with the game's Single race, Traffic on. As above: none." :
                   "Traffic cars in a head-to-head. As above: what \"Races as\" gives (none without it).");
    own_combo("##traffic", "gp_traffic", "gp_traffic_yes", "gp_traffic_no", p->traffic, sizeof p->traffic);
    gameplay_label("Police", "gp_police_help", ring ? "Police patrols spread round the lap in a head-to-head. As above: none." :
                   "The police car in a head-to-head. As above: what \"Races as\" gives (none without it).");
    own_combo("##police", "gp_police", "gp_police_yes", "gp_police_no", p->police, sizeof p->police);
    police_cars_boxes(a, p->police_car, sizeof p->police_car);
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
    if (!circuit) {
        char cars[MOD_INI_POLICE_MAX + 1];
        snprintf(cars, sizeof cars, "%s", a->kit_info.police_car);
        if (police_cars_boxes(a, cars, sizeof cars) && !app_kit_card_set(a, "police_car", cars, lines.why, sizeof lines.why)) { /* said below */ }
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


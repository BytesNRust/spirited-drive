// The Log panel: what Studio has said (the status bar's messages, newest first) and what the game printed on its last runs (errors red, the masks it took green).
// One panel for every kind of project; the Messages list of the status bar and the game's log of the Race panel are drawn here.
#include "panels.h"
#include "status_bar.h"
extern "C" {
#include "game/sys/port_log.h"
}
#include "ui_probe.h"

#include "car_race.h"
#include "help_marker.h"

#include "imgui.h"

#include <string.h>

namespace {

const ImVec4 LOG_BAD(1.0f, 0.35f, 0.35f, 1.0f), LOG_GOOD(0.47f, 0.86f, 0.55f, 1.0f);

// the last lines of the game's output, errors red and the masks it took green
void race_log_lines(const char *text, size_t len, int *budget, bool show_notes)
{
    size_t start = 0;
    for (size_t at = len; at > 0 && *budget > 0; --at) {   // the last `budget` lines
        if (text[at - 1] == '\n' && at != len && --*budget == 0) {
            start = at;
            break;
        }
    }
    const char *p = text + start, *end = text + len;
    while (p < end) {
        const char *nl = static_cast<const char *>(memchr(p, '\n', static_cast<size_t>(end - p)));
        const char *line_end = nl != nullptr ? nl : end;
        const RaceLineKind kind = car_race_line_kind(p, static_cast<size_t>(line_end - p));
        if (kind == RACE_LINE_NOTE && !show_notes) {   // collapsed into the summary line
            p = nl != nullptr ? nl + 1 : end;
            continue;
        }
        if (kind == RACE_LINE_ERROR) ImGui::PushStyleColor(ImGuiCol_Text, LOG_BAD);
        else if (kind == RACE_LINE_MASK) ImGui::PushStyleColor(ImGuiCol_Text, LOG_GOOD);
        else if (kind == RACE_LINE_NOTE) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextUnformatted(p, line_end);
        if (kind != RACE_LINE_PLAIN) ImGui::PopStyleColor();
        p = nl != nullptr ? nl + 1 : end;
    }
}

void game_log(const App *a)
{
    const RaceJob &j = a->race;
    static bool show_notes = false;
    const int notes = (j.log != nullptr ? car_race_count_notes(j.log, j.log_len) : 0) + (j.run.log != nullptr ? car_race_count_notes(j.run.log, j.run.log_len) : 0);
    if (notes > 0) {   // the game's "cannot read ..._mask.png" for each car the project has no mask for: one dim line, expandable
        ImGui::TextDisabled("%d mask%s not in this project: the game uses its own", notes, notes == 1 ? "" : "s");
        ImGui::SameLine();
        if (ImGui::SmallButton(show_notes ? "Hide" : "Show")) show_notes = !show_notes;
    }
    int before = 250, now_lines = 150;   // the runs that ended, then the one that runs
    if (j.log != nullptr && j.log_len > 0) race_log_lines(j.log, j.log_len, &before, show_notes);
    else if (j.run.log == nullptr || j.run.log_len == 0) ImGui::TextDisabled("The game has not run yet.");
    if (j.run.log != nullptr && j.run.log_len > 0) race_log_lines(j.run.log, j.run.log_len, &now_lines, show_notes);
}

}   // namespace

void log_panel(App *a)
{
    if (ImGui::Begin(PANEL_LOG)) {
        char logs[1300];
        const bool there = port_log_dir(logs, sizeof logs) != 0;
        ImGui::BeginDisabled(!there);   // a test's run with no settings folder of its own writes no log
        if (ImGui::Button("Open the log folder")) snprintf(a->reveal, sizeof a->reveal, "%s", logs);
        ui_probe("open_log_folder");
        ImGui::EndDisabled();
        if (ImGui::BeginTabBar("##logtabs")) {
            if (ImGui::BeginTabItem("Studio")) {
                status_bar_messages_draw();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Game")) {
                ImGui::SameLine();
                help_marker("What the game printed on its last runs: Drive, Test in race and Race photo. Errors are red, the masks it took green.");
                game_log(a);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}

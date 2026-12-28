#include "status_bar.h"

extern "C" {
#include "app_sheet.h"
}
#include "status_log.h"
#include "studio_log.h"
#include "text_elided.h"
#include "ui_probe.h"

#include "path_elide.h"
#include "imgui.h"
#include "imgui_internal.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <time.h>

namespace {

StatusLog log_;
char shown_status[STATUS_LOG_TEXT], shown_busy[256], shown_slow[STATUS_LOG_TEXT];   // the bar as last drawn

double seconds_now() { return static_cast<double>(SDL_GetTicksNS()) / 1e9; }

// what runs beside the window now, "" for nothing
void busy_text(const App *a, char *out, size_t cap)
{
    const struct { bool on; const char *what; } job[] = {
        { app_car_building(a) != 0, "Building the car" },
        { app_install_busy(a) != 0, "Installing" },
        { app_psd_busy(a) != 0, "Converting PSD files" },
        { app_sheet_busy(a) != 0, "Taking the sheet" },
        { app_sheet_busy(a) == 0 && app_race_busy(a) != 0, "The game is running" },
        { app_light_busy(a) != 0, "Taking the light photo" },
        { app_light_drive_running(a) != 0, "Drive running" },
    };
    size_t used = 0;
    out[0] = '\0';
    for (const auto &j : job) {
        if (!j.on || used >= cap) continue;
        const int n = snprintf(out + used, cap - used, "%s%s", used != 0 ? ", " : "", j.what);
        if (n > 0) used += static_cast<size_t>(n);
    }
}

// a ring with a gap going round, as wide as a line of text
void spinner()
{
    const float side = ImGui::GetTextLineHeight(), r = side * 0.38f;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const ImVec2 centre(at.x + side * 0.5f, at.y + side * 0.5f + ImGui::GetStyle().FramePadding.y * 0.5f);
    const float turn = static_cast<float>(fmod(ImGui::GetTime() * 6.0, 6.283185307179586));
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->PathArcTo(centre, r, turn, turn + 4.4f, 20);
    draw->PathStroke(ImGui::GetColorU32(ImGuiCol_Text), 0, 2.0f);
    ImGui::Dummy(ImVec2(side, side));
}

void time_of_day(long long when, char *out, size_t cap)
{
    const time_t t = static_cast<time_t>(when);
    const struct tm *tm = localtime(&t);
    if (tm == nullptr || strftime(out, cap, "%H:%M:%S", tm) == 0) out[0] = '\0';
}

void messages_list()
{
    if (log_.count == 0) ImGui::TextDisabled("No messages yet");
    for (int i = 0; i < log_.count; ++i) {
        const StatusEntry *e = status_log_at(&log_, i);
        char at[16];
        time_of_day(e->when, at, sizeof at);
        ImGui::TextDisabled("%s", at);
        ImGui::SameLine();
        ImGui::TextWrapped("%s", e->text);
        if (i == 0) ui_probe("status_message0");
    }
}

void messages_popup()
{
    const ImVec2 screen = ImGui::GetMainViewport()->Size;
    ImGui::SetNextWindowSizeConstraints(ImVec2(screen.x * 0.5f, 0), ImVec2(screen.x * 0.9f, screen.y * 0.6f));
    if (!ImGui::BeginPopup("Messages")) return;
    messages_list();
    ImGui::EndPopup();
}

}   // namespace

void status_bar_work_begin(const char *what) { status_work_begin(what, seconds_now()); }

void status_bar_work_end(void) { status_work_end(seconds_now()); }

void status_bar_turn(const App *a, double seconds)
{
    const long long when = static_cast<long long>(time(nullptr));
    if (status_log_status(&log_, a->status, when)) studio_log_message(a->status);
    if (status_log_turn(&log_, seconds, when)) studio_log_message(log_.slow);
}

void status_bar_draw(App *a)
{
    if (status_log_status(&log_, a->status, static_cast<long long>(time(nullptr)))) studio_log_message(a->status);
    snprintf(shown_status, sizeof shown_status, "%s", a->status);
    snprintf(shown_slow, sizeof shown_slow, "%s", log_.slow);
    busy_text(a, shown_busy, sizeof shown_busy);

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
    if (ImGui::BeginViewportSideBar("##status", ImGui::GetMainViewport(), ImGuiDir_Down, ImGui::GetFrameHeight(), flags)) {
        if (ImGui::BeginMenuBar()) {
            const ImGuiStyle &style = ImGui::GetStyle();
            if (shown_busy[0] != '\0') {
                spinner();
                ImGui::TextUnformatted(shown_busy);
                ImGui::TextDisabled("|");
            }
            char zip[sizeof a->reveal];
            const bool packed = app_zip_to_show(a, zip, sizeof zip);   // the zip to share: a button shows it in its folder
            const float folder = packed ? ImGui::CalcTextSize("Show folder").x + style.FramePadding.x * 2 + style.ItemSpacing.x : 0.0f;
            const float button = ImGui::CalcTextSize("Messages").x + style.FramePadding.x * 2 + folder;
            const float slow = shown_slow[0] != '\0' ? ImGui::CalcTextSize(shown_slow).x + style.ItemSpacing.x : 0.0f;
            float room = ImGui::GetContentRegionAvail().x - button - style.ItemSpacing.x * 2;
            const float slow_room = slow > room * 0.5f ? room * 0.5f : slow;
            room -= slow_room;
            const ImVec2 left = ImGui::GetCursorPos();
            if (a->kind == APP_KIND_NONE) {   /* the start screen: where the files are, with the workspace's Change */
                char places[APP_PATH + 80], shown[APP_PATH];
                path_elide(a->workspace, 48, shown, sizeof shown);
                snprintf(places, sizeof places, "CD: %s   Game: %s   Workspace: %s", a->cd_found ? "found" : "not found", app_game_found(a) ? "found" : "not found",
                         a->workspace[0] != '\0' ? shown : "not chosen");
                text_elided(places, room > 80 ? room - 80 : room);
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.25f, 0.28f, 1.0f));
                if (ImGui::SmallButton("Change")) app_workspace_pick(a);
                ImGui::PopStyleColor();
                ui_probe("status_workspace_change");
            } else if (shown_status[0] != '\0' && room > 0) text_elided(shown_status, room);
            ImGui::SetCursorPos(ImVec2(left.x + room, left.y));
            if (slow_room > 0) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.90f, 0.80f, 0.55f, 1.0f));
                text_elided(shown_slow, slow_room - style.ItemSpacing.x);
                ImGui::PopStyleColor();
            }
            ImGui::SetCursorPos(ImVec2(left.x + room + slow_room + style.ItemSpacing.x, left.y));
            if (packed) {
                if (ImGui::SmallButton("Show folder##zip")) snprintf(a->reveal, sizeof a->reveal, "%s", zip);
                ui_probe("show_zip");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", zip);
            }
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.25f, 0.28f, 1.0f));
            if (ImGui::SmallButton("Messages")) ImGui::OpenPopup("Messages");
            ImGui::PopStyleColor();
            ui_probe("status_messages");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The messages so far, with the times the window stopped answering and what it was doing");
            messages_popup();
            ImGui::EndMenuBar();
        }
    }
    ImGui::End();
}

void status_bar_messages_draw(void) { messages_list(); }

void status_bar_print(FILE *out) { fprintf(out, "bar: status=%s | busy=%s | slow=%s\n", shown_status, shown_busy, shown_slow), fflush(out); }   /* flushed: a test watches the file while the editor runs */

void status_bar_messages_print(FILE *out)
{
    for (int i = 0; i < log_.count; ++i) fprintf(out, "message %d: %s\n", i, status_log_at(&log_, i)->text);
}

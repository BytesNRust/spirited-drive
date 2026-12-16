// See import_popup.h.
#include "import_popup.h"

extern "C" {
#include "aw6_list.h"
#include "formats/car_piece.h"
#include "formats/nfs3_fedata.h"
#include "nfs3_list.h"
#include "studio/car_import.h"
#include "sources.h"
}
#include "imgui.h"
#include "ui_probe.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

Aw6List g_list;   // read when the window comes up, freed when it goes
char g_why[200];  // why there is no list

void read_list(App *a)
{
    aw6_list_free(&g_list);
    g_why[0] = '\0';
    if (a->source[SOURCE_AW6][0] == '\0') snprintf(g_why, sizeof g_why, "Choose your Action Ware 6 folder in Settings first: the folder with tracks1 and tracks2.");
    else if (a->workspace[0] == '\0') snprintf(g_why, sizeof g_why, "Choose a workspace first.");
    else if (!a->cd_found) snprintf(g_why, sizeof g_why, "Imported tracks are made over the game's own: choose your CD's folder in Settings first.");
    else if (!aw6_list_open(a->source[SOURCE_AW6], a->export_src.cd, &g_list, g_why, sizeof g_why)) return;
}

// one ticked row a frame, so the window says where it is
void import_one(App *a)
{
    char why[200], tracks[APP_PATH + 16];
    if (!app_workspace_ready(a, why, sizeof why)) {
        snprintf(g_why, sizeof g_why, "%s", why);
        a->import_running = 0;
        return;
    }
    snprintf(tracks, sizeof tracks, "%s/tracks", a->workspace);
    const Aw6From from = { a->source[SOURCE_AW6], a->export_src.cd, a->export_src.data };
    (void)aw6_list_import_next(&g_list, &from, tracks);
    app_workspace_refresh(a);
    a->library_stale = 1;
    if (aw6_list_waiting(&g_list) > 0) return;
    a->import_running = 0;
    int in = 0;
    for (int i = 0; i < g_list.count; ++i) in += strncmp(g_list.row[i].result, "imported", 8) == 0;
    snprintf(a->status, sizeof a->status, "%d track%s imported from Action Ware 6", in, in == 1 ? "" : "s");
}

void rows(App *a)
{
    const ImVec2 size(860.0f, 360.0f);
    if (!ImGui::BeginTable("import", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, size)) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("##chosen", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
    ImGui::TableSetupColumn("Title", ImGuiTableColumnFlags_WidthStretch, 1.4f);
    ImGui::TableSetupColumn("Author", ImGuiTableColumnFlags_WidthStretch, 2.4f);
    ImGui::TableSetupColumn("Base", ImGuiTableColumnFlags_WidthStretch, 0.5f);
    ImGui::TableSetupColumn("Stages", ImGuiTableColumnFlags_WidthStretch, 0.6f);
    ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableHeadersRow();
    for (int i = 0; i < g_list.count; ++i) {
        Aw6Row &r = g_list.row[i];
        const Aw6Entry &e = g_list.scan.entry[r.entry];
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushID(i);
        ImGui::BeginDisabled(r.state[0] != '\0' || r.result[0] != '\0' || a->import_running != 0);
        bool ticked = r.ticked != 0;
        if (ImGui::Checkbox("##tick", &ticked)) r.ticked = ticked;
        char probe[32];
        snprintf(probe, sizeof probe, "import_row_%d", i);
        ui_probe(probe);
        ImGui::EndDisabled();
        ImGui::PopID();
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", e.title);   // a long one takes two lines: read whole
        snprintf(probe, sizeof probe, "import_title_%d", i);
        ui_probe(probe);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s/%s", e.folder, e.tri[r.tri].file);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(e.author);
        snprintf(probe, sizeof probe, "import_author_%d", i);
        ui_probe(probe);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(r.base);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(r.stages);
        ImGui::TableNextColumn();
        const char *state = r.result[0] != '\0' ? r.result : r.state[0] != '\0' ? r.state : "ready";
        ImGui::TextWrapped("%s", state);   // a refusal says why: read whole
    }
    ImGui::EndTable();
}

// --- Need for Speed III: cars

Nfs3List g_cars;             // read when its tab first comes up
SDL_Texture **g_pics;        // a showroom picture a row, NULL where the disc has none
char g_cars_why[200];
int g_cars_read;
int g_donor;                 // car_piece_word_of_model
int g_wheel_size = 100;

void cars_free()
{
    for (int i = 0; g_pics != nullptr && i < g_cars.count; ++i) SDL_DestroyTexture(g_pics[i]);
    free(g_pics);
    g_pics = nullptr;
    nfs3_list_free(&g_cars);
    g_cars_read = 0;
}

// a picture of at most 144 x 90, its pixels averaged down from the slide
SDL_Texture *thumbnail(SDL_Renderer *ren, const char *disc, const char *code)
{
    int w = 0, h = 0;
    uint8_t *rgb = nfs3_disc_photo(disc, code, &w, &h);
    if (rgb == nullptr) return nullptr;
    const int tw = 144, th = h * tw / w > 90 ? 90 : h * tw / w > 0 ? h * tw / w : 1;
    uint8_t *small = (uint8_t *)malloc((size_t)tw * th * 3);
    SDL_Texture *tex = nullptr;
    if (small != nullptr) {
        nfs3_picture_cover(rgb, w, h, small, tw, th);
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, tw, th);
        if (tex != nullptr) SDL_UpdateTexture(tex, nullptr, small, tw * 3);
    }
    free(small), free(rgb);
    return tex;
}

void cars_read(App *a, SDL_Renderer *ren)
{
    cars_free();
    g_cars_read = 1;
    g_cars_why[0] = '\0';
    if (a->source[SOURCE_NFS3][0] == '\0') snprintf(g_cars_why, sizeof g_cars_why, "Choose your Need for Speed III folder in Settings first: the disc, or the folder that holds GAMEDATA.");
    else if (a->workspace[0] == '\0') snprintf(g_cars_why, sizeof g_cars_why, "Choose a workspace first.");
    else if (!a->cd_found) snprintf(g_cars_why, sizeof g_cars_why, "Imported cars are made over the game's own: choose your CD's folder in Settings first.");
    else if (nfs3_list_open(a->source[SOURCE_NFS3], &g_cars, g_cars_why, sizeof g_cars_why)) {
        g_pics = (SDL_Texture **)calloc((size_t)g_cars.count, sizeof *g_pics);
        for (int i = 0; g_pics != nullptr && i < g_cars.count; ++i) g_pics[i] = thumbnail(ren, a->source[SOURCE_NFS3], g_cars.row[i].car.code);
    }
}

// one ticked row a frame, so the window says where it is
void import_one_car(App *a)
{
    char why[200], cars[APP_PATH + 16];
    if (!app_workspace_ready(a, why, sizeof why)) {
        snprintf(g_cars_why, sizeof g_cars_why, "%s", why);
        a->import_running = 0;
        return;
    }
    snprintf(cars, sizeof cars, "%s/cars", a->workspace);
    (void)nfs3_list_import_next(&g_cars, a->source[SOURCE_NFS3], a->export_src.cd, a->data_dir, cars, car_piece_word_of_model(g_donor), g_wheel_size);
    app_workspace_refresh(a);
    a->library_stale = 1;
    if (nfs3_list_waiting(&g_cars) > 0) return;
    a->import_running = 0;
    int in = 0;
    for (int i = 0; i < g_cars.count; ++i) in += strncmp(g_cars.row[i].result, "imported", 8) == 0;
    snprintf(a->status, sizeof a->status, "%d car%s imported from Need for Speed III", in, in == 1 ? "" : "s");
}

void car_rows(App *a)
{
    const ImVec2 size(860.0f, 360.0f);
    if (!ImGui::BeginTable("cars", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, size)) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("##chosen", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
    ImGui::TableSetupColumn("Picture", ImGuiTableColumnFlags_WidthFixed, 144.0f);
    ImGui::TableSetupColumn("Car", ImGuiTableColumnFlags_WidthStretch, 1.6f);
    ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableHeadersRow();
    for (int i = 0; i < g_cars.count; ++i) {
        Nfs3Row &r = g_cars.row[i];
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushID(i);
        ImGui::BeginDisabled(r.car.why[0] != '\0' || r.result[0] != '\0' || a->import_running != 0);
        bool ticked = r.ticked != 0;
        if (ImGui::Checkbox("##tick", &ticked)) r.ticked = ticked;
        char probe[32];
        snprintf(probe, sizeof probe, "nfs3_row_%d", i);
        ui_probe(probe);
        ImGui::EndDisabled();
        ImGui::PopID();
        ImGui::TableNextColumn();
        float w = 0, h = 0;
        if (g_pics != nullptr && g_pics[i] != nullptr && SDL_GetTextureSize(g_pics[i], &w, &h)) ImGui::Image((ImTextureID)g_pics[i], ImVec2(w, h));
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", r.car.name);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", r.car.code);
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", r.result[0] != '\0' ? r.result : r.car.why[0] != '\0' ? r.car.why : "ready");
    }
    ImGui::EndTable();
}

// the tab's text and controls above Close; 1 when it has the list
bool cars_tab(App *a)
{
    if (g_cars_why[0] != '\0') {
        ImGui::TextUnformatted(g_cars_why);
        ui_probe("import_why");
        if (ImGui::Button("Settings")) a->settings_dialog = 1, a->import_tracks = 0;
        ui_probe("import_settings");
        ImGui::SameLine();
        return false;
    }
    car_rows(a);
    ImGui::BeginDisabled(a->import_running != 0);
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::BeginCombo("Grips and sounds like", car_piece_word_of_model(g_donor))) {
        for (int i = 0; car_piece_word_of_model(i) != nullptr; ++i)
            if (ImGui::Selectable(car_piece_word_of_model(i), i == g_donor)) g_donor = i;
        ImGui::EndCombo();
    }
    ui_probe("nfs3_donor");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(160.0f);
    ImGui::SliderInt("Wheel size", &g_wheel_size, CAR_IMPORT_WHEEL_SIZE_MIN, CAR_IMPORT_WHEEL_SIZE_MAX, "%d %%", ImGuiSliderFlags_AlwaysClamp);
    ui_probe("nfs3_wheel_size");
    ImGui::EndDisabled();
    const int waiting = nfs3_list_waiting(&g_cars);
    if (a->import_running) ImGui::Text("Importing, %d to go...", waiting);
    else ImGui::TextUnformatted("Imported cars appear in My projects, to retouch like a clone.");
    char label[48];
    snprintf(label, sizeof label, "Import %d car%s###go", waiting, waiting == 1 ? "" : "s");
    ImGui::BeginDisabled(waiting == 0 || a->import_running != 0);
    if (ImGui::Button(label)) a->import_running = 1;
    ui_probe("nfs3_go");
    ImGui::EndDisabled();
    ImGui::SameLine();
    return true;
}

}   // namespace

void import_popup(App *a, SDL_Renderer *ren)
{
    static const char *const NAME = "Import";
    static int tab;   // 0 Action Ware 6, 1 Need for Speed III: the one whose import runs
    const bool want = a->import_tracks != 0 && a->kind == APP_KIND_NONE && !a->settings_dialog && a->confirm == APP_ACT_NONE && a->open_error[0] == '\0';
    if (want && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    // centred every frame: it grows when a list comes in, and must not grow past the bottom of the screen
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (!want) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    if (ImGui::IsWindowAppearing()) read_list(a), cars_free();
    else if (a->import_running) tab == 0 ? import_one(a) : import_one_car(a);
    // only Need for Speed III is set: its tab comes up
    const bool cars_first = ImGui::IsWindowAppearing() && a->source[SOURCE_AW6][0] == '\0' && a->source[SOURCE_NFS3][0] != '\0';
    if (ImGui::BeginTabBar("import_from")) {
        ImGui::BeginDisabled(a->import_running != 0);
        const bool aw6 = ImGui::BeginTabItem("Action Ware 6 tracks");
        ui_probe("import_tab_aw6");
        if (aw6) tab = 0;
        ImGui::EndDisabled();
        if (aw6) ImGui::EndTabItem();
        ImGui::BeginDisabled(a->import_running != 0);
        const bool nfs3 = ImGui::BeginTabItem("Need for Speed III cars", nullptr, cars_first ? ImGuiTabItemFlags_SetSelected : 0);
        ui_probe("import_tab_nfs3");
        if (nfs3) tab = 1;
        ImGui::EndDisabled();
        if (nfs3) ImGui::EndTabItem();
        ImGui::EndTabBar();
    }
    if (tab == 1) {
        if (!g_cars_read) cars_read(a, ren);
        cars_tab(a);
    } else if (g_why[0] != '\0') {
        ImGui::TextUnformatted(g_why);
        ui_probe("import_why");
        if (ImGui::Button("Settings")) a->settings_dialog = 1, a->import_tracks = 0;
        ui_probe("import_settings");
        ImGui::SameLine();
    } else {
        rows(a);
        const int waiting = aw6_list_waiting(&g_list);
        if (a->import_running) ImGui::Text("Importing, %d to go...", waiting);
        else ImGui::TextUnformatted("Imported tracks appear in My projects. Their road cannot be edited.");
        char label[48];
        snprintf(label, sizeof label, "Import %d track%s###go", waiting, waiting == 1 ? "" : "s");
        ImGui::BeginDisabled(waiting == 0 || a->import_running != 0);
        if (ImGui::Button(label)) a->import_running = 1;
        ui_probe("import_go");
        ImGui::EndDisabled();
        ImGui::SameLine();
    }
    ImGui::BeginDisabled(a->import_running != 0);
    if (ImGui::Button("Close") || (!a->import_running && ImGui::IsKeyPressed(ImGuiKey_Escape, false))) a->import_tracks = 0;
    ui_probe("import_close");
    ImGui::EndDisabled();
    if (a->import_tracks == 0) {
        aw6_list_free(&g_list);
        cars_free();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

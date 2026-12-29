// The Scenery window (M9): the objects beside an own track's road. "Place by clicking" makes a click on the plan place one; the list and the chosen
// object's values below it.
#include "panels.h"
#include "help_marker.h"
#include "ui_probe.h"

extern "C" {
#include "formats/tri.h"
#include "track_tex.h"
}

#include "imgui.h"

#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

struct Thumb {
    SDL_Texture *tex;
    int w, h;   // the picture's pixels
    bool tried;
};
Thumb g_thumb[TRACK_SCENERY_OWN_MAX];
char g_thumbs_of[APP_PATH];   // the art they are of
int g_thumbs_serial;

void thumbs_of(const App *a)
{
    if (strcmp(g_thumbs_of, a->scenery_art_path) == 0 && g_thumbs_serial == a->scenery_art_serial) return;
    g_thumbs_serial = a->scenery_art_serial;
    for (Thumb &t : g_thumb) {
        SDL_DestroyTexture(t.tex);
        t = Thumb{};
    }
    snprintf(g_thumbs_of, sizeof g_thumbs_of, "%s", a->scenery_art_path);
}

const Thumb &thumb(SDL_Renderer *ren, const TrackTexSet *art, int picture)
{
    Thumb &t = g_thumb[picture];
    if (t.tried || art == nullptr || picture >= TRACK_SCENERY_BITMAPS_MAX) return t;   // a model has no miniature
    t.tried = true;
    char name[TRACK_TEX_NAME];
    snprintf(name, sizeof name, "scenery_%02d", picture);
    uint8_t *rgba = nullptr;
    int w = 0, h = 0;
    if (!track_tex_rgba(art, name, &w, &h, &rgba)) return t;
    t.tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    if (t.tex != nullptr) {
        SDL_UpdateTexture(t.tex, nullptr, rgba, w * 4);
        SDL_SetTextureScaleMode(t.tex, SDL_SCALEMODE_NEAREST);
        t.w = w, t.h = h;
    }
    free(rgba);
    return t;
}

// "3" for a flat picture, "Model 1" for one of the track's own 3D models
void name_of(char *out, size_t cap, int picture)
{
    if (picture >= TRACK_SCENERY_BITMAPS_MAX) snprintf(out, cap, "Model %d", picture - TRACK_SCENERY_BITMAPS_MAX + 1);
    else snprintf(out, cap, "%d", picture + 1);
}

// a picture at `height` points, its size in the world as the tip
void image(const Thumb &t, float height)
{
    if (t.tex == nullptr) {
        ImGui::Dummy(ImVec2(height, height));
        return;
    }
    ImGui::Image(reinterpret_cast<ImTextureID>(t.tex), ImVec2(height * (float)t.w / (float)t.h, height));
    ImGui::SetItemTooltip("%.1f m wide, %.1f m tall", (double)t.w / TRACK_SCENERY_PX_PER_M, (double)t.h / TRACK_SCENERY_PX_PER_M);
}

// one line of the combo; true when chosen
bool picture_row(SDL_Renderer *ren, App *a, int i, int *picture)
{
    ImGui::PushID(i);
    char label[24];
    name_of(label, sizeof label, i);
    const float row = 2 * ImGui::GetTextLineHeight();
    const bool chose = ImGui::Selectable(label, i == *picture, 0, ImVec2(0, row));
    if (chose) *picture = i;
    char probe[32];
    snprintf(probe, sizeof probe, "scenery_picture_%d", i);
    ui_probe(probe);
    if (i < TRACK_SCENERY_BITMAPS_MAX) {
        ImGui::SameLine(3 * ImGui::GetFontSize());
        image(thumb(ren, app_scenery_art(a), i), row);
    }
    ImGui::PopID();
    return chose;
}

// the picture's number and its miniature, as a combo (the models after the pictures); true when another was chosen
bool picture_combo(SDL_Renderer *ren, App *a, const char *id, int *picture)
{
    const int count = app_scenery_pictures(a), models = app_scenery_models(a);
    char label[24];
    name_of(label, sizeof label, *picture);
    bool changed = false;
    if (ImGui::BeginCombo(id, label, ImGuiComboFlags_HeightLargest)) {   // every picture in sight
        for (int i = 0; i < count && i < TRACK_SCENERY_BITMAPS_MAX; ++i) changed |= picture_row(ren, a, i, picture);
        for (int i = 0; i < models; ++i)
            if (app_scenery_has_picture(a, TRACK_SCENERY_BITMAPS_MAX + i)) changed |= picture_row(ren, a, TRACK_SCENERY_BITMAPS_MAX + i, picture);
        ImGui::EndCombo();
    }
    return changed;
}

void list(App *a, SDL_Renderer *ren)
{
    const float row = ImGui::GetTextLineHeightWithSpacing();
    if (!ImGui::BeginTable("##objects", 4, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV, ImVec2(0, 7 * row))) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Object");
    ImGui::TableSetupColumn("Picture");
    ImGui::TableSetupColumn("Point");
    ImGui::TableSetupColumn("Side m");
    ImGui::TableHeadersRow();
    ImGuiListClipper clip;
    clip.Begin(a->trace.scenery_count);
    while (clip.Step()) {
        for (int i = clip.DisplayStart; i < clip.DisplayEnd; ++i) {
            const TrackSceneryItem &it = a->trace.scenery[i];
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            char label[24];
            snprintf(label, sizeof label, "%d", i + 1);
            if (ImGui::Selectable(label, a->scenery_sel == i, ImGuiSelectableFlags_SpanAllColumns)) a->scenery_sel = i;
            if (i == 0) ui_probe("scenery_row0");
            ImGui::TableNextColumn();
            char name[24];
            name_of(name, sizeof name, it.picture);
            ImGui::TextUnformatted(name);
            ImGui::SameLine();
            image(thumb(ren, app_scenery_art(a), it.picture), ImGui::GetTextLineHeight());
            if (i == 0) ui_probe("scenery_list_picture");
            ImGui::TableNextColumn();
            ImGui::Text("%d", it.node);
            ImGui::TableNextColumn();
            ImGui::Text("%+.1f", it.side_m);
        }
    }
    ImGui::EndTable();
}

bool number(const char *label, const char *probe, double *value, double most, double step)
{
    ImGui::SetNextItemWidth(-7 * ImGui::GetFontSize());
    const bool changed = ImGui::InputDouble(label, value, step, 0, "%.1f");
    ui_probe(probe);
    if (*value > most) *value = most;
    if (*value < -most) *value = -most;
    return changed;
}

// the track's own 3D models: the same field and button as a retouched track's (kit_scenery_panel.cpp)
void add_model(App *a)
{
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14);
    ImGui::InputText("##scenery_model", a->kit_obj, sizeof a->kit_obj);
    ui_probe("scenery_model");
    ImGui::SameLine();
    if (ImGui::Button("Choose...")) a->import_dialog = 5;
    ImGui::BeginDisabled(a->kit_obj[0] == '\0');
    if (ImGui::Button("Add the model")) app_scenery_add_model(a);
    ui_probe("scenery_add_model");
    ImGui::EndDisabled();
    if (a->scenery_picture >= TRACK_SCENERY_BITMAPS_MAX) {   // the model chosen above
        ImGui::SameLine();
        if (ImGui::Button("Take out")) app_scenery_remove_model(a, a->scenery_picture);
        ui_probe("scenery_remove_model");
    }
    ImGui::SameLine();
    help_marker("An OBJ file, its MTL and PNG pictures beside it, in metres, up to 1000 polygons and 200 m across. A track takes 64 3D models.");
}

void chosen(App *a, SDL_Renderer *ren)
{
    TrackSceneryItem &it = a->trace.scenery[a->scenery_sel];
    bool changed = false;
    ImGui::SetNextItemWidth(-7 * ImGui::GetFontSize());
    changed |= picture_combo(ren, a, "Picture", &it.picture);
    if (it.picture < TRACK_SCENERY_BITMAPS_MAX) {   // a model has no miniature
        image(thumb(ren, app_scenery_art(a), it.picture), 3 * ImGui::GetTextLineHeight());
        ui_probe("scenery_chosen_picture");
    }
    ImGui::SetNextItemWidth(-7 * ImGui::GetFontSize());
    if (ImGui::InputInt("Point", &it.node, 1, 10)) {
        changed = true;
        if (it.node >= a->node_count) it.node = a->node_count - 1;
        if (it.node < 0) it.node = 0;
    }
    ui_probe("scenery_node");
    changed |= number("Side m", "scenery_side", &it.side_m, TRACK_SCENERY_SIDE_MAX_M, 0.5);
    changed |= number("Height m", "scenery_height", &it.height_m, TRACK_SCENERY_HEIGHT_MAX_M, 0.5);
    changed |= number("Turn", "scenery_turn", &it.turn_deg, 360, 15);
    if (changed) a->dirty = 1;
    const int i = a->scenery_sel;
    if (ImGui::Button("Copy")) app_scenery_copy(a, i);
    ui_probe("scenery_copy");
    ImGui::SameLine();
    if (ImGui::Button("Remove")) app_scenery_remove(a, i);
    ui_probe("scenery_remove");
}

}   // namespace

void scenery_panel(App *a, SDL_Renderer *ren)
{
    if (panels_project_dock() != 0) ImGui::SetNextWindowDockID(panels_project_dock(), ImGuiCond_FirstUseEver);   // a layout kept from before it: a tab beside Project
    if (ImGui::Begin(PANEL_SCENERY, nullptr, ImGuiWindowFlags_NoFocusOnAppearing)) {
        a->scenery_frame = ImGui::GetFrameCount();
        const int pictures = app_scenery_pictures(a);
        thumbs_of(a);
        if (a->scenery_sel >= a->trace.scenery_count) a->scenery_sel = -1;
        if (!app_scenery_has_picture(a, a->scenery_picture)) a->scenery_picture = 0;
        if (pictures == 0 && app_scenery_models(a) == 0) {
            ImGui::TextWrapped("The track's art has no scenery pictures.");
        } else {
            bool place = a->scenery_place != 0;
            if (ImGui::Checkbox("Place by clicking", &place)) a->scenery_place = place;
            ui_probe("scenery_place");
            ImGui::SameLine();
            help_marker("A click on the plan places the picture below at the nearest road point, as far to the side as you click. A click on an object chooses it, a drag moves it. Side m is from the middle of the road, + to the right.");
            ImGui::SetNextItemWidth(-7 * ImGui::GetFontSize());
            picture_combo(ren, a, "##new", &a->scenery_picture);
            ui_probe("scenery_picture");
            ImGui::SameLine();
            image(thumb(ren, app_scenery_art(a), a->scenery_picture), 2 * ImGui::GetTextLineHeight());
        }
        add_model(a);
        ImGui::Text("%d / %d objects", a->trace.scenery_count, (int)TRI_SCENERY_MAX);
        if (a->trace.scenery_count > 0) list(a, ren);
        if (a->scenery_sel >= 0 && a->scenery_sel < a->trace.scenery_count) {
            ImGui::Separator();
            chosen(a, ren);
        }
    }
    ImGui::End();
}

// The Model panel's keys, toolbar and controls (model_panel.cpp draws the picture and the window). Split out of model_panel.cpp; no behaviour change.
#include "colour_edit.h"
#include "model_panel_detail.h"
#include "status_bar.h"
#include "panels.h"
#include "path_expand.h"
#include "help_marker.h"
#include "model_view.h"
#include "ui_probe.h"
extern "C" {
#include "formats/car_kit_paths.h"
}
#include "pipes_panel.h"
#include "popup_panel.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <SDL3/SDL.h>

extern "C" {
#include "formats/police_flash.h"
#include "model_scene.h"
#include "card_backdrop.h"
#include "card_central.h"
#include "card_photo.h"
#include "formats/png.h"
}
#include "car_export.h"
#include "car_race.h"
extern "C" void shine_draw_set_soft(int on);
extern "C" void shine_draw_set_render_scale(int scale);
extern "C" int shine_draw_get_soft(void);
extern "C" int shine_draw_get_render_scale(void);   // core/raster/shine_draw.h, not included: its View clashes with the editor's

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>



namespace model_panel_detail {

void keys()
{
    const ImGuiIO &io = ImGui::GetIO();
    if (io.WantTextInput || io.KeyCtrl || io.KeyAlt || io.KeySuper) return;
    if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows)) return;
    if (ImGui::IsKeyPressed(ImGuiKey_F, false)) orbit_view(&g.orbit, ORBIT_FRONT), g.fit = g.dirty = true;
    if (ImGui::IsKeyPressed(ImGuiKey_S, false)) orbit_view(&g.orbit, ORBIT_SIDE), g.fit = g.dirty = true;
    if (ImGui::IsKeyPressed(ImGuiKey_R, false)) orbit_view(&g.orbit, ORBIT_REAR), g.fit = g.dirty = true;
    if (ImGui::IsKeyPressed(ImGuiKey_T, false)) orbit_view(&g.orbit, ORBIT_TOP), g.fit = g.dirty = true;
    if (ImGui::IsKeyPressed(ImGuiKey_Home, false)) orbit_home(&g.orbit), g.fit = true, g.dirty = true;
}

// «Use as card photo»: the picture as it is on screen (the Model's camera, the Preview's paint and light) at the card's 309 x 166 over a plain backdrop, in the
// card.png of the car's piece; asks before it replaces one
int use_as_card_photo(App *a)
{
    char why[APP_MSG];
    const uint8_t *backdrop = backdrop_pixels();
    if (g.back_why[0] != '\0') {   // the picture asked for cannot be read: no plain card in its place
        snprintf(a->status, sizeof a->status, "card photo: the backdrop's picture: %s", g.back_why);
        return 0;
    }
    const CarNightState night = night_settings_state(&a->night, 0);
    char dir[APP_PATH];
    car_project_card_dir(&a->car, dir, sizeof dir);   // the kit's own card.png (the build puts it in the piece), not build/piece's
    const int soft = shine_draw_get_soft(), scale = shine_draw_get_render_scale();   // the Studio's, put back after
    shine_draw_set_soft(g.soft), shine_draw_set_render_scale(g.render_scale);
    const int ok = card_photo_write(g.scene, &g.orbit, &night, backdrop, g.render_scale, dir, why, sizeof why);
    shine_draw_set_soft(soft), shine_draw_set_render_scale(scale);
    if (ok) snprintf(a->status, sizeof a->status, "card.png made from the Model's view (309 x 166)");
    else snprintf(a->status, sizeof a->status, "card photo: %s", why);
    return ok;
}

// Control Central's palette from the game's files, read again when the files' place changes
void central_palette_of(const App *a)
{
    static bool read = false;   // (a place of "" is a place too: its reason is said)
    if (read && strcmp(g.cpal_cd, a->export_src.cd) == 0) return;
    read = true, g.dirty = true;   // the picture is made again with the palette
    snprintf(g.cpal_cd, sizeof g.cpal_cd, "%s", a->export_src.cd);
    g.cpal_why[0] = '\0';
    g.cpal_ok = a->export_src.cd[0] != '\0' && card_central_palette(a->export_src.cd, g.cpal, g.cpal_why, sizeof g.cpal_why);
    if (!g.cpal_ok && g.cpal_why[0] == '\0') snprintf(g.cpal_why, sizeof g.cpal_why, "The game's files were not found: start the editor with --cd DIR or Locate game.");
}

// the View: the car on its own, over the card's backdrop at the card's proportions (what Use as card photo saves), or in Control Central's palette as the game draws the card
void view_controls(const App *a)
{
    (void)a;
    static const char *const PROBES[MODEL_VIEWS] = { "model_view_model", "model_view_card", "model_view_race" };
    const ModelView now = model_view_of(g.card_view, g.in_race);
    for (int v = MODEL_VIEW_MODEL; v < MODEL_VIEWS; ++v) {
        if (v > MODEL_VIEW_MODEL) ImGui::SameLine();
        if (ImGui::RadioButton(model_view_name(static_cast<ModelView>(v)), now == v)) {
            int card = 0, race = 0;
            model_view_flags(static_cast<ModelView>(v), &card, &race);
            g.card_view = card != 0, g.in_race = race != 0, g.dirty = true, g.race_made = false;
        }
        ui_probe(PROBES[v]);
    }
    if (g.in_race && g.race_made && !g.race_ok) ImGui::SameLine(), ImGui::TextDisabled("%s", g.race_why);
    ImGui::SameLine();
    help_marker("Model: the car on its own.\n"
                "Card: the picture at the card's 309 x 166 proportions over the card's backdrop, what Use as card photo saves. The shaded corner is where Control Central writes the car's name.\n"
                "In race: the car in the colours a race gives it (the track and race of Drive; the first game track for a track of your own or an added one).");
}

// the card as it is made, or in Control Central's palette as the game draws it
void palette_control()
{
    static const char *const PALETTES[] = { "Full colour", "Menu" };
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Palette");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(120);
    ImGui::BeginDisabled(!g.cpal_ok);
    if (ImGui::BeginCombo("##palette", PALETTES[g.as_card && g.cpal_ok])) {
        for (int i = 0; i < 2; ++i) {
            if (ImGui::Selectable(PALETTES[i], g.as_card == (i == 1))) g.as_card = i == 1, g.dirty = true;
            ui_probe(i == 1 ? "palette_menu" : "palette_full");
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    ui_probe("model_palette");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", g.cpal_ok ? "Menu: the card picture in Control Central's palette, dithered as the game does it." : g.cpal_why);
}

// the look (Stock, Restored, Restomod) and the Shine; only Restomod has body shine, so the others show it Off and shaded
void look_controls()
{
    static const char *const LOOKS[] = { "Stock", "Restored", "Restomod" };
    static const char *const LOOK_PROBES[] = { "look_stock", "look_restored", "look_restomod" };
    static const char *const SHINES[] = { "Off", "Soft", "Full" };
    static const char *const SHINE_PROBES[] = { "shine_off", "shine_soft", "shine_full" };
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("Restomod").x + ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 2.0f);
    if (ImGui::BeginCombo("##look", LOOKS[g.look])) {
        for (int i = 0; i < 3; ++i) {
            if (ImGui::Selectable(LOOKS[i], g.look == i)) set_look(i);
            ui_probe(LOOK_PROBES[i]);
        }
        ImGui::EndCombo();
    }
    ui_probe("model_look");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The look this picture is shown in: Restomod has the body shine and soft mask edges, Stock and Restored neither.\nOnly for this window: it never writes your options.");
    ImGui::SameLine();
    ImGui::TextUnformatted("Shine");
    ImGui::SameLine();
    ImGui::BeginDisabled(g.look != LOOK_RESTOMOD);
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("Full").x + ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 2.0f);
    if (ImGui::BeginCombo("##shine", SHINES[shine_level()])) {
        for (int i = 0; i < 3; ++i) {
            if (ImGui::Selectable(SHINES[i], g.shine == i)) g.shine = i, g.shine_asked = true;
            ui_probe(SHINE_PROBES[i]);
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    ui_probe("model_shine");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("The body's shine as the race draws it (the game's Body shine), where the masks say paint or shine (matte texels stay as they are).\n"
                          "Its tones are taken from the car's own colours; in a race, from the screen's.%s",
                          g.envmap[0] != '\0' ? "\nThe project's car_envmap.png is the sky it reflects." : "");
}

void backdrop_controls(App *a)
{
    static const char *const KINDS[] = { "Plain colour", "Gradient", "Picture" };
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Backdrop");   // its colour swatch is a square: named, it is not read as a checkbox of the Wheels beside it
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110);
    if (ImGui::BeginCombo("##backdrop", KINDS[g.backdrop.kind])) {
        for (int i = 0; i < 3; ++i)
            if (ImGui::Selectable(KINDS[i], g.backdrop.kind == i)) g.backdrop.kind = i, g.back_dirty = true;
        ImGui::EndCombo();
    }
    ui_probe("card_backdrop");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("What the card photo stands in front of");
    float top[3] = { g.backdrop.top[0] / 255.0f, g.backdrop.top[1] / 255.0f, g.backdrop.top[2] / 255.0f };
    float bottom[3] = { g.backdrop.bottom[0] / 255.0f, g.backdrop.bottom[1] / 255.0f, g.backdrop.bottom[2] / 255.0f };
    const ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel;
    ImGui::SameLine();
    if (colour_edit("##top", top, flags)) {
        for (int k = 0; k < 3; ++k) g.backdrop.top[k] = static_cast<uint8_t>(lroundf(top[k] * 255.0f));
        if (g.backdrop.kind != CARD_BACKDROP_GRADIENT) memcpy(g.backdrop.bottom, g.backdrop.top, 3);
        g.back_dirty = true;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip(g.backdrop.kind == CARD_BACKDROP_GRADIENT ? "The top colour" : g.backdrop.kind == CARD_BACKDROP_FILE ? "What shows through a transparent picture" : "The colour");
    if (g.backdrop.kind == CARD_BACKDROP_GRADIENT) {
        ImGui::SameLine();
        if (colour_edit("##bottom", bottom, flags)) {
            for (int k = 0; k < 3; ++k) g.backdrop.bottom[k] = static_cast<uint8_t>(lroundf(bottom[k] * 255.0f));
            g.back_dirty = true;
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The bottom colour");
    }
    if (g.backdrop.kind == CARD_BACKDROP_FILE) {
        ImGui::SameLine();
        if (ImGui::Button("Choose...")) a->backdrop_dialog = 1;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pick a PNG picture to stand behind the car");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(200);
        if (ImGui::InputTextWithHint("##backfile", "path of a PNG", g.backdrop.file, sizeof g.backdrop.file, ImGuiInputTextFlags_EnterReturnsTrue)) {
            char typed[sizeof g.backdrop.file];
            snprintf(typed, sizeof typed, "%s", g.backdrop.file);
            path_expand(typed, getenv("HOME"), g.backdrop.file, sizeof g.backdrop.file);   // ~ and $HOME as typed
            g.back_dirty = true;
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A PNG picture, fitted to cover the card's 309 x 166 (Enter to load it)");
        if (g.back_why[0] != '\0') {
            ImGui::SameLine();
            help_marker(g.back_why);
        }
    }
}

// The car's OBJ outside Studio (art-source/mesh): opened in the system's 3D program or shown in its folder, and a word while it is newer than the built car
static void model_files_row(App *a)
{
    if (ImGui::Button("Model files...")) ImGui::OpenPopup("model_files");
    ui_probe("model_files");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("The car's shape, art-source/mesh/near.obj (far.obj is the one seen from far).");
    if (ImGui::BeginPopup("model_files")) {
        char obj[APP_PATH];
        snprintf(obj, sizeof obj, "%s/%s", a->car.root, car_kit_path(CAR_KIT_SRC_NEAR_OBJ));
        if (ImGui::Selectable("Open in 3D editor")) snprintf(a->open_file, sizeof a->open_file, "%s", obj);
        ui_probe("model_open_3d");
        if (ImGui::Selectable("Show folder")) snprintf(a->reveal, sizeof a->reveal, "%s", obj);
        ui_probe("model_show_folder");
        ImGui::EndPopup();
    }
    if (a->cdisk.newer_obj[0] == '\0') return;
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "OBJ newer than the build");
    ui_probe("model_newer");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s saved after the car was built: Build takes it in.", a->cdisk.newer_obj);
}

void card_photo_button(App *a, bool model_only)
{
    ImGui::BeginDisabled(g.scene == nullptr || a->car.masks_only || model_only);   // (the Model view makes no card picture: the Card row says so)
    if (ImGui::Button("Use as card photo")) {
        char dir[APP_PATH];
        car_project_card_dir(&a->car, dir, sizeof dir);
        if (card_photo_exists(dir)) ImGui::OpenPopup("Replace the card photo?");
        else use_as_card_photo(a);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Make the car's card picture (card.png, 309 x 166, Control Central's) from this view: the camera, the paint and the light as shown.%s",
                          a->car.masks_only ? "\nA masks project has no card." : "");
    if (ImGui::BeginPopupModal("Replace the card photo?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("The car already has a card.png. The new picture replaces it.");
        if (ImGui::Button("Replace")) use_as_card_photo(a), ImGui::CloseCurrentPopup();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

// the first word of a toolbar row: what the row is for
void row_label(const char *text)
{
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", text);
    ImGui::SameLine(ImGui::CalcTextSize("Camera").x + ImGui::GetStyle().ItemSpacing.x * 3.0f);
}


// Import a model (car_model_import.h): a car of another shape on the open kit; the window says first what goes and asks
void import_row(App *a)
{
    ImGui::BeginDisabled(app_car_building(a) != 0);
    if (ImGui::Button("Import a model...")) ImGui::OpenPopup("Import a model");
    ui_probe("model_import");
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Put an OBJ of another shape on this car, in the place of its own model.");
    if (!ImGui::BeginPopupModal("Import a model", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;
    path_field(a, "OBJ", "path of the car's .obj", a->import_obj, sizeof a->import_obj, 1, "import_obj");
    path_field(a, "Far model", "optional: the low-detail .obj", a->import_low, sizeof a->import_low, 2, "import_low");
    path_field(a, "Textures folder", "optional: the MTL's own folder", a->import_textures, sizeof a->import_textures, 3, "import_textures");
    bool keep = a->import_keep_size != 0;
    if (ImGui::Checkbox("Keep size", &keep)) a->import_keep_size = keep ? 1 : 0;
    ui_probe("import_keep");
    ImGui::SameLine();
    help_marker("Unticked, the car's body size in its specs (the first three numbers of the PDN) is measured from the new model. Ticked, it stays as it is.");
    ImGui::Separator();
    ImGui::TextUnformatted("This replaces the car's shape and textures (art-source/mesh, model/), its body size unless Keep size is ticked,\n"
                           "and removes the car masks, which no longer fit: paint them again. Undo brings them all back.");
    ImGui::BeginDisabled(a->import_obj[0] == '\0');
    if (ImGui::Button("Import") && app_model_import(a)) ImGui::CloseCurrentPopup();
    ui_probe("import_ok");
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ui_probe("import_cancel");
    ImGui::EndPopup();
}

// Wheels... (car_model_import.h car_model_wheels): the tyre frames from one picture and the wheels' size, on the car as it is now
void wheels_row(App *a)
{
    ImGui::BeginDisabled(app_car_building(a) != 0);
    if (ImGui::Button("Wheels...")) a->wheel_percent = 100, ImGui::OpenPopup("Wheels");
    ui_probe("model_wheelset");
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("This car's wheels from one picture of a wheel, and their size.");
    if (!ImGui::BeginPopupModal("Wheels", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;
    path_field(a, "Picture", "a wheel filling the picture; empty: keep it", a->wheel_png, sizeof a->wheel_png, 6, "wheel_png");
    ImGui::SetNextItemWidth(360);
    ImGui::SliderInt("Size", &a->wheel_percent, CAR_IMPORT_WHEEL_SIZE_MIN, CAR_IMPORT_WHEEL_SIZE_MAX, "%d %%");
    ui_probe("wheel_size");
    ImGui::SameLine();
    help_marker("The four tyre pictures (still, turning, fast) are made from yours. The size is of the wheels as they are now,\n"
                "which stay on the ground. Undo brings the old wheels back.");
    ImGui::Separator();
    ImGui::BeginDisabled(a->wheel_png[0] == '\0' && a->wheel_percent == 100);
    if (ImGui::Button("Apply") && app_model_wheels(a)) ImGui::CloseCurrentPopup();
    ui_probe("wheel_ok");
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ui_probe("wheel_cancel");
    ImGui::EndPopup();
}

void toolbar(App *a)
{
    row_label("Camera");
    if (ImGui::Button("Front")) orbit_view(&g.orbit, ORBIT_FRONT), g.fit = g.dirty = true;   // the car framed whole from that side (a side view is wider than the first one)
    ui_probe("model_front");
    ImGui::SameLine();
    if (ImGui::Button("Side")) orbit_view(&g.orbit, ORBIT_SIDE), g.fit = g.dirty = true;   // the car framed whole from that side (a side view is wider than the first one)
    ui_probe("model_side");
    ImGui::SameLine();
    if (ImGui::Button("Rear")) orbit_view(&g.orbit, ORBIT_REAR), g.fit = g.dirty = true;   // the car framed whole from that side (a side view is wider than the first one)
    ui_probe("model_rear");
    ImGui::SameLine();
    if (ImGui::Button("Top")) orbit_view(&g.orbit, ORBIT_TOP), g.fit = g.dirty = true;   // the car framed whole from that side (a side view is wider than the first one)
    ui_probe("model_top");
    ImGui::SameLine();
    if (ImGui::Button("Home")) orbit_home(&g.orbit), g.fit = true, g.dirty = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Auto-rotate", &g.auto_rotate)) g.dirty = true;
    ui_probe("model_auto_rotate");
    a->model_auto_rotate = g.auto_rotate ? 1 : 0;
    ImGui::SameLine();
    help_marker(shine_level() && g.shines ? "Drag to turn, wheel to zoom; keys F, S, R, T and Home for the views.\n"
                                      "Shine: its tones come from the car's own colours (a race takes them from the screen's)."
                                    : "Drag to turn, wheel to zoom; keys F, S, R, T and Home for the views.");
    pipes_toggle(a);
    popup_toggle(a);
    if (app_car_is_kit(a) && !app_car_is_original(a)) {   // on the Camera row: the View row has no room left
        ImGui::SameLine();
        model_files_row(a);
    }

    row_label("Look");
    look_controls();
    ImGui::SameLine();
    static const char *const WHEELS[] = { "Still", "Slow", "Fast" };
    ImGui::TextUnformatted("Wheels");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("Slow").x + ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 2.0f);
    if (ImGui::BeginCombo("##wheels", WHEELS[a->model_wheels])) {
        for (int i = 0; i < 3; i++)
            if (ImGui::Selectable(WHEELS[i], a->model_wheels == i)) a->model_wheels = i, g.dirty = true;
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The wheels as the race draws them at a speed.\n"
                          "Still: the car at rest or crawling (tire1).\n"
                          "Slow: turning, tire2 and tire3 swapped at the game's pace (30 a second).\n"
                          "Fast: the blur (tire4), from the speed the race stops swapping.");

    ImGui::SameLine();
    const bool floating = g.big || (g.placed && !g.docked);   // enlarged here, or floated by hand or by a saved layout: both can go back to the dock
    if (ImGui::Button(floating ? "Dock back" : "Enlarge")) g.big_ask = floating ? -1 : 1;
    ui_probe("model_enlarge");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip(floating ? "Put the Model window back in the layout where it was." : "Float the Model window at nearly the size of the Studio, to see the car larger (its camera stays). Drag its edges to resize.");
    ImGui::SameLine();
    ImGui::TextUnformatted("Render scale");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("3").x + ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 2.0f);
    char current[8];
    snprintf(current, sizeof current, "%d", g.render_scale);
    if (ImGui::BeginCombo("##render_scale", current)) {
        for (int i = 1; i <= MODEL_RENDER_SCALE_MAX; i++) {
            char label[8];
            snprintf(label, sizeof label, "%d", i);
            if (ImGui::Selectable(label, g.render_scale == i)) g.render_scale = i, g.dirty = true;
        }
        ImGui::EndCombo();
    }
    ui_probe("model_render_scale");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("The game's render scale (its option, 1 to 3): the car is drawn on a frame 480 lines tall at 1, 960 at 2, 1440 at 3, and shown stretched to the window, as coarse as the game's picture.\n"
                          "It starts as your option; changing it here is for this window only. Whatever the panel's size the car is drawn on that frame and fitted to the panel: Enlarge to see its pixels.\nIn the Card view it is how finely the 309 x 166 picture is made before it is brought to that size.");

    row_label("View");
    view_controls(a);
    if (app_car_is_kit(a) && !app_car_is_original(a)) {   // on this row: a row of its own would shrink the picture
        ImGui::SameLine();
        import_row(a);
        ImGui::SameLine();
        wheels_row(a);
    }

    if (g.card_view) {   // the backdrop, the menu's palette and the card photo are the card's
        central_palette_of(a);
        row_label("Card");
        backdrop_controls(a);
        ImGui::SameLine();
        palette_control();
        ImGui::SameLine();
        card_photo_button(a, false);
    }
}

void turn_and_zoom()
{
    ImGuiIO &io = ImGui::GetIO();
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f) && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) {
        orbit_drag(&g.orbit, -static_cast<int>(roundf(io.MouseDelta.x)), static_cast<int>(roundf(io.MouseDelta.y)));   // the car follows the pointer
        g.dirty = true, g.moving = true;
    }
    if (ImGui::IsItemHovered() && io.MouseWheel != 0) orbit_zoom(&g.orbit, io.MouseWheel > 0 ? 1 : -1), g.dirty = true, g.moving = true;
}

}   // namespace model_panel_detail

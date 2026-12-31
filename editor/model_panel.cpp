// The Model panel (dep59 car editor, step 2): the open car in 3D as the game draws it. The classic rasterizer of the core (raster/car_scene.h) draws the high
// model into an 8-bit surface, turned and placed by an orbit camera (raster/orbit.h), and the surface goes to the window as a texture. Drag with the left button
// to turn the car all the way round, on every axis, the wheel zooms, F / S / R / T are the front, side, rear and top, Home the first view; Auto-rotate
// turns it by itself. Painted as the Preview window paints it (car_preview), in its Day / Night and lamps.
#include "studio/car_import.h"
#include "status_bar.h"
#include "panels.h"
#include "path_expand.h"
#include "help_marker.h"
#include "model_view.h"
#include "ui_probe.h"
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
#include "app_car.h"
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

#include "model_panel_detail.h"

const char *const PANEL_MODEL = "Model";

namespace model_panel_detail {

// the files the car is made from, read again only when one has changed: the car opened, its masks' generation and the car file's serial say when
PreviewFiles *panel_files()
{
    static PreviewFiles *files = preview_files_new();
    return files;
}

void stamp_of(const App *a, char *stamp, size_t cap)
{
    snprintf(stamp, cap, "%s|%u|%u|%u", a->dir, a->opened, static_cast<unsigned>(a->mask.generation), static_cast<unsigned>(a->cdisk.serial));
}

void source_of(App *a, const uint8_t *rgb, Source *s)
{
    const ExportCar *oc = car_race_original_of(&a->car);
    car_project_masks_dir(&a->car, s->masks, sizeof s->masks);
    snprintf(s->fallback, sizeof s->fallback, "%s/car_masks/%s", a->export_src.data, oc != nullptr ? oc->folder : "");
    s->in.cfm = a->car.cfm;
    s->in.stem = oc != nullptr ? oc->folder : a->car.folder;
    s->in.masks_dir = a->car.has_masks_dir ? s->masks : nullptr;
    s->in.fallback_dir = oc != nullptr && a->export_src.data[0] != '\0' ? s->fallback : nullptr;
    s->in.paint = rgb;
    s->in.added = oc == nullptr;
    s->in.files = panel_files();
}

// 1 when the files are in: a slow disk is read apart, the panel goes on drawing meanwhile
bool files_ready(App *a, const uint8_t *rgb)
{
    static PreviewWarm *warm = preview_warm_new();
    Source src;
    source_of(a, rgb, &src);
    char stamp[APP_PATH + 64];
    stamp_of(a, stamp, sizeof stamp);
    return preview_warm(warm, panel_files(), stamp, &src.in) != 0;
}

int shine_level()
{
    return g.look == LOOK_RESTOMOD ? g.shine : 0;
}

void set_look(int look)
{
    g.look = look, g.soft = look == LOOK_RESTOMOD ? 1 : 0;
    g.shine_asked = g.dirty = true;
}

// the shine on or off as the box says, with the kit's envmap or the game's own; the masks' draft read the first time it is on
void set_shine(App *a, const uint8_t *rgb)
{
    Source src;
    source_of(a, rgb, &src);
    g.shines = g.scene != nullptr && model_scene_shine(g.scene, shine_level() > 0, &src.in, g.envmap[0] != '\0' ? g.envmap : nullptr);
    if (g.scene != nullptr) model_scene_paint_shine(g.scene, shine_level() == 2);
    g.shine_asked = false;
}

void close_scene()
{
    model_scene_close(g.scene);
    g.scene = nullptr;
}

// the scene of the car as the race paints it (the Preview window's paint); the car file as it is when it cannot be painted
void open_scene(App *a, const uint8_t *rgb)
{
    close_scene();
    g.why[0] = 0;
    char why[sizeof g.why];
    Source src;
    source_of(a, rgb, &src);
    g.scene = model_scene_open_painted(&src.in, why, sizeof why);
    g.painted = g.scene != nullptr;
    if (g.scene == nullptr) g.scene = model_scene_open(a->car.cfm, g.why, sizeof g.why);   // the file as it is: masks that are not there yet
    snprintf(g.envmap, sizeof g.envmap, "%s/car_envmap.png", a->car.root);   // a mod's car_envmap.png replaces the game's, as in the race
    FILE *f = fopen(g.envmap, "rb");
    if (f != nullptr) fclose(f);
    else g.envmap[0] = '\0';
    set_shine(a, rgb);
    g.dirty = true, g.race_made = false;
}

// the keys the picture is made from
bool stale(const App *a, const uint8_t *rgb)
{
    return strcmp(g.key_dir, a->dir) != 0 || g.key_generation != a->mask.generation
           || g.key_paint != a->preview_paint || (rgb != nullptr && memcmp(g.key_rgb, rgb, 3) != 0);
}

// 1 when the colour is all that changed: the project, its masks and the paint chosen are the ones the picture was made from
bool colour_change_only(const App *a, const uint8_t *rgb)
{
    return rgb != nullptr && strcmp(g.key_dir, a->dir) == 0 && g.key_generation == a->mask.generation && g.key_paint == a->preview_paint;
}

void remember(const App *a, const uint8_t *rgb)
{
    snprintf(g.key_dir, sizeof g.key_dir, "%s", a->dir);
    g.key_generation = a->mask.generation;
    g.key_paint = a->preview_paint;
    if (rgb != nullptr) memcpy(g.key_rgb, rgb, 3);
}

// the car file read and the scene opened on it; the camera starts at home (or at the command line's orbit)
void load(App *a, const uint8_t *rgb)
{
    const StatusWork work("Loading the 3D model");
    const bool again = g.scene != nullptr && strcmp(g.loaded, a->car.cfm) == 0;   // the same car read again (Convert PSD, Build, a file changed on disk): the camera stays
    snprintf(g.loaded, sizeof g.loaded, "%s", a->car.cfm);
    g.loaded_serial = a->cdisk.serial;
    g.fit_waits = 0;
    open_scene(a, rgb);
    remember(a, rgb);
    if (g.scene == nullptr) return;
    if (!again) orbit_init(&g.orbit, model_scene_radius(g.scene)), g.fit = true;
    if (g.preset) {
        orbit_set_degrees(&g.orbit, g.preset_yaw, g.preset_pitch);
        if (g.preset_dist > 0) orbit_set_dist(&g.orbit, g.preset_dist), g.fit = false;   // a distance asked for is kept
        g.preset = 0;
    }
}

// the paint shown, null for the car file's own: the paints as the Preview window has them (a masks project and the game's traffic have none)
const uint8_t *paint_rgb(const App *a)
{
    const int paint = a->preview_paint;
    const ExportCar *oc = car_race_original_of(&a->car);
    const int count = a->car.masks_only || (oc != nullptr && oc->kind != EXPORT_DRIVABLE) ? 0 : a->edit.now.paint_count;
    return paint >= 0 && paint < count ? a->edit.now.paints[paint].rgb : nullptr;
}

// the surface and the texture, for a picture of w x h averaged by k into the texture
bool make_target(SDL_Renderer *ren, int w, int h, int k)
{
    if (g.tex != nullptr && g.tw == w && g.th == h && g.tk == k) return true;
    if (g.tex != nullptr) SDL_DestroyTexture(g.tex), g.tex = nullptr;
    const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
    if (n > g.capacity) {
        free(g.rgba);
        g.rgba = static_cast<uint8_t *>(malloc(4 * n));
        g.capacity = g.rgba != nullptr ? n : 0;
        if (g.capacity == 0) return false;
    }
    g.tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w / k, h / k);
    if (g.tex == nullptr) return false;
    SDL_SetTextureBlendMode(g.tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(g.tex, SDL_SCALEMODE_NEAREST);
    g.tw = w, g.th = h, g.tk = k;
    g.dirty = true;
    return true;
}

// the picture as a grid of quads no larger than PICTURE_TILE: SDL's software renderer (a --shot capture's) draws a larger textured triangle wrong, the picture cut along its diagonal
void add_picture(ImDrawList *draw, ImTextureID tex, ImVec2 from, ImVec2 to, ImVec2 uv0, ImVec2 uv1)
{
    const int nx = static_cast<int>(ceilf((to.x - from.x) / PICTURE_TILE)), ny = static_cast<int>(ceilf((to.y - from.y) / PICTURE_TILE));
    for (int j = 0; j < ny; j++)
        for (int i = 0; i < nx; i++) {
            const float x0 = static_cast<float>(i) / nx, x1 = static_cast<float>(i + 1) / nx, y0 = static_cast<float>(j) / ny, y1 = static_cast<float>(j + 1) / ny;
            draw->AddImage(tex, ImVec2(ImLerp(from.x, to.x, x0), ImLerp(from.y, to.y, y0)), ImVec2(ImLerp(from.x, to.x, x1), ImLerp(from.y, to.y, y1)),
                           ImVec2(ImLerp(uv0.x, uv1.x, x0), ImLerp(uv0.y, uv1.y, y0)), ImVec2(ImLerp(uv0.x, uv1.x, x1), ImLerp(uv0.y, uv1.y, y1)));
        }
}

// the backdrop's pixels, made again when it changed; a picture that cannot be read leaves the plain colour under it, and its reason is kept for the tooltip
const uint8_t *backdrop_pixels()
{
    if (g.back_dirty) {
        g.back_dirty = false, g.dirty = true;
        g.back_why[0] = '\0';
        if (!card_backdrop_fill(&g.backdrop, CARD_PHOTO_W, CARD_PHOTO_H, g.back_rgba, g.back_why, sizeof g.back_why)) {
            CardBackdrop plain = g.backdrop;
            plain.kind = CARD_BACKDROP_PLAIN;
            char ignore[8];
            card_backdrop_fill(&plain, CARD_PHOTO_W, CARD_PHOTO_H, g.back_rgba, ignore, sizeof ignore);
        }
    }
    return g.back_rgba;
}

// the race frame the Wheels choice shows: Still tire1, Fast tire4, Slow the pair tire2 / tire3 swapped at the game's rate (30 calls a second: race_sim.h)
int wheel_frame(const App *a)
{
    if (a->model_wheels == 1) return 1 + (a->model_wheels_fixed ? 0 : static_cast<int>(static_cast<long>(ImGui::GetTime() * GAME_TICKS_PER_SECOND) & 1));
    return a->model_wheels == 2 ? 3 : 0;
}

// In race: the screen colours of the track and race of Drive (the first game track for a track of one's own or an added one), read again only when what they are made of changes
void race_ensure(const App *a)
{
    if (g.race_dialog != (a->drive_dialog != 0) || g.race_look != g.look || (a->drive_dialog != 0 && memcmp(&g.race_drive, &a->drive, sizeof g.race_drive) != 0)) g.race_made = false;
    if (g.race_made) return;
    g.race_made = true, g.dirty = true;
    g.race_dialog = a->drive_dialog != 0, g.race_look = g.look, g.race_drive = a->drive;
    DriveChoice c;
    drive_choice_default(&c);
    if (a->drive_dialog != 0) c = a->drive;   // the dialog's choice as it stands
    else drive_choice_load(app_car_is_kit(a) ? a->car.root : "", &c);
    const char *track = c.track_own == DRIVE_GAME && c.track[0] != '\0' ? c.track : car_race_track(0)->stem;
    char stem[64];
    const char *name = strrchr(a->car.cfm, '/');
    snprintf(stem, sizeof stem, "%s", name != nullptr ? name + 1 : a->car.cfm);
    if (char *dot = strrchr(stem, '.')) *dot = '\0';
    size_t size = 0;
    const uint8_t *cfm = model_scene_file(g.scene, &size);
    g.race_why[0] = '\0';
    g.race_ok = false;
    if (a->export_src.cd[0] == '\0') snprintf(g.race_why, sizeof g.race_why, "The game's files were not found: start the editor with --cd DIR or Locate game.");
    else g.race_ok = race_colours_load(a->export_src.cd, track, stem, cfm, size, c.race, g.look == LOOK_RESTOMOD, &g.race, g.race_why, sizeof g.race_why) != 0;
}

// the picture in the Preview window's light: Day or Night, the track the night is of, the light at the car, the lamps (editor/night_view.h)
void draw_picture(const App *a, int phase, int w, int h, int scale)
{
    // the shine's soft edges and render scale are the process's (the Preview, the card photos and the captures read them too): this window's own values stand only for its one draw
    const int studio_soft = shine_draw_get_soft(), studio_scale = shine_draw_get_render_scale();
    shine_draw_set_soft(g.soft), shine_draw_set_render_scale(g.card_view ? g.render_scale : scale);
    const int wheels = wheel_frame(a);   // once: the clock moves between two calls
    g.key_wheel = wheels;
    model_scene_wheels(g.scene, wheels);
    const CarNightState night = night_settings_state(&a->night, phase * POLICE_FLASH_TICKS);
    model_scene_race_colours(g.scene, g.in_race && !g.card_view && g.race_ok ? &g.race : nullptr);
    const bool made = g.card_view ? card_photo_render(g.scene, &g.orbit, &night, backdrop_pixels(), g.render_scale, g.rgba) : model_scene_render(g.scene, &g.orbit, w, h, &night, g.rgba);
    if (made && g.card_view && g.as_card && g.cpal_ok) {   // what Central makes of it: the same dither into the same palette
        uint8_t *drawn = static_cast<uint8_t *>(malloc(static_cast<size_t>(w) * h * 4));
        if (drawn != nullptr) {
            card_central_as_drawn(g.rgba, w, h, g.cpal, drawn);
            memcpy(g.rgba, drawn, static_cast<size_t>(w) * h * 4);
            free(drawn);
        }
    }
    shine_draw_set_soft(studio_soft), shine_draw_set_render_scale(studio_scale);
    if (made && !g.card_view) {
        int x0 = w, y0 = h, x1 = 0, y1 = 0;
        for (int y = 0; y < h; y++) {
            const uint8_t *row = g.rgba + 4 * static_cast<size_t>(y) * static_cast<size_t>(w);
            for (int x = 0; x < w; x++)
                if (row[4 * x + 3] != 0) {
                    if (x < x0) x0 = x;
                    if (x >= x1) x1 = x + 1;
                    if (y < y0) y0 = y;
                    y1 = y + 1;
                }
        }
        g.box[0] = x0, g.box[1] = y0, g.box[2] = x1, g.box[3] = y1, g.box_w = w, g.box_h = h;
    }
    if (made) {   // the screen's filter reads 4 texels whatever the reduction: a frame 2 or 3 times the panel is averaged here, or its finer pixels are lost
        uint8_t *small = g.tk > 1 ? static_cast<uint8_t *>(malloc(static_cast<size_t>(w / g.tk) * (h / g.tk) * 4)) : nullptr;
        if (small != nullptr) model_view_average(g.rgba, w, h, g.tk, small);
        if (g.tk == 1) SDL_UpdateTexture(g.tex, nullptr, g.rgba, w * 4);
        else if (small != nullptr) SDL_UpdateTexture(g.tex, nullptr, small, (w / g.tk) * 4);
        free(small);
    }
    g.key_night = a->night, g.key_phase = phase;
    g.dirty = false;
}


}   // namespace model_panel_detail

using namespace model_panel_detail;

// one path of Import a model or of a texture window: the field and its Choose... (main.c's picker, `pick`: app.h import_dialog)
void path_field(App *a, const char *label, const char *hint, char *path, size_t cap, int pick, const char *probe)
{
    ImGui::PushID(pick);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(ImGui::CalcTextSize("Textures folder").x + ImGui::GetStyle().ItemSpacing.x * 3.0f);
    ImGui::SetNextItemWidth(360);
    ImGui::InputTextWithHint("##path", hint, path, cap);
    ui_probe(probe);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        char typed[APP_PATH];
        snprintf(typed, sizeof typed, "%s", path);
        path_expand(typed, getenv("HOME"), path, cap);   // ~ and $HOME as typed
    }
    ImGui::SameLine();
    if (ImGui::Button("Choose...")) a->import_dialog = pick;
    ImGui::PopID();
}

void model_panel_big(bool on)
{
    if (on != g.big) g.big_ask = on ? 1 : -1;
}

void model_panel_reset_layout(void)
{
    g.big = false, g.big_ask = 0, g.dock_id = 0, g.parent_id = 0;   // the dock is built again: the window is docked in it, and its old nodes are gone
}

void model_panel_render_scale(int scale)
{
    g.render_scale = scale < 1 ? 1 : scale > MODEL_RENDER_SCALE_MAX ? MODEL_RENDER_SCALE_MAX : scale;
    g.dirty = true;
}

void model_panel_soft(bool on)
{
    g.soft = on ? 1 : 0;
    g.dirty = true;
}

void model_panel_look(int look)
{
    set_look(look < 0 ? LOOK_STOCK : look > LOOK_RESTOMOD ? LOOK_RESTOMOD : look);
}

void model_panel_shine(int level)
{
    g.shine = level < 0 ? 0 : level > 2 ? 2 : level;
    g.shine_asked = true;
}

int model_panel_backdrop(App *a, int kind, int r, int gr, int b, int bottom)
{
    if (g.scene == nullptr || a->kind != APP_KIND_CAR || kind < CARD_BACKDROP_PLAIN || kind > CARD_BACKDROP_FILE) return 0;
    if (r < 0 || r > 255 || gr < 0 || gr > 255 || b < 0 || b > 255) return 0;
    uint8_t *colour = bottom ? g.backdrop.bottom : g.backdrop.top;
    colour[0] = static_cast<uint8_t>(r), colour[1] = static_cast<uint8_t>(gr), colour[2] = static_cast<uint8_t>(b);
    if (!bottom) {
        g.backdrop.kind = kind;
        if (kind != CARD_BACKDROP_GRADIENT) memcpy(g.backdrop.bottom, g.backdrop.top, 3);
    }
    g.back_dirty = true;
    return 1;
}

const char *model_panel_backdrop_path()
{
    return g.backdrop.file;
}

void model_panel_backdrop_file(const char *path)
{
    g.backdrop.kind = CARD_BACKDROP_FILE;
    snprintf(g.backdrop.file, sizeof g.backdrop.file, "%s", path);
    g.back_dirty = true;
}

// the Model draws only while its window shows, so a step that needs the car reads it from here
int model_panel_reading(App *a)
{
    if (a->kind != APP_KIND_CAR || a->car.cfm[0] == '\0') return 0;
    const uint8_t *rgb = paint_rgb(a);
    if (app_car_wait(a) != nullptr || !files_ready(a, rgb)) return 1;
    if (strcmp(g.loaded, a->car.cfm) != 0 || g.loaded_serial != a->cdisk.serial) load(a, rgb);
    // the window frames the car the first time it draws it, and not in the Card view: a step waits for that, a few frames at most (the window may not show)
    if (g.scene != nullptr && g.fit && !g.card_view && g.fit_waits < 4) return ++g.fit_waits, 1;
    return 0;
}

int model_panel_card_view(App *a, bool card, bool as_card)
{
    if (g.scene == nullptr || a->kind != APP_KIND_CAR) return 0;
    g.card_view = card, g.as_card = as_card, g.dirty = true;
    return 1;
}

int model_panel_card_photo(App *a)
{
    if (g.scene == nullptr || a->kind != APP_KIND_CAR || a->car.masks_only) {
        snprintf(a->status, sizeof a->status, "card photo: there is no car in the Model window to take it from");
        return 0;
    }
    return use_as_card_photo(a);
}

void model_panel_preset(double yaw, double pitch, int dist)
{
    g.preset = 1, g.preset_yaw = yaw, g.preset_pitch = pitch, g.preset_dist = dist;
}

void model_panel_nudge(void)
{
    orbit_drag(&g.orbit, 40, 25);
    orbit_zoom(&g.orbit, 2);
    g.fit = false, g.dirty = true;
}

int model_panel_save_picture(const char *path)
{
    if (g.scene == nullptr || g.rgba == nullptr || g.tex == nullptr || g.card_view) return 0;
    long drawn = 0;
    for (long i = 0; i < static_cast<long>(g.tw) * g.th; i++) drawn += g.rgba[4 * i + 3] != 0;
    uint8_t *png = nullptr;
    size_t len = 0;
    FILE *f = nullptr;
    const bool ok = png_write_rgba_fast(g.rgba, static_cast<uint32_t>(g.tw), static_cast<uint32_t>(g.th), &png, &len) == PNG_OK && (f = fopen(path, "wb")) != nullptr && fwrite(png, 1, len, f) == len;
    if (f != nullptr) fclose(f);
    free(png);
    if (ok) fprintf(stdout, "model picture: %d x %d, %ld drawn\n", g.tw, g.th, drawn);
    return ok;
}

void model_panel_state(int *big, int *docked, int *scale, int *soft)
{
    *big = g.big, *docked = g.docked, *scale = g.render_scale, *soft = g.soft;
}

void model_panel_look_state(int *look, int *shine)
{
    *look = g.look, *shine = shine_level();
}

int model_panel_rebuilds(void)
{
    return g.rebuilds;
}

void model_panel_camera(int *yaw, int *pitch, int *dist)
{
    *yaw = g.orbit.yaw, *pitch = g.orbit.pitch, *dist = g.orbit.dist;
}

// where the docked window is, to put it back there: its node, and the node round it with the side and share it had
static void remember_dock()
{
    g.dock_id = ImGui::GetWindowDockID();
    const ImGuiDockNode *node = ImGui::DockBuilderGetNode(g.dock_id);
    const ImGuiDockNode *parent = node != nullptr ? node->ParentNode : nullptr;
    if (parent == nullptr || parent->ChildNodes[0] == nullptr || parent->ChildNodes[1] == nullptr) {   // alone in the dock space, or its neighbour merged into it: no node to split again
        g.parent_id = 0;
        return;
    }
    const bool first = parent->ChildNodes[0] == node, across = parent->SplitAxis == ImGuiAxis_X;
    const float whole = across ? parent->Size.x : parent->Size.y, mine = across ? node->Size.x : node->Size.y;
    if (whole <= 0.0f) {
        g.parent_id = 0;
        return;
    }
    g.parent_id = parent->ID;
    g.split_dir = across ? (first ? ImGuiDir_Left : ImGuiDir_Right) : (first ? ImGuiDir_Up : ImGuiDir_Down);
    g.split_ratio = fminf(0.9f, fmaxf(0.1f, mine / whole));
}

void model_panel(App *a, SDL_Renderer *ren)
{
    if (g.render_scale < 1) g.render_scale = car_race_player_render_scale();
    if (g.big_ask > 0) {   // Enlarge: out of the dock, over nearly the whole window, for this frame (then it is an ordinary window: resize it)
        const ImGuiViewport *vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowDockID(0, ImGuiCond_Always);
        ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.04f, vp->Pos.y + vp->Size.y * 0.06f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(vp->Size.x * 0.92f, vp->Size.y * 0.88f), ImGuiCond_Always);
        g.big = true, g.big_ask = 0, g.dirty = true;   // the camera is not touched: the field of view is across the picture's smaller side, so the car fills the same share at any size
    } else if (g.big_ask < 0) {   // Dock back: where it was. Its own node went when it left (a window alone in its node), so the node it shared the layout with is split again as it was
        const ImGuiDockNode *own = g.dock_id != 0 ? ImGui::DockBuilderGetNode(g.dock_id) : nullptr, *around = g.parent_id != 0 ? ImGui::DockBuilderGetNode(g.parent_id) : nullptr;
        ImGuiID target = 0;
        if (own != nullptr) {
            target = g.dock_id;
        } else if (around != nullptr) {
            ImGuiID rest = 0;
            ImGui::DockBuilderSplitNode(g.parent_id, g.split_dir, g.split_ratio, &target, &rest);
        } else {   // nothing remembered (a layout saved with the window floating, or its neighbours merged): a tab beside the first of the studio's other panels that is docked
            const char *const neighbours[] = { PANEL_RACE, PANEL_PREVIEW, PANEL_MASKS, PANEL_CAR };
            for (const char *name : neighbours) {
                const ImGuiWindow *w = ImGui::FindWindowByName(name);
                if (w != nullptr && w->DockId != 0 && ImGui::DockBuilderGetNode(w->DockId) != nullptr) {
                    target = w->DockId;
                    break;
                }
            }
        }
        if (target != 0) ImGui::SetNextWindowDockID(target, ImGuiCond_Always);
        if (target != 0 || g.docked) g.big = false;   // with nowhere to go it stays as it is, and says so
        g.big_ask = 0, g.dirty = true;
    }
    if (ImGui::Begin(PANEL_MODEL)) {
        g.docked = ImGui::IsWindowDocked();
        g.placed = true;
        if (g.docked) remember_dock();
        const uint8_t *rgb = paint_rgb(a);
        const char *const wait = app_car_wait(a);
        const bool reading = a->car.cfm[0] != '\0' && wait == nullptr && !files_ready(a, rgb);
        const bool busy = a->car.cfm[0] == '\0' || wait != nullptr || reading;
        if (!busy && (strcmp(g.loaded, a->car.cfm) != 0 || g.loaded_serial != a->cdisk.serial)) load(a, rgb);
        else if (!busy && g.scene != nullptr && stale(a, rgb)) {   // a mask changed on disk, another paint: the same camera on the car made again
            const uint32_t now = SDL_GetTicks();
            const bool colour_only = colour_change_only(a, rgb);
            if (!colour_only || model_colour_rebuild_due(now, g.colour_at)) {   // a Color box's drag changes it every frame: made again at most every MODEL_COLOUR_REBUILD_MS, the last one as it stops
                const StatusWork work("Repainting the 3D model");
                open_scene(a, rgb);
                remember(a, rgb);
                if (colour_only) g.colour_at = (now != 0 ? now : 1u), ++g.rebuilds;
            }
        }
        if (wait != nullptr) {
            ImGui::TextDisabled("%s", wait);
        } else if (reading && (g.scene == nullptr || strcmp(g.loaded, a->car.cfm) != 0)) {
            ImGui::TextDisabled("Reading the textures...");
        } else if (g.scene == nullptr) {
            ImGui::TextWrapped("%s", g.why[0] != 0 ? g.why : "No car is open.");
        } else {
            toolbar(a);
            // just turned on, the car is shown from behind, where the pipes are
            if (!g.card_view && pipes_section(a)) orbit_view(&g.orbit, ORBIT_REAR), g.fit = g.dirty = true;
            if (!g.card_view) popup_section(a);
            if (popup_apply(a, g.scene)) g.dirty = true;
            keys();
            if (g.shine_asked && !busy) set_shine(a, rgb), g.dirty = true;   // the draft is of the masks as they are
            const ImVec2 size = ImGui::GetContentRegionAvail();
            const int lines = shine_level() && !g.shines ? 2 : 1;   // the words under the picture: the state, and "no shine" when Shine has nothing to show
            const int area_w = static_cast<int>(size.x), area_h = static_cast<int>(size.y) - lines * static_cast<int>(ImGui::GetTextLineHeightWithSpacing());
            int w = 0, h = 0;   // the picture fills the area (car_scene keeps its pixels square, the car whole in the smaller side)
            // the frame the car is drawn on: the game's at this render scale (4:3, 640 x 480 times it), whatever the panel's size; while something moves (the camera by hand, Auto-rotate, the Slow wheels) it is the scale 1 frame drawn with the scale 1 rules (a 1280 x 960
            // frame takes about 45 ms here, over a refresh), and the full one is made again as the hand lets go
            const bool animating = g.auto_rotate || (a->model_wheels == 1 && !a->model_wheels_fixed);   // the same rule for all that moves: a hand's drag or wheel, Auto-rotate, the Slow wheels' swap
            const bool colouring = model_colour_low(SDL_GetTicks(), g.colour_at);   // a colour changed a moment ago: the scale 1 frame, the full one when it has stopped
            const bool moving = (g.moving || animating || colouring) && g.render_scale > 1 && !g.card_view;
            g.moving = false;
            int rw = 0, rh = 0;
            const bool sized = g.card_view ? (w = CARD_PHOTO_W, h = CARD_PHOTO_H, true) : (area_w >= 64 && area_h >= 64 && model_view_frame_size(moving ? 1 : g.render_scale, area_w, area_h, MAX_W, &rw, &rh) && (w = rw, h = rh, true));   // the Model view's picture has the panel's own shape (height 480 times the scale)
            if (moving != g.drawn_low) g.dirty = true;
            if (sized && make_target(ren, w, h, g.card_view ? 1 : model_view_average_factor(w, area_w))) {
                const int aspect = w * 1000 / h;
                // the panel's shape changed (docked another way, the window resized) and the car the picture shows is cut by its edge: framed again, once for that shape. A car not cut keeps its camera (the same car read again, the
                // layout settling in the first frames): only a car that is changed, Home, Front, Side... or a cut one is framed
                const bool reshaped = g.last_aspect != 0 && (aspect < g.last_aspect * 9 / 10 || aspect > g.last_aspect * 11 / 10);
                if (!g.card_view && reshaped && !g.fit && g.box[2] > g.box[0] && (g.box[0] <= 0 || g.box[1] <= 0 || g.box[2] >= g.box_w || g.box[3] >= g.box_h)) g.fit = true;
                g.last_aspect = aspect;
                if (g.fit && !g.card_view) {
                    // the car as large as the picture lets it be, whatever the window's shape
                    const int fh = h < FIT_SIDE ? h : FIT_SIDE, fw = fh * w / h;   // the framing is the same at any size (the field of view is across the smaller side): a small picture finds it, not a dozen of the game's frame
                    model_scene_frame(g.scene, &g.orbit, fw, fh, FRAME_PERCENT);
                    g.fit = false, g.dirty = true;
                }
                if (g.auto_rotate) {
                    const int step = static_cast<int>(roundf(ImGui::GetIO().DeltaTime * AUTO_DEG_PER_SECOND * 16.0f));
                    orbit_drag(&g.orbit, -step / ORBIT_DRAG - (step % ORBIT_DRAG != 0), 0);   // at least a step a frame: the yaw moves by 1/16 degrees
                    g.dirty = true, g.moving = true;
                }
                const int phase = a->night.police ? static_cast<int>((SDL_GetTicks() / 500u) & 1u) : 0;   // the flash, as the Preview window has it
                if (g.in_race && !g.card_view) race_ensure(a);
                if (g.dirty || (g.back_dirty && g.card_view) || g.key_phase != phase || g.key_wheel != wheel_frame(a) || memcmp(&g.key_night, &a->night, sizeof a->night) != 0) { draw_picture(a, phase, w, h, moving ? 1 : g.render_scale); g.drawn_low = moving; }
                const ImVec2 at = ImGui::GetCursorScreenPos(), area(static_cast<float>(area_w), static_cast<float>(area_h));
                ImGui::SetNextItemAllowOverlap();   // the pipes' markers are on top of it
                ImGui::InvisibleButton("##orbit", area);
                ui_probe("model_picture");
                const bool clicked = ImGui::IsItemDeactivated() && ImGui::GetIO().MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < 16.0f;   // a press that did not turn the car
                turn_and_zoom();
                ImVec2 from = at, to(at.x + area.x, at.y + area.y);
                // the Model view: the picture has the panel's shape and covers the whole area (from, to above); the car is shown in the middle of it: the picture moved by what the car's box is off the centre
                // (the car is whole in it, so the move only brings transparent pixels in), clipped to the area
                if (!g.card_view) {
                    int sx, sy;
                    model_view_centre_shift(w, h, g.box, &sx, &sy);
                    const float dx = static_cast<float>(sx) * area.x / static_cast<float>(w), dy = static_cast<float>(sy) * area.y / static_cast<float>(h);
                    from = ImVec2(from.x + dx, from.y + dy), to = ImVec2(to.x + dx, to.y + dy);
                }
                if (g.card_view) {   // the card's proportions, as large as the area lets them be, in the middle (nearest texels: the picture is 309 x 166)
                    const float k = fminf(area.x / CARD_PHOTO_W, area.y / CARD_PHOTO_H);
                    const float fw = CARD_PHOTO_W * k, fh = CARD_PHOTO_H * k;
                    from = ImVec2(at.x + (area.x - fw) / 2, at.y + (area.y - fh) / 2), to = ImVec2(from.x + fw, from.y + fh);
                }
                ImDrawList *draw = ImGui::GetWindowDrawList();
                if (!g.card_view) SDL_SetTextureScaleMode(g.tex, to.x - from.x < static_cast<float>(w / g.tk) ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);   // a frame larger than the panel is averaged down; at 1:1 or enlarged its pixels stay as they are
                const ImVec2 whole_from = from, whole_to = to;
                ImVec2 uv0(0, 0), uv1(1, 1);
                if (!g.card_view) {   // the part of the moved picture inside the area, with the matching part of the texture (a quad drawn partly outside the window is not drawn right by every renderer)
                    const ImVec2 lo(fmaxf(from.x, at.x), fmaxf(from.y, at.y)), hi(fminf(to.x, at.x + area.x), fminf(to.y, at.y + area.y));
                    uv0 = ImVec2((lo.x - from.x) / (to.x - from.x), (lo.y - from.y) / (to.y - from.y)), uv1 = ImVec2((hi.x - from.x) / (to.x - from.x), (hi.y - from.y) / (to.y - from.y));
                    from = lo, to = hi;
                }
                add_picture(draw, reinterpret_cast<ImTextureID>(g.tex), from, to, uv0, uv1);
                if (!g.card_view) pipes_markers(a, &g.orbit, w, h, whole_from, whole_to, at, area);
                if (!g.card_view) popup_picture(a, g.scene, w, h, whole_from, whole_to, clicked);
                if (g.card_view) {   // where Control Central writes the name (measured on the game's own card, bottom left)
                    const float k = (to.x - from.x) / CARD_PHOTO_W;
                    draw->AddRectFilled(ImVec2(from.x, from.y + 142 * k), ImVec2(from.x + 112 * k, to.y), IM_COL32(0, 0, 0, 70));
                    draw->AddRect(from, to, IM_COL32(255, 255, 255, 60));
                }
                // the Preview's words: a paint chosen is the race's; none (or a car the paint cannot be made for) is the base texture
                char caption[96];
                const bool painted = g.painted && rgb != nullptr;
                model_paint_caption(painted ? a->edit.now.paints[a->preview_paint].name : nullptr, painted, caption, sizeof caption);
                ImGui::TextDisabled("%s", caption);
                if (shine_level() && !g.shines) {
                    ImGui::TextDisabled("Shine: nothing shines");
                    ImGui::SameLine();
                    help_marker("No texel of this car shines: its masks mark none as paint or shine.");
                }
            }
        }
    }
    ImGui::End();
}

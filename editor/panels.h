// The editor's side panels (panels.cpp): the control points as a table, the limits' summary, the list of the nodes that break one, the project and its Save / Build /
// Install buttons. Each changes the App through app.h and interact.h, like the shortcuts do.
#ifndef TNFS_TRACK_EDITOR_PANELS_H
#define TNFS_TRACK_EDITOR_PANELS_H

#include "photo_thumbs.h"
#include "imgui.h"

#include <SDL3/SDL.h>

extern "C" {
#include "app.h"
}

void points_panel(App *a);
float points_panel_width();   // the Points panel's width that shows all its columns (the first-run layout gives it that much when it can)
float road_key_panel_width();   // the Road profile window's width that shows its labels and both sides' combos whole
void road_extend_menu(App *a, int point, unsigned mask);   // in a right-click menu of a set value: «Extend to next change» and «Extend to the end» (key_ops.h keys_extend)
void road_reach_hover(App *a, int point, unsigned mask);   // right after an item of the value `mask` on `point`: while it is hovered the Viewport shows how far the value reaches
void road_key_panel(App *a);   // the selected point's road key, each side (Left | Right): the Road profile window's content
void road_key_window(App *a);   // the Road profile window (PANEL_ROAD_KEY), beside Problems
void strip_panel(App *a);   // the Distance strip window (strip_panel.cpp): each road value's stretches along the road, a tab beside Problems
ImGuiID panels_project_dock(void);
void problems_panel(App *a);
void node_panel(App *a);
void project_panel(App *a);
void track_panel(App *a);
void scenery_panel(App *a, SDL_Renderer *ren);   // the objects beside the road (scenery_panel.cpp)
void gameplay_panel(App *a);   // the Gameplay step of a track: the card's keys
void gameplay_label(const char *label, const char *probe, const char *help);   // a row of the Gameplay step and of the track card: its name, the "(?)" after it, the widget on the line under it
void zip_dialog(App *a);     // Deliver > Zip of a kit car: the table of what the zip holds, Write zip and Cancel
void catalogue_panel(App *a); // Deliver > Catalogue: the licence, description and pictures (catalogue_panel.cpp)
void drive_dialog(App *a);   // the Drive dialog (app_drive_open): track and car, each the game's or the workspace's, the look, Test drive
void ab_window(App *a, ImTextureID photo);   // "A/B with the original" (app_ab.h): the pair of photos, flipped with Space (photo_view.cpp)
void drive_panel(App *a);   // Test drive of the open track: the car, the buttons, a state line, the look
void live_view_panel(App *a, SDL_Renderer *ren);   // the game's picture of the open track as it is edited
ImGuiID panels_problems_dock(void);   // the dock node Problems is in (0 before it is drawn): the windows added since dock there as tabs
void race_look_controls(RaceLook *look, bool weather = true);   // the race look's switches and resolution, under a folded "Look" header (race_look_ui.cpp): the Race and Drive windows'

// the Track light window (light_panel.cpp): the file's controls and rows, and the photo (a texture of the job's picture, 0 for none)
void light_panel(App *a);
// the rows of the Track light window by stretch (light_tone_panel.cpp), called by light_panel
void light_track_rows(App *a);   // the Track light window's lists for the time shown: the sun, the tunnels, the lamps and the retouches (light_track_panel.cpp)
// the comparison beside the photo (light_compare_panel.cpp): Off, Before (the files on disk) or the four times of day; the textures are the pictures of the four jobs, 0 for none
extern const char *const PANEL_LIGHT_COMPARE;
void light_compare_panel(App *a, const ImTextureID photos[LIGHT_COMPARE_SLOTS]);
void light_photo_panel(App *a, ImTextureID photo);
// the band of the road's light under the photo (light_band_panel.cpp): 0 high and nothing drawn before a photo of the time shown
float light_band_height(const App *a);
void light_band_draw(App *a);
// an original track's masks (track_masks_panel.cpp): the rows and the picked mask over its texture (a texture of a->tmask_rgba, 0 for none)
extern const char *const PANEL_TRACK_MASKS;
extern const char *const PANEL_KIT_ART;
extern const char *const PANEL_KIT_SKY;
void kit_sky_panel(App *a);   // a whole track's sky values (kit_sky_panel.cpp)
void kit_art_panel(App *a, ImTextureID picture);   // a whole track's pictures (kit_art_panel.cpp)
extern const char *const PANEL_KIT;
void track_masks_panel(App *a, ImTextureID picture);
void light_shortcuts(App *a);   // Cmd+S saves the light file

// the start screen (nothing open) and the open car's panels: its card, its textures, its masks
void muted_wrapped(const char *format, ...) IM_FMTARGS(1);   // a wrapped line in the disabled text colour
const char *leaf(const char *path);                     // the last component of a folder path
void start_screen(App *a, struct SDL_Renderer *ren);   // ren: for the Library's card pictures
void tweak_list_view(App *a, float total);   // the main menu while Edit tweak is on: the cars or the tracks and Open (tweak_panel.cpp)
void settings_popup(App *a);   // File > Settings: the game, the workspace and the game repo's data/ (settings_popup.cpp)
void first_run_row(App *a);   // the main menu's first-start question: where the TNFS CD's files are, until answered
void tweak_dialogs(App *a);  // Deliver > Game repo: the list with Apply, and the question about the repo's own changes (every frame)
void tweak_panel(App *a);   // the Tweak window of an original car or track: its folder, its files against the game repo, Check, Apply to game repo...
void car_panel(App *a);
void kit_scenery_panel(App *a);   // the Edges and scenery step of a whole track (kit_scenery_panel.cpp)
void kit_panel(App *a);   // the Card of a whole track
void kit_layout_panels(App *a, bool view, bool list, bool point, bool profile);   // its Layout step: the plan as the Viewport, the Points list and the Point window
void kit_profile_panel(App *a);   // and its Distance strip: the road's height, a point dragged up or down
void car_shortcuts(App *a);   // Cmd+S, Cmd+Z, Cmd+Shift+Z / Cmd+Y on a Mac; Ctrl elsewhere (command_keys.h)
void masks_panel(App *a, ImTextureID picture);   // Masks: the changes, Convert PSD, a row for each texture with its mask's state, and the picked mask over its texture (a texture of mask_edit_compose, 0 for none)
void race_panel(App *a, ImTextureID photo, ImTextureID sheet);   // Test in race and Race photo, the picture (a texture, 0 for none) and the game's log
void showcase_photo_window(App *a, const PhotoThumb &photo);   // the showcase photo a->photo_shown, large (photo_view.cpp)
void dash_own_section(App *a);   // the car page's own dashboard (dash_own_ui.cpp)
void dash_own_window(App *a);    // its points window
void wide_wipers_window(App *a);   // the wide picture's wiper points (wide_wipers_ui.cpp)
void wide_wipers_textures(struct SDL_Renderer *ren, App *a);   // every frame: the picture, read again when it changes
void dash_own_textures(struct SDL_Renderer *ren, App *a);   // every frame: its pictures, read again when they change
void photo_view_panel(App *a, ImTextureID photo);   // the photo in a large window of its own (a->photo_view_open)
void model_panel(App *a, SDL_Renderer *ren);   // the open car in 3D: drag to turn, wheel to zoom, F S R T Home
void model_panel_preset(double yaw, double pitch, int dist);
void model_panel_nudge(void);   // the camera moved as a hand would (a drag and two wheel notches): the step camera:1
int model_panel_save_picture(const char *path);   // the picture as drawn (the game's frame at the render scale, not the screen's copy of it) as a PNG, and "model picture: W x H, N drawn" on stdout; 0 when there is none: --model-shot
void model_panel_look(int look);   // 0 Stock, 1 Restored, 2 Restomod
void model_panel_look_state(int *look, int *shine);   // the look and the Shine in force (0 Off, 1 Soft, 2 Full)
void model_panel_state(int *big, int *docked, int *scale, int *soft);   // the Model window floating enlarged, docked when last drawn, its render scale and soft edges: the step camera:3
int model_panel_rebuilds(void);   // the scenes the Model made again for a colour changed (the step camera:4)
void model_panel_camera(int *yaw, int *pitch, int *dist);   // where the camera is now (1/16 degrees, model units): the step camera:0
int model_panel_backdrop(App *a, int kind, int r, int g, int b, int bottom);   // the card photo's backdrop (the step card-backdrop): kind 0 plain, 1 gradient, 2 picture; the colour is the top one, or the bottom one when `bottom`
const char *model_panel_backdrop_path();   // the backdrop's picture now ("" for none)
void model_panel_backdrop_file(const char *path);   // a picture as the backdrop (--card-backdrop)
int model_panel_reading(App *a);   /* 1 while the car's files are read; once in, the car is loaded */
int model_panel_card_view(App *a, bool card, bool as_card);   // the Card view and As on the card boxes set (the step card-view): 1 when the car is open
int model_panel_card_photo(App *a);   // «Use as card photo» as its button does it, without the question about a card.png that is there (the step card-photo, through ui_card_photo): 1 when it was made
void model_panel_reset_layout(void);   // Reset layout: the window is no longer enlarged and forgets the dock nodes it knew
void model_panel_big(bool on);   // the Model window floating large (Enlarge) or docked again
void model_panel_render_scale(int scale);   // the game's render scale 1..3 for this window (the car drawn on a frame 480 * scale lines tall, shown stretched)
void model_panel_soft(bool on);   // the shine's soft mask edges on or off (the player's shine_soft by default)
void model_panel_shine(int level);   // the body shine: 0 Off, 1 Soft, 2 Full (the default)   // an orbit for the next car opened (degrees, degrees, model units; dist 0 keeps the home distance)
// a path's field and its Choose... (main.c's picker, `pick`: app.h import_dialog), in Import a model and the texture windows
void path_field(App *a, const char *label, const char *hint, char *path, size_t cap, int pick, const char *probe);
void mask_view_section(App *a, ImTextureID picture);   // in Masks: the list of masks with their state and the open mask over its texture
void preview_panel(App *a, struct SDL_Renderer *ren);   // Preview: the textures as the race paints them, in a paint of the card's
void preview_free(void);
void masks_changes_section(App *a);   // the car masks against the game's, in the Changes panel
void track_masks_changes_section(App *a);   // the track masks' PNGs against the game's, in the Changes panel
void changes_panel(App *a);
const char *handling_key(int setting);   // the name a setting's probes carry: handling_<key>
void handling_load(App *a);              // the open car's handling and its base, read once
void files_panel(App *a);   // files_panel.cpp
void log_panel(App *a);   // the Log panel: Studio's messages and the game's log

// the panels' names, as the dock layout places them
extern const char *const PANEL_LOG, *const PANEL_CHANGES, *const PANEL_FILES, *const PANEL_POINTS, *const PANEL_PROBLEMS, *const PANEL_NODE, *const PANEL_PROJECT, *const PANEL_TRACK, *const PANEL_GAMEPLAY, *const PANEL_ROAD_KEY, *const PANEL_SCENERY;
extern const char *const PANEL_MODEL, *const PANEL_DRIVE, *const PANEL_LIGHT, *const PANEL_LIGHT_PHOTO, *const PANEL_STRIP, *const PANEL_LIVE;
extern const char *const PANEL_CAR, *const PANEL_MASKS, *const PANEL_RACE, *const PANEL_PREVIEW, *const PANEL_TWEAK;

#endif

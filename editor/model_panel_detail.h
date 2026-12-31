// The Model panel's state, shared by model_panel.cpp (the picture and the window) and model_toolbar.cpp (its keys and controls).
#pragma once
#include "studio/car_import.h"
#include "status_bar.h"
#include "panels.h"
#include "path_expand.h"
#include "help_marker.h"
#include "model_view.h"
#include "ui_probe.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <SDL3/SDL.h>

extern "C" {
#include "formats/police_flash.h"
#include "model_scene.h"
#include "preview_warm.h"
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

enum { LOOK_STOCK, LOOK_RESTORED, LOOK_RESTOMOD };
enum { MAX_W = 3072,  /* the Model picture's width at most (a very wide panel gets the same shape made smaller; the software renderer used by the headless tests draws a texture wider than 2048 wrong on screen, the buffer is right) */ FIT_SIDE = 240, FRAME_PERCENT = 80, AUTO_DEG_PER_SECOND = 24, GAME_TICKS_PER_SECOND = 30, PICTURE_TILE = 512 /* the race calls its wheels 30 times a second (game/race/race_sim.h; the Studio links only the core); the picture is drawn in quads this large at most */ };

struct Model {
    char loaded[APP_PATH] = "";   // the CFM the scene holds (or tried to)
    unsigned loaded_serial = 0;   // the car file as a->cdisk.serial counted it then: another program wrote the file since when it moved
    ModelScene *scene = nullptr;
    char why[200] = "";
    char key_dir[APP_PATH] = "";   // what the picture was made from: the project, its masks, the paint (the Preview window's own choice)
    unsigned key_generation = 0;
    int key_paint = -2;
    uint8_t key_rgb[3] = {};
    bool painted = false;
    Orbit orbit = {};
    bool auto_rotate = false, dirty = true;
    CardBackdrop backdrop = card_backdrop_default();   // what the card photo stands in front of (session only)
    uint8_t back_rgba[CARD_PHOTO_W * CARD_PHOTO_H * 4] = {};   // the backdrop made, and the reason when its picture cannot be
    bool back_dirty = true;
    char back_why[400] = "";
    bool card_view = false;       // the picture is the card's: 309 x 166 over the card's backdrop, as card.png would be saved
    bool as_card = false;         // and put in Control Central's palette as the game draws it (card_central.h)
    bool in_race = false;         // the car in the colours a race gives it (race_colours.h): the track and race of Drive
    bool race_made = false;       // `race` was read for this scene, Drive choice and look (race_why when it could not be)
    bool race_ok = false;
    RaceColours race = {};
    char race_why[240] = "";
    DriveChoice race_drive = {};  // Drive's choice in memory when it was read: another one reads it again
    bool race_dialog = false;     // the Drive dialog was up when they were read
    int race_look = -1;
    uint8_t cpal[768] = {};       // Central's palette, read from the game's files (cpal_cd says where from)
    bool cpal_ok = false;
    char cpal_cd[APP_PATH] = "", cpal_why[240] = "";
    int big_ask = 0;              // 1: float the window large on the next frame, -1: dock it back where it was (Enlarge / Dock back)
    bool big = false;             // the window is floating, enlarged
    ImGuiID dock_id = 0;          // where it was docked, to go back to
    bool docked = false;          // the window was docked when last drawn (the flow test reads it)
    bool placed = false;          // it has been drawn once: docked says where it is
    bool moving = false;          // the camera was moved by hand (drag, wheel) in the last frame
    uint32_t colour_at = 0;       // the clock (ms) of the last scene made again for a colour (the Color box's drag): 0 for none
    int rebuilds = 0;             // the scenes made again for a colour, since the car was opened (the step camera:4 prints it)
    bool drawn_low = false;       // the picture last drawn is the scale 1 frame of a hand's move, not the render scale's
    ImGuiID parent_id = 0;        // the node that held it and its neighbours: when it leaves (Enlarge) its own node is gone, this one stays and is split to put it back
    ImGuiDir split_dir = ImGuiDir_Up; // the side of that node the window was on
    float split_ratio = 0.4f;     // and its share of it
    int render_scale = 0;         // the game's render_scale for this window (1..3): 0 until the player's own is read; changing it never writes their options (model_view_render_size)
    int look = LOOK_RESTOMOD;     // the look this preview is shown in (Stock, Restored, Restomod): soft mask edges and body shine are Restomod's; it never writes the player's options
    int soft = 1;                 // the shine's soft mask edges, set by the look (--soft overrides it)
    int shine = 2;                // Shine Off 0, Soft 1, Full 2: on by default, we check the shine and matte masks with it
    bool shines = false;          // the car has texels the shine reaches
    bool shine_asked = false;     // the box (or the command line) changed it: set when the window is next drawn
    char envmap[APP_PATH] = "";   // the kit's own car_envmap.png, when it has one
    int preset = 0;               // an orbit asked for on the command line, waiting for the car
    double preset_yaw = 0, preset_pitch = 0;
    int32_t preset_dist = 0;
    int box[4] = { 0, 0, 0, 0 };  // the pixels the car is drawn in the last picture (x0, y0, x1, y1; empty when x1 <= x0): the picture is shown moved so that this box is in the middle of the panel
    int box_w = 0, box_h = 0;     // the size of the picture `box` is of
    int last_aspect = 0;          // the picture's width / height (times 1000) of the frame before
    bool fit = false;             // the car is to be framed (made to fill FRAME_PERCENT of the picture) when the picture's size is known: on open, on another car, on Home
    int fit_waits = 0;            // the frames a step has waited for that framing
    int key_wheel = -1;           // the wheel frame the picture was drawn with
    NightSettings key_night = {};   // the Preview's Day / Night and lamps the picture was drawn in, and the police flash's phase
    int key_phase = -1;
    SDL_Texture *tex = nullptr;
    int tw = 0, th = 0;
    int tk = 1;   // the picture averaged by tk x tk blocks into the texture (model_view_average): 1 as it is
    uint8_t *rgba = nullptr;
    size_t capacity = 0;
};


// what the car is painted from (the Preview window's), with the folders' names it points to
struct Source {
    PreviewIn in = {};
    char masks[APP_PATH], fallback[APP_PATH];
};

inline Model g;   // the one Model window

// in model_panel.cpp, used by the controls
const uint8_t *backdrop_pixels();
void source_of(App *a, const uint8_t *rgb, Source *s);
int shine_level();   // the Shine in force: the choice, Off on a look with no body shine
void set_look(int look);
void look_controls();
void palette_control();
void set_shine(App *a, const uint8_t *rgb);

// in model_toolbar.cpp, used by the window
int use_as_card_photo(App *a);
void keys();
void toolbar(App *a);
void turn_and_zoom();

}   // namespace model_panel_detail

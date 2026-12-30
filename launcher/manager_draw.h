/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the pages drawn straight on the window share (notes/work/manager-installer-look, round 19): the colours, the places of the
 * 960 x 640 design on the window, the words with their shadow and the places the player can press. */
#ifndef TNFS_MANAGER_DRAW_H
#define TNFS_MANAGER_DRAW_H

#include "imgui.h"

const ImU32 CREAM = IM_COL32(0xE8, 0xD0, 0xB0, 255), YELLOW = IM_COL32(0xF8, 0xC8, 0x00, 255), ON_YELLOW = IM_COL32(0x50, 0, 0, 255);
const ImU32 DIM = IM_COL32(0xE0, 0xA8, 0x90, 255), SHADED = IM_COL32(0xAC, 0x74, 0x68, 255), SHADOW = IM_COL32(0, 0, 0, 255);
const ImU32 STATE = IM_COL32(0xFF, 0xFF, 0xFF, 255);   // the one line that says the state the player is in (white: yellow is for what went wrong and for the lit word)
const ImU32 PANEL = IM_COL32(0x18, 0, 0, 165);
// what the pointer or the focus is on, everywhere alike: its words turn the yellow of the menu's bar, a row of a panel or of the menu on a shade
const ImU32 LIT = YELLOW, SHADE = IM_COL32(0xF8, 0xC8, 0x00, 60);
const float DESIGN_W = 960.0f, DESIGN_H = 640.0f;
const float PANEL_X = 236.0f;    // where the pages' panel starts
void menu_narrow(float share);   // the menu's column narrowed to a share of that, where its rows shrank
float menu_factor(void);   /* the menu's width, as a share of its design: 1, down to 0.8 in a window narrower than the design (640x480) */
const float MENU_END = 232.0f;   // where the text menu and its gap end (manager_ui.cpp)
const float HEADER_Y = 90.0f;   // the header band's height (manager_ui.cpp's HEADER_H)
const float PAGE_Y = 168.0f;     // where the pages start under the header: the menu's top, which does not shrink with the window
const float TEXT_PT = 18.0f;     // the body face's lines on Play and Setup, the size of the approved mock-up's

// The design's points on the window: sizes and places shrink together when the pad's larger style would not fit them
struct Page {
    ImDrawList *d;
    ImFont *font;
    ImVec2 at, size;
    float s, left;   // the scale, and where the panel starts
    float dpi;       // the display's scale: the header and the menu keep it, the pages' places below them shrink with `s`
    float right;     // where the pages' panel ends, in design points: it keeps its margin from the window's right edge
    float x(float design) const { return left + (design - PANEL_X) * s; }
    float y(float design) const { return at.y + HEADER_Y * (dpi - s) + design * s; }   // the content starts at the menu's top, PAGE_Y design points down: under the header, whose band keeps the display's scale
    float from_right(float design) const { return at.x + size.x - (DESIGN_W - design) * s; }
    float from_bottom(float design) const { return at.y + size.y - (DESIGN_H - design) * s; }
};

Page page_of();
void upper(char *out, size_t cap, const char *text);
float width_of(const Page &p, const char *text, float pt);
float ascent_of(const Page &p, float pt);
void put(const Page &p, float x, float y, const char *text, float pt, ImU32 colour, bool shadow = true);
void put_on_baseline(const Page &p, float x, float base, const char *text, float pt, ImU32 colour);
// a soft dark ground under a word that sits straight on the art
void halo(const Page &p, float x, float y, const char *text, float pt);
// The Play and Setup pages to a pad or the arrow keys are three columns: the menu, the panel's choices, and PLAY or the panel's buttons with the links under them
enum NavColumn { NAV_MENU, NAV_MIDDLE, NAV_RIGHT, NAV_COLUMNS };
// One shadow for every word, down and to the right, as the original installer's: a sixteenth of the size, two points at least (design points)
inline float shadow_of(float pt) { return pt / 16.0f > 2.0f ? pt / 16.0f : 2.0f; }
// a place the player can press; `lit` while the pointer, the pad's focus or a press is on it: then it is yellow with dark red on it
bool spot(const char *probe, const ImVec2 &from, const ImVec2 &to, bool *lit, NavColumn column, bool preferred = false);
// before an item is drawn: it takes the focus if it was handed to it
void take_focus(const char *probe);
// the focus goes to that item as soon as it is drawn
void focus_on(const char *probe);
// after an item is drawn: its place in the columns, top to bottom in drawing order; the preferred one is where its column is entered. A disabled item has none
void nav_item(const char *probe, NavColumn column, bool preferred);
// at the end of the frame: up and down stay in the column and go round at its ends, left and right go to the next one. ImGui's own search would look along
// a line from the focused item, and the pages' places are not level. A page with nothing in the columns, or with a popup open, is left to ImGui.
void nav_end();

#endif

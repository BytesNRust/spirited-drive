/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the pages drawn straight on the window share (notes/work/manager-installer-look, round 19): the colours, the places of the
 * 960 x 640 design on the window, the words with their shadow and the places the player can press. */
#ifndef TNFS_MANAGER_DRAW_H
#define TNFS_MANAGER_DRAW_H

#include "imgui.h"

const ImU32 CREAM = IM_COL32(0xE8, 0xD0, 0xB0, 255), YELLOW = IM_COL32(0xF8, 0xC8, 0x00, 255), ON_YELLOW = IM_COL32(0x50, 0, 0, 255);
const ImU32 DIM = IM_COL32(0xE0, 0xA8, 0x90, 255), SHADED = IM_COL32(0xAC, 0x74, 0x68, 255), SHADOW = IM_COL32(0, 0, 0, 255);
const ImU32 PANEL = IM_COL32(0x18, 0, 0, 165);
// what the pointer or the focus is on, everywhere alike: its words turn light yellow, a row of a panel or of the menu on a shade
const ImU32 LIT = IM_COL32(0xFF, 0xE2, 0x58, 255), SHADE = IM_COL32(0xF8, 0xC8, 0x00, 60);
const float DESIGN_W = 960.0f, DESIGN_H = 640.0f;
const float PANEL_X = 236.0f;    // where the pages' panel starts
const float MENU_END = 232.0f;   // where the text menu and its gap end (manager_ui.cpp)

// The design's points on the window: sizes and places shrink together when the pad's larger style would not fit them
struct Page {
    ImDrawList *d;
    ImFont *font;
    ImVec2 at, size;
    float s, left;   // the scale, and where the panel starts
    float x(float design) const { return left + (design - PANEL_X) * s; }
    float y(float design) const { return at.y + design * s; }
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
// a place the player can press; `lit` while the pointer, the pad's focus or a press is on it: then it is yellow with dark red on it
bool spot(const char *probe, const ImVec2 &from, const ImVec2 &to, bool *lit);
// ImGui looks for the next widget along a line from the one that has the focus, and the pages' places are not level (the menu beside
// them would win). Where that goes wrong the focus is handed over by name: the widget with this name takes it when it is next drawn.
void focus_next(const char *probe);
// the focused last item was left that way, by the D-pad, the left stick or the arrow keys
bool moved_from_here(ImGuiDir dir);

#endif

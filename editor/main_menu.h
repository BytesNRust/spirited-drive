// The main menu bar (File, Edit, Window) and the popups it opens (open error, confirm), moved out of ui.cpp.
#ifndef TNFS_TRACK_EDITOR_MAIN_MENU_H
#define TNFS_TRACK_EDITOR_MAIN_MENU_H

extern "C" {
#include "app.h"
}

void main_menu(App *a);
void window_menu(const App *a);   // defined in ui_panels.cpp (it reads the closed panels)
void open_error_popup(App *a);
void car_wait_popup(App *a);
void open_wait_popup(App *a);
void confirm_popup(App *a);
const char *main_menu_edit_text(void);   // the Edit menu's Undo and Redo as last drawn ("" while the menu is closed)

#endif

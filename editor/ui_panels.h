// What ui.cpp takes from the Window menu's panels (ui_panels.cpp); the rest of them is in ui.h.
#pragma once

extern "C" {
#include "app.h"
}

bool panel_open(const char *name);                  // false: the Window menu closed it, it is not drawn
void panel_set_open(const char *name, bool open);
int ui_closed_count(void);                          // the closed panels, as the layout file keeps them
const char *ui_closed_name(int index);
void ui_panels_open_all(void);
void uncollapse_panels(const App *a);               // Reset layout's last step
void front_tabs(const App *a);                      // the frame after it: the tab a first run has in front

extern char g_pictures_asked[APP_PATH], g_sky_asked[APP_PATH];   // the project whose Pictures or Sky were opened from the Window menu

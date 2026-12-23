/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's type (notes/work/manager-installer-look): Copperplate CC for titles and the menu, Atkinson Hyperlegible for what is read; both SIL OFL,
 * compiled in (launcher/fonts/). The sizes are here, once; the display's scale is the window's (manager_window.cpp). */
#ifndef TNFS_MANAGER_FONTS_H
#define TNFS_MANAGER_FONTS_H

#include <stddef.h>

#include "imgui.h"

enum { UI_FONT_BODY = 15, UI_FONT_MENU = 17, UI_FONT_TITLE = 24, UI_FONT_PLAY = 30 };

/* adds the two faces to the current ImGui context and makes Atkinson the default; 1, or 0 when one did not load */
int manager_fonts_load(void);
ImFont *manager_font_body(void);      /* Atkinson, for a window whose default is another face */
ImFont *manager_font_display(void);   /* Copperplate: ImGui::PushFont(manager_font_display(), UI_FONT_TITLE) */
/* the line the tests read: "font: body Atkinson Hyperlegible 15, titles Copperplate CC 24" */
void manager_fonts_report(char *out, size_t cap);

#endif

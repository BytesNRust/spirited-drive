/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's type (notes/work/manager-brand-look): Michroma for titles and labels, Atkinson Hyperlegible for everything read; both SIL OFL, compiled in
 * (launcher/fonts/). The sizes are here, once. The screen's scale (a 150 % Windows display, a Retina Mac) is applied to the style and the fonts here too. */
#ifndef TNFS_MANAGER_FONTS_H
#define TNFS_MANAGER_FONTS_H

#include "imgui.h"

enum { UI_FONT_SMALL = 13, UI_FONT_BODY = 15, UI_FONT_SECTION = 18, UI_FONT_TITLE = 24, UI_FONT_PLAY = 26 };

/* adds the two fonts to the current ImGui context and makes the body face the default; 1, or 0 when one did not load */
int manager_fonts_load(void);
ImFont *manager_font_display(void);   /* Michroma: titles, buttons, labels (use PushFont(manager_font_display(), UI_FONT_TITLE)) */
/* sets the style and font scale for a window whose content is `scale` times the design size (1 when the OS scales the window itself); safe to call again when the display changes */
void manager_fonts_scale(float scale);
float manager_fonts_scale_now(void);
/* the line the tests read: "font: body 15 title 24 scale 1.00" */
void manager_fonts_report(char *out, int cap);

#endif

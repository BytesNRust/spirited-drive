/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The colours Studio and the Manager are drawn with. */
#ifndef TNFS_UI_KIT_THEME_H
#define TNFS_UI_KIT_THEME_H

// sets them in the current ImGui context: after CreateContext, before the first frame
void ui_theme_apply(void);

// the Manager's: the same, with the game's reds where ImGui has its blues
void ui_theme_apply_brand(void);

#endif

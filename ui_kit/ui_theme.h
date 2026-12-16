/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The colours Studio and the Manager are drawn with. */
#ifndef TNFS_UI_KIT_THEME_H
#define TNFS_UI_KIT_THEME_H

// sets them in the current ImGui context: after CreateContext, before the first frame
void ui_theme_apply(void);

// the Manager's: the brand's own table (ink and panel darks, the game's reds, cream text, a gold focus ring, square 1 px chrome), not ImGui's with the blues turned; Studio never calls it
void ui_theme_apply_manager(void);

#endif

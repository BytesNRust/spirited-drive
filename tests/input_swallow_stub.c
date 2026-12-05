// SPDX-License-Identifier: GPL-3.0-or-later
// tests that build game/sys/video.c without game/sys/input.c: video_fade_out swallows a held key, and there is none to swallow here
void input_swallow_held(void) {}

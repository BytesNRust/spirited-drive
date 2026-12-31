/* The SDL3 platform files' shared names (platform_sdl3.c, platform_audio_sdl3.c, platform_input_sdl3.c, platform_mods_sdl3.c,
 * platform_user_sdl3.c, platform_present_sdl3.c, platform_pool_sdl3.c), split from platform_sdl3.c with no change in what they do. */
#ifndef TNFS_PLATFORM_SDL3_PRIVATE_H
#define TNFS_PLATFORM_SDL3_PRIVATE_H

#include "platform/platform.h"
#include "game/sys/game_name.h"

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

extern SDL_Window *sdl3_window;
extern SDL_Renderer *sdl3_renderer;
extern SDL_Texture *sdl3_texture;
extern uint32_t *sdl3_rgb_buffer;
extern int sdl3_fb_width;
extern int sdl3_fb_height;
extern const char *sdl3_capture_dir;
extern int sdl3_capture_every;
extern unsigned sdl3_capture_from;
extern unsigned sdl3_presented_frames;
extern uint64_t sdl3_next_vblank_ns;
void sdl3_vsync_display_changed(void);   /* the display's refresh may have changed: platform_present_sdl3.c asks again */
void sdl3_vsync_reset(void);             /* a new window: its renderer has no vsync yet */
double sdl3_display_hz(void);            /* what the window's display says it refreshes at; 0 unknown */
bool sdl3_refresh_is_auto(void);         /* platform_sdl3.c: the rate is the display's */
extern bool sdl3_window_focused;   /* the window has the keyboard focus: the system cursor is hidden over it then */
extern char sdl3_user_override[1024];   /* --user DIR */
extern SDL_AudioStream *sdl3_audio;     /* the open audio stream (platform_audio_sdl3.c), closed by platform_shutdown */

/* the name of the player's folder: the game's (where it was before is in platform_mods_sdl3.c, moved from once) */
#define USER_FOLDER_NAME GAME_NAME

const char *sdl3_user_dir(char *out, size_t out_size);
const char *sdl3_user_path(const char *name, char *out, size_t out_size);
void sdl3_open_log(void);
void platform_signal_close_install(void);   /* platform_input_sdl3.c: SIGTERM and SIGHUP; platform_init calls it before SDL_Init */
void sdl3_cursor_apply(void);
void sdl3_drop_push(const char *path);   /* a file dropped on the window (platform_drop_sdl3.c): queued for platform_dropped_file */
/* the frame last presented through the buffer (a capture's, a script SHOT's) as a PPM at `path`; false when it could not be written */
bool sdl3_write_frame(const char *path);
/* CPU priority (platform_priority_sdl3.c): start once from platform_init, thread on each worker, stop from platform_shutdown. */
void sdl3_priority_start(void);
void sdl3_priority_thread(void);
void sdl3_priority_stop(void);
#ifndef __EMSCRIPTEN__
void sdl3_pool_stop(void);
#endif

#endif

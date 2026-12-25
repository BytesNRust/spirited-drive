/* Platform layer: the only interface the game code uses to reach the OS.
 * The original shipped the same game on DOS and Win95 by swapping this layer;
 * the port does the same with SDL3 (native + web) as the first backend. */
#ifndef TNFS_PLATFORM_H
#define TNFS_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "game/platform/overlay.h"
#include "game/sys/control_map.h"

typedef struct {
    uint8_t r, g, b;
} PlatformColor;

enum { PLATFORM_REFRESH_AUTO = -1 };

typedef struct {
    int width;
    int height;
    const char *title;
    int scale_integer;          /* 0 fill the window (letterboxed); 1 whole multiples only, with bands */
    int fullscreen;             /* 1: the desktop's full screen */
    int refresh_hz;             /* platform_wait_vblank's and the race's frames' rate; 0 = 60, PLATFORM_REFRESH_AUTO = the display's own */
} PlatformConfig;

bool platform_init(const PlatformConfig *config);
/* The open window's framebuffer, scaling, fullscreen and refresh taken from `config` (its title is not), the
 * window's height kept and its width following the new proportion; false (and all as it was) when it cannot. */
bool platform_reconfigure(const PlatformConfig *config);
/* port: `toggle` is called, from platform_poll_events and after its events are read, when the full-screen key chord is pressed (platform/fullscreen_key.h); the chord is not passed on as a key press. NULL: no such key. */
void platform_set_fullscreen_toggle(void (*toggle)(void));
/* The framebuffer platform_init (or platform_reconfigure) made (width x height of its config). */
void platform_framebuffer_size(int *width, int *height);
/* The desktop's size of the display the window is on; false when it cannot be told. */
bool platform_desktop_size(int *width, int *height);
/* One refresh of platform_wait_vblank, in nanoseconds (1e9 / the rate). With PLATFORM_REFRESH_AUTO the rate is the display's the window is on, read again when the window
 * moves to another one or its mode changes; 60 when the system tells none. */
uint64_t platform_refresh_period_ns(void);
/* port: that rate in whole frames a second (59.94 is 60). */
int platform_refresh_hz(void);
/* port: the rate alone, the window kept (the race's pause menu changes it): as PlatformConfig's refresh_hz. */
void platform_set_refresh_hz(int hz);
/* port: asked before each frame a race may draw between its steps. The vsync is asked for the race's own rate. -1: the vsync is not pacing, the caller's timer decides;
 * 1: draw now (a present that waits does the pacing); 0: not yet (the present has not been waiting, the platform's clock holds the rate). */
int platform_race_frame_due(void);
/* port (TNFS_FRAME_STATS=1, frame_stats.h): a race frame's own work begins; and where its pose is, in thousandths of a step (the number of steps run, with the share
 * of the next that the picture shows), with the share one frame should move. Nothing without the stats. */
void platform_frame_begin(void);
/* port (TNFS_FRAME_STATS=1): where the race frame is (the player's track node, lap and view kind, the tick), for the log line of a frame whose work took over 50 ms (SLOW_FRAME_MS). Nothing without the stats. */
void platform_frame_place(int32_t node, int32_t lap, int32_t view, int32_t tick);
void platform_frame_pose(int32_t pose_milli, int32_t even_milli);
/* a line about the race's frames, written with TNFS_FRAME_STATS only, at most FRAME_UNEVEN_MAX of them in a stats window */
void platform_frame_note(const char *line);
void platform_shutdown(void);
/* The window's icon (and the Dock's on macOS): `count` pictures of w x h RGBA pixels, top row first. The first is the icon at 100% scale and the others
 * its versions for higher scales (the platform picks the closest); nothing without a window. */
typedef struct {
    const uint8_t *rgba;
    int w, h;
} PlatformIconImage;
void platform_set_window_icon(const PlatformIconImage *images, int count);

typedef enum {
    PLATFORM_KEY_NONE = 0,
    PLATFORM_KEY_LEFT,
    PLATFORM_KEY_RIGHT,
    PLATFORM_KEY_UP,
    PLATFORM_KEY_DOWN,
    PLATFORM_KEY_ENTER,
    PLATFORM_KEY_ESCAPE,
    PLATFORM_KEY_SPACE
} PlatformKey;

/* Pumps OS events. Returns false once the user asked to quit. */
bool platform_poll_events(void);

/* port: the window's close button (or Cmd-Q). With `asks` on, a close does not end platform_poll_events: it is kept as a request the
 * screen in use answers (the game asks "Exit to system ?"); `platform_close_asked` says there is one (and takes it: repeated closes
 * while one is open are one, and closes that came while the question was open are dropped by `platform_close_drop`), and
 * `platform_close_confirmed` makes platform_poll_events end as a close did before. With `asks` off (the default) a close ends it at once. */
void platform_close_asks(bool asks);
bool platform_close_asked(void);
void platform_close_drop(void);
void platform_close_confirmed(void);

/* port: the window is on screen (not hidden, minimised or covered): a window that is not shown draws nothing the player sees. True with no window and on a headless driver. */
bool platform_window_shown(void);

/* port: the window's size in pixels is what it was at the previous call. The first picture waits for it, so it is not drawn for a size the window is about to leave. */
bool platform_window_settled(void);

/* port: one line in the log with the window's sizes and the presentation rect, headed `when` */
void platform_log_window(const char *when);

/* port: the window needs its picture again: it was exposed, shown, restored or resized since the last call (a window that comes on screen late shows an empty frame until
 * the next present, and a screen that holds without flipping never presents). True once for each such event; the video layer presents the current frame then. */
bool platform_take_redraw(void);

/* port (dep59 step 4b): the files dropped on the window, oldest first (the CONTENT screen installs them). The next one's path into `out`
 * and true; false when none is waiting. The queue keeps PLATFORM_DROPPED_MAX; one more is left out, as is one whose path does not fit
 * `out`, each with a line in the log. The input script's ms:DROP:name drops TNFS_DROP_DIR/name (input_script.c). */
enum { PLATFORM_DROPPED_MAX = 8 };
bool platform_dropped_file(char *out, size_t out_size);
/* port (dep59 step 4b): the system's open dialog for a mod's zip, over the game's window, waited for: its path into `out` and true; false
 * when none is picked, the dialog fails, the path does not fit, or there is no window to show it over (a headless run). The game's own
 * loop does not run while the dialog is up: `idle` (may be NULL) is called every ~15 ms meanwhile, for what must go on (the menus' music is
 * fed by it, else it repeats its last buffer) */
bool platform_pick_zip(char *out, size_t out_size, void (*idle)(void));

/* Next key pressed since the last call, or PLATFORM_KEY_NONE. */
PlatformKey platform_next_key(void);

/* Whether a key is held now, by IBM PC set-1 scancode (0x01 Esc, 0x1C Enter,
 * 0x48 Up ...), the codes the 1996 game itself polls. Extended keys use the
 * same numbers as their BIOS codes (0x48 Up, 0x52 Insert, 0x53 Delete). */
bool platform_key_down(int scancode);
/* port: the key was pressed since this was last asked (a tap that came and went between the sim's reads and a reader that looks late: the HUD's F7 on a slow frame) */
bool platform_key_tapped(int scancode);

/* The SDL scancode platform_key_down reads a set-1 scancode from, 0 when none. */
int platform_key_sdl(int scancode);

/* The set-1 scancode TNFS_INPUT_SCRIPT's name is ("UP", "PGDN", "A", "1"), or -1 for a name the table does not have.
 * PGUP, PGDN, HOME and END are among the names, and they are the exe's own (key_capture.c). */
int platform_script_key(const char *name);

/* The words for a key, by set-1 scancode, in capitals ("A", "LEFT SHIFT", "SPACE"); false (out left empty) for a code
 * with no key. */
bool platform_key_name(int scancode, char *out, size_t size);

/* Typed text, for name entry: the next Unicode code point typed, one of the
 * editing codes below, or 0 when the queue is empty. */
enum {
    PLATFORM_TEXT_BACKSPACE = 0x08,
    PLATFORM_TEXT_ENTER = 0x0D,
    PLATFORM_TEXT_ESCAPE = 0x1B,
    PLATFORM_TEXT_DELETE = 0x7F,
    /* port: the editing keys a long field takes (past the Unicode range, so no typed character is one): the arrows, Home, End and
     * Ctrl/Cmd+V */
    PLATFORM_TEXT_LEFT = 0x110001,
    PLATFORM_TEXT_RIGHT = 0x110002,
    PLATFORM_TEXT_HOME = 0x110003,
    PLATFORM_TEXT_END = 0x110004,
    PLATFORM_TEXT_PASTE = 0x110005
};
uint32_t platform_next_text(void);
/* Whether the window takes typed text (on from platform_init, for the name boxes). A race turns it off: with it on, macOS
 * sends each letter key through its input client, and a letter held down (the horn) opens the accent chooser, which
 * swallows the key events of the keys held with it. */
void platform_text_input(bool on);
bool platform_text_input_active(void);

/* The system's mouse cursor is hidden over the window (the menus draw their own pointer): while the window has the focus,
 * in fullscreen and windowed alike; shown again on losing the focus and at platform_shutdown. */
bool platform_cursor_hidden(void);

enum {
    PLATFORM_MOUSE_LEFT = 1,
    PLATFORM_MOUSE_RIGHT = 2
};

/* Mouse in framebuffer coordinates and its button mask. Returns true when
 * the mouse moved since the previous call. */
bool platform_mouse(int *x, int *y, unsigned *buttons);
/* The buttons (PLATFORM_MOUSE_*) that went down since the last call, each press counted once whatever the state between polls showed: two taps in two polls in a row read LEFT both times in
 * platform_mouse's buttons, and the second would not look like a press. A press nobody took for a quarter of a second (a fade, a movie) is let go. The pointer (game/sys/pointer.c) takes them at each pump. */
unsigned platform_mouse_take_presses(void);
/* port (dep59 showcase): the wheel's notches since the last call, positive away from the user (up), negative towards (down); 0 with no wheel */
int platform_mouse_wheel(void);

/* Mods overlay (BYTES-0009, dep59 n4). With mods folders set (`dirs`, highest first: the ones mod_set.h puts in effect), a file the game
 * asks for under `data_root` is read from the first folder that has its own copy (the same relative name, else its upper-case form, else
 * its lower-case form: modpath_find; else in any case: path_find_case, as is the data root's own file), else from `data_root`. A mod file is validated against the original executable's limits first
 * (formats/validate.h): an invalid one is not handed to the game, nor a later mod's or the data root's copy in its place, and
 * platform_mods_error() says which file failed and why. Names that would leave a mod's folder (.. components, absolute names, symbolic
 * links out of it) are refused. The folders only say where mods are: the player's files (config, saves, replays) go to the player's
 * folder, below, so the CD data and the mods' own files are never written. `count` 0: no mods. Returns false, with none set, when a
 * folder does not exist or there are more than PLATFORM_MODS_MAX. */
enum { PLATFORM_MODS_MAX = 40 };
bool platform_set_mods(const char *data_root, const char *const *dirs, int count);
/* port (dep59 step 2): whether the folder `index` of platform_set_mods' may serve the game's file `rel` (its path below the data root, as
 * the game asked for it); a folder that may not is passed over, as if it had no such file. NULL (the default): every file. */
typedef bool (*PlatformModServe)(int index, const char *rel);
void platform_set_mod_serve(PlatformModServe serve);
/* --user DIR: the player's folder is DIR (a portable install, a test); call before platform_open_log. NULL or "": not set. */
void platform_set_user_dir(const char *dir);
/* The player's writable folder with its trailing '/': --user DIR, else $TNFS_PREF_DIR (tests, modders), else the OS's own, one folder named after the game
 * (SDL_GetPrefPath with no organisation: ~/Library/Application Support/Spirited Drive/ on macOS). False when there is none. */
bool platform_user_dir(char *out, size_t out_size);
/* Takes the data folder's shared lock for the run (game/sys/data_folder.h), before anything is written there. MISSING: location.cfg names a folder that is not there,
 * BUSY: it is being moved; `where` gets the folder. */
typedef enum { PLATFORM_DATA_HELD, PLATFORM_DATA_MISSING, PLATFORM_DATA_BUSY } PlatformDataFolder;
PlatformDataFolder platform_data_folder_hold(char *where, size_t cap);
/* The same said to the player (a system box and stderr), for the program that stops. */
void platform_data_folder_release(void);   /* lets the hold go: before this program moves the folder (game/sys/data_folder.h) */
void platform_data_folder_says(const char *title, PlatformDataFolder why, const char *where);
/* Opens that folder in the OS file browser. 1 when the OS took the request, 0 when there is no folder or it could not. */
int platform_open_user_dir(void);
/* the file browser on the folder the logs are in (the user folder's "logs"): Customize Spirited Drive's Open the log folder. 1 when it was asked to open */
int platform_open_log_dir(void);
/* the same on the devices' control files (the user folder's "controls"), made when not there yet: Controls setup's last row */
int platform_open_controls_dir(void);
/* Opens the project's page (game_name.h's GAME_REPO_URL) in the player's browser. 1 when the OS took the request, 0 when it could not. */
int platform_open_repo_page(void);
/* Moves what `from` holds into `to` once: an item `to` lacks is moved (a folder item by item), one it has stays, and the old copy with it. Returns the items moved
 * (0 when `from` is not there). The program uses it for the folders this one replaced and for <mods>/user/. */
int platform_move_user_files(const char *from, const char *to);
/* Moves what the player's folder's older names held ("TNFS Restomod", then tnfs/tnfs, each beside `pref`) into `pref`, newest first, with
 * platform_move_user_files: what `pref` has stays, and what came from a newer name wins over an older one. One log line for each that gave something.
 * Returns the items moved. The program calls it only for the OS's own folder (not with --user or $TNFS_PREF_DIR). */
int platform_migrate_user_folders(const char *pref);
/* Saved games (*.SAV, *.VAR) are in the player folder's saves/ and replays (*.RPL, *.RPX) in its replays/: the user file calls above route them by
 * the name's extension (a write goes there, a read, exists, remove and list also see the same name at the root, where older versions kept them). This
 * moves the ones at the root, once at start: a file the folder already has stays at the root (nothing is overwritten), and one that cannot be moved
 * stays too, still read from there. Returns how many were moved. */
int platform_migrate_user_subfolders(void);
/* Opens the log (spirited-drive.log) in the logs folder of the player's folder at once (the program calls it first, with its --mods directory or NULL), so a run that stops before platform_init (no game data) still
 * leaves its report, and moves the files of the older folders there (said in the log). platform_init opens the log too when this was not called. */
void platform_open_log(const char *mods_dir);
/* The last mod file refused, with the reason; "" when none. */
const char *platform_mods_error(void);

/* Whole file in a platform-owned buffer (release with platform_free_file), or NULL. A file that is not there as written is looked for in any case
 * (path_spelled), as platform_list_files looks for its folder. */
uint8_t *platform_read_file(const char *path, size_t *size);
/* The same without the mods in effect: the file as it is on disk, for what needs the player's CD itself. */
uint8_t *platform_read_data_file(const char *path, size_t *size);
/* platform_read_file for art a track or a car may well not have: a file that is not there is not logged. */
uint8_t *platform_read_optional_file(const char *path, size_t *size);
void platform_free_file(uint8_t *data);

/* Per-user writable storage for what the game saves (config.dat). The CD
 * data is read-only and must never be written. Names are plain file names,
 * no directories. */
uint8_t *platform_read_user_file(const char *name, size_t *size);  /* release with platform_free_file */
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size);
bool platform_remove_user_file(const char *name);
bool platform_user_file_exists(const char *name);
/* The user files whose names match pattern ('*' and '?', case ignored), sorted, in a platform-owned list released
 * with platform_free_names; NULL when none. */
char **platform_list_user_files(const char *pattern, int *count);
/* The same for the files of a directory of the data (the CD's own, read only) */
char **platform_list_files(const char *dir, const char *pattern, int *count);
void platform_free_names(char **names);

/* port (dep59 step 2): folders below the player's folder, for the installed mods (game/sys/mod_store.h). `rel` is a clean relative path
 * (modpath_clean's rules: no "..", not absolute) below the player's folder; none of these follows a symbolic link: a link anywhere on the
 * way (the player's folder's own path apart) makes the call fail, and remove_tree removes a link inside the tree as a link, never what
 * it points at. What changes the tree (mkdirs, rename, remove_tree, write_file_at) changes only mods/, mods_backup/, mods_unreadable/ and
 * (dep59 step 4b) editions/, tournaments/ (the players' progress) and what is in them:
 * any other `rel` fails with a line in the log. */
bool platform_user_mkdirs(const char *rel);                          /* each missing folder of `rel`; true when it is a folder after */
bool platform_user_rename(const char *from_rel, const char *to_rel);   /* atomic within the folder; `to_rel` must not exist */
bool platform_user_remove_tree(const char *rel);                     /* true when it is gone (or was never there) */
bool platform_user_is_dir(const char *rel);
bool platform_user_exists(const char *rel);                          /* anything there, a link too */
char **platform_user_list_dirs(const char *rel, int *count);          /* its folders' names, sorted; free with platform_free_names */
uint8_t *platform_user_read_file_at(const char *rel, size_t *size);   /* release with platform_free_file */
bool platform_user_write_file_at(const char *rel, const uint8_t *data, size_t size);   /* its folder must exist; never over a link */

/* Shows an 8-bit indexed framebuffer of config->width x config->height. */
void platform_present(const uint8_t *pixels, const PlatformColor palette[256]);

/* The same, a pixel with `mask[i]` 1 through `world_palette` instead of `palette`, 2 through `half_palette` (the baked light's time of
 * day tints the 3D's pixels, the dash's art half, and not the 2D layer's other pixels, which index the same entries). */
/* port (gauge_light): the palette a pixel with mask value 3 goes through (the dash gauges' lit parts, coloured); NULL, or never set: `palette`. The caller keeps the
 * array alive until the frame is shown. */
void platform_set_lit_palette(const PlatformColor lit[256]);
/* port (gauge_light = 5): the palettes of a pixel with mask value 4 + k (k < PLATFORM_LIT_SLOTS), one per colour the car's dash paints; `count` of them, `lit[k]` for slot k (a slot
 * past `count`, or none set: the mask-3 palette). NULL or 0 clears them. The caller keeps the arrays alive until the frame is shown. */
enum { PLATFORM_LIT_SLOTS = 12, PLATFORM_MASK_LIT_FIRST = 4 };
void platform_set_lit_colours(const PlatformColor (*lit)[256], int count);
void platform_present_split(const uint8_t *pixels, const PlatformColor palette[256], const PlatformColor world_palette[256],
                            const PlatformColor half_palette[256], const uint8_t *mask);

/* The blend the presents apply after the palette (overlay.h), until it is set again; NULL: none. The overlay is read at each present. */
void platform_set_present_overlay(const PlatformOverlay *overlay);

/* Blocks until the next display refresh (paced at config->refresh_hz, 60 by default, on every target).
 * The original waited on DirectDraw's WaitForVerticalBlank. */
void platform_wait_vblank(void);

/* The front end's frame (its fades, its intro and boot screens count these): paced at PLATFORM_FRONTEND_HZ, the exe's own 60 a second, whatever config->refresh_hz is. The race's refresh
 * (platform_wait_vblank) is the player's; the menus' fades are not: counted in refreshes, a fade took twice as long at 30 and 2.4 times less at 144. */
enum { PLATFORM_FRONTEND_HZ = 60 };
void platform_wait_frontend_frame(void);
/* port: a movie's pictures (15 a second, on the clock) with the vsync at the display's own rate, whatever the display is (144 Hz, 75 Hz: the 60 the menus ask is no whole step of
 * them): a present waits for the vblank, so no picture tears. 1 on as the movie starts, 0 as it ends (the next wait for a frame asks its own rate again). The usual rules
 * of the vsync (the switch, the driver, a refused interval) still decide whether it runs. The same call scales a movie's pictures to the window linearly (smooth, as video
 * is; nearest made uneven blocks at a window that is no whole multiple of the picture) and gives the nearest scaling back at the end. */
void platform_movie_pacing(int on);
uint64_t platform_frontend_period_ns(void);

/* Sound out: 16-bit stereo frames at `rate` Hz, pulled from `fill` on the
 * device's own thread as it needs them (the original's mixer ran on its own
 * thread into DirectSound's buffer, so a load on the game's thread never
 * starved it). Without a device (none, or SDL's dummy driver refusing) open
 * fails. The lock keeps `fill` out while the game changes what it reads; it
 * is recursive, and does nothing without a device. */
typedef void (*PlatformAudioFill)(void *user, int16_t *frames, uint32_t count);
bool platform_audio_open(int rate, PlatformAudioFill fill, void *user);
void platform_audio_close(void);
/* True once for each playback device that has appeared (SDL_EVENT_AUDIO_DEVICE_ADDED) since the last call. A failed platform_audio_open keeps the audio subsystem up so that it can hear one: the caller then opens again
 * (a Bluetooth headset switched on after the game started, a USB DAC that woke late, a remote session's device). platform_audio_close ends the wait. */
bool platform_audio_device_added(void);
void platform_audio_lock(void);
void platform_audio_unlock(void);

/* Joysticks, as the exe's WinMM calls (joyGetNumDevs, joyGetDevCaps,
 * joyGetPosEx) saw them: devices 0..count-1; the caps give the name, the
 * buttons and the axes there (1 x, 2 y, 4 z, 8 r); a read gives the buttons
 * (bit k button k) and the axes x, y, z, r in 0..0xffff, the middle 0x8000.
 * Without a joystick count is 0 and caps / read fail. */
int platform_joy_count(void);
bool platform_joy_caps(int device, char *name, size_t name_size, int *buttons, uint32_t *axes);
bool platform_joy_read(int device, uint32_t *buttons, int32_t axis[4]);
/* port (wheel fine steering): the wheel's steering as the last platform_joy_read of `device` left it in full resolution (control_map.h's VirtualPad.fine), -32768 when the device
 * is not a wheel, steered by a held button, or was not read */
int32_t platform_joy_fine(int device);
/* port: the devices are listed the best first (joy_rank_order: force feedback, a wheel, a gamepad (SDL's mapping: Xbox, PlayStation, ...), more axes; a tie in SDL's order), so the game's first
 * device is the wheel or pad to play with, not an RGB controller or a vJoy SDL lists ahead of it, nor a wheel driver's second entry that has no steering. A number that changes each time the list does (a device plugged in or out,
 * seen once SDL's events are pumped; the call pumps them): the game chooses its pad again when it differs from the one it last saw. Without a joystick subsystem 0. */
unsigned platform_joy_generation(void);
bool platform_joy_is_gamepad(int device);
/* SDL's instance id of the device, 0 when there is none: what stays the same for a device while its place in the list moves */
uint32_t platform_joy_id(int device);
/* SDL's GUID of the device as text (32 hex digits and the end, `size` at least 33; "" when there is none): the same for a model of pad each time it is plugged in, unlike its id, so a choice of
 * pad can be kept by it */
void platform_joy_guid(int device, char *out, size_t size);
/* the device's name, read without opening it ("" when there is none) */
void platform_joy_name(int device, char *out, size_t size);

/* port: each device model is read through its own bindings and settings (control_map.h over control_banks.h): its file in the player's controls
 * folder, the keyboard and the device chosen from controls.cfg. get and set are of the device in use: platform_controls_use's, else the first listed. */
void platform_controls_use(int device);          /* -1: the first listed */
void platform_controls_set(const PortControls *controls);
PortControls platform_controls_get(void);
bool platform_controls_save(void);               /* writes what was set; false when a file could not be */
void platform_controls_drop(void);               /* what was set and not saved is forgotten */
/* The device as it is now, whole: every button, axis and hat (what a binding is captured from). */
bool platform_joy_raw(int device, RawPad *out);
/* port (#549): the device as the menus read it when it is a wheel (control_map_menu): 1, with bit 0 of *buttons accept, bit 1 back and *dx, *dy the hat. 0 for a pad, a stick or a
 * device that is not there: those are read through platform_joy_read as before. */
int platform_joy_menu(int device, uint32_t *buttons, int *dx, int *dy);
/* port: the controls page's wheel rotation sent to the wheel now (SDL's Logitech driver reads it only as it takes a wheel); nothing when it has not changed */
void platform_joy_wheel_range_apply(void);
/* The scancode the virtual key of action ACT_HORN, ACT_PAUSE, ACT_RACE_MENU or ACT_NITRO presses (P until set, Esc for the race menu, the hotkeys' own keys F1.. M; the
 * horn's is config.dat's, set when a race starts; the Nitro's is RACE_KEYS_PAD_NITRO, set then too); platform_key_down
 * answers true for it while a binding of the action is held. */
void platform_virtual_key(int action, int scancode);
bool platform_joy_virtual_down(int scancode);
/* 1 when the last input was a pad's button (a key or the mouse after it makes it 0): the hints that name a key name the pad's button instead */
int platform_last_input_pad(void);
void platform_joy_virtual_set(int device, uint32_t keys);   /* what platform_joy_read leaves: control_map's `keys` */
/* what platform_poll_events calls to read the open pads' keys again, so a binding let go is seen while nothing else
 * reads the pad (the pause's wait for its key) */
void platform_joy_virtual_refresher(void (*refresh)(void));

/* Force feedback on a joystick (the exe's IFORCE.DLL): haptic effects where
 * the device has them, else its rumble for the jolts, the buffeting and the
 * vibrations. open fails with neither, and then the rest do nothing. A jolt:
 * strength 0..100 from `direction` degrees for `ms`; the buffeting and the
 * vibrations (axis 0 x, 1 y: a, b strengths, c the rate in Hz) run until
 * cleared; the vector force (x, y in -100..100) holds until changed or
 * cleared. */
bool platform_forces_open(int device);
void platform_forces_close(void);
void platform_forces_jolt(int strength, int direction, int ms);
void platform_forces_buffeting(int level);
/* port (wheel_forces): a wheel's short back-and-forth shake (strength 0..100) that dies away in `ms` */
void platform_forces_knock(int strength, int ms);
void platform_forces_vibration(int axis, int a, int b, int c);
void platform_forces_vibration_clear(int axis);
void platform_forces_vector(int x, int y);
/* W5: true when the open force-feedback device is a wheel with haptic effects: it takes torque below, not the vector */
bool platform_forces_wheel(void);
/* W5: a wheel's steering torque (-100..100, the vector's sign) and its centring spring (0..100, 0 stops it) */
void platform_forces_torque(int torque, int centring);
/* a wheel's weight when slow: its own damper and friction, 0..100 each, scaled by the Weight row and the force strength; 0 0 stops them */
void platform_forces_weight(int damper, int friction);
/* W5b: a wheel's slip vibration: strength 0..100 (0 stops it) at `hz`, a periodic effect on the steering axis. road (W5c): 1 the road's texture (the Road row's strength), 0 a slip (the Tyre slip row's) */
void platform_forces_slip(int strength, int hz, int road);
void platform_forces_enable(bool on);
void platform_forces_clear(void);

uint32_t platform_ticks_ms(void);
/* The text on the system's clipboard (the light editor's copy of a node's line); false when there is none to set. */
bool platform_set_clipboard_text(const char *text);
/* port: the clipboard's text copied into out (n bytes with the end); its length, 0 when there is none or it is not text. Cut at n - 1. */
size_t platform_get_clipboard_text(char *out, size_t n);

/* Yields to the OS (and to the browser event loop on the web build). */
void platform_sleep_ms(uint32_t ms);

/* Worker threads for jobs that touch disjoint memory (the render bands). platform_cpu_count is the logical cores (1
 * where there are no threads: the web build). platform_parallel_for runs job(ctx, i) for i = 0 .. count - 1, each
 * once, on up to `threads` threads including the caller, and returns when all have finished (the caller sees their
 * writes). The order the indexes are claimed in is not defined. With one thread, one job, or no thread support it is
 * the plain loop on the caller. The job must not call back into the platform. */
int platform_cpu_count(void);
void platform_parallel_for(int count, void (*job)(void *ctx, int index), void *ctx, int threads);

/* port (render bands): the 8-bit frame through the palette into out (width x height XRGB, red in bits 16..23), the rows
 * split over up to `threads` threads (<= 1: the plain loop); the same words with any number. platform_present does it
 * with the threads platform_set_present_threads gave (the render bands' count, set by bands.c). */
void platform_palette_to_xrgb(const uint8_t *pixels, const PlatformColor palette[256], uint32_t *out, int width, int height,
                              int threads);

/* The same into rows `pitch` bytes apart (a locked texture's), pitch a multiple of 4 and at least width * 4. */
/* The same through three palettes by `mask` (a byte a pixel: 1 `world_palette`, 2 `half_palette`, 0 or other `palette`): what
 * platform_present_split shows. */
void platform_palette_to_xrgb_split_pitch(const uint8_t *pixels, const PlatformColor palette[256], const PlatformColor world_palette[256],
                                          const PlatformColor half_palette[256], const uint8_t *mask, void *out, int pitch, int width,
                                          int height, int threads);
void platform_palette_to_xrgb_pitch(const uint8_t *pixels, const PlatformColor palette[256], void *out, int pitch, int width,
                                    int height, int threads);

/* 1 (the default) presents through the texture's locked memory, 0 through the platform's own buffer and an upload (what a
 * capture, the web build and a failed lock use); for the tests, to compare the two. */
void platform_set_present_lock(int on);
void platform_set_present_threads(int threads);

#endif

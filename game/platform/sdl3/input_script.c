/* port: the scripted input of headless runs (TNFS_INPUT_SCRIPT, TNFS_INPUT_SETTLE) and the --verbose key and window watch.
 * Moved out of platform_sdl3.c; it drives the key queue, the text queue and the pointer through input_shared.h. */
#include "platform/platform.h"

#include "game/sys/key_latch.h"
#include "game/sys/port_log.h"
#include "platform/sdl3/input_script.h"
#include "platform/sdl3/input_shared.h"
#include "platform/sdl3/pad_keys.h"
#include "platform/sdl3/platform_sdl3_private.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* TNFS_INPUT_SCRIPT="ms:KEY,ms:MOUSE:x:y,...": scripted input for headless
 * runs. KEY (UP, DOWN, LEFT, RIGHT, ENTER, ESC, SPACE, a letter, a digit, F1..F12, CTRL, ALT, SHIFT, KP1,
 * PGUP, PGDN, HOME, END;
 * several at one ms are held together) is held for 100 ms
 * starting ms milliseconds after platform_init, and longer if the game has
 * not polled it yet (slow frame capture must not drop presses); MOUSE moves
 * the pointer; ms:CLICK:x:y moves it there and, from the next read on (so the move is taken first), holds the
 * left button 100 ms (x and y are the frame's: 640 x 480 headless, 854 x 480 in a window on a 16:9 display, where
 * Restomod follows the monitor's shape and centres the 4:3 menus);
 * ms:TEXT:abc types abc (ASCII). ENTER and ESC also reach the
 * typed-text queue, and the arrows, ENTER, ESC and SPACE the key queue (platform_next_key).
 * TNFS_INPUT_SETTLE=N: the events one after another, each ms after the last one is done (a key let go, a click
 * read, text queued), and a click or a mouse move only once no frame has been presented for N ms and the pointer
 * has been read all that time with no gap over SCRIPT_READ_GAP_MS (the menus present only on a change and poll
 * the pointer while they wait, so that is a screen waiting for its input, however slow the build runs; a load
 * presents nothing either, but reads no pointer) or, on a screen that never stills (a movie, a blinking
 * cursor), after SCRIPT_SETTLE_CAP_MS (TNFS_INPUT_SETTLE_CAP_MS=N makes it N ms, for a walk through many such screens). With TNFS_INPUT_KEYS_APART=1 a key the script has pressed before is pressed again only once the game has read it up (same cap): for a walk whose two presses
 * must be two on any machine. Not the default: other walks' second ENTER relies on arriving before the next screen is up.
 * TNFS_INPUT_CLICK_HOLD_MS=N holds a CLICK down N ms instead of 100: for a screen that reads the button once a frame, on frames longer than that.
 * TNFS_INPUT_KEY_HOLD_MS=N holds the script's last key down N ms instead of 100: a player who keeps Escape or Enter down through the fade of the screen it leaves.
 * ms:KEY:N holds that one key down N ms (N > 0), whichever step it is: for a walk that holds more than its last key.
 * ms:WAIT:text:secs (with TNFS_INPUT_SETTLE only): the script holds there, ms after the event before it, until the game logs a line
 * containing `text` (port_log_watch, armed when the event before the WAIT begins, so the mark that event's reaction logs counts; a line logged before it does not) -- the game's marks are the
 * "mark:..." lines (tools/link_loopback.sh) -- and goes on; if no such line comes in `secs` seconds the process says which step
 * it stopped at ("input script: step N: WAIT text timed out after S s") and exits with status 3.
 * ms:ELSE:KEY:secs (with TNFS_INPUT_SETTLE only), just before a WAIT: KEY is pressed only when that WAIT's line has not come `secs` seconds on; the line is watched from
 * the event before the ELSE. For a screen that takes one press or two (a race's first results screen): a second press sent anyway can arrive after the screen has changed.
 * ms:PAD:NAME (with TNFS_INPUT_SETTLE only; port, test harness): a gamepad's button pressed and let go, as a click is: NAME is A, B, X, Y, BACK, START,
 * LB, RB, UP, DOWN, LEFT or RIGHT (the D-pad's). The script's pad is an SDL virtual gamepad the game finds and opens as it would a real one, so the
 * press goes the whole way (the menus' keys, the bindings' virtual keys); it is attached at load when the script has a PAD, and is the only pad then
 * (a real one plugged in would be listed too).
 * ms:SHOT:name (with TNFS_INPUT_SETTLE only; port, test harness): once the screen is still, as a click waits for it, and N ms have passed
 * since the step before it was done (its reaction drawn), the frame on screen is
 * written as TNFS_SHOT_DIR/name.ppm and the log says "input script: shot name"; a name is 1..15 of a-z 0-9 _ - (no path). A shot that cannot
 * be written stops the run with status 3, as a WAIT that times out does.
 * ms:DROP:name (port, dep59 step 4b): the file TNFS_DROP_DIR/name dropped on the window, as a player drags one there (platform.h's
 * platform_dropped_file); a name is 1..31 of a-z 0-9 _ - . and does not start with a dot (no path).
 * ms:FULLSCREEN (with TNFS_INPUT_SETTLE only; port, test harness): the system's full screen chord (Alt+Enter; Cmd+Ctrl+F on macOS) as a key event, so
 * the toggle goes the whole way a player's does (platform_set_fullscreen_toggle). */
enum { SCRIPT_MAX = 256, SCRIPT_TEXT_MAX = 8192, SCRIPT_HOLD_MS = 100, SCRIPT_SETTLE_CAP_MS = 12000, SCRIPT_READ_GAP_MS = 250 };
typedef struct {
    uint32_t at_ms;
    int scancode;  /* set-1, 0 for mouse moves, -2 text, -3 clicks, -4 WAIT, -5 SHOT, -6 DROP, -8 PAD (x: SDL's gamepad button), -7 ELSE (x: the seconds, y: its key; the key's own event once pressed), -9 FULLSCREEN */
    int x, y;
    bool seen;     /* held until the game has read it at least once */
    bool queued;   /* text / editing code already pushed to the text queue */
    bool keyed;    /* pushed to the key queue, as a real press is */
    char text[32]; /* TEXT events; WAIT: the log line's text; SHOT, DROP: the name */
    uint32_t delay; /* TNFS_INPUT_SETTLE: ms after the event before it */
    bool placed;    /* CLICK: the pointer moved there, the press due on the next read */
    bool latched;   /* a key's press latched, as the event of a real one does */
    bool watched;   /* WAIT: its watch was armed already, when the event before it began (a reaction logged at once counts) */
    bool let_go;    /* a key: after its press was read and its hold was over, the game read it up */
    uint32_t hold_ms; /* a key written ms:KEY:hold_ms: down that long; 0 for the default hold */
} ScriptEvent;
static ScriptEvent script[SCRIPT_MAX];
static int script_count;
static uint32_t script_start_ms;
static uint32_t settle_ms, last_present_ms, script_last_ms;  /* TNFS_INPUT_SETTLE */
static uint32_t last_read_ms, reading_since_ms;               /* the pointer read with no gap since */
static int script_next;
static bool keys_apart;   /* TNFS_INPUT_KEYS_APART: a key pressed again only once read up */
/* the game reads the pad's buttons only where it polls its events: the polls counted, and the count at the pad's last press or let go */
static uint32_t pad_polls, pad_changed_polls;
enum { PAD_READ_POLLS = 2 };   /* polls after a change for the game to have read it through a whole frame */
static SDL_Joystick *script_pad;   /* the script's virtual gamepad (a PAD in the script), opened here to press its buttons */
static const void *hold_event;   /* the script's last key: TNFS_INPUT_KEY_HOLD_MS holds this one only */
static uint32_t key_hold_ms = SCRIPT_HOLD_MS;
static uint32_t settle_cap_ms = SCRIPT_SETTLE_CAP_MS;   /* TNFS_INPUT_SETTLE_CAP_MS: the longest wait for a still screen */
static uint32_t click_hold_ms = SCRIPT_HOLD_MS;   /* TNFS_INPUT_CLICK_HOLD_MS: how long a CLICK stays down */
static bool script_shots;   /* a SHOT in the script */

bool input_script_shots(void) { return script_shots; }

/* `item` a SHOT, "ms:SHOT:name", into `e`: 1 when it is one with a name of 1..15 of a-z 0-9 _ - */
static bool shot_item(const char *item, ScriptEvent *e)
{
    int at = -1;
    if (SDL_sscanf(item, "%u:SHOT:%n", &e->at_ms, &at) != 1 || at < 0) return false;
    const char *name = item + at;
    const size_t n = SDL_strlen(name);
    if (n == 0 || n > 15) return false;
    for (size_t i = 0; i < n; i++)
        if (!((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= '0' && name[i] <= '9') || name[i] == '_' || name[i] == '-')) return false;
    SDL_memcpy(e->text, name, n + 1);
    e->scancode = -5;
    return true;
}

static void script_sequence(void);
static int script_key(const char *name);

/* `item` an ELSE, "ms:ELSE:KEY:secs", into `e`: 1 when KEY is a key's name and secs is positive */
static bool else_item(const char *item, ScriptEvent *e)
{
    char name[16] = "";
    int secs = 0;
    if (SDL_sscanf(item, "%u:ELSE:%15[^:]:%d", &e->at_ms, name, &secs) != 3 || secs <= 0 || (e->y = script_key(name)) <= 0) return false;
    e->x = secs;
    e->scancode = -7;
    return true;
}

/* `item` a DROP, "ms:DROP:name", into `e`: 1 when it is one with a name of 1..31 of a-z 0-9 _ - . not starting with a dot */
static bool drop_item(const char *item, ScriptEvent *e)
{
    int at = -1;
    if (SDL_sscanf(item, "%u:DROP:%n", &e->at_ms, &at) != 1 || at < 0) return false;
    const char *name = item + at;
    const size_t n = SDL_strlen(name);
    if (n == 0 || n >= sizeof e->text || name[0] == '.') return false;
    for (size_t i = 0; i < n; i++)
        if (!((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= '0' && name[i] <= '9') || name[i] == '_' || name[i] == '-' || name[i] == '.'))
            return false;
    SDL_memcpy(e->text, name, n + 1);
    e->scancode = -6;
    return true;
}

void input_script_apply_drops(void)
{
    script_sequence();
    const uint32_t now = (uint32_t)SDL_GetTicks() - script_start_ms;
    const char *const dir = SDL_getenv("TNFS_DROP_DIR");
    for (int i = 0; i < script_count; i++) {
        ScriptEvent *e = &script[i];
        if (e->scancode != -6 || e->queued || now < e->at_ms) continue;
        e->queued = true;
        char path[1100];
        if (dir == NULL || SDL_snprintf(path, sizeof path, "%s/%s", dir, e->text) >= (int)sizeof path) {
            port_log("input script: step %d: DROP %s: no TNFS_DROP_DIR, or too long a path\n", i + 1, e->text);
            continue;
        }
        port_log("input script: drop %s\n", e->text);
        sdl3_drop_push(path);
    }
}

/* a SHOT armed: the frame on screen written as TNFS_SHOT_DIR/<name>.ppm, or the run stopped */
static void shot_take(ScriptEvent *e, int step)
{
    const char *dir = SDL_getenv("TNFS_SHOT_DIR");
    char path[1024];
    if (dir != NULL && SDL_snprintf(path, sizeof path, "%s/%s.ppm", dir, e->text) < (int)sizeof path && sdl3_write_frame(path)) {
        port_log("input script: shot %s\n", e->text);
        e->seen = true;
        return;
    }
    port_log("input script: step %d: SHOT %s not written (TNFS_SHOT_DIR %s)\n", step, e->text, dir != NULL ? dir : "unset");
    fprintf(stderr, "input script: step %d: SHOT %s not written (TNFS_SHOT_DIR %s)\n", step, e->text, dir != NULL ? dir : "unset");
    exit(3);
}

/* port (--verbose): the window's focus and visibility changes, to see what releases a held key (SDL lets every key go when the window loses the focus) */
void input_script_log_window_event(Uint32 type)
{
    const char *name = type == SDL_EVENT_WINDOW_FOCUS_GAINED ? "focus gained" : type == SDL_EVENT_WINDOW_FOCUS_LOST ? "focus lost"
        : type == SDL_EVENT_WINDOW_OCCLUDED ? "occluded" : type == SDL_EVENT_WINDOW_HIDDEN ? "hidden"
        : type == SDL_EVENT_WINDOW_MINIMIZED ? "minimized" : type == SDL_EVENT_WINDOW_RESTORED ? "restored"
        : type == SDL_EVENT_WINDOW_EXPOSED ? "exposed" : NULL;
    if (name != NULL) port_log("platform: window %s at %llu ms\n", name, (unsigned long long)SDL_GetTicks());
}

/* port (--verbose): the arrows and the race's letter keys as the events say they are held, against SDL's keyboard state, to catch a held key the
 * state reads up (a missed key up, a focus lost, a stalled queue): each disagreement is logged with the time, and each press and release
 * with TNFS_VERBOSE only (they would fill a player's log) */
static const SDL_Scancode WATCHED[] = { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_A, SDL_SCANCODE_Z };
enum { WATCHED_COUNT = sizeof WATCHED / sizeof WATCHED[0] };
static bool watched_held[WATCHED_COUNT], watched_disagree[WATCHED_COUNT];

void input_script_watch_key_event(const SDL_Event *event)
{
    if (event->type != SDL_EVENT_KEY_DOWN && event->type != SDL_EVENT_KEY_UP) return;
    for (int k = 0; k < WATCHED_COUNT; k++) {
        if (event->key.scancode != WATCHED[k]) continue;
        if (event->type == SDL_EVENT_KEY_DOWN && event->key.repeat) return;
        watched_held[k] = event->type == SDL_EVENT_KEY_DOWN;
        port_log_detail("platform: key %s %s at %llu ms\n", SDL_GetScancodeName(WATCHED[k]), watched_held[k] ? "down" : "up", (unsigned long long)SDL_GetTicks());
    }
}

void input_script_watch_check(void)
{
    const bool *state = SDL_GetKeyboardState(NULL);
    for (int k = 0; k < WATCHED_COUNT; k++) {
        const bool disagree = watched_held[k] != state[WATCHED[k]];
        if (disagree != watched_disagree[k])
            port_log("platform: key %s: the events say %s, the state says %s (%s) at %llu ms\n", SDL_GetScancodeName(WATCHED[k]),
                     watched_held[k] ? "held" : "up", state[WATCHED[k]] ? "held" : "up", disagree ? "now they disagree" : "agree again", (unsigned long long)SDL_GetTicks());
        watched_disagree[k] = disagree;
    }
}

void input_script_apply_keys(void)
{
    static const struct { int scancode; PlatformKey key; } KEYS[] = {
        { 0x4B, PLATFORM_KEY_LEFT }, { 0x4D, PLATFORM_KEY_RIGHT }, { 0x48, PLATFORM_KEY_UP }, { 0x50, PLATFORM_KEY_DOWN },
        { 0x1C, PLATFORM_KEY_ENTER }, { 0x01, PLATFORM_KEY_ESCAPE }, { 0x39, PLATFORM_KEY_SPACE }
    };
    const uint32_t now = (uint32_t)SDL_GetTicks() - script_start_ms;
    for (int i = 0; i < script_count; i++) {
        ScriptEvent *e = &script[i];
        if (e->keyed || now < e->at_ms) continue;
        for (size_t k = 0; k < sizeof KEYS / sizeof KEYS[0]; k++)
            if (KEYS[k].scancode == e->scancode) sdl3_key_push(KEYS[k].key);
        e->keyed = true;
    }
}

static int script_key(const char *name)
{
    /* port: the page keys, so a page walk can be scripted by keyboard: PGUP and PGDN are the set-1 scancodes the
     * BIOS codes 0x4900 and 0x5100 are read from (page_keys.c), and HOME and END the ones the exe's own key names
     * use (key_capture.c). END is the code KP1 already had: the port's set-1 codes carry no extended prefix, so the
     * keypad's 1 and End are one code here. */
    static const struct { const char *name; int scancode; } KEYS[] = {
        { "UP", 0x48 }, { "DOWN", 0x50 }, { "LEFT", 0x4B }, { "RIGHT", 0x4D },
        { "ENTER", 0x1C }, { "ESC", 0x01 }, { "SPACE", 0x39 },
        { "F1", 0x3B }, { "F2", 0x3C }, { "F3", 0x3D }, { "F4", 0x3E }, { "F5", 0x3F }, { "F6", 0x40 },
        { "F7", 0x41 }, { "F8", 0x42 }, { "F9", 0x43 }, { "F10", 0x44 }, { "F11", 0x57 }, { "F12", 0x58 },
        { "CTRL", 0x1D }, { "ALT", 0x38 }, { "SHIFT", 0x2A },
        { "KP1", 0x4F },
        { "PGUP", 0x49 }, { "PGDN", 0x51 }, { "HOME", 0x47 }, { "END", 0x4F },
    };
    /* the letters' set-1 scancodes, A..Z */
    static const uint8_t LETTERS[26] = { 0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                                         0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C };
    for (size_t i = 0; i < sizeof KEYS / sizeof KEYS[0]; i++) {
        if (SDL_strcmp(name, KEYS[i].name) == 0) return KEYS[i].scancode;
    }
    if (name[0] >= 'A' && name[0] <= 'Z' && name[1] == '\0') return LETTERS[name[0] - 'A'];
    if (name[0] >= '1' && name[0] <= '9' && name[1] == '\0') return 0x02 + (name[0] - '1');  /* the digits' row */
    if (name[0] == '0' && name[1] == '\0') return 0x0B;
    return -1;
}

/* `item` a PAD, "ms:PAD:NAME", into `e`: 1 when NAME is one of the buttons */
static bool pad_item(const char *item, ScriptEvent *e)
{
    static const struct { const char *name; int button; } BUTTONS[] = {
        { "A", SDL_GAMEPAD_BUTTON_SOUTH }, { "B", SDL_GAMEPAD_BUTTON_EAST }, { "X", SDL_GAMEPAD_BUTTON_WEST }, { "Y", SDL_GAMEPAD_BUTTON_NORTH },
        { "BACK", SDL_GAMEPAD_BUTTON_BACK }, { "START", SDL_GAMEPAD_BUTTON_START }, { "LB", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER },
        { "RB", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER }, { "UP", SDL_GAMEPAD_BUTTON_DPAD_UP }, { "DOWN", SDL_GAMEPAD_BUTTON_DPAD_DOWN },
        { "LEFT", SDL_GAMEPAD_BUTTON_DPAD_LEFT }, { "RIGHT", SDL_GAMEPAD_BUTTON_DPAD_RIGHT } };
    char name[16] = "";
    if (SDL_sscanf(item, "%u:PAD:%15s", &e->at_ms, name) != 2) return false;
    for (size_t i = 0; i < sizeof BUTTONS / sizeof BUTTONS[0]; i++)
        if (SDL_strcmp(name, BUTTONS[i].name) == 0) return e->x = BUTTONS[i].button, e->scancode = -8, true;
    return false;
}

/* the script's pad: attached (a standard gamepad) and opened, once. The joystick subsystem is counted, so the game's own start of it after this one is fine */
static void pad_attach(void)
{
    if (script_pad != NULL) return;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    d.name = "Script Pad";
    d.vendor_id = 0x5444;
    d.product_id = 0x0001;
    SDL_JoystickID id = 0;
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD) || (id = SDL_AttachVirtualJoystick(&d)) == 0 || (script_pad = SDL_OpenJoystick(id)) == NULL) {
        port_log("platform: the script's pad could not be made: %s\n", SDL_GetError());
        fprintf(stderr, "platform: the script's pad could not be made: %s\n", SDL_GetError());
        exit(3);
    }
    port_log("input script: pad attached\n");
}

void input_script_note_poll(void) { pad_polls++; }

/* the PADs due: the button down from the event's turn and up after the hold, as a CLICK is, and not before the game has read it */
static void pad_apply(uint32_t now)
{
    for (int i = 0; i < script_count; i++) {
        ScriptEvent *e = &script[i];
        if (e->scancode != -8 || e->at_ms == UINT32_MAX || e->seen || script_pad == NULL) continue;
        /* SDL_GetJoystickButton is the state as of the last event pump: a button is pressed again only once its release was pumped, and let go only once its press
         * was; a slow frame asks the script several times with no pump between, and the two would cancel out */
        const bool read = pad_polls - pad_changed_polls >= PAD_READ_POLLS;   /* the last change */
        if (!e->queued && now >= e->at_ms && read && !SDL_GetJoystickButton(script_pad, e->x)) {
            SDL_SetJoystickVirtualButton(script_pad, e->x, true);
            e->queued = true, e->at_ms = now, pad_changed_polls = pad_polls;
        } else if (e->queued && now >= e->at_ms + click_hold_ms && read && SDL_GetJoystickButton(script_pad, e->x)) {
            SDL_SetJoystickVirtualButton(script_pad, e->x, false);
            e->seen = true, pad_changed_polls = pad_polls;
        }
    }
}

/* the full screen chord's press, as the system sends it: the event loop takes it as a player's */
static void fullscreen_push(ScriptEvent *e)
{
    if (SDL_strcmp(e->text, "CLOSE") == 0) {   /* ms:CLOSE: the window's close button (or Cmd-Q), as the system sends it */
        SDL_Event quit;
        SDL_zero(quit);
        quit.type = SDL_EVENT_QUIT;
        if (!SDL_PushEvent(&quit)) port_log("platform: the script's window close could not be sent: %s\n", SDL_GetError());
        e->seen = true;
        return;
    }
    SDL_Event key;
    SDL_zero(key);   /* the whole union: { 0 } leaves the other members' bytes as they were (GCC) */
    key.type = SDL_EVENT_KEY_DOWN, key.key.down = true;
#if defined(__APPLE__)
    key.key.scancode = SDL_SCANCODE_F, key.key.mod = SDL_KMOD_LGUI | SDL_KMOD_LCTRL;
#else
    key.key.scancode = SDL_SCANCODE_RETURN, key.key.mod = SDL_KMOD_LALT;
#endif
    if (!SDL_PushEvent(&key)) port_log("platform: the script's full screen key could not be sent: %s\n", SDL_GetError());
    e->seen = true;
}

void input_script_load(void)
{
    const char *text = SDL_getenv("TNFS_INPUT_SCRIPT");
    static char buf[SCRIPT_TEXT_MAX];
    if (text == NULL) return;
    /* port: a script past the limits says so as a bad item (the walks fail on one): its tail used to be dropped without a word, a closing WAIT with it */
    if (SDL_strlcpy(buf, text, sizeof buf) >= sizeof buf)
        port_log("platform: bad TNFS_INPUT_SCRIPT item: the script is longer than %d bytes\n", SCRIPT_TEXT_MAX);
    char *save = NULL;
    for (char *item = SDL_strtok_r(buf, ",", &save); item != NULL; item = SDL_strtok_r(NULL, ",", &save)) {
        if (script_count == SCRIPT_MAX) {
            port_log("platform: bad TNFS_INPUT_SCRIPT item '%s': the script has more than %d steps\n", item, SCRIPT_MAX);
            break;
        }
        ScriptEvent e = { 0, 0, 0, 0, false, false, false, "", 0, false, false, false, false, 0 };
        char name[16] = "";
        const char *wait = SDL_strstr(item, ":WAIT:");
        const char *last = wait != NULL ? SDL_strrchr(item, ':') : NULL;   /* WAIT: ms:WAIT:text:secs, the text may hold colons */
        if (wait != NULL && last > wait + 6 && last - (wait + 6) < (int)sizeof e.text && SDL_sscanf(item, "%u:", &e.at_ms) == 1 &&
            SDL_sscanf(last + 1, "%d", &e.x) == 1 && e.x > 0) {   /* x: the seconds */
            SDL_memcpy(e.text, wait + 6, (size_t)(last - (wait + 6)));
            e.scancode = -4;
            script[script_count++] = e;
        } else if (else_item(item, &e)) {
            script[script_count++] = e;
        } else if (drop_item(item, &e)) {
            script[script_count++] = e;
        } else if (pad_item(item, &e)) {
            script[script_count++] = e;
        } else if (shot_item(item, &e)) {
            script_shots = true;
            script[script_count++] = e;
        } else if (SDL_sscanf(item, "%u:%15s", &e.at_ms, name) == 2 && (SDL_strcmp(name, "FULLSCREEN") == 0 || SDL_strcmp(name, "CLOSE") == 0)) {
            e.scancode = -9;
            if (name[0] == 'C') SDL_strlcpy(e.text, "CLOSE", sizeof e.text);
            script[script_count++] = e;
        } else if (SDL_sscanf(item, "%u:MOUSE:%d:%d", &e.at_ms, &e.x, &e.y) == 3) {
            script[script_count++] = e;
        } else if (SDL_sscanf(item, "%u:CLICK:%d:%d", &e.at_ms, &e.x, &e.y) == 3) {
            e.scancode = -3;
            script[script_count++] = e;
        } else if (SDL_sscanf(item, "%u:TEXT:%15s", &e.at_ms, e.text) == 2) {
            e.scancode = -2;
            script[script_count++] = e;
        } else if (SDL_sscanf(item, "%u:%15[^:]:%u", &e.at_ms, name, &e.hold_ms) == 3 && e.hold_ms > 0 && (e.scancode = script_key(name)) > 0) {
            script[script_count++] = e;   /* ms:KEY:hold_ms, a key held down hold_ms */
        } else if (SDL_sscanf(item, "%u:%15s", &e.at_ms, name) == 2 && (e.scancode = script_key(name)) > 0) {
            script[script_count++] = e;
        } else {
            port_log("platform: bad TNFS_INPUT_SCRIPT item '%s'\n", item);
        }
    }
    for (int i = 0; i < script_count; i++)
        if (script[i].scancode == -8) pad_attach();
    script_start_ms = (uint32_t)SDL_GetTicks();
    const char *apart = SDL_getenv("TNFS_INPUT_KEYS_APART");
    keys_apart = apart != NULL && SDL_atoi(apart) != 0;
    const char *hold = SDL_getenv("TNFS_INPUT_CLICK_HOLD_MS");
    click_hold_ms = hold != NULL && SDL_atoi(hold) > 0 ? (uint32_t)SDL_atoi(hold) : SCRIPT_HOLD_MS;
    const char *key_hold = SDL_getenv("TNFS_INPUT_KEY_HOLD_MS");
    key_hold_ms = key_hold != NULL && SDL_atoi(key_hold) > 0 ? (uint32_t)SDL_atoi(key_hold) : SCRIPT_HOLD_MS;
    for (int i = 0; i < script_count; i++)
        if (script[i].scancode > 0) hold_event = &script[i];
    const char *cap = SDL_getenv("TNFS_INPUT_SETTLE_CAP_MS");
    settle_cap_ms = cap != NULL && SDL_atoi(cap) > 0 ? (uint32_t)SDL_atoi(cap) : SCRIPT_SETTLE_CAP_MS;
    const char *settle = SDL_getenv("TNFS_INPUT_SETTLE");
    settle_ms = settle != NULL ? (uint32_t)SDL_atoi(settle) : 0;
    if (settle_ms == 0) {
        for (int i = 0; i < script_count; i++)
            if (script[i].scancode == -4 || script[i].scancode == -5 || script[i].scancode == -7 || script[i].scancode == -8 || script[i].scancode == -9)
                port_log("platform: %s %s in TNFS_INPUT_SCRIPT needs TNFS_INPUT_SETTLE; it does nothing\n",
                         script[i].scancode == -4 ? "WAIT" : script[i].scancode == -5 ? "SHOT" : script[i].scancode == -8 ? "PAD" : script[i].scancode == -9 ? "FULLSCREEN" : "ELSE", script[i].text);
        return;
    }
    for (int i = 0; i < script_count; i++) script[i].delay = script[i].at_ms, script[i].at_ms = UINT32_MAX;
}

static uint32_t hold_of(const ScriptEvent *e)
{
    if (e->hold_ms > 0) return e->hold_ms;
    return e == hold_event ? key_hold_ms : SCRIPT_HOLD_MS;
}

static bool script_done(const ScriptEvent *e, uint32_t now)
{
    if (e->scancode == -1) return true;                       /* a mouse move, consumed */
    if (e->scancode == -4) return port_log_watch_hit() != 0;  /* WAIT: the game logged its line */
    if (e->scancode == -5) return e->seen;                    /* SHOT: written */
    if (e->scancode == -6) return e->queued;                  /* DROP: queued */
    if (e->scancode == -7) return port_log_watch_hit() != 0;  /* ELSE not needed: the WAIT's line came */
    if (e->scancode == -8) return e->seen;                    /* PAD: let go */
    if (e->scancode == -9) return e->seen;                    /* FULLSCREEN: its key sent */
    if (e->scancode == -3 || e->scancode == -2) return e->seen || (e->scancode == -2 && e->queued);
    return now >= e->at_ms + hold_of(e) && (e->seen || e->keyed || e->queued);
}

/* the last press of script[at]'s key has not been read up by the game yet. Armed now, the two would be one long press to a screen that acts on the change: the latch
 * keeps a press down for 3 pumps, longer than the script's gap on a slow frame (car_card_menus_steps lost its second DOWN on a loaded runner) */
static bool same_key_still_down(int at)
{
    if (!keys_apart || script[at].scancode <= 0) return false;
    for (int i = at - 1; i >= 0; i--)
        if (script[i].scancode == script[at].scancode) return !script[i].let_go;
    return false;
}

void input_script_key_read_up(int scancode)
{
    const uint32_t now = (uint32_t)SDL_GetTicks() - script_start_ms;
    for (int i = 0; i < script_count; i++) {
        ScriptEvent *e = &script[i];
        if (e->scancode == scancode && e->seen && now >= e->at_ms + hold_of(e)) e->let_go = true;
    }
}

/* TNFS_INPUT_SETTLE: the next event armed (its at_ms now) once the one before is done and, for the pointer's, the
 * screen has been still for settle_ms */
static void script_sequence(void)
{
    if (settle_ms == 0) return;
    const uint32_t now = (uint32_t)SDL_GetTicks() - script_start_ms;
    pad_apply(now);
    while (script_next < script_count) {
        ScriptEvent *e = &script[script_next];
        if (e->at_ms != UINT32_MAX) {
            if (!script_done(e, now)) {
                if (e->scancode == -7 && now - e->at_ms >= (uint32_t)e->x * 1000u) {   /* the line has not come: the key, from now on an event like any other */
                    port_log("input script: step %d: key pressed again after %d s\n", script_next + 1, e->x);
                    e->scancode = e->y, e->at_ms = now;
                }
                if (e->scancode == -4 && now - e->at_ms > (uint32_t)e->x * 1000u) {   /* the step the script stopped at, named */
                    port_log("input script: step %d: WAIT %s timed out after %d s\n", script_next + 1, e->text, e->x);
                    if (!port_log_verbose()) fprintf(stderr, "input script: step %d: WAIT %s timed out after %d s\n", script_next + 1, e->text, e->x);
                    exit(3);
                }
                return;
            }
            if (e->scancode == -4) port_log("input script: step %d: %s came\n", script_next + 1, e->text);
            script_next++, script_last_ms = now;
            continue;
        }
        const bool pointer = e->scancode == 0 || e->scancode == -3 || e->scancode == -5 || e->scancode == -8;   /* a SHOT and a PAD wait for the still screen too */
        const uint32_t due = script_last_ms + e->delay;
        /* a SHOT also gives the step before it settle_ms to show: a move or a key whose frame is not presented yet leaves the screen "still" */
        const bool still = now - last_present_ms >= settle_ms && now - reading_since_ms >= settle_ms &&
                           (e->scancode != -5 || now - script_last_ms >= settle_ms);
        /* a key no screen reads by its state (the key queue's screens) waits the cap and goes */
        if (now < due || (((pointer && !still) || same_key_still_down(script_next)) && now < due + settle_cap_ms)) return;
        e->at_ms = now;
        if (e->scancode == -5) shot_take(e, script_next + 1);
        if (e->scancode == -9) fullscreen_push(e);
        if (e->scancode == -4) {   /* WAIT: from now on (its own line first: it holds the text it waits for) */
            if (e->watched) port_log("input script: step %d: waiting (its watch armed with the event before)\n", script_next + 1);   /* no text: this line must not be the line the watch is for */
            else port_log("input script: step %d: waiting for %s\n", script_next + 1, e->text), port_log_watch(e->text);
        } else if (script_next + 2 < script_count && script[script_next + 1].scancode == -7 && script[script_next + 2].scancode == -4) {
            port_log_watch(script[script_next + 2].text);   /* ELSE then WAIT: the line is watched from the event before them */
            script[script_next + 2].watched = true;
        } else if (script_next + 1 < script_count && script[script_next + 1].scancode == -4 && !script[script_next + 1].watched) {   /* (an ELSE leaves its WAIT's watch as it is) */
            /* the event before a WAIT begins: the watch is armed now, not when the WAIT's turn comes, since the screen this event opens logs its mark in
             * the frame that reads it, before the script gets to the next step (a line logged between the event and the WAIT counts) */
            port_log_watch(script[script_next + 1].text);
            script[script_next + 1].watched = true;
        }
        return;
    }
    static bool ended;   /* port (test harness): every event taken, once; tools/menu_walk.sh waits for it before its picture */
    if (script_count > 0 && !ended) ended = true, port_log("input script: done (%d steps)\n", script_count);
}

bool input_script_key_down(int scancode)
{
    script_sequence();
    input_script_latch_presses();   /* the press is latched as its event is pumped, before the read that sees it */
    const uint32_t now = (uint32_t)SDL_GetTicks() - script_start_ms;
    for (int i = 0; i < script_count; i++) {
        ScriptEvent *e = &script[i];
        if (e->scancode == scancode && now >= e->at_ms && (!e->seen || now < e->at_ms + hold_of(e))) {
            e->seen = true;
            return true;
        }
    }
    return false;
}

void input_script_apply_text(void)
{
    script_sequence();
    const uint32_t now = (uint32_t)SDL_GetTicks() - script_start_ms;
    for (int i = 0; i < script_count; i++) {
        ScriptEvent *e = &script[i];
        if (e->queued || e->scancode == -3 || e->scancode == -6 || e->scancode == -7 || e->scancode == -8 || now < e->at_ms) continue;   /* a DROP is input_script_apply_drops's; an ELSE is a key only once pressed */
        if (e->scancode == -2) sdl3_text_push_utf8(e->text);
        if (e->scancode == 0x1C) sdl3_text_push(PLATFORM_TEXT_ENTER);
        if (e->scancode == 0x01) sdl3_text_push(PLATFORM_TEXT_ESCAPE);
        e->queued = true;
    }
}

void input_script_apply_mouse(void)
{
    const uint32_t now = (uint32_t)SDL_GetTicks() - script_start_ms;
    if (now - last_read_ms > SCRIPT_READ_GAP_MS) reading_since_ms = now;
    last_read_ms = now;
    script_sequence();
    for (int i = 0; i < script_count; i++) {
        if (script[i].scancode == 0 && now >= script[i].at_ms) {
            sdl3_mouse_place((float)script[i].x, (float)script[i].y);
            script[i].scancode = -1;  /* consumed */
        }
        if (script[i].scancode == -3 && now >= script[i].at_ms && !script[i].queued && !script[i].placed) {
            sdl3_mouse_place((float)script[i].x, (float)script[i].y);  /* moved first: a game reading the button before the move would press where its pointer was */
            script[i].placed = true;
        } else if (script[i].scancode == -3 && script[i].placed && !script[i].queued) {  /* pressed */
            sdl3_mouse_buttons(PLATFORM_MOUSE_LEFT, 0);
            script[i].queued = true;
            script[i].at_ms = now;  /* held from the press */
        } else if (script[i].scancode == -3 && script[i].queued && !script[i].seen &&
                   now >= script[i].at_ms + click_hold_ms) {  /* released */
            sdl3_mouse_buttons(0, PLATFORM_MOUSE_LEFT);
            script[i].seen = true;
        }
    }
}

/* a scripted key press latches as a real one does (its KEY_DOWN event), so the script walks the same paths a finger does */
void input_script_latch_presses(void)
{
    const uint32_t now = (uint32_t)SDL_GetTicks() - script_start_ms;
    for (int i = 0; i < script_count; i++) {
        ScriptEvent *e = &script[i];
        if (e->latched || e->scancode <= 0 || now < e->at_ms) continue;
        const SDL_Scancode sc = sdl3_from_set1(e->scancode);
        if (sc != SDL_SCANCODE_UNKNOWN) key_latch_press((int)sc);
        e->latched = true;
    }
}

bool input_script_active(void) { return script_count > 0; }

void input_script_watch_reset(void) { memset(watched_held, 0, sizeof watched_held); }

/* a frame went to the display: the settle clock restarts */
void input_script_note_present(void) { last_present_ms = (uint32_t)SDL_GetTicks() - script_start_ms; }

int platform_script_key(const char *name) { return script_key(name); }

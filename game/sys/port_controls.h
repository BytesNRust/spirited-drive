/* port: what the gamepad's or wheel's buttons and axes do in the race (controls.cfg), kept apart from config.dat's
 * keys. The race itself is unchanged: control_map.h turns these bindings into the virtual joystick the original reads.
 *
 * The actions (settled from the binary, 00438f00 and the key readers, not asked): the original's input word has a
 * horn (0x4000: car +0x4ba, sounded on channel 14 by 0047217c) and a handbrake (0x8000: car +0x3f5) and no look-back;
 * the pad's buttons bits are 0 gear up, 1 gear down, 2 camera (the "hold" key of race_keys.c, the controls screen's
 * CAMERA), 3 handbrake. The horn, the pause (P) and the view (F1) are keys: a binding presses them as a virtual key.
 * Not offered: F2..F9, the cheats and the camera numpad. */
#ifndef TNFS_PORT_CONTROLS_H
#define TNFS_PORT_CONTROLS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    ACT_STEER,                          /* a whole axis (a controls.cfg of before; loaded as the halves of the next two, no row of its own) */
    ACT_STEER_LEFT, ACT_STEER_RIGHT,    /* buttons (the full lock) or the halves of a stick (in proportion): the virtual stick's x */
    ACT_GAS, ACT_BRAKE,                 /* pedals: the virtual axes 2 and 3 */
    ACT_GEAR_UP, ACT_GEAR_DOWN,         /* buttons bits 0 and 1 */
    ACT_CAMERA,                         /* bit 2 (PAD_HOLD, X today) */
    ACT_HANDBRAKE,                      /* bit 3 (Y today) */
    ACT_HORN, ACT_PAUSE,               /* virtual keys: the horn's key from config.dat, P */
    ACT_RACE_MENU,                      /* virtual key: Esc (set-1 0x01), the race menu; in a pause it ends the pause, as the key does */
    ACT_NITRO,                          /* virtual key: RACE_KEYS_PAD_NITRO, the NITRO cheat's start (start_keys.h) */
    ACT_LOOK_BACK,                      /* virtual key: RACE_KEYS_PAD_LOOK_BACK, held to turn the 360 camera about (port_follow_camera only) */
    /* the race's own hotkeys as pad actions (pad-only play): each presses the key it is named for, has no default button and is bound on the hotkeys page of Controls setup */
    ACT_MIRROR,                         /* virtual key F1 (0x3b): the rear-view mirror (Restomod) */
    ACT_RADAR,                          /* F2 (0x3c): the police radar (Restomod) */
    ACT_VIEW_DISTANCE,                  /* F3 (0x3d) */
    ACT_SOUND,                          /* F5 (0x3f): sound on and off */
    ACT_MARKERS,                        /* F6 (0x40): the rival car markers */
    ACT_HUD,                            /* F7 (0x41): the HUD cycle (Restomod), the top row on and off elsewhere */
    ACT_TOP_ROW,                        /* F8 (0x42): the top row's layout */
    ACT_REPLAY,                         /* F9 (0x43): the replay of this race */
    ACT_STATS,                          /* F12 (0x58): the 3D render stats (Restomod) */
    ACT_DASH_MAP,                       /* M (0x32): the dash map */
    ACT_NEXT_CAR, ACT_PREV_CAR,         /* the next and the previous car's view, as Alt + Ctrl + n (RACE_KEYS_PAD_NEXT_CAR, _PREV_CAR) */
    ACT_TACH,                           /* T (0x14): the rev counter of the external views (Restomod) */
    ACT_MENU_ACCEPT, ACT_MENU_BACK,     /* a wheel's menus only (control_map_menu): accept and back; a pad and a keyboard have their own */
    ACT_COUNT
} PortAction;

/* The keyboard's driving keys, in the order of the race's key codes (input_setup.h: codes[0..7], and the hold key, the
 * camera's, last). A key is a set-1 scancode (platform_key_down's). */
typedef enum {
    PKEY_LEFT, PKEY_RIGHT, PKEY_GAS, PKEY_BRAKE, PKEY_GEAR_UP, PKEY_GEAR_DOWN, PKEY_HANDBRAKE, PKEY_HORN, PKEY_CAMERA,
    PKEY_RACE_COUNT,   /* the keys above are the race's key codes (input_setup.h); config.dat has a word for each */
    PKEY_NITRO = PKEY_RACE_COUNT,       /* the port's own: the NITRO cheat's start (start_keys.h), N until it is the player's */
    PKEY_LOOK_BACK,                     /* the port's own: the 360 camera's look back, B until it is the player's. Last, so hiding its row leaves no gap */
    PKEY_COUNT
} PortKey;

typedef enum { SRC_NONE, SRC_BUTTON, SRC_AXIS_POS, SRC_AXIS_NEG, SRC_AXIS_FULL, SRC_HAT } SourceKind;

/* index: the button, axis or hat; rest: an axis's value when untouched (-32768..32767), a hat's direction mask (SDL's
 * up 1, right 2, down 4, left 8); invert: the axis the other way */
enum { FFB_GAIN_MAX = 200 };   /* the wheel's force feedback gain, in %: 100 is the effect as the game makes it, past it is a lift for weak wheels (see control_map_force) */
typedef struct { SourceKind kind; int index; int rest; int invert; } ControlSource;

enum { PAD_GUID_SIZE = 33, PAD_NAME_SIZE = 80 };

/* how the stick's or wheel's steering reaches the car; Auto is Linear for a wheel and Original for a gamepad (control_map.h) */
enum { CURVE_AUTO, CURVE_LINEAR, CURVE_ORIGINAL, CURVE_SOFT, CURVE_VERY_SOFT, CURVE_COUNT };
enum { LINEAR_AT = 100, SOFT_AT = 180, VERY_SOFT_AT = 250 };   /* the named curves' linearity (steer_curve.h) */

/* a pedal's own tuning (a wheel's pedal axis, a pad's trigger), as shares of its travel; a zero-initialised one is the identity (the whole travel as it came) */
enum { PEDAL_GAS, PEDAL_BRAKE, PEDAL_COUNT };
/* #549: the player's word on the device, over SDL's */
enum { DEVICE_AUTO, DEVICE_WHEEL, DEVICE_GAMEPAD, DEVICE_TYPES };
enum { WHEEL_ROTATION_MIN = 180, WHEEL_ROTATION_MAX = 900, WHEEL_ROTATION_DEFAULT = 360, WHEEL_ROTATION_STEP = 10 };   /* a wheel's turn from lock to lock, in degrees (W4) */
enum { CONTROLS_END_OVER_DEAD = 10 };   /* an end stop is at least this far above its dead zone */
typedef struct {
    int deadzone;    /* 0..50 %: the start of the travel that does nothing (Modern only); 0 */
    int endstop;     /* 50..100 %: the share of the travel that is the full push ; 100 (0 counts as 100) */
    int linearity;   /* 100..300: the share raised to linearity / 100 ; 100 (0 counts as 100) */
    int invert;      /* 0 or 1: a raw wheel pedal's axis the other way, whatever the curve (a device fact); a bound pedal counts from its binding's rest and ignores it; 0 */
} PedalTune;

typedef struct {
    ControlSource bind[ACT_COUNT][2];   /* up to two sources an action (a stick and the d-pad) */
    int deadzone;                        /* 0..50 %; 0 */
    int sensitivity;                     /* 50..200 %; 100 */
    int curve;                           /* CURVE_AUTO (0), CURVE_LINEAR, CURVE_ORIGINAL (as it came, onto the car's own curve), CURVE_SOFT or CURVE_VERY_SOFT */
    int speedsteer;                      /* 0..100 %: the steering counts for this much less at the reference speed (control_map_set_speed); 0, off */
    int endstop;                         /* 50..100 %: the part of the steering's travel (after the dead zone) that is the full steer; 100 (0 as zero-initialised counts as 100) */
    int wheel_rotation;                  /* 180..900 degrees: the turn from lock to lock that is the full steer (0 counts as 360); 360. On a stick, under 360 is that share of its travel */
    int device_type;                     /* DeviceType: what the device in use is taken to be; DEVICE_AUTO, what SDL says */
    int ffb_strength;                    /* 0..200 %; 30: a wheel's force (past 100 lifts a weak wheel, softly pressed at the top: control_map_force) */
    int ffb_min;                         /* 0..20 %: the least a wheel's force is, when it is not nothing (a gear wheel does not move under less); 0 */
    int rumble_strength;                 /* 0..200 %; 100: a pad's rumble (a file without it takes ffb_strength's, as before the two were apart) */
    int ffb_road;                        /* 0..200 %: the road's surface shake, on top of the strength; 100 */
    int ffb_impacts;                     /* 0..200 %: the kicks (cars, walls, knocked scenery, a crash's shake, the gear's thump), on top of the strength; 100 */
    int ffb_steer;                       /* 0..200 %: a wheel's steering force (the aligning torque), on top of the strength; 100 */
    int ffb_centring;                    /* 0..200 %: a wheel's centring spring, on top of the strength; 100 */
    int ffb_weight;                      /* 0..200 %: a wheel's weight when slow (its own damper and friction), on top of the strength; 100 */
    int ffb_slip;                        /* 0..200 %: a wheel's tyre slip vibration (lock, ABS, wheelspin, sliding), on top of the strength; 100 */
    int ffb_invert;                      /* the directional forces mirrored left-right: -1 auto (a wheel only), 0 never, 1 always; -1 */
    PedalTune pedal[PEDAL_COUNT];        /* gas and brake: the axis sources' travel (a button or a hat stays all or nothing) */
    int custom;                          /* set by port_controls_load when a controls.cfg was read */
    int keys_custom;                     /* the keyboard's keys below are the player's: 0 leaves config.dat's (the exe's own
                                          * Controls page, port_controls_key_defaults) to the race */
    int key[PKEY_COUNT];                 /* per PortKey, with keys_custom: the scancode, 0 for none */
    char pad_guid[PAD_GUID_SIZE];        /* the pad the Controls Setup Device row chose, by its SDL GUID as text; "" is auto (the default, nothing written to controls.cfg) */
    char pad_name[PAD_NAME_SIZE];        /* its name, so the row can name a pad that is not plugged in; "" with no GUID */
} PortControls;

/* Today's fixed pad mapping (platform_joy_sdl3.c's pad_read), in SDL_Gamepad's button and axis numbers. The dead zone
 * is 0 (the original's pad has none) so that a pad without a controls.cfg behaves exactly as it did. */
PortControls port_controls_defaults(void);
/* "key=value" a line, keys steer, steer_left, steer_right, gas, brake, gear_up, gear_down, camera, handbrake, horn,
 * pause, view, deadzone, sensitivity, endstop, curve, speedsteer, ffb_strength, rumble_strength, ffb_road, ffb_impacts, ffb_steer, ffb_centring, ffb_weight, ffb_slip, ffb_min, wheel_rotation, ffb_invert (0 or 1; absent is auto), gas_ and brake_ deadzone, endstop, linearity, invert; a source is button5, axis0 (a whole axis), axis5+ / axis2- (a
 * half), hat0.8 (a hat's direction), with @rest after an axis and ~ before to invert, two separated by a comma.
 * Unknown keys and values out of range or malformed are ignored (the default stays); an empty value clears. */
PortControls port_controls_parse(const char *text, size_t size);
size_t port_controls_format(const PortControls *c, char *out, size_t size);   /* 0 when it does not fit */
/* The keyboard's keys: "key_left", "key_right", "key_gas", "key_brake", "key_gear_up", "key_gear_down",
 * "key_handbrake", "key_horn", "key_camera", "key_nitro", "key_look_back" a line each with a scancode (decimal, or 0x..; empty or 0 for none); the
 * file has them all once any is the player's (keys_custom), and none otherwise. */
const char *port_controls_key_name(PortKey key);   /* the screen's word for it: "Steer left" */
/* config.dat's keys (the exe's Controls page, the 13 shorts 0052ad26..: words 3..12) as scancodes, what the race uses
 * while keys_custom is 0; `german` the language short */
void port_controls_key_defaults(const int16_t *config, int german, int out[PKEY_COUNT]);
/* the key now: the player's with keys_custom, else `defaults` */
int port_controls_key(const PortControls *c, const int defaults[PKEY_COUNT], PortKey key);
/* `scancode` (0: none) to `key`; the player's keys start from `defaults` the first time. A row that had that key is
 * given the key `key` had (a swap, so no control is left without one unless that one had none): its PortKey is
 * returned, -1 when there was none. */
int port_controls_set_key(PortControls *c, const int defaults[PKEY_COUNT], PortKey key, int scancode);
/* the config.dat short (the exe's Controls page, words 3..12) a driving key is, -1 for a word that is not one */
int port_controls_key_of_word(int word);
/* the keyboard's keys back to config.dat's */
void port_controls_reset_keys(PortControls *c);
/* keys the game keeps for itself, not offered to a driving key: Escape, the function keys, P (pause), the pad's
 * virtual keys */
bool port_controls_key_reserved(int scancode);
/* the race's key codes (codes[0..PKEY_RACE_COUNT-1], input_setup.h's order) with the player's keys over them; nothing
 * written while keys_custom is 0 */
void port_controls_apply_keys(const PortControls *c, int32_t codes[PKEY_RACE_COUNT]);
/* the look-back key's scancode: the player's with keys_custom, else B (config.dat has no word for it) */
int port_controls_look_back_key(const PortControls *c);
/* the NITRO start's key's scancode: the player's with keys_custom, else N (config.dat has no word for it) */
int port_controls_nitro_key(const PortControls *c);

#define CONTROLS_CFG_NAME "controls.cfg"
bool port_controls_read(const char *name, PortControls *out);   /* a file of the player's in controls.cfg's form; false: none */
PortControls port_controls_load(void);   /* user file "controls.cfg"; the defaults (custom 0) when it does not exist */
bool port_controls_save(const PortControls *c);

#endif

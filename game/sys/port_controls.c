/* port: the port's control bindings (controls.cfg). */
#include "game/sys/port_controls.h"
#include "game/platform/platform.h"
#include "game/sys/key_codes.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


enum {
    MAX_BUTTON = 63, MAX_AXIS = 15, MAX_HAT = 7, MAX_HAT_MASK = 15,
    DEADZONE_MAX = 50, ENDSTOP_MIN = 50, ENDSTOP_MAX = 100, PERCENT_MAX = 100, LINEARITY_MIN = 100, LINEARITY_MAX = 300, SENSITIVITY_MIN = 50, SENSITIVITY_MAX = 200, STRENGTH_MAX = 100, EFFECT_MAX = 200, MIN_FORCE_MAX = 20,
    LINE_SIZE = 160, SOURCE_SIZE = 40, MAX_SCANCODE = 0x7f,
    /* SDL_Gamepad's numbers (SDL_GamepadButton / SDL_GamepadAxis) */
    PAD_SOUTH = 0, PAD_EAST = 1, PAD_WEST = 2, PAD_NORTH = 3, PAD_LEFT_SHOULDER = 9, PAD_RIGHT_SHOULDER = 10, PAD_DPAD_LEFT = 13,
    PAD_DPAD_RIGHT = 14, PAD_BACK = 4, PAD_START = 6,
    PAD_AXIS_LEFTX = 0, PAD_AXIS_LEFT_TRIGGER = 4, PAD_AXIS_RIGHT_TRIGGER = 5
};

static const char *const ACTION_KEY[ACT_COUNT] = {
    "steer", "steer_left", "steer_right", "gas", "brake", "gear_up", "gear_down", "camera", "handbrake", "horn",
    "pause", "race_menu", "nitro", "look_back", "mirror", "radar", "view_distance", "sound", "markers", "hud", "top_row", "replay",
    "stats", "dash_map", "next_car", "prev_car", "tach", "menu_accept", "menu_back" };

static const char *const KEY_KEY[PKEY_COUNT] = {
    "key_left", "key_right", "key_gas", "key_brake", "key_gear_up", "key_gear_down", "key_handbrake", "key_horn",
    "key_camera", "key_nitro", "key_look_back" };
static const char *const KEY_WORD[PKEY_COUNT] = {
    "Steer left", "Steer right", "Accelerate", "Brake", "Gear up", "Gear down", "Handbrake", "Horn", "Camera", "Nitro", "Look back" };
/* the config.dat short of each (input_setup.c: words 3..12 go to the codes in this order, the hold key's before the
 * handbrake's) */
static const int KEY_WORD_AT[PKEY_COUNT] = { 3, 4, 5, 6, 7, 8, 9, 11, 10, -1, -1 };   /* -1: the port's own key, no word */
enum { SCANCODE_B = 0x30, SCANCODE_N = 0x31 };

const char *port_controls_key_name(PortKey key) { return key >= 0 && key < PKEY_COUNT ? KEY_WORD[key] : ""; }

PortControls port_controls_defaults(void)
{
    PortControls c = { .deadzone = 0, .sensitivity = 100, .curve = CURVE_AUTO, .speedsteer = 0, .endstop = 100, .ffb_strength = 30, .rumble_strength = 100, .ffb_road = 100, .ffb_impacts = 100, .ffb_steer = 100, .ffb_centring = 100, .ffb_weight = 100, .ffb_slip = 100, .ffb_invert = -1, .wheel_rotation = WHEEL_ROTATION_DEFAULT,
                     .pedal = { { 0, 100, 100, 0 }, { 0, 100, 100, 0 } } };
    c.bind[ACT_STEER_LEFT][0] = (ControlSource){ SRC_AXIS_NEG, PAD_AXIS_LEFTX, 0, 0 };   /* the left stick's two halves: the same steering as its whole axis */
    c.bind[ACT_STEER_RIGHT][0] = (ControlSource){ SRC_AXIS_POS, PAD_AXIS_LEFTX, 0, 0 };
    c.bind[ACT_STEER_LEFT][1] = (ControlSource){ SRC_BUTTON, PAD_DPAD_LEFT, 0, 0 };
    c.bind[ACT_STEER_RIGHT][1] = (ControlSource){ SRC_BUTTON, PAD_DPAD_RIGHT, 0, 0 };
    c.bind[ACT_GAS][0] = (ControlSource){ SRC_AXIS_POS, PAD_AXIS_RIGHT_TRIGGER, 0, 0 };
    c.bind[ACT_BRAKE][0] = (ControlSource){ SRC_AXIS_POS, PAD_AXIS_LEFT_TRIGGER, 0, 0 };
    c.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, PAD_SOUTH, 0, 0 };
    c.bind[ACT_GEAR_DOWN][0] = (ControlSource){ SRC_BUTTON, PAD_EAST, 0, 0 };
    c.bind[ACT_CAMERA][0] = (ControlSource){ SRC_BUTTON, PAD_WEST, 0, 0 };
    c.bind[ACT_HANDBRAKE][0] = (ControlSource){ SRC_BUTTON, PAD_NORTH, 0, 0 };
    c.bind[ACT_PAUSE][0] = (ControlSource){ SRC_BUTTON, PAD_BACK, 0, 0 };    /* the pad's Select / Back: free otherwise */
    c.bind[ACT_RACE_MENU][0] = (ControlSource){ SRC_BUTTON, PAD_START, 0, 0 };   /* and Start: the race menu, a keyboard's Esc */
    c.bind[ACT_NITRO][0] = (ControlSource){ SRC_BUTTON, PAD_RIGHT_SHOULDER, 0, 0 };   /* the face buttons are taken */
    c.bind[ACT_LOOK_BACK][0] = (ControlSource){ SRC_BUTTON, PAD_LEFT_SHOULDER, 0, 0 };
    c.key[PKEY_LOOK_BACK] = SCANCODE_B;   /* a controls.cfg of the player's keys from before has no line for it */
    c.key[PKEY_NITRO] = SCANCODE_N;       /* nor for this one */
    return c;
}

static int parse_number(const char **at, long min, long max, long *out)
{
    char *end;
    const long v = strtol(*at, &end, 10);
    if (end == *at || v < min || v > max) return 0;
    *at = end;
    *out = v;
    return 1;
}

/* one source, the whole of `text`; 0 when it is not one */
static int parse_source(const char *text, ControlSource *out)
{
    ControlSource s = { SRC_NONE, 0, 0, 0 };
    long n, rest;
    if (*text == '~') s.invert = 1, text++;
    if (strncmp(text, "button", 6) == 0) {
        text += 6;
        s.kind = SRC_BUTTON;
        if (!parse_number(&text, 0, MAX_BUTTON, &n)) return 0;
        s.index = (int)n;
    } else if (strncmp(text, "axis", 4) == 0) {
        text += 4;
        s.kind = SRC_AXIS_FULL;
        if (!parse_number(&text, 0, MAX_AXIS, &n)) return 0;
        s.index = (int)n;
        if (*text == '+') s.kind = SRC_AXIS_POS, text++;
        else if (*text == '-') s.kind = SRC_AXIS_NEG, text++;
        if (*text == '@') {
            text++;
            if (!parse_number(&text, -32768, 32767, &rest)) return 0;
            s.rest = (int)rest;
        }
    } else if (strncmp(text, "hat", 3) == 0) {
        text += 3;
        s.kind = SRC_HAT;
        if (!parse_number(&text, 0, MAX_HAT, &n)) return 0;
        s.index = (int)n;
        if (*text++ != '.' || !parse_number(&text, 1, MAX_HAT_MASK, &rest)) return 0;
        s.rest = (int)rest;
    } else {
        return 0;
    }
    if (*text != '\0') return 0;
    *out = s;
    return 1;
}

/* "a", "a,b" or "" into two sources; 0 when one is bad */
static int parse_sources(const char *value, ControlSource out[2])
{
    ControlSource got[2] = { { SRC_NONE, 0, 0, 0 }, { SRC_NONE, 0, 0, 0 } };
    if (*value != '\0') {
        char first[SOURCE_SIZE];
        const char *comma = strchr(value, ',');
        const size_t length = comma != NULL ? (size_t)(comma - value) : strlen(value);
        if (length >= sizeof first) return 0;
        memcpy(first, value, length);
        first[length] = '\0';
        if (!parse_source(first, &got[0])) return 0;
        if (comma != NULL && !parse_source(comma + 1, &got[1])) return 0;
    }
    out[0] = got[0];
    out[1] = got[1];
    return 1;
}

/* a scancode: decimal or 0x.. hex, 0 or empty for none; 0 when it is not one (the key stays as it was) */
static int parse_scancode(const char *value, int *out)
{
    if (*value == '\0') {
        *out = 0;
        return 1;
    }
    char *end;
    const long v = strtol(value, &end, 0);
    if (end == value || *end != '\0' || v < 0 || v > MAX_SCANCODE) return 0;
    *out = (int)v;
    return 1;
}

static int apply_number(int *field, const char *value, long min, long max)   /* 1: the value was good and taken */
{
    long n;
    const char *at = value;
    if (!parse_number(&at, min, max, &n) || *at != '\0') return 0;
    *field = (int)n;
    return 1;
}

enum { PRESET_ORIGINAL_OF_BEFORE = 1, PRESET_MODERN_OF_BEFORE = 2 };   /* `preset=` of a file from before the steering curve */

/* which steering lines the text had (a line that did not parse counts for none) */
/* `curve`: the text had one; `preset` and `linearity`: the lines of a file from before it (-1 and 100 when it had none) */
typedef struct { int steer, left, right, ffb, rumble, curve, preset, linearity; } Seen;

static void apply(PortControls *c, int *plain, Seen *seen, const char *key, const char *value)
{
    if (strcmp(key, "custom") == 0 && strcmp(value, "0") == 0) *plain = 1;
    for (int act = 0; act < ACT_COUNT; act++)
        if (strcmp(key, ACTION_KEY[act]) == 0) {
            if (parse_sources(value, c->bind[act])) {
                if (act == ACT_STEER) seen->steer = 1;
                else if (act == ACT_STEER_LEFT) seen->left = 1;
                else if (act == ACT_STEER_RIGHT) seen->right = 1;
            }
            return;
        }
    for (int k = 0; k < PKEY_COUNT; k++)
        if (strcmp(key, KEY_KEY[k]) == 0) {
            int code;
            if (parse_scancode(value, &code)) c->key[k] = code, c->keys_custom = 1;
            return;
        }
    if (strcmp(key, "device_type") == 0) {
        c->device_type = strcmp(value, "wheel") == 0 ? DEVICE_WHEEL : strcmp(value, "gamepad") == 0 ? DEVICE_GAMEPAD : DEVICE_AUTO;
        return;
    }
    if (strcmp(key, "pad_device") == 0) {
        size_t n = strlen(value);
        int ok = n > 0 && n < PAD_GUID_SIZE;
        for (size_t i = 0; ok && i < n; i++) ok = (value[i] >= '0' && value[i] <= '9') || (value[i] >= 'a' && value[i] <= 'f') || (value[i] >= 'A' && value[i] <= 'F');
        if (ok) memcpy(c->pad_guid, value, n + 1);
        else c->pad_guid[0] = '\0';   /* auto, empty or not a GUID */
        return;
    }
    if (strcmp(key, "pad_name") == 0) {
        size_t n = strlen(value);
        int ok = n > 0 && n < PAD_NAME_SIZE;
        for (size_t i = 0; ok && i < n; i++) ok = (unsigned char)value[i] >= 0x20 && (unsigned char)value[i] != 0x7f;
        if (ok) memcpy(c->pad_name, value, n + 1);
        return;
    }
    if (strcmp(key, "deadzone") == 0) apply_number(&c->deadzone, value, 0, DEADZONE_MAX);
    else if (strcmp(key, "sensitivity") == 0) apply_number(&c->sensitivity, value, SENSITIVITY_MIN, SENSITIVITY_MAX);
    else if (strcmp(key, "curve") == 0) seen->curve |= apply_number(&c->curve, value, CURVE_AUTO, CURVE_COUNT - 1);
    else if (strcmp(key, "preset") == 0) apply_number(&seen->preset, value, 0, PRESET_MODERN_OF_BEFORE);
    else if (strcmp(key, "linearity") == 0) apply_number(&seen->linearity, value, LINEARITY_MIN, LINEARITY_MAX);
    else if (strcmp(key, "speedsteer") == 0) apply_number(&c->speedsteer, value, 0, PERCENT_MAX);
    else if (strncmp(key, "gas_", 4) == 0 || strncmp(key, "brake_", 6) == 0) {
        PedalTune *t = &c->pedal[key[0] == 'g' ? PEDAL_GAS : PEDAL_BRAKE];
        const char *what = key + (key[0] == 'g' ? 4 : 6);
        if (strcmp(what, "deadzone") == 0) apply_number(&t->deadzone, value, 0, DEADZONE_MAX);
        else if (strcmp(what, "endstop") == 0) apply_number(&t->endstop, value, ENDSTOP_MIN, ENDSTOP_MAX);
        else if (strcmp(what, "linearity") == 0) apply_number(&t->linearity, value, LINEARITY_MIN, LINEARITY_MAX);
        else if (strcmp(what, "invert") == 0) apply_number(&t->invert, value, 0, 1);
    }
    else if (strcmp(key, "endstop") == 0) apply_number(&c->endstop, value, ENDSTOP_MIN, ENDSTOP_MAX);
    else if (strcmp(key, "ffb_strength") == 0) seen->ffb |= apply_number(&c->ffb_strength, value, 0, FFB_GAIN_MAX);
    else if (strcmp(key, "rumble_strength") == 0) seen->rumble |= apply_number(&c->rumble_strength, value, 0, EFFECT_MAX);
    else if (strcmp(key, "ffb_road") == 0) apply_number(&c->ffb_road, value, 0, EFFECT_MAX);
    else if (strcmp(key, "ffb_impacts") == 0) apply_number(&c->ffb_impacts, value, 0, EFFECT_MAX);
    else if (strcmp(key, "ffb_steer") == 0) apply_number(&c->ffb_steer, value, 0, EFFECT_MAX);
    else if (strcmp(key, "ffb_centring") == 0) apply_number(&c->ffb_centring, value, 0, EFFECT_MAX);
    else if (strcmp(key, "ffb_weight") == 0) apply_number(&c->ffb_weight, value, 0, EFFECT_MAX);
    else if (strcmp(key, "ffb_slip") == 0) apply_number(&c->ffb_slip, value, 0, EFFECT_MAX);
    else if (strcmp(key, "ffb_min") == 0) apply_number(&c->ffb_min, value, 0, MIN_FORCE_MAX);
    else if (strcmp(key, "ffb_invert") == 0) apply_number(&c->ffb_invert, value, 0, 1);
    else if (strcmp(key, "wheel_rotation") == 0) apply_number(&c->wheel_rotation, value, WHEEL_ROTATION_MIN, WHEEL_ROTATION_MAX);
}

/* a whole axis's two halves, one for each side of the steering: the axis, its rest and its inversion kept */
static int is_half(const ControlSource *s) { return s->kind == SRC_AXIS_NEG || s->kind == SRC_AXIS_POS; }

/* puts `src` on a side: over the stick's default half the side still has when `replace` (the file named another stick), else in its free slot; 0 when there is none */
static int put_half(ControlSource side[2], ControlSource src, int *replace)
{
    if (*replace && is_half(&side[0])) {
        side[0] = src;
        *replace = 0;
        return 1;
    }
    *replace = 0;
    for (int k = 0; k < 2; k++)
        if (side[k].kind == SRC_NONE) {
            side[k] = src;
            return 1;
        }
    return 0;
}

/* port: a controls.cfg of before has the steering as one whole axis (`steer=axis0`); Steer left and Steer right are now the steering's two rows, so that axis becomes their two halves, over the
 * default stick's on a side the text left alone (`steer=` alone drops the default stick's), and the old row empties when both are placed. A side the text named keeps what it names. */
static void fold_steer(PortControls *c, const Seen *seen)
{
    if (!seen->steer) return;
    int replace_left = !seen->left, replace_right = !seen->right;
    if (c->bind[ACT_STEER][0].kind == SRC_NONE && c->bind[ACT_STEER][1].kind == SRC_NONE) {   /* `steer=`: no stick */
        if (replace_left && is_half(&c->bind[ACT_STEER_LEFT][0])) c->bind[ACT_STEER_LEFT][0] = c->bind[ACT_STEER_LEFT][1], c->bind[ACT_STEER_LEFT][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
        if (replace_right && is_half(&c->bind[ACT_STEER_RIGHT][0])) c->bind[ACT_STEER_RIGHT][0] = c->bind[ACT_STEER_RIGHT][1], c->bind[ACT_STEER_RIGHT][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
        return;
    }
    for (int k = 0; k < 2; k++) {
        ControlSource *whole = &c->bind[ACT_STEER][k];
        if (whole->kind != SRC_AXIS_FULL) continue;
        ControlSource neg = *whole, pos = *whole;
        neg.kind = SRC_AXIS_NEG, pos.kind = SRC_AXIS_POS;
        PortControls tried = *c;
        int rl = replace_left, rr = replace_right;
        if (put_half(tried.bind[ACT_STEER_LEFT], neg, &rl) && put_half(tried.bind[ACT_STEER_RIGHT], pos, &rr)) {
            tried.bind[ACT_STEER][k] = (ControlSource){ SRC_NONE, 0, 0, 0 };
            *c = tried;
            replace_left = replace_right = 0;
        }
    }
    if (c->bind[ACT_STEER][0].kind == SRC_NONE) c->bind[ACT_STEER][0] = c->bind[ACT_STEER][1], c->bind[ACT_STEER][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
}

/* a file from before the steering curve: its Modern preset is the named curve nearest its linearity (with its speed steering), its Original preset that curve; anything else is Auto.
 * Speed steering only ever worked under Modern, so it is off for the others. */
static void curve_of_before(PortControls *c, const Seen *seen)
{
    if (seen->preset == PRESET_MODERN_OF_BEFORE) {
        c->curve = seen->linearity < (LINEAR_AT + SOFT_AT) / 2 ? CURVE_LINEAR : seen->linearity < (SOFT_AT + VERY_SOFT_AT) / 2 ? CURVE_SOFT : CURVE_VERY_SOFT;
        return;
    }
    c->curve = seen->preset == PRESET_ORIGINAL_OF_BEFORE ? CURVE_ORIGINAL : CURVE_AUTO;
    c->speedsteer = 0;
}

/* an end stop at its dead zone would make the pedal or stick on or off */
static void end_over_dead(int dead, int *end)
{
    if (*end >= ENDSTOP_MIN && *end < dead + CONTROLS_END_OVER_DEAD) *end = dead + CONTROLS_END_OVER_DEAD;
}

/* `plain`: the text said "custom=0" */
static PortControls parse(const char *text, size_t size, int *plain)
{
    PortControls c = port_controls_defaults();
    Seen seen = { .preset = -1, .linearity = LINEARITY_MIN };
    size_t pos = 0;
    while (pos < size) {
        char line[LINE_SIZE];
        size_t len = 0;
        while (pos < size && text[pos] != '\n') {
            if (len < sizeof line - 1) line[len++] = text[pos];
            pos++;
        }
        pos++;
        if (len > 0 && line[len - 1] == '\r') len--;
        line[len] = '\0';
        char *eq = strchr(line, '=');
        if (eq != NULL) {
            *eq = '\0';
            apply(&c, plain, &seen, line, eq + 1);
        }
    }
    fold_steer(&c, &seen);
    end_over_dead(c.deadzone, &c.endstop);
    for (int k = 0; k < PEDAL_COUNT; k++) end_over_dead(c.pedal[k].deadzone, &c.pedal[k].endstop);
    if (!seen.curve) curve_of_before(&c, &seen);
    if (!seen.rumble && seen.ffb) c.rumble_strength = c.ffb_strength > STRENGTH_MAX ? STRENGTH_MAX : c.ffb_strength;   /* a file from before the pad had its own value */
    if (c.pad_guid[0] == '\0') c.pad_name[0] = '\0';   /* a name without a GUID chooses nothing */
    return c;
}

PortControls port_controls_parse(const char *text, size_t size)
{
    int plain = 0;
    return parse(text, size, &plain);
}

static int format_source(const ControlSource *s, char *out, size_t size)
{
    const char *invert = s->invert ? "~" : "";
    char rest[16] = "";
    if (s->kind == SRC_AXIS_POS || s->kind == SRC_AXIS_NEG || s->kind == SRC_AXIS_FULL)
        if (s->rest != 0) snprintf(rest, sizeof rest, "@%d", s->rest);
    switch (s->kind) {
    case SRC_BUTTON: return snprintf(out, size, "%sbutton%d", invert, s->index);
    case SRC_AXIS_POS: return snprintf(out, size, "%saxis%d+%s", invert, s->index, rest);
    case SRC_AXIS_NEG: return snprintf(out, size, "%saxis%d-%s", invert, s->index, rest);
    case SRC_AXIS_FULL: return snprintf(out, size, "%saxis%d%s", invert, s->index, rest);
    case SRC_HAT: return snprintf(out, size, "%shat%d.%d", invert, s->index, s->rest);
    default: return snprintf(out, size, "%s", "");
    }
}

size_t port_controls_format(const PortControls *c, char *out, size_t size)
{
    size_t used = 0;
    for (int act = 0; act < ACT_COUNT; act++) {
        char text[2 * SOURCE_SIZE] = "", one[SOURCE_SIZE];
        for (int slot = 0; slot < 2; slot++) {
            if (c->bind[act][slot].kind == SRC_NONE) continue;
            format_source(&c->bind[act][slot], one, sizeof one);
            if (text[0] != '\0') strcat(text, ",");
            strcat(text, one);
        }
        const int n = snprintf(out + used, size - used, "%s=%s\n", ACTION_KEY[act], text);
        if (n < 0 || (size_t)n >= size - used) return 0;
        used += (size_t)n;
    }
    for (int k = 0; c->keys_custom && k < PKEY_COUNT; k++) {
        char code[8] = "";
        if (c->key[k] != 0) snprintf(code, sizeof code, "%d", c->key[k]);
        const int m = snprintf(out + used, size - used, "%s=%s\n", KEY_KEY[k], code);
        if (m < 0 || (size_t)m >= size - used) return 0;
        used += (size_t)m;
    }
    const int n = snprintf(out + used, size - used, "%sdeadzone=%d\nsensitivity=%d\nendstop=%d\ncurve=%d\nspeedsteer=%d\nffb_strength=%d\nrumble_strength=%d\nffb_road=%d\nffb_impacts=%d\nffb_steer=%d\nffb_centring=%d\nffb_weight=%d\nffb_slip=%d\nffb_min=%d\nwheel_rotation=%d\n",
                           c->custom ? "" : "custom=0\n", c->deadzone, c->sensitivity, c->endstop >= ENDSTOP_MIN && c->endstop <= ENDSTOP_MAX ? c->endstop : ENDSTOP_MAX,
                           c->curve >= CURVE_AUTO && c->curve < CURVE_COUNT ? c->curve : CURVE_AUTO,
                           c->speedsteer >= 0 && c->speedsteer <= PERCENT_MAX ? c->speedsteer : 0, c->ffb_strength, c->rumble_strength, c->ffb_road, c->ffb_impacts, c->ffb_steer, c->ffb_centring, c->ffb_weight, c->ffb_slip, c->ffb_min,
                           c->wheel_rotation >= WHEEL_ROTATION_MIN && c->wheel_rotation <= WHEEL_ROTATION_MAX ? c->wheel_rotation : WHEEL_ROTATION_DEFAULT);
    if (n < 0 || (size_t)n >= size - used) return 0;
    used += (size_t)n;
    if (c->ffb_invert >= 0) {   /* auto writes nothing */
        const int m = snprintf(out + used, size - used, "ffb_invert=%d\n", c->ffb_invert != 0);
        if (m < 0 || (size_t)m >= size - used) return 0;
        used += (size_t)m;
    }
    for (int k = 0; k < PEDAL_COUNT; k++) {
        const PedalTune *t = &c->pedal[k];
        const int m = snprintf(out + used, size - used, "%s_deadzone=%d\n%s_endstop=%d\n%s_linearity=%d\n%s_invert=%d\n",
                               k == PEDAL_GAS ? "gas" : "brake", t->deadzone >= 0 && t->deadzone <= DEADZONE_MAX ? t->deadzone : 0,
                               k == PEDAL_GAS ? "gas" : "brake", t->endstop >= ENDSTOP_MIN && t->endstop <= ENDSTOP_MAX ? t->endstop : ENDSTOP_MAX,
                               k == PEDAL_GAS ? "gas" : "brake", t->linearity >= LINEARITY_MIN && t->linearity <= LINEARITY_MAX ? t->linearity : LINEARITY_MIN,
                               k == PEDAL_GAS ? "gas" : "brake", t->invert == 1);
        if (m < 0 || (size_t)m >= size - used) return 0;
        used += (size_t)m;
    }
    if (c->device_type == DEVICE_WHEEL || c->device_type == DEVICE_GAMEPAD) {   /* auto writes nothing */
        const int m = snprintf(out + used, size - used, "device_type=%s\n", c->device_type == DEVICE_WHEEL ? "wheel" : "gamepad");
        if (m < 0 || (size_t)m >= size - used) return 0;
        used += (size_t)m;
    }
    if (c->pad_guid[0] != '\0') {   /* auto writes nothing: a controls.cfg of before stays as it was */
        const int m = snprintf(out + used, size - used, "pad_device=%s\npad_name=%s\n", c->pad_guid, c->pad_name);
        if (m < 0 || (size_t)m >= size - used) return 0;
        used += (size_t)m;
    }
    return used;
}

void port_controls_key_defaults(const int16_t *config, int german, int out[PKEY_COUNT])
{
    for (int k = 0; k < PKEY_COUNT; k++)
        out[k] = k == PKEY_NITRO ? SCANCODE_N : KEY_WORD_AT[k] < 0 ? SCANCODE_B : key_code((uint16_t)key_layout(config[KEY_WORD_AT[k]], german));
}

int port_controls_key(const PortControls *c, const int defaults[PKEY_COUNT], PortKey key)
{
    if (key < 0 || key >= PKEY_COUNT) return 0;
    return c->keys_custom ? c->key[key] : defaults[key];
}

int port_controls_set_key(PortControls *c, const int defaults[PKEY_COUNT], PortKey key, int scancode)
{
    if (key < 0 || key >= PKEY_COUNT) return -1;
    if (!c->keys_custom) {
        memcpy(c->key, defaults, sizeof c->key);
        c->keys_custom = 1;
    }
    int taken = -1;
    const int old = c->key[key];
    for (int k = 0; scancode != 0 && k < PKEY_COUNT; k++)
        if (k != (int)key && c->key[k] == scancode) c->key[k] = old, taken = k;   /* swapped: no control is left bare */
    c->key[key] = scancode;
    return taken;
}

int port_controls_key_of_word(int word)
{
    if (word < 0) return -1;
    for (int k = 0; k < PKEY_COUNT; k++)
        if (KEY_WORD_AT[k] == word) return k;
    return -1;
}

void port_controls_reset_keys(PortControls *c)
{
    memset(c->key, 0, sizeof c->key);
    c->key[PKEY_LOOK_BACK] = SCANCODE_B;
    c->key[PKEY_NITRO] = SCANCODE_N;
    c->keys_custom = 0;
}

bool port_controls_key_reserved(int scancode)
{
    enum { ESCAPE = 0x01, F1 = 0x3b, F10 = 0x44, F11 = 0x57, F12 = 0x58, P = 0x19, VIRTUAL_FROM = 0x59 };
    return scancode <= 0 || scancode == ESCAPE || (scancode >= F1 && scancode <= F10) || scancode == F11 ||
           scancode == F12 || scancode == P || scancode >= VIRTUAL_FROM;
}

void port_controls_apply_keys(const PortControls *c, int32_t codes[PKEY_RACE_COUNT])
{
    if (!c->keys_custom) return;
    for (int k = 0; k < PKEY_RACE_COUNT; k++) codes[k] = c->key[k];
}

int port_controls_look_back_key(const PortControls *c)
{
    return c->keys_custom ? c->key[PKEY_LOOK_BACK] : SCANCODE_B;
}

int port_controls_nitro_key(const PortControls *c)
{
    return c->keys_custom ? c->key[PKEY_NITRO] : SCANCODE_N;
}

bool port_controls_read(const char *name, PortControls *out)
{
    size_t size = 0;
    uint8_t *data = platform_read_user_file(name, &size);
    if (data == NULL) return false;
    int plain = 0;
    *out = parse((const char *)data, size, &plain);
    platform_free_file(data);
    out->custom = !plain;
    return true;
}

PortControls port_controls_load(void)
{
    PortControls c;
    return port_controls_read(CONTROLS_CFG_NAME, &c) ? c : port_controls_defaults();
}

bool port_controls_save(const PortControls *c)
{
    char text[2048];
    const size_t n = port_controls_format(c, text, sizeof text);
    return n > 0 && platform_write_user_file(CONTROLS_CFG_NAME, (const uint8_t *)text, n);
}

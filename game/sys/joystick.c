/* The joystick's buttons, axes and menu keys (joystick.h). */
#include "game/sys/joystick.h"

#include <stddef.h>
#include <string.h>

enum {
    SHIFT_MASK = 31,
    SLOT_X = 1, SLOT_Y = 2, SLOT_Z = 4, SLOT_R = 8,
    KEY_BUTTON0 = 0x20, KEY_BUTTON1 = 0xd, KEY_ESCAPE = 0x1b,
    KEY_UP = 0x4800, KEY_DOWN = 0x5000, KEY_LEFT = 0x4b00, KEY_RIGHT = 0x4d00
};

typedef char joy_state_layout[sizeof(JoyState) == 0xd4 ? 1 : -1];

static uint32_t wide(int16_t s) { return (uint32_t)(int32_t)s; }

static uint32_t bit_at(uint32_t v, uint32_t bit, uint8_t at) { return (uint32_t)((v & bit) != 0) << (at & SHIFT_MASK); }

void joy_remap(const JoyState *j, uint32_t *buttons)
{
    const uint32_t mask = wide(j->button_on[0]) | wide(j->button_on[1]) << 1 | wide(j->button_on[2]) << 2 |
                          wide(j->button_on[3]) << 3;
    const uint32_t kept = *buttons & mask;
    const uint32_t v = ((kept & 2) ^ wide(j->invert[1])) | (wide(j->invert[0]) ^ kept) | ((kept & 4) ^ wide(j->invert[2])) |
                       ((kept & 8) ^ wide(j->invert[3]));
    *buttons = bit_at(v, 1, j->button_bit[0]) | bit_at(v, 2, j->button_bit[1]) | bit_at(v, 4, j->button_bit[2]) |
               bit_at(v, 8, j->button_bit[3]);
}

int32_t joy_poll(JoyState *j, int32_t device, const JoyOps *ops)
{
    if (ops->read(ops->ctx, device, &j->buttons, j->axis) == 0) return 0;
    if (j->raw == 0) joy_remap(j, &j->buttons);
    if (j->raw_axes != 0) return 1;
    int32_t to[JOY_AXES] = { 0, 0, 0, 0 };  /* the original: the caller's ebx, esi, ebp, edi */
    for (int k = 0; k < JOY_AXES; k++) {
        if (j->axis_on[k] == 0) continue;
        switch (j->axis_slot[k]) {
        case SLOT_X: to[0] = j->axis[k]; break;
        case SLOT_Y: to[1] = j->axis[k]; break;
        case SLOT_Z: to[2] = j->axis[k]; break;
        case SLOT_R: to[3] = j->axis[k]; break;
        default: break;
        }
    }
    for (int k = 0; k < JOY_AXES; k++) j->axis[k] = to[k];
    return 1;
}

int32_t joy_menu_key(int32_t button_key, int cancel)
{
    return cancel && button_key == KEY_BUTTON1 ? KEY_ESCAPE : button_key;
}

/* port (#549): the menus' inputs, a bit each, the two first those of the pad's buttons */
enum { IN_BUTTON0 = 1, IN_BUTTON1 = 2, IN_UP = 4, IN_DOWN = 8, IN_LEFT = 16, IN_RIGHT = 32, INPUTS = 6 };
enum { STUCK_MS = 5000, POLL_GAP_MS = 1000 };
static const char *const INPUT_NAME[INPUTS] = { "button 1", "button 2", "up", "down", "left", "right" };

static struct {
    uint32_t (*ms)(void);
    void (*report)(const char *input);
    uint32_t since[INPUTS], polled, down, stuck;
} watch;

void joy_stuck_watch(uint32_t (*ms)(void), void (*report)(const char *input))
{
    memset(&watch, 0, sizeof watch);
    watch.ms = ms, watch.report = report;
}

/* `down` without what has been held for STUCK_MS; a time with no menu polled (a race, a load) is not time held */
static uint32_t unstuck(uint32_t down)
{
    if (watch.ms == NULL) return down;
    const uint32_t now = watch.ms();
    const uint32_t fresh = now - watch.polled > POLL_GAP_MS ? down : down & ~watch.down;
    for (int k = 0; k < INPUTS; k++) {
        const uint32_t bit = 1u << k;
        if (fresh & bit) watch.since[k] = now;
        else if ((down & ~watch.stuck & bit) && now - watch.since[k] >= STUCK_MS) {
            watch.stuck |= bit;
            if (watch.report != NULL) watch.report(INPUT_NAME[k]);
        }
    }
    watch.stuck &= down;
    watch.down = down;
    watch.polled = now;
    return down & ~watch.stuck;
}

int32_t joy_keys(JoyState *j, int32_t present, int32_t device, const JoyOps *ops)
{
    if (present == 0 || joy_poll(j, device, ops) == 0) {
        j->dir_key = 0;
        j->button_key = 0;
        return 0;
    }
    const int32_t x = j->axis[0], y = j->axis[1];
    uint32_t down = j->buttons & (IN_BUTTON0 | IN_BUTTON1);
    down |= (y < j->y_low ? IN_UP : 0) | (y > j->y_high ? IN_DOWN : 0) | (x < j->x_low ? IN_LEFT : 0) | (x > j->x_high ? IN_RIGHT : 0);
    uint32_t wheel_buttons = 0;
    int32_t dx = 0, dy = 0;
    if (ops->menu != NULL && ops->menu(ops->ctx, device, &wheel_buttons, &dx, &dy) != 0)   /* a wheel: its hat and its two buttons, nothing of its axes */
        down = (wheel_buttons & (IN_BUTTON0 | IN_BUTTON1)) | (dy < 0 ? IN_UP : 0) | (dy > 0 ? IN_DOWN : 0) | (dx < 0 ? IN_LEFT : 0) | (dx > 0 ? IN_RIGHT : 0);
    down = unstuck(down);
    j->button_key = (down & IN_BUTTON0) != 0 ? KEY_BUTTON0 : (down & IN_BUTTON1) != 0 ? KEY_BUTTON1 : 0;
    j->dir_key = (down & IN_UP) != 0 ? KEY_UP : (down & IN_DOWN) != 0 ? KEY_DOWN : (down & IN_LEFT) != 0 ? KEY_LEFT
                 : (down & IN_RIGHT) != 0 ? KEY_RIGHT : 0;
    return j->button_key != 0 || j->dir_key != 0;
}

/* The Host a race screen (host_screen.h). */
#include "game/frontend/host_screen.h"

enum { ENTER = 0x0d, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, DOWN = 0x5000, LEFT = 0x4b00, RIGHT = 0x4d00, LEFT_BUTTON = 1, RIGHT_BUTTON = 2 };
enum { MOVED = 0x47, CHOSEN = 0x48 };   /* the menus' sounds */

JoinRect host_screen_rect(HostItem item)
{
    switch (item) {
    case HOST_ITEM_TYPE: return join_screen_rect(JOIN_ITEM_TYPE);
    case HOST_ITEM_PORT: return join_screen_rect(JOIN_ITEM_PORT);
    case HOST_ITEM_START: return join_screen_rect(JOIN_ITEM_CONNECT);   /* the foot's left, where Join has CONNECT */
    default: return join_screen_rect(JOIN_ITEM_CANCEL);
    }
}

HostItem host_screen_step(HostItem from, int down) { return (HostItem)((from + (down ? 1 : HOST_ITEMS - 1)) % HOST_ITEMS); }

typedef struct Screen {
    HostItem focus;
    int internet;
    int key_up, button_up;   /* the keys and the buttons seen up since the screen opened or a dialog closed */
} Screen;

static void point_at(const Screen *s, const HostScreenOps *o)
{
    const JoinRect r = host_screen_rect(s->focus);
    o->pointer_move_to(o->ctx, r.x + r.w / 2, r.y + r.h / 2);
}

static int under_pointer(const HostScreenOps *o, HostItem i)
{
    const JoinRect r = host_screen_rect(i);
    return o->pointer_in_rect(o->ctx, r.x, r.x + r.w, r.y, r.y + r.h) != 0;
}

/* the item the pointer is on takes the focus */
static void follow(Screen *s, const HostScreenOps *o)
{
    for (HostItem i = HOST_ITEM_TYPE; i < HOST_ITEMS; i++) {
        if (!under_pointer(o, i)) continue;
        if (i != s->focus) o->sound(o->ctx, MOVED);
        s->focus = i;
        return;
    }
}

static void flip_type(Screen *s, const HostScreenOps *o)
{
    s->internet = !s->internet;
    o->sound(o->ctx, MOVED);
    o->type(o->ctx, s->internet);
}

static void arrow(Screen *s, int32_t key, const HostScreenOps *o)
{
    if (s->focus == HOST_ITEM_TYPE && (key == LEFT || key == RIGHT)) {
        flip_type(s, o);
        return;
    }
    HostItem next = s->focus;
    if (key == UP || key == DOWN) next = host_screen_step(s->focus, key == DOWN);
    else if (s->focus == HOST_ITEM_START && key == RIGHT) next = HOST_ITEM_CANCEL;   /* the foot: Left and Right walk it */
    else if (s->focus == HOST_ITEM_CANCEL && key == LEFT) next = HOST_ITEM_START;
    if (next == s->focus) return;
    s->focus = next;
    o->sound(o->ctx, MOVED);
    point_at(s, o);
}

/* what chose it let go, a step that shows its own screens run, and the presses made meanwhile forgotten */
static void settle(const HostScreenOps *o)
{
    while (o->key(o->ctx) != 0 || o->buttons(o->ctx) != 0) o->idle(o->ctx);
}

/* the focused item chosen: -1 stay, else the screen's answer */
static int32_t choose(Screen *s, const HostScreenOps *o)
{
    o->sound(o->ctx, CHOSEN);
    switch (s->focus) {
    case HOST_ITEM_CANCEL: return HOST_SCREEN_BACK;
    case HOST_ITEM_TYPE:
        flip_type(s, o);
        return -1;
    case HOST_ITEM_PORT:
        settle(o);
        o->edit(o->ctx, s->internet);
        break;
    default:
        settle(o);
        if (o->start(o->ctx, s->internet) != 0) return HOST_SCREEN_RACE;
        break;
    }
    o->forget(o->ctx);
    s->key_up = s->button_up = 0;
    point_at(s, o);
    return -1;
}

static int32_t input(Screen *s, const HostScreenOps *o)
{
    const int32_t key = o->key(o->ctx), button = o->buttons(o->ctx);
    const int pressed = s->key_up && key != 0, clicked = s->button_up && button != 0;
    s->key_up = key == 0;
    s->button_up = button == 0;
    if ((pressed && key == ESCAPE) || (clicked && button == RIGHT_BUTTON)) return HOST_SCREEN_BACK;
    if (pressed && (key == ENTER || key == SPACE)) return choose(s, o);
    if (clicked && button == LEFT_BUTTON && under_pointer(o, s->focus)) return choose(s, o);
    if (pressed) arrow(s, key, o);
    return -1;
}

int32_t host_screen_run(int internet, const HostScreenOps *ops)
{
    Screen s = { HOST_ITEM_TYPE, internet != 0, 0, 0 };
    point_at(&s, ops);
    ops->forget(ops->ctx);
    for (;;) {
        follow(&s, ops);
        ops->draw(ops->ctx, s.focus, s.internet);
        const int32_t answer = input(&s, ops);
        if (answer >= 0) return answer;
        ops->idle(ops->ctx);
    }
}

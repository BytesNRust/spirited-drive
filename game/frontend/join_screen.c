/* The Join a race and Watch a race screen (join_screen.h). */
#include "game/frontend/join_screen.h"

enum { ENTER = 0x0d, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, DOWN = 0x5000, LEFT = 0x4b00, RIGHT = 0x4d00, LEFT_BUTTON = 1, RIGHT_BUTTON = 2 };
enum { MOVED = 0x47, CHOSEN = 0x48 };   /* the menus' sounds */
enum { SEARCH_ROW = 4, SEARCH_W = JOIN_VALUE_X - JOIN_LABEL_X - 16 };

static JoinRect row(int r, int x, int w) { return (JoinRect){ (int16_t)x, (int16_t)(JOIN_ROW_TOP + JOIN_ROW_STEP * r), (int16_t)w, JOIN_ROW_H }; }

JoinRect join_screen_rect(JoinItem item)
{
    switch (item) {
    case JOIN_ITEM_TYPE: return row(0, JOIN_LABEL_X, JOIN_VALUE_RIGHT - JOIN_LABEL_X);
    case JOIN_ITEM_IP: return row(1, JOIN_LABEL_X, JOIN_VALUE_RIGHT - JOIN_LABEL_X);
    case JOIN_ITEM_PORT: return row(2, JOIN_LABEL_X, JOIN_VALUE_RIGHT - JOIN_LABEL_X);
    case JOIN_ITEM_KEY: return row(3, JOIN_LABEL_X, JOIN_VALUE_RIGHT - JOIN_LABEL_X);
    case JOIN_ITEM_SEARCH: return row(SEARCH_ROW, JOIN_LABEL_X, SEARCH_W);
    case JOIN_ITEM_CONNECT: return (JoinRect){ 0, JOIN_FOOT_Y, JOIN_FOOT_W, JOIN_FOOT_H };   /* the foot's left, as DONE stands: CANCEL's mirror */
    default: return (JoinRect){ 640 - JOIN_FOOT_W, JOIN_FOOT_Y, JOIN_FOOT_W, JOIN_FOOT_H };   /* the tiles' screen's CANCEL (net_tile_rect) */
    }
}

int join_screen_shown(JoinItem item, int internet)
{
    if (item == JOIN_ITEM_KEY) return internet != 0;
    if (item == JOIN_ITEM_SEARCH) return internet == 0;
    return item >= JOIN_ITEM_TYPE && item < JOIN_ITEMS;
}

JoinItem join_screen_step(JoinItem from, int internet, int down)
{
    JoinItem i = from;
    do i = (JoinItem)((i + (down ? 1 : JOIN_ITEMS - 1)) % JOIN_ITEMS);
    while (!join_screen_shown(i, internet));
    return i;
}

typedef struct Screen {
    JoinItem focus;
    int internet;
    int key_up, button_up;   /* the keys and the buttons seen up since the screen opened or a dialog closed */
} Screen;

static void point_at(const Screen *s, const JoinScreenOps *o)
{
    const JoinRect r = join_screen_rect(s->focus);
    o->pointer_move_to(o->ctx, r.x + r.w / 2, r.y + r.h / 2);
}

static int under_pointer(const JoinScreenOps *o, JoinItem i)
{
    const JoinRect r = join_screen_rect(i);
    return o->pointer_in_rect(o->ctx, r.x, r.x + r.w, r.y, r.y + r.h) != 0;
}

/* the item the pointer is on takes the focus */
static void follow(Screen *s, const JoinScreenOps *o)
{
    for (JoinItem i = JOIN_ITEM_TYPE; i < JOIN_ITEMS; i++) {
        if (!join_screen_shown(i, s->internet) || !under_pointer(o, i)) continue;
        if (i != s->focus) o->sound(o->ctx, MOVED);
        s->focus = i;
        return;
    }
}

static void flip_type(Screen *s, const JoinScreenOps *o)
{
    s->internet = !s->internet;
    o->sound(o->ctx, MOVED);
    o->type(o->ctx, s->internet);
}

static void arrow(Screen *s, int32_t key, const JoinScreenOps *o)
{
    if (s->focus == JOIN_ITEM_TYPE && (key == LEFT || key == RIGHT)) {
        flip_type(s, o);
        return;
    }
    JoinItem next = s->focus;
    if (key == UP || key == DOWN) next = join_screen_step(s->focus, s->internet, key == DOWN);
    else if (s->focus == JOIN_ITEM_CONNECT && key == RIGHT) next = JOIN_ITEM_CANCEL;   /* the foot: Left and Right walk it */
    else if (s->focus == JOIN_ITEM_CANCEL && key == LEFT) next = JOIN_ITEM_CONNECT;
    if (next == s->focus) return;
    s->focus = next;
    o->sound(o->ctx, MOVED);
    point_at(s, o);
}

/* what chose it let go, a step that shows its own screens run, and the presses made meanwhile forgotten */
static void settle(const JoinScreenOps *o)
{
    while (o->key(o->ctx) != 0 || o->buttons(o->ctx) != 0) o->idle(o->ctx);
}

static void after(Screen *s, const JoinScreenOps *o)
{
    o->forget(o->ctx);
    s->key_up = s->button_up = 0;
    point_at(s, o);
}

/* the focused item chosen: -1 stay, else the screen's answer */
static int32_t choose(Screen *s, const JoinScreenOps *o)
{
    o->sound(o->ctx, CHOSEN);
    int32_t raced = 0;
    switch (s->focus) {
    case JOIN_ITEM_CANCEL: return JOIN_SCREEN_BACK;
    case JOIN_ITEM_TYPE:
        flip_type(s, o);
        return -1;
    case JOIN_ITEM_IP:
    case JOIN_ITEM_PORT:
    case JOIN_ITEM_KEY:
        settle(o);
        s->internet = o->edit(o->ctx, s->focus, s->internet) != 0;
        if (!join_screen_shown(s->focus, s->internet)) s->focus = JOIN_ITEM_TYPE;
        break;
    case JOIN_ITEM_SEARCH:
        settle(o);
        raced = o->search(o->ctx);
        break;
    default:
        settle(o);
        raced = o->connect(o->ctx, s->internet);
        break;
    }
    if (raced != 0) return JOIN_SCREEN_RACE;
    after(s, o);
    return -1;
}

static int32_t input(Screen *s, const JoinScreenOps *o)
{
    const int32_t key = o->key(o->ctx), button = o->buttons(o->ctx);
    const int pressed = s->key_up && key != 0, clicked = s->button_up && button != 0;
    s->key_up = key == 0;
    s->button_up = button == 0;
    if ((pressed && key == ESCAPE) || (clicked && button == RIGHT_BUTTON)) return JOIN_SCREEN_BACK;
    if (pressed && (key == ENTER || key == SPACE)) return choose(s, o);
    if (clicked && button == LEFT_BUTTON && under_pointer(o, s->focus)) return choose(s, o);
    if (pressed) arrow(s, key, o);
    return -1;
}

int32_t join_screen_run(int internet, const JoinScreenOps *ops)
{
    Screen s = { JOIN_ITEM_TYPE, internet != 0, 0, 0 };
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

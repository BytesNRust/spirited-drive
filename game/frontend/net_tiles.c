/* The Multiplayer screen (net_tiles.h). */
#include "game/frontend/net_tiles.h"

enum { ENTER = 0x0d, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, DOWN = 0x5000, LEFT = 0x4b00, RIGHT = 0x4d00, LEFT_BUTTON = 1, RIGHT_BUTTON = 2 };
enum { MOVED = 0x47, CHOSEN = 0x48 };   /* the menus' sounds */

/* two tiles side by side, the third centred under them; CANCEL where the CD's screens have it */
static const NetTileRect RECTS[NET_TILE_COUNT] = { { 19, 112, 288, 130 }, { 333, 112, 288, 130 }, { 176, 266, 288, 130 }, { 480, 416, 160, 64 } };

NetTileRect net_tile_rect(NetTile tile) { return RECTS[tile < NET_TILE_COUNT ? tile : NET_TILE_CANCEL]; }

const char *net_tiles_cancel_shape(NetTile focus, NetTile chosen) { return chosen == NET_TILE_COUNT && focus == NET_TILE_CANCEL ? "Canl" : "Cand"; }

typedef struct Screen {
    NetTile focus;
    NetTile above;     /* the tile Down left, for Up */
    int key_up;        /* the keys and the buttons seen up since the screen opened or a journey ended */
    int button_up;
} Screen;

static void point_at(const Screen *s, const NetTilesOps *o)
{
    const NetTileRect r = RECTS[s->focus];
    o->pointer_move_to(o->ctx, r.x + r.w / 2, r.y + r.h / 2);
}

static int under_pointer(const NetTilesOps *o, NetTile t)
{
    const NetTileRect r = RECTS[t];
    return o->pointer_in_rect(o->ctx, r.x, r.x + r.w, r.y, r.y + r.h) != 0;
}

/* the tile the pointer is on takes the focus */
static void follow(Screen *s, const NetTilesOps *o)
{
    for (NetTile t = NET_TILE_HOST; t < NET_TILE_COUNT; t++) {
        if (!under_pointer(o, t)) continue;
        if (t != s->focus) o->sound(o->ctx, MOVED);
        s->focus = t;
        return;
    }
}

static NetTile stepped(Screen *s, int32_t key)
{
    const NetTile f = s->focus;
    const int top = f == NET_TILE_HOST || f == NET_TILE_JOIN;
    if (top && key == RIGHT) return NET_TILE_JOIN;
    if (top && key == LEFT) return NET_TILE_HOST;
    if (top && key == DOWN) {
        s->above = f;
        return NET_TILE_WATCH;
    }
    if (f == NET_TILE_WATCH && key == DOWN) return NET_TILE_CANCEL;
    if (f == NET_TILE_WATCH && key == UP) return s->above;
    if (f == NET_TILE_CANCEL && key == UP) return NET_TILE_WATCH;
    return f;
}

static void arrow(Screen *s, int32_t key, const NetTilesOps *o)
{
    const NetTile next = stepped(s, key);
    if (next == s->focus) return;
    s->focus = next;
    o->sound(o->ctx, MOVED);
    point_at(s, o);
}

/* the focused tile chosen: -1 stay, else the screen's answer */
static int32_t choose(Screen *s, const NetTilesOps *o)
{
    o->sound(o->ctx, CHOSEN);
    if (s->focus == NET_TILE_CANCEL) return NET_TILES_LEAVE;
    /* once what chose it is let go: the journey's banners close on any key or button, and the race opens at once */
    while (o->key(o->ctx) != 0 || o->buttons(o->ctx) != 0) o->idle(o->ctx);
    const int32_t raced = o->journey(o->ctx, s->focus);
    o->forget(o->ctx);   /* a click made while it ran is not one on what comes next, here or in the race's screen */
    if (raced != 0) return NET_TILES_RACE;
    s->key_up = s->button_up = 0;
    point_at(s, o);
    return -1;
}

static int32_t input(Screen *s, const NetTilesOps *o)
{
    const int32_t key = o->key(o->ctx), button = o->buttons(o->ctx);
    const int pressed = s->key_up && key != 0, clicked = s->button_up && button != 0;
    s->key_up = key == 0;
    s->button_up = button == 0;
    if ((pressed && key == ESCAPE) || (clicked && button == RIGHT_BUTTON)) return NET_TILES_LEAVE;
    if (pressed && (key == ENTER || key == SPACE)) return choose(s, o);
    if (clicked && button == LEFT_BUTTON && under_pointer(o, s->focus)) return choose(s, o);
    if (pressed) arrow(s, key, o);
    return -1;
}

int32_t net_tiles_menu(const NetTilesOps *ops)
{
    Screen s = { NET_TILE_HOST, NET_TILE_HOST, 0, 0 };
    point_at(&s, ops);
    ops->forget(ops->ctx);   /* nor is one made while this screen opened */
    for (;;) {
        follow(&s, ops);
        ops->draw(ops->ctx, s.focus);
        const int32_t answer = input(&s, ops);
        if (answer >= 0) return answer;
        ops->idle(ops->ctx);
    }
}

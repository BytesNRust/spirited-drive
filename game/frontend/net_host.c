#include "game/frontend/net_host.h"

#include "game/frontend/net_tiles.h"
#include "game/frontend/text_fit.h"
#include "game/net/net_protocol.h"
#include "game/sys/port_log.h"

#include <stddef.h>
#include <string.h>

enum { NAME_X = 0x3a, TITLE_Y = 0xf8, FIRST_Y = 0x113, LINE = 0x12 };

/* 00453e40 */
void net_players_draw(int16_t german, const uint8_t *address, const NetPlayersDrawOps *ops)
{
    const RaceNetPlayers *const p = ops->players(ops->ctx, address);
    ops->text_select(ops->ctx, 2);
    ops->text_boxed(ops->ctx, german != 0 ? "Rennfahrer" : "Racers:", NAME_X, TITLE_Y);  /* 004b0e68 / 004b0e74 */
    ops->text_select(ops->ctx, 0);
    if (p == NULL) return;
    int32_t y = FIRST_Y;
    for (int32_t i = 0; i < p->count; i++, y += LINE)
        ops->text_boxed(ops->ctx, (const char *)p->list + i * RACE_NET_PLAYER_SIZE, NAME_X, y);
}

/* 00453ef4's items: the arrows, the rows 1..8 between them, New, Cancel */
enum { UP_ARROW = 0, ROWS = 8, DOWN_ARROW = 9, NEW = 10, CANCEL = 11, INTERNET = 12 };   /* INTERNET: the port's, no spot in SPOT_X/Y */
enum { ENTER = 0xd, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, LEFT = 0x4b00, RIGHT = 0x4d00, DOWN = 0x5000 };
enum { OPENED = 9, SHOWN = 8, STEP_WAIT = 10, WAIT = 12000, ASK_AGAIN = 200, REST = 0xf, CHIME = 0x49, TIMEOUT = 100 };
enum { ROW_X = 0x18b, ROW_Y = 0xb3, ROW_LINE = 0x15, ROW_WIDTH = 0xe6, WIDE_NAME = 0x9b };

/* 00453e00 / 00453e18: the items' spots */
static const int16_t SPOT_X[12] = { 460, 460, 460, 460, 460, 460, 460, 460, 460, 460, 372, 551 };
static const int16_t SPOT_Y[12] = { 176, 196, 217, 238, 259, 280, 301, 322, 343, 358, 270, 270 };
/* 004c5574..: the box's frames by step */
static const char *const FRAME[8] = { NULL, "Box2", "Box3", "Box4", "Box5", "Box6", "Box1", "Box1" };

typedef struct Box {
    RaceNetGames *games;  /* ebp */
    int32_t under;        /* esp + 0x44: 0x104 x 0xf0, what lies under the players */
    int32_t above;        /* port: what lies under the address line (0 without it) */
    int32_t foot;         /* port: what lies under the list's caption, at the foot of the box (0 without it) */
    int32_t behind;       /* esp + 0x48: 0xd2 x 0x10a, what lies behind the box */
    int16_t selected;     /* esp + 0x68 */
    int16_t previous;     /* esp + 0x50 */
    int16_t scroll;       /* esp + 0x60: the first game shown */
    int16_t step;         /* esp + 0x64: the box opening, 9 once open */
    int changed;          /* esp + 0x54 */
    int armed;            /* esp + 0x4c: the keys taken */
    int released;         /* esp + 0x78: the buttons seen up */
    int done;             /* esp + 0x74 */
    uint32_t rest;        /* esp + 0x58: the ticks summed (a dword, compared by its low half) */
    uint16_t k;           /* bx: the last key */
    /* port, with join_only: */
    uint32_t empty_since;  /* the clock when the list was last seen to have no race */
    int none;              /* it had none for 10 s */
    int ready;             /* the box is up and the presses made before are gone */
    int moved;             /* the player moved the selection */
    int fetched;           /* who is in `of` was asked */
    int address;           /* the address line is there: it is the item NEW's place, and the key A */
    int internet;          /* the internet line under it is there: the item INTERNET */
    int16_t waiting;       /* the line (NEW or INTERNET) whose dialog took a host: its race, once listed, is where the cursor goes (0 none) */
    int footer;            /* the item CANCEL is the screen's CANCEL */
    uint8_t of[NET_PICK_ADDRESS];
} Box;

/* port: the screen's CANCEL, the box's with `footer` */
static NetTileRect footer_cancel(void) { return net_tile_rect(NET_TILE_CANCEL); }

static int16_t spot_x(const Box *b, int16_t item) { return b->footer && item == CANCEL ? (int16_t)(footer_cancel().x + footer_cancel().w / 2) : SPOT_X[item]; }
static int16_t spot_y(const Box *b, int16_t item) { return b->footer && item == CANCEL ? (int16_t)(footer_cancel().y + footer_cancel().h / 2) : SPOT_Y[item]; }

/* port: the pointer still where move_to last put it for `item` */
static int pointer_left_there(const Box *b, const NetHostOps *o, int16_t item)
{
    return o->pointer_in_rect(o->ctx, spot_x(b, item), spot_x(b, item) + 1, spot_y(b, item), spot_y(b, item) + 1) != 0;
}

/* the pointer on the item CANCEL */
static int on_cancel(const Box *b, const NetHostOps *o)
{
    if (!b->footer) return o->pointer_in_rect(o->ctx, 0x21f, 0x230, 0xde, 0x13b) != 0;
    const NetTileRect r = footer_cancel();
    return o->pointer_in_rect(o->ctx, r.x, r.x + r.w, r.y, r.y + r.h) != 0;
}

/* port: the address line's spot (the item NEW's in the join box) and the rectangle that takes a click */
enum { ADDR_SPOT_X = 366, ADDR_SPOT_Y = 124, ADDR_X0 = 356, ADDR_X1 = 560, ADDR_Y0 = 114, ADDR_Y1 = 136,
       ADDR_PIC_X = 320, ADDR_PIC_Y = 112, ADDR_PIC_W = 320, ADDR_PIC_H = 48,
       INET_SPOT_Y = 146, INET_Y0 = 136, INET_Y1 = 158,   /* the internet line, under it in the same picture */
       FOOT_PIC_X = 358, FOOT_PIC_Y = 374, FOOT_PIC_W = 210, FOOT_PIC_H = 30 };   /* the line above the games list, right of the tile, and the list's caption at the box's foot */

static void move_to(const Box *b, const NetHostOps *o)
{
    if (b->address && b->selected == NEW) o->pointer_move_to(o->ctx, ADDR_SPOT_X, ADDR_SPOT_Y);
    else if (b->selected == INTERNET) o->pointer_move_to(o->ctx, ADDR_SPOT_X, INET_SPOT_Y);
    else o->pointer_move_to(o->ctx, spot_x(b, b->selected), spot_y(b, b->selected));
}

static void pick(Box *b, int16_t item)
{
    b->waiting = 0;   /* port: the player went elsewhere */
    b->previous = b->selected;
    b->selected = item;
    b->changed = 1;
}

static int no_new(const NetHostState *st) { return st->view != 0 || st->no_music != 0 || st->join_only != 0; }

/* port: the Multiplayer screen's box */
enum { JOIN_NAME = 145, NONE_AFTER = 1000, INFO_TOP = 0xf8, INFO_W = 0x160, INFO_H = 0xe0 };

static const uint8_t *entry_of(const Box *b, int32_t at) { return b->games->list + at * RACE_NET_GAME_SIZE; }

/* port: the Multiplayer screen's box: the race at `at` speaks another protocol number */
static int other_version(const Box *b, const NetHostState *st, int32_t at)
{
    return st->join_only && !net_protocol_matches(entry_of(b, at) + NET_PROTOCOL_IN_GAME, st->protocol);
}

/* a name too wide for the join box, its end given to "..." */
static void cut(char *name, size_t room, const NetHostOps *o)
{
    size_t n = strlen(name);
    while (n > 0 && o->text_width(o->ctx, name) > JOIN_NAME && n + 3 < room) {
        n--;
        while (n > 0 && name[n - 1] == ' ') n--;
        memcpy(name + n, "...", 4);
    }
}

/* the pointer's spots, the first one it is on taken (the rows all asked) */
static void follow(Box *b, const NetHostState *st, const NetHostOps *o)
{
    if (o->pointer_in_rect(o->ctx, 0x1c1, 0x1d9, 0xa9, 0xb7)) {
        if (b->selected != UP_ARROW) pick(b, UP_ARROW);
    } else if (o->pointer_in_rect(o->ctx, 0x1c1, 0x1d9, 0x15e, 0x16e)) {
        if (b->selected != DOWN_ARROW) pick(b, DOWN_ARROW);
    } else if (o->pointer_in_rect(o->ctx, 0x16c, 0x17d, 0xd3, 0x147) && !no_new(st)) {
        if (b->selected != NEW) pick(b, NEW);
    } else if (b->address && o->pointer_in_rect(o->ctx, ADDR_X0, ADDR_X1, ADDR_Y0, ADDR_Y1)) {
        if (b->selected != NEW) pick(b, NEW);
    } else if (b->internet && o->pointer_in_rect(o->ctx, ADDR_X0, ADDR_X1, INET_Y0, INET_Y1)) {
        if (b->selected != INTERNET) pick(b, INTERNET);
    } else if (on_cancel(b, o)) {
        if (b->selected != CANCEL) pick(b, CANCEL);
    } else {
        for (int16_t i = 1; i <= ROWS; i++) {
            const int16_t top = (int16_t)(0xba + ROW_LINE * (i - 1)), bottom = (int16_t)(0xcd + ROW_LINE * (i - 1));
            if (o->pointer_in_rect(o->ctx, 0x17f, 0x21e, top, bottom) && i != b->selected
                && i <= b->games->count - b->scroll)
                pick(b, i);
        }
    }
}

static void blit(const NetHostState *st, const NetHostOps *o, const char *tag)
{
    o->blit_own(o->ctx, o->shape(o->ctx, st->bank, tag));
}

/* the lit tag of the arrows, New and Cancel */
static void item_lit(const Box *b, const NetHostState *st, const NetHostOps *o)
{
    if (b->selected == UP_ARROW) blit(st, o, "Arl1");
    else if (b->selected == DOWN_ARROW) blit(st, o, "Arl2");
    else if (b->selected == NEW && !b->address) blit(st, o, "Newl");
    else if (b->selected == CANCEL && !b->footer) blit(st, o, "Cacl");
}

/* the eight rows from the scroll on, the picked one lit once the box is nearly open */
static void rows(const Box *b, const NetHostState *st, const NetHostOps *o)
{
    char name[0x60];  /* the original's is 20 bytes on its stack */
    int16_t y = ROW_Y;
    for (int16_t row = 0; row < ROWS; row++) {
        const int32_t at = row + b->scroll;
        if (at >= b->games->count) continue;
        strcpy(name, (const char *)b->games->list + at * RACE_NET_GAME_SIZE);
        if (o->text_width(o->ctx, name) > WIDE_NAME) text_lower(name);
        if (st->join_only) cut(name, sizeof name, o);
        if (row + 1 == b->selected) {
            if (b->step > 6) o->text_select(o->ctx, 1);
            o->text_fit(o->ctx, name, ROW_X, y, ROW_WIDTH);
            o->text_select(o->ctx, 0);
        } else {
            o->text_fit(o->ctx, name, ROW_X, y, ROW_WIDTH);
        }
        y = (int16_t)(y + ROW_LINE);
    }
}

static void present(const NetHostState *st, const NetHostOps *o)
{
    o->select_default(o->ctx);
    o->lock(o->ctx);
    o->blit_own(o->ctx, (const uint8_t *)(intptr_t)o->picture_shape(o->ctx, st->screen));
    o->unlock(o->ctx);
    o->flip(o->ctx);
}

/* port: under the tile, who is in the picked race (asked as soon as it is picked and again as the games are) or, with none found, what
 * to check */
static void join_info(Box *b, const NetHostState *st, const NetHostOps *o)
{
    int again = 0;
    if ((int16_t)b->rest > ASK_AGAIN) {
        again = 1;
        b->rest = 0;
        o->ticks(o->ctx);
    }
    o->restore(o->ctx, o->picture_shape(o->ctx, b->under), 0, INFO_TOP);
    if (b->selected >= 1 && b->selected <= ROWS && b->selected + b->scroll <= b->games->count) {
        if (other_version(b, st, b->scroll + b->selected - 1)) {
            o->info(o->ctx, NET_BOX_OTHER_VERSION);
            return;
        }
        const uint8_t *const address = entry_of(b, b->scroll + b->selected - 1) + RACE_NET_GAME_ADDRESS;
        if (again || !b->fetched || memcmp(b->of, address, NET_PICK_ADDRESS) != 0) {
            memcpy(b->of, address, NET_PICK_ADDRESS);
            b->fetched = 1;
            o->players_fetch(o->ctx, b->of);
        }
        o->info(o->ctx, NET_BOX_RACERS);
    } else {
        o->info(o->ctx, b->none ? NET_BOX_CHECK : NET_BOX_NOTHING);
    }
}

/* one pass of the box (all its opening steps while it opens) */
static void draw(Box *b, NetHostState *st, const NetHostOps *o)
{
    do {
        if (b->step == 1) o->sound(o->ctx, CHIME);
        if (b->step < SHOWN) o->deadline_set(o->ctx, STEP_WAIT);
        o->select(o->ctx, st->screen);
        blit(st, o, "Box1");
        if (st->join_only) o->cover_new(o->ctx);
        item_lit(b, st, o);
        if (b->footer) o->cancel(o->ctx, b->selected == CANCEL);
        o->text_select(o->ctx, 0);
        rows(b, st, o);
        if (st->join_only) {
            if (b->games->count != 0) b->empty_since = o->now(o->ctx), b->none = 0;
            else if (o->now(o->ctx) - b->empty_since >= NONE_AFTER) b->none = 1;
            if (b->games->count == 0) o->status(o->ctx, b->none);
        }
        if (b->step < SHOWN) {
            o->blit_masked(o->ctx, o->shape(o->ctx, st->bank, FRAME[b->step]));
            if (b->step > 5) item_lit(b, st, o);
        }
        if (b->step < OPENED) b->step++;
        if (st->join_only) {
            join_info(b, st, o);
            if (b->address) {
                o->restore(o->ctx, o->picture_shape(o->ctx, b->above), ADDR_PIC_X, ADDR_PIC_Y);
                o->restore(o->ctx, o->picture_shape(o->ctx, b->foot), FOOT_PIC_X, FOOT_PIC_Y);
                o->address_line(o->ctx, b->selected == NEW);
                if (b->internet) o->internet_line(o->ctx, b->selected == INTERNET);
            }
        } else if ((int16_t)b->rest > ASK_AGAIN) {
            if (b->selected >= 1 && b->selected <= ROWS) {
                o->restore(o->ctx, o->picture_shape(o->ctx, b->under), 0, 0xb9);
                o->players_draw(o->ctx, b->games->list + (b->selected - 1) * RACE_NET_GAME_SIZE + RACE_NET_GAME_ADDRESS);
            }
            b->rest = 0;
            o->ticks(o->ctx);
        } else {
            o->restore(o->ctx, o->picture_shape(o->ctx, b->under), 0, 0xb9);
        }
        present(st, o);
        if (b->step > SHOWN) o->pointer_show(o->ctx);
        if (b->step < SHOWN) while (!o->deadline_passed(o->ctx)) {}
        if (b->step == SHOWN) {
            b->armed = 0;
            st->key = 0;
        }
    } while (b->step < OPENED);
    b->changed = 0;
}

static void to(Box *b, int16_t item);
static void to_race(Box *b, int32_t at);

/* port: the cursor, still on the line whose dialog took a host, goes to that host's race once it is listed */
static void to_saved_host(Box *b, const NetHostOps *o)
{
    if (b->waiting == 0 || b->selected != b->waiting || o->saved_host == NULL) return;
    for (int32_t at = 0; at < b->games->count; at++) {
        if (o->saved_host(o->ctx, entry_of(b, at) + RACE_NET_GAME_ADDRESS)) {
            b->waiting = 0;
            to_race(b, at);
            move_to(b, o);
            return;
        }
    }
}

/* every 200 ticks the games asked again; a row past them goes to the last, or Cancel */
static void ask_again(Box *b, const NetHostState *st, const NetHostOps *o)
{
    const int16_t sel = b->selected;
    RaceNetGames *const asked = o->games(o->ctx, TIMEOUT);
    if (asked != NULL) b->games = asked;   /* port: the list kept when the service gives none (it did when the box opened) */
    if (b->games->count != 0) port_log("mark:game_listed\n");   /* port: the test harness's guest waits for it before picking the game */
    if (sel >= 1 && sel <= ROWS && sel > b->games->count) b->selected = b->games->count != 0 ? b->games->count : CANCEL;
    /* port: a race that shows up in the join box is the one picked, unless the player went somewhere else */
    if (st->join_only && !b->moved && b->selected == CANCEL && b->games->count != 0 && pointer_left_there(b, o, CANCEL)) b->selected = b->previous = 1, move_to(b, o);   /* the pointer with it: it lights what it is on */
    to_saved_host(b, o);
    b->changed = 1;
}

/* port: the address's dialog, or the internet game's; a saved address or a taken host starts the search over, as a box just opened */
static void ask(Box *b, const NetHostOps *o, int (*dialog)(void *ctx), int16_t line)
{
    b->waiting = 0;
    if (dialog(o->ctx)) b->empty_since = o->now(o->ctx), b->none = 0, b->waiting = line;
    b->changed = 1;
    o->forget(o->ctx);
}

static void choose(Box *b, const NetHostState *st, const NetHostOps *o)
{
    if (!b->armed) return;
    o->pointer_click(o->ctx);
    if (st->buttons == 2) {
        b->done = 1;
    } else if (b->selected == UP_ARROW) {
        if (b->scroll > 0) b->changed = 1, b->scroll--;
    } else if (b->selected == DOWN_ARROW) {
        if (b->scroll < b->games->count - ROWS) b->changed = 1, b->scroll++;
    } else if (b->selected >= 1 && b->selected <= ROWS) {
        if (b->scroll + b->selected <= b->games->count && !other_version(b, st, b->scroll + b->selected - 1)) b->done = 1;
    } else if (b->selected == NEW && b->address) {
        ask(b, o, o->address, NEW);
    } else if (b->selected == INTERNET) {
        ask(b, o, o->internet, INTERNET);
    } else if (b->selected == NEW || b->selected == CANCEL) {
        b->done = 1;
    }
    b->armed = 0;
    b->released = 0;
    b->rest = 0;
    o->ticks(o->ctx);
}

/* Left: to New, or from Cancel back */
static void left(Box *b, const NetHostState *st, const NetHostOps *o)
{
    if (b->selected == CANCEL) {
        o->pointer_off(o->ctx);
        if (b->selected != b->previous) b->selected = b->previous;
        else if (b->games->count != 0) b->selected = 1;
        else if (!no_new(st) || b->address) b->selected = NEW;
    } else if (b->selected != NEW && (!no_new(st) || b->address)) {
        o->pointer_off(o->ctx);
        b->previous = b->selected;
        b->selected = NEW;
    }
}

/* Right: to Cancel, or from New back */
static void right(Box *b, const NetHostOps *o)
{
    if (b->selected == NEW) {
        o->pointer_off(o->ctx);
        if (b->selected != b->previous) b->selected = b->previous;
        else b->selected = b->games->count != 0 ? 1 : CANCEL;
    } else {
        o->pointer_off(o->ctx);
        if (b->selected != CANCEL) b->previous = b->selected, b->selected = CANCEL;
    }
}

/* Up / Down in the list (the arrows scroll it) */
static void up_down(Box *b, uint16_t k, const NetHostOps *o)
{
    if (b->selected == NEW || b->selected == CANCEL) return;
    o->pointer_off(o->ctx);
    if (k == UP) {
        if (b->selected > 0) {
            if (b->selected > 1 || b->scroll != 0) b->selected--;
        } else if (b->scroll > 0) {
            b->scroll--;
        }
    } else if (b->selected < DOWN_ARROW) {
        if (b->selected < b->games->count) b->selected++;
    } else if (b->scroll < b->games->count - ROWS) {
        b->scroll++;
    }
}

/* port, join_only: Up / Down walk the address line, the internet line, the races (the list scrolled to keep the picked one shown) and CANCEL, round */
static void to(Box *b, int16_t item)
{
    if (item != b->selected) b->previous = b->selected, b->selected = item;
}

static void to_race(Box *b, int32_t at)
{
    b->scroll = (int16_t)(at < b->scroll ? at : at >= b->scroll + ROWS ? at - ROWS + 1 : b->scroll);
    to(b, (int16_t)(at - b->scroll + 1));
}

static void join_up_down(Box *b, uint16_t k, const NetHostOps *o)
{
    const int32_t count = b->games->count;
    const int16_t s = b->selected;
    if (s == UP_ARROW || s == DOWN_ARROW) {   /* the pointer's: they scroll, as the original's */
        up_down(b, k, o);
        return;
    }
    o->pointer_off(o->ctx);
    if (s >= 1 && s <= ROWS) {
        const int32_t at = b->scroll + s - 1 + (k == UP ? -1 : 1);
        if (at >= 0 && at < count) to_race(b, at);
        else to(b, k == DOWN ? CANCEL : b->internet ? INTERNET : b->address ? NEW : CANCEL);
    } else if (s == CANCEL && k == DOWN) {
        if (b->address) to(b, NEW);
        else if (count != 0) to_race(b, 0);
    } else if (s == CANCEL) {
        if (count != 0) to_race(b, count - 1);
        else if (b->internet) to(b, INTERNET);
        else if (b->address) to(b, NEW);
    } else if (s == NEW && k == DOWN && b->internet) {
        to(b, INTERNET);
    } else if (s == INTERNET && k == UP) {
        to(b, NEW);
    } else if (k == DOWN) {   /* from the last line */
        if (count != 0) to_race(b, 0);
        else to(b, CANCEL);
    } else {
        to(b, CANCEL);
    }
}

static void step_keys(Box *b, const NetHostState *st, const NetHostOps *o)
{
    const uint16_t k = b->k;
    if (k == ESCAPE) {
        b->done = 1;
    } else if (k == LEFT || k == RIGHT || k == UP || k == DOWN) {
        b->moved = 1;
        b->waiting = 0;
        if (k == LEFT) left(b, st, o);
        else if (k == RIGHT) right(b, o);
        else if (st->join_only) join_up_down(b, k, o);
        else up_down(b, k, o);
        move_to(b, o);
        b->changed = 1;
    }
    b->armed = 0;
    b->rest = 0;
    o->ticks(o->ctx);
}

static void input(Box *b, NetHostState *st, const NetHostOps *o)
{
    if (!b->armed) {
        b->rest += (uint32_t)o->ticks(o->ctx);
        if ((int16_t)b->rest > REST) b->armed = 1;
    }
    /* port: the join box reads the buttons with the pointer hidden too, and a button held is no click until it has been seen up (the original takes one
     * held for 15 ticks as a new one: kept only to repeat the arrows) */
    if (st->pointer_active || st->join_only) st->buttons = (int16_t)o->pointer_buttons(o->ctx);
    if (st->buttons == 0) b->released = 1;
    if (!b->released && (!st->join_only || b->selected == UP_ARROW || b->selected == DOWN_ARROW)) {
        b->rest += (uint32_t)o->ticks(o->ctx);
        if ((int16_t)b->rest > REST) b->released = 1;
    }
    o->pointer_activate_if_moved(o->ctx);
    o->music(o->ctx);
    b->k = (uint16_t)o->key(o->ctx);
    if (b->k == 0) {
        if (st->key != 0) b->armed = 1, b->k = (uint16_t)st->key;
        st->key = 0;
    }
    if (st->buttons == 2 && b->released) b->selected = CANCEL, b->armed = 1, b->k = ENTER;
    if (b->address && b->armed && (b->k == 'a' || b->k == 'A')) {
        ask(b, o, o->address, NEW);
        b->armed = 0, b->released = 0, b->rest = 0, b->k = 0;
        o->ticks(o->ctx);
    } else if (b->k == SPACE || b->k == ENTER || (st->buttons != 0 && b->released)) choose(b, st, o);
    else if (b->k != 0 && b->armed) step_keys(b, st, o);
    else if (b->k == 0) b->armed = 1;
}

/* the box closed in seven steps, the screen put back */
static void close_box(const Box *b, const NetHostState *st, const NetHostOps *o)
{
    o->sound(o->ctx, CHIME);
    for (int16_t s = 6; s >= 0; s--) {
        o->deadline_set(o->ctx, STEP_WAIT);
        o->select(o->ctx, st->screen);
        o->blit_masked(o->ctx, o->shape(o->ctx, st->bank, FRAME[s + 1]));
        present(st, o);
        while (!o->deadline_passed(o->ctx)) {}
    }
    o->deadline_set(o->ctx, WAIT);
    if (st->join_only) {   /* port: what was under the tile goes with the box */
        o->select(o->ctx, st->screen);
        if (b->footer) o->cancel(o->ctx, 0);
        o->restore(o->ctx, o->picture_shape(o->ctx, b->under), 0, INFO_TOP);
        if (b->address) {
            o->restore(o->ctx, o->picture_shape(o->ctx, b->above), ADDR_PIC_X, ADDR_PIC_Y);
            o->restore(o->ctx, o->picture_shape(o->ctx, b->foot), FOOT_PIC_X, FOOT_PIC_Y);
        }
    }
    if (b->address) o->picture_free(o->ctx, b->above), o->picture_free(o->ctx, b->foot);
    o->picture_free(o->ctx, b->under);
    o->select(o->ctx, st->screen);
    o->restore(o->ctx, o->picture_shape(o->ctx, b->behind), 0x166, 0x6c);
    o->select_default(o->ctx);
    o->blit_own(o->ctx, (const uint8_t *)(intptr_t)o->picture_shape(o->ctx, st->screen));
    o->flip(o->ctx);
    o->pointer_show(o->ctx);
    o->picture_free(o->ctx, b->behind);
    o->clip(o->ctx, 0, 0, 0x280, 0x1e0);
}

/* 00453ef4 */
int32_t net_host_join(NetHostState *st, const NetHostOps *ops)
{
    Box b = { .selected = NEW, .previous = NEW, .step = 1, .changed = 1 };
    b.behind = ops->picture_new(ops->ctx, 0xd2, 0x10a, 0);
    b.under = ops->picture_new(ops->ctx, st->join_only ? INFO_W : 0x104, st->join_only ? INFO_H : 0xf0, 0);
    ops->select(ops->ctx, st->screen);
    ops->save(ops->ctx, ops->picture_shape(ops->ctx, b.under), 0, st->join_only ? INFO_TOP : 0xb9);
    ops->save(ops->ctx, ops->picture_shape(ops->ctx, b.behind), 0x166, 0x6c);
    b.address = st->join_only && ops->address != NULL && ops->address_line != NULL;
    b.internet = b.address && ops->internet != NULL && ops->internet_line != NULL;
    b.footer = st->join_only && ops->cancel != NULL;
    if (b.address) {
        b.above = ops->picture_new(ops->ctx, ADDR_PIC_W, ADDR_PIC_H, 0);
        ops->save(ops->ctx, ops->picture_shape(ops->ctx, b.above), ADDR_PIC_X, ADDR_PIC_Y);
        b.foot = ops->picture_new(ops->ctx, FOOT_PIC_W, FOOT_PIC_H, 0);
        ops->save(ops->ctx, ops->picture_shape(ops->ctx, b.foot), FOOT_PIC_X, FOOT_PIC_Y);
    }
    if (no_new(st)) b.selected = b.previous = CANCEL;
    b.games = ops->games(ops->ctx, TIMEOUT);
    if (b.games == NULL) {   /* port: no network service (00442684's NULL after its "BUG: init network service FAILED", its UDP port taken, say): the box is not opened and the screen is left, as Cancel does; the original read the NULL's count */
        port_log("net_host: no network service: the games box is not opened\n");
        if (b.address) ops->picture_free(ops->ctx, b.above), ops->picture_free(ops->ctx, b.foot);
        ops->picture_free(ops->ctx, b.under);
        ops->picture_free(ops->ctx, b.behind);
        return 0;
    }
    if (b.games->count != 0) b.selected = b.previous = 1, port_log("mark:game_listed\n");
    if (!st->join_only) ops->clip(ops->ctx, 0x166, 0xa0, 0x237, 0x176);
    else b.empty_since = ops->now(ops->ctx);
    move_to(&b, ops);
    ops->ticks(ops->ctx);
    while (!b.done) {
        follow(&b, st, ops);
        b.rest += (uint32_t)ops->ticks(ops->ctx);
        if ((int16_t)b.rest > ASK_AGAIN) ask_again(&b, st, ops);
        if (b.changed) draw(&b, st, ops);
        if (st->join_only && !b.ready) {   /* port: the click that opened the box, or one made while it opened, is not one on it */
            ops->forget(ops->ctx);
            b.ready = 1;
        }
        input(&b, st, ops);
    }
    close_box(&b, st, ops);
    if (b.selected == CANCEL || b.k == ESCAPE) return 0;
    if (b.selected == NEW && !b.address) return ops->host(ops->ctx, st->name) != 0;
    if (st->join_only) {
        if (b.selected < 1 || b.selected > ROWS || b.scroll + b.selected > b.games->count) return 0;
        const uint8_t *const e = entry_of(&b, b.scroll + b.selected - 1);
        memcpy(st->pick->address, e + RACE_NET_GAME_ADDRESS, NET_PICK_ADDRESS);
        size_t n = 0;
        for (; n + 1 < NET_PICK_NAME && n < RACE_NET_GAME_TEXT - 1 && e[n] != 0; n++) st->pick->name[n] = (char)e[n];
        st->pick->name[n] = '\0';
        return 1;
    }
    if (b.selected >= 1 && b.selected <= ROWS)
        return ops->connect(ops->ctx, b.games->list + (b.scroll + b.selected - 1) * RACE_NET_GAME_SIZE + RACE_NET_GAME_ADDRESS);
    return 0;
}

/* 00432e90 */
void net_kick(int16_t german, int32_t player, const NetKickOps *ops)
{
    const char *const text = german != 0 ? "Spieler ausschlie\xe1" "en?" : "Kick this player out ?";  /* 004af7f4 with 0xe1 / 004af80c */
    if ((int16_t)ops->yes_no(ops->ctx, text) != 0) ops->drop(ops->ctx, (int16_t)player);
}

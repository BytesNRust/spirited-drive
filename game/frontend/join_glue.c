/* port: see join_glue.h */
#include "game/frontend/join_glue.h"

#include "game/frontend/menu_glue_private.h"

#include "game/frontend/content_dialog_glue.h"
#include "game/frontend/join_connect.h"
#include "game/frontend/join_form.h"
#include "game/frontend/join_screen.h"
#include "game/frontend/link_game.h"
#include "game/frontend/link_sync.h"
#include "game/frontend/net_texts.h"
#include "game/frontend/ui_kit_metrics.h"
#include "game/net/net_address.h"
#include "game/net/net_invite.h"
#include "third_party/monocypher/monocypher.h"

#include <stdio.h>
#include <string.h>

/* the right column, where the screen says what went wrong (notes/join-redesign-ux-review-2026-12-07.md, 4) */
enum { SAY_X = 362, SAY_Y = 150, SAY_LINE = 18, SAY_RIGHT = 630, ESCAPE_KEY = 0x1b };

typedef enum { SAY_NOTHING, SAY_TYPE_IP, SAY_NOT_IP, SAY_NOT_PORT, SAY_NOT_KEY, SAY_CONNECTING, SAY_NOT_THERE, SAY_OTHER_VERSION, SAY_NO_NETWORK } Say;

static JoinForm form;   /* the session's: the key in memory only */
static int loaded;

typedef struct Glue {
    const JoinGlueOps *o;
    int watching;
    NetPick *pick;
    Say say;
    int drawn;   /* what is on the screen is drawn_focus / drawn_internet / drawn_say's: 0 after a dialog or the box covered it */
    JoinItem drawn_focus;
    int drawn_internet;
    Say drawn_say;
} Glue;

/* --- drawing --- */

static void words(const char *text, int32_t x, int32_t y, TextStyle style)
{
    text_select(style);
    text_draw_smooth(text, x, y, 3, 4);   /* the tiles' own words' size */
}

static int32_t row_y(JoinItem item) { return join_screen_rect(item).y; }

enum { FOOT_INK_X = 9, FOOT_TEXT_Y = 441 };   /* FOOT_INK_X: where the CD's DONE's ink starts on the other screens (measured on Controls Setup's) */
/* FOOT_TEXT_Y: the letters on the CD's CANCEL's line: its capitals rows 446..456 (measured on the Host and Join screens) */

void join_glue_foot_word(const char *word, int lit)
{
    int left = 0, right = 0;
    if (!text_ink_x_scaled(word, UI_ITEM_NUM, UI_ITEM_DEN, &left, &right)) left = 0;
    text_select(lit ? TEXT_YELLOW : TEXT_RED);   /* red, yellow with the focus: Control Central's RACE, the other screens' DONE */
    text_draw_smooth_no_rim(word, FOOT_INK_X - left, FOOT_TEXT_Y, UI_ITEM_NUM, UI_ITEM_DEN);   /* no white rim (owner) */
}

static void field(JoinItem item, NetText label, const char *value, int dim, JoinItem focus)
{
    const int lit = item == focus;
    words(net_text_of(label, 0), JOIN_LABEL_X, row_y(item), lit ? TEXT_YELLOW : TEXT_CREAM);
    words(value, JOIN_VALUE_X, row_y(item), dim ? TEXT_DIM : lit ? TEXT_YELLOW : TEXT_CREAM);
}

/* port: the width of the first n bytes of a message in the tiles' words' size */
static int said_width(void *ctx, const char *text, size_t n)
{
    char part[96];
    (void)ctx;
    if (n >= sizeof part) n = sizeof part - 1;
    memcpy(part, text, n);
    part[n] = 0;
    return text_width_scaled(part, 3, 4);
}

/* a message from SAY_X to the screen's right margin, broken at spaces into as many lines as it takes; the y under the last line */
static int32_t say_lines(const char *text, int32_t y, TextStyle style)
{
    while (*text != 0) {
        char line[96];
        size_t n = net_text_fit(text, SAY_RIGHT - SAY_X, said_width, NULL);
        if (n >= sizeof line) n = sizeof line - 1;
        memcpy(line, text, n);
        line[n] = 0;
        words(line, SAY_X, y, style);
        y += SAY_LINE;
        text += n;
        while (*text == ' ') text++;
    }
    return y;
}

static void said(Say say)
{
    static const NetText FIRST[] = { [SAY_TYPE_IP] = NET_TEXT_TYPE_IP, [SAY_NOT_IP] = NET_TEXT_NOT_IP, [SAY_NOT_PORT] = NET_TEXT_NOT_PORT,
                                      [SAY_NOT_KEY] = NET_TEXT_NOT_KEY, [SAY_CONNECTING] = NET_TEXT_CONNECTING,
                                      [SAY_NOT_THERE] = NET_TEXT_NOT_THERE, [SAY_OTHER_VERSION] = NET_TEXT_OTHER_VERSION,
                                      [SAY_NO_NETWORK] = NET_TEXT_NO_NETWORK };
    if (say == SAY_NOTHING) return;
    const int german = resource_german();
    const int32_t y = say_lines(net_text_of(FIRST[say], german), SAY_Y, say == SAY_CONNECTING ? TEXT_CREAM : TEXT_RED);
    if (say == SAY_NOT_THERE) say_lines(net_text_of(NET_TEXT_NOT_THERE_CHECK, german), y, TEXT_CREAM);
    if (say == SAY_OTHER_VERSION) say_lines(net_text_of(NET_TEXT_UPDATE_LATEST, german), y, TEXT_CREAM);
}

static void draw_all(Glue *g, JoinItem focus, int internet)
{
    char ip[JOIN_IP_MAX + 1], port[JOIN_PORT_MAX + 1], key[JOIN_KEY_MAX + 1], type[32];
    int placeholder = 0;   /* the form's word for a value not typed yet: drawn cream all the same, as every value that can be edited (owner) */
    g->o->backdrop(g->o->ctx, focus == JOIN_ITEM_CANCEL);
    ea_select(ea_screen());
    const char *const kind = net_text_of(internet ? NET_TEXT_INTERNET : NET_TEXT_LAN, 0);
    if (focus == JOIN_ITEM_TYPE) snprintf(type, sizeof type, "< %s >", kind);   /* the arrows only on the row with the focus */
    else snprintf(type, sizeof type, "%s", kind);
    field(JOIN_ITEM_TYPE, NET_TEXT_CONNECTION_TYPE, type, 0, focus);
    join_form_ip_shown(&form, ip, &placeholder);
    join_form_port_shown(&form, port, &placeholder);
    field(JOIN_ITEM_IP, NET_TEXT_HOST_IP, ip, 0, focus);
    field(JOIN_ITEM_PORT, NET_TEXT_PORT, port, 0, focus);
    if (internet) {
        join_form_key_shown(&form, key);
        field(JOIN_ITEM_KEY, NET_TEXT_KEY, key, 0, focus);
    } else {
        words(net_text_of(NET_TEXT_SEARCH_RACES, 0), JOIN_LABEL_X, row_y(JOIN_ITEM_SEARCH), focus == JOIN_ITEM_SEARCH ? TEXT_YELLOW : TEXT_CREAM);
    }
    join_glue_foot_word(net_text_of(NET_TEXT_CONNECT, 0), focus == JOIN_ITEM_CONNECT);
    said(g->say);
    text_select(TEXT_CREAM);
    ea_select_default();
    g->o->present(g->o->ctx);
}

/* --- the screen's ops --- */

static void j_draw(void *ctx, JoinItem focus, int internet)
{
    Glue *const g = ctx;
    if (g->drawn && focus == g->drawn_focus && internet == g->drawn_internet && g->say == g->drawn_say) return;
    g->drawn = 1, g->drawn_focus = focus, g->drawn_internet = internet, g->drawn_say = g->say;
    draw_all(g, focus, internet);
}

static void j_idle(void *ctx)
{
    (void)ctx;
    pointer_activate_if_moved();
    menu_audio_music_service();
}

static void j_forget(void *ctx) { (void)ctx; pointer_forget_presses(); }
static int32_t j_key(void *ctx) { (void)ctx; return input_get_key(); }

static void j_type(void *ctx, int internet)
{
    Glue *const g = ctx;
    join_form_set_type(&form, internet ? JOIN_INTERNET : JOIN_LAN);
    g->say = SAY_NOTHING;
}

/* a field's line with ':' or '#' in it is a paste of the whole address: all three filled, or nothing */
static int pasted(const char *text, size_t n, char sep)
{
    return memchr(text, sep, n) != NULL || memchr(text, '#', n) != NULL;
}

static int take_ip(void *ctx, const char *text, size_t n, char out[NET_ADDRESS_TEXT])
{
    (void)ctx;
    out[0] = '\0';
    if (pasted(text, n, ':')) return join_form_paste(&form, text, n) == JOIN_OK;
    JoinForm f = form;
    char canon[NET_ADDRESS_TEXT];
    const int ok = join_form_set_ip(&f, text, n) && (f.at[f.type].ip[0] == '\0' || net_address_parse(text, n, canon));
    if (ok) form = f;
    crypto_wipe(&f, sizeof f);
    return ok;
}

static int take_port(void *ctx, const char *text, size_t n, char out[NET_ADDRESS_TEXT])
{
    (void)ctx;
    out[0] = '\0';
    if (pasted(text, n, '.')) return join_form_paste(&form, text, n) == JOIN_OK;
    JoinForm f = form;
    const int ok = join_form_set_port(&f, text, n) && join_form_port(&f) != 0;
    if (ok) form = f;
    crypto_wipe(&f, sizeof f);
    return ok;
}

static int take_key(void *ctx, const char *text, size_t n, char out[NET_ADDRESS_TEXT])
{
    (void)ctx;
    out[0] = '\0';
    if (pasted(text, n, '.')) return join_form_paste(&form, text, n) == JOIN_OK;
    JoinForm f = form;
    uint8_t key[NET_INVITE_BYTES];
    const int ok = join_form_set_key(&f, text, n) && (f.key[0] == '\0' || net_invite_parse(key, text, n));
    if (ok) form = f;
    crypto_wipe(&f, sizeof f);
    crypto_wipe(key, sizeof key);
    return ok;
}

static int j_edit(void *ctx, JoinItem item, int internet)
{
    Glue *const g = ctx;
    const int german = resource_german();
    JoinAddress *const at = &form.at[form.type];
    g->say = SAY_NOTHING;
    if (item == JOIN_ITEM_IP)
        glue_field_box("host_ip", net_text_of(NET_TEXT_HOST_IP, german), net_text_of(NET_TEXT_NOT_IP, german), at->ip, take_ip, g);
    else if (item == JOIN_ITEM_PORT)
        glue_field_box("port", net_text_of(NET_TEXT_PORT, german), net_text_of(NET_TEXT_NOT_PORT, german), at->port, take_port, g);
    else if (item == JOIN_ITEM_KEY)
        glue_field_box("key", net_text_of(NET_TEXT_KEY, german), net_text_of(NET_TEXT_NOT_KEY, german), "", take_key, g);   /* a key is typed anew: never shown whole */
    (void)internet;
    g->drawn = 0;
    port_log("mark:join_edit_done\n");   /* port (test harness): the walks send the next key on it */
    return form.type == JOIN_INTERNET;   /* a pasted IP:PORT#KEY turns it */
}

static int32_t j_search(void *ctx)
{
    Glue *const g = ctx;
    g->say = SAY_NOTHING;
    const int picked = g->o->box(g->o->ctx, g->watching, g->pick) != 0;
    g->drawn = 0;
    return picked;
}

/* --- CONNECT --- */

static void c_ask(void *ctx, const char *line) { (void)ctx; link_game_saved_host(line); }
static RaceNetGames *c_games(void *ctx, int32_t timeout) { (void)ctx; return link_games(timeout); }
static uint32_t c_now(void *ctx) { (void)ctx; return timer_ticks(); }

/* Escape gives up the wait (the screen's pump runs meanwhile) */
static int c_cancelled(void *ctx)
{
    (void)ctx;
    j_idle(NULL);
    return input_get_key() == ESCAPE_KEY || link_esc() != 0;
}

static Say error_said(JoinError e)
{
    switch (e) {
    case JOIN_NO_IP: return SAY_TYPE_IP;
    case JOIN_BAD_IP: return SAY_NOT_IP;
    case JOIN_BAD_PORT: return SAY_NOT_PORT;
    case JOIN_BAD_KEY: return SAY_NOT_KEY;
    default: return SAY_NOTHING;
    }
}

static int32_t j_connect(void *ctx, int internet)
{
    static const char *const RESULT[] = { "cancelled", "found", "no_answer", "other_version" };
    Glue *const g = ctx;
    char line[NET_ADDRESS_TEXT];
    join_form_set_type(&form, internet ? JOIN_INTERNET : JOIN_LAN);
    const JoinError e = join_form_connect(&form, line);
    if (e != JOIN_OK) {
        port_log("mark:join_connect=refused\n");   /* never the line: it may hold the key */
        g->say = error_said(e);
        return 0;
    }
    link_game.view = (int16_t)(g->watching != 0);
    if (link_games(0) == NULL) {
        crypto_wipe(line, sizeof line);
        g->say = SAY_NO_NETWORK;
        return 0;
    }
    g->say = SAY_CONNECTING;
    j_draw(g, JOIN_ITEM_CONNECT, internet);
    const JoinConnectOps ops = { c_ask, c_games, c_now, c_cancelled, net_address_is, g };
    const JoinConnect r = join_connect(line, link_protocol(), &ops, g->pick);
    crypto_wipe(line, sizeof line);
    port_log("mark:join_connect=%s\n", RESULT[r == JOIN_CONNECT_FOUND ? 1 : r == JOIN_CONNECT_NO_ANSWER ? 2 : r == JOIN_CONNECT_OTHER_VERSION ? 3 : 0]);
    g->say = r == JOIN_CONNECT_NO_ANSWER ? SAY_NOT_THERE : r == JOIN_CONNECT_OTHER_VERSION ? SAY_OTHER_VERSION : SAY_NOTHING;
    if (r != JOIN_CONNECT_FOUND) return 0;
    if (!join_form_save(&form)) port_log("net: the address could not be kept\n");
    return 1;
}

int join_glue_pick(int watching, const JoinGlueOps *o, NetPick *pick)
{
    if (!loaded) join_form_load(&form), loaded = 1;
    Glue g = { o, watching, pick, SAY_NOTHING, 0, JOIN_ITEMS, 0, SAY_NOTHING };
    const JoinScreenOps ops = { move_to, in_rect, j_key, buttons, j_draw, sound, j_idle, j_forget, j_type, j_edit, j_search, j_connect, &g };
    port_log("mark:screen=join\n");   /* port (test harness): the walks wait for it */
    return join_screen_run(form.type == JOIN_INTERNET, &ops) == JOIN_SCREEN_RACE;
}

void join_glue_forget(void)
{
    join_form_clear(&form);
    loaded = 0;
}

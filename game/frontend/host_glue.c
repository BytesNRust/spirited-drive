/* port: see host_glue.h */
#include "game/frontend/host_glue.h"

#include "game/frontend/menu_glue_private.h"

#include "game/frontend/content_dialog_glue.h"
#include "game/frontend/host_port.h"
#include "game/frontend/host_screen.h"
#include "game/frontend/join_glue.h"
#include "game/frontend/net_texts.h"
#include "game/net/net_udp.h"

#include <stdio.h>
#include <string.h>

/* the right column, where the screen says what went wrong and an internet race's hint: the Join screen's (join_glue.c) */
enum { SAY_X = 362, SAY_Y = 150, SAY_LINE = 18 };

typedef enum { SAY_NOTHING, SAY_NOT_PORT, SAY_FAILED } Say;

static int session_internet;   /* the type chosen last in this session */
static int session_port[2];    /* each type's port this session: the saved one at first, 0 until read */
static int fixed_port;         /* the command line's port (--net-port): every race is bound to it, so it is shown; PORT's dialog still
                                * edits the type's saved port, for a game started without it. 0 none */
static int fixed_internet;     /* the command line's key (--net-key): every race is that internet one */

typedef struct Glue {
    const HostGlueOps *o;
    char ip[NET_UDP_IP_TEXT];
    Say say;
    int drawn;   /* what is on the screen is drawn_focus / drawn_internet / drawn_say's: 0 after a dialog covered it */
    HostItem drawn_focus;
    int drawn_internet;
    Say drawn_say;
} Glue;

static int port_of(int internet)
{
    if (fixed_port != 0) return fixed_port;
    if (session_port[internet] == 0) session_port[internet] = host_port_saved(internet);
    return session_port[internet];
}

/* --- drawing --- */

static void words(const char *text, int32_t x, int32_t y, TextStyle style)
{
    text_select(style);
    text_draw_smooth(text, x, y, 3, 4);   /* the tiles' own words' size */
}

static void field(int32_t y, NetText label, const char *value, int dim, int lit)
{
    words(net_text_of(label, 0), JOIN_LABEL_X, y, lit ? TEXT_YELLOW : TEXT_CREAM);
    words(value, JOIN_VALUE_X, y, dim ? TEXT_DIM : lit ? TEXT_YELLOW : TEXT_CREAM);
}

/* the right column: what went wrong (red), else an internet race's hint: the port forwarded on the router, the public IP from it */
static void column(Say say, int internet)
{
    if (say != SAY_NOTHING) {
        words(net_text_of(say == SAY_NOT_PORT ? NET_TEXT_NOT_HOST_PORT : NET_TEXT_HOST_FAILED, 0), SAY_X, SAY_Y, TEXT_RED);
        return;
    }
    if (!internet) {   /* a LAN race: HOST IP is what a friend on the network joins with */
        words(net_text_of(NET_TEXT_LAN_IP, 0), SAY_X, SAY_Y, TEXT_CREAM);
        words(net_text_of(NET_TEXT_LAN_IP_WHO, 0), SAY_X, SAY_Y + SAY_LINE, TEXT_CREAM);
        return;
    }
    char to[64];
    snprintf(to, sizeof to, "UDP %d %s", port_of(1), net_text_of(NET_TEXT_FORWARD_TO, 0));
    words(net_text_of(NET_TEXT_FORWARD, 0), SAY_X, SAY_Y, TEXT_CREAM);
    words(to, SAY_X, SAY_Y + SAY_LINE, TEXT_CREAM);
    words(net_text_of(NET_TEXT_PUBLIC_IP, 0), SAY_X, SAY_Y + 3 * SAY_LINE, TEXT_CREAM);
    words(net_text_of(NET_TEXT_PUBLIC_IP_WHERE, 0), SAY_X, SAY_Y + 4 * SAY_LINE, TEXT_CREAM);
    words(net_text_of(NET_TEXT_LAN_IP, 0), SAY_X, SAY_Y + 6 * SAY_LINE, TEXT_CREAM);   /* the screen's own HOST IP: the LAN one, for friends inside it */
    words(net_text_of(NET_TEXT_LAN_IP_WHO, 0), SAY_X, SAY_Y + 7 * SAY_LINE, TEXT_CREAM);
}

static void draw_all(Glue *g, HostItem focus, int internet)
{
    char type[32], port[HOST_PORT_DIGITS + 1];
    g->o->backdrop(g->o->ctx, focus == HOST_ITEM_CANCEL);
    ea_select(ea_screen());
    const char *const kind = net_text_of(internet ? NET_TEXT_INTERNET : NET_TEXT_LAN, 0);
    if (focus == HOST_ITEM_TYPE && !fixed_internet) snprintf(type, sizeof type, "< %s >", kind);   /* the arrows only on the row with the focus */
    else snprintf(type, sizeof type, "%s", kind);
    field(join_screen_rect(JOIN_ITEM_TYPE).y, NET_TEXT_CONNECTION_TYPE, type, fixed_internet, focus == HOST_ITEM_TYPE);
    field(join_screen_rect(JOIN_ITEM_IP).y, NET_TEXT_HOST_IP, g->ip[0] != '\0' ? g->ip : "0.0.0.0", 1, 0);   /* shown, never edited */
    snprintf(port, sizeof port, "%d", port_of(internet));
    field(join_screen_rect(JOIN_ITEM_PORT).y, NET_TEXT_PORT, port, 0, focus == HOST_ITEM_PORT);
    join_glue_foot_word(net_text_of(NET_TEXT_HOST_RACE, 0), focus == HOST_ITEM_START);
    column(g->say, internet);
    text_select(TEXT_CREAM);
    ea_select_default();
    g->o->present(g->o->ctx);
}

/* --- the screen's ops --- */

static void h_draw(void *ctx, HostItem focus, int internet)
{
    Glue *const g = ctx;
    internet = internet || fixed_internet;
    if (g->drawn && focus == g->drawn_focus && internet == g->drawn_internet && g->say == g->drawn_say) return;
    g->drawn = 1, g->drawn_focus = focus, g->drawn_internet = internet, g->drawn_say = g->say;
    draw_all(g, focus, internet);
}

static void h_idle(void *ctx)
{
    (void)ctx;
    pointer_activate_if_moved();
    menu_audio_music_service();
}

/* port (test harness): the screen takes a key only once it has read none down, as it opens, after a dialog and after each key: that read logs
 * mark:keys_up, so a walk sends its next key on it and not after a fixed wait */
static int keys_armed;
static void h_forget(void *ctx) { (void)ctx, keys_armed = 1; pointer_forget_presses(); }
static int32_t h_key(void *ctx)
{
    (void)ctx;
    const int32_t key = input_get_key();
    if (key != 0) keys_armed = 1;
    else if (keys_armed) keys_armed = 0, port_log("mark:keys_up screen=host\n");
    return key;
}

static void h_type(void *ctx, int internet)
{
    Glue *const g = ctx;
    if (fixed_internet) return;   /* the command line's key: no LAN race */
    session_internet = internet;
    g->say = SAY_NOTHING;
    port_log("mark:host_type=%s\n", internet ? "internet" : "lan");
}

typedef struct Taking {
    int internet;
} Taking;

static int take_port(void *ctx, const char *text, size_t n, char out[NET_ADDRESS_TEXT])
{
    const Taking *const t = ctx;
    out[0] = '\0';
    const int port = host_port_parse(text, n);
    if (port != 0) session_port[t->internet] = port;
    return port != 0;
}

static void h_edit(void *ctx, int internet)
{
    Glue *const g = ctx;
    char start[HOST_PORT_DIGITS + 1];
    Taking t = { internet };
    g->say = SAY_NOTHING;
    snprintf(start, sizeof start, "%d", port_of(internet));
    glue_field_box("host_port", net_text_of(NET_TEXT_PORT, 0), net_text_of(NET_TEXT_NOT_HOST_PORT, 0), start, take_port, &t);
    port_log("mark:host_port=%d\n", port_of(internet));
    g->drawn = 0;
}

static int32_t h_start(void *ctx, int internet)
{
    Glue *const g = ctx;
    internet = internet || fixed_internet;
    const int port = port_of(internet);
    g->say = SAY_NOTHING;
    const int32_t bound = g->o->open(g->o->ctx, internet, (uint16_t)port);
    if (bound == 0) {
        g->say = SAY_FAILED;
        g->drawn = 0;
        return 0;
    }
    if (fixed_port == 0 && bound == port && !host_port_save(internet, port)) port_log("net: the port could not be kept\n");   /* not under --net-port's */
    return 1;
}

int host_glue_run(const HostGlueOps *o)
{
    Glue g = { o, "", SAY_NOTHING, 0, HOST_ITEMS, 0, SAY_NOTHING };
    net_udp_local(g.ip);   /* once as the screen opens: no look at the network each frame */
    fixed_port = o->fixed_port, fixed_internet = o->fixed_internet != 0;
    const int internet = fixed_internet || session_internet;
    const HostScreenOps ops = { move_to, in_rect, h_key, buttons, h_draw, sound, h_idle, h_forget, h_type, h_edit, h_start, &g };
    port_log("mark:host_shown=%s port=%d\n", internet ? "internet" : "lan", port_of(internet));
    port_log("mark:screen=host\n");   /* port (test harness): the walks wait for it */
    return host_screen_run(internet, &ops) == HOST_SCREEN_RACE;
}

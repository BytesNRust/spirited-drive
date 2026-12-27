/* port: the Multiplayer screen in the game (net_tiles.h, net_journey.h): its picture from the CD, the games box of Join and Watch
 * (net_host.c), and the link game's calls (link_game.c). In every mode; it replaces the CD's Network Setup. */
#include "game/frontend/usage_race.h"
#include "game/sys/port_usage.h"
#include "game/frontend/menu_glue_private.h"

#include "formats/fsh.h"
#include "game/frontend/config_bgnd.h"
#include "game/frontend/content_dialog_glue.h"
#include "game/frontend/join_glue.h"
#include "game/frontend/host_glue.h"
#include "game/frontend/link_game.h"
#include "game/frontend/net_journey.h"
#include "game/frontend/net_return.h"
#include "game/frontend/net_texts.h"
#include "game/frontend/net_tile_art.h"
#include "game/frontend/net_tiles.h"
#include "game/frontend/ui_kit_metrics.h"
#include "game/net/net_invite.h"
#include "game/net/net_random.h"
#include "game/net/net_udp.h"
#include "game/platform/platform.h"
#include "third_party/monocypher/monocypher.h"
#include "game/frontend/ui_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TOLD = 300, INVITE_TIME = 900,   /* the invitation stays three times as long: the host reads it and goes to a chat to paste */
        WHOLE = 256, WORD_X = 8, WORD_UP = 40, SUB_UP = 22 };
/* under the chosen tile, and in the empty games box */
enum { INFO_X = 21, INFO_Y = 264, INFO_FIRST = 286, INFO_LINE = 18, INFO_NAMES = 8, STATUS_X = 0x18b, STATUS_Y = 0xb5 };
enum { BOX_STRIP_X = 3, BOX_STRIP_W = 20, BOX_STRIP_Y = 8, BOX_STRIP_H = 198, BOX_BORDER_X = 25, BOX_BORDER_Y = 22, BOX_BORDER_W = 66 };

typedef struct Net {
    uint8_t palette[768];                         /* OPTIONS.QFS's, the clean background's */
    uint8_t *ground;                              /* NET_ART_W x NET_ART_H */
    uint8_t *composed;
    uint8_t *files[NET_TILES];                    /* the pictures' files, while the screen is up */
    NetTilePicture pictures[NET_TILES];
    uint8_t picture_palette[768];                 /* CENTRAL.QFS's, theirs */
    int32_t bank;                                 /* option/netset.qfs, moved to `palette` */
    int pointer_active;
    int16_t active_word;
    NetTile drawn_focus, chosen;                  /* what the screen picture shows: NET_TILE_COUNT none chosen */
    int drawn;
    RaceNetPlayers *players;                      /* who is in the box's picked race */
} Net;

static const char *const SHAPES[] = { "Box1", "Box2", "Box3", "Box4", "Box5", "Box6", "Arl1", "Arl2", "Newl", "Cacl", "Cand", "Canl" };
static const char *const PICTURES[NET_TILES] = { "control/tourny1.qfs", "control/tourny2.qfs", "control/dia2.qfs" };
static const NetText WORDS[NET_TILES] = { NET_TEXT_HOST, NET_TEXT_JOIN, NET_TEXT_WATCH };
static const NetText SUBS[NET_TILES] = { NET_TEXT_HOST_SUB, NET_TEXT_JOIN_SUB, NET_TEXT_WATCH_SUB };

/* --- the art --- */

static int file_palette(const char *name, uint8_t palette[768])
{
    size_t size = 0;
    uint8_t *const data = resource_load_art(name, &size);
    Fsh f;
    FshEntry e;
    uint32_t i;
    const int ok = data != NULL && fsh_open(&f, data, size) == FSH_OK && fsh_find(&f, "!pal", &i) == FSH_OK &&
                   fsh_entry(&f, i, &e) == FSH_OK && fsh_palette_rgb(&e, palette) == FSH_OK;
    resource_free(data);
    return ok;
}

/* a tile's picture, the first of its file; none when it cannot be read (the tile is black then) */
static void picture_load(Net *n, int t)
{
    size_t size = 0;
    n->files[t] = resource_load_art(PICTURES[t], &size);
    Fsh f;
    FshEntry e;
    if (n->files[t] == NULL || fsh_open(&f, n->files[t], size) != FSH_OK || fsh_entry(&f, 0, &e) != FSH_OK ||
        e.type != FSH_TYPE_BITMAP || e.payload_size < (size_t)e.width * e.height) {
        port_log("multiplayer: no picture %s\n", PICTURES[t]);
        return;
    }
    n->pictures[t] = (NetTilePicture){ e.payload, e.width, e.height, n->picture_palette };
}

/* the games box and CANCEL moved from netset's palette to the screen's */
static void bank_to_palette(Net *n)
{
    uint8_t netset[768];
    n->bank = ea_bank_load("option/netset.qfs");
    if (!file_palette("option/netset.qfs", netset)) return;
    for (size_t i = 0; i < sizeof SHAPES / sizeof SHAPES[0]; i++)
        net_art_remap((uint8_t *)(uintptr_t)ea_shape(n->bank, SHAPES[i]), netset, n->palette);
}

static void art_load(Net *n)
{
    n->ground = calloc(1, (size_t)NET_ART_W * NET_ART_H);
    n->composed = malloc((size_t)NET_ART_W * NET_ART_H);
    if (n->ground == NULL || !config_bgnd_load(resource_load_art, CONFIG_BGND_OPTIONS, 0, n->ground, n->palette))
        port_log("multiplayer: no clean background\n");
    if (file_palette("control/central.qfs", n->picture_palette))
        for (int t = 0; t < NET_TILES; t++) picture_load(n, t);
    bank_to_palette(n);
}

static void art_free(Net *n)
{
    for (int t = 0; t < NET_TILES; t++) resource_free(n->files[t]);
    ea_bank_free(n->bank);
    free(n->ground), free(n->composed);
}

/* --- the screen picture --- */

static void words_of_tile(NetTile t, NetTileRect r, int lit)
{
    const int german = resource_german();
    text_select(lit ? TEXT_YELLOW : TEXT_CREAM);
    text_draw_smooth(net_text_of(WORDS[t], german), r.x + WORD_X, r.y + r.h - WORD_UP, 3, 4);
    text_select(TEXT_CREAM);
    text_draw_smooth(net_text_of(SUBS[t], german), r.x + WORD_X, r.y + r.h - SUB_UP, 3, 5);
}

static void title_draw(void *ctx, const char *text, int x, int y, int num, int den)
{
    (void)ctx;
    text_draw_smooth(text, x, y, num, den);
}

/* the screen's picture drawn: the three tiles, `focus` lit, or the chosen one in the first slot */
static void compose(Net *n, NetTile focus, NetTile chosen)
{
    int w, h;
    if (n->composed == NULL || n->ground == NULL) return;
    net_tile_art(n->ground, n->palette, n->pictures, focus, chosen, n->composed);
    ea_select(ea_screen());
    uint8_t *const to = video_target(&w, &h);
    for (int y = 0; y < NET_ART_H && y < h; y++) memcpy(&to[y * w], &n->composed[y * NET_ART_W], (size_t)(w < NET_ART_W ? w : NET_ART_W));
    blit_own(NULL, ea_shape(n->bank, net_tiles_cancel_shape(focus, chosen)));
    text_select(TEXT_RED);
    static const UiTitleOps title = { NULL, title_draw };
    ui_title(&title, net_text_of(NET_TEXT_TITLE, resource_german()));   /* no CD letters for these words */
    if (chosen == NET_TILE_COUNT)
        for (NetTile t = NET_TILE_HOST; t < NET_TILE_CANCEL; t++) words_of_tile(t, net_tile_rect(t), t == focus);
    else words_of_tile(chosen, net_tile_rect(NET_TILE_HOST), 1);
    text_select(TEXT_CREAM);
    ea_select_default();
    n->drawn_focus = focus, n->chosen = chosen, n->drawn = 1;
}

static void present(void)
{
    ea_select_default();
    ea_blit_own((const uint8_t *)(intptr_t)ea_picture_shape(ea_screen()));
    video_flip();
    pointer_show();
}

/* --- the games box (net_host.c) --- */

static RaceNetGames *games(void *ctx, int32_t timeout) { (void)ctx; return link_games(timeout); }
static void clip(void *ctx, int32_t x0, int32_t y0, int32_t x1, int32_t y1) { (void)ctx; ea_clip(x0, y0, x1, y1); }
static int32_t fit_width(void *ctx, const char *text) { (void)ctx; return text_width(text); }
static void fit_ramp(void *ctx, int shadow) { (void)ctx; text_ramp(shadow); }
static void fit_draw(void *ctx, const char *text, int32_t x, int32_t y) { (void)ctx; text_draw(text, x, y); }
static void fit(void *ctx, const char *text, int32_t x, int32_t y, int32_t w)
{
    (void)ctx;
    static const TextFitOps ops = { fit_width, fit_ramp, fit_draw, NULL };
    text_fit_shadowed(text, x, y, w, &ops);
}
static void blit_masked(void *ctx, const uint8_t *s) { (void)ctx; ea_blit_masked(s); }

/* a side of the box covered with the box's own top border, turned a quarter */
static void cover_side(const Net *n, int x0)
{
    const uint8_t *const box = ea_shape(n->bank, "Box1");
    if (box == NULL || box[0] != FSH_TYPE_BITMAP) return;
    const int bw = box[4] | box[5] << 8, bh = box[6] | box[7] << 8;
    const int bx = (box[12] | box[13] << 8) & 0xfff, by = (box[14] | box[15] << 8) & 0xfff;
    if (BOX_BORDER_X + BOX_BORDER_W > bw || BOX_STRIP_Y + BOX_STRIP_H > bh || x0 + BOX_STRIP_W > bw) return;
    int w, h;
    uint8_t *const to = video_target(&w, &h);
    for (int y = BOX_STRIP_Y; y < BOX_STRIP_Y + BOX_STRIP_H && by + y < h; y++)
        for (int x = x0; x < x0 + BOX_STRIP_W && bx + x < w; x++) {
            const int along = ((y - BOX_BORDER_Y) % BOX_BORDER_W + BOX_BORDER_W) % BOX_BORDER_W;
            const int row = BOX_STRIP_X + (x - x0);
            const uint8_t c = box[16 + (size_t)row * bw + BOX_BORDER_X + along];
            if (c != 255) to[(size_t)(by + y) * w + bx + x] = c;
        }
}

/* New game's side covered (hosting is the other tile); the box's own Cancel stays */
static void cover_new(void *ctx) { cover_side(ctx, BOX_STRIP_X); }

static void cancel(void *ctx, int lit)
{
    const Net *const n = ctx;
    blit_own(NULL, ea_shape(n->bank, lit ? "Canl" : "Cand"));
}

static void status(void *ctx, int none)
{
    (void)ctx;
    text_select(TEXT_CREAM);
    text_draw_smooth(net_text_of(none ? NET_TEXT_NO_RACES : NET_TEXT_SEARCHING, resource_german()), STATUS_X, STATUS_Y, 3, 4);
}

static void players_fetch(void *ctx, const uint8_t *address) { ((Net *)ctx)->players = link_players(address); }

static NetPlatform platform(void)
{
#if defined(_WIN32)
    return NET_ON_WINDOWS;
#elif defined(__APPLE__)
    return NET_ON_MAC;
#else
    return NET_ON_LINUX;
#endif
}

static void line(const char *text, int y, TextStyle style_of)
{
    text_select(style_of);
    text_draw_smooth(text, INFO_X, y, 1, 1);
}

static void racers(const Net *n)
{
    line(resource_german() ? "Rennfahrer" : "Racers:", INFO_Y, TEXT_RED);
    if (n->players == NULL) return;
    for (int i = 0; i < n->players->count && i < INFO_NAMES; i++)
        line((const char *)n->players->list + i * RACE_NET_PLAYER_SIZE, INFO_FIRST + INFO_LINE * i, TEXT_CREAM);
}

static void what_to_check(void)
{
    char lines[NET_CHECK_LINES][NET_CHECK_TEXT], version[24], address[NET_UDP_IP_TEXT];
    snprintf(version, sizeof version, "%.*s", (int)strcspn(TNFS_VERSION, "+"), TNFS_VERSION);
    net_udp_local(address);
    const int count = net_check_lines(resource_german(), platform(), version, address, lines);
    line(lines[0], INFO_Y, TEXT_RED);
    for (int i = 1; i < count; i++) line(lines[i], INFO_FIRST + INFO_LINE * (i - 1), i == count - 1 && address[0] != '\0' ? TEXT_YELLOW : TEXT_CREAM);
}

static void other_version(void)
{
    line(net_text_of(NET_TEXT_OTHER_VERSION, resource_german()), INFO_Y, TEXT_RED);
    line(net_text_of(NET_TEXT_UPDATE_LATEST, resource_german()), INFO_FIRST, TEXT_CREAM);
}

static void info(void *ctx, NetBoxInfo what)
{
    if (what == NET_BOX_RACERS) racers(ctx);
    else if (what == NET_BOX_CHECK) what_to_check();
    else if (what == NET_BOX_OTHER_VERSION) other_version();
    text_select(TEXT_CREAM);
}

/* under the box's frame, the list's caption placed as the captions under Control Central's cards (OPPONENT, LOCATION: 3 pixels in from the
 * card's left, 3 under its frame) */
enum { CAPTION_X = 361, CAPTION_Y = 376 };

static uint32_t now(void *ctx) { (void)ctx; return timer_ticks(); }
static void forget(void *ctx) { (void)ctx; pointer_forget_presses(); }

/* port (test harness): the tiles take a key only once they have read none down, as the screen opens, after a journey and after each key: that
 * read logs mark:keys_up, so a walk sends its next key on it and not after a fixed wait (the journeys' own screens read keys through key()) */
static int tiles_armed;
static void tiles_forget(void *ctx) { tiles_armed = 1; forget(ctx); }
static int32_t tiles_key(void *ctx)
{
    const int32_t k = key(ctx);
    if (k != 0) tiles_armed = 1;
    else if (tiles_armed) tiles_armed = 0, port_log("mark:keys_up screen=network\n");
    return k;
}

/* --- the journeys --- */

/* SEARCH RACES: the games box over the Join screen as it is, the list's caption under it */
static int box_pick(void *ctx, int watching, NetPick *pick)
{
    Net *const n = ctx;
    const NetHostOps ops = {
        picture_new, select_picture, picture_shape, grab, games, clip, move_to, ticks, in_rect, sound, deadline_set,
        shape, blit_own, style, width, fit, blit_masked, blit_at, NULL, select_default, nothing, nothing, flip,
        show, deadline_passed, buttons, activate, music, key, click, off, picture_free, NULL, NULL,
        cover_new, status, players_fetch, info, now, forget, NULL, NULL, cancel, n };
    compose(n, n->chosen, n->chosen);   /* the Join form put away while the box is down: under the tile go the box's racers and what to check */
    ea_select(ea_screen());
    cancel(n, 0);
    text_draw_header_plain(net_text_of(NET_TEXT_LIST_TITLE, resource_german()), CAPTION_X, CAPTION_Y, UI_HEADER_NUM, UI_HEADER_DEN);
    ea_select_default();
    present();
    link_game.view = (int16_t)(watching != 0);
    NetHostState st = { ea_screen(), n->active_word, 0, link_game.view, 0, 0, n->bank, frontend_player_name, 1, pick, (int16_t)link_protocol() };
    n->players = NULL;
    int16_t *const was = pointer_bind_active(&st.pointer_active);
    port_log("mark:screen=net_box\n");   /* port (test harness): the walks wait for it */
    const int32_t picked = net_host_join(&st, &ops);
    pointer_bind_active(was);
    n->active_word = st.pointer_active;
    return picked != 0;
}

static void join_backdrop(void *ctx, int cancel_lit)
{
    Net *const n = ctx;
    compose(n, n->chosen, n->chosen);
    ea_select(ea_screen());
    cancel(n, cancel_lit);
    ea_select_default();
}

static void join_present(void *ctx) { (void)ctx; present(); }

/* Join a race and Watch a race: the screen of the connection type, the host's address and SEARCH RACES / CONNECT (join_glue.h) */
static int pick_race(void *ctx, int watching, NetPick *pick)
{
    const JoinGlueOps ops = { join_backdrop, join_present, box_pick, ctx };
    return join_glue_pick(watching, &ops, pick);
}

/* the attempt under way, for what net_journey turns away before joining */
static struct {
    const char *role, *found;
} tried;

static void players(void *ctx, const NetPick *pick, int *racing, int *watching)
{
    (void)ctx;
    tried.found = usage_net_found(pick->address, link_game.rt.udp.hosts);
    const RaceNetPlayers *const p = link_players(pick->address);
    *racing = p != NULL ? p->count : 0;
    *watching = p != NULL ? p->viewers : 0;
}

static void say(void *ctx, NetSaying saying)
{
    (void)saying;
    pointer_forget_presses();   /* a click already made would close the banner unread */
    port_usage_net_try(tried.role, "no_room", tried.found);
    menu_glue_banner_wait(ctx, net_text_of(NET_TEXT_NO_ROOM, resource_german()), TOLD);
}

static int ask_to_watch(void *ctx, NetSaying saying)
{
    (void)saying;
    pointer_forget_presses();   /* or answer the question */
    const int watch = (int16_t)menu_glue_yes_no(ctx, net_text_of(NET_TEXT_FULL, resource_german())) != 0;
    if (!watch) port_usage_net_try(tried.role, "full", tried.found);
    return watch;
}

/* an attempt's end for usage statistics v2; one that got in opens a link */
static int told_try(const char *role, const char *result, const char *found)
{
    port_usage_net_try(role, result, found);
    const int ok = strcmp(result, "ok") == 0;
    if (ok) port_usage_link_opened();
    return ok;
}

/* port: an internet race's invitation, shown and put on the clipboard; the key leaves no other trace (not in the log) */
void menu_glue_invitation(void *ctx)
{
    const int german = resource_german();
    char line[96], told[256];
    if (!link_game_invitation(line, sizeof line, german)) return;
    char address[NET_INVITE_LINE + 1];   /* what a guest pastes in its IP field: IP:PORT#KEY, the box shows the port and the key apart */
    const int copied = link_game_invitation_line(address, sizeof address) && platform_set_clipboard_text(address);
    crypto_wipe(address, sizeof address);
    const char *const said = net_text_of(copied ? NET_TEXT_INVITE_COPIED : NET_TEXT_NO_CLIPBOARD, german);
    if (line[0] != 0) snprintf(told, sizeof told, "%s\n%s", line, said);   /* an internet race: its port and key, which the host may need to send apart */
    else snprintf(told, sizeof told, "%s", said);
    port_log("mark:invitation copied=%d\n", copied);
    pointer_forget_presses();
    menu_glue_banner_wait_secret(ctx, told, INVITE_TIME, "(the invitation)");
    crypto_wipe(line, sizeof line), crypto_wipe(told, sizeof told);
}

/* HOST RACE on the Host a race screen: the race opened on `port`, an internet one with a new key (its invitation shown): 1 opened */
static int32_t host_open(void *ctx, int internet, uint16_t port)
{
    uint8_t key[NET_INVITE_BYTES];
    if (internet && !net_random_fill(key, sizeof key)) {   /* no key, no internet race: nothing goes out in the clear */
        told_try("host", "host_failed", NULL);
        return 0;
    }
    const int keyed = link_game_host_mode(port, internet ? key : NULL);
    if (link_games(0) == NULL) {   /* the port could not be opened (taken), or the service is lost */
        told_try("host", "host_failed", NULL);
        crypto_wipe(key, sizeof key);
        return 0;
    }
    if (internet && keyed && !link_game_sealed_host()) {   /* the drivers open are not the encrypted host's: no invitation, no race */
        told_try("host", "host_failed", NULL);
        menu_glue_banner_wait(ctx, net_text_of(NET_TEXT_HOST_FAILED, resource_german()), TOLD);
        link_game_host_mode(0, NULL);
        crypto_wipe(key, sizeof key);
        return 0;
    }
    port_log("mark:host_mode=%s port=%u\n", link_game.rt.udp.host_key != NULL ? "internet" : "lan", (unsigned)link_game.rt.udp.port);   /* never the key */
    if (internet && keyed) menu_glue_invitation(ctx);
    crypto_wipe(key, sizeof key);
    link_picked_name("");
    if (!told_try("host", link_host(frontend_player_name) != 0 ? "ok" : "host_failed", NULL)) return 0;
    if (!internet) {   /* a LAN race: IP:PORT on the clipboard, just in case, said nowhere (INVITE... on Control Central shows it) */
        char address[NET_INVITE_LINE + 1];
        link_game_lan_hosted(1);
        const int copied = link_game_invitation_line(address, sizeof address) && platform_set_clipboard_text(address);
        port_log("mark:lan_address copied=%d\n", copied);
    }
    return link_game.rt.udp.port;   /* the port bound: --net-port's, when given */
}

/* Host a race: the screen of the connection type, this machine's IP and the port, HOST RACE (host_glue.h) */
static int host_race(void *ctx)
{
    pointer_forget_presses();
    link_game.view = 0;
    const HostGlueOps ops = { join_backdrop, join_present, host_open, ctx, link_game_command_line_port(), link_game_command_line_key() };
    return host_glue_run(&ops);
}

static int join_race(void *ctx, const NetPick *pick, int watching)
{
    pointer_forget_presses();
    link_game.view = (int16_t)(watching != 0);
    const char *const role = watching ? "watch" : "join";
    const char *const found = usage_net_found(pick->address, link_game.rt.udp.hosts);
    if (link_games(0) == NULL) {   /* the service opened again as a viewer's, or as a racer's */
        told_try(role, "no_network", found);
        menu_glue_banner_wait(ctx, net_text_of(NET_TEXT_NO_NETWORK, resource_german()), TOLD);
        return 0;
    }
    link_picked_name(pick->name);
    const int32_t in = link_connect(pick->address);
    link_picked_name("");
    if (in == 0 && link_connect_cancelled()) return 0;   /* the player's own Esc is not the game not answering */
    return told_try(role, in != 0 ? "ok" : "no_answer", found);
}

/* --- the three tiles --- */

static void draw(void *ctx, NetTile focus)
{
    Net *const n = ctx;
    if (n->drawn && n->drawn_focus == focus && n->chosen == NET_TILE_COUNT) return;
    compose(n, focus, NET_TILE_COUNT);
    present();
}

static void idle(void *ctx)
{
    (void)ctx;
    pointer_activate_if_moved();
    menu_audio_music_service();
}

static int32_t journey(void *ctx, NetTile tile)
{
    Net *const n = ctx;
    static const char *const NAMES[NET_TILES] = { "host", "join", "watch" };
    const NetJourneyOps ops = { host_race, pick_race, players, say, ask_to_watch, join_race, n };
    tried.role = tile == NET_TILE_WATCH ? "watch" : "join", tried.found = NULL;
    if (tile != NET_TILE_HOST) link_game_host_mode(0, NULL);   /* port: a guest's search after an internet race hosted: the LAN's port, no key */
    port_log("mark:network=%s\n", NAMES[tile]);
    compose(n, tile, tile);
    present();
    const int raced = net_journey_run(tile, &ops);
    n->drawn = 0;
    if (!raced) port_log("mark:screen=network\n");
    return raced;
}

/* the screen in from black */
static void arrive(Net *n)
{
    static const uint8_t black[768];
    video_set_palette(0, WHOLE, black);
    text_build_styles_from(n->palette);
    compose(n, NET_TILE_HOST, NET_TILE_COUNT);
    present();
    video_fade_in(0, WHOLE, n->palette);
}

/* port: back from a link game: why, over the screen just arrived at */
static void say_why_back(void)
{
    const NetReturn why = net_return_notice();
    if (why == NET_RETURN_NONE || net_return_silent(why)) return;   /* kicked, or left on purpose: Multiplayer says nothing */
    pointer_forget_presses();
    menu_glue_banner_wait(NULL, net_text_of(net_return_text(why), resource_german()), TOLD);
}

/* 0 to race, 1 the menu again */
int32_t menu_glue_network_game(void *ctx)
{
    (void)ctx;
    Net *const n = calloc(1, sizeof *n);
    if (n == NULL) return NET_TILES_LEAVE;
    port_usage_screen(USAGE_SCREEN_NETWORK);
    /* port: Game Mode loads the menu sounds' bank; the screen opened without it (the way back from a race, the mode's `start`) was silent until Game Mode */
    const int bank_was_loaded = menu_audio_bank_loaded();
    menu_audio_bank_load();
    n->active_word = (int16_t)pointer_active();
    n->chosen = NET_TILE_COUNT;
    art_load(n);
    arrive(n);
    port_log("mark:screen=network\n");   /* port: the headless walks wait for it */
    say_why_back();
    const NetTilesOps ops = { move_to, in_rect, tiles_key, buttons, draw, sound, idle, journey, tiles_forget, n };
    int16_t *const was = pointer_bind_active(&n->active_word);
    const int32_t r = net_tiles_menu(&ops);
    pointer_bind_active(was);
    if (r != NET_TILES_RACE) link_game.view = 0;
    video_fade_out(0, WHOLE);
    if (!bank_was_loaded) menu_audio_bank_free();   /* as it came: the race that may follow, or Game Mode, loads its own */
    art_free(n);
    free(n);
    return r;
}
int32_t glue_network_game(void *ctx) { return menu_glue_network_game(ctx); }

int32_t menu_glue_network_found(void *ctx) { (void)ctx; return link_services_found(); }
int32_t glue_network_found(void *ctx) { return menu_glue_network_found(ctx); }

/* the network's port opened, as a racer's: 0 when it cannot be (another copy of the game holds it) */
int32_t menu_glue_network_open(void)
{
    link_game.view = 0;
    return link_games(0) != NULL;
}

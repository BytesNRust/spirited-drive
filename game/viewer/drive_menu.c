/* --drive's in-race menu (drive_menu.h). */
#include "viewer/drive_menu.h"

#include "viewer/drive_audio.h"
#include "game/frontend/menu_audio.h"
#include "viewer/track_viewer.h"
#include "game/frontend/link_game.h"
#include "game/frontend/lunar_pause.h"
#include "game/frontend/net_others.h"
#include "game/frontend/net_return.h"
#include "game/frontend/pause_map.h"
#include "game/frontend/config.h"
#include "game/frontend/config_dat.h"
#include "game/frontend/ea_lib.h"
#include "game/frontend/menu_glue.h"
#include "game/gfx/blit.h"
#include "game/platform/platform.h"
#include "game/viewer/drive_chat.h"
#include "game/race/race_camera.h"
#include "game/race/race_chase.h"
#include "game/race/lunar_springs.h"
#include "game/race/race_menu.h"
#include "game/race/race_replay_seek.h"
#include "game/race/race_sound.h"
#include "game/sys/input.h"
#include "game/sys/pointer.h"
#include "game/sys/port_log.h"
#include "game/sys/resource.h"
#include "game/sys/shape_bank.h"
#include "game/sys/text.h"
#include "game/sys/timer.h"
#include "game/sys/track_registry.h"
#include "game/sys/video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 004bb8dc is counted by the master timer's callback 0043b9e8 (TIMER_HZ) */
enum { SETTINGS_AT = 9,  /* 00524df9 in config.dat's image (from 00524df0) */
       LEADER_PLACE = 7,  /* 00509e60 = 00509e44[7]: the slots by progress, last first, 8 racers */
       KEY_ESC_SCANCODE = 1, TICK_HZ = TIMER_HZ, IDLE_MS = 1, RAW_PALETTE = 0x24, MENU_SURFACE = 1 };

typedef struct {
    DriveMenu *m;
    RaceMenuWorld *w;
    uint8_t *pixels;            /* 00524834: the menu's surface, VIDEO_WIDTH x VIDEO_HEIGHT */
    uint32_t clock_ms;          /* where 004bb8dc's ticks were last counted */
    int port_keys_marked;       /* port (test harness): mark:race_menu logged, once each time the menu opens */
    uint32_t stood_in;          /* port: the players stood in when the menu opened (bit per player) */
    uint8_t *pause;             /* port (lunar_pause.h): the pause art as last loaded, its bytes; the map loaded after it is made grey on the moon */
    size_t pause_size;
    const PauseMap *port_map;   /* port (added tracks): the map drawn from the TRI (pause_map.h); NULL: none */
} MenuCtx;

/* Ticks at TICK_HZ since *since (moved on by the ticks counted) */
static int32_t ticks_since(uint32_t *since)
{
    const uint32_t now = platform_ticks_ms();
    const int32_t ticks = (int32_t)((now - *since) * TICK_HZ / 1000u);
    *since += (uint32_t)ticks * 1000u / TICK_HZ;
    return ticks;
}

/* The window's events read; closed, the process ends as the frontend's loops end it (input.c) */
static void poll(DriveMenu *m)
{
    if (platform_poll_events()) return;
    input_run_close_hook();
    drive_menu_close(m);
    drive_audio_close();
    platform_shutdown();
    exit(EXIT_SUCCESS);
}

/* 004c693d: Esc's state as the keyboard's handler keeps it */
/* A link race's live words: 0050a5b6 and 0052b314 put back before each link op and read again after */
static void link_out(const MenuCtx *c)
{
    const struct TrackViewerLink *l = c->m->link;
    *l->stage_flag = c->w->unknown_50a5b6;
    if (c->w->dropped != 0) *l->lost = c->w->dropped;
}

/* port: the players the link has stood in (004f829e's words after the kind word) */
static uint32_t stood_in_now(const struct TrackViewerLink *l)
{
    uint32_t bits = 0;
    if (l->stand_ins != NULL)
        for (int32_t p = 0; p < RACE_PLAYERS; p++)
            if (l->stand_ins[1 + p] != 0) bits |= 1u << p;
    return bits;
}

static void link_in(const MenuCtx *c)
{
    const struct TrackViewerLink *l = c->m->link;
    c->w->unknown_50a5b6 = *l->stage_flag;
    if (*l->lost != 0) c->w->dropped = *l->lost;
    /* port: the player whose pause this menu waits on may have quit (no stage will come): a player stood in since it opened releases it */
    if ((stood_in_now(l) & ~c->stood_in) != 0) c->w->port_release = 1;
}

static uint8_t esc_down(void) { return platform_key_down(KEY_ESC_SCANCODE) ? 0x80 : 0; }

static QuadTarget target(const MenuCtx *c)
{
    return (QuadTarget){ c->pixels, VIDEO_WIDTH, 0, 0, VIDEO_WIDTH, VIDEO_HEIGHT };
}

static void call(void *ctx, uint32_t address)
{
    MenuCtx *c = ctx;
    RaceState *race = c->m->race;
    switch (address) {
    case 0x4104d0:  /* the loop's network poll; the race's clock 004bb8dc and the keyboard's 004c693d run on */
        drive_audio_pump();
        drive_audio_music_pump();  /* the stream fed as the original's reader feeds it on its own (glue) */
        poll(c->m);
        if (c->m->link != NULL) link_out(c), c->m->link->sync(), link_in(c);
        c->w->esc_down = esc_down();
        c->w->blink_clock += ticks_since(&c->clock_ms);
        platform_sleep_ms(IDLE_MS);
        break;
    case 0x46417c:  /* the keys read again */
        poll(c->m);
        c->w->esc_down = esc_down();
        platform_sleep_ms(IDLE_MS);
        break;
    case 0x446284:  /* the host's start again: the others told and waited for */
        if (c->m->link != NULL) link_out(c), c->m->link->host_ready(), link_in(c);
        break;
    case 0x40a5d8:  /* chat (the menu's chat item, a link race's only) */
        if (c->m->link != NULL) link_out(c), drive_chat(c->m->link->chat), link_in(c);
        break;
    case 0x4c618c: video_clear_back(); break;
    case 0x4733ec: video_flip(); break;
    case 0x474558: video_set_overlay(NULL, 0, 0); break;  /* the pointer hidden */
    case 0x441798: pointer_show(); break;
    case 0x441814: pointer_click_feedback(); break;
    case 0x464088: pointer_activate_if_moved(); break;
    case 0x41e364: drive_hud_clear(c->m->hud); break;
    case 0x443c34: race_sound_channels_stop(race); break;
    case 0x443820: race_sound_start_voices(race); break;
    case 0x444394: if (race->sounds.start_engine != NULL) race->sounds.start_engine(race->sounds.user); break;
    case 0x44435c: if (race->sounds.stop_engine != NULL) race->sounds.stop_engine(race->sounds.user); break;
    case 0x43cbcc: race_forces_disable(race); break;
    case 0x43cbe0: race_forces_enable(race); break;
    case 0x43cbf4: race_forces_clear(race); break;
    case 0x4557e8: race_menu_keys_resumed(c->m->keys, race->tick, c->m->port_resume_keys); break;
    case 0x464534: drive_audio_music_cut(); break;
    case 0x4644f0: drive_audio_music_fade(); break;
    case 0x464568: drive_audio_music_stop(); break;
    case 0x4640d0: drive_audio_music_fill(); break;
    case 0x456244:
        if (c->m->words != NULL) c->m->words->music_started = c->w->unknown_4c5cca;
        if (c->m->music_start != NULL) c->m->music_start(c->m->music_user);
        break;
    case 0x4648dc: menu_audio_race_menu(1); break;
    case 0x4649c8: menu_audio_race_menu(0); break;
    default: break;  /* the network and the screen modes: not in --drive */
    }
}

static void sounds(void *ctx, RaceMenuSounds which) { (void)ctx, (void)which; }
/* 004054cc's window word, the settings' first kept one (00524e71) */
static int16_t kept(void *ctx)
{
    const uint8_t *const at = config_current()->image + SETTINGS_AT + RACE_MENU_KEPT;
    return (void)ctx, (int16_t)(at[0] | at[1] << 8);
}
static void fill(void *ctx, uint32_t address, uint8_t *palette) { (void)ctx, (void)address, memset(palette, 0, RACE_MENU_PALETTE); }
static void fade(void *ctx, int32_t first, int32_t count) { (void)ctx, (void)first, (void)count; }

/* 00463e7c fades the menu's palette in (shown at once here); 00476460's are the race's, which --drive keeps */
static void set_palette(void *ctx, uint32_t address, const uint8_t *palette)
{
    (void)ctx;
    if (address == 0x463e7c) video_set_palette(0, RACE_MENU_PALETTE / 3, palette);
}

static void mode(void *ctx, int32_t w, int32_t h, int32_t bits) { (void)ctx, (void)w, (void)h, (void)bits; }
static void clip(void *ctx, int32_t l, int32_t t, int32_t r, int32_t b) { (void)ctx, ea_clip(l, t, r, b); }  /* 0047723c */
static void surface_free(void *ctx, uint32_t s) { (void)ctx, (void)s; }
static uint32_t surface_new(void *ctx, int32_t w, int32_t h) { return (void)ctx, (void)w, (void)h, MENU_SURFACE; }
static void select_surface(void *ctx, uint32_t s) { (void)ctx, (void)s; }

static void present(void *ctx, uint32_t s)
{
    (void)s, memcpy(video_back_buffer(), ((MenuCtx *)ctx)->pixels, VIDEO_WIDTH * VIDEO_HEIGHT);
}

static void pointer_to(void *ctx, int16_t x, int16_t y) { (void)ctx, pointer_move_to(x, y); }
/* 00464428 on the menu's track, on the small ring when 004c5cca is set */
static void music(void *ctx, const char *name)
{
    drive_audio_music_small(((MenuCtx *)ctx)->w->unknown_4c5cca);
    drive_audio_music_play(name);
}

/* port (dep59 Lunar): `name` is Rusty Springs' map, the one the moon's race shows */
static int rusty_map(const char *name)
{
    char rusty[RACE_MENU_NAME];
    snprintf(rusty, sizeof rusty, "check/%s.qfs", race_menu_track_names[LUNAR_TRACK_RUSTY] != NULL ? race_menu_track_names[LUNAR_TRACK_RUSTY] : "");
    return strcmp(name, rusty) == 0;
}

/* port: a bank the menu cannot read within its bytes (shape_bank_valid) is refused as a missing one */
static uint8_t *load(void *ctx, const char *name)
{
    MenuCtx *c = ctx;
    size_t size = 0;
    if (strcmp(name, RACE_MENU_PORT_MAP) == 0) {   /* port (added tracks): no file, the picture is drawn here */
        uint8_t *map = NULL;
        if (c->port_map == NULL || c->pause == NULL ||
            !pause_map_bank(c->port_map, c->m->race->circuit, c->pause, c->pause_size, &map, &size)) {
            port_log("drive_menu: the added track's map could not be drawn\n");
            return NULL;
        }
        port_log("mark:pause_map\n");
        return map;
    }
    uint8_t *bank = resource_load_art(name, &size);
    if (bank != NULL && !shape_bank_valid(bank, size)) {
        port_log("drive_menu: %s is not a shape bank the game can read\n", name);
        resource_free(bank);
        bank = NULL;
    }
    /* port (dep59 Lunar, 0.15.1): race_menu.c loads the pause art, then the track's map; on the moon Rusty's map is made grey, its
     * greys in the art's palette (lunar_pause.h) */
    if (strcmp(name, "check/pause.fsh") == 0) {
        c->pause = bank, c->pause_size = size;
    } else if (bank != NULL && c->pause != NULL && drive_moon_race() && rusty_map(name) &&
               !lunar_pause_grey(c->pause, c->pause_size, bank, size)) {
        port_log("drive_menu: %s could not be made grey for the moon\n", name);
    }
    return bank;
}

static uint32_t load_inventory(void *ctx, const char *name) { return (void)ctx, (void)name, 0; }
static void unload(void *ctx, uint8_t *bank)
{
    MenuCtx *c = ctx;
    if (bank != NULL && bank == c->pause) c->pause = NULL, c->pause_size = 0;
    resource_free(bank);
}

/* 00463e08(to, 0, 0x100, from, kind): kind 0x24 copied, else each 6-bit value shifted to 8 */
static void palette(void *ctx, uint8_t *to, const uint8_t *from, int16_t count)
{
    (void)ctx;
    for (int i = 0; i < RACE_MENU_PALETTE; i++) to[i] = count == RAW_PALETTE ? from[i] : (uint8_t)(from[i] << 2);
}

/* 0044f534: the replay's request (00513738); 004015dc and 00423d28: the option screens, which keep their words in the
 * settings block 00524df9 (config.dat's image from +9), so it goes there and back around them; 0046492c: a menu sound */
static void number(void *ctx, uint32_t address, int32_t value)
{
    MenuCtx *c = ctx;
    if (address == 0x44f534 && c->m->replay != NULL && c->m->replay->recording != NULL) race_replay_request(&c->m->replay->dir, value);
    if (address == 0x46492c) menu_audio_sound(value);
    if (address != 0x4015dc && address != 0x423d28) return;
    uint8_t *const block = config_current()->image + SETTINGS_AT;
    memcpy(block, c->w->settings, RACE_MENU_SETTINGS);
    glue_race_option(address);
    memcpy(c->w->settings, block, RACE_MENU_SETTINGS);
    /* port: the Graphics screen closed; its settings the race takes now, so the view distance shows on this frame */
    if (address == 0x423d28) track_viewer_graphics_close(block + RACE_MENU_KEPT);
}

/* 00463f80 on the pointer's place whether it is shown or not: the keys' steps move it onto their item (00464038) */
static int32_t inside(void *ctx, int16_t l, int16_t r, int16_t t, int16_t b)
{
    return (void)ctx, pointer_in_rect(l, r, t, b);
}

/* 004109b4: a chat line waiting (none racing alone) */
static int16_t chat(void *ctx)
{
    const MenuCtx *c = ctx;
    return c->m->link != NULL ? c->m->link->any_ready() : 0;
}
static void blit_own(void *ctx, const uint8_t *shape)
{
    const QuadTarget t = target(ctx);
    if (shape != NULL) blit_shape_placed(&t, shape);
}

/* 00473ad0: 0xff skipped, at x, y less the hot spot (the words at +8, +0xa) */
static void blit_at(void *ctx, const uint8_t *shape, int32_t x, int32_t y)
{
    const QuadTarget t = target(ctx);
    if (shape == NULL) return;
    const int16_t hx = (int16_t)(shape[8] | shape[9] << 8), hy = (int16_t)(shape[10] | shape[11] << 8);
    blit_shape_at_transparent(&t, shape, x - hx, y - hy);
}

/* [004c6194] reads the mouse as it is: the race syncs no pointer, so a click that started it is not taken for one here */
static int16_t buttons(void *ctx) { return (void)ctx, pointer_sync_from_os(), (int16_t)pointer_read_buttons(); }
static int32_t ticks(void *ctx) { return (void)ctx, timer_ticks_since_last(); }
static uint16_t key(void *ctx)
{
    MenuCtx *c = ctx;
    if (!c->port_keys_marked) port_log("mark:race_menu\n"), c->port_keys_marked = 1;   /* port (test harness): the menu reads its keys from here */
    return (uint16_t)input_get_key();
}
static int16_t ask(void *ctx, const char *question) { return (void)ctx, (int16_t)glue_yes_no(NULL, question); }  /* 00465f4c */
static void notice(void *ctx, const char *text, int32_t time)   /* 00467214 */
{
    (void)ctx;
    char own[NET_OTHERS_TEXT];
    glue_banner_wait(NULL, link_race_end_text(text, own, sizeof own), time);   /* port: the host alone says who went (net_others.h) */
}
/* 00410b7c (the deadline) and 00410c18 in a link race; alone nothing is sent and every wait ends */
static void net_send(void *ctx, int32_t to)
{
    MenuCtx *c = ctx;
    if (c->m->link != NULL) link_out(c), c->m->link->deadline(to), link_in(c);
}

static int32_t net_wait(void *ctx, int32_t what)
{
    MenuCtx *c = ctx;
    if (c->m->link == NULL) return 1;
    link_out(c);
    const int32_t r = c->m->link->wait(what);
    link_in(c);
    return r;
}

static void take(void *ctx, int32_t kind)
{
    RaceState *race = ((MenuCtx *)ctx)->m->race;
    race_chase_take(race, &race->chase, kind);
}

static void view_screen(void *ctx, int32_t a, int32_t b) { (void)ctx, (void)a, (void)b; }

static void put16(uint8_t *b, int at, int16_t v) { b[at] = (uint8_t)v, b[at + 1] = (uint8_t)((uint16_t)v >> 8); }

static void world_from_race(const DriveMenu *m, RaceMenuWorld *w)
{
    const RaceState *race = m->race;
    uint8_t *const image = config_current()->image + SETTINGS_AT;  /* 00524df9 is config.dat's */
    track_viewer_options_to_settings(image + RACE_MENU_KEPT);  /* the race's option bytes, F2 to F4 included, as they are now */
    memcpy(w->settings, image, RACE_MENU_SETTINGS);
    put16(w->settings, RACE_MENU_MUSIC, drive_audio_music_setting());
    put16(w->settings, RACE_MENU_TRACK, (int16_t)race->track);
    put16(w->settings, RACE_MENU_VARIANT, (int16_t)race->track_variant);
    memcpy(w->saved, w->settings, RACE_MENU_SETTINGS);
    w->screen_kind = w->settings[RACE_MENU_KEPT + 2], w->unknown_4fb785 = w->settings[RACE_MENU_KEPT + 4];
    w->unknown_4fb787 = w->settings[RACE_MENU_KEPT + 6];
    w->sky_off = w->settings[RACE_MENU_KEPT + 8];
    w->high = 1;
    w->race_type = race->race_type, w->player = race->player;
    for (int k = 0; k < RACE_MENU_CARS; k++) w->car_node[k] = race->cars[k] != NULL ? race->cars[k]->node : 0;
    if (race->cars[race->player] != NULL) w->player_unknown_512 = race->cars[race->player]->physics;
    w->view_surface = MENU_SURFACE;
    w->playback = race->playback, w->dropped = race->dropped, w->german = (int16_t)resource_german();
    w->mouse_on = (int16_t)pointer_active();
    w->esc_down = esc_down();
    w->end_state = race->end_state, w->unknown_4fbb0c = race->unknown_4fbb0c, w->net_game = race->unknown_4fb7d4;
    if (m->link != NULL) w->unknown_50a5b6 = *m->link->stage_flag;
    w->follow = race->chase.kind, w->phase = race->phase;
    w->unknown_513e50 = m->keys->pending;
    w->leader = (int16_t)(race->car_count > race->racers ? race_racer_at(race, 0) : race->by_progress[LEADER_PLACE]);  /* 00509e60 */
    if (m->words != NULL) w->unknown_4c5cca = m->words->music_started;
}

/* What the menu's option screens changed outlives it, as the block it works in is the game's (00524df9): the music
 * and volume words and the graphics' five back into config.dat's image, the volumes into the followed slot, the
 * option bytes */
static void world_to_race(const DriveMenu *m, const RaceMenuWorld *w, const uint8_t before[RACE_MENU_SETTINGS])
{
    enum { VOLUMES = RACE_MENU_UNKNOWN_E69 + 2 - RACE_MENU_MUSIC, KEPT_BYTES = 10 };
    uint8_t *const image = config_current()->image + SETTINGS_AT;
    memcpy(image + RACE_MENU_MUSIC, w->settings + RACE_MENU_MUSIC, VOLUMES);
    memcpy(image + RACE_MENU_KEPT, w->settings + RACE_MENU_KEPT, KEPT_BYTES);
    RaceEntry *const followed = &m->race->entries[race_slot(m->race->player)];
    const int p = w->player;
    if (p >= 0 && p < RACE_MENU_CARS) {
        if (memcmp(before + RACE_MENU_UNKNOWN_E69, w->settings + RACE_MENU_UNKNOWN_E69, 2) != 0)
            followed->sound_volume = w->unknown_4fb817[p];
        if (memcmp(before + RACE_MENU_MUSIC_VOLUME, w->settings + RACE_MENU_MUSIC_VOLUME, 2) != 0)
            followed->music_volume = w->unknown_4fb81b[p];
    }
    track_viewer_options_from_settings(image + RACE_MENU_KEPT);  /* the window, image, distance, cars and horizon to the race */
}

void drive_menu_run(void *menu)
{
    DriveMenu *m = menu;
    if (!m->ready || m->race->track < 0) return;  /* no map past track 8: 00447564 draws none, --drive opens none; port (added tracks): their map is drawn from the TRI (pause_map.h) */
    pointer_range(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);   /* port: the replay's controls may have had it over a wide screen's sides */
    /* 00524834, the screen the Yes / No box (00465f4c) grabs; the menu's own surface when there is no such picture */
    static uint8_t own[VIDEO_WIDTH * VIDEO_HEIGHT];
    int32_t sw = 0, sh = 0;
    uint8_t *pixels = ea_picture_pixels(ea_screen(), &sw, &sh);
    if (pixels == NULL || sw != VIDEO_WIDTH || sh != VIDEO_HEIGHT) pixels = own;
    RaceMenuWorld w = { 0 };
    world_from_race(m, &w);
    static PauseMap added;
    const PauseMap *port_map = NULL;
    if (m->race->track >= TRACK_ADDED_FIRST && m->race->tri != NULL && pause_map_layout(&added, m->race->tri, m->race->mirrored))
        port_map = &added, w.port_map = &added.map;
    MenuCtx c = { m, &w, pixels, platform_ticks_ms(), 0, 0, NULL, 0, port_map };
    if (m->link != NULL) c.stood_in = stood_in_now(m->link);
    const RaceMenuOps ops = { &c, call, sounds, kept, fill, fade, set_palette, mode, clip, surface_free, surface_new,
                              select_surface, present, pointer_to, music, load, load_inventory, unload, palette, number,
                              inside, chat, blit_own, blit_at, buttons, ticks, key, ask, notice, net_send, net_wait,
                              take, view_screen };
    uint8_t before[RACE_MENU_SETTINGS];
    memcpy(before, w.settings, sizeof before);
    race_menu(&w, &ops);
    world_to_race(m, &w, before);
    if (m->link != NULL) link_out(&c);
    if (m->link != NULL && w.port_player_quit != 0) net_return_quit();   /* port: a guest is told so on the Multiplayer screen */
    m->race->dropped = w.dropped, m->race->end_state = w.end_state, m->keys->pending = w.unknown_513e50;
    if (m->words != NULL) m->words->music_started = w.unknown_4c5cca;
}

int drive_menu_open(DriveMenu *m, const char *data_root)
{
    if (video_back_buffer() != NULL) {
        m->shared = m->ready = 1;
        return 1;
    }
    timer_init();
    if (!video_init()) return 0;
    resource_init(data_root, 0);
    if (!pointer_load(0) || !text_init()) {
        drive_menu_close(m);
        return 0;
    }
    m->ready = 1;
    return 1;
}

void drive_menu_show_race(const DriveMenu *m, const uint8_t *picture, int w, int h, const uint8_t *palette)
{
    int32_t sw = 0, sh = 0;
    uint8_t *const screen = m->ready ? ea_picture_pixels(ea_screen(), &sw, &sh) : NULL;
    if (screen == NULL || sw != VIDEO_WIDTH || sh != VIDEO_HEIGHT || w < VIDEO_WIDTH || w % VIDEO_WIDTH != 0 || h * VIDEO_WIDTH != w * VIDEO_HEIGHT) return;
    const int step = w / VIDEO_WIDTH;   /* the race's render scale: one pixel of each step x step */
    for (int y = 0; y < VIDEO_HEIGHT; y++)
        for (int x = 0; x < VIDEO_WIDTH; x++) screen[y * VIDEO_WIDTH + x] = picture[(size_t)y * (size_t)step * (size_t)w + (size_t)x * (size_t)step];
    video_set_palette(0, 256, palette);
    pointer_range(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
}

void drive_menu_close(DriveMenu *m)
{
    if (m->shared) {
        m->shared = m->ready = 0;
        return;
    }
    text_free();
    pointer_free();
    video_shutdown();
    m->ready = 0;
}

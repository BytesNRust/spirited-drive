/* The checked menus' boxes: the banner, the yes/no and name boxes, the save and replay boxes (menu_glue.h; split from menu_glue.c by responsibility). */
#include "game/sys/usage_counts.h"
#include "game/frontend/menu_glue_private.h"
#include "game/frontend/link_mode_glue.h"
#include "game/frontend/link_central.h"
#include "game/frontend/link_game.h"
#include "game/frontend/tournament_variants.h"
#include "game/frontend/variant_rule.h"
#include "game/viewer/track_viewer.h"

#include "game/frontend/pad_keyboard_draw.h"
#include "game/frontend/pad_keyboard_input.h"
#include <string.h>
#include <strings.h>

static const MessageBannerOps BANNER = { width, picture_new, picture_shape, shade_table, select_picture,
                                         select_default, grab, shade_set, shade_polygon, colour, frame, styles,
                                         style, centred, blit_at, blit_picture, flip, picture_free, NULL };
static uint8_t banner_palette[PALETTE_PUT_BYTES];  /* 00520dd8 */

/* 0046667c (message_banner.c) */
static void banner(void *ctx, const char *text)
{
    (void)ctx;
    video_get_palette(banner_palette);
    const MessageBannerInputs in = { ea_screen(), banner_palette };
    message_banner_show(text, &in, &BANNER);
}

/* 00467214 (message_banner.c); port: `logged`, when not NULL, is what the log tells in place of a text that must not reach it */
static void banner_wait(const char *text, int32_t time, const char *logged)
{
    const int lost = strcmp(text, "Connection Terminated") == 0 || strcmp(text, "Verbindung abgebrochen") == 0;   /* port (online): read before the next line may reword it */
    text = link_central_lost_text(text, resource_german());
    char one[256];
    message_banner_one_line(logged != NULL ? logged : text, one, sizeof one);
    port_log("mark:banner=%s\n", one);   /* port: a walk waits on it (one line: a text of several is told with spaces) */
    const MessageBannerWaitOps ops = { music, picture_new, picture_shape, select_picture, grab, banner,
                                       deadline_set, blit_at, picture_free, show, deadline_passed, key, buttons,
                                       select_default, blit_picture, flip, width, NULL };
    int active = pointer_active(), held = 0;
    message_banner_wait(text, time, ea_screen(), &active, &held, &ops);
    /* port (online): the host left: after its banner, the notice that the own mode is back */
    if (lost) link_mode_banner_lost();
}

void menu_glue_banner_wait(void *ctx, const char *text, int32_t time)
{
    (void)ctx;
    banner_wait(text, time, NULL);
}

void menu_glue_banner_wait_secret(void *ctx, const char *text, int32_t time, const char *logged)
{
    (void)ctx;
    banner_wait(text, time, logged);
}

static void dialog_poll(void *ctx, DialogPointer *p)
{
    (void)ctx;
    int x, y;
    pointer_sync_from_os();
    pointer_position(&x, &y);
    p->x = x, p->y = y;
}
/* 00441798 on the box's own short 00524790 (ctx its DialogPointer) */
static void dialog_show(void *ctx) { pointer_show(), ((DialogPointer *)ctx)->active = pointer_active(); }
static int32_t dialog_buttons(void *ctx, DialogPointer *p)
{
    dialog_poll(ctx, p);
    return pointer_read_buttons();
}
static void dialog_mark(void *ctx, DialogPointer *p)
{
    (void)ctx;
    p->mark_x = (int16_t)p->x, p->mark_y = (int16_t)p->y;
    pointer_mark();
}
static void ramp(void *ctx, int use_shadow) { (void)ctx; text_ramp(use_shadow); }
static void draw_text(void *ctx, const char *text, int32_t x, int32_t y) { (void)ctx; text_draw(text, x, y); }

/* 00463934 (text_box.c) */
static void boxed(void *ctx, const char *text, int32_t x, int32_t y)
{
    (void)ctx;
    const TextBoxOps ops = { width, picture_new, picture_shape, select_picture, grab, ramp, draw_text, nothing,
                             blit_at, select_default, blit_picture, flip, picture_free, NULL };
    text_box_show(text, x, y, ea_screen(), &ops);
}

/* 00465f4c (yes_no_box.c) */
/* port: a link game goes on being served under a question, as the original's service thread did: unserved for a while, this machine is
 * taken for gone by the others */
static void asking_service(void *ctx)
{
    music(ctx);
    if (menu_words.link_game != 0) link_service();
}

int32_t menu_glue_yes_no(void *ctx, const char *text)
{
    (void)ctx;
    video_get_palette(banner_palette);
    const MessageBannerInputs in = { ea_screen(), banner_palette };
    int x, y;
    pointer_position(&x, &y);
    DialogPointer p = { pointer_active(), 0, x, y, x, y };
    const YesNoOps ops = { &BANNER, shadowed, boxed, nothing, dialog_poll, dialog_show, dialog_buttons, click, move_to,
                           dialog_mark, key, asking_service, sound, drain, &p };
    const int32_t yes = yes_no_box(text, resource_german(), &p, &in, &ops);
    *pointer_active_word() = (int16_t)p.active;  /* 00465f4c sets and clears the one word itself */
    return yes;
}

static int32_t typed(void *ctx) { (void)ctx; return input_next_char(); }
static int32_t pointer_poll(void *ctx) { (void)ctx; pointer_sync_from_os(); return pointer_read_buttons(); }

/* 0043d4c0 for the name box: the menus' joystick button (a pad's button too, as the menus read it) in the state's joystick_key,
 * which the box takes for Enter (the exe's own path, unwired in the port until now) */
static void pad_button(void *ctx) { ((TextEntryState *)ctx)->joystick_key = input_menu_button(); }

/* port (pad-only play): the pad keyboard under the name box, drawn on the original path (a shaded panel, a frame on the cell under the cursor, the
 * box's own text style); read from the first gamepad */
static int pad_kb_active(void *ctx) { (void)ctx; return platform_last_input_pad(); }
static uint32_t pad_kb_mask(void *ctx)
{
    (void)ctx;
    RawPad raw;
    return platform_joy_count() > 0 && platform_joy_raw(0, &raw) ? padkb_mask_of_raw(&raw) : 0;
}
static uint32_t pad_kb_now(void *ctx) { (void)ctx; return platform_ticks_ms(); }
static void pad_kb_panel(void *ctx, int x, int y, int w, int h)
{
    uint8_t palette[768];
    uint8_t table[0x100];
    video_get_palette(palette);
    shade_table(ctx, 0x9000, 0x9000, 0x9000, palette, table);
    shade_set(ctx, table);
    const int32_t box[8] = { x, y, x + w - 1, y, x + w - 1, y + h - 1, x, y + h - 1 };
    shade_polygon(ctx, 4, box);
    frame(ctx, x, y, x + w - 1, y + h - 1, colour(ctx, 0xffffff));
}
static void pad_kb_cell(void *ctx, int x, int y, int w, int h, const char *glyph, int selected)
{
    if (selected) frame(ctx, x, y, x + w - 1, y + h - 1, colour(ctx, 0xffff00));
    style(ctx, 1);
    centred(ctx, glyph, x + w / 2, y + 4);
}
static void pad_kb_footer(void *ctx, const char *text, int cx, int y)
{
    enum { ROOM = PADKB_FOOT_MIN_W - 2 * PADKB_PANEL_PAD };
    style(ctx, 1);
    const int32_t w = text_width(text);
    if (w <= ROOM) centred(ctx, text, cx, y);
    else text_draw_smooth(text, cx - ROOM / 2, y, ROOM, w);   /* the line longer than the panel's text room is drawn smaller to fit it */
}
static void pad_kb_draw(void *ctx, const PadKb *kb)
{
    const PadKbDraw d = { ctx, pad_kb_panel, pad_kb_cell, pad_kb_footer };
    padkb_draw(kb, &d);
}
static const TextEntryPadKb PAD_KB = { pad_kb_active, pad_kb_mask, pad_kb_now, pad_kb_draw };

/* 004626d0 (text_entry.c); no German keyboard layout switch (004770a0 / 0047706c) */
static int32_t text_field(void *ctx, char *text, int32_t length, int32_t x, int32_t y, int32_t one)
{
    (void)ctx;
    TextEntryState st = { ea_screen(), (int16_t)pointer_active(), 0, 0 };
    const TextEntryOps ops = { width, picture_new, picture_shape, select_picture, select_default, nothing, grab, flip,
                               blit_at, blit_picture, blit_at, style, shadowed, key, music, drain, pointer_poll,
                               pad_button, typed, ticks, picture_free, nothing, nothing, &st, &PAD_KB };
    int16_t *const was = pointer_bind_active(&st.pointer_active);
    const int32_t result = text_entry_edit(text, length, x, y, one, resource_german(), &st, &ops);
    pointer_bind_active(was);
    return result;
}

/* 004667fc (name_box.c) on the name at 00524df0, which is config.dat's: the port keeps it in frontend_player_name too,
 * so the image takes it at once (00466ae4 copies it to player 0's record, 0042702c to the race's entry) */
int32_t menu_glue_name_box(void *ctx, char *name)
{
    (void)ctx;
    pointer_forget_presses();   /* port: the second click of a double click on Game Mode is not one on the box */
    video_get_palette(banner_palette);
    const MessageBannerInputs in = { ea_screen(), banner_palette };
    const NameBoxOps ops = { &BANNER, nothing, text_field, sound, NULL };
    NameBoxState st = { &menu_cheats.keys_506, &menu_cheats.keys_50a };
    const int32_t taken = name_box_show(name, resource_german(), &in, &st, &ops);
    config_dat_set_name(config_current(), name);
    return taken;
}
/* 0042a680 / 0042a9f8's calls: ctx the game state; the saves' and replays' directory the player's ("") */
int16_t ask(void *ctx, const char *text) { return (int16_t)menu_glue_yes_no(ctx, text); }
static int32_t exists(void *ctx, const char *path) { (void)ctx; return save_files_exists(path); }
static void remove_file(void *ctx, const char *path) { (void)ctx; save_files_remove(path); tournament_variants_remove(path); }
/* port (dep56): Restomod writes the tournament's variants next to the save, every save; Stock and Restored leave none
 * (one a former save of the same name left is removed, so a load never reads another tournament's) */
static int32_t save_game(void *ctx, const char *path)
{
    const int32_t saved = game_file_save(path, ctx, &save_files_ops);
    if (saved && variant_switches_on()) tournament_variants_save(path);
    else if (saved) tournament_variants_remove(path);
    return saved;
}
static int32_t save_replay(void *ctx, const char *path) { (void)ctx; port_usage_replay_saved(); return game_file_copy_replay(path, &save_files_ops); }
/* port (dep59 step 3): a race with an added car is kept as NAME.RPX, from its Replay.rpx: the box's NAME.rpl made so */
static void added_path(const char *path, char *out, size_t cap)
{
    const size_t n = strlen(path);
    snprintf(out, cap, "%.*s.RPX", (int)(n >= 4 && strcasecmp(path + n - 4, ".rpl") == 0 ? n - 4 : n), path);
}
static int32_t exists_added(void *ctx, const char *path)
{
    char named[GAME_FILE_PATH];
    (void)ctx;
    added_path(path, named, sizeof named);
    return save_files_exists(named);
}
static int added_saved;   /* the box kept a NAME.RPX */
static int32_t save_replay_added(void *ctx, const char *path)
{
    port_usage_replay_saved();
    char named[GAME_FILE_PATH];
    (void)ctx;
    added_path(path, named, sizeof named);
    size_t size = 0;
    uint8_t *file = platform_read_user_file(TRACK_VIEWER_ADDED_REPLAY, &size);
    const int ok = file != NULL && platform_write_user_file(named, file, size);
    if (file != NULL) platform_free_file(file);
    if (!ok) port_log("replay box: %s not written\n", named);
    added_saved = ok;
    return ok ? (int32_t)size : 0;
}
static void redraw(void *ctx, int32_t eax, int32_t edx) { (void)ctx, (void)eax, (void)edx; pointer_show(); }

/* 0042a680 (save_box.c) */
void glue_save_box(char *name, uint8_t *config, uint8_t *game, int16_t lost_vegas)
{
    video_get_palette(banner_palette);
    const MessageBannerInputs in = { ea_screen(), banner_palette };
    const SaveBoxOps ops = { &BANNER, text_field, sound, exists, ask, remove_file, save_game, menu_glue_banner_wait, redraw,
                             game };
    SaveBoxState st = { config, game, lost_vegas, "" };
    save_box_show(name, resource_german(), &in, &st, &ops);
}

/* 0042a9f8 (replay_box.c): the last race's Replay.rpl (0042a5e8 reads gamedata/replay/, the player's directory)
 * copied to the name */
void glue_replay_box(char *name, uint8_t *config)
{
    video_get_palette(banner_palette);
    const MessageBannerInputs in = { ea_screen(), banner_palette };
    const int added = track_viewer_last_replay_added();   /* port (dep59 step 3): its Replay.rpx, kept as NAME.RPX */
    const SaveBoxOps ops = { &BANNER, text_field, sound, added ? exists_added : exists, ask, remove_file, added ? save_replay_added : save_replay,
                             menu_glue_banner_wait, redraw, NULL };
    added_saved = 0;
    replay_box_show(name, resource_german(), &in, config, "", &ops);
    if (added_saved) {   /* config.dat names it with its .RPX, so Load Replay plays it (a Replay.rpx's way) */
        char *const kept = (char *)config + REPLAY_BOX_NAME_AT;
        const size_t n = strnlen(kept, REPLAY_BOX_NAME_SIZE);
        if (strchr(kept, '.') == NULL && n + 5 <= REPLAY_BOX_NAME_SIZE) memcpy(kept + n, ".RPX", 5);
    }
}

void glue_banner_wait(void *ctx, const char *text, int32_t time) { menu_glue_banner_wait(ctx, text, time); }

int32_t glue_yes_no(void *ctx, const char *text) { return menu_glue_yes_no(ctx, text); }
void glue_banner(void *ctx, const char *text) { banner(ctx, text); }
void glue_drain(void *ctx) { drain(ctx); }
void glue_boxed(void *ctx, const char *text, int32_t x, int32_t y) { boxed(ctx, text, x, y); }
/* port (dep59 step 4b, T6): the name box's field on its own (004626d0, free text), for the CONTENT screen's edition name box */
int32_t glue_text_field(char *text, int32_t max, int32_t x, int32_t y) { return text_field(NULL, text, max, x, y, 1); }

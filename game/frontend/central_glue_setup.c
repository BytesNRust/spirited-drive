/* Control Central's Setup side: the graphics options, the race options, the car setup and the showcase (central_glue.c has the rest; central_glue_private.h is what they share).
 * Split out of central_glue.c; no behaviour change. */
#include "game/sys/usage_counts.h"
#include "game/frontend/central_glue_private.h"
#include "game/frontend/card_marks.h"
#include "game/frontend/car_pick.h"
#include "game/frontend/track_pick.h"
#include "formats/stock_content.h"
#include "game/frontend/link_mode_glue.h"
#include "game/race/lobby_rules.h"
#include "game/race/weather.h"
#include "game/frontend/lunar_art.h"
#include "game/frontend/added_best_art.h"
#include "game/sys/car_pieces.h"
#include "game/sys/edition_file.h"
#include "game/sys/car_looks.h"
#include "game/sys/text.h"
#include "game/sys/track_pieces.h"
#include "game/sys/track_registry.h"
#include "game/frontend/edition_rules.h"
#include "game/frontend/net_return.h"
#include "game/frontend/unlock_level.h"
#include "game/frontend/variant_rule.h"
#include "game/frontend/tournament_variants.h"

/* Cancel or Escape: the settings back as they were on entry, and the config.dat image with them -- the view distance
 * is one of the screen's shorts there, not in port.cfg, so the kept image is what puts it back. Both are kept for as
 * long as the screen may be up, which is what the file scope is for. */
static PortSettings port_settings_was;
static uint8_t config_current_kept_image[GRAPHICS_KEPT];

static void own_put_back(void *ctx, PortSettings *settings)
{
    (void)ctx;
    *settings = port_settings_was;
    memcpy(config_current()->image + 9, config_current_kept_image, GRAPHICS_KEPT);
}

/* port: the Graphics screen (graphics_own.c) from Options (mode 0, with the second page) and from the race's pause menu
 * (mode 1, GraphicsPlus.race: the rows the next race reads are dimmed there). Both edit port.cfg; the view distance is
 * config.dat's own short, which the race's menu takes back through its image. The race applies what it can when the
 * menu closes (drive_menu.c, track_viewer_graphics_apply). */
static void graphics(void *ctx, int32_t mode)
{
    port_usage_screen(USAGE_SCREEN_GRAPHICS);
    static int16_t showing;  /* 004f9e8c */
    const int cg_race = mode != 0;
    PortSettings port = port_settings_load();
    const PortSettings was = port;
    int desktop_w = 0, desktop_h = 0;
    const int has_desktop = platform_desktop_size(&desktop_w, &desktop_h);
    GraphicsPlus plus = { &port, has_desktop ? screen_format_nearest(desktop_w, desktop_h) : SCREEN_4_3, cg_race, port.f3_ultra };
    cg_opt_in();
    /* after opt_in: it writes Options' unsaved edits into the image, which Cancel must keep */
    port_settings_was = port;
    memcpy(config_current_kept_image, config_current()->image + 9, GRAPHICS_KEPT);
    /* port: the palette that brought this screen up, kept: it fades the whole display out as it closes (00423d28's
     * close_screen), so the styles rebuilt after it must be built from this copy rather than from what is left on the
     * display -- which is that palette faded down to black, and a ramp built from black is not the caller's menu. */
    uint8_t caller_palette[PALETTE_PUT_BYTES];
    memcpy(caller_palette, cg_screen_palette, sizeof caller_palette);
    const GraphicsMenuState st = { config_current()->image + 9, &showing, cg_word_52b302(), pointer_active_word(), &cg_g.buttons,
                                   ea_screen_slot(), &cg_g.inverse, stage_word(), &plus };
    const GraphicsMenuOps ops = {
        move_to, load_art, no_inverse, music_feed, shape, cg_palette_set, poll, mark, in_rect, select_picture, blit,
        picture_shape, select_default, hide, nothing, flip, show, buttons, styles, fade_in, deadline_set, sound,
        nothing, ticks, activate, cg_key, click, off, music, net_sync, cg_deadline_passed, fade_out, free_handle_inverse,
        free_bank, ctx, cg_plus_text, plus_text_width, cg_plus_panel, cg_plus_save,
        /* port: the screen's own background, its shape with the palette that goes with it, and its title. The race's
         * pause menu gets the same ones as Options. */
        cg_own_bgnd, cg_own_bgnd_shape, own_title_text, own_put_back,
        /* port: the letters go through the draw that restores the clean background under them */
        own_plus_text,
        /* port: whether the display is already dark, so the screen skips a fade of a display Options has already
         * faded out rather than scaling zeros for seventeen vblanks */
        cg_display_dark, central_page_arrow_size, central_page_arrow,
        /* port: the page indicator's count at the CD buttons' size */
        { glue_plus_text_scaled, own_plus_text_scaled, glue_plus_text_width_scaled } };
    input_function_keys(&showing);
    input_page_keys(!cg_race);
    /* port: graphics_own.c, the port's own screen, from Options and from the race's pause menu alike */
    graphics_own(&st, &ops);
    /* the screen put its own palette on and faded the display out as it left; the one that brought it up goes
     * back, so whatever is on screen afterwards is drawn the way its own caller means */
    text_build_styles_from(caller_palette);
    input_page_keys(0);
    input_function_keys(NULL);
    cg_opt_out();
    /* port: the screen's settings changed (Done): the window takes them now, not at the next start */
    const PortSettings now = port_settings_load();
    if (mode == 0 && (was.format != now.format || was.scale_integer != now.scale_integer
                      || was.fullscreen != now.fullscreen || was.refresh_hz != now.refresh_hz)) {
        const PlatformConfig config = port_platform_config(NULL);
        if (!platform_reconfigure(&config)) port_log("graphics: the window keeps its old settings\n");
    }
}

/* check_options (00403760) on config.dat's image (the sub-screens' shorts taken from it first): the options after a race, mode
 * 0 from 0040b648, 1 from 0040c710 */
int32_t glue_check_options(int32_t mode)
{
    ConfigDat *const config = config_current();
    cg_opt_out();
    const CheckOptionsOps ops = {
        move_to, load_art, no_inverse, shape, cg_palette_set, poll, mark, in_rect, select_picture, blit, select_default,
        hide, picture_shape, flip, show, buttons, fade_in, deadline_set, sound, nothing, ticks, activate, cg_key, click,
        fade_out, free_handle_inverse, free_bank, cg_audio, graphics, cg_controls, cg_load_save, cg_load_save2, music_fade_to,
        off, music, cg_deadline_passed, no_wait, music_feed, save_config, NULL };
    const int16_t language = (int16_t)resource_german();
    const CheckOptionsState st = { config->image, &menu_words.link_game, &language, pointer_active_word(), &cg_g.buttons,
                                   ea_screen_slot(), &cg_g.inverse, stage_word() };
    const int32_t done = check_options(mode, &st, &ops);
    cg_opt_out();
    return done;
}

/* 00447564's option screens from the race's pause menu, on config.dat's image: 004015dc with eax 2 (audio), 00423d28
 * with eax 1 (graphics, no resolution) */
void glue_race_option(uint32_t address)
{
    if (address == 0x4015dc) cg_audio(NULL, 2);
    else if (address == 0x423d28) graphics(NULL, 1);
}

/* port: the Extras row opens the EXTRAS screen over this screen's picture; Done writes the mode's file and the unlock
 * level back into config.dat, and extras_apply re-reads it for Control Central (the cheats, mirror, ghosts). */
static void options_extras(void *ctx)
{
    (void)ctx;
    ConfigDat *const config = config_current();
    glue_extras_screen((int16_t)unlock_level_get(config));
    cg_level_read();
    cg_extras_apply();
}

/* port (dep59 showcase): the three settings Options keeps, for the showcase's SETUP panel, through the same shorts: transmission 0 automatic
 * or 1 manual; ABS and traction control 0 on, 1 off or 2 not offered */
void cg_setup_get(int *transmission, int *abs, int *traction)
{
    ConfigDat *const config = config_current();
    const RaceSettings before = cg_settings_of();
    config_dat_set_race(config, &before);
    cg_opt_out();
    *transmission = cg_opt[OPT_TRANSMISSION], *abs = cg_opt[OPT_ABS], *traction = cg_opt[OPT_TRACTION];
}

/* port (2026-11-19): the same for the car whose page is shown, not the one the player had chosen when the page opened: ABS and traction control
 * are "not offered" (2) or take a value by that car's own tables (race_settings_car_offers), as Options reads them for the car it is on; a car that
 * offers one the player's own does not starts it at Options' default (ABS on, traction control off) */
void cg_setup_get_for(int car, int *transmission, int *abs, int *traction)
{
    int offers_abs, offers_traction;
    cg_setup_get(transmission, abs, traction);
    race_settings_car_offers(car, &offers_abs, &offers_traction);
    *abs = !offers_abs ? 2 : *abs == 2 ? 0 : *abs;
    *traction = !offers_traction ? 2 : *traction == 2 ? 1 : *traction;
}

void cg_setup_put(int transmission, int abs, int traction)
{
    ConfigDat *const config = config_current();
    const RaceSettings before = cg_settings_of();
    config_dat_set_race(config, &before);
    cg_opt_out();
    cg_opt[OPT_TRANSMISSION] = (int16_t)transmission, cg_opt[OPT_AUTOMATIC] = transmission == 0;
    if (abs != 2) cg_opt[OPT_ABS] = (int16_t)abs;   /* a value the shown car takes, whatever the player's own car offers */
    if (traction != 2) cg_opt[OPT_TRACTION] = (int16_t)traction;
    cg_opt_in();
    RaceSettings after = before;
    if (config_dat_get_race(config, &after)) cg_settings_put(&after);   /* as Options does on leaving: the car flags come back to the globals */
}

void cg_options(void *ctx)
{
    ConfigDat *const config = config_current();
    const RaceSettings before = cg_settings_of();
    config_dat_set_race(config, &before);
    cg_opt_out();
    const OptionsMenuOps ops = {
        move_to, load_art, no_inverse, music_feed, shape, cg_palette_set, styles, poll, mark, in_rect, select_picture,
        blit, select_default, hide, nothing, picture_shape, nothing, flip, show, buttons, fade_in, deadline_set, sound,
        ticks, activate, cg_key, click, fade_out, free_handle_inverse, free_bank, cg_audio, graphics, cg_controls, cg_load_save,
        music_fade_out, music_end, music_start, cg_credits, music_pick, cg_opt_car_flags, music_fade_to, off, music, net_sync,
        cg_deadline_passed, ctx, options_extras, central_options_plus_text, plus_text_width, cg_plus_panel };
    OptionsMenuState st = {
        &cg_opt[OPT_TRANSMISSION], &cg_opt[OPT_AUTOMATIC], &cg_opt[OPT_ABS], &cg_opt[OPT_TRACTION], &cg_opt[OPT_RACE_TYPE],
        &cg_opt[OPT_TRACK], &cg_opt[OPT_OPPONENT], &cg_opt[OPT_CAR], &cg_opt[OPT_NET_CAR], &cg_opt[OPT_LAPS], &cg_opt[OPT_DIFFICULTY],
        &cg_opt[OPT_MUSIC_VOLUME], &menu_words.link_game, pointer_active_word(), &cg_g.buttons, ea_screen_slot(), &cg_g.inverse,
        cg_word_52b302(), stage_word(), &menu_words.redraw };
    options_menu(&st, &ops);
    cg_opt_in();
    RaceSettings after = before;
    if (config_dat_get_race(config, &after)) cg_settings_put(&after);
    cg_tournament_leave_closed();   /* port (dep59 step 4): a tournament game loaded in an edition that closes it */
    cg_variant_choice_apply();   /* port (dep65): get_race zeroes the variants; Restomod's come back from the player's choice */
    cg_tournament_variants_apply();   /* port (dep56): get_race zeroes the variants; a tournament (one loaded too) runs its own */
}

/* config.dat's race settings and unlock level into the globals, as the draft read them */
void cg_load(void)
{
    ConfigDat *const config = config_current();
    RaceSettings s;
    if (!config_dat_get_race(config, &s)) {
        ConfigDat defaults;
        config_dat_defaults(&defaults, resource_german());
        config_dat_get_race(&defaults, &s);
    }
    cg_settings_put(&s);
    cg_level_read();
    cg_races_from_state();
}

/* 00466ae4 before Control Central: the game state for a new tournament (the controls, the names: config.dat's for
 * player 0, the computer players' for the rest), the race settings read from config.dat and put back to it */
void glue_game_reset(void)
{
    cg_load();
    RaceSettings s = cg_settings_of();
    FrontendSession f = cg_session_of();
    tournament_new(cg_game_state, &s, config_current(), &f);
    cg_settings_put(&s);
    cg_session_put(&f);
    tournament_variants_reset();   /* port (dep56): a new tournament's are the base until chosen */
    config_dat_set_race(config_current(), &s);
    /* the original's settings are config.dat's own words, so tournament_reset's variant = 0 clears 00524e83 */
    config_dat_new_session(config_current());
}

/* 00408724 on Control Central's words */
void cg_showcase(void *ctx)
{
    const ShowcaseGlue in = { &cg_g.player_car, &cg_g.race_type, &cg_g.track, pointer_active_word(), &cg_g.buttons, cg_car_flags, ctx, NULL, 0 };
    glue_showcase(&in);
}

/* port (2026-11-23): the showcase of the rival's car (the opponent card's click): the same page without the SETUP tile, which is the player's car's */
void cg_showcase_rival(void *ctx)
{
    const ShowcaseGlue in = { &cg_g.player_car, &cg_g.race_type, &cg_g.track, pointer_active_word(), &cg_g.buttons, cg_car_flags, ctx, NULL, 1 };
    glue_showcase(&in);
}

/* port (dep59 section 4): ControlCentralOps.showcase_carousel: the showcase leaving on its Next / Previous */
int32_t cg_showcase_carousel(void *ctx, int rival, int entry)
{
    int16_t step = (int16_t)entry;   /* in: the step it is entered by; out: the one it leaves on */
    const ShowcaseGlue in = { &cg_g.player_car, &cg_g.race_type, &cg_g.track, pointer_active_word(), &cg_g.buttons, cg_car_flags, ctx, &step, rival != 0 };
    glue_showcase(&in);
    return step;
}

int cg_central_up;  /* the race settings live in g while Control Central runs */

/* A window closed in the menus (port: the original quits only through them): the race settings into config.dat's
 * image as on leaving Control Central, while it runs */
void glue_settings_to_config(void)
{
    if (!cg_central_up) return;
    const RaceSettings s = cg_settings_of();
    config_dat_set_race(config_current(), &s);
    cg_level_to_image();
}

/* The checked menus run over game/sys and ea_lib (glue, no oracle): each takes the build's state and gives what
 * its original gives. */
#ifndef TNFS_MENU_GLUE_H
#define TNFS_MENU_GLUE_H

#include <stdint.h>

/* the words the menus share (the original's globals) */
typedef struct MenuWords {
    int16_t link_game;       /* 0052b312 */
    int16_t link_lost;       /* 0052b314 */
    int16_t mode_menu;       /* 00524e7b */
    int16_t redraw;          /* 0052b31a */
    int32_t intro_seen;      /* 004fbb0c */
    int32_t single;          /* 004fbb08 */
    int32_t network_raced;   /* 004fb7d4 */
} MenuWords;

extern MenuWords menu_words;

/* the cheats' words (00432ff4 sets them, 004667fc clears them) */
typedef struct MenuCheats {
    int32_t keys_506;  /* 0052b306 */
    int32_t keys_50a;  /* 0052b30a */
} MenuCheats;

extern MenuCheats menu_cheats;

void glue_title_screen(int32_t state);  /* 004372e4 */
int32_t glue_game_mode(void);           /* 004376ac: 0 race, 1 leave, 2 the intro again */
int32_t glue_central(void);             /* 00432ff4 (central_glue.c): 2 the timer, else 0 */
int glue_settings_asked(void);          /* port: 1 when TNFS_OPEN_SETTINGS=1 started the game and Options has not opened yet (central_glue.c) */
void glue_game_reset(void);            /* 00466ae4 (central_glue.c) */
int32_t glue_back_to_network(void);       /* port: a guest back from a link game: the Multiplayer screen, no name asked again; 0 to race, -1 Game Mode (menu_glue.c) */
int32_t glue_start_screen(int start);   /* port: the mode's file's start screen: 0 to race, -1 Game Mode as usual (menu_glue.c) */
int16_t glue_movies(void);             /* the short 0052b2fc, the game state's +0x5b8 (central_glue.c) */
int32_t glue_check_options(int32_t mode);  /* 00403760 (central_glue.c): the options after a race, eax 0 or 1 */
void glue_drive_race(int32_t track, int32_t segment, int32_t car, int32_t race_type, int32_t variant_m,
                     int32_t variant_r);  /* --drive (central_glue.c) */
void glue_race_option(uint32_t address);  /* the race menu's 004015dc (audio) or 00423d28 (graphics) on config.dat's image */
void glue_settings_to_config(void);    /* a window closed: Control Central's race settings into config.dat's image */

/* the boxes as ops (ctx unused) for the other screens' glue */
int32_t glue_yes_no(void *ctx, const char *text);  /* 00465f4c */
/* port: the same box with its own two words, `start` (0 left, 1 right) selected: 0, 1, or -1 left alone (choice_box) */
int glue_two_choice(void *ctx, const char *title, const char *left, const char *right, int start);
int menu_glue_ask_exit(void);  /* port: the window closed: "Exit to system ?" over the screen in use; 1 yes */
/* port (dep59 step 4b): 004626d0's field centred on x for up to `max` characters, free text: 1 taken with Enter, 0 left with Escape */
int32_t glue_text_field(char *text, int32_t max, int32_t x, int32_t y);
void glue_banner(void *ctx, const char *text);     /* 0046667c */
void glue_drain(void *ctx);                        /* 004770ac */
void glue_boxed(void *ctx, const char *text, int32_t x, int32_t y);  /* 00463934 */
void glue_banner_wait(void *ctx, const char *text, int32_t time);   /* 00467214 */
int32_t glue_network_found(void *ctx);  /* 00442514 not NULL: a network service */
int32_t glue_network_game(void *ctx);   /* 00454b78: 0 to race, 1 back, 2 the time ran out */
/* port: the EXTRAS screen (Plan 3 Task 3) over the calling menu's live picture; `unlock` is the level to show and
 * Done writes. 1 on Done, 0 on Cancel / Escape. */
int32_t glue_extras_screen(int16_t unlock);
/* port (central_glue.c): the additions' text (style 0 cream, 1 yellow) and shaded panel */
void glue_plus_text(void *ctx, int32_t style_id, const char *text, int32_t x, int32_t y);
int32_t glue_plus_text_width(void *ctx, const char *text);
int32_t glue_profile(void *ctx, int32_t step, const char *text[3]);   /* port (profiles): Game Mode's and Options' profile row: step 0 reads, +1 / -1 cycles at once (Options), GAME_MODE_PROFILE_PEEK / _APPLY + n (Game Mode) */
void glue_plus_text_scaled(void *ctx, int32_t style, const char *text, int32_t x, int32_t y, int32_t num, int32_t den);   /* port: the same at num/den of its size */
int32_t glue_plus_text_width_scaled(void *ctx, const char *text, int32_t num, int32_t den);
void glue_plus_panel(void *ctx, const uint8_t *rgb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t framed);
/* port (central_glue.c): the configuration screens' clean background, one composed copy shared by the Graphics and
 * EXTRAS screens. The second composes it into the caller's buffers, the first puts it on with its palette. */
int32_t glue_own_bgnd(uint8_t pixels[640 * 480], uint8_t palette[768]);
int32_t glue_own_bgnd_shape(void *ctx, const uint8_t pixels[640 * 480], const uint8_t palette[768]);
/* port: the same words with the menus' soft shadow */
void glue_soft_text(void *ctx, int32_t style, const char *text, int32_t x, int32_t y);
void glue_soft_text_scaled(void *ctx, int32_t style, const char *text, int32_t x, int32_t y, int32_t num, int32_t den);
/* port (central_glue.c): the same draw as glue_plus_text, over the clean background the caller just composes -- the
 * Graphics screen's, and now the EXTRAS screen's. It puts that background back under the letters before writing them,
 * so a word the pointer moved past does not keep its old edges. */
void own_plus_text(void *ctx, int32_t style_id, const char *text, int32_t x, int32_t y);
void own_plus_text_scaled(void *ctx, int32_t style_id, const char *text, int32_t x, int32_t y, int32_t num, int32_t den);   /* port: the same at num/den of its size */
/* the same letters with nothing put back under them, for a screen that repaints its background and panel before every
 * write (EXTRAS): there the clean background is not what is under the words, its dark panel is */
void own_panel_text(void *ctx, int32_t style_id, const char *text, int32_t x, int32_t y);
void own_panel_small_text(void *ctx, int32_t style_id, const char *text, int32_t x, int32_t y);
/* port (central_glue.c): the page indicator's triangles (page_arrows.h): a mask's size, 0 when the CD gives none, and
 * one drawn, in the styles of the clean background that is showing */
int32_t glue_plus_arrow_size(void *ctx, int32_t right, int32_t *w, int32_t *h);
void own_panel_arrow(void *ctx, int32_t right, int32_t lit, int32_t x, int32_t y);
/* the Graphics and EXTRAS screens' title, red and at the original screens' title size */
void own_title_text(void *ctx, const char *text, int32_t x, int32_t y);
/* a sub-screen's name under the title, in the title's red (the controls pages' too) */
void cg_own_subtitle_text(void *ctx, const char *text, int32_t x, int32_t y);
/* the EXTRAS screen's group headers, as the credits draw their sections' */
void own_header_text(void *ctx, const char *text, int32_t x, int32_t y, int32_t width);
void glue_save_box(char *name, uint8_t *config, uint8_t *game, int16_t lost_vegas);  /* 0042a680 */
void glue_save_box_titled(char *name, uint8_t *config, uint8_t *game, int16_t lost_vegas, const char *title);
/* port (BYTES-728): the same box saving the series `ids`' progress as NAME.SER */
void glue_series_save_box(char *name, uint8_t *config, uint8_t *game, int16_t lost_vegas, const char *const *ids, int n);
void glue_replay_box(char *name, uint8_t *config);                  /* 0042a9f8 */
/* port (online): the internet race this machine hosts: its invitation (link_game_invitation) shown in a box and put on the clipboard,
 * "mark:invitation copied=N" in the log, never the key; nothing when no such race is hosted */
void menu_glue_invitation(void *ctx);

/* 00408724's words, Control Central's aligned copies of config.dat's shorts, and its 00465ec8 */
typedef struct ShowcaseGlue {
    int16_t *player_car;
    const int16_t *race_type, *track, *pointer_active;
    int16_t *buttons;
    void (*car_flags)(void *ctx);
    void *ctx;
    int16_t *leave_step;   /* port (dep59 section 4): ShowcaseState.leave_step, NULL for the original's Next / Previous */
    int no_setup;          /* port (2026-11-23): ShowcaseState.no_setup, 1 on a rival's page */
} ShowcaseGlue;
void glue_showcase(const ShowcaseGlue *in);

#endif

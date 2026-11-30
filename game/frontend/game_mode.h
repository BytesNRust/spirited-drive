/* The "Game Mode" menu: single player, modem, network, exit (004376ac). */
#ifndef TNFS_GAME_MODE_H
#define TNFS_GAME_MODE_H

#include <stddef.h>
#include <stdint.h>

/* the palette's bytes (004376ac's 0x300 on its stack) */
enum { GAME_MODE_PALETTE = 0x300 };

/* the profile steps Options' row (glue_profile) shares: a profile n steps along without (PEEK) and with (APPLY) changing it; a step is the code + n, n from -3 to 3 */
enum { GAME_MODE_PROFILE_PEEK = 0x100, GAME_MODE_PROFILE_APPLY = 0x200, GAME_MODE_PROFILE_LOOK = 0x300 };

/* port (dep59 step 4): the selector's op (`choice`), by index into the choices (mode_choices.h: the three modes, then the editions).
 * READ: the one in use, its index (`index` not read). PEEK: choice `index`'s text; 1 when it can be applied, 0 when not (its line says
 * why). APPLY: it made the one in use; 1 done. LOOK: 1 when applying it changes the image's format or internal resolution. COUNT: how
 * many there are. -1 for an index that is none. text[0] the name, text[1] and text[2] the lines under it ("" none). */
enum { GAME_MODE_CHOICE_READ, GAME_MODE_CHOICE_PEEK, GAME_MODE_CHOICE_APPLY, GAME_MODE_CHOICE_LOOK, GAME_MODE_CHOICE_COUNT };

typedef struct GameModeOps {
    void (*palette_clear)(void *ctx, uint8_t *rgb);                          /* 00463df0: eax */
    void (*pointer_move_to)(void *ctx, int32_t x, int32_t y);                /* 00464038: eax, edx */
    void (*sound_load)(void *ctx);                                           /* 004648dc */
    int32_t (*load_art)(void *ctx, const char *name);                        /* 00466c34: eax the name; the bank */
    void (*music_feed)(void *ctx);                                           /* 004640d0 */
    const uint8_t *(*shape)(void *ctx, int32_t bank, const char *tag);       /* 004732dd (cdecl) */
    void (*palette_set)(void *ctx, uint8_t *rgb, int32_t first, int32_t count, const uint8_t *src,
                        int32_t mode);                                       /* 00463e08: eax, edx, ebx, ecx, stack */
    void (*pointer_mark)(void *ctx);                                         /* 00441858 */
    int32_t (*pointer_in_rect)(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1);  /* 00463f80 */
    void (*select)(void *ctx, int32_t picture);                              /* 00473680 (cdecl) */
    void (*blit_own)(void *ctx, const uint8_t *shape);                       /* 004737ec (cdecl) */
    void (*select_default)(void *ctx);                                       /* 00473604 */
    void (*pointer_hide)(void *ctx);                                         /* [004c618c] */
    void (*lock)(void *ctx);                                                 /* 00473578 */
    int32_t (*picture_shape)(void *ctx, int32_t picture);                    /* the picture's dword +0x2c */
    void (*unlock)(void *ctx);                                               /* 004733b0 */
    void (*flip)(void *ctx);                                                 /* 004733ec */
    void (*pointer_show)(void *ctx);                                         /* 00441798 */
    int32_t (*pointer_buttons)(void *ctx);                                   /* 004417f8 */
    void (*fade_in)(void *ctx, int32_t first, int32_t count, const uint8_t *rgb);  /* 00463e7c: eax, edx, ebx */
    void (*inverse_build)(void *ctx);                                        /* 0047463c */
    void (*banner_wait)(void *ctx, const char *text, int32_t time);          /* 00467214 */
    void (*deadline_set)(void *ctx, int32_t time);                           /* 0047334f (cdecl) */
    void (*sound)(void *ctx, int32_t sound);                                 /* 0046492c: eax */
    int32_t (*key)(void *ctx);                                               /* 00464bd0 */
    int32_t (*ticks)(void *ctx);                                             /* 00473334 */
    void (*pointer_activate_if_moved)(void *ctx);                            /* 00464088 */
    void (*pointer_click)(void *ctx);                                        /* 00441814 */
    int32_t (*name_box)(void *ctx, char *name);                              /* 004667fc: eax */
    void (*fade_out)(void *ctx, int32_t first, int32_t count);               /* 00463ef0: eax, edx */
    void (*free_inverse)(void *ctx);                                         /* 00474558 */
    int32_t (*modem)(void *ctx);                                             /* 00453000 */
    int32_t (*network_found)(void *ctx);                                     /* 00442514 */
    int32_t (*network_game)(void *ctx);                                      /* 00454b78 */
    int32_t (*yes_no)(void *ctx, const char *text);                          /* 00465f4c: eax */
    void (*drain)(void *ctx);                                                /* 004770ac */
    void (*pointer_off)(void *ctx);                                          /* 00464060 */
    void (*music)(void *ctx);                                                /* 0046417c */
    int32_t (*deadline_passed)(void *ctx);                                   /* 0047336d */
    void (*sound_free)(void *ctx);                                           /* 004649c8 */
    void (*free)(void *ctx, int32_t bank);                                   /* 00475260 (cdecl) */
    void *ctx;
    /* port, after ctx so the original's initializers leave them NULL */
    void (*plus_text)(void *ctx, int32_t style, const char *text, int32_t x, int32_t y);
    int32_t (*plus_text_width)(void *ctx, const char *text);
    /* port: the picture's own background put back over the w x h at (x, y) (the Modem item's words); NULL leaves
     * the label over them */
    void (*extras_cover)(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h);
    /* port (dep59 step 4): the selector, "<  name  >" with its lines under it: the modes and the editions (GAME_MODE_CHOICE_*). NULL: no selector */
    int32_t (*choice)(void *ctx, int32_t op, int32_t index, const char *text[3]);
    /* port (profiles): the same text at num/den of its size, for the two lines under the name (the long ones are wider than the screen at full size) */
    void (*plus_text_scaled)(void *ctx, int32_t style, const char *text, int32_t x, int32_t y, int32_t num, int32_t den);
    int32_t (*plus_text_width_scaled)(void *ctx, const char *text, int32_t num, int32_t den);
    /* port: line 0 (the version) and 1 (the update notice, drawn on the same foot line to its right) into text (cap bytes); 1 when there is
     * one. Asked every pass: the menu is drawn again when the line changes. NULL: none */
    int32_t (*footer)(void *ctx, int32_t line, char *text, size_t cap);
    /* port: a left click on the update notice's own text opens the releases page. NULL: the notice is not clickable */
    void (*open_notice)(void *ctx);
    /* port (modes): the arrows apply the mode on the row once they rest. clock_ms: a monotonic clock in ms (NULL: apply at once). GAME_MODE_PROFILE_LOOK + n
     * returns 1 when applying the mode n steps along changes the image's format or its internal resolution, which the short fades (a fade out of the whole
     * screen, and the fade in of the next draw; NULL: none) cover */
    uint32_t (*clock_ms)(void *ctx);
    void (*fade_out_quick)(void *ctx);
    void (*fade_in_quick)(void *ctx, const uint8_t *rgb);
    /* port (dep59 step 4): the reason Multiplayer cannot be chosen (an edition of the player's own in use, edition_rules.h), NULL when it
     * can; asked at each draw and choice, the selector may have changed the edition. NULL: always open */
    const char *(*network_closed)(void *ctx);
    /* port (dep59 step 4b, T7): Manage content's CONTENT screen, opened on the selector's choice `shown` (GAME_MODE_CHOICE_* indices: the
     * modes, then the editions); the choice it closed on, -1 for none. NULL: the later version's banner */
    int32_t (*manage)(void *ctx, int32_t shown);
    /* port (the reorder): the gallery's yellow arrow, right (1) or left (0), lit or not, with its top left at (x, y), for the selector. NULL:
     * the name between "<" and ">" */
    void (*arrow)(void *ctx, int32_t right, int32_t lit, int32_t x, int32_t y);
    /* port (the Multiplayer screen): the network's port opened as Multiplayer is chosen, 0 when it cannot be (another copy of the game):
     * the banner says so over Game Mode. NULL: not asked */
    int32_t (*network_open)(void *ctx);
} GameModeOps;

typedef struct GameModeState {
    int32_t screen;          /* 00524834: the screen's picture */
    int16_t pointer_active;  /* the short 00524790 */
    int16_t buttons;         /* the short 00524792 */
    int16_t mode_menu;       /* the short 00524e7b: set to 1 */
    int32_t intro_seen;      /* 004fbb0c: set to 1 */
    int32_t single;          /* 004fbb08: cleared for a single player race */
    int32_t network_raced;   /* 004fb7d4: 0 single, 1 after the modem or the network */
    int16_t lost;            /* the short 0052b312: the connection lost ... */
    int16_t lost_shown;      /* the short 0052b314: ... and not yet told (both cleared once told) */
    int16_t redraw;          /* the short 0052b31a: set by others to have the menu drawn again (cleared) */
    char *name;              /* 00524df0: the player's name, 004667fc's */
} GameModeState;

/* 004376ac (all registers kept; the language the short 0052b31c): the menu
 * of control/gamemode.qfs, its art's words covered by the port's own rows
 * (L2b, dep59 step 4): Single Player and Multiplayer on top, the selector of
 * the modes and editions under them, "Manage content..." under it, Exit at
 * the bottom right; each row a rect of the pointer, Up / Down moving the
 * pointer to the next row, Enter, Space or the left button (on a row)
 * choosing once the keys rest (no key, or 0x19 ticks of one other than
 * those); Escape or the right button ask "Exit to system ?". Gives 0 to
 * race, 1 to leave, 2 when the 0x1194 ticks run out. */
int32_t game_mode_menu(int german, GameModeState *st, const GameModeOps *ops);

#endif

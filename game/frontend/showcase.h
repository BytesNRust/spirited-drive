/* The car showcase: a car's history, video, general, performance and engine pages (00408724). */
#ifndef TNFS_SHOWCASE_H
#define TNFS_SHOWCASE_H

#include <stdint.h>

enum { SHOWCASE_PALETTE = 0x300, SHOWCASE_NAME = 0x28, SHOWCASE_CARS = 8 };
/* the bottom row's boxes the pointer is asked about (00405f4c's BOX_*, ends included), shared with an added car's page (gallery_layout.c):
 * Previous (the left arrow), Next (the right arrow), Done; "Next car" between the arrows is in none */
enum { SHOWCASE_BOTTOM_TOP = 0x1ae, SHOWCASE_BOTTOM_BOTTOM = 0x1e0, SHOWCASE_PREVIOUS_LEFT = 200, SHOWCASE_PREVIOUS_RIGHT = 0x104,
       SHOWCASE_NEXT_LEFT = 0x168, SHOWCASE_NEXT_RIGHT = 0x1a4, SHOWCASE_DONE_LEFT = 0, SHOWCASE_DONE_RIGHT = 0x82 };

typedef struct ShowcaseOps {
    void (*pointer_move_to)(void *ctx, int32_t x, int32_t y);                /* 00464038: eax, edx */
    int32_t (*load_bank)(void *ctx, const char *path, int32_t flags);        /* 00476268 (cdecl) */
    void (*music_feed)(void *ctx);                                           /* 004640d0 */
    void (*flush)(void *ctx);                                                /* 00464a30 */
    const uint8_t *(*shape)(void *ctx, int32_t bank, const char *tag);       /* 004732dd (cdecl) */
    void (*palette_set)(void *ctx, uint8_t *rgb, int32_t first, int32_t count, const uint8_t *src,
                        int32_t mode);                                       /* 00463e08: eax, edx, ebx, ecx, stack */
    void (*palette_write)(void *ctx, int32_t first, int32_t count, const uint8_t *rgb);  /* 004763cc (cdecl) */
    void (*inverse_build)(void *ctx);                                        /* 0047463c */
    void (*text_styles)(void *ctx);                                          /* 0046376c */
    void (*pointer_poll)(void *ctx);                                         /* [004c6194] */
    void (*pointer_mark)(void *ctx);                                         /* 00441858 */
    int32_t (*pointer_in_rect)(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1);  /* 00463f80 */
    void (*select)(void *ctx, int32_t picture);                              /* 00473680 (cdecl) */
    void (*blit_own)(void *ctx, const uint8_t *shape);                       /* 004737ec (cdecl) */
    void (*blit_masked)(void *ctx, const uint8_t *shape);                    /* 00473ab4 (cdecl) */
    void (*palette_show)(void *ctx, int32_t first, int32_t count, const uint8_t *rgb);  /* 00476460 (cdecl) */
    void (*select_default)(void *ctx);                                       /* 00473604 */
    int32_t (*picture_shape)(void *ctx, int32_t picture);                    /* the picture's dword +0x2c */
    void (*blit_word)(void *ctx, int32_t shape);                             /* 004737ec with a picture's shape */
    void (*flip)(void *ctx);                                                 /* 004733ec */
    void (*pointer_show)(void *ctx);                                         /* 00441798 */
    int32_t (*pointer_buttons)(void *ctx);                                   /* 004417f8 */
    void (*fade_in)(void *ctx, int32_t first, int32_t count, const uint8_t *rgb);  /* 00463e7c: eax, edx, ebx */
    void (*deadline_set)(void *ctx, int32_t time);                           /* 0047334f (cdecl) */
    void (*sound)(void *ctx, int32_t sound);                                 /* 0046492c: eax */
    void (*pointer_hide)(void *ctx);                                         /* [004c618c] */
    void (*lock)(void *ctx);                                                 /* 00473578 */
    int32_t (*ticks)(void *ctx);                                             /* 00473334 */
    void (*pointer_activate_if_moved)(void *ctx);                            /* 00464088 */
    int32_t (*key)(void *ctx);                                               /* 00464bd0 */
    void (*pointer_click)(void *ctx);                                        /* 00441814 */
    void (*free)(void *ctx, int32_t bank);                                   /* 00475260 (cdecl) */
    void (*fade_out)(void *ctx, int32_t first, int32_t count);               /* 00463ef0: eax, edx */
    void (*pages)(void *ctx, const char *which);                             /* 00407290: eax "his" or "gen" */
    void (*figures)(void *ctx, const char *which);                           /* 00406008: eax "per" or "mec" */
    void (*music_fade_out)(void *ctx);                                       /* 004644f0 */
    void (*music_end)(void *ctx);                                            /* 00464568 */
    void (*movie)(void *ctx, const char *name);                              /* 004419c0: eax (intro.h intro_movie) */
    void (*music_start)(void *ctx, const char *name);                        /* 00464428: eax */
    void (*car_flags)(void *ctx);                                            /* 00465ec8 (race_settings_car_flags) */
    void (*pointer_off)(void *ctx);                                          /* 00464060 */
    void (*music)(void *ctx);                                                /* 0046417c */
    int32_t (*deadline_passed)(void *ctx);                                   /* 0047336d */
    void *ctx;
} ShowcaseOps;

/* port (dep59 showcase, PR C): the SETUP tile in the CD page's Color place (the CD's own tile, owner 2026-11-17). It is an item of the
 * screen of its own: lit when selected, taken by Enter, Space or a click, which open the panel (a modal over General: the car's Color
 * variants, Transmission, ABS and Traction control, the Options' own settings). NULL leaves the screen as the game's. */
/* the Video tile on the CD's pages: its frame's outer rectangle (a 2-pixel frame round the 135 x 110 picture) */
enum { SHOWCASE_TILE_X = 306, SHOWCASE_TILE_Y = 208, SHOWCASE_TILE_W = 139, SHOWCASE_TILE_H = 114 };
/* port (owner 2026-11-27): 4 rows free above General's frame (row 165), as between the CD page's tiles */
enum { VARIANT_LEFT = 57, VARIANT_RIGHT = 211, VARIANT_TOP = 97, VARIANT_BOTTOM = 160 };

typedef struct ShowcasePlus {
    /* the tile on the screen's picture, lit or dark; `palette` (8 bits a channel) is the page's, every colour the art needs is its nearest */
    void (*draw)(void *ctx, int car, int lit, const uint8_t *palette);
    /* the panel: opened, run until it is closed (the screen's picture is drawn on and put back as it was), the settings kept */
    void (*open)(void *ctx, int car, const uint8_t *palette);
    /* port (owner 2026-11-18): the Video tile's second face, RECORDS (NULL: the tile is the video alone). `tile` draws the tile's rectangle
     * (SHOWCASE_TILE_*) over what is in it now (the video's art as it stands): the two faces side by side, the strip moved `shift` pixels to the
     * left (0 the video, SHOWCASE_TILE_W the records, between them a slide), with `arrows` (1 a left one, 2 a right one) inside it, lit or dark.
     * `records_open` runs the screen of the car's records until it is closed (the screen's picture left for the page to draw again) */
    void (*tile)(void *ctx, int car, int lit, int shift, int arrows, const uint8_t *palette);
    void (*records_open)(void *ctx, int car, const uint8_t *palette);
    void *ctx;
} ShowcasePlus;

/* config.dat's shorts and the globals the screen reads, through pointers as the original reads memory */
typedef struct ShowcaseState {
    int16_t *player_car;            /* 00524e8b: 0..7, stepped by Next / Previous */
    const int16_t *race_type;       /* 00524e5d: 3 a tournament (its cars by track) */
    const int16_t *track;           /* 00524e85 */
    const int16_t *intro_movies;    /* the short 0052b2fc: the video offered */
    const char *car_dir;            /* 00524738: the showcase's directory */
    const int16_t *pointer_active;  /* the short 00524790 */
    int16_t *buttons;               /* the short 00524792 */
    const int32_t *screen;          /* 00524834: the screen's picture */
    const ShowcasePlus *plus;       /* port: the variant box, or NULL */
    int16_t *leave_step;            /* port (dep59 section 4, the carousel): NULL the original's Next / Previous; else they leave the
                                     * screen, the car kept, with 1 (Next) or -1 (Previous) here (0 on Done), and the screen leaves the
                                     * music playing: the carousel ends it (owner 2026-11-17). On entry it holds the step the page was
                                     * entered by (0 the first entry): the item it starts on, Next, Previous, else the video */
    int16_t no_setup;               /* port (owner 2026-11-23): 1 hides the SETUP tile (the page is a rival's: SETUP is the player's car's); the Color place is as the original's. 0 shows it */
} ShowcaseState;

/* 00408724 (all registers kept): the car's <car_dir><car>.qfs (rx7, nsx,
 * supra, 911, vette, viper, 512tr, diablo by 00524e8b) over eight items:
 * history and general (00407290), the video (004419c0 with <car>.tgv, then
 * showcase.asf; only with 0052b2fc), performance and engine (00406008), Next
 * and Previous (the car stepped, within a tournament's cars for its track),
 * Done. The pointer's boxes pick, the arrows step by the item tables; Space,
 * Enter or the left button take the item once a key was seen up or 0x19
 * ticks passed; Escape, 0x2ee0 ticks idle or the right button leave.
 * Returns 1. */
int32_t showcase(ShowcaseState *st, const ShowcaseOps *ops);

#endif

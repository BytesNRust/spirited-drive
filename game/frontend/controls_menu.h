/* The controls screen: the devices and keys for steering, throttle / brake, shifting, the camera, the handbrake and
 * the horn (00413cb0). */
#ifndef TNFS_CONTROLS_MENU_H
#define TNFS_CONTROLS_MENU_H

#include "game/frontend/page_arrows.h"
#include "game/sys/control_map.h"

#include <stdint.h>

enum { CONTROLS_PALETTE = 0x300, CONTROLS_SHORTS = 13 };
/* the clean configuration background's size, as config_bgnd.h's CONFIG_BGND_W and _H */
enum { CONTROLS_BGND_W = 640, CONTROLS_BGND_H = 480 };

/* a device the Controls Setup Device row lists */
typedef struct ControlsDevice {
    char guid[33];
    char name[80];
    int in_use;
} ControlsDevice;

/* how plus_panel draws its rectangle: darkened, darkened in a red frame, a slider's solid red fill, a slider's dark track outlined in black, a solid light mark,
 * a solid grey dead zone, and the frame around a slider (only its edge): black, or yellow while it has the focus, and a tuning slider's see-through track with an inset edge */
enum { PANEL_SHADE = 0, PANEL_FRAMED = 1, PANEL_FILL = 2, PANEL_TRACK = 3, PANEL_MARK = 4, PANEL_DEAD = 5, PANEL_OUTLINE = 6, PANEL_FOCUS = 7, PANEL_SLIDER = 8 };

typedef struct ControlsMenuOps {
    int32_t (*picture_new)(void *ctx, int32_t w, int32_t h, int32_t flags);  /* 0047310c (cdecl) */
    void (*flush)(void *ctx);                                                /* 00464a30 */
    void (*palette_clear)(void *ctx, uint8_t *rgb);                          /* 00463df0: eax */
    void (*pointer_move_to)(void *ctx, int32_t x, int32_t y);                /* 00464038: eax, edx */
    int32_t (*load_art)(void *ctx, const char *name);                        /* 00466c34: eax the name; the bank */
    int32_t (*load_inverse)(void *ctx, const char *name);                    /* 00466c00: eax the name */
    void (*music_feed)(void *ctx);                                           /* 004640d0 */
    const uint8_t *(*shape)(void *ctx, int32_t bank, const char *tag);       /* 004732dd (cdecl) */
    void (*palette_set)(void *ctx, uint8_t *rgb, int32_t first, int32_t count, const uint8_t *src,
                        int32_t mode);                                       /* 00463e08: eax, edx, ebx, ecx, stack */
    void (*fade_in)(void *ctx, int32_t first, int32_t count, const uint8_t *rgb);  /* 00463e7c: eax, edx, ebx */
    void (*text_styles)(void *ctx);                                          /* 0046376c */
    void (*pointer_poll)(void *ctx);                                         /* [004c6194], its answer unused */
    void (*pointer_mark)(void *ctx);                                         /* 00441858 */
    int32_t (*pointer_in_rect)(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1);  /* 00463f80 */
    void (*text_select)(void *ctx, int32_t style);                           /* 004638c0: eax */
    void (*select)(void *ctx, int32_t picture);                              /* 00473680 (cdecl) */
    void (*blit_own)(void *ctx, const uint8_t *shape);                       /* 004737ec (cdecl) */
    int32_t (*picture_shape)(void *ctx, int32_t picture);                    /* the picture's dword +0x2c */
    void (*blit_grab)(void *ctx, int32_t shape, int32_t x, int32_t y);       /* 00476e28 (cdecl) */
    void (*key_name)(void *ctx, int32_t key, char *out);                     /* 00465498: eax, edx */
    void (*text_shadowed)(void *ctx, const char *text, int32_t x, int32_t y);  /* 00463cd8: eax, edx, ebx */
    void (*palette_put)(void *ctx, int32_t first, int32_t count, const uint8_t *rgb);  /* 00476460 (cdecl) */
    void (*select_default)(void *ctx);                                       /* 00473604 */
    void (*flip)(void *ctx);                                                 /* 004733ec */
    void (*pointer_show)(void *ctx);                                         /* 00441798 */
    void (*deadline_set)(void *ctx, int32_t time);                           /* 0047334f (cdecl) */
    void (*sound)(void *ctx, int32_t sound);                                 /* 0046492c: eax */
    void (*lock)(void *ctx);                                                 /* 00473578 */
    void (*blit_at)(void *ctx, int32_t shape, int32_t x, int32_t y);         /* 004737d0 (cdecl) */
    int32_t (*ticks)(void *ctx);                                             /* 00473334 */
    int32_t (*pointer_buttons)(void *ctx);                                   /* 004417f8 */
    void (*pointer_activate_if_moved)(void *ctx);                            /* 00464088 */
    int32_t (*key)(void *ctx);                                               /* 00464bd0 */
    void (*pointer_click)(void *ctx);                                        /* 00441814 */
    int32_t (*clash)(void *ctx);                                             /* 00465d54 (config_dat_controls_clash) */
    void (*text_boxed)(void *ctx, const char *text, int32_t x, int32_t y);   /* 00463934: eax, edx, ebx */
    int32_t (*key_capture)(void *ctx, char *name);                           /* 004657d0: eax (key_capture.h) */
    int32_t (*deadline_passed)(void *ctx);                                   /* 0047336d */
    void (*music)(void *ctx);                                                /* 0046417c */
    void (*fade_out)(void *ctx, int32_t first, int32_t count);               /* 00463ef0: eax, edx */
    void (*free_inverse)(void *ctx);                                         /* 00474558 */
    void (*calibrate)(void *ctx, int32_t mode);                              /* 0043bc00: eax 1, the joystick screen */
    void (*pointer_off)(void *ctx);                                          /* 00464060 */
    void (*net_sync)(void *ctx);                                             /* 004104d0 (race_net_sync) */
    void (*picture_free)(void *ctx, int32_t picture);                        /* 004746a0 (cdecl) */
    void (*free)(void *ctx, int32_t bank);                                   /* 00475260 (cdecl) */
    void *ctx;
    /* port: for controls_plus.c, all NULL unless the state has a `plus` */
    void (*plus_text)(void *ctx, int32_t style, const char *text, int32_t x, int32_t y);  /* style 0 cream, 1 yellow */
    int32_t (*plus_text_width)(void *ctx, const char *text);
    void (*plus_panel)(void *ctx, const uint8_t *rgb, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                       int32_t framed);  /* a PANEL_ kind (rgb: the screen's palette) */
    void (*plus_save)(void *ctx, const PortControls *controls);   /* controls.cfg, and the race's pad from now on */
    int32_t (*pad_raw)(void *ctx, RawPad *out);   /* the first pad or wheel as it is now; 0 when there is none */
    /* the page indicator's triangles (page_arrows.h): a mask's size, 0 when the CD gives none, and one drawn in a
     * style's colours (lit yellow, else cream). Both NULL keeps the indicator's text. */
    int32_t (*plus_arrow_size)(void *ctx, int32_t right, int32_t *w, int32_t *h);
    void (*plus_arrow)(void *ctx, int32_t right, int32_t lit, int32_t x, int32_t y);
    /* port: the pages 2 and 3 over the clean configuration background (config_bgnd.c), as the Graphics and CUSTOMIZE
     * screens draw theirs. `plus_bgnd` composes it once as the pages open and says 0 when there is none, then
     * `plus_bgnd_shape` puts it on with its palette each time a page is drawn. The words go through `plus_text_smooth`
     * (the background put back under them), the title and the group headers through their own ops. NULL keeps the
     * exe's picture. */
    int32_t (*plus_bgnd)(void *ctx, uint8_t pixels[CONTROLS_BGND_W * CONTROLS_BGND_H], uint8_t palette[768]);
    int32_t (*plus_bgnd_shape)(void *ctx, const uint8_t pixels[CONTROLS_BGND_W * CONTROLS_BGND_H],
                               const uint8_t palette[768]);
    void (*plus_text_smooth)(void *ctx, int32_t style, const char *text, int32_t x, int32_t y);
    void (*plus_title)(void *ctx, const char *text, int32_t x, int32_t y);
    void (*plus_header)(void *ctx, const char *text, int32_t x, int32_t y, int32_t width);
    /* port: the keyboard page. `plus_key_down`: a key is held, by set-1 scancode (platform_key_down's); `plus_key_name`:
     * its words ("A", "LEFT SHIFT"), false when it has none; `plus_subtitle`: the line under the title that says which
     * device the page is for (NULL: drawn as the plain text) */
    int32_t (*plus_key_down)(void *ctx, int32_t scancode);
    int32_t (*plus_key_name)(void *ctx, int32_t scancode, char *out, size_t size);
    void (*plus_subtitle)(void *ctx, const char *text, int32_t x, int32_t y);
    /* port: a row's small note beside its label, at 3/5 of the size, the background put back under it. NULL: no note */
    void (*plus_note)(void *ctx, const char *text, int32_t x, int32_t y);
    /* port: the hub's Device row. `plus_devices`: the usable devices now, the one the game plays with marked (how many; NULL: none); `plus_choose`: the device the game plays with from now, by its GUID,
     * "" for auto (it takes effect at once; controls.cfg keeps it, port_controls.h's pad_guid) */
    int32_t (*plus_devices)(void *ctx, ControlsDevice *out, int32_t max);
    void (*plus_choose)(void *ctx, const char *guid);
    /* port: the raw reading of the device `index` of plus_devices' list (not only the one the game plays with): a capture watches them all and the one that moves is chosen (NULL: only the chosen device is watched) */
    int32_t (*plus_device_raw)(void *ctx, int32_t index, RawPad *out);
    /* port: the page indicator's count at the CD buttons' size (page_arrows.h); all NULL keeps it at 1/1 */
    PageNavText plus_nav_text;
    /* Test feedback: step 0 opens the device's forces and pushes one way, 1 the other way, 2 lets the device go; at `c`'s strengths. 0 when the device has none */
    int32_t (*plus_forces)(void *ctx, const PortControls *c, int32_t step);
    /* port: the bindings as the pages have them now, for the menus to read the device through at once (nothing is saved). NULL: they apply when the screen is left */
    void (*plus_apply)(void *ctx, const PortControls *c);
    /* after plus_choose: the bindings and settings of the device now chosen put into `io` (each model has its own); the keyboard and the choice stay.
     * NULL: every device is read through the same ones. */
    void (*plus_bank)(void *ctx, PortControls *io);
    void (*plus_open_folder)(void *ctx);   /* the hub's last row: the folder of the devices' files, in the file browser */
} ControlsMenuOps;

/* port: the bindings the added pages edit */
typedef struct ControlsPlus {
    PortControls *port;
    int32_t port_three_pages;   /* port: 1 the screen is the three pages (Keyboard, Game controller, tuning) and opens on the
                                 * first, the exe's page left out (its device choice is port_pad_and_keys' to do: input_read.c);
                                 * 0 the exe's page first, four pages */
    int32_t hide_look_back;     /* port (modes): 1 no Look back row, on either page (it is the last of each, so no gap is left): the mode has no 360 camera to look back with */
    int32_t restomod;           /* port (modes): 1 in Restomod '26, 0 in Stock '96 and Restored '96; the help page's keys by mode (hide_look_back is the 360 camera's, not the mode's) */
} ControlsPlus;

/* the globals the screen reads, through pointers as the original reads memory */
typedef struct ControlsMenuState {
    int16_t *controls;            /* 0052ad26..0052ad3f, CONTROLS_SHORTS shorts: the steering, throttle / brake and
                                   * shift devices (0 the keyboard), their keys in pairs, the handbrake's, the
                                   * camera's and the horn's keys, and one more short only kept and put back */
    const int16_t *german;        /* the short 0052b31c: the devices' names in German */
    const int32_t *joystick_a;    /* 004fcdcc: a first joystick's devices offered */
    const int16_t *joystick_b;    /* the short 004baec0: the second's */
    const int32_t *calibration;   /* 004fcdb4: the Calibrate item offered */
    const int16_t *pointer_active;  /* the short 00524790 */
    int16_t *buttons;             /* the short 00524792 */
    const int32_t *screen;        /* 00524834: the screen's picture */
    int32_t *inverse;             /* 004c5ff4: 00466c00's table */
    const int16_t *net_off;       /* the short 0052b302: 004104d0 not called while set */
    const int16_t *quit;          /* the short 0050a5b6: 1 leaves */
    ControlsPlus *plus;           /* port: NULL is the original screen exactly */
} ControlsMenuState;

/* 00413cb0 (eax mode: 0 option/cntrlset's art, else check/chconset's; all registers kept but eax): nine items over
 * the pointer's bands: steering, throttle / brake and shifting (the device cycled over those offered; the keyboard
 * asks for its two keys, Enter asks again), the camera, handbrake and horn keys, Calibrate (0043bc00, only while
 * 004fcdb4), Done and Cancel (Left / Right between them). Keys that clash (00465d54) are asked for again. Cancel and
 * Escape put the controls back as they were on entry; the 0x2ee0-tick deadline, the right button or 0050a5b6 == 1
 * leave too. Returns 1. */
int32_t controls_menu(const ControlsMenuState *st, int32_t mode, const ControlsMenuOps *ops);

#endif

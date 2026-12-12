/* EA's picture and shape library as the checked menus call it (int32 banks and pictures, raw shape entries), over
 * game/sys: banks are resource_load_art's blocks, pictures are blocks of pixels drawing can be pointed at
 * (video_select_target), shapes are the raw 16-byte entries (shape_bank_find's) or a picture's own. */
#ifndef TNFS_EA_LIB_H
#define TNFS_EA_LIB_H

#include <stddef.h>
#include <stdint.h>

int32_t ea_bank_load(const char *name);                       /* 00466c34: 0 when it cannot be read */
int32_t ea_bank_load_path(const char *path);  /* 00476268: a path from the working directory */
/* port (dep59): a bank made in memory (malloc'd: the bank owns it from here, freed as any bank), checked as a file's is; 0 when it is
 * refused or there is no room (then it is freed). `name` is for the log. */
int32_t ea_bank_put(uint8_t *data, size_t size, const char *name);
void ea_bank_free(int32_t bank);                              /* 00475260 on a bank */
const uint8_t *ea_shape(int32_t bank, const char *tag);       /* 004732dd: NULL when it has none; port: "!pal" never NULL
                                                               * (a grey ramp for a bank missing, refused or without one) */

int32_t ea_picture_new(int32_t w, int32_t h);                 /* 0047310c: 0 when there is no room */
void ea_picture_free(int32_t picture);                        /* 004746a0 */
int32_t ea_picture_shape(int32_t picture);                    /* the picture's +0x2c: its shape */
/* port: a picture's w x h pixels after its header, its size from the header; NULL when it is none */
uint8_t *ea_picture_pixels(int32_t picture, int32_t *w, int32_t *h);
int32_t ea_screen(void);                                      /* 00524834: the screen's 640 x 480 picture */
void ea_screen_release(void);                                   /* the screen's picture freed, if it has one; none made */
int32_t *ea_screen_slot(void);                                /* 00524834 itself, for a screen that frees it */
void ea_free(int32_t handle);                                 /* 00475260: a bank or a picture */

void ea_select(int32_t picture);                              /* 00473680: drawing goes to it */
void ea_select_default(void);                                 /* 00473604: drawing goes to the back buffer */
void ea_blit_own(const uint8_t *shape);                       /* 004737ec: at the shape's own place */
void ea_blit_masked(const uint8_t *shape);                    /* 00473ab4: the same, 0xff left out */
void ea_restore(int32_t shape, int32_t x, int32_t y);         /* 004737d0: a shape at (x, y) */
void ea_blit_at(const uint8_t *shape, int32_t x, int32_t y);  /* 004737d0 on a bank's shape */
void ea_blit_masked_at(const uint8_t *shape, int32_t x, int32_t y);  /* 00473a98: 0xff left out */
void ea_save(int32_t shape, int32_t x, int32_t y);            /* 00476e28: (x, y) of the drawing copied into it */

/* 0048263c: table[i] = the colour nearest pal[i] scaled by r (16.16; the menus pass r = g = b) */
void ea_shade_table(int32_t r, const uint8_t *pal, uint8_t *table);
void ea_shade_set(uint8_t *table);                            /* 004826f0 */
void ea_shade_polygon(int32_t count, const int32_t *xy);      /* 004827cf: the polygon's pixels through the table */
int32_t ea_colour(int32_t rgb);                               /* 00473140: the screen palette's nearest */
void ea_frame(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t colour);  /* 004827f0 */
void ea_fill(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t colour);   /* port: the rectangle x0..x1-1, y0..y1-1 solid */
void ea_clip(int32_t x0, int32_t y0, int32_t x1, int32_t y1); /* 0047723c: the pointer's range (pointer_range) */

#endif

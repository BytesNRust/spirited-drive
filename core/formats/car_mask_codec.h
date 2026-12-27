/* port: the hand-made masks of the cars' body textures. One PNG a texture and detail level: <root>/<CAR>/<tex>_mask.png for the high
 * detail bank (data/car_masks in the source tree), <tex>_lo_mask.png for the low detail bank (its textures are of other sizes, so they
 * have their own files). Five values: 0 a texel that is painted; 128 one kept as it is that takes the glass shine (glass, lamps; a near black one beside a lamp texel is matte, car_repaint.c); 192 one kept as it is that shines as the
 * body does (a two-tone car's roof and pillars: black in the texture, but body); 224 one repainted with the car's black whatever paint the car has
 * (car_repaint_fixed_black: a two-tone car's black roof whose texture is light grey), and shining as paint; 255 one
 * kept as it is without it (plastics, trim, plate, badges, vents). The repaint only asks paint or not (any non-zero is kept); the class is
 * for the shine pass. The mask has the size of its texture, or any other size, scaled by nearest neighbour. A texture with a mask is
 * repainted by it alone (car_repaint.h's RepaintTexture.mask); one without keeps the family rules. The masks hold no colour. */
#ifndef TNFS_CAR_MASK_CODEC_H
#define TNFS_CAR_MASK_CODEC_H

#include <stddef.h>
#include <stdint.h>

enum { CAR_MASK_PAINT = 0, CAR_MASK_SHINE = 128, CAR_MASK_POLICE_LEFT = 160, CAR_MASK_POLICE_RIGHT = 168, CAR_MASK_POPUP = 176, CAR_MASK_BODY = 192, CAR_MASK_BLACK = 224, CAR_MASK_BRAKE = 240, CAR_MASK_POSITION = 244, CAR_MASK_HEADLIGHT = 248, CAR_MASK_REVERSE = 252, CAR_MASK_MATTE = 255 };
/* port: 240 a brake light, 244 a rear position light, 248 a headlight: texels kept as they are that glow when the light is low (the greys 240..243, 244..247 and
 * 248..251 read as those). 252 a reversing light (252..254), white, lit only while the car is in reverse gear, in any light;
 * 160 and 168 (four values each up to 175) a police car's left and right lamps, flashing while it chases; 176 (up to 183) a lamp on a pop-up headlight's lid, a headlight's
 * once the lid is up; 255 is matte. */

/* Decodes a mask PNG into `out` (width x height bytes of CAR_MASK_*), scaled from the image's own size by nearest neighbour. A texel is
 * classed by its colour (an indexed image's palette colour): black paints; a blue one (blue above red and green) or a dim one (no channel
 * of 192) shines as glass; a green one (green above red and blue) or a grey of 192 to 223 shines as the body; a magenta one (red and blue well above green) or a grey of 224 to 239 is the fixed black; a grey of 160 to 175 is a police lamp (left, then right), one of 176 to 183 a pop-up headlight; a grey of 240 to 251 is a brake, position or head light (four values each), one of 252 to 254 a reversing light; any other is matte. Returns 0 for data that is not a readable PNG or a zero size. */
int car_mask_parse(const uint8_t *png, size_t len, int width, int height, uint8_t *out);

/* 1 when the mask PNG, has a texel of a police lamp */
int car_mask_has_police_lamp(const uint8_t *png, size_t len);

/* Writes `mask` (width x height of CAR_MASK_*; any other non-zero value is matte) as the mask's PNG: indexed, black, grey 128, grey 192, grey 224, the light greys and white.
 * `*out` is freed with png_free. Returns 0 when it cannot. */
int car_mask_write(const uint8_t *mask, int width, int height, uint8_t **out, size_t *len);

/* The same, as the repo's masks are: a grey 8-bit PNG whose texel IS its class (0, 128, 192, 224, 240, 160, 168, 176, 244, 248, 252, 255; any other non-zero value is
 * written as 255). `*out` is freed with png_free. Returns 0 when it cannot. */
int car_mask_write_grey(const uint8_t *mask, int width, int height, uint8_t **out, size_t *len);

/* The class of one texel of a mask LAYER, as the PSD tool (tools/car_mask_from_psd.py keep_mask) classes it, the one rule the editor and the CLI share
 * (`car_mask_parse` reads finished masks and does not use it): alpha under 128 paints (0); a lamp colour (red 240, orange 244, yellow 248, cyan 252, violet 160 and pink 168 for the police lamps, dark gold 176 for a pop-up headlight: decided
 * before the blue and green rules, since cyan has blue = green); magenta 224 (the fixed black); blue above red and green 128; green above both 192; any other
 * colour with a channel of 64 or more 255; a dark opaque texel (brightest channel under 64) paints (0). */
int car_mask_class_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a);

/* The colour a mask layer is painted with for a class, opaque: car_mask_class_rgba gives the class back (paint: black; a value that is no class:
 * white, matte). */
void car_mask_class_colour(int mask_class, uint8_t rgba[4]);

#endif

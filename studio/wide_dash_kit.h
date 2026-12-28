/* A kit's wide dashboard picture (formats/wide_dash.h; docs/modding/car-model.md, "A wide dashboard picture"), for
 * `tnfs-studio car wide-dash` and the Studio window's car page. The kit needs a dashboard of its own (SIMDATA/DASH/<STEM>DH.FSH).
 *
 *   tnfs-studio car wide-dash KIT template | apply PICTURE.png | wipers [PX PY RX RY TX TY]... | remove */
#ifndef TNFS_STUDIO_WIDE_DASH_KIT_H
#define TNFS_STUDIO_WIDE_DASH_KIT_H

#include "formats/exchange.h"
#include "formats/wiper_points.h"

#include <stddef.h>

/* the car's stem from the kit's own dashboard bank; 0 with the reason in `err` when it has none */
int wide_dash_kit_stem(const char *kit, char *stem, size_t cap, ExchangeError *err);
/* art-source/dash_wide/<STEM>_template.png written (again); its path into `path` (NULL: not asked) */
int wide_dash_kit_template(const char *kit, char *path, size_t cap, ExchangeError *err);
/* `png` made the kit's picture, art-generated/dash_wide/<STEM>.png and .txt, in the earlier one's place. The pictures that sit
 * beside it under its name (.txt, _body.png, _wiper*.png) come with it. 0 with the reason, the earlier one left as it was. */
int wide_dash_kit_apply(const char *kit, const char *png, ExchangeError *err);
/* the picture and what came with it taken out of the kit */
int wide_dash_kit_remove(const char *kit, ExchangeError *err);
/* the kit's picture into `path`; 0 when it has none */
int wide_dash_kit_picture(const char *kit, char *path, size_t cap);
/* the picture's wiper lines (formats/wiper_points.h): how many into `out`, 0 with no picture or none */
int wide_dash_kit_wipers(const char *kit, WiperPoints out[WIPER_LINES]);
/* those lines of the picture's .txt made these (count 0: none), the rest of it kept; 0 with `err` when the car has no picture */
int wide_dash_kit_wipers_set(const char *kit, const WiperPoints *points, int count, ExchangeError *err);
/* argv[0] "wide-dash" */
int wide_dash_command(int argc, char **argv, ExchangeError *err);

#endif

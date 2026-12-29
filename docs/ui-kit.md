# Menu UI kit (docs/ui-kit.md)

**The CONTENT screen is retired** (editions and mods are managed in the Spirited Drive Manager): what this page says about CONTENT, `content_draw.c` and the
`ui_kit_{selector,title,foot}_check.py` checks is the record of how the kit's rules were measured, not a screen of the game. `ui_foot_layout` and
`ui_page_count_at` stay in the kit (`tests/test_ui_kit.c`) for the next screen that needs them.

We approved this (point 25 of the showcase review) after asking for it, because the same mistakes kept coming back (pagers with a different font, misaligned arrows, label margins, titles of
different sizes, headers with a border the original does not have). A measured catalogue, where each of our screens deviates, and the API of the module `game/frontend/ui_kit.c`, built step by step (one branch per
element). **Status (reviewed 2026-12-03):** E1 (CONTENT title with the CD's letters, `1b551d73`), E3 (CONTENT footer with `ui_foot_layout`, `d4b5ec2f`, `8acc657e`), E4 (pager) and the car column of Best Times in yellow (E7, `433fcad0`) are done. E4: `ui_pager` / `ui_page_count`, `ui_kit_metrics.h`, `tests/test_ui_kit.c` and
`tools/ui_kit_check.sh` (measures the pager in the binary and the real image; fails above 1 px). The rest is still to do.

## 0. Method (everything can be repeated)
- **Real captures** at 640x480 with `tools/menu_walk.sh` (origin/main `3c9d44bb`, Release, no window and no sound). Three sets of captures:
  `cd` (`PROFILE=stock`: Game Mode, Control Central, Options, Car Showcase, the track screen, Best Times), `stock`/`resto` (our
  screens: Customize Spirited Drive, Graphics Detail, Controls Setup, CONTENT, the page of an added track, Control Central with an added track,
  Best Times of Restomod). The game captures (`uikit-src-*`, `cd-*` from the CD and `ours-*` ours) and the crops are in our notes folder, outside the repo.
- **Measurements**: ink boxes of a game colour in an area (Pillow), with the tolerance below. The pager is measured in the repo with
  `tools/ui_kit_pager_check.py`; the other tables, for now, by hand on the captures. A box is `x0..x1` columns and `y0..y1` rows; height = y1 − y0 + 1; solid ink with a
  tolerance of 12-14 per channel (the smoothed edge and the shadow are left out: ±1 px).
- **Code**: each element carries the `file:line` of what already draws it (origin/main `3c9d44bb`).
- What we have not measured on a capture says **«not measured»**; what comes only from reading code, **«from code»**.

## 1. What is common to all screens
| thing | value | where from |
|---|---|---|
| frame | 640x480; 4:3 screens are centred on wide screens (+107 px at 16:9) | `tools/menu_walk.sh` (header) |
| normal font | `graver18`: capitals of 15 px, line of 24 | `game/sys/text.h:3-5,60` |
| small font | `MAIN18` from the CD: capitals of 13 px, line of 20 (`text_small_*`) | `game/sys/text.h:56-62` |
| font sizes (num/den of `graver18`) | **3/4** = the size of the CD's buttons and rows (capital of 11 px, measured on DONE and on «Road/track»); **3/5** = tile labels (9 px, measured); 2/3 headers; 7/8 Setup rows; **33/20** and **2/1** titles that fall back to the font | `central_glue_plus.c:160,199,223`, `content_draw.c:12`, `gallery_layout.h:16-34`, `car_records_view.c:15-19` |
| styles | cream `E8D3B7`, yellow `FFCE06`, red `FF0606`, white, dim `8C8273`; on screen (256-colour palette) they come out **cream (220,204,180)**, **yellow (252,204,0)** | `game/sys/text.h:11-17`; measured on `uikit-src-*` |
| burnt-in title red | (238,0,0) body, (222,0,0) inner shadow | measured (`cd-options`, `ours-customize`: 238,8,8) |
| table header red | (220,0,0) | measured (`cd-best-times` and `ours-best-times`, identical) |
| text shadow | the CD's rows, values and small print, two shadows (measured on the CD's Options labels): a hard near-black one in the letters' shape, 1 and 2 px down-right (14 of 15 towards black), and a soft one 5 px down-right, reach 8 px, faint: at most 4 of 15, five steps under its blurred coverage (the small print's hard shadow alone: 12) | `text_draw_item` (`game/sys/text.c`, `text_soft_item_shadow` in `text_soft.h`); our pages draw through `own_row_text_draw` |
| header shadow | hard black, 1 px down-right (the CD's credits headers have no soft shadow) | `text_draw_header` (`game/sys/text.c`) |
| the CD's titles | **are a drawing burnt into the background**, not font; ours are cropped from that drawing (`title_art`) and painted with `text_draw_mask` | `title_art.h:1-8` |

## 2. Catalogue (reference = the CD; our screens in parentheses)
### E1. Screen title (burnt-in red) — capture `uikit-titles-burnt-in.png`
- **Measured (CD)**: first column **x 9** (Game Mode 10), capitals of **18 rows**: rows 66-83 (Options), 67-84 (Game Mode, Control Central);
  Controls Setup 65-82 (the CD itself is not exact: ±1-2 px of row). Serif letters, no box and no underline. Colour (238,0,0).
- **Code**: `title_art.h:35-44` (`TITLE_ART_X 9`, `TOP 66`, `BASELINE 84`); `central_glue_plus.c:199-210` (`own_title_text`: the cropped mask; if it is missing, falls back to `text_draw_smooth` at 33/20).
- **Ours**: Customize Spirited Drive 66-83 ✔ (x 9, 18 rows), Graphics Detail 66-83 ✔, Controls Setup 65-82 (same as the CD). **CONTENT ✔ (done, `1b551d73`)**: `TITLE_ART_CONTENT` cuts its letters from the Controls screen (x 9, rows 66-83) and `ui_kit_check` measures it. What follows in this paragraph in old versions (x 16, font at 33/20) is no longer the case.

### E2. White title of the track and gallery screens (with its band) — source `uikit-src-cd-track.png`, `cd-showcase`, `ours-track-page`
- **Measured (CD)**: track and Best Times: **x 16**, rows **16-40** (25 rows with the shadow), white italic letters with shadow. Car Showcase: x 14, rows 15-39 (name) and below it the red band «CAR SHOWCASE».
- **Code**: our gallery uses `GL_NAME_X 12, GL_NAME_Y 8` at 2/1 with a blurred band of `GL_BAND_W 285 × GL_BAND_H 56` (`gallery_layout.h:16-19`); the track page, `TITLE_X 12, TITLE_Y 8` with slant 2/9 (`track_page_glue.c:46-47,216`).
- **Our track page (Dune Run)**: x **20**, rows **21-42** (22 rows). ✘ (+4 px to the right, +5 down, 3 rows fewer than the CD).

### E3. DONE / CANCEL / footer button — capture `uikit-footers.png`
- **Measured (CD)**: «DONE» **45 px wide and 11 high** (four letters, plus the shadow), on the **left**, x **7-11** depending on the screen and **y 445-456** (Options, Showcase, Controls) or **449-460** (track, Best Times); «CANCEL» on the right ending at x 620 (Options) and the track buttons («Best times», «Description») ending at x 622-628. Cream with shadow.
- **Code**: the footer belongs to the CD's background, it is not drawn; the position changes with each background.
- **Ours**: Customize Spirited Drive and Graphics Detail same as Options (x 10, rows 446-456) ✔; the track page same as the track (x 7, 450-460) ✔. **CONTENT ✔ (done)**: «Done» in the place of the CD's DONE (ink at `UI_FOOT_MARGIN`) and the buttons to its right, placed by `ui_foot_layout` (`content_draw.c:262`); it only keeps the words' own sizes (4/5 and 11/12).

### E4. Pager «◀ X ▶» — capture `uikit-pagers.png`
- **Measured (CD)** — track: left arrow **x 226-234 (9 wide), rows 448-464 (17 high)**, text «Road/track» **x 249-372, rows 450-460 (11)**, right arrow **x 388-396 (9×17)**. The text-arrow gaps are **14 and 15 px** and the centre of the arrow falls **1 px below** the centre of the text (456 against 455). Showcase «Next car»: arrows x 225-233 and 380-388, rows 442-458; text rows 445-455. The **font** is the button's (small bold capitals, 11 px).
- **Code (done)**: `ui_kit.c` `ui_pager` / `ui_page_count` (with `ui_pager_layout` and `ui_arrow_mask`), the measurements in `ui_kit_metrics.h`; `page_nav_draw` (`page_arrows.c`) delegates to `ui_page_count`, so RECORDS and the Graphics pager take it (Controls Setup had it until its hub, and Customize Spirited Drive (Extras) too until its hub of five screens: neither has a pager now, their screens open from the hub rows). The box where the pointer is «over» the pager remains in `page_arrows.h` (`PAGE_NAV_*`).
  - **Arrows**: the kit's triangular mask (9×17, not cropped from the CD: no EA pixels and no dependency on the disc) drawn by `text_draw_badge_mask` (`text.c`) as the CD draws them, measured on its pixel dump: cream fill with grain; **pure black (0,0,0) outline of 1 px on the slopes** (not 2: an 8-neighbour outline fattens the diagonals) and a column at the base that sticks out 2 rows at each end (40 pixels in total; the outline comes with the mask itself, `UI_ARROW_OUTLINE`); and **shadow** = the arrow pushed from 1 to 5 px down-right, darkening a little more with each push (darkness 1-0,8ⁿ: 0,18 / 0,37 / 0,51 / 0,61 / 0,74 measured on the CD with 1 to 5 pushes; levels 2/5/7/9/9 of 15 because the palette gives no finer step).
  - **Count «n/m»**: `graver18` at 11/10 (digits of 11 cream rows, like the capitals of «Road/track»), in the scaled-text slot that each screen brings (`PageNavText`: `plain` over its drawing, `clean` over the clean background with the background restored, and the width); without it, the text at 1/1 as before. Rows 446-456 (the DONE footer on the Options background) and the arrow one row below its centre, as on the CD.
- **Measured afterwards (ctest `ui_kit_check`, `tools/ui_kit_pager_check.py`, it was measured on Customize's pages 2 and 3, which are now sub-screens without a pager; the Controls one no longer exists)**: arrows **9×17**, gaps **14 and 15**, arrow centre **+1** and letters of **11 rows**, the CD's. Before: 8×15, gaps 18 and 17, centre 0, letters of 10.
- **The pager of the CONTENT list (done)**: drawn by the kit (`ui_page_count_at`, with `UiPagerPlace {centro, y, x0, x1}`: the footer pager is `UI_PAGER_FOOT`), not a small font: count 11/10, large 9×17 arrows, arrow centre one row below that of the digit. Measured on the capture (`notes/captures/uikit-r4-content-pager-after-p{1,2}.png`, Tracks tab with 2 pieces): arrow 9×17, digits 11 rows, gaps 14 (left) and 15 (right), centre +1 (CD: the same). Not checked in `ui_kit_check`: it needs 2 pages, that is, installed pieces (a 40 MB fixture).
- **Pager arrows (our decision, option B, like the CD)**: every pager of the kit **always shows both arrows** and **wraps around** (from the last page, Right goes to the first; from the first, Left to the last): CONTENT (list, PgUp/PgDn and click), RECORDS and Graphics (Controls and Customize Spirited Drive (Extras) had it before their hubs). The CD never has a dimmed arrow (Road/track, Next car, Best Times). With **a single page** the CD has no case (its pagers do not count pages): both arrows are hidden. `ui_page_count` paints both if `pages > 1`; `page_nav_lit` gives half the box on each page. Controls with the exe's page off screen (`three` = 0): the next of the last and the previous of the first return to the exe's page (its own pager is not ours).
- **Footer rule (`ui_foot_layout`, E3)**: left element with its **ink** at `UI_FOOT_MARGIN` (10, the CD's DONE), right element with its ink ending at the same margin from the right edge (columns 630-639 blank), and the group of buttons **centred on the ink** between both with equal gaps of `UI_FOOT_GAP` (18, ink to ink; 16-19 measured). Words are measured by their ink (`text_ink_x_scaled`: advance, blank columns before and after). CONTENT: Done (11/12) · New Duplicate Rename Delete · Install… . Measured on `uikit-r5-content-foot-after.png` and by `ui_kit_check` (`tools/ui_kit_foot_check.py`): margins 10 and 10, gaps 18-19, centring -1.
- Graphics Detail has a single page: it carries no pager.

### E5. Field selector «◀ value ▶» — capture `uikit-selectors.png`
- **Measured**: the track/Best Times use the E4 footer. Game Mode shows the profile as a large name (font at **33/20**, `menu_glue_extras.c:82`) with arrows **on both sides** (`game_mode.c`: `ARROW_L_X 117`, `ARROW_R_X 498`; checked on Restomod and Stock captures on 2026-12-03) and a description line below; **CONTENT** repeats the selector with **arrows on both sides**, name at another size and the note «Read only. Duplicate to edit.» **stuck** below the name (almost no gap), `ARROW_DY 3` (`content_draw.c:12`). They are two versions of the same control on two of our screens. Not measured in figures (it has to be fixed in the kit).

### E6. Red table headers — capture `uikit-table-headers.png`
- **Measured (CD, Best Times)**: «Player / Time / Car» in red (220,0,0), **rows 101-109 (9 high)**, columns at **x 9, 283, 480**, **no box, line or background**. In Restomod they are **identical** (✔): same boxes.
- **Code**: Best Times uses the art of the background itself (`best_times_pages.c:27`: the red headers belong to the drawing); `car_records_view.c:15` («HEAD 2/3») repeats them small on the car records screen (**not measured**: it could not be captured).

### E7. Table/list rows — sources `ours-*` and `cd-best-times`
- **Measured (CD, Best Times)**: yellow names, **first row at y 122, step 22 px**, capital of 11, x 9-11; time at x 281, car at x 481; **the car in yellow (252,204,0)**.
- Options (CD): rows **x 8-9, height 11, step ≈ 34,5 px** (110, 143, 178, 212, 246, 280, 316, 352, 386); values on the right ending at x **488-490**.
- Controls Setup (CD): x **17-19** (section indent), height 10-11, **step 21-22**; values ending at x **597**.
- **Ours**: Graphics Detail x **9-11, height 10-11, uniform step 26 (measured 2026-12-03 on `graphics`: rows 251, 277, 303, 329, 355, 381, 407; the earlier «irregular 24-29» no longer occurs)**, values at 489; Customize Spirited Drive x **17-19, height 10, step 20**, values at 597; Best Times Restomod ✔ car in yellow like the name and the time (`433fcad0`).

### E8. Tile labels — capture `uikit-tile-labels.png`
- **Measured (CD, Control Central)**: red label **inside** the tile, bottom left: player **x 25, rows 265-273 (9)**; opponent **x 345, rows 201-209**; location **x 344, rows 367-375**; race type **x 95, rows 367-375**; below it, the legend in small cream («Player», «Opponent», «Location», «Race type»). Size **3/5** (`central_glue_plus.c:160`: `NUM 3, DEN 5, MARGIN 2`).
- **Ours** (Control Central with an added track): x **24 / 344 / 345 / 95**, rows **265-273 / 201-209 / 368-375 / 367-375** ✔ (within 1 px).
- **Margins (corrected 2026-12-04)**: it is not a single margin. The red labels with a legend on Control Central (~5 px) **are the CD's image** (they are in the card's drawing; the port does not draw them), and the label of the gallery tiles (`GALLERY_LABEL_MARGIN`, now `UI_TILE_LABEL_MARGIN_GALLERY` in `ui_kit_metrics.h`) measures **7 px** by ink on the CD's GENERAL page. Each one matches its original; making them equal would move one away. The kit gives the placement by ink (`ui_tile_label_at`) with the margin as an argument of each style; the gallery uses it (image identical byte for byte). Network Setup places its words by the pen (`WORD_X 8`, `WORD_UP 40`, `SUB_UP 22`, `menu_glue_network.c`), with no CD original to measure: it stays out until it is measured. The gallery of an added car **not measured** (the `added-gallery` capture came out black).

### E9. Title and rows of a modal list (Options/Setup)
- **Measured**: the CD's Options = E1 title + 9 rows (E7) + DONE/CANCEL (E3). The «Setup» panel of the added car's gallery uses `GL_SETUP_FONT_NUM/DEN 7/8` and `GL_SETUP_LABEL_X 14` «as Options'» (`gallery_layout.h:34`) but Options measures a **capital of 11 px (3/4)**: 7/8 would give ~13. ✘ from code; **not measured** on a capture (gallery not captured).

### E10. Small notes
- **Measured**: «only when cheat enabled», «only with 360 camera» (Controls Setup) and «Used in: 1 edition», «Read only…» (CONTENT) go at **3/5 of `graver18`** (`content_draw.c:12`: `SMALL 3/5`; `car_records_view.c`). The CD's own small face (`MAIN18`, 13 px, `text_small_*`) is used only by the track page (`track_page_glue.c:483`). Height not measured on a capture.

### E11. Text that must fit (rule `ui_fit`, done 2026-11-19)
All text in the kit has a fixed maximum width; free text (the name of an edition, track names) is fitted with one of two rules, both in `ui_kit.h`:
- **CUT**: cut with «...» (the rule for the names and values of the tiles from point 26, `added_card_name_fit`: no space before the dots). No other is written.
- **SHRINK**: drops to the next smaller size of the kit; if it still does not fit in the smallest, CUT.

| element | mode | maximum width / sizes |
|---|---|---|
| edition name in the CONTENT selector | SHRINK | `UI_SELECTOR_TEXT_W` 230 px; 1/1, 5/6, 3/4 |
| line «Read only. Duplicate to edit.» | CUT | 230 px; 3/5 |
| tile values (General, Mechanical) | CUT (already so) | the tile's slot |
| names of added cars on their sheet | CUT (already so) | the sheet's width |
| track names in RECORDS | CUT (`fit` of `car_records_view.c` calls `ui_fit`: before it cut with a single «.») | `NAME_W` 340 px |

Selector «◀ name ▶»: the triangles go **outside the widest line** of the block (name or note) with the CD pager's gaps, **14 px on the left and 15 on the right** (ink to ink; they are measured from the text advance, so the ink gap is never smaller); the block stays centred (`ui_selector_layout`). `tools/ui_kit_selector_check.py` measures it on CONTENT with a wide name. An edition name is at most `EDITION_NAME_MAX` = 12 characters (`core/formats/edition_ini.h:21`).

### E9. Tiles (our rule, 2026-12-03: every non-original tile matches the CD's tiles exactly)
- **Measured (CD)**: frame 2 px black; shadow 6 px down and right, square corner (it starts 6 px in from the top and left); lit = the frame turns yellow (fccc00) and nothing else changes (no size, no offset, no thicker border). The free gap between neighbouring frames depends on the screen: **4** on the Car Showcase (the shadow fills it: one 8 px black band), **7 sideways and 12 stacked** on Control Central. Pictures and pixel scans (`scan.py`): `notes/captures/tiles-2026-12-03/` (tile-survey.md).
- **Code (done)**: the metrics are `UI_TILE_*` in `ui_kit_metrics.h`; `ui_tile_next_x` / `ui_tile_next_y` place a neighbour, `ui_tile_shadow_rects` gives the shadow's two strips (`tests/test_ui_kit.c`). Taken by the Multiplayer tiles (`net_tiles.c`, `net_tile_art.c`: Control Central's gaps) and by the gallery's constants (`GL_FRAME`, `GL_SHADOW`, the 4 px gap, `gallery_layout.h`). SETUP on the CD pages is #30's.

## 3. Where each of our screens deviates today
| screen | measured deviations | from code / not measured |
|---|---|---|
| **Customize Spirited Drive** (extras) | title ✔; DONE/CANCEL ✔; a hub of five sub-screens (like Controls Setup): subtitle names the screen, no pager; rows x 17-19 step 20 | — |
| **Graphics Detail** | title ✔; a single page, no pager; rows with uniform step 26 (measured 2026-12-03) | — |
| **Controls Setup** | title ✔ (65-82 like the CD); no pager (two-level hub: the pages open from its rows) | — |
| **CONTENT** | title ✔ (the CD's letters, x 9); footer ✔ (`ui_foot_layout`); selector with arrows on both sides and note (`ui_selector_layout`, `ui_fit`) ✔; **stripes and frame** (tab rule `content_draw.c:62`, divider `:63`, footer `:195`, preview frame `:172-173`) that no CD background has; sizes 3/4, 4/5, 3/5 on the same screen | — |
| **Track page (added)** | title **+4 px / +5 px / −3 rows**; footer ✔ (same as the CD's track) | the description box |
| **Control Central (added track)** | labels ✔ (±1 px) | the grey empty background/tile of the track with no photo |
| **Best Times (Restomod)** | headers ✔; car in yellow ✔; filter line «‹ NORMAL › ·· ‹ NO CHEATS › ·· OPEN ROAD» added on the title row | — |
| **Added car gallery (RECORDS/Setup)** | **not captured** (came out black) | margin 7 against 5; Setup at 7/8 against 3/4 |
| **Car records (RECORDS)** | **not captured** (no target in `menu_walk.sh`) | headers 2/3, speed 3/4, pager 3/4 (`car_records_view.c:15-19`) |
| **Game Mode (profile)** | title ✔ | selector with arrows on both sides ✔ (E5) |

## 4. The families of faults (what we already see)
1. **Each screen picks its own font size**: 3/4, 4/5, 3/5, 2/3, 7/8, 33/20, 3/2, 2/1 (E0, §1). The CD uses **two**: the button/row (capital of 11 px) and the small label (9 px), plus the burnt-in title (18 px).
2. **The title falls back to the font** when its text is not in `title_art`: another position and another height. Fixed for CONTENT (`TITLE_ART_CONTENT`, `1b551d73`); `own_title_text` still falls back to the font at 33/20 if the CD does not give the letters.
3. **The pager** of our screens was not the one on the CD's screens (arrow 8×15 and gap 17-18 instead of 9×17 and 14-15): fixed in the kit (E4).
4. **Per-screen positions**: DONE and the footer depend on the CD's background (y 446/450); each of our screens places it by hand. CONTENT now places it with `ui_foot_layout` in the place of the CD's DONE (`d4b5ec2f`).
5. **Stripes and frames** (CONTENT) added without the original having them; the Best Times columns with another colour are now in yellow (`433fcad0`).

## 5. API proposal (not implemented): `game/frontend/ui_kit.c/.h`
**Rule**: a new (or touched) screen draws **only** with `ui_*`; no pixel constant, `num/den` or `text_draw*` call outside `ui_kit.c`. The values of §2 live in a single place (`ui_kit_metrics.h`, with the measurement and where it comes from).
```c
typedef struct UiOps UiOps;          /* the operations each screen already has: text, fill, arrow, pointer slot */
typedef enum { UI_SIZE_ITEM /*3/4: 11 px*/, UI_SIZE_LABEL /*3/5: 9 px*/, UI_SIZE_NOTE /*MAIN18*/ } UiSize;
typedef enum { UI_BG_OPTIONS /*footer y 446*/, UI_BG_TRACK /*footer y 450*/, UI_BG_SHOWCASE /*footer y 445*/ } UiBackground;

void ui_title(const UiTitleOps *, const char *text);             /* E1, in the kit: a title at the originals' place and size; the screen's ink (Network Setup, a Lunar results name; the CD's own letters stay with own_title_text) */
void ui_title_white(const UiOps *, const char *text, int band);  /* E2: x 16, rows 16-40, with its band */
void ui_done(const UiOps *, UiBackground, int lit);              /* E3: x 7-11, y 446/450/445, 45x11 */
void ui_cancel(const UiOps *, UiBackground, int lit);
void ui_pager(const UiOps *, const char *label, int left, int right, int lit);   /* E4: «◀ label ▶»: button face, arrows 9x17, gaps 14/15, centre +1 */
void ui_page_count(const UiOps *, int page, int pages, int lit); /* E4: the same with «n/m», same face and arrows */
void ui_selector(const UiOps *, int x, int y, const char *value, int left, int right);   /* E5: a single control */
void ui_table_header(const UiOps *, const UiColumn *cols, int n, int y);        /* E6: red (220,0,0), 9 px, no line */
void ui_table_row(const UiOps *, int row, const UiCell *cells, int n, int selected);   /* E7: step per table class, yellow/cream per column */
UiTileLabelAt ui_tile_label_at(int tile_x, int tile_y, int tile_h, int margin, int ink_left, int ink_bottom);   /* E8: ink at `margin` from the left and bottom edge; the margin belongs to the style (gallery 7) */
void ui_list_row(const UiListOps *, const char *label, const char *value, int label_x, int value_right, int y, UiRowState); /* E9, in the kit: a label and the value ending at a right edge; an empty or NULL one draws nothing (Graphics Detail, Customize) */
void ui_setup_row(const UiListOps *, const char *label, const char *value, int label_x, UiSetupSpan, int y, int choice, UiRowState);   /* in the kit: a Car Setup panel row, both panels */
void ui_note(const UiOps *, const char *text, int x, int y);     /* E10 */
void ui_centred(const UiNoteOps *, uint32_t colour, const char *text, int cx, int y, UiSize size);   /* in the kit: a line with its middle at cx (our credits pages) */
```
**Check** (so that it does not happen again): (1) a unit test that reads `ui_kit_metrics.h` and fails if any constant in `ui_kit.c` does not match; (2) `tools/ui_kit_check.sh`, which runs `menu_walk.sh` through each screen and measures the image and fails if a box deviates more than 1 px from the §2 table (today only the pager; ctest `ui_kit_check`, which is skipped without the CD or Pillow); (3) a review rule: a diff that adds `text_draw*`, `NUM/DEN` or `fill(` in `game/frontend/*` outside `ui_kit.c` is rejected.
**Done:** E1 (CONTENT), E3 (CONTENT), E4 and the Best Times column of E7. **What remains** (2026-12-03, list in `notes/ui-kit-remaining-2026-12-03.md`): E6 group headers (already through a single path, `own_header_text`), E7/E9 rows (CONTENT stripes, Car Setup panels at 7/8), E8 tile labels (margins 7 and ~5: two CD styles, not one; done for the gallery, see E8), E5 Game Mode selector, E10 notes.

## 6. Unchecked / pending
- The **added car's gallery** and the **car records** could not be captured (the first came out black; the second has no target in `menu_walk.sh`): their measurements are from code only.
- The **modal dialogs of CONTENT** (New, Duplicate, Install…) were not captured.
- The **row step** of Graphics Detail: measured 2026-12-03, uniform at 26 (rows 251, 277, 303, 329, 355, 381, 407); nothing is left pending.
- The height of the **small notes** and the tile **legend** (dimmed cream): no figure.
- The measurements are from the **Restomod** profile (the menus do not change size with the 16:9 format except for the +107 px shift).

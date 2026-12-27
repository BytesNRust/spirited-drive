# Settings reference: the modes and their files

Every key the port reads from its two files, its default, the value that reproduces the exe, its range, where a menu shows it, its `TNFS_*` variable, and what each profile sets. Read from `game/sys/port_settings.{c,h}`, `game/sys/port_extras.{c,h}`, `game/sys/port_profile.c` (`TABLES`) and the menus in `game/frontend/`, at `origin/combo/c45` (95d989a2). Every key added to the port since (`police_glow`, `radar_all_views`, `tach_dim`, `gauge_wheel`, `replay_no_ffb`, `last_camera`/`camera_kind`, `sky_fill_below`, `chase_height`, `rally_gravel_shoulder`) is in the tables, with its value in each profile; a key that is in no profile column says "not set" (`camera_kind` and the player's own matters below).

`port.cfg` holds the machine's own: `profile=`, `psx_dir=` and `light_edit=` (0..1, 0 by default whatever the mode: the live light editor in a race, `docs/track-light.md`; `TNFS_LIGHT_EDIT` for one run; no menu row; no mode file holds it). A line put in `port.cfg` by hand that is not one of the modes' settings (`light_edit`, or a key the game does not know) is kept when the game writes `port.cfg` and is not taken for an old setting to move. `stock.cfg`, `restored.cfg` and `restomod.cfg` hold what the player changed in that mode, and only that. No file means Stock. All are plain `key=value` lines in the user folder. An unknown key, or a value out of range, is ignored. `config.dat` and `controls.cfg` are shared by the modes.

An older `port.cfg` that still carries settings moves once at startup to the mode's file (`game/sys/port_old_files.c`), with `extras.cfg`. Copies stay as `port.cfg.bak` and `extras.cfg.bak`, and `extras.cfg` goes. A copy already there is kept.

- A named mode keeps its name. Its lines at a table column are not pinned: the old game ignored them, so the table's value stays and a later table reaches the player. What it left alone moves if it is free in the mode.
- Only an older `port.cfg` that carries settings and no `profile` line (or `profile=custom`) is moved to Restomod, once, at startup. Every key that file set stays set in `restomod.cfg`, even at the table's value, and survives later saves. A key the file did not set takes Restomod's value. A current `port.cfg` with no `profile` line is Stock (`No file means Stock`, above).

## How the pieces fit

- **`TNFS_*` variable.** Where a key has one, the variable wins over the file when it is set (`0`/`1` unless noted). Most are for A/B comparisons.
- **Modes** (`profile=stock|restored|restomod`). A mode starts from its `TABLES` row for the keys in the table below. Its file's value counts only for a key that is free in the mode. Free in all three: `fullscreen`, `explode`, `nitro`, `turbo`, `no_tumble`, `warrior`, `mirror`, `rally`, `vegas`, `units`, `update_check`, `scale`. Restored adds `format`, `refresh_hz`, `render_bands` (the F12 stats overlay, `stats_overlay`, is Restomod's). Restomod leaves every key free but `profile` and `psx_dir`.
- **"Exe"** is the value that gives the original game's behaviour (the `Stock` profile, where the key is in it). Where the default is not the exe's, the column says so.
- Many look keys do nothing without another: the ones marked "needs" are inert unless that key is on.

## Settings (`port_settings`)

### Screen and speed

| key | default | exe | range | menu | env | Stock / Restored / Restomod |
|---|---|---|---|---|---|---|
| `format` | `4:3` | `4:3` | `4:3`, `16:10`, `16:9`, `21:9`, `auto` (the frame is 640, 768, 854 or 1120 columns by 480; `auto` takes the shape of the display the window is on, see below) | Graphics Detail: Screen Format | `TNFS_SCREEN` | 4:3 / auto / auto (the table's `widescreen`) |
| `refresh_hz` | 60 | 30 (the exe's 30 steps a second, each drawn once) | 30, 60, 120, 144, `auto` (the display's own rate) | Graphics Detail: Refresh Rate | `TNFS_REFRESH_HZ` (30..240) | 30 / auto / auto |
| `scale` | `fill` | `fill` | `fill`, `integer` | Graphics Detail: Scaling (free in every mode; the window counts real pixels on a retina display, so Whole is 3x/4x there, and spirited-drive.log has its sizes) | none | fill / fill / fill (`scale_integer`) |
| `fullscreen` | 0 | 0 | 0, 1 | Graphics Detail: Full Screen | none | not set |
| `fov_adjust` | 0 | 0 | -10..+20 (degrees added to the vertical field) | Graphics Detail: Field Of View | none | not set |
| `render_scale` | 1 | 1 | 1, 2, 3 (the 3D drawn at that many times the frame's size; a machine with two logical cores or fewer starts at 1 in every mode, 2x ran 13 fps on a 2010 MacBook; a saved value wins, and it can be raised) | Graphics Detail: Render Scale | `TNFS_RENDER_SCALE` | 1 / 1 / 2 |
| `render_bands` | auto (-1) | 0 (off, the plain path) | `auto` (-1), or 0 (off) .. 8 threads; the menu offers Off, Auto, 2 and 4 | Graphics Detail: Render Threads | `TNFS_BANDS` (wins over the file) | not set |

`refresh_hz=auto` draws at the rate of the display the window is on (59.94 and 143.98 Hz as they are), read again when the window moves to another display or the display's mode changes; 60 when the system tells none. It is drawn with the renderer's vsync on every system.

The frame's pace: on Windows (and anywhere with `refresh_hz=auto`) the renderer's vsync paces the game when the display's refresh shows the game's rate (60 Hz at 60 or 30, 120 Hz at 60, 144 Hz at 144; a 144 Hz screen at 60 does not, so the software sleep stays). If the present does not wait after all (vertical sync forced off in the graphics driver's panel, a minimised window), the software clock holds the game's rate, and the log says so once (`the vsync does not wait`). `TNFS_VSYNC=0` turns it off, `TNFS_VSYNC=1` asks for it on other systems; `spirited-drive.log` has a `platform: vsync` line when it changes. `TNFS_FRAME_STATS=1` adds a line every 600 presents with how evenly they came (on time, early, one late, more, mean and longest frame), to set a run with `TNFS_VSYNC=0` beside one with `TNFS_VSYNC=1`, and a `platform: detail:` line after it: the frames by length (under 12 ms up to 50 ms and over), the longest and mean time of the game's own work, of the picture's conversion and upload, and of the swap that waits for the display, and how far the picture's pose moved from one frame to the next (in a share of a step: 0.50 is even at 60 frames on 30 steps). A race frame that comes uneven (early or late by half a frame or more, or with its pose held or jumping) also gets a line of its own, `platform: uneven frame:`, with the gap, how much of it was the game's work, the conversion, the display's swap and the rest, and where in the race it was; at most 40 of them in 600 presents. While a race runs, a `platform: pose:` line (once a step, at most 40 in 600 presents) says what was not blended between the two steps: why the whole picture was shown as the newer step (`snapped:`), or which cars were left where that step has them (a traffic car the road moved).

**`format=auto`:** the frame is 480 rows by the display's own shape (the nearest even width), from 640 columns (4:3) to 1152 (2.4 to 1, which covers the real 21:9 screens); a narrower display keeps 4:3 and a wider one (32:9) keeps bars at the sides. 1280x800 gives 768, 1920x1080 854, 3440x1440 1146, 3024x1964 740. It looks at the display the window is on (the primary one before there is a window), not at the window's size: resizing it changes nothing; after a move to another display it is taken at the next race or settings change. 854 when the display cannot be asked. The mode's default in Restored and Restomod; a format a file already has stays (the files hold only what differs from the mode's values, so a player who never picked one is on `auto`). Turning Full Screen on picks the fixed format nearest the display, unless the format is `auto`. The 640x480 menu art is never stretched: it stays centred, the sides dimmed. `TNFS_DESKTOP_SIZE=WxH` (development) pretends a display of that size.

**Wide dash art (a prototype):** the game ships its own art in `data/dash_wide/`, and a `dash_wide/<CAR>.png` in the player's folder replaces it for that car (`<CAR>` is the car's `.CFM` name, the Diablo's is `LDIABL`). The art draws the sides of the in-car dash on a screen wider than 4:3, in Restored and Restomod, instead of stretching the CD's. The field of view setting zooms the dash and its art about the middle of the bottom edge: at 0 it is the CD's own size; +1..+10 shrink it in steps until the art shows across its whole width at +10, though never below 0.83 of its size (so a 16:9 screen still cuts some of the art; +20 is the same as +10; over a shrunk art's top its first row goes on up to the HUD), -1..-10 grow it by up to 1.24 and cut it at the edges (-20 is the same as -10). A mirror the art places (`mirror=`, below) hangs from the roof as the zoom moves it, smaller or larger with it; one the art does not place stays where it is. It is a 1344x576 RGBA picture with the 640x480 frame at column 352, row 96; what it leaves clear shows the race, and inside the frame's place it covers the CD's dash only where it is opaque (a soft alpha fades between the two). The CD's picture starts 32 rows down in that place, under the HUD bars: from row 96 to 127 the art has to be opaque where it is not glass, or the first line of the CD's roof shows stretched upwards. Below the dash the race is drawn down to the last row, so a clear part of the art shows the road, and the small map's box shows the art behind it. The art is drawn as it is. In the shipped arts the frame's place is clear but for a soft band of the generated picture at its sides (40 columns, fading) and top (the 32 rows under the HUD bars and 2 fading under them), which joins the CD's dash into the new sides. A `<CAR>_body.png` beside the art (same size, opaque where the art shows the car's paint) makes those pixels take the car's chosen colour, as the CD's dash does (`tools/dash_wide_art.py --body <art.png> <hue from> <hue to> <out.png>`). A grey below white in the mask is the lightness that pixel is painted as, for body the art draws too dark to take the paint (`--cowl <art.png> <x0> <x1> <y0> <y1> <body.png>` marks such a strip). When a mod replaces the car's dash, the game's own art (and `TNFS_DASH_WIDE`) stays off for it: only the player's folder or that mod's own `dash_wide/` draws sides. A text file of the same name, beside the picture, `dash_wide/<CAR>.txt`, can move the rear-view mirror with one line, `mirror=X Y W`: its centre and its top in the art's pixels, and its width (the height follows; without `W` it keeps the game's size). The mirror's stalk stands over its middle, so that centre is where the stalk goes. On any screen wider than 4:3 the mirror also gets the right border the CD's picture cuts off, with or without the files. Lines `hide=X Y X Y X Y ...` (up to 8 lines of 3 to 8 corners) name polygons of the CD's own picture, in the art's pixels, to cover with the dash behind them while the art is on: it hides what the art cannot, such as the CD's door mirrors where the art draws none. `tools/dash_wide_art.py <car> <picture> <out dir>` builds the picture and this file from a source picture with a green key (`--check` verifies an art). A line `behind_mirror=keep` is for Studio, not the game: applying a picture to a car (`tnfs-studio car wide-dash KIT apply`) then leaves it as it is round the box of the CD-style mirror, instead of blanking it with the rest of the frame's place, so a cabin drawn without a mirror has no hole where the wide view took the mirror from. `nfs3 dash --art` writes it beside a High Stakes cabin's picture. Both files are read again at each race start, so they can be edited and tried without restarting the game. The shipped arts hold no data from the CD (`--blank <art.png> <out.png>` clears the frame's place beyond the band and the colour under every clear pixel). `TNFS_DASH_WIDE=<folder>` reads the art from that folder instead of the game's data. Without a picture nothing changes. A car mod can carry these files for its own car (`dash_wide/<CAR>.png`, `<CAR>_body.png`, `<CAR>_wiper.png` and `_wiper1.png` to `_wiper4.png`, `<CAR>.txt`); every picture must be 1344x576. The game reads them only for a car with a cockpit of its own (`SIMDATA/DASH/<CAR>DH`); a car that borrows one (`dash_from=`) shows the lender's art.

**What glows on the wide sides:** an optional `<CAR>_mask.png` beside the art (1344 x 576, the dash mask's colours) marks what is lit at night there; without it the whole art takes the night's light (`docs/modding/car-model.md`).

**The art's wiper blade (a prototype):** with the car's art made without its wiper blade, the blade can be its own pictures beside it: `<CAR>_wiper.png` is the blade at rest, drawn on top of the dash when it is dry, and `<CAR>_wiper1.png` to `<CAR>_wiper4.png` (as many as there are, in order) are keys of its sweep, the blade alone at different angles. Each is a 1344x576 RGBA picture with everything but the blade clear. A line `wiper=X Y` in the car's `.txt` names the pivot in the art's pixels, and `wiper_angles=A B C ...` gives each picture's angle in degrees in the plane of the glass, the blade at rest first (without it, the angle measured in the picture). In rain or snow with the wipers on, the key nearest the sweep's angle is turned and scaled about the pivot, under the dash, and the game's two line blades are not drawn. While it sweeps, the CD dash is not shown where the blade at rest lies (nor a few rows above), so the CD dash's own blade does not show. Without keys the game's blades stay.

**`TNFS_NO_LIGHT_PRIME=1` (environment only, no key, no menu row):** the race's light tables are made inside the first frames, as before, instead of at the race's load. For comparing the two paths: the picture is the same byte for byte (`tests/light_prime_game.sh`); only the first frame's time differs.

### View and 3D

| key | default | exe | range | menu | env | Stock / Restored / Restomod |
|---|---|---|---|---|---|---|
| `view_ultra` | 0 | 0 | 0, 1 (the Ultra view distance) | Graphics Detail: View Distance (shows Ultra over Far) | `TNFS_VIEW_ULTRA` | 0 / 0 / 1 |
| `f3_ultra` | 1 | 0 (F3 cycles three distances) | 0, 1 (F3 cycles Far, Medium, Close, Ultra) | none (the F3 key) | `TNFS_F3_ULTRA` | 0 / 0 / 1 |
| `perspective` | 0 | 0 | 0, 1 (perspective-correct, clipped 3D) | Graphics Detail: Perspective Correction | `TNFS_MODERN_3D` (fog weather forces it on) | 0 / 0 / 1 |
| `texture_filter` | 0 | 0 | 0, 1 | Graphics Detail: Texture Filter | `TNFS_TEXTURE_FILTER` | 0 / 0 / 1 |
| `fog` | 0 | 0 | 0, 1 (the port's distance fog) | Graphics Detail: Distance Fog | `TNFS_FOG` | 0 / 0 / 1 |
| `fog_sample` | 0 | 0 | 0, 1 (the fog's colour from the band round the horizon, not the art's last rows) | none | `TNFS_FOG_SAMPLE` (`TNFS_FOG_LIFT` 0..100, dev) | 0 / 0 / 1 |
| `weather` | `clear` | `clear` | `clear`, `fog`, `rain`, `storm` (Restomod only) | Track Select: Weather | `TNFS_WEATHER` | not set |
| `body_shine` | 0 | 0 | 0, 4 (the envmap; 0 the exe's frames; 1..3 in a file or `TNFS_BODY_SHINE` read as 4) | none | `TNFS_BODY_SHINE` | 0 / 0 / 4 |
| `car_colours` | 0 | 0 | 0, 1 (the screen palette's car slots fitted to the colours the cars show; up to 12 palette entries are kept out of the fit for the police lights, the cars' lamps and the night lamps) | none (the CUSTOMIZE "Car Colours" row is extras.cfg's `extra_liveries`) | `TNFS_CAR_COLOURS` | 0 / 0 / 1 |
| `laps` | 0 | 0 (the exe's laps) | 0, 1..99 | none (the track screen's lap count follows it) | `TNFS_LAPS` | not set |
| `variant_mirror` | 0 | none (the exe's variants are entries, cleared by its screens) | 0, 1 (Restomod's Mirror switch as the player left it: kept like the time of day, so Options, a race, a change of race type or Lost Vegas, which takes no mirror, never clear it; each track runs it where it takes it, and a tournament keeps its own variants) | Track Select: Mirror | none | not set |
| `variant_rally` | 0 | none | 0, 1 (Restomod's Rally switch, kept the same way; Lost Vegas and the hidden track take no rally) | Track Select: Rally | none | not set |
| `variant_reverse` | 0 | none | 0, 1 (Restomod's Reverse switch, kept the same way; a stage runs forwards; with `reverse` in the mode's extras, at level 2) | Track Select: Reverse | none | not set |
| `records_unified` | 0 | 0 (the original's records: config.dat's tables, every race mixed, the Warrior's kept nowhere; a laps=N race only on a count the track has) | 0, 1 (`race_records.dat`: a table per track, layout (mirror, reverse, rally, all eight), cheats and lap count, every row with its cheats, weather, time of day and difficulty; the best lap shared by every lap count; every race mode, saved after each race; the first run imports config.dat's, `records.dat`'s and `free_records.dat`'s records and leaves those files as they were; the CHEATS ENABLED banner and the results' table line) | none | `TNFS_RECORDS_UNIFIED` | 0 / 0 / 1 |

### Light effects (light, night, sky)

The effects' keys used to be called `psx_*` (`psx_light`, `psx_shadow`, `psx_time`, `psx_flares`, `psx_liveries`, and the variables `TNFS_PSX_*`; `psx_headlights` went with `headlight_beams`, now part of `light_effects`); a file or a variable that still uses one is read as the new name, and a save writes the new one. `psx_dir` is the folder of the PS1 CD's extracted files; the baked light and the second liveries read from it at each race start.

| key | default | exe | range | menu | env | Stock / Restored / Restomod | needs |
|---|---|---|---|---|---|---|---|
| `psx_dir` | empty | empty | a folder path | none (edit the file) | none | not set | |
| `edition` | empty | empty | the id of the edition in use, `<player folder>/editions/<id>.ini` (docs/modding.md, *Editions*); empty for the standard edition, today's game, which has no line. An id that cannot be one is left out. An edition whose file is missing or damaged, or that keeps no car or no track once the pieces that are not installed are left out, is not used: the standard edition is, with a line in the log, and the key and the file stay as they are. It replaces the `mods` list of earlier versions, which is read as if it were not there | none yet (Game Mode's selector: a later version) | none | free in Restomod only: Stock and Restored have no edition and load no mods at all (`--mods DIR` is ignored there, with a line in the log; in Restomod it comes above the edition's) | |
| `light_edit` | 0 | 0 | 0, 1 (the live light editor in a race: the node, the light file's values, the texture under the pointer; F10 holds the race, F11 copies a line; `docs/track-light.md`). The machine's, in `port.cfg` beside `profile` and `psx_dir`: the same in every mode, no mode file holds it | none (edit `port.cfg`) | `TNFS_LIGHT_EDIT` | 0 in every mode | |
| `light_effects` (older files: `psx_light`) | 0 | 0 | 0, 1 (with it, at night, the night's second look: the road dark and lit by a pool ahead of each car, the headlight beams; the older `headlight_beams` / `psx_headlights` key is ignored) | Graphics Detail: Light Effects (switches `light_effects` and `car_soft_shadow` together) | `TNFS_LIGHT_EFFECTS` (`TNFS_PSX_LIGHT` is read too) | 0 / 0 / 1 | |
| `car_soft_shadow` (older files: `psx_shadow`) | 0 | 0 | 0, 1 | same row as `light_effects` | `TNFS_CAR_SOFT_SHADOW` (`TNFS_PSX_SHADOW` is read too) | 0 / 0 / 1 | |
| `light_time` (older files: `psx_time`) | `day` | `day` | `dawn`, `day`, `dusk` (`a`, `b`, `c` also read) | Track Select: time of day, with the baked light on | `TNFS_LIGHT_TIME` (`TNFS_PSX_TIME` is read too) | not set | `light_effects` |
| `lamp_flares` (older files: `psx_flares`) | 0 | 0 | 0, 1 (a soft halo round lit brake lights and tunnel lamps in low light and fog) | none | `TNFS_LAMP_FLARES` (`TNFS_PSX_FLARES` is read too) | 0 / 0 / 1 | `light_effects` |
| `police_glow` | 0 | 0 | 0, 1 (a near-white core in the police lights, a stronger halo in poor light) | none | `TNFS_POLICE_GLOW` | 0 / 0 / 1 | `lamp_flares` for the halo |
| `sky_fill` | 0 | 0 | 0, 1 (the flat sky's art carried up to the view's top) | none | `TNFS_SKY_FILL` (`TNFS_SKY_FILL_MODE` a/b, dev) | 0 / 0 / 1 | |
| `sky_fill_below` | 0 | 0 | 0, 1 (the same carried down to the view's bottom; on a frame wider than 4:3 only) | none | `TNFS_SKY_FILL_BELOW` | 0 / 0 / 1 | |
| `rally_gravel_shoulder` | 0 | 0 | 0, 1 (the rolling gravel scrubs with the shoulder's own tyre sound, by speed, no gravel strikes) | none | `TNFS_RALLY_GRAVEL_SHOULDER` | 0 / 0 / 1 | extras `rally_gravel` |
| `brake_over_gas` | 0 | 0 | 0, 1 (a pad's brake past its dead zone beats the gas: the car brakes and the brake light lights; 0 sums them as the exe does) | none | `TNFS_BRAKE_OVER_GAS` | 0 / 0 / 1 | none |
| `sign_glow` | 0 | 0 | 0, 1 (at night, with `light_effects` (the headlight beams are part of it), the City's matrix sign, EXPRESS LANES CLOSED (CY1), has its amber bulbs lit like the windows; 0 the exe's) | none | `TNFS_SIGN_GLOW` | 0 / 0 / 1 | `headlight_beams`, CY1 |
| `analog_pad` | 0 | 0 | 0, 1 (a control bound to an axis (pad stick or trigger, wheel, pedals) steers and works the pedals in proportion, a key or button keeps full travel; 0 the exe's key paths) | none | `TNFS_ANALOG_PAD` | 1 / 1 / 1 | a game controller |
| `rain_v2` | 0 | 0 | 0, 1 (with `weather=rain` the rain has half the streaks, with `weather=storm` it has the old rain's count plus a quarter, with thunder after each lightning (0.5 to 4 s later, quieter the later; the sample is `data/sounds/thunder.wav`, CC0 by WuxiaScrub, see `data/sounds/LICENSES.md`), the streaks fall from higher, the wet road's lamp reflections show on the carriageway only, and the traffic's and police's spray wisp is a little longer and never gone at low speed; 0 as before) | none | `TNFS_RAIN_V2` | 0 / 0 / 1 | `weather=rain` or `storm`, `rain_fx` |
| `rain_tyre_roll` | 0 | 0 | 0, 1 (in rain or a storm with `rain_v2`: the rain round the followed car outside or on its roof in the dash view, stopped and moving, cross-faded by its speed; every car's tyre spray where the car is (the four loudest), its level and pitch rising with speed, lower the farther and in the dash view, under the gravel roll on a rally, with puddle splashes at random, more the faster; snow falling: the sprays and splashes alone; none on the snowy rally's track; silent inside a closed zone, fading at the zone's mouths (docs/sounds.md); 0 none) | none | `TNFS_RAIN_TYRE_ROLL` | 0 / 0 / 1 | Restomod '26's rain |
| `snow_weather` | 0 | 0 | 0, 1 (on a track whose places file says `snow 1`, Alpine 3, rain is snow: white flakes falling slowly and drifting, with the weather's openness; the storm is heavier snow with no lightning or thunder; the road stays wet as in rain; in the rally the road and the shoulder are covered in snow with a loose, slidy grip (rally_gravel.h), which in Restomod the computer rivals feel too; 0 the rain as it was) | none | `TNFS_SNOW_WEATHER` | 0 / 0 / 1 | Restomod '26's Alpine |
| `traffic_halo` | 0 | 0 | 0..1 (in low light (dawn, dusk, night) the traffic's lit lamps get a halo as the racers' do; 0 as now) | none | `TNFS_TRAFFIC_HALO` | 0 / 0 / 1 | `lamp_flares`, low light |
| `rally_dry_lamps` | 0 | 0 | 0..1 (in a rally (dirt) race in rain the cars' lamps are not reflected in the road, as dirt is no mirror; 0 the exe's wet-asphalt reflections) | none | `TNFS_RALLY_DRY_LAMPS` | 0 / 0 / 1 | `weather=rain`, `rain_fx`, a rally race |
| `rain_fx` | 0 | 0 | 0, 1 (rain streaks by speed and light; with 0 a wet race has no streaks) | none | `TNFS_RAIN_FX` | 0 / 0 / 1 | `weather=rain` |
| `rain_grip` | 0 | 0 | 0, 1 (with `weather=rain` the road grips at 4/5 and the race's times and records are not kept, provisionally; the shoulder keeps its grip; in Restomod the computer rivals lose grip too: they take bends slower and brake earlier) | none | `TNFS_RAIN_GRIP` | 0 / 0 / 1 | `weather=rain` |
| `gauge_light` | 0 | 0 | 0..5 (at night the lit parts of the dash gauges take a colour: 1 greenish, 2 reddish, 3 orange, 4 bluish, 5 "Del coche": the colour painted at each pixel in the dash's `dash_color.png` (below), orange where none or the car has no file; 0 the exe's untinted white; Graphics options page; a hand-made mask per dash, `data/dash_masks/<CAR>/dash_mask.png` or `$TNFS_DASH_MASKS`, from `tools/dash_mask_from_psd.py`, marks the lit parts: blue the dash, green a dial, yellow ffff00 or white always lit. The optional PSD layer "color" gives `data/dash_masks/<CAR>/dash_color.png` (same tool, `$TNFS_DASH_MASKS` too): paint the lit parts in the colour each is to glow, a different one per dial if wanted; only the strongest channel sets the hue, the dash's art the brightness; transparent or black = no colour (orange); up to 12 distinct colours; no menu row: the player does not pick it, the car's own colours do; Restomod defaults to 5) | none | `TNFS_GAUGE_LIGHT` | 0 / 0 / 5 | `weather=rain` |
| `finish_gate_light` | 0 | 0 | 0, 1 (at night, with `light_effects` (the headlight beams are part of it), the stage tracks' gate that ends a stage (CY, CL, AL; CHECKPOINT, FINISH on the third stage) keeps its daylight light against the dark; 0 the exe's) | none | `TNFS_FINISH_GATE_LIGHT` | 0 / 0 / 1 | `headlight_beams`, CY/CL/AL |
| `reverse_rows` | 0 | 0 | 0, 1 (a reversed circuit's rows are read the way the forward circuit's are (the exe's reverse swaps the two chains of each row, which bends a tunnel's roof into a slab and lays its wall down as a hillside): the tunnels keep their walls and roof; 0 the rows swapped as the exe's reverse has them) | none | `TNFS_REVERSE_ROWS` | 0 / 0 / 1 | none |
| `city_lift` | 0 | 0 | 0, 1 (with the baked light and headlights the City nights CY1..CY3 are lifted: a ceiling of .42 over the exe's .35, a little of the dark floor raised, brighter tunnels and lamp pools, the beams standing out on top; an older file's 2 or 3 reads as 1; 0 the exe's darkness) | none | `TNFS_CITY_LIFT` | 0 / 0 / 1 | `light_effects` |
| `vegas_lift` | 0 | 0 | 0, 1 (the same for Lost Vegas' night: a ceiling of .80 and its dark floor raised; an older file's 2 reads as 1; 0 the exe's) | none | `TNFS_VEGAS_LIFT` | 0 / 0 / 1 | `light_effects` |
| `rain_lamps` | 0 | 0 | 0, 1 (with `weather=rain` or `storm` every car drives with its headlights on, day included: lit front lamps and their warm reflections on the wet road; no night beam or pools by day) | none | `TNFS_RAIN_LAMPS` | 0 / 0 / 1 | `weather=rain` |
| `gauge_exterior` | 0 | 0 | 0, 1 (with `gauge_light`, the gauges are lit whenever the exterior lights are on: night, dusk, and rain or storm with `rain_lamps`; by day dry they stay unlit; 0 at night only) | none | `TNFS_GAUGE_EXTERIOR` | 0 / 0 / 1 | `gauge_light` |
| `close_houses` | 0 | 0 | 0, 1 (the TR3 village houses get their right wall, back wall and back roof slope, the long building its far end cap; 0 they are open as in the exe) | none | `TNFS_CLOSE_HOUSES` | 0 / 0 / 1 | none |
| `reflectors` | 0 | 0 | 0, 1 (in low light (dawn, dusk, night, a dark tunnel; the light that lights the lamps), with the headlight beams, the texels a track mask marks reflective shine in the player's lamp cone out to 200 m (reflector.h); 0 the exe's) | none | `TNFS_REFLECTORS` | 0 / 0 / 1 | `headlight_beams` |
| `handbrake_lamps` | 0 | 0 | 0, 1 (a brake that is the handbrake's alone does not light the brake lamps: in the rally the exe turns the handbrake into a full brake, car_physics.c, and the lamps showed it; the physics are the exe's either way; 0 the exe's) | none | `TNFS_HANDBRAKE_LAMPS` | 0 / 0 / 1 |
| `rally_spray` | 0 | 0 | 0, 1 (in a rally with rain_fx, in rain or snow, every car, the player's too, throws the rain spray tinted by the road under it: grey on gravel, brown on dirt, white on snow; the dust is not drawn over it; 0 as before) | same row as `sparks` | `TNFS_RALLY_SPRAY` | 0 / 0 / 1 | none |
| `snow_fx` | 0 | 0 | 0, 1 (with snow_weather, the falling snow: soft round flakes, a little less regular, leaning away from the vanishing point with the car's speed at a smaller angle than the rain's streaks, the snowstorm's wind swinging from one side to the other over about a minute, and whiter, rarer marks on the lens; 0 as before) | none | `TNFS_SNOW_FX` | 0 / 0 / 1 | none |
| `lamp_halos` | 0 | 0 | 0, 1 (at night, the street lamps get the same soft dithered halo as the brake lights and the tunnel lamps: found as the blobs of the lamp boards' emissive entries after the 3D, only where a lamp's own sprite was drawn, the nearest or largest few; the lit windows and the traffic signs the reflectors light never; 0 as before) | none | `TNFS_LAMP_HALOS` | 0 / 0 / 1 | none |
| `shine_soft` | 0 | 0 | 0, 1 (with `body_shine`, the shine's edge where the paint meets the glass or the original colours is dithered between the tables instead of cut at the texel; only with `render_scale` 2 or 3: at `render_scale` 1 the edge is the straight cut whatever this setting or `TNFS_SHINE_SOFT` say, in the game, the test drive and the Studio's Model (which has its own Render scale choice); `TNFS_SHINE_SOFT=0/1` overrides the setting for a check; on in Restomod '26 (our pick), off in Stock and Restored) | none | `TNFS_SHINE_SOFT` | 0 / 0 / 1 | none |
0 | none | `TNFS_LAMP_HALOS` | 0 / 0 / 0 | none |
| `wipers` | 0 | 0 | 0, 1 (in the dash view, in rain, storm and snow, two wiper blades sweep the glass, at a pace that follows what falls (rain and snow 1.8 s a cycle, the storm 1.3 s), and park when the cycle is done; each pass clears the lens drops and the snow's marks it crosses; a dash whose art draws wiper blades (the P911's, a red `dash_mask.png` colour) shows them only when the wipers are off; needs the wide path (a wide format or render_scale above 1); 0 as before) | none | `TNFS_WIPERS` | 0 / 0 / 1 | none |
| `weather_fog` | 0 | 0 | 0, 1 (the weather's fog in snow and in the rain storm, with Modern 3D: 1 the snow's fog is whiter and denser (a snow-white colour, closer, with the fog weather's exponential curve, denser in the snow storm), the rain storm's fog is denser than the rain's, and the rain's dark grey mood is not laid over the snow, so the picture is whiter; an older file's 2 reads as 1; 0 the same fog as the rain in all four) | none | `TNFS_WEATHER_FOG` | 0 / 0 / 1 | `modern_3d` |
| `spray_v4` | 0 | 0 | 0, 1 (the wheels' spray and dust as the generated sprites of each material, born every simulation tick at the wheel's own place and height: on a wet road small drops thrown back and up in a fan that fall under gravity and vanish where they touch the road, and a low flat mist; the desert's dust a slow cottony cloud; the snow's powder and small lumps; gravel and the shoulder small angular stones with a fine dust; replaces rain_fx's spray and the rally's dust; 0 as before) | same row as `sparks` | `TNFS_SPRAY_V4` | 0 / 0 / 1 | `weather=rain`, or a rally's dust, gravel or snow, or the shoulder |
| `sparks` | 0 | 0 | 0, 1 (a car that comes down from a long jump onto asphalt throws sparks from under its tail, and one that rubs a hard wall or fence at speed throws them from that side; the picture only, the race and its replays are the same with or without them) | Customize Spirited Drive → Unlocks and mods: Particle effects (Original / Improved; switches `sparks`, `exhaust_vapour`, `spray_v4` and `rally_spray` together) | `TNFS_SPARKS` | 0 / 0 / 1 | a long jump onto asphalt, or a hard wall rubbed, at speed |
| `exhaust_vapour` | 0 | 0 | 0, 1 (a racer that stands, near the followed car, breathes vapour at its pipe: a thin thread when dry, more on a wet road, the most in snow; the picture only) | same row as `sparks` | `TNFS_EXHAUST_VAPOUR` | 0 / 0 / 1 | a car standing still |
| `menu_pad_cancel` | 1 | 1 | 0..1 (the gamepad's second button, B by default (the exe's Enter), is Escape in the menus and the name box: back, exit, cancel; the first, A, keeps accepting (Space); 0 the exe's: both accept; 1 in every mode since 2026-12-09, so a pad can always go back) | none | `TNFS_MENU_PAD_CANCEL` | 1 / 1 / 1 | a game controller |
| `tunnel_lamps` | 0 | 0 | 0, 1 (by day and at night; an older file's 2 reads as 1: the lamps of the tunnels and caverns (the lamp textures of `game/race/tunnel_lamp_textures.c`: CY1, CY2, CY3, TR3, TR4) light the walls and the road in a pool under each lamp, like the street lamps' pools; the light is ADDED over the tunnel's own (`tunnel_tone`), so a dark tunnel still has bright pools under its lamps; the car takes them too: its light in the tunnel is the between-lamps level everywhere and each lamp's pool lifts it to full light by its distance to the lamp, in place of the node-parity alternation; 0 the exe's) | none | `TNFS_TUNNEL_LAMPS` | 0 / 0 / 1 | `light_effects`, `headlight_beams`, night |
| `wrong_way` | 0 | 0 | 0..1 (a centred blinking WRONG WAY, FALSCHE RICHTUNG with `--german`, in the upper third when the player's car drives forwards (not in reverse, forward speed above 30 km/h) with its nose more than a quarter turn from the road's heading at its node, not spinning, for 1.5 s; it goes after 0.5 s of anything else; reversing never turns it on, whichever way the nose points; not in the countdown, after the finish or in a replay; 0 the exe's: no warning) | none | `TNFS_WRONG_WAY` | 0 / 0 / 1 | a race |
| `sun_shadow` | 0 | 0 | 0..1 (Restomod '26 only, on by default there (decided 2026-11-23): the made track light has the sun's cast shadow on every point of the road and its sides, long at dawn and dusk, only in a clear race and never at night, when there is no sun; a time block's `sun AZIMUTH ELEVATION SHADOW` line sets the sun; `TNFS_SUN_SHADOW` wins; 0 the light as it was made) | none | `TNFS_SUN_SHADOW` | 0 / 0 / 1 |
| `ghost` | 0 | 0 | 0..1 (Restomod '26 only, on there): the time trial's ghost car, a checkerboard car that drives your best lap of that track and variant on this computer; **G** in a race, or Customize Spirited Drive, Driving, Time trial, Ghost car, shows and hides it. With it hidden the rival's times on the dash are still the ghost's. The ghosts are kept in `ghosts/` of the player's folder, each with a copy of the replay of the race it was driven in; a race with cheats or on snow runs against the ghost and never replaces it |

### Dash, cameras and replay

| key | default | exe | range | menu | env | Stock / Restored / Restomod |
|---|---|---|---|---|---|---|
| `radar_all_views` | 0 | 0 | 0, 1 (the police radar shows in every view outside the car) | Customize Spirited Drive, Race screen: the radar row, labelled "Police radar" when on | `TNFS_RADAR_ALL_VIEWS` | 0 / 0 / 1 |
| `tach_dim` | 0 | 0 | 0, 1 (the outside views' tachometer takes the dash's tint) | none | `TNFS_TACH_DIM` | 0 / 0 / 1 |
| `gauge_wheel` | 0 | 0 | 0, 1 (at night the wheel in front of the gauges takes the dash's tint) | none | `TNFS_GAUGE_WHEEL` | 0 / 0 / 1 |
| `replay_no_ffb` | 0 | 0 | 0, 1 (a replay leaves the force-feedback stick and the pad's rumble still) | none | `TNFS_REPLAY_NO_FFB` | 0 / 0 / 1 |
| `last_camera` | 0 | 0 (a race starts in the dash) | 0, 1 (a race starts in the last camera used) | none | `TNFS_LAST_CAMERA` | 0 / 0 / 1 |
| `camera_kind` | -1 | -1 | -1 (none yet), 0..5 | none; the game writes it, read only with `last_camera` | none | not set |

### Profile

| key | default | exe | range | menu | env | note |
|---|---|---|---|---|---|---|
| `profile` | `stock` (no line) | `stock` | `stock`, `restored`, `restomod` | Game Mode: Profile | none | the table below |

### Settings Restomod leaves with no visible effect (an open question)

Found by reading the code from each setting to what it gates (2026-11-11; a capture in the scene the code needs, on and off, agrees). In Restomod these eight change nothing the player sees or hears, because another setting that Restomod turns on takes over. They are not removed: each does something when the other setting is changed, and whether to keep, hide or drop them is still open: we have not decided.

| Setting | Restomod | Taken over by | Where it shows again |
|---------|----------|---------------|----------------------|
| `rally_spray` | 1 | `spray_v4` 1 | `spray_v4=0`, a rally road in rain, rivals in view |
| `gauge_wheel` | 1 | `gauge_light` above 0 (Restomod 5): the dash's mask decides alone and already treats the wheel | `gauge_light=0`, a cockpit view at night: about 40 pixels at the wheel's hub |

Two more of the 34 settings checked are not in this table because they are not overridden but easy to miss: `rain_tyre_roll` and `rally_gravel_shoulder` only make a sound, so no picture shows them. The other 24 act only in one scene each (a track, a stretch of nodes, a weather).

## Switches (`port_extras`)

Switches are `0`/`1`. Defaults are from `port_extras_defaults`.

Mirror, Rally and Lost Vegas have no switch: they come from the Unlock Level, as in the exe (1: the mirror tracks, the Warrior and Lost Vegas; 2: the rally tracks too). The `mirror`, `rally` and `vegas` keys of an older file are not read, and are dropped the next time the file is saved.

### Menu rows (EXTRAS)

| key | default | exe | menu | note | Stock / Restored / Restomod |
|---|---|---|---|---|---|
| `explode`, `nitro`, `turbo` | 0 | 0 | page 1 Cheats: Explode / Nitro / Turbo mode | a race run with them is filed apart from the normal records | not set |
| `warrior` | 0 | 0 | page 1: Warrior Player Car | forced on by Unlock Level 1 or more, as the exe does | not set |
| `no_tumble` | 0 | 0 | page 1 Cheats: No flip on crash | the player's car takes a hard hit, on a wall or another car, as a soft one and never tumbles; a race run with it is filed apart; off in a network race | not set |
| `lunar_gravity` | 0 | 0 | page 1 Cheats: Lunar Gravity | a third of the pull, two thirds of the grip: 0 Off, 1 Lunar Springs (the moon's race alone; an older file's 1), 2 All Tracks; a race run with it is filed apart | not set (Off in every mode) |
| `warrior_rival` | 0 | 0 | page 1: Warrior Rival Car | | not set |
| `lunar_springs` | 0 | 0 | page 1: Lunar Springs Track | changes only at Unlock Level 2 (dimmed below it) | not set |
| `variant_time` | 0 | 0 | none | the time of day offered with Mirror or Rally; set by the mode (Restomod only) | not set |
| `extra_liveries` (older files: `psx_liveries`) | 0 | 0 | page 1: Car Colours | catalogue paints for every car, the console version second livery with `psx_dir`; the player's pick is `car_paint`. In Restomod the CD's traffic cars are repainted too: the race seed and the grid slot choose each one's colour (or its own), no two alike in a race | 0 / 0 / 1 |
| `paint_shine` | 1 | 1 | page 1: Body shine | 0 Off, 1 Soft, 2 Full: how strong the envmap (`body_shine`) is on the cars' paint; glass and lamps shine the same in the three. Visual only. Restomod only (Off in Stock and Restored, which have no `body_shine`) | 0 / 0 / 1 |
| `units` | `mph` | `mph` | page 2: Speed units | `mph`, `kmh`; an old `language` reads as `mph` | not set |
| `no_assists` | 0 | 0 | page 2: No driving assists | | not set |
| `mirrors` | inside | inside | page 2: Mirrors (Inside only / Hidden / No reflection / All) | `hidden` takes away every mirror; `doors_plain` and `doors` add the door mirror to the wide dash of a car whose art has it, its glass plain or with the road reflected; Restomod | inside / inside / doors |
| `bumper_mirror` | 0 | 0 | page 2: Bumper view mirror | rear-view mirror in the bumper view; F1 in a race; `TNFS_BUMPER_MIRROR` | 0 / 0 / 1 |
| `bumper_radar` | 0 | 0 | page 2: Bumper view police radar ("Police radar" with `radar_all_views`) | radar detector; F2 in a race; `TNFS_BUMPER_RADAR` | 0 / 0 / 1 |
| `no_radar_beep` | 0 | 0 | page 2: Police radar beep (On) | 1: the radar detector does not beep; its lights stay. Restomod only | not set |
| `replay_cameras` | 0 | 0 | page 2: Replay cameras in race mode | | not set |
| `car_markers` | 1 | 1 | page 2: Rival car markers | F6 in a race writes it back | not set |
| `stats_overlay` | 0 | 0 | page 2: 3D render stats | F12 in a race writes it back; only Restomod keeps it (not free in Stock and Restored) | not set |
| `dash_box` | `map` | `map` | page 2: Right panel | `map`, `clear`, `lever`, `hidden`; `clear` is the map in the outside views with no box, its road over a faint dark circle | not set |
| `tach` | `dial` | `dial` | page 2: Rev counter gauge | `dial`, `hidden` (the outside views' rev counter; the police radar stays) | not set |
| `pedals_hud` | 0 | 0 | page 2: Pedal and steering gauges | a readout at the left of the race: gas and brake as bars with their percentage, and the steering as a wheel. Restomod only | not set |
| `follow_camera` | 0 | 0 | page 2: 360 Camera | every camera follows the car's heading, the road behind drawn | 0 / 0 / 1 |
| `difficulty` | 1 | 1 | page 2: Difficulty | 0 Easy, 1 Original, 2 Hard (rivals, police and traffic together) | not set |
| `traffic_amount` | 0 | 0 | page 2: Head-to-head, Traffic | the head-to-head's traffic cars: 0 Original (6), 1 Less (3), 2 None, 3 More (10, up to eight of them on the road at once instead of four; a track with no traffic stays without). Restomod only; a network race keeps the original's. A record set with less or more traffic says so in its row (LESS CARS, NO CARS, MORE CARS) | not set |
| `no_police` | 0 | 0 | page 2: Head-to-head, Police | 1: the head-to-head without its police car (Police: Off). Restomod only; a network race keeps it. A record set without it says so in its row (NO COPS) | not set |
| `police_car` | empty | empty | page 2: Head-to-head, Police car | the added police car (`police=yes` in its `mod.ini`) the head-to-head's police look like: empty Default (an added track's own `police_car` cars that are installed, else the original), `random` (one of the installed police cars for each police car of the race), or a car's id (the original when it is not installed). Looks only: the size, sound and driving stay the original's. Restomod only; a network race keeps the original's; a replay keeps the car it was recorded with | not set |
| `single_race_traffic` | 0 | 0 | page 2: Single race, Traffic | 1: a single race on a stage track that takes traffic (City, Coastal, Alpine, and installed tracks with traffic) has 5 traffic cars behind the 8 racers, and 1 police car where the track has police (the Police and Police car rows are the head-to-head's; only this row removes it). An added circuit with `traffic=yes` takes the traffic too, with no police. The CD's circuits and tournaments keep the original's. In a network race of exactly two players the host's setting applies (no police); with more players it keeps the original's. Restomod only. A record set with it says MORE CARS | not set |
| `card_badges` | 1 | 1 | page 3: Card badges (track, car) | Restomod only: On (the default) puts the track card's words (laps, weather, time of day, way round) and the car card's ABS OFF / TC ON / colour badges on Control Central's cards; Off hides all of them. Stock and Restored never draw them | 1 |
| `pad_keyboard` | 1 | 1 | page 3: On-screen keyboard | On (the default): when the last input was a gamepad's, the name box, the chat and the address boxes show a keyboard to type with the pad. Off: none is shown; the keyboard's own keys and the pad's menu button work as before | not set |
| `replay_vhs` | 0 | 0 | page 3: VHS replay | 0 Off, 1 Soft, 2 Full: a video tape's look and sound (soft colour, scan lines, a tracking band, PLAY and the time, muffled sound with hiss) over a replay; the race and the replay's controls are not changed. Restomod only | 0 |
| `replay_vhs_display` | 0 | 0 | page 3: VHS replay display | 0 Always, 1 Fades: with VHS replay on, the tape's label (PLAY, REW...) and time stay on screen, or go after five seconds of playing and come back while the replay is paused or wound. Restomod only | 0 |
| `start` | `game_mode` | `game_mode` | page 3: Start Screen | `game_mode`, `network`, `central` | not set |
| `no_movies` | 0 | 0 | page 3: Intro video (inverted) | | not set |
| `update_check` | 1 | not applicable | page 3: Updates and statistics | the update check and the anonymous counters; each sends the version and the system (macOS, Windows, Linux), the API works out the country from the connection and keeps only daily totals | not set |

Usage data is not a mode's setting: **Customize Spirited Drive**, **Miscellaneous**, **Statistics** set to **Usage data** (off unless the player says yes) is the machine's, kept in `usage.cfg` in the player's folder with the random ID; `usage_queue.cfg` holds the events not yet sent and `running.cfg` marks a session under way. Leaving **Usage data** deletes all three. **New usage ID**, on the same page, forgets the ID and the events not yet sent; the next send makes another. The same control writes `update_check` in every mode's file: **Off** is `0`, and with it at `0` no usage data is sent either.

The update check asks through the system's own `curl`, which follows the proxy variables of the environment (`https_proxy`, `HTTPS_PROXY`, `NO_PROXY`) and nothing else: a proxy set in the system's network settings or found by WPAD / an auto-configuration script is not used. Behind one with no variable set the question gets no answer, and the game stays silent: no notice and no error. `tnfs --update-check` runs the check once and says what it found (the log has the reason too).

### Keys with no EXTRAS row

| key | default | exe | where it is set | note | Stock / Restored / Restomod |
|---|---|---|---|---|---|
| `reverse` | 0 | 0 | Track Select: Reverse (offered when this is on, at Unlock Level 2); `TNFS_REVERSE=0\|1` overrides | circuits run the other way round; the tunnel/LOD byte and the models are handled in `tri_reverse` | not set |
| `unlock_level` | 0 | config.dat's word | Customize Spirited Drive: Unlock Level, in Restomod only | Restomod's own unlock level, 0..2; Stock and Restored use config.dat's (as the exe) and never read this key | 0 / 0 / 2 |
| `rally_gravel` | 0 | 0 | none | gravel noise all along the rally and dust from the desert's tyres | 0 / 0 / 1 |
| `movies_wide` | 1 | 0 (the 4:3 frame in the middle) | none | on a wide screen a movie fills the width, top and bottom cropped | 0 / 1 / 1 |
| `car_paint` | all 0 | all 0 | the car showcase's SETUP panel (Color row) | one hex digit a car (cars 0..11): 0 own, 1 console livery, 2+ the catalogue's paints | not set |
| `car`, `opponent` | none | none | Control Central's car and head to head rival arrows | the added car picked, by its mod's id (`car=test-car`); an original's is config.dat's and takes the line out. One whose mod is gone opens Control Central with car 0, and the line stays until another car is picked. Restomod's file only | not set |
| `look.<id>` | none | none | an added car's gallery: Skin and Color | `<skin>,<paint>` by name, `-` for the skin as it comes or the car's own colour (`look.test-car=stripes,Blue`); kept when the car's mod is gone. Restomod's file only | not set |

## Stock and Restored keep the original's screens

In Stock and Restored the front end shows the original's screens: nothing of the port is drawn on them (no SETUP tile, no RECORDS face of the Video tile, no variant switches, no added cars, tracks or content). The menus that make the game run on a modern machine (Graphics, Controls, Online...) are in every mode, and on a wide screen the movies fill the width in Restored and Restomod (`movies_wide` 1; Stock keeps the 4:3 frame; decided 2026-11-26). `tests/stock_screens_golden.sh` (ctest `stock_screens_golden`) holds that: it walks Game Mode, Control Central, the showcase of the player's car and of a rival's, and the track screen in each profile and compares every picture with its golden in `tests/golden/screens/<profile>/`. The goldens are the pictures of `main` (no capture of the original exe exists), looked at one by one; `UPDATE=1` makes them again.

Three screens are exceptions (decided 2026-11-23): they carry the port's own elements in Stock and Restored too.
- **Game Mode**: the mode selector (Stock '96 / Restored '96 / Restomod), the version text, Exit (the third big row).
- **Options**.
- **Credits**.

The test takes only Game Mode of the three (its pictures are goldens, with the footer's box (the version text, the update notice) left out of the comparison: `TNFS_VERSION_TEXT` only works in a development build); Options and Credits are not in it. It runs three sessions: Stock, Restored and Restored at 16:9 (`format=16:9` in `restored.cfg`; goldens in `tests/golden/screens/restored-16x9/`, 854x480; Stock's `format` is not free, so it has no 16:9 session). Each takes Game Mode, Control Central, the two showcases and the track screen; Stock also drives a one-lap race on Rusty Springs (the harness's autopilot) and takes its two results screens (the first one without the figures of the race, which change with the machine's load). Not covered: the pause screen, the results screens in Restored (4:3 and 16:9) and the menus at 21:9.

## What each profile sets (`TABLES`)

All 65 columns of the table. A column that is not here is not touched by any profile. "group" is the section above the key is in.

| column | group | Stock | Restored | Restomod |
|---|---|---|---|---|
| `widescreen` (sets `format`) | settings | 0 (4:3) | 1 (auto) | 1 (auto) |
| `refresh_hz` | settings | 30 | auto | auto |
| `view_ultra` | settings | 0 | 0 | 1 |
| `perspective` | settings | 0 | 0 | 1 |
| `texture_filter` | settings | 0 | 0 | 1 |
| `fog` | settings | 0 | 0 | 1 |
| `f3_ultra` | settings | 0 | 0 | 1 |
| `render_scale` | settings | 1 | 1 | 2 |
| `light_effects` | settings | 0 | 0 | 1 |
| `car_soft_shadow` | settings | 0 | 0 | 1 |
| `lamp_flares` | settings | 0 | 0 | 1 |
| `body_shine` | settings | 0 | 0 | 4 |
| `car_colours` | settings | 0 | 0 | 1 |
| `fog_sample` | settings | 0 | 0 | 1 |
| `sky_fill` | settings | 0 | 0 | 1 |
| `movies_wide` | switches | 0 | 1 | 1 |
| `extra_liveries` | switches | 0 | 0 | 1 |
| `rally_gravel` | switches | 0 | 0 | 1 |
| `mirrors` | choice | inside | inside | doors |
| `bumper_mirror` | switches | 0 | 0 | 1 |
| `bumper_radar` | switches | 0 | 0 | 1 |
| `follow_camera` | switches | 0 | 0 | 1 |
| `scale_integer` (`scale=integer`) | settings | 0 | 0 | 0 |
| `last_camera` | settings | 0 | 0 | 1 |
| `replay_no_ffb` | settings | 0 | 0 | 1 |
| `sky_fill_below` | settings | 0 | 0 | 1 |
| `radar_all_views` | settings | 0 | 0 | 1 |
| `tach_dim` | settings | 0 | 0 | 1 |
| `gauge_wheel` | settings | 0 | 0 | 1 |
| `police_glow` | settings | 0 | 0 | 1 |
| `rally_gravel_shoulder` | settings | 0 | 0 | 1 |
| `close_houses` | settings | 0 | 0 | 1 |
| `rain_fx` | settings | 0 | 0 | 1 |
| `rain_grip` | settings | 0 | 0 | 1 |
| `gauge_light` | settings | 0 | 0 | 5 |
| `finish_gate_light` | settings | 0 | 0 | 1 |
| `sign_glow` | settings | 0 | 0 | 1 |
| `analog_pad` | settings | 1 | 1 | 1 |
| `rain_v2` | settings | 0 | 0 | 1 |
| `rain_tyre_roll` | settings | 0 | 0 | 1 |
| `snow_weather` | settings | 0 | 0 | 1 |
| `traffic_halo` | settings | 0 | 0 | 1 |
| `rally_dry_lamps` | settings | 0 | 0 | 1 |
| `reverse_rows` | settings | 0 | 0 | 1 |
| `city_lift` | settings | 0 | 0 | 1 |
| `vegas_lift` | settings | 0 | 0 | 1 |
| `rain_lamps` | settings | 0 | 0 | 1 |
| `gauge_exterior` | settings | 0 | 0 | 1 |
| `brake_over_gas` | settings | 0 | 0 | 1 |
| `reflectors` | settings | 0 | 0 | 1 |
| `handbrake_lamps` | settings | 0 | 0 | 1 |
| `rally_spray` | settings | 0 | 0 | 1 |
| `snow_fx` | settings | 0 | 0 | 1 |
| `lamp_halos` | settings | 0 | 0 | 1 |
| `shine_soft` | settings | 0 | 0 | 1 |
| `wipers` | settings | 0 | 0 | 1 |
| `weather_fog` | settings | 0 | 0 | 1 |
| `spray_v4` | settings | 0 | 0 | 1 |
| `menu_pad_cancel` | settings | 1 | 1 | 1 |
| `tunnel_lamps` | settings | 0 | 0 | 1 |
| `wrong_way` | settings | 0 | 0 | 1 |
| `sun_shadow` | settings | 0 | 0 | 1 |
| `ghost` | settings | 0 | 0 | 1 |
| `records_unified` | settings | 0 | 0 | 1 |
| `sparks` | settings | 0 | 0 | 1 |
| `exhaust_vapour` | settings | 0 | 0 | 1 |

The profile does not set: `fullscreen`, `fov_adjust`, `laps`, `psx_dir`, `light_time`, `weather`, `render_bands`, `camera_kind`, and extras' `mirror`, `rally`, `warrior`, `vegas`, the cheats, `lunar_*`, `reverse`, `units`, `difficulty`, `start`, `no_movies`, `no_assists`, `replay_cameras`, `car_markers`, `stats_overlay`, `dash_box`, `tach`, `variant_time`, `car_paint`, `update_check`.

## Development-only variables

Not a setting: a way to drive the headless runs and the checks. They are not stable and none is written anywhere. Headless runs go with the dummy SDL drivers, `timeout -k`, and `--user <scratch>` (the player's folder: `--mods` no longer holds it).

- **Place and time:** `TNFS_START_NODE=N` (start the player on node N), `TNFS_DRIVE_SEED=N` (a `--drive` without the menus draws its random numbers, the traffic's models among them, from this seed instead of its fixed 0x2b67; seeds above it, such as 0x2b68, draw other models, the very small ones one model for every slot; the log's `race car: slot N is STEM` lines say who is where), `TNFS_START_SIDE=M` (the car M metres across the road from its centre line, negative to the left), `TNFS_HEADLIGHTS_OFF=1` (no car's headlights light anything: no pool on the road and walls at night and none in an unlit tunnel by day; for captures and tests of the track's own light), `TNFS_START_TURN=1|2` (the start car turned half a turn, or a quarter across the road), `TNFS_RIVAL_BEHIND=N` (a `--drive` with a rival: the first rival put N nodes behind the player, active; negative, ahead), `TNFS_DRIVE_THEN=NAME` (a second track raced in the same process after the `--drive` one, as the menus do after a race), `TNFS_FRAMES=N`, `TNFS_FRAME_SKIP=n` (draws one tick in n of the last `TNFS_FRAMES`, the last one always, as a slow machine does), `TNFS_SHOTS=prefix:every` (screenshots during a run; `prefix:t1,t2,...` at those ticks only), `TNFS_MIDDAY=1`, `TNFS_DRIVE_TIME`, `TNFS_RUN`, `TNFS_RALLY=1`, `TNFS_RALLY_ART=1` (the headless `--drive` with the rally's art, as the menus' rally has it; `TNFS_RALLY` is its physics), `TNFS_MIRROR=1` (the headless `--drive` mirrored, as the menus' mirror), `TNFS_OPPONENT=<car>`, `TNFS_REPLAY_REQUEST`.
- **Cars and cameras:** `TNFS_FOLLOW_CAR=<slot>` (the chase follows that car, 2 is the police), `TNFS_FOLLOW_SETTLE=N` (with `TNFS_FOLLOW_CAR`: a traffic car waits parked high above the track until the player comes near, so the frame waits past `--node` until the followed car has been on the road N ticks, at most 4000 more, and a `follow: slot N ...` line says from which tick, or that it stayed parked; the input scripts still count from `--node`, the `TNFS_FRAMES` window from the frame; Studio's In-game photo of a traffic car), `TNFS_POLICE_NEAR=N` (the police N nodes behind the player, chasing; race type 1), `TNFS_VIEW`, `TNFS_VIEW_AT=tick:kind` (the chase camera goes to that kind at that tick, as a view key would), `TNFS_LOOK_BACK_AT=from:to`, `TNFS_STEER=left|right`, `TNFS_SCRIPT=spin`, `TNFS_CAR=NAME` (`--track` stand-in).
- **Input scripts:** `TNFS_INPUT_SCRIPT="ms:KEY,..."`, `TNFS_INPUT_SETTLE`, `TNFS_INPUT_SETTLE_CAP_MS=N` (the longest a scripted click or pad button waits on a screen that never stills; 12000), `TNFS_F3_AT`, `TNFS_REPLAY_BUTTONS`, `TNFS_REPLAY_AT=frame` and `TNFS_REPLAY_BACK=frame` (headless F9 pressed once on that frame), `TNFS_REPLAY_EXIT=1` (a `--replay` ends the process when its recording is played out, where the original races on, or when it is left with Esc, instead of holding the last picture), `TNFS_FAKE_PAD`, `TNFS_AUTOPILOT=1`.
- **The headless menu walk:** `tools/menu_walk.sh <bin> <outdir> <target>` walks the front end to a screen and saves its picture as `<outdir>/<target>.png` (targets: `options`, `controls` (the hub), `controls-p1` (Keyboard → Assignments), `controls-help` (Keyboard → Hotkeys, the help page), `controls-p2` (Controller → Assignments), `controls-p3` (Controller → Tuning), `controls-p4` (Controller → Hotkeys), `graphics`, `extras` (the Customize Spirited Drive hub), `extras-cheats`, `extras-unlocks`, `extras-driving`, `extras-race`, `extras-misc`). The `pack` target makes several pictures in one game session (SHOT steps), `cd-setup-lit`, `cd-setup-open`, `added-setup` (needs `MODS` and `EDITION` naming a car piece) and `cd-records-512`, and `<outdir>/pack.status` says for each `ok`, `never` (the binary never logged the screen it needs: a build from before it, not a failure) or `failed`; `tools/menu_compare.sh` runs it for both binaries beside its other targets and makes the car piece itself with `tnfs-studio` (`STUDIO`). Every step waits for the `mark:screen=NAME` line the front end logs as a screen opens (`WAIT`, with `TNFS_INPUT_SETTLE`), not for a time. A `WAIT`'s watch is armed when the event before it begins, so the mark that event's reaction logs counts (it used to be armed a frame too late, which lost the mark of a fast screen). A step that does not come stops the run with the step named, exit 3. The marks: `intro`, `game_mode`, `name_box`, `central`, `options`, `controls_p1` (the exe's page, logged on opening Controls setup), `controls_hub`, `controls_keyboard`, `controls_help`, `controls_actions`, `controls_tune`, `graphics`, `extras` (the hub), `extras_cheats`, `extras_unlocks`, `extras_driving`, `extras_race`, `extras_misc`. `tools/menu_compare.sh <binA> <binB> <outdir>` walks every target with both builds (2 walks at a time, about 6 minutes) and prints per target `same` or `differs N px` with a diff image in `<outdir>/diff/` (exit 1 if any differs, 3 if a walk failed), to catch an unintended change of the menus' art. The walk assumes the two-level Controls setup (the hub, and Keyboard keys, Controller buttons, Controller tuning and the In-race hotkeys help page below it) and the default 4:3 test config it writes.
- **Capture and dumps:** `TNFS_CAPTURE_DIR` with `TNFS_CAPTURE_EVERY` and `TNFS_CAPTURE_FROM` (every presented frame: set the interval, a capture of every frame fills the disk), `TNFS_AUDIO_DUMP=file.wav`, `TNFS_SCENERY_DUMP`, `TNFS_SCENERY_DUMP_NIGHT`, `TNFS_SLOT_DUMP`.
- **Clock:** `TNFS_CLOCK_RATE=n` (2..8) runs the race's clock n times faster than real time: the same steps and result, more steps a frame, as on a slow machine; never in a network race; the log says `clock: rate n`. Not for a check that sends a timed key during the race: the key would land on another step.
- **Tests:** `TNFS_FORCE_SPLIT=1` keeps the split present on when the frame's palettes are all the same (drive_light_needs_split), the picture the plain present must equal (tests/day_plain_present.cmake).
- **Traces:** `TNFS_VERBOSE=1` (or `--verbose`), `TNFS_TRACE_FAM`, `TNFS_TRACE_PLAYER=N`, `TNFS_FRAME_TIMES=1`, `TNFS_NOTICE=1|2`, `TNFS_CLASS_CACHE_CHECK=1` (window run: every 2D-layer class row the frame cache keeps is made again and compared; a difference prints `class cache: row N kept but its classes changed`).
- **A/B overrides of automatic behaviour:** `TNFS_TWO_SIDED`, `TNFS_CLOSE_BOXES`, `TNFS_PORTAL_BOTH=1` (a tunnel's portal model on both mouths, the second one turned half a turn: `portal_faces.h`; off by default, also with a reversed track, the 360 camera or Mirror, until the second faces are placed by hand; the other two are automatic with a reversed track or the 360 camera), `TNFS_CAR_DRAW_DISTANCE=0` (the exe's distances at render scale 2 or 3), `TNFS_WIDE_BOARD=0`, `TNFS_PORTAL_LIGHT=0` (the 3D object at a tunnel's mouth, the portal, is lit by its node's terrain as before, shaded by the mountain and the tunnel's darkening; on, it takes the open road's light), `TNFS_EMISSIVE_LAMPS`, `TNFS_CELL_ON=1` (the headlight cone's grid of cells on a lit road polygon, off by default as it costs 3..8 % of a frame at night), `TNFS_FB_RELIGHT_OFF=1` (the road drawn behind the camera is not relit by the headlight cones at each point, for before / after), `TNFS_FOG_CURVE=line`, `TNFS_FOG_LIFT`, `TNFS_SKY_FILL_MODE`, `TNFS_STAND_IN`, `TNFS_GRADIENT_OUTER=0` (a tunnel mouth's gradient inside the tunnel only, as before its outer steps: the open road before the mouth is not darkened and the mouth's polygons are drawn whole).
- **Data and folders:** `TNFS_PREF_DIR` (the player's folder, for tests and modders; `--user DIR` does it for one run), `TNFS_CAR_ENVMAP`, `TNFS_CAR_MASKS`.
- **Captures of the light and the rain (read where they act, kept for before / after pictures):** `TNFS_CITY_BEAM_OPEN=n` (1..255: the open-ground light of the headlight beam in the City nights, in place of the per-track value, `city_lift 3`), `TNFS_CITY_MADE_SCALE=n` (1..256: the share of the terrain's light the City's made night rows take, in place of the per-track fit), `TNFS_LAMP_CAR_MODE=2` (the car's lift under the street lamps is steady along the lamps' stretch, instead of following each pool), `TNFS_RAIN_SPEED=n` (metres a second the rain's streaks are drawn for, for a capture of a car the harness has not got up to speed), `TNFS_RAIN_WET_OFF=1` (leaves out the rain's grey scene and the tail lights' reflections), `TNFS_LAMP_HUE=0` (the tunnel lamps' pools matched to the palette by the plain nearest colour, as before i193: their edges went mauve).
- **Development builds only:** `TNFS_STATS_DRYRUN=<version>`, `TNFS_UPDATE_FAKE=9.9.9`; a release build ignores them.

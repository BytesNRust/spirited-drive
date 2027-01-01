# Modding guide

How to change the game's data without touching the CD, and how to add a track or a car of your own: where files live, what a mod can replace, the pieces (a track, a car), and the file formats of the things the port added (track light, car masks, dash masks, track masks, sounds). The settings themselves are in [settings.md](settings.md); the track light format has its own page, [track-light.md](track-light.md).

**Where to start.** To see a track and a car of your own in the game, follow *Try your piece* (from nothing to a race, in a scratch folder): it needs the CD's data and takes a dozen short commands. The rest says what each part is: *Installing a mod* and *Editions* (how the game picks what it loads), *Adding a track* and *Adding a car* (the pieces' files and `mod.ini` keys), and, for changing how the game looks, *How a mod replaces a file* and the formats after it.

**The three profiles.** The game runs in one of three: Stock '96 (the original game), Restored '96 and Restomod '26 (the port's own). Mods, pieces and editions load in Restomod only: Stock and Restored load none, and a piece installed for them is silently unused. [settings.md](settings.md) has each profile's keys and `port.cfg`'s `profile=`.

## The three folders

| Folder | What it is | Written by the game? |
|--------|------------|----------------------|
| **Game data** (`--data DIR`, or the player's copy `<player folder>/gamedata/`, or `./original` in a development build) | The original CD's files: `SIMDATA/`, `GAMEDATA/`, `FRONTEND/`, the `NFS_WIN.EXE`. Read only. | Never |
| **The port's data** (`data/` beside the program; in a source tree `data/` at the repository root) | What the port ships: `car_masks/`, `dash_masks/`, `track_masks/`, `track/`, `track_light/`, `sounds/`, the car environment map. Looked up as `<mod>/...` first (see below), then `<program folder>/data/...`, then `./data/...`, then (development builds) the source tree's `data/...`. | Never |
| **The player's folder** | `port.cfg`, `stock.cfg`, `restored.cfg`, `restomod.cfg`, `controls.cfg`, `extras.cfg`, `race_records.dat`, `config.dat`, `Replay.rpl`, saved games, `logs/` (`spirited-drive.log` and the older runs), `gamedata/`, `mods/`. | Yes: all of it |
| **A mod** (`--mods DIR`, else `<player folder>/mods/<id>/`) | A folder of files that replace the game's. One overlay. | Never while it runs; `--install` and `--uninstall` put a mod in `mods/` and take it out (*Installing a mod*) |

The player's folder is `~/Library/Application Support/Spirited Drive/` on macOS, `%APPDATA%\Spirited Drive\` on Windows and `~/.local/share/Spirited Drive/` on Linux (`$XDG_DATA_HOME/Spirited Drive/` when that variable holds an absolute path). `--user DIR` puts it at `DIR` for that run (a portable install, a test: `tnfs --user ./user`); `TNFS_PREF_DIR=DIR` does the same and is what the test suite uses. `--mods` has no say in where the player's files go: with `--mods` and no `--user` the run says so on stderr (`user folder: PATH (--user DIR uses another)`), so a test run that was about to write into your real folder is easy to catch. Customize Spirited Drive's *Open the log folder* shows the player's folder; `logs/spirited-drive.log` in it is what to send with a bug report (Customize Spirited Drive, Open the log folder, opens that folder).

If you used an older build: what `TNFS Restomod/` or `tnfs/tnfs/` (the old folder names, the newer first) or `<mods>/user/` held moves to the new folder the first time, one line in `spirited-drive.log` says so, and a file that already exists in the new place is kept (the old copy stays where it was).

## Installing a mod

A mod made for others comes as a zip with a `mod.ini` at its root (`tnfs-studio mod pack FOLDER OUT.zip` makes one). Three commands
handle the installed ones. None of them opens a window or needs the game data, and each exits with 0, or with 1 and `tnfs: <reason>`:

    tnfs --install FILE.zip     installs it, or updates the installed one with the same id: "installed <id> <version>",
                                "updated <id> <old> -> <new>", or for the same version again "reinstalled <id> <version> (same
                                version)" (and, if its files changed, "its files changed but its version did not: raise version=
                                in mod.ini": the installed copy is replaced all the same, the old one kept as a backup)
    tnfs --uninstall ID         moves it to the backups: "uninstalled <id> (backup kept)"
    tnfs --mods-list            one line per installed mod: id, version, type, on (the edition in use names it) or off, name
                                (tab-separated)
    tnfs --check-mod FILE.zip    says whether --install would take it, installing nothing
    tnfs --check-mod --no-cd FILE.zip    the same as far as it goes with no CD (modding/mod-format.md, "Checking with no CD")
    tnfs --mods-format          the mod formats this game reads, "MIN MAX": see [the mod format](modding/mod-format.md)
    tnfs --engine-sound WORD [--engine-own DIR] --wav OUT.wav
                                the engine a car with sound_from=WORD has, at three revs, as a WAV made from your CD's files (--data DIR
                                names the CD's folder); Studio's Listen

`--user DIR` before them works on that player's folder. What happens:

* **Everything is checked before anything is written** (the names, the kinds of file, each file's content with the game's own readers,
  and what the mod's kind may carry, below). A refused zip leaves the player's folder as it was.
* The mod is unpacked into `<player folder>/mods/.staging/<id>/`, then renamed to `mods/<id>/`. A staging folder left by a run that
  stopped is cleaned the next time. Two programs that change the mods at once take turns. A folder `mods/<id>/` with no `mod.ini` was put there by hand and is never replaced.
* **An update** moves the installed folder to `<player folder>/mods_backup/<id>-<version>-<date>/` first. Uninstalling moves it there
  too: nothing is deleted except backups beyond the last 3 of each id.
* Nothing is written outside `mods/`, `mods_backup/` and `mods_unreadable/` (where Spirited Drive Manager's Remove moves a folder that cannot be read), and no symbolic link is followed.

What a mod may carry depends on its `type` in `mod.ini`:

| Type | May carry |
|------|-----------|
| `tweak` (or no `type`) | how the game looks and sounds: art, fonts, music, sounds, dashboards, car models (CFM), track scenery (FAM), the sky (`<TRACK>INFO`), `track_light/`, the masks, `car_pipes/`, `car_popup/`, `car_envmap.png`. **Never** what changes a race: a track's `.TRI` and the rest of `SIMDATA/MISC` (but its INFO), `SIMDATA/CARSPECS/`, a car's `.PDN`, the `.CFM` of a traffic or police car (its size is the collision's), `track/<TRACK>.txt`. [modding/inventory.md](modding/inventory.md) §12 says why for each |
| `car` | its own three files (its stem's CFM, PDN and PBS) and `car_masks/<STEM>/`, `dash_masks/<STEM>/`, and nothing else (see *Adding a car*) |
| `track` | its stages' files: for each stage `<STEM>1`..`<STEM>3` its `.TRI`, `<STEM><n>INFO` and the day art `ETRACKFM/` and `GTRACKFM/` `<STEM><n>_001.FAM` (optional: `NTRACKFM/` `_T01`, `_M01`, `_R01`, and the port's `track/`, `track_light/` text and `track_masks/` PNG named by the same root), its `card.png` (208 x 127, *Adding a track*), and nothing else. A stem may not begin with AL, CL, CY or TR. It is an A-to-B track (`kind=stage`) or a circuit (`kind=circuit`, one stage); the game checks, installs and runs it in Restomod (*Try your piece*, below) |

Every type may also carry `mod.ini`, `preview.png` and a README or LICENSE. `GAMEDATA/` (the player's config, replays and saves) is never
part of a mod. A folder in `mods/` that holds a file its type may not carry, put there by hand, still runs: that file is not given to the
game, and the log says so once (`mods: <id>: <file> is left out: <why>`).

**A tweak acts on the original game only.** What an installed tweak carries for a piece of another mod (an added car or track: the files named by its stem, such as `SIMDATA/CARFAMS/<STEM>.CFM`, `car_masks/<STEM>/`, `track_light/<STEM>1.txt`) is left out, with the line `mods: <tweak>: <file> is left out: it is a file of the car <STEM> of the mod <id>: a tweak acts on the original game only`. A tweak installed before keeps working and is not changed; its `editions/<id>.ini` and `tweaks=` line are the same. And a tweak's `track_light/<TRACK>.txt` may carry the track's light, not its race: a file with a `tunnel`, `snow` or `snow_map` line (they change the dry zones and the grip) is left out as a whole (`mods: <tweak>: <file> is left out: its tunnel or snow lines change the race, which an installed tweak may not`). The light lines (`brightness`, `tone`, `lamp`, `tunnel_look`, `tunnel_lamp`, `tunnel_tone`, `sun`, `time`, `rows`, `paint`) are served as before. `--mods` is the developer's own folder and is not held to either rule.

The game has no content screen of its own: editions and mods are managed with `--install`, by hand, or with a Manager built with `-DTNFS_CONTENT_PAGES=ON` (the one in the downloads hides the Editions and Mods pages). An update that changes the rules of a car or track piece starts new records (*Records and reinstalling*, below).

**Installing only makes a mod available.** Which installed mods the game uses is the edition's to say (*Editions*, below): the
standard edition, today's game, uses none of them. Uninstalling changes no edition; one that names the mod skips it.

### Editions

In Restomod an edition is a set of cars, tracks and tweaks, `<player folder>/editions/<id>.ini`, and `edition=<id>` in `restomod.cfg`
says which one is in use (docs/settings.md). Without it the game is the standard edition. The file is `key=value` lines as `mod.ini`'s:

    name=Europa 80
    cars=f40,testarossa-koenig,alpine-a110,rx7
    tracks=city,coastal,rusty
    tweaks=coastal-night-light,nicer-smoke
    tournaments=original.a,midnight-cup,my-cup

* `name`: what the game shows, 1 to 12 printable ASCII characters (not `Customize game`).
* `cars` and `tracks`, in the menus' order; `tweaks`, the first winning over the ones after it. Ids between commas: a mod's `id`, or
  one of the game's own: the cars `rx7 nsx supra 911 zr1 viper 512tr diablo warrior`, the tracks `city coastal alpine rusty autumn burnt
  vertigo transtropolis vegas` (`rusty` brings Lunar Springs with it; `hidden`, the cut moon track, is kept and never listed). Up to 64
  cars, 32 tracks and 32 tweaks; `original` is no id.
* `tournaments` (optional): the only tournaments offered, up to 64: a tournament's id, and `original.a`, `original.b` or `original.c`
  for a class of The Need for Speed's. With nothing after the `=`, none.
* A piece that is not installed stays in the file and is left out, with a line in the log. An edition that keeps no car or no track
  then, or whose file is missing or damaged, is not used: the standard edition is, and the log says why.
* The folders the game reads are `--mods DIR`, then the edition's tweaks in their order, then its added cars, then its added tracks.

Control Central's car arrows and its head to head rival's step through the edition's `cars` in its order; the Warrior is there only when the edition lists it, and a car it does not list (one picked before) becomes its first car. The standard edition's arrows are the original's: the eight race cars, and the Warrior when it is on offer. An added track has a page of its own and its own Best Times (*Adding a track*).

An edition unlocks everything itself, whatever the unlock level and the cheat codes say: the mirror, the rally and the way round, Lost
Vegas, the Warrior when `cars` lists it, and Lunar Springs when `tracks` lists `rusty`. Its unlock level is 2 and is never written, and
Customize Spirited Drive shows the rows it decides dimmed, with the reason. The codes that unlock (SKCART, EARALLYE, CASINOVILLE, CONCEPTCAR,
ROCKYROAD) do nothing in it; NITRO, EXPLODE and TURBO work as always.

* Without a `tournaments` line, Tournament needs the stock cars and tracks: an edition whose `cars` and `tracks` are the eight race cars and the eight tracks (in any
  order, the Warrior, `vegas` and `hidden` allowed too) has the tournament; any other, and Control Central's race type arrows pass it.
* With a `tournaments` line, Control Central's Tournament has those alone. The original's classes are offered only when `cars` and
  `tracks` are the stock ones; another tournament whenever the edition has every track it runs and a car it takes, stock or not (one
  under way with its car kept needs that car). With none to offer, the race type arrows pass Tournament. Progress is kept either way.
* Multiplayer needs the standard edition: in an edition Game Mode shows it dimmed, and choosing it says so. A start screen set to Multiplayer
  opens Game Mode instead.
* A saved game is the original's tournament: in an edition that offers no class of it, Load Game says so and loads nothing.

Game Mode's selector changes the edition at once, with no restart: the mod folders in effect, Control Central's cars, tracks and unlocks,
and Customize Spirited Drive's rows are the new edition's from the next screen on, and nothing typed or kept in the edition before (a cheat code, a
Warrior) carries over. The log says `mark:edition=<id>` (`-` for the standard edition).

**`--mods DIR` serves no file that changes a race.** A changed track or car is a piece of its own: make one with `tnfs-studio track new
--piece` or `tnfs-studio car new`. A loose TRI, PBS, PDN or `track/*.txt` in `--mods` is left out, and the log says once
`mods: <id>: <file> is left out: a changed track is a track piece now: tnfs-studio track new --piece` (a car's: `a changed car is a car piece
now: tnfs-studio car new`). What does not change a race (the look: pictures, `track_light/`, a track's day art) is still served. One exception is the live light editor
(`light_edit=1`): it works on a track's places file, `track/<TRACK>.txt`, in the `--mods` folder, so with the editor on that file is served,
the log says `mods: --mods serves <file> to the light editor: this run keeps no records and no replays`, and the run keeps none. Do not
play a network game from such a session: the other players do not have your places file.

### Tournament files

A Restomod tournament beside the game's own is a text file, `<player folder>/tournaments/<id>.ini`, the id in lower-case letters,
digits and `-`, with `key=value` lines as an edition's:

    name=My Cup
    cars=rx7,viper
    order=fixed
    car_change=locked
    conditions=fixed
    race=rusty laps=4
    race=city time=night weather=rain
    race=alpine mirror reverse

* `name` (up to 24 characters) and at least one `race` are required, up to 16 races, a track once.
* A race is a track's id and its conditions: `time=day|dawn|dusk|night`, `weather=clear|fog|rain|storm`, `laps=1..99`, `mirror`,
  `reverse` and `rally`. Laps and `reverse` are a circuit's. A circuit race without `laps=` runs the original tournament's laps for it (6 or 8).
* `cars` limits who may enter (none: every car), `order` is `free` or `fixed`, `car_change` is `free` or `locked`.
* `conditions` is `fixed` (as without the line: the track screen shows each race's time and weather and they do not turn) or `free`: the
  player turns the time and the weather there, starting from the race's `time=` and `weather=`. Laps, `mirror`, `reverse` and `rally`
  are always the file's.
* Its card's picture is `<player folder>/tournaments/<id>.png`, 284x117 pixels and at most 1 MiB; the name is drawn over it. Without one
  (or with one that does not fit, which the log says) the card is a plain dark one with the name.

## How a mod replaces a file

Run with `--mods DIR` (or leave the files in `<player folder>/mods/`). When the game asks for a file of the game data, say `SIMDATA/MISC/TR1.TRI`, it looks in the mod first, at the same path (`DIR/SIMDATA/MISC/TR1.TRI`), then its upper-case form, then its lower-case form (`DIR/simdata/misc/tr1.tri`), always in that order, and then in the game data. On Linux, where names differ by case, the mod's files can be named in either case; keep one copy of each file. A file the mod does not have comes from the game data, so a mod holds only what it changes.

* The mod's file is checked against what the original executable accepts (`tnfs-studio` has the same checks). A file that fails is **not** given to the game and the run says which file and why (`platform_mods_error`, also in `spirited-drive.log`).
* Names that leave the mods folder (`..`, absolute paths, symbolic links out of it) are refused.
  On Windows the symbolic-link part does nothing: the checks that tell a link from its target (the mods folder's containment, the player folder's tree, the copy of the game's data) read a link or a junction as the file or folder it points to (`lstat` is `stat` there, core/win_posix.h). A loop through links stays bounded by the copy's depth limit.
* On Windows a mod's installed paths must stay under 240 characters (the player's folder, `mods/<id>/` and the file's own path together): Windows 10 allows 260 unless the player turned long paths on, and most have not. The install refuses a longer one and names the longest file and by how much to shorten it. Keep folder names short (`track/` and not `my-tracks-for-the-game/`).
* The mod is never written: saves, replays and settings go to the player's folder.
* The mods folder must exist when it is given with `--mods` (a missing one is an error); the default `<player folder>/mods/` is used only when it is there.

Example, a changed track's art (what changes how it looks is served):

    mymod/SIMDATA/ETRACKFM/TR1_001.FAM
    tnfs --mods mymod --track TR1 --node 120 --screenshot out.ppm

A file that changes the race is not: `mymod/SIMDATA/MISC/TR1.TRI` is left out, and the run says so once in `spirited-drive.log` (`mods: mymod: SIMDATA/MISC/TR1.TRI is left out: a changed track is a track piece now: tnfs-studio track new --piece`). The same goes for a car's `.PBS` and `.PDN` and for `track/<TRACK>.txt` (*How a mod replaces a file*, above).

[modding/cloning.md](modding/cloning.md) says what Studio's Clone makes of a car or a track. [modding/action-ware-6.md](modding/action-ware-6.md) says how to import the tracks of an Action Ware 6 folder and lists ten to start with. [modding/track-layout.md](modding/track-layout.md) and [modding/limitations.md](modding/limitations.md) cover building tracks and what the engine cannot do; `tnfs-studio slot replace` puts the files of a track or car slot into a mod's folder with the checks; the files that change a race (a TRI, a PBS, a PDN) are left out there as above (`slot replace car` refuses a PBS or PDN), so use it for a car's model and a track's art, and make a piece for the rest.

The port's own files (track light, car masks, dash masks, track masks, sounds, the car environment map) go through the same overlay: **a mod's `<mod>/<path>` is tried first, where `<path>` is the path under `data/`** (`track_light/CY1N.txt`, `track/CY1.txt`, `car_masks/<CAR>/<tex>_mask.png`, `dash_masks/<CAR>/dash_mask.png`, `track_masks/<TRACK>/<name>.png`, `sounds/thunder.wav`, `car_envmap.png`), then the port's own `data/`. The `TNFS_CAR_MASKS` and `TNFS_DASH_MASKS` variables, for trying a folder, still win over both.

## Track light

`data/track_light/<TRACK>.txt`, one file for each track: its facts (tunnels, halls, snow) and a block for each time of day (A dawn, B day, C dusk, N night) with the retouches. In Restomod '26 this file, whole, is the light of the track;
the rows are made when it loads. A mod can carry its own copy: **`<mod>/track_light/<TRACK>.txt` is tried first**, then `data/track_light/<TRACK>.txt`. [track-light.md](track-light.md) is the reference for the grammar.

    # a stretch of the night track at 70 percent of its light
    track CY1
    time N
      brightness 120 180 70

The **live mode** `light_edit=1` in `port.cfg` (or `TNFS_LIGHT_EDIT=1` for one run) shows in a race the node the car is at, which file it reads and the values there, and the texture under the mouse pointer (`aim (+): road texture slot_38`: the mask to paint for a lamp you point at). **F10** holds the race where it is, and saving the light file in the folder given as `--mods` makes the race read it again; that run keeps no records and no replays (a tunnel fact changes the grip).

## Car masks

A car's texture is repainted when the player picks a colour. A **mask** says which texels are paint, which are glass, which are lamps. One PNG per texture and detail level: `data/car_masks/<CAR>/<tex>_mask.png` (high detail) and `<tex>_lo_mask.png` (the low detail bank, whose textures have other sizes). A texture with no mask is repainted by family rules; one with a mask only by the mask. The mask can be any size (scaled by nearest neighbour).

The race repaints the body textures by their names (`topv`, `rsid`, `bott`, `wing`, `frnt`, `rear`, and `side`, `back` in the low bank). An added car's own texture (`car texture add`, a name of its own such as `tras`) is repainted too when the car's own mask for it (`<mod>/car_masks/<STEM>/<tex>_mask.png`, or a skin's) marks a texel as paint; without a mask, or with one that paints nothing (a lamps' mask), it keeps its colours. The exception is a high-bank texture named `side` or `back`: any mask on it makes it a body texture, so a lamps' or shine mask on an added car's `side` gives it shine and lamps (it is repainted only where the mask has paint texels). An original car's masks keep their names' classes.

A traffic car's high detail bank has a `side` texture (some a `back` too), which the catalogue cars' high banks have not: its `side_mask.png` (and `back_mask.png`) drives its shine and lamps on the high bank as the low bank's `side_lo_mask.png` always did. A `side` or `back` with no mask file is left as it was.

The masks are made from layered PSDs: `tools/car_mask_psd.py` writes a PSD per texture (the texture on a locked layer, an empty `mask` layer over it at 50% opacity) and `tools/car_mask_from_psd.py <dir of CAR/<tex>.psd>` reads the **`mask` layer** back into the PNGs. Paint the mask layer with these colours (flat, no anti-aliasing at the edges):

| Colour in the `mask` layer | The texel |
|----------------------------|-----------|
| transparent | **paint**: recoloured by the paint, and shines |
| blue `0000ff` | keeps its colour, shines as glass (windows, lamp lenses) |
| green `00ff00` | keeps its colour, shines as the body (a two-tone car's roof and pillars) |
| magenta `ff00ff` | the **fixed black**: repainted with the car's catalogue black whatever the paint; an added car has none of its own, so it takes the catalogue's usual black (14, 14, 16) |
| red `ff0000` | brake light (glows in low light) |
| orange `ff8000` | position (tail) light, dimmer red |
| yellow `ffff00` | headlight, warm white in low light |
| dark gold `b08000` | a headlight on a pop-up lid (the model's `popup` object): warm white once the lid is fully up |
| cyan `00ffff` | reversing light, lit only in reverse gear, in any light |
| violet `8000ff` | police car: left lamp. It flashes in the Studio's Preview with *Police lights* on; in a race when the car is the look of the police car that chases (the *Police car* setting, or a track's `police_car`) |
| pink `ff0080` | police car: right lamp, the other phase |
| white (anything else) | keeps its colour, no shine: plastics, trim, plate, badges, vents |

The fixed black, the lamps and the shine of an added car are read from one folder of masks: the worn skin's own folder when a skin is chosen (a skin without masks has none, so it has no black, lamps or shine from masks), else the piece's `car_masks`. A chosen skin's masks replace the piece's, they are not merged. The black is applied only to a texture that is a body: one of the body textures by name, or an added texture whose mask has at least one paint texel; a texture whose mask is magenta only and has no paint texel stays as it is.

The layer's own opacity is ignored. A low detail texture's PSD is named `<tex>_lo.psd`. Needs `pip install psd-tools Pillow`. A mod puts its masks in `<mod>/car_masks/<CAR>/`. To try a folder of masks without installing them: `TNFS_CAR_MASKS=<dir of <CAR>/<tex>_mask.png>`; the log's `car mask:` lines say which file each texture used.

**Masks from PNGs.** `tnfs-studio car masks KIT_DIR [--stem STEM] [--force]` makes the same grey masks from colour PNGs, with no Pillow: each `KIT_DIR/mascaras/<tex>.png` (`<tex>_lo.png` for the low detail bank) is classed with the colours above and written to `KIT_DIR/coche/car_masks/<STEM>/<tex>_mask.png` (the stem is the one of `coche/mod.ini` unless `--stem` says another); a mask in that folder with no picture is left as it is, and nothing is overwritten without `--force`. A PNG saved from GIMP carries the layer's opacity in its alpha (a mask layer at 46% gives solid texels of alpha 117, antialiased edges far under that), so the PSD tool's "alpha under 128 is paint" would paint everything. Here a texel counts as part of the mask when its alpha is at least a quarter of the most opaque texel's in that picture, and as clear (paint) otherwise; its colour is then classed as above.

## Dash masks

The dash (cockpit view) lights its gauges at night. `data/dash_masks/<CAR>/dash_mask.png` says which parts glow; an optional `dash_color.png` gives them colours (for the *gauge light: from the car* setting). They come from a PSD of the dash at 640 x 480:

* `tools/dash_mask_psd.py` writes the draft PSD from a dump the game makes with `TNFS_DASH_DUMP=<dir>` (a night race, in the car's cockpit): the **`dash`** layer (the dash without the steering wheel, locked), **`volante`** (the straight-ahead wheel, hidden, a guide), **`nunca visible`** (never visible: the pixels no steering pose shows, so what is painted there does not matter), and the empty **`mask`** layer. `--update <dump> <PSD dir> <output dir>` rewrites only the `dash` and `volante` layers of a PSD you already painted and copies every other layer byte for byte; the output dir must not be your PSD dir.
* `tools/dash_mask_from_psd.py <dir of CAR/dash.psd>` reads the **`mask`** layer (and the optional **`color`** layer) into the PNGs.

Colours of the `mask` layer:

| Colour | Meaning |
|--------|---------|
| transparent or black | not marked: the game's own gauge ellipses decide |
| green `00ff00` | inside a dial: its bright marks (numerals, ticks) are lit, its dark face is not |
| yellow `ffff00` (white also works) | always lit, whatever its brightness (a warning lamp) |
| blue `0000ff` | the dash's art: never lit (the speedo's rim) |
| red `ff0000` | a wiper blade the dash's art draws: with the wipers on (rain or snow) it is not drawn; on the glass the view shows through, on the nose (cyan) the nose is made again under it from the nose round it |
| cyan `00ffff` | the car's nose seen through the windscreen: with the wipers on the sweeping blades are drawn over it (the 3D, then the nose, then the blades, then the rest of the dash); never lit |

Do not leave stray cyan pixels inside the red: each red pixel takes the side, glass or nose, of the nearest glass or nose pixel, so a lone cyan pixel left inside a blade (a leftover of the wiper's pivot, say) claims all the red round it, and a disc of filled nose in its colour grows there over the glass. Paint the cyan only where the nose really shows, up to the blade's edge, and keep the blade's red solid.

The **`color`** layer: paint over the lit parts in the colour each is to glow (the strongest channel sets the hue; the dash's art gives the brightness). Transparent or black means no colour: it glows orange. The game folds the colours into twelve flat ones, so use a few. `TNFS_DASH_MASKS=<dir of <CAR>/dash_mask.png>` tries a folder without installing it.

You can also write `dash_color.png` by hand, with no PSD, at `<mod>/dash_masks/<CAR>/dash_color.png`:

* **Format:** a PNG up to 4096 pixels a side, in the dash's 640 x 480 frame (any other size is scaled to it, nearest pixel). A pixel with alpha under 128, or black (red, green and blue all under 24), has no colour; any other pixel is the colour its light is to have. An indexed PNG has no alpha: its palette colours count, black ones are skipped.
* **Which pixels count:** only the lit ones, whether the mask or the game's own gauge ellipses lit them. A lit pixel with no colour glows orange (the `gauge_light` 3 look); a colour painted on a pixel that is not lit does nothing. The file needs no `dash_mask.png` beside it.
* **Folding:** the colours become at most twelve. A colour within a distance of 48 (the sum of the three channels' differences) of an earlier one shares its slot, a thirteenth different colour takes the nearest of the twelve. Paint a few flat colours, not a gradient.
* **When:** only with `gauge_light` 5 (*from the car*), in the cockpit while the gauges are lit (the night; also dusk and rain with `gauge_exterior`); the other values keep their own colours.
* **Lookup:** the mod's file, then `data/`, as for the mask; a car whose folder name is in lower case is also tried in upper case. `spirited-drive.log` has a line `dash dash_color.png: <path>` for the file it read; no line means no file was found. A file that is found but does not read as a PNG logs the same line and then colours nothing: the lit parts are orange.

## Track masks

At night, or in a dark tunnel, what is **reflective** (road signs, posts, the cat's eyes painted on the asphalt of some roads) is to shine when it is in the cone of the car's headlights. A **mask** says which texels of a texture are reflective. One PNG per texture: `data/track_masks/<TRACK>/<name>.png`, with `<TRACK>` the track's name in capitals (`CL1`) and `<name>`:

* `slot_<NN>` a road texture slot (the road, its shoulder; `NN` is the slot number, `id * 3 + letter`, as the places file's `snow_map` lines number them), the base-size bitmap of the slot: the cat's eyes are in these;
* `scenery_<NN>` a scenery board (signs, posts, panels; `NN` is the board number).

The PNG has the size of the texture, or any other size (scaled by nearest neighbour). **White is reflective** (red 128 or more, and not transparent); black and transparent are not. A texture with no mask is not reflective. The masks hold no colour and none of the game's pixels. The loader gives the drawing code the mask of a texture (`track_mask_for`: one byte per texel, 1 reflective), the same for a road texture and a board.

**Yellow is a lamp.** In a road texture's mask (`slot_<NN>.png`) a **yellow** texel (red 128 or more, green 128 or more, blue below 128; `255, 255, 0` is the colour to paint) marks the lamp of a tunnel or a cavern. A yellow texel is not reflective (red and white stay so). From the yellow the game
takes, for each slot that has any: the **texture** (the slot), the **place** of the lamp in it (the bounding box of the yellow texels: the lamp's glow and flare are drawn there) and the **colours** that stay bright under the night's and the tunnels' darkening (the palette entries the yellow texels show). The tunnel
lamps' light pools (`tunnel_lamps`, `docs/track-light.md`) hang where those textures are on the track. A track whose masks have no yellow keeps the built-in table (`game/race/tunnel_lamp_textures.c`: CY1, CY2, CY3, TR3, TR4), so a track nobody has painted and a mod without marks are as they were; once a track's slot masks have any yellow, the
marks are the track's lamps and the table is not read for it. A rally has the same lamps (a rally's road keeps no reflective mask, but its lamps are the track's). **Yellow on a board is a street lamp.** In a scenery board's mask (`scenery_<NN>.png`) every separate yellow patch is the lens of a lamp: at night, with the light effects, it stays bright, has a glow round it and a pool of light at each place the board stands. The glow is under the lens and of a usual size, unless
`track_masks/<TRACK>/lamps.txt` says otherwise, one line a lamp: `<board> <glow x> <glow y> <core radius> <rim radius> [around] [day]`, in texels (`around`: the glow goes all round; `day`: the lamp is lit by day too). A line for a board with no yellow is a glow alone, as for the burning barrels.
The first yellow layer of the five tracks with a table was drawn from it by `tools/track_lamp_marks <data dir> data/track_masks` (the texels of the table's rectangle whose colour the table lets stay bright; an existing mask is kept and the yellow laid over it): correct it in the PSD, in the layer the other marks are in.

**Green is a lit area.** A **green** texel (green 128 or more, red and blue below 128; `0, 255, 0` is the colour to paint), in a slot's mask or a board's, keeps its own colour at night and in a tunnel: lit windows, an illuminated sign. It has no halo, no flare and no pool of light, and it is not reflective. A texture can have several areas. The colours of all a track's lit areas are folded into at most four palette entries (the most shown first, then the ones that differ most), so paint areas of a few flat colours; a fine picture comes out posterised. A rally keeps the lit areas of its road too. Lit areas need the light effects (Stock's night stays the original's). The original tracks' lit windows and matrix sign ship as such marks in `data/track_masks`; a track with a marked board gets no windows lit by the game itself, so paint all the ones you want.

**Another colour at night.** A window drawn dark by day can light up warm: add a `color` layer to the PSD (or put `<name>_color.png` beside the mask `<name>.png`, RGBA, transparent everywhere else) and paint the colour over the green. It is only used when the game takes light away, so the day picture does not change; where nothing is painted the texel keeps the texture's own colour. Keep it to a few flat colours.

### Lamps for a track, step by step

For a track the built-in table does not know (or one you changed), the lamps are yellow marks in the road textures' masks:

1. Get the textures as PNGs and then PSDs, as for any track mask (`tools/track_mask_draft`, then `tools/track_mask_psd.py`), or open the PSDs you already have.
2. In the **`mask`** layer of the texture a lamp is drawn on (`slot_<NN>`), paint the lamp's texels yellow, `255, 255, 0`: only the lamp, not the wall round it. Paint nothing yellow in textures that are not lamps. Red and white in the same layer stay reflective.
3. Read the layers back with `tools/track_mask_from_psd.py`; it writes `slot_<NN>.png` for each texture. Put them at `<mod>/track_masks/<TRACK>/slot_<NN>.png`.
4. Load the track with `--mods <mod> --verbose` (or `TNFS_VERBOSE=1`: these lines are details, left out of a plain run's log) and look in `spirited-drive.log` for one line per marked slot, `lamp marks: slot <NN>, <k> colours, rect x0,y0 to x1,y1`. No line means the game did not read that mask (check the name and the folder); `track mask: <path>` tells where each mask came from (a mod's mask is named in every run's log; the port's own only with `--verbose`).
5. Once any slot of a track has yellow, the built-in table is no longer read for that track: mark every lamp texture of it, not only the new one.

`tools/track_lamp_marks <data dir> <output dir> [track ...]` is a starting point for the five tracks with a table (CY1, CY2, CY3, TR3, TR4): `<data dir>` holds the game's `SIMDATA/ETRACKFM/<TRACK>_001.FAM`, and it writes the table's lamps as yellow into `<output dir>/<TRACK>/slot_<NN>.png`. A mask already there keeps its red and white and gets the yellow laid over it; for a track outside the table it writes no mask.

The masks are made from layered PSDs, as the car's are: `tools/track_mask_draft` (built with the game) writes each texture of the CD's tracks as a PNG, `tools/track_mask_psd.py <drafts> <output>` turns them into PSDs (the texture on a locked layer, an empty **`mask`** layer over it at 50% opacity), and `tools/track_mask_from_psd.py <dir of TRACK/<name>.psd>` reads the **`mask` layer** back into the PNGs: paint what is reflective in any colour but black (white is easiest); an unpainted or black texel is not. The layer's own opacity is ignored. Needs `pip install psd-tools Pillow`. A mod puts its masks in `<mod>/track_masks/<TRACK>/`. To try a folder of masks without installing them: `TNFS_TRACK_MASKS=<dir of <TRACK>/<name>.png>`; the log's `track mask:` lines say which file each texture used.

### The sky's mask

`<TRACK>/sky.png` says what is sky in the track's horizon picture, for Restomod's generated sky: **white is land, black is sky**, drawn over the noon picture (the only one it is used with). A track whose mirrored picture is another one takes `sky_mirror.png` when mirrored. A mod's `track_masks/` folder takes precedence, as for the other masks; a track with no mask keeps its own sky.

## Exhaust pipes

Where a car's cold exhaust vapour leaves it, as data: one to four pipes, each `x,y,z`, separated by `;`.

| value | meaning | range |
|---|---|---|
| `x` | sideways from the car's middle, positive to the right | -1.5 to 1.5 |
| `y` | height above the points where the rear wheels touch the road | 0 to 1.5 |
| `z` | behind the rear axle | -1 to 3 |

- An original car (the CD's eight and the Warrior, stem `Traffc`): `car_pipes/<STEM>.txt` with the line `pipes=x,y,z[;x,y,z]`. The port's own are in `data/car_pipes/`; a tweak's `car_pipes/<STEM>.txt` wins over them.
- Pop-up headlights drawn on a car whose model has none use the same two places: `popup=` in a car mod's `mod.ini`, `car_popup/<STEM>.txt` in a tweak ([modding/car-model.md](modding/car-model.md), "Pop-up headlights").
- An added car: the key `pipes` in its `mod.ini`.
- Without either, one pipe at `0.45,0.22,0.55`. A value that does not follow the format is left unused.

## Car environment map

With `body_shine` 4 the cars' paint and glass take their light from an environment map, a sphere map of the sky around the car. The port makes one at start-up (a sky gradient with soft clouds and a sun spot, a dark band under the horizon, flat dark ground, no EA or Sony pixels); `data/car_envmap.png`, or `<mod>/car_envmap.png`, replaces it.

* **File:** a PNG up to 4096 pixels a side, any size, taken as grey (an indexed PNG by its palette's red, any other by its red channel) and resampled to 128 x 128. Row 0 is the top.
* **Layout:** a sphere map: a surface facing the camera reads the centre, one turned edge-on reads the rim. Its axes are the world's, so the sky stays up however the camera tilts or rolls, and the light does not turn with the car.
* **Values:** 128 leaves the paint as it is, above it lightens (255 is the strongest highlight), below it darkens.
* **Lookup:** the mod's file, then the program's `data/`, then the working directory's `data/`, then a development build's source tree. A file that is missing, not a PNG, or too large is skipped without a log line and the next one is tried, then the port's own map. A development run can point `TNFS_CAR_ENVMAP=<file>` at a file outside these folders.
* Stock and Restored keep the exe's frames (`body_shine` is 0 there), so the map shows only in Restomod or with `body_shine=4` set by hand.

## Sounds

`data/sounds/` holds the sounds the port added, 16-bit mono WAVs at the mixer's rate (22050 Hz); [sounds.md](sounds.md) says when each plays and which flag turns it on.

| File | What | Plays |
|------|------|-------|
| `thunder.wav` | the storm's thunder | `weather=storm` with `rain_v2` |
| `rain_stopped_out.wav` | the rain round a stopped car, a loop | rain or storm, `rain_v2` and `rain_tyre_roll`, the followed car stopped, a view outside |
| `rain_stopped_in.wav` | the rain on the roof, a loop | the same, the dash view |
| `rain_moving_out.wav` | the rain round a moving car, a loop | the same, the followed car moving, a view outside |
| `rain_moving_in.wav` | the rain on a moving car with its tyres' hiss, a loop | the same, the dash view |
| `rain_spray.wav` | a car's tyre spray, a loop | the same or snow falling, every car moving on asphalt, where the car is (lower under a rally's gravel roll) |
| `rain_puddle_1.wav` .. | puddle splashes, played once each | the same cars at random, more the faster; `rain_puddle_<n>.wav` from 1 up to the first missing (at most 8), so a mod can add more |
| `snow_roll.wav` | the roll on snow, a loop | the snowy rally (Alpine 3, `snow_weather`) only, the followed car moving |
| `helicopter.wav` | the police helicopter, a loop | in a Pursuit race, while it flies |
| `radio_<line>_<take>.wav` | the police radio, played once each | in a Pursuit race, about the followed car's chase; the lines and how many takes each has are in [sounds.md](sounds.md#police-radio) |

A mod's `<mod>/sounds/<file>` is used instead of the one in `data/`, under the same name. The WAV must be 16-bit mono PCM at 22050 Hz; a file that is not (another rate, stereo, 8 or 24 bit) is skipped, `spirited-drive.log` says so once (`wet_roll: <path>: not a 16-bit mono WAV at the mixer's rate`, `thunder: ...` for the thunder) and the next candidate is tried, then the sound stays silent (`wet_roll: no sounds/<file>: the roll is silent`). Nothing else breaks. The rolls loop, so make the file's end meet its start (a click at the seam is heard every few seconds). The sounds play only in Restomod: Stock and Restored keep the exe's.

Only CC0 or public-domain samples go in the repository, each with its source, author and licence written in [`data/sounds/LICENSES.md`](../data/sounds/LICENSES.md): add the entry there in the same change as the file (what it is made from, what was changed, the URL, the author, the licence and the date it was checked on the page). A mod of your own is free to use any sound it has the right to.

## Adding a track (development)

A `track` piece (`type=track` in its `mod.ini`) is an A-to-B track like Coastal and Alpine, or a circuit like Rusty Springs. `tnfs-studio track new LAYOUT --piece ...` makes one from a layout file ([modding/track-layout.md](modding/track-layout.md)) in one of two ways:

    tnfs-studio track new LAYOUT --template SLOT --piece --id ID --stem STEM --out DIR --data original
    tnfs-studio track new LAYOUT --generic ART.FAM --piece --id ID --stem STEM --out DIR

`--template SLOT` takes the files of one of the CD's tracks as the template (`tnfs-studio slot list track`) and reads them from `--data`: it needs the CD. `--generic ART.FAM` takes the port's own template (a road with a shoulder, a verge and a low fence on each side) and the art file you give it, made with `tnfs-studio fam build` (*Art for a generic track*, below); it needs `--piece`. Each command has `--help`.

`track new` writes `mod.ini` with `id`, `name`, `version`, `type`, `stem`, `kind`, `segments`, `road` and `edge`, and `author` and `description` when you give `--author` and `--description` (a `# author=` or `# description=` line to fill in when you do not); add `length`, `times` and `showcase_tint` by hand. A second `track new --force` keeps the keys it does not write. Its `mod.ini` keys beside `id`, `name` and `version`:

| Key | What it is | Rule |
| --- | --- | --- |
| `stem` | the name its stages' files go by (`<STEM>1`..`<STEM>3`) | 1 to 8 of `A-Z 0-9`; not a stem of the CD's tracks |
| `kind` | the kind of track | `stage` (the default) or `circuit` |
| `segments` | how many stages it has | 1, 2 or 3 (1 when not given); a circuit has 1 |
| `laps` | a circuit's lap counts | `short` (2, 6 and 12) or `long` (4, 8 and 16, the default), the CD's two sets; a stage does not read it |
| `road`, `edge` | its road and what lies beside it (`road` changes no grip today: see below) | `asphalt` or `dirt`; `grass`, `gravel`, `sand`, `snow`, `dirt` or `water` |
| `traits_from` | the CD's track it races as | optional; `city`, `coastal` or `alpine`, any other word refused (`PIECE.TRAITS_FROM`): traffic and police in a head-to-head, that track's verges stage by stage (Alpine's third is dirt) and City's third stage's half-side models. Without it the track has no traffic. A circuit takes no `traits_from` |
| `looks_like` | the CD track it looks like | optional; `al`, `cl` or `cy` on a stage track, `tr1` to `tr7` on a circuit, any other word refused (`PIECE.LOOKS_LIKE`): the game picks the light effects' light, the lamps and the built-in sky as for that track, stage by stage. Looks only: not part of the print. A whole clone's card has it |
| `traffic`, `police` | traffic cars, and the police car, in a head-to-head | optional; `yes` or `no`, any other word refused (`PIECE.KEYS`). On a circuit they count in Restomod only, and not in a race over the network; the traffic drives round the lap, and the police are patrols spread round it, as with the Pursuit setting: two of them, five with Pursuit on (none in a race of eight). Records of a race with them are kept apart, noted as Pursuit. Not given: none, or what `traits_from` gives. A circuit imported from NFS II or NFS III gets `traffic=yes` and `police=yes`; write `no` to turn one off (a re-import with `--force` keeps what the card says; in a Studio project made by Import these are lines of its `project.ini`) |
| `police_car` | the added police cars this track's police look like | optional; the ids of 1 to 4 car pieces, after commas (`police_car=my-cop,other-cop`), anything else refused (`PIECE.KEYS`). In Restomod, with the game's *Police car* setting at Default, each police car of the race takes one of those that are installed and `police=yes`, shared out by the race; none installed: the original. Looks only: size and driving stay the original's. In Studio: **Gameplay > Police cars** |
| `ground` | how the ground beside the road behaves | optional; `verge`, `dirt`, `sand` or `grass` (`PIECE.KEYS`). Not given: what `edge` or `traits_from` gives |
| `sound_gravel`, `sound_water`, `rally_dust` | the sound of gravel and of water, and the dust of a rally track | optional; `yes` or `no` (`PIECE.KEYS`). Not given: what `edge` gives |
| `start` | where a stage's grid stands: the road point of its front row | optional; 32 (the CD's, when not given) to 2000 (`PIECE.KEYS`). A circuit takes none. The times of the splits are cut from there on. In a reversed race `start` and `run_off` count along the road as it is then raced, so they cover another stretch |
| `run_off` | the road left after a stage's finish, in points | optional; 60 to 2000, 181 (the CD's) when not given (`PIECE.KEYS`). A circuit takes none. Every stage must keep road between `start` and the finish |
| `splits` | where the four split times before the finish fall | optional; four rising percentages from 1 to 99 of what is raced (of the lap on a circuit), as `20,40,60,80`, which is what you get without it (`PIECE.KEYS`) |
| `length` | the length its page shows, as written (`14.2 km`) | optional, up to 16 bytes |
| `times` | the times of day it takes | optional; some of `dawn`, `day`, `dusk`, `night`, each once |
| `showcase_tint` | the tone of its page's background: the CD's sepia pages turned to this colour, each shade keeping its brightness | optional; `#RRGGBB` (hex digits, either case, nothing else); without it the page is sepia. `tnfs-studio mod pack` and the game refuse a value that is not `#RRGGBB` (`PIECE.TINT`) |
| `author`, `description` | the maker's name and what the track is, shown on its page | optional; up to 48 and 400 characters of text, one line |
| `licence` | the mod's licence, for sharing it | optional; up to 32 characters of printable ASCII. The catalogue takes `CC0-1.0`, `CC-BY-4.0`, `CC-BY-SA-4.0`, `GPL-3.0-or-later` and `LicenseRef-third-party` (somebody else's content that came with no licence) |
| `card_name` | whether the game draws the track's name over its `card.png` | optional; `on` (the default) or `off`, for a card that shows its own name |

`road=` does not change the grip: the game has one road surface, so `dirt` drives like `asphalt`. Today the key only enters the track's print (changing it starts the track's records anew); grip by zone is to come with the track editor.

A circuit's `.TRI` is a closed ring: its `circuit_segments` equals its segment count, a power of two, and the road ends where it began (`PIECE.RING` otherwise). The grid and the start line are its first node. In Control Central a circuit's card says its laps, and its page has a Laps row: the CD's three counts of its set, or in Restomod a count of your own (1 to 99). Where the way round (Reverse) is offered, its page has a Reverse row too: the race runs the ring backwards and keeps records of its own.

**What the keys do.** `edge` sets the ground beside the road, the sound of gravel and of water and the dust of sand. `ground`, `sound_gravel`, `sound_water` and `rally_dust` change one of those alone, over `edge` and `traits_from`; `traffic` and `police` likewise change one of the two that `traits_from` gives together. `times`: without it a track offers the day alone; with several, its page shows a *Time of day* row that steps through the hours it lists.

**Pictures and its page.** `card.png` (exactly 208 x 127, the track's card on Control Central; any other size refuses the piece at install and in `validate`) is fitted to Control Central's palette, and the game draws the track's `name` over it unless `card_name=off`; without one the game draws a flat dark card. The track's own page shows the card, the `name`, `author`, `length`, `description` and the tone of `showcase_tint`, and an added track has its own Best Times page.

**The sky: `<STEM><n>INFO`.** One text file for each stage, the horizon and the light of its times of day: CR LF lines, the values one to a line, lines that begin with `#` and blank lines skipped (a comment before each value, as the CD's files have). In this order: the horizon's vertical offset, z offset, height and radius, each near then far (decimals, `48` or `0.25`); the sky's top colour, then its bottom colour (`r g b`, each 0 to 31); the ring type (`1` a 3D sky ring, `0` a flat horizon bitmap, `2` an added track's own panorama: a ring whose second half turn is the first mirrored, with this file's ring offset and height at every time of day), the ring's y offset and its height; then three groups of five numbers, the tint of the three times of day the game numbers 0, 1 and 2 (red, green, blue, saturation and brightness), and a last flag, `1` to turn the ring on. A file with fewer values than that is read short, with the last line standing for the rest: keep all of them. The game reads this file for a time of day other than 1. An added track races at time 1 (midday), and there the file counts once you have edited it, that is, once its values differ from the INFO of the track named by `looks_like=`, or from the template's for a track without it (a changed comment alone does not count); unedited, the sky is the one it always had. With `looks_like=` only the values you changed are applied, over that track's own midday sky (the CD's files do not hold it); a track without it takes the whole file. [game/race/track_info.h](../game/race/track_info.h) is the reference. `--template` copies the template track's INFO, `--generic` writes the one the port's template comes with.

### A track from your Need for Speed III disc

In Studio, Import... in My projects has a Need for Speed tracks tab (choose your disc's folder in Settings first): tick tracks, choose the CD track that gives their ground and roadside, and Import. Each becomes an imported project (its road cannot be edited). The same from a terminal:

    tnfs-studio nfs3 track DISC TRKnnn DIR [--donor SLOT] [--id ID] [--name NAME] --data original

DISC is your own disc (the folder that holds `GAMEDATA`, or its `.iso`), only read, and `TRKnnn` a folder of its `GAMEDATA/TRACKS`. DIR becomes a Studio project, the same as an import in the window: `project.ini`, and `piece/`, a circuit piece the game drives as it is. Put DIR in your workspace's `tracks` folder and My projects lists it; the same holds for the two commands below. The piece has that track's road: its bends, climbs and banking. The ground beside the road has the disc's shape (its banks and cliffs), heights and pictures, the road has the disc's lane lines painted on it, and the disc's objects stand beside it, chosen and placed as for a Need for Speed II track below. The sky is the disc's own: the colours of the track's `.HRZ`, the clouds of its `SKY.FSH` and the far hills of its `.QFS`, drawn into one horizon picture (a disc without them keeps the sky of `--donor`, a track of your CD, default `AL1`, which also gives the light of each time of day); the track is named as the disc names it (`NFS III Hometown`); a piece with the disc's ground draws no walls (they still stop the car). The speeds the computer's cars drive at are set from the bends, as the CD's tracks set theirs.

### A track from your High Stakes disc (first steps)

In Studio, choose the High Stakes disc as your Need for Speed III folder in Settings (the folder that holds `DATA`): the same Need for Speed tracks tab lists its tracks. From a terminal:

    tnfs-studio nfs3 track DISC NAME DIR [--donor SLOT] [--id ID] [--name NAME] --data original

`NAME` is a folder of the disc's `DATA/TRACKS`, such as `PARK`. DIR becomes a Studio project whose `piece/` has the track's road, the heights of the land around it, the disc's ground pictures, the lines painted on its road, its upright scenery (trees, house fronts, walls) its solid objects (trunks, signs), and the cliffs and banks that rise beside the road, as they stand (the road's walls stand at their foot). Where pillars stand on a median in the middle of the road (Empire City's), the strip they stand on is solid: a car runs into it as into a wall and the computer's drivers go round it; a track imported before has to be imported again for that. The disc's animated objects are not read yet.

### A track from your Need for Speed II SE disc

In Studio, the same Need for Speed tracks tab lists the tracks of the disc chosen as NFS2 SE in Settings; those that cannot be imported are shaded. From a terminal:

    tnfs-studio nfs2 track DISC TRnn DIR [--donor SLOT] [--id ID] [--name NAME] --data original

DISC is your own disc (the folder that holds `GAMEDATA`, or its `.iso`), only read, and `TRnn` a track of its `GAMEDATA/TRACKS/SE`. DIR becomes a Studio project whose `piece/` has that road: its bends, climbs, banking and width; the height of the land beside the road is the disc's own, from the track's `.TRK`, and so are the ground's textures and the sky's horizon, from `GAMEDATA/TRACKS/PC` (the 24 textures most used, the rest taking the nearest in colour; a disc without them keeps `--donor`'s ground and sky). Where the disc's ground ends, the land goes on as at its edge. The disc's objects stand beside the road: an upright flat one as a flat picture at its own angle, like the game's own trees; a tree the disc builds from upright planes round its trunk as one flat picture facing the road, one for the trees of a kind and near in height; the rest as 3D models, the largest first. The flat pictures are chosen before the models, and only as many of each as the track's art file holds. An object that would stand on the road is left out (a tree only when its trunk would), and one that passes high over it stays. The light of each time of day is `--donor`'s; a piece with the disc's ground draws no walls (they still stop the car). Ramps steeper than the game takes are eased, their height spread over the road around them, and the command says so. A track that goes over itself (three of the disc's) is imported with a warning: the ground where it crosses may look or drive wrong. A wall further than 30 m from the centre comes in at 30 m.

### Art for a generic track

`tnfs-studio fam build SPEC --out FILE.FAM [--force]` makes a track's art file from PNG pictures. SPEC is a text file, one picture per line in the order the file takes them; paths are relative to the SPEC's folder; `#` starts a comment:

    terrain 0 letters=A road.png        terrain texture 0 (0, 1, 2 ... in order, one per line)
    terrain 2 letters=AC rock.png       only the letters A and C of the bank (a bank costs 143 KB a letter set)
    scenery trees.png                   a scenery texture (optional, in order)
    horizon sky.png                     the horizon: exactly one line

`track new --generic ART.FAM` takes a file with at least 11 terrain banks and refuses one with fewer, or one whose bank 10 has no letter C. The template's slots: bank 0 is the road (slot 0), 1 the shoulder (slot 3), 2 the verge (slot 6) and 3 the grass (slot 9), each through its letter A alone; banks 4 to 9 are fillers; bank 10, letter C, is the fence (slot 32). A fence's picture is the slot 32 + n, n the fence byte's low five bits: the editor's «Fence picture» Planks, Rail and Parapet are 32, 35 and 38, letter C of banks 10, 11 and 12, and its Build refuses an art without the one the road asks (the Studio's generic art has all three). A fence bank is written `terrain N letters=C fence PICTURE.png`: it holds the CD's two fence sizes (64x64 and 80x40) instead of the eight terrain ones, and a pixel with alpha under 128 is see-through. The same file goes in as the day art of the piece (`ETRACKFM` and `GTRACKFM`).

## Try your piece

A track or a car piece runs only in Restomod. Stock and Restored load no mods at all, so a piece installed for them is silently unused. Three things make it run, in the player's folder (the `--user` folder while you test):

* `port.cfg`: `profile=restomod`
* `restomod.cfg`: `edition=<id>`, the edition in use
* `editions/<id>.ini`: `name=...`, and the piece's id in `tracks=` (a track) or `cars=` (a car). **An edition needs at least one car and one track that are there**, or it is not used and the standard edition is: a track piece goes beside a car (a game car such as `supra`, or your own), a car piece beside a track (a game track such as `rusty`, or your own).

Copy-paste, from the repository root with the CD's data in `original/` (in a source tree the programs are `build/release/tnfs` and `build/release/tnfs-studio`; `car new` reads the port's `data/` there, `--port-data DIR` elsewhere). `MYUSER` is a scratch folder for the test, a track and a car:

    printf 'section 24\nsection 40 turn=90 grade=3 bank=3\nsection 30 turn=-90 grade=-3 bank=-3\nsection 30 bank=0 grade=0\n' > loop.trk
    tnfs-studio track new loop.trk --template AL1 --piece --id novato-loop --stem NOVATO --name "Novato Loop" --author "Your name" --out build/piece --data original
    tnfs-studio car new --template viper --id my-car --stem MYCAR --out build/car --name "My Car" --author "Your name"
    tnfs-studio mod pack build/piece novato-loop.zip
    tnfs-studio mod pack build/car my-car.zip
    tnfs --user MYUSER --install novato-loop.zip
    tnfs --user MYUSER --install my-car.zip
    printf 'profile=restomod\n' > MYUSER/port.cfg
    printf 'edition=novato\n' > MYUSER/restomod.cfg
    mkdir -p MYUSER/editions
    printf 'name=Novato\ncars=my-car\ntracks=novato-loop\n' > MYUSER/editions/novato.ini
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy tnfs --user MYUSER --data original --drive novato-loop --car my-car --racers 1 --screenshot novato.ppm

The two `--install` lines say `installed novato-loop 0.1` and `installed my-car 0.1`. The last command races the car on the track with no window or sound and writes the first frame to `novato.ppm` (a PPM picture; most viewers and converters open it). `MYUSER/logs/spirited-drive.log` says what the game loaded:

    mods: in effect: my-car, novato-loop
    car piece: my-car is car 16
    track piece: novato-loop is track 16

`--drive` takes the piece's `id` (`novato-loop`, not its stem; `--drive NOVATO1` says `--drive: no track NOVATO1`) and `--car` a car's `id`. To look at a track alone, `tnfs --user MYUSER --data original --track NOVATO1 --node 120 --screenshot v.ppm` works for a piece made with `--template`: the track's race is its stem and 1, and the viewer wants the night, mirror and rally art that template's files bring. A piece made with `--generic` has none of it: use `--drive`.

When it does not run: `--drive` for a piece that is not loaded stops with `--drive: no track novato-loop` (or `no car my-car`). `--track NOVATO1` stops with rc 1 and nothing on the standard output, and the reason is in `spirited-drive.log`: `edition: novato cannot be used (no car of it is there): the standard edition is` (an edition with `tracks=` and no `cars=`, or the other way round: `no track of it is there`), or the piece's folder is not in effect (Stock, or no `edition=`): the log says `mods: in effect: none`. A `--mods DIR` in Stock or Restored is not in effect either, and says so on stderr: `mods: --mods DIR is ignored: stock loads no mods (Restomod only)`.

### Records and reinstalling

The records of a piece are kept under its `id` and its **print**, a SHA-256 of what decides how it races: for a track, each stage's `.TRI`, the lines of its `track_light/<R>.txt` that change the grip (`tunnel`, a `lit` hall too, not its `gradient`; `snow 1`; `snow_map`), and `kind`, `segments`, `road`, `edge` and, when given, `traits_from` or a circuit's `laps=short`, and each of `traffic`, `police`, `ground`, `sound_gravel`, `sound_water` and `rally_dust` that is given; for a car, its `.PBS`, its `.PDN` and its computer driver's pace (`ai_level`, or the PDN's). The art, the sky (INFO), the card, `version=` and the rest of `mod.ini` are not in it. When a reinstall changes the print, the piece starts with records of its own and the old ones are kept, never deleted. A Replay.rpx ends with the prints of the added cars and the added track of its race (the 8 bytes `TNFSPRN1`, then 32 bytes for each of the 8 players and the track's); it does not play, and says why, when a piece has changed since or is not loaded.

Reinstalling: raise `version=` in `mod.ini` before each `--install`, so that `updated novato-loop 0.1 -> 0.2` tells which one is in. With the same version the install replaces the folder all the same (the old one goes to `mods_backup/`) and says `reinstalled novato-loop 0.1 (same version)`, and, if its files changed, `its files changed but its version did not: raise version= in mod.ini`.

## Adding a car (development)

In Restomod a mod can add a car beside the twelve of the original game: a folder whose `mod.ini` says `type=car`. Stock and Restored never load one. It is picked on Control Central when the edition in use lists it (Editions, above: the arrows step through the edition's cars, the player's and the head to head rival's), shown in its own gallery, and raced from the menus or the command line.

    mycar/mod.ini
    mycar/SIMDATA/CARFAMS/MYCAR.CFM        the 3D model and its textures
    mycar/SIMDATA/CARFAMS/MYCAR.PDN        its performance data
    mycar/SIMDATA/CARSPECS/MYCAR.PBS       its specs
    mycar/card.png                         its card on Control Central (required)
    mycar/rival.png, mycar/gallery.png     its rival card and gallery picture (optional)
    mycar/skins/<name>/...                 its skins (optional, see Pictures, skins and paints)
    mycar/car_masks/MYCAR/...              its car masks (optional, see Car masks)

    tnfs --mods mycar --drive TR1 --car my-car

`mod.ini`:

| Key | What | Rule |
|-----|------|------|
| `id`, `name`, `version` | as every mod's | `id` is what `--car` takes |
| `author`, `description` | the maker's name and what the car is, shown in its gallery | optional; up to 48 and 400 characters of text, one line; `tnfs-studio car new --author --description` writes them |
| `licence` | the mod's licence, for sharing it | optional; as a track's |
| `type` | `car` | required for a car |
| `stem` | the name its three files go by (`MYCAR` above) | 1 to 8 of `A-Z 0-9`; not the stem of a car, traffic or police car of the CD, nor `M` and one (the CD's smaller rival models) |
| `short_name` | what the results show | up to 8 characters of printable ASCII; the stem when not given |
| `year`, `power`, `weight` | the figures its gallery shows (`1992`, `400 hp`, `1500 kg`): `year` as written in General, `power` and `weight` read as numbers for Mechanical, in the player's units (see The gallery) | optional, up to 16 bytes each |
| `make`, `model`, `country` | the car's make, model and country, as written (`Porsche`, `911 Carrera`, `Germany`) | optional, up to 32 bytes each; `make` and `country` are shown in the gallery's General box, `model` is read and kept, not shown yet |
| `pipes` | where its exhaust vapour leaves (*Exhaust pipes*) | optional; 1 to 4 `x,y,z` joined by `;` |
| `paints` | its gallery's Color choices: `Name:rrggbb,Name:rrggbb` | optional; up to 16, a name of 1 to 24 printable ASCII characters without `:` or `,`, six hex digits, no two names alike in any case |
| `sound_from` | the original car whose engine it plays | required: `supra`, `diablo`, `911`, `zr1`, `512tr`, `viper`, `nsx`, `rx7` or `warrior` (the Warrior's, which is the traffic car's, sound bank, `traffc.bnk`; only `sound_from` takes it, `dash_from` stays one of the eight; a mod that says `traffic`, the word before 0.14.2, still loads, and Studio writes `warrior`) |
| `ai_level` | how fast a computer driver takes it: `slow`, `medium`, `fast` or `top` | optional; without it the pace comes from the car's own PDN (its top gear's limit), kept between `slow` and `top` |
| `card_name` | whether the game draws the car's name over `card.png` and `rival.png` | optional; `on` (the default) or `off`, for pictures that show their own name |
| `category` | the car's category, shown in its showcase page's General box as written | optional; up to 16 characters (e.g. `B`) |
| `photos` | the big pictures of the car's showcase page, in order (the first when the page opens; arrows inside the picture when there are several) | optional; up to 8 names of PNG files in the piece's root, comma separated: `a-z 0-9 - _ .`, ending `.png`, up to 24 characters, none of `card.png`, `rival.png`, `gallery.png`, `preview.png`, `car_envmap.png`; each from 100x60 to 1280x960 (the game crops it to fill its tile: 450x254, twice the tile's 225x127, is a good size) |
| `photo_small` | the picture of the page's small tile, shown only when the game cannot draw that tile's RECORDS flag (*The gallery*) | optional; one such name (278x216 is twice the tile's 139x108) |
| `dash_from` | the original car whose cockpit it shows | optional, the same words; also the colour of the needle and, with `zr1`, the digital speed, when the car brings its own cockpit (below). Without it and without a cockpit of its own the car has no cockpit view, and the view key and the race's start go to the first view behind the car |
| `speed_digits` | `X,Y,STEP`: the speed in figures on the car's own cockpit, instead of a speedometer needle: the top left of the hundreds' figure on the 640 x 480 dashboard and how far each next one stands to the right (at most 64). The cockpit's bank brings the pictures `num0`..`num9` and `numb` (blank) | optional. `tnfs-studio nfs3 dash` writes it, with our own figures, for the digital dashboards it knows (MERC, MCF1, MCLK) |
| `rpm_bar` | `X,Y`: the rev counter as a bar on the car's own cockpit, instead of its needle: the bar's top left on the 640 x 480 dashboard. The cockpit's bank brings it in three pictures of one size: `rpmd` (at rest), `rpml` (all of it lit) and `rpmr` (all of it in the red) | optional |
| `abs`, `traction` | whether the car has ABS and traction control: `yes` or `no` each | optional; without one the car has what its PBS says (the words at 0x334 and 0x338, positive = has it). The game applies it in memory when the car loads, the PBS file is never changed; the Options and Car Setup menus offer the assist only where the car has it (`n/a` otherwise) and the race gives it only then. Any other value is refused by `tnfs-studio validate`; `car new` writes both, taken from the car it is made from |
| `police` | a police car: the police leave the player who drives it alone | optional; `yes` or `no` (the default). The radar detector still blinks near a patrol. With `yes` and no police lamp marked in its masks (see Car masks), `tnfs-studio validate`, `mod pack` and `car masks` warn (`PIECE.POLICE_LAMPS`); nothing is refused |
| `radar_detector` | where the car's radar detector sits on its dashboard: `X,Y`, the centre of its lights on the 640 x 480 picture (a small box is drawn behind them, over the windshield too), `off` to show no lights on the dash, or `visor` for a dashboard with no room for them: no lights on the dash, and the outside view's radar panel is shown under the scoreboard in the dash view, whatever EXTRAS' Radar says | optional; without it, the dashboard's own place. Studio places it on the dash picture: Preview, Dash. |

**Its own engine** (optional). Two WAV files beside `mod.ini` replace the sound of `sound_from`'s engine: `engine.wav`, the engine under load, and `engine_off.wav`, the engine off the throttle. Without `engine_off.wav`, `engine.wav` plays for both; `engine_off.wav` alone is refused. Each is a loop (its end runs into its start) recorded at mid revs: the game pitches it up and down with the revs. PCM WAV, 8 or 16 bits, mono or stereo, 8000 to 48000 Hz, 0.05 to 10 seconds. When the car is your rival, its `engine.wav` plays. `sound_from` is still required: the other sounds (horn, crashes, and the gear change unless you bring your own) stay that car's. In Studio, the Sound step chooses the two files and Listen plays the result. To hear it without racing: `tnfs --engine-sound WORD --engine-own DIR --wav OUT.wav`, with `DIR` the piece's folder.

**Its own gear change** (optional): `shift.wav` beside `mod.ini` replaces the click of a gear change, which you hear from the driver's seat. It is played once; the same WAV formats and lengths as the engine's. In Studio, the Sound step chooses this file too.

`ai_from` is gone: a car with it is refused, with a line saying to use `ai_level` instead. An added car's brake lamps are always the standard red, whatever its `sound_from`.

The car is checked before it may race, with the same checks `tnfs-studio` uses: the three files are there (in any case), each passes the original executable's limits, and the specs can run a race (the PBS checksum, a power above 0, `unknown_320` and `force_scale` not 0, and 1 to 58 torque points). One line in `spirited-drive.log` says what happened to each car piece: `car piece: my-car is car 16`, or `car piece: my-car refused: <why>`. A refused car, or one asked for in Stock or Restored, stops `--drive` with `--drive: no car my-car`; nothing else changes.

The original game has a few habits that belong to one car only (one car's throttle and gear changes, two cars' tyre frames); an added car has none of them and drives as its PBS says.

Several cars can be added, up to 64, one folder each, in the mods in effect (`--mods`, then Restomod's list). Two folders with the same `id` or `stem`: the first one counts and the other is refused. A car's number (16 and up) holds for that run only; changing the list keeps the number of every car that stays.

**Records and replays.** A race with an added car never writes to the original game's files: `race_records.dat`, `config.dat` and `Replay.rpl` stay as they were. Its records go to `race_records_cars2.dat`, the records by car, with a table per car named by its `id` and its print (*Records and reinstalling*), so each added car keeps its own best times; uninstalling or turning off the car never deletes them. A car that changed how it drives starts new tables and keeps the old ones. Its replay is kept as `Replay.rpx` (the original's blocks, then a last one naming each added car by its `id` and a fingerprint of its PBS, its PDN and its computer driver's pace), and plays back with `tnfs --mods mycar --replay Replay.rpx`. It does not play, and says why, when the car's mod is not loaded (`replay: needs the mod my-car`) or when its PBS, its PDN or its `ai_level` changed since the race (`replay: the mod my-car has changed since this replay was made, or the game's rules for added cars have`): a replay re-runs the race from the players' inputs, so different physics or a different computer driver would drive a different race. A replay kept before a version of the game that changed how added cars drive is refused the same way. Changing the CFM or the masks keeps the replay. The replay keeps the skin and colour the car wore, and plays them back whatever is picked now. In the menus (Restomod, outside a link game) the Load/Save list shows `.RPX` replays beside the original's: a row that cannot play says why (`RACE1 - needs my-car`, `RACE1 - my-car changed`) and is not loaded, and the save box keeps a race with an added car as `<name>.RPX`.

### Pictures, skins and paints

The game never scales a picture: each is a PNG of its exact size, named in lower case as below.

| File | Size | What |
|------|------|------|
| `card.png` | 309 x 166 | the car's card on Control Central. Required: a piece without it is refused (`PIECE.CARD`) |
| `rival.png` | 284 x 117 | the head to head rival's card; the middle 284 x 117 of `card.png` when there is none |
| `gallery.png` | 320 x 200 | the gallery's big photo when `photos=` names none; `card.png` when there is none |

The cards are fitted to Control Central's palette by nearest colour, the gallery's picture to the gallery's own. The game draws the car's `name` over `card.png` and `rival.png` as the original cards carry theirs: in its own red letters with a black shadow, from the left edge, along the bottom (a name too long for the card ends in "..."). It is drawn as the card is shown, never written into the picture. For a picture that already shows its name, put `card_name=off` in `mod.ini` (`on` is the default). `tnfs-studio car card DIR --generic` makes a plain `card.png` (a plain ground; the game draws the name on it); a piece made before the pictures came has no card and stops loading until it has one (`car piece: my-car refused: ...`, `PIECE.CARD`): run that command on it.

**The gallery.** A click on the added car's card opens its gallery, laid out as the CD's Car Showcase pages: Gallery is the big photo (`photos=`; with several, arrows inside it, Left and Right or a click on its sides go round them, and after the last comes the first), the small tile is RECORDS (the chequered flag of the CD's winner screen; only when the flag cannot be read does the tile show `photo_small=` instead), General the figures (Make, Year, Country, Category: a figure that is not given is a dash), Mechanical the power, the weight and their ratio, and History the text. The big photo falls back to `gallery.png` and then `card.png`, the small one, when it shows a picture, to `card.png`, and a tile with no picture at all shows a placeholder in the page's tone; the game crops each to fill its tile (225x127 and 139x108, so 450x254 and 278x216 are good sizes). History is `description=`, then a blank line and "vX - by Author" (either alone when the other is missing; no heading line: the name is at the top of the page); it is drawn in the main face at 3/4 and scrolls by itself, a pixel row at a time (3 s at the top, then smoothly, 3 s at the end), stops while the pointer or the keys are on it, and the mouse wheel moves it. Mechanical follows the player's speed units (Options, page 2): with km/h the weight is in kg and the ratio in kg/hp, with mph in lb and lb/hp, converted from what `weight=` says (1 kg = 2.20462 lb); the power is always in hp. `weight=` and `power=` are free text read as a number and a unit: `1210 kg`, `2668 lb`, `1,210`, a bare number meaning kg for the weight and hp for the power; the power's unit may also be `PS`, `CV` or `kW` (converted to hp). Weight is rounded to a whole number and the ratio to one decimal; a figure that cannot be read (`about 1200 kg`, `231 hp @ 6000 rpm`) is shown as written and the ratio is a dash. RECORDS (Enter or a click on the flag; on the CD's eight pages it is the second face of the Video tile, below) opens a screen of its own titled "Best Times": the car's own page background (the page's picture and tone; on the CD's eight pages the page's sepia in the car's tone), with the fade to black going in and coming back with DONE. It lists every track the player has, ten to a page, in three columns, TRACK, BEST TIME and TOP SPEED: BEST TIME is the car's best lap on a circuit (where it has none kept, as with the records made before laps were kept, the best total of its longest race; either says what it is beside the time in small letters, "1 LAP" or "12 LAPS") and the total of the whole course on a stage, TOP SPEED the greatest of the same records, counting only the normal layout without cheats (weather and hour do not matter: the best of all of them). A track with no record of the car shows "--". A small note under the table says so. Left and Right, or a click on the page indicator's arrows (the one the Graphics and Controls pages have, centred and level with DONE; with one page it shows "1/1" alone), turn the pages; Enter, Escape, DONE or the back button close it. The column heads are red, flat; on a reddish page (the page's colour behind them within 15 degrees of red and 50% saturated) they carry a dark shadow as the track names do.

The tile at the top left is SETUP: Enter, Space or a click opens a panel (the CD's stone, opening as its lists do, with their sound) with the rows Color, Skin (when the car has skins), Transmission, ABS and Traction; Up and Down choose a row, Left and Right (or a click on its arrows) change it, the panel is a modal: Escape or a click outside closes it (with the shutter and its sound). Color and Skin show a small preview box; Transmission, ABS and Traction control are the Options screen's own settings, with its words, changed by Enter or a click on the row and kept at once; a car with no ABS or traction control shows n/a. The same SETUP tile and panel are on the CD's eight showcase pages (there Color is the car's livery choices). On the CD's eight pages the Video tile has two faces, VIDEO and RECORDS: a page opens on VIDEO exactly as the original's; Right on it (Left on RECORDS) or a click on the arrow at the tile's edge slides to the other face, the label changes with it, and Enter or a click opens what shows, the video as always or the records. Once a page, about 0.7 seconds after it opens, the picture slides aside to show a few pixels of RECORDS for about a second and comes back; a small right arrow shows in VIDEO whenever the tile is lit. The page's sepia background is tinted with the hue of the car's first `paints=` colour, always as a dark, muted tone (the RECORDS page's background is limited further, to the brightness and saturation of the original 512TR page: a mean brightness of 58% and a saturation of at most 80%) (a strong paint such as a bright red gives a dark red, never a saturated one; fixed, whatever the panel picks); without paints it stays sepia. A tile lit by the pointer or the keys sounds as the CD's pages do.

Leaving the gallery (Done, Escape, or Previous and Next to another car) keeps the pair in `restomod.cfg` (`look.my-car=stripes,Blue`, docs/settings.md) and the next race wears it.

The labels of the General and Mechanical tiles are drawn in the menus' small face, which has no comma, no long dash and no accents; the figures, History and the panel use the main face, upright (its letters are all capitals). The mod's `name`, `short_name` and the paint names must be printable ASCII (the big face draws them as they are); a mod with anything else is refused.

**Skins.** A skin is a folder `skins/<name>/` (1 to 16 of `a-z 0-9 -`; up to 15 skins) holding textures to lay over the CFM's: `<tex>.png` over the high-detail bank's texture `<tex>`, `<tex>_lo.png` over the low-detail one's, each the size of the texture it replaces. An indexed PNG is taken as it is: its indexes are read as the bank's, whatever palette the file carries (so make it with the bank's, as `tnfs-studio unpack` writes it; the race's special colours `0xFA`..`0xFF` come only this way). An RGB one is fitted to the bank's palette by nearest colour, never to the special colours. Skin is "As it comes" (the CFM's own textures) or one of these folders.

**Its own cockpit** (optional). Four files, all of them or none: `SIMDATA/DASH/<STEM>DH.FSH` and `.FMM` (the dial in mph) and `SIMDATA/GDASH/<STEM>DH.FSH` and `.FMM` (km/h). It is shown instead of `dash_from`'s. The `.FSH` is a bank with the 640 x 480 `dash` (with its ten points, all inside the picture, the first two the mirror's top left and bottom right corners, and its palette), `tach` and `sped` (their marks, then the needle's centre), `gate`, `gbak`, `smlt`, `smdk`, `bglt`, `bgdk` and the wheel `wstr` (the turned frames `wl..` and `wr..` as the game's cars have them), and `num0`..`num9` and `numb` with `dash_from=zr1`. The `.FMM` marks what of the screen is windscreen and stays inside 640 x 480. `validate` and the game refuse a piece whose cockpit is not so (`PIECE.DASH`). The night gauge light and the wide screen's picture of the dash come from `dash_masks/<STEM>/`; without it the cockpit is drawn as it is, without them.

**Paints.** Color is "Own colour" or one of `paints=`. A paint shows only where the skin has masks: `<tex>_mask.png` (and `<tex>_lo_mask.png`) in the skin's folder, as Car masks describes; the skin as it comes takes the masks in `car_masks/<STEM>/`. With no masks the Color choice is passed over. With the Car Colours switch off, and for an added car racing as a rival, the car wears its skin as it comes and its own colour.

`validate` and the game check the skins as they check the rest (`PIECE.SKIN`, `PIECE.PICTURE`): every file a texture the bank has, of its size; a mask a PNG no larger than 1024 a side; up to 256 files a skin.

**What it does not do yet:** the added cars are not in the grid of a single race or a tournament, and Best Times does not show their tables; a car brings no dash paint of its own; the original gallery's Previous and Next do not reach them.

### tnfs-studio at a glance

The words Studio uses (project, mod, point, shoulder, Deliver, Drive) are listed in `track-editor.md`, "Words Studio uses".

Every subcommand takes `--help` (`tnfs-studio track new --help`). The ones the guide uses: `unpack` and `pack` (a game file to a folder of PNG and text, and back), `validate` (a file, a folder or a zip, as the game reads it), `slot list|replace|undo` (the CD's track and car slots), `track new` (a track piece, with `--template` or `--generic`), `car new`, `car card`, `car import`, `car resize` and `car texture add` (a car piece, *Making a car with tnfs-studio*), `fam build` (a track's art file from PNG, *Art for a generic track*) and `mod pack` (a piece's zip).

### Making a car with tnfs-studio

Three commands take you from "a car based on the Viper" to a zip the game installs. The car starts as an exact copy of its template; you change it afterwards.

    tnfs-studio car new --template viper --id my-car --stem MYCAR --out mycar --name "My Car"
    tnfs-studio validate mycar
    tnfs-studio mod pack mycar my-car.zip

- `car new` takes one of the eight race cars, by its word (`viper`) or its stem on the CD (`DVIPER`), from the CD in `original` (`--data` for another folder). It writes `mod.ini` (`type=car`, the stem, and `sound_from` and `dash_from` set to the template's word; no `ai_level`, so the car is driven at its own pace), the template's CFM, PDN and PBS under the new stem, and the port's car and dash masks of the template from `data` (`--port-data` for another folder). It also writes `card.png`, the car's picture for Control Central (309 x 166): a plain ground, the game drawing the name on it; `tnfs-studio car card DIR --generic` makes it again (`--force` over an existing one). `tnfs-studio car card DIR --tnfs path/to/tnfs` takes the car's pictures from the game instead: it races the car alone, from behind, and crops the frame to `card.png` (309 x 166), `rival.png` (284 x 117) and `gallery.png` (320 x 200); `--track`, `--node` and `--time` (`day`, `dawn`, `dusk`, `night`) choose the background. It replaces the generic card freely, its own pictures only with `--force`. A stem of the CD's, a bad id, or an output folder that already holds the piece stop it before anything is written; `--force` replaces the piece's files.
- `validate` on a folder with a `mod.ini` reads the card (a card it cannot read is an error) and checks a car piece exactly as the game does before it lets the car race, plus what the race looks up in the model and the original executable's limits for the rest. On a `.zip` it makes the installation's own check first. `--port-only` turns errors into warnings, as for any file.
- `mod pack` checks the folder as `validate` does and writes the zip only if it passes: `mod.ini` first, the rest by name, nothing compressed, so the same folder always gives the same zip. A file the game does not install (a `.docx`, an `.exe`) stops it and is named; what macOS and Windows add on their own (`.DS_Store`, `Thumbs.db`) is left out. An existing zip is kept unless `--force`.

A car made this way starts as a copy of a car of the CD, so the zip of `mod pack` holds files of your CD: keep it for yourself. To share a car, use the Studio's Deliver > Zip, whose zip leaves the CD's bytes out ([what the Studio's zips hold](modding/mod-format.md#what-the-studios-zips-hold)).

A car of your own from nothing: **New > Car** in the Studio copies the empty car that ships with it (a box on wheels, `editor/art/empty_car` in the source, made by `tools/gen_empty_car.py`), which holds no byte of the CD.

To race it before packing: `tnfs --mods mycar --drive TR1 --car my-car` in Restomod.

To change the car, edit its files with `tnfs-studio unpack` and `tnfs-studio pack` (the textures as PNG, the specs and the PDN as text), then `validate` again. `pack` keeps the template's vertex, uv and polygon counts; a model of your own goes in with `car import` (Importing a model, below).

What the game asks of a car's model (the checks `validate` makes, `PIECE.*` and `CFM.*` in its output):

| What | Limit | Kind |
|------|-------|------|
| Vertices, polygons, uvs | no cap but memory (the CD's cars reach 132 vertices and 86 polygons) | soft |
| Polygons in one draw list | past 1000 the rest are drawn unsorted | soft |
| Sides of a polygon | 3 or 4 | hard |
| Textures in one mesh | 256 (one byte a polygon); every index inside its table (`PIECE.MODEL_INDEX`) | hard |
| Texture size | any, not a power of two; a side under 32768 (the CD's run from 4x1 to 334x102) | soft |
| Texture repeat | none: coordinates are clamped at the edge | hard |
| Texture format | 8-bit with a palette | hard |
| Colours | up to 250 indexes, fitted on screen to the race's palette: about 23 of the car's own for the player's car (8 for a rival), 72 shared by the cars, and the track's | soft: it loses colour, never fails |
| Polygon groups | every polygon of the high-detail mesh in `inside`, `surface`, `outside` or `convex`, or it is not drawn close up (`PIECE.MODEL_GROUPS`, a warning) | hard |
| Named parts and points | tyres (`tire1`..`tire4`, `frntires`, `rertires`), `left_turn`, `right_turn`, `inside` and `surface` (at an index under 8), the exhaust point `smok`, the four lights `lt_frnt` `rt_frnt` `lt_rear` `rt_rear` and their points `fl0` `fl1` `fr0` `fr1` `rl0` `rl1` `rr0` `rr1` (`CFM.REQUIRED_NAME`, `PIECE.MODEL_NAME`) | hard: the race hangs without them |
| Meshes | a high-detail and a low-detail one (the CD's low ones: 6 faces, 3 textures, seen from afar) | hard |
| Collision body (PDN) | its three half sizes match the model's (measured as the race does, x 512) within a tenth, or are 0 (`PIECE.BODY_SIZE`, a warning) | should match |


#### Importing a model

`car import` puts a model made in any 3D editor into a piece made with `car new`: an OBJ, its MTL and its PNG textures become the piece's CFM (both meshes and both texture banks), and the body's size goes into its PDN.

    tnfs-studio car new --template viper --id my-car --stem MYCAR --out mycar --name "My Car"
    tnfs-studio car import mycar --obj mycar.obj --scale 130
    tnfs-studio validate mycar
    tnfs --mods mycar --drive TR1 --car my-car
    tnfs-studio mod pack mycar my-car.zip

**Name the objects.** The OBJ's objects (`o` or `g`, any case; a Blender number after a dot is ignored, so `wheel_fl.001` is a second `wheel_fl`) say what they are:

| Object | What it becomes |
|--------|-----------------|
| `wheel_fl`, `wheel_fr`, `wheel_rl`, `wheel_rr` | the wheels, each exactly once. The front two turn with the steering (`left_turn`, `right_turn`); every face of a wheel shows the race's tyre frames, the whole bitmap on each face, so model a wheel as the game's cars do: one flat face on each side |
| `inside...` | polygons drawn inside the car (the seats, the dash seen through the glass) |
| `outside...` | polygons drawn last, outside the body (spoilers, mirrors) |
| anything else | the body (`surface`) |
| `smok`, `fl0` `fl1` `fr0` `fr1` `rl0` `rl1` `rr0` `rr1` | a point: an object with no face, its first vertex the place. `smok` is the exhaust |
| `lt_frnt`, `rt_frnt`, `lt_rear`, `rt_rear` | a light: its first face is the lamp's polygon |

A point or a light the OBJ does not name is made, and the import says so (`made the point smok ...`): `fl0`..`rr1` at each wheel's bottom front and back corners, `smok` at the back of the body near the ground, each light on the body's polygon nearest its corner. A wheel missing or named twice stops the import: the race hangs without both front wheels.

**Axes and size.** Export from Blender with its defaults (Y up, -Z forward): the car's front towards -Z, its right towards +X, the wheels' bottom at the ground. The importer turns that into the game's frame (it negates z). The game's units are about 130 to a metre (the Viper's body is 578 long for its 4.45 m); the CD's race cars measure 229 to 258 wide, 140 to 166 high and 539 to 601 long. `--scale` multiplies the OBJ's coordinates: `--scale 130` for a model in metres. The import prints the body's size in units. `--stretch ACROSS,UP,ALONG` multiplies them again, axis by axis; the wheels stay round (their length follows `UP`) and each keeps its place on the body. The disc imports (NFS II, III and High Stakes) stretch each car they know to its real size.

**Textures.** Each material's `map_Kd` names a PNG, found beside the MTL or below `--textures DIR`. Its colours are fitted to the template's palette (the import says how many pixels moved); a pixel with alpha under 128 becomes transparent (the race draws through it: the import marks the polygons that use that bitmap). A PNG with the bank's own palette keeps its indexes, so the race's special colours (`0xFA`..`0xFE`, docs/modding/car-model.md) come only that way. The material's first four letters name the bitmap, so the car's masks (Car masks, above) can name it too; the import removes the template's masks, which painted the template's textures. Texture coordinates are clamped at the bitmap's edge, never repeated.

**What else is made.** The polygons' flag bytes, the texture references' other words and the header's unknown words are copied from the template (the donor; `--donor` picks another of the eight race cars, by default the card's `sound_from`, so a card with `sound_from=warrior` (or the older `traffic`) needs `--donor`). The front wheels turn by the donor's angle (`--steer DEGREES` for another; the CD's turn 22 to 37). The tyre frames are the donor's. Faces of more than 4 corners are cut into triangles. Without `--low`, the far model is the same as the near one (the race draws it beyond about 6400 units: a rival far ahead; with `--raw`, the template's own far model stays instead); `--low FILE.obj` (with `--low-textures DIR`) gives one of your own, with the same names, its polygons drawn in one group. The PDN's three half sizes are measured from the model (`--keep-pdn` leaves the PDN as it was, and the import prints the sizes it would have written); the rest of the PDN stays the template's.

**Round trip.** `tnfs-studio unpack` writes a CFM's meshes as OBJ with their tables (`.tsv`) beside them; `car import --raw --obj d/c0/mesh.obj --low d/c2/mesh.obj` takes them back, everything the OBJ does not carry from the tables, so a car of the CD comes back with the same meshes and bitmaps. Raw mode retouches the template: its banks stay byte for byte (the bitmaps, their order and the tyre frames') and so do its masks, and without `--low` its far model stays as it is; an unchanged export of a car `car new` made comes back byte-identical. Edit the geometry in the OBJ (a face's row in `mesh.polygons.tsv` goes with it, in order).

**Through Blender.** Beside each `mesh.obj`, `unpack` writes `mesh.blender.obj`: the same mesh for Blender, in metres (130 units to a metre), Y up and −Z forward, every texture coordinate 0..1 of its bitmap, with `mesh.mtl`'s textures. To change a car's shape or its texture mapping:

    tnfs-studio car new --template viper --id my-car --stem MYCAR --out mycar --name "My Car"
    tnfs-studio unpack mycar/SIMDATA/CARFAMS/MYCAR.CFM d
    (Blender: File > Import > Wavefront OBJ, d/c0/mesh.blender.obj with the defaults; edit; File > Export > Wavefront OBJ, high.obj, with the defaults)
    tnfs-studio car import mycar --raw --obj high.obj --tables d/c0
    tnfs-studio validate mycar

The textures show in Blender's Material Preview (`mesh.blender.obj` has its own `mesh.blender.mtl`, for the preview only): the tyres show their first frame, `tyr1`, and a texture with the transparent key colour is shown from a copy beside the OBJ, `mesh.blender.<texture>.png`, where the key is see-through; the bank's PNGs stay as they are. Set each image's interpolation to Closest to see its texels. Move vertices and texture coordinates freely, and change a face's material to another of the car's (`t<number>_...`); Blender may write the faces in another order, which does not matter. Do not add, delete, split or flip faces or vertices, and leave the triangulate option off: the parts, groups, lights and points name vertices and polygons by their place, so the import refuses another count, a face on vertices that are no face of the car, and a flipped face (flip it back), pointing to the import without `--raw` for a new shape. Everything the OBJ does not carry comes from `d/c0`'s tables, and `d/c0/mesh.obj` must stay as `unpack` wrote it: each texture coordinate goes back on its own row there, so an unchanged mesh comes back the same. `--low low.obj --low-tables d/c2` does the far model the same way; without `--low` the car's far model, its bitmaps and its `_lo_mask.png` masks stay as they are. The body's half sizes are measured again as for any import; `--keep-pdn` keeps the PDN's.

**Overwriting.** The import replaces the piece's CFM only while it is the one `car new` copied; once you have imported, `--force` replaces it again. Everything is read and made before anything is written, so a refused import leaves the piece as it was.

## The mask tools

The masks are painted in PSDs and read back by scripts in `tools/`. The Python ones need Pillow; the `from_psd` ones also `psd-tools` (`pip install psd-tools`). The two programs are built with the game (`track_mask_draft`, `track_lamp_marks`).

**`track_mask_draft <data dir> <output dir> [track ...]`**: `<data dir>` holds the game's `SIMDATA/ETRACKFM/<TRACK>_001.FAM` (the midday art). For each track named (all sixteen when none is) it writes, in `<output dir>/<TRACK>/`, `slot_<NN>.rgb.png` for every road and shoulder texture (NN the slot, variant 0) and `scenery_<NN>.rgb.png` for every board (signs, posts, panels), in the track's own colours, a transparent texel transparent. **These files hold the game's pixels: keep them out of any repository.** A track whose art cannot be read is reported and skipped, and the exit code is 1.

**`tools/track_mask_psd.py <drafts dir> <output dir> [--png <dir>] [--all]`** turns those drafts into one PSD per texture, `<output dir>/<TRACK>/<name>.psd`, at the texture's size: a locked `texture` layer, an empty **`mask`** layer at 50% (yours: paint what is reflective in any colour but black; yellow `255, 255, 0` is a lamp, green `0, 255, 0` a lit area), and a hidden `draft` layer with a first guess (`tools/track_mask_auto.py`: the cat's eyes of a road, the letters of a green sign, the symbol and border of a sign, the stripe of a post) to copy into `mask` or touch up. The game never reads `draft`. By default a track with a list of candidates gets PSDs only for the textures worth painting, `--all` writes every texture. `--png <dir>` also writes each guess as `<dir>/<TRACK>/<name>.png`, white reflective and black not, which is the format the game reads: drop them in a mod's `track_masks/` to try the guesses without painting.

**`tools/track_mask_from_psd.py <dir of TRACK/<name>.psd> [<output dir>]`** reads each `mask` layer into `<output dir>/<TRACK>/<name>.png` (default: `data/track_masks` next to `tools/`; give your mod's `track_masks/` instead). A texel is reflective when it is opaque enough (alpha 128 or more) and not black (brightest channel 64 or more); a yellow texel (red and green 192 or more, blue 64 or less) is a lamp instead and a green one (green 192 or more, red and blue 64 or less) a lit area; the layer's own opacity does not matter. A mask with no lamp or lit area is a grey PNG, 255 reflective, 0 not; with them it is RGBA, white reflective, yellow `255, 255, 0` the lamps, green `0, 255, 0` the lit areas, transparent the rest.

**`tools/track_lamp_psd.py <textures dir> <masks dir> <output dir> TRACK/slot_NN ...`** makes the PSD of a mask that already exists only as a PNG (the lamp masks `tools/track_lamp_marks` drew): the texture from `tools/track_mask_draft`'s output under a `mask` layer holding the PNG's yellow, green and white, so it can be edited as the others; `tools/track_mask_from_psd.py` reads it back into the same PNG.

**`tools/dash_mask_psd.py <dump dir> <output dir>`** writes the dash PSDs. The dump is made by the game: run a night race in the car's cockpit with `TNFS_DASH_DUMP=<dump dir>`; it writes, once per dash, `<STEM>.ppm` (the dash without the wheel), `<STEM>.mask.png` (a draft of the two gauge ellipses as dials) and the steering frames the dash is rebuilt from. `<output dir>/<CAR>/dash.psd` has the layers `dash` (locked), `volante` (the straight-ahead wheel, hidden, a guide), `nunca visible` (what no steering pose shows: paint there does nothing) and the empty `mask` at 50%. **An existing file is never touched**: a new draft goes beside it as `dash_draft.psd`, `dash_draft_2.psd`, and so on. After a new dump, `--update <dump dir> <PSD dir> <output dir>` rewrites only the `dash`, `volante` and `nunca visible` layers of the PSDs you painted and copies every other layer (`mask`, `color`, `limpia`) byte for byte, into the output dir, which must not be your PSD dir.

**`tools/dash_mask_from_psd.py <dir of CAR/dash.psd> [<output dir>]`** reads the `mask` layer into `dash_mask.png` (colours in the Dash masks table above; a pixel with alpha under 128 or black is not marked, yellow, white or light grey is lit, blue is the dash's art, green a dial, red a wiper blade the dash draws, cyan the nose seen through the windscreen) and, if the PSD has a **`color`** layer, `dash_color.png` too (a PSD without one gets none, and an old `dash_color.png` there is deleted). A layer named `limpia` (or `wipers`) holds the wiper blades: whatever is painted on it, in any colour but black, is a blade.

**`tools/masks_status.py [--art DIR] [--data DIR] [--todo]`** prints one row per original car: its PSD textures, its mask PNGs, and what is left (`no mask: <tex>`, `stale: <tex>` when a PSD is newer than its PNG, and for the eight cars you drive `no dash PSD`, `dash mask`, `dash colour`). It reads the PSD folder (default `~/workspace/bytes-n-rust/art/tnfs-masks`) and `data/`, writes nothing, and ends with `done N of M cars`. A PNG copied or checked out after its PSD never shows as stale: the check is by file times.

## Settings and launchers

Every key of `port.cfg` and the three mode files, its default, range, menu and `TNFS_*` variable is in [settings.md](settings.md); copy nothing from there into a mod, point to it. The development variables (`TNFS_START_NODE`, `TNFS_FRAMES`, `TNFS_SHOTS`, `TNFS_VIEW`...) drive headless runs, with `SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy`, `timeout -k` and a scratch `--user` folder so the player's files stay out.

*Colour palettes (.aco files, as used for the paint colours) are not in the repository; only their use is described where a tool takes them.*

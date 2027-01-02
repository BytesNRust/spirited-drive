# Track editor (phase 1a)

`tnfs-track-editor` is a separate program for making a track's centre line. It links the core and SDL, never the game's code. It works on
the source of a track (a project folder), builds the package the game installs, and installs it with the game's own installer. The track
is tested in the game, not in the editor. Design: `notes/dep59-track-editor-design.md`.

The build uses no CD data: the road is turned into the TRI of `track_template_generic` (core/formats/track_template.h), the INFO is the
editor's own generic one, and the stage's art is a FAM of your choice (`art=` in project.ini, e.g. the CC0 straight in
`art/tnfs-tracks/generic-straight/GENERIC.FAM`).

The art can also be unpacked inside the project, the way a track kit keeps a stage's day art (`stage1/art/day-english/` tables and PNGs over
`base/1/day-english.fam`, editor/project_art.h). While that folder is untouched the build takes the `art=` file, so a newer `GENERIC.FAM` still arrives; with a
picture changed the build packs the folder, and a picture that does not read stops the build.

The Look step's Pictures tab unpacks the folder the first time it is shown. Open, Resize and Revert work there as in a track kit; Add puts a PNG in as a new
roadside picture that the objects of the Edges and scenery step can show. Add road texture, with a picture of the road picked, adds a texture like it with the
chosen PNG's image, which the Road profile's Road picture row puts on the road from a point onwards (see Road keys: the road picture). Revert takes an added one out
only while no object and no point shows it.

The **Sky** tab, beside it, works as in a track kit (see "Sky: a whole track's Sky tab") with one stage. The first time it is shown it writes the project's
`stage1/info.txt`; the build takes that file only once a value in it differs from what Studio wrote, and then it is the whole sky of the track.

## Run

```sh
nix develop -c sh -c 'cmake -S . -B build/native -G Ninja && cmake --build build/native --target tnfs-track-editor'
./build/native/tnfs-track-editor <workspace>/tracks/my-road
```

A workspace is one folder with `cars/` and `tracks/` in it (File > Workspace, or `--workspace DIR`; the choice is kept between runs; until one is chosen it is `Spirited Drive Studio` in your Documents, made on disk with your first project): Open and New start in its
`cars/` or `tracks/`, and the start screen lists what is in them. It is optional: with none, the folder dialogs start where the system puts them.

The project folder is created with `project.ini` and `trace.json` when they are missing: a straight as long as the shortest stage the game races (1308 m, 54
segments of 4 nodes: `track_trace_stage_min_length()`, from the game's own `RACE_STAGE_END` and `RACE_GRID_FRONT`), 15 points 93.4 m apart, so a new project
has nothing red.

| File | What it holds |
|------|---------------|
| `project.ini` | `id`, `name`, `author`, `stem` (1..7 of A-Z 0-9, not AL/CL/CY/TR first), `art` (a FAM: relative to the project folder, or absolute), and the Gameplay step's `edge`, `road`, `traits_from`, `times`, `length` and, on a circuit, `laps`, and the traits keys `traffic`, `police`, `ground`, `sound_gravel`, `sound_water`, `rally_dust`, and `start`, `run_off`, `splits` (see the Gameplay step) |
| `trace.json` | `width` (the road's width byte, 8..120; the template's is 40, see Road width) and `points`, the control points as `[x, z]` in metres (one track unit is one metre), and optional `version` (2; 3 when a key has a bank or a side value; 8 when a key has a road picture) and `keys`, the road keys (see Road keys). A file with no `version` or `1` has no keys; a newer one is refused. `"closed": 1` (version 6) marks a circuit, the last point joined to the first (see Circuits). `"scenery"` (version 7, written only when there are some) lists the objects beside the road: `node`, `side_m` (metres right of the middle, negative = left, at most 100), `height_m` (metres above the road, at most 50), `turn_deg` (degrees, 0 faces the drivers) and `picture` (the number of a scenery picture in the project's art, from 0), at most 1000. Build writes them into the track |
| `build/<id>.zip` | written by Build; the only thing the game installs |

## Keys

| Input | Action |
|-------|--------|
| left click on a point | select it alone (a click on empty space clears the selection) |
| Shift+click, Cmd+click (Ctrl elsewhere) | select a range from the last clicked point; add or take away one point (the Points rows take the same clicks) |
| left drag on empty space | box: select the points inside it (with Shift, add them) |
| left drag on a point | move it; on a selected point, move all the selected points (one undo step) |
| right or middle drag, Option+drag, wheel | pan (Option+drag for a trackpad), zoom (wheel zooms about the cursor) |
| arrows | nudge the selected points by 1 unit |
| `[` `]` | rotate the selected points 1° about the first of them (Shift: 5°) |
| Cmd+C, Cmd+V (Ctrl elsewhere) | copy the selected run of points with its road profile; paste it after the last selected point |
| `N` | add a point after the last one, along the last segment |
| `I` | insert a point after the selected one |
| `Del` or `X` | remove the selected points (a trace keeps 2: removing more is refused, the status line says why) |
| `F` | fit the view to the trace |
| `S` | save `trace.json` |
| `B` | build `build/<id>.zip` |
| `U` | install the last built zip (runs the game: `--game`, `--user`) |
| `Esc` | clear the selection; with nothing selected, quit |

### Several points selected

With more than one point selected, the Points panel has a row «Rotate points [ 0.0° ] about point N»: drag or type an angle and the selected
points turn about the first of them, clockwise as the view shows it (the view does not turn); the field goes back to 0 after each edit, and each
edit is one undo step. The Point window shows how many are selected and how long the stretch is along the road. The Road profile shows each value
the selected points share, or «Mixed», and is read-only until one point is selected. A group move that breaks a limit shows in Problems at once,
as a single point's move does. The X and Z cells of the Points table still edit only their own row.

A selected run of points (no gaps, two or more) has more operations in the Points panel, and Copy and Paste on the keys; each is one undo step:

- **Copy / Paste** (Cmd+C, Cmd+V): Paste puts the copied points in after the last selected point (the road's last when none is selected). The
  block's first point lands on that point, the block turns to go on along the road's heading there, and the points after it follow it rigidly.
  The road profile comes with it, and the road after the block keeps its own. The pasted run, that point included, becomes the selection.
- **Mirror L/R**: reflects the run about the road's heading at its first point. **Mirror F/B**: about the line square to it there (the run folds
  back). Both swap the profile's sides: shoulders, barriers, fences, surfaces, lanes 1+2 and 2+1, the bank's sign.
- **Reverse**: the run is travelled the other way. With all points selected, the road is driven the other way and nothing moves. A stretch in
  the middle is turned round and put back so its new first point sits where the old one was, going on the same way: no jump.
- **Repeat stretch**: the run is laid once more after its last point, turned to carry on from there, with its road profile and the objects
  beside it; the rest of the road, and its objects, move on. The copy, its first point included, becomes the selection.
- **Cut stretch**: the run is taken out: what followed its last point follows its first one, turned to join it, and the objects beside the run
  go with it.
  On a circuit, both refuse when the road would end further from its start than before (10 m of play). Night light lines set on the Light step
  stay on their node numbers: check them after repeating or cutting.

The points after a run that moved follow it, keeping the turn they had where they joined it. The profile values just outside the run keep
theirs; only a ramp running into the run from a key further out takes a new shape.

**Half a circuit**: build the first half from its start to the far side, both ends square to the axis the circuit is symmetric about (the first
and last segments run straight across it). Select it all, Cmd+C, Cmd+V, then Mirror L/R and Reverse on the pasted run: the second half is the
first's mirror image and ends exactly on the start. With ends that turn, it misses. Dragged within a few pixels of the start, the last point
lands on it; the Point window (last point selected) and the drag's readout say how far the end is from the start.

**Circuits**: **New...** asks for a **Stage** or a **Circuit**; a new circuit starts as a ring of 16 points. **Circuit** in the Points window closes
the road of any track (the last point joins the first) or opens it again. A circuit is one stage with no track it races as; the Gameplay step's **Laps**
chooses the CD's long set (4, 8 or 16) or short set (2, 6 or 12), and **Drive** races two laps. Build takes a ring of 32 to 512 segments (four nodes each),
the nearest power of two to the length drawn.

While a point is dragged, a readout by the cursor gives its distance from the point before, the turn there and the radius of that turn.

### Add curve and Add straight

The rows sit in a folding block, **Add curve / straight**: it starts folded when the Points table would be left under 4 rows (the default layout) and open when there is room; a click on its header keeps what you chose.

The Points panel's **Add curve** row takes the direction (R or L, as the view shows it), the angle it turns in all (up to 180°), the radius in
metres and how many points it has (the default keeps each step under 40 m and 15°); **Add straight** takes a length and a point count. While a
row's fields are hovered or edited, the Viewport draws what Accept would make: the new stretch in grey (amber under 43 m of radius, red under
20.9 m, where Build refuses it) and the road after it where it would go, and the line under the rows says the length, the point count, the point
it goes after and, under a limit, the limit in Build's words. **Accept** puts it in after the last selected point (the road's last when none is
selected), going on along the road's heading there: every point lies on the arc, the points after it follow rigidly, the stretch takes the road
profile the road has at that point and the road after keeps its own. The new points become the selection; one undo takes it all back. To change
a curve, select its stretch, remove it and add the new one.

## Limits

The road is drawn through the control points as a Catmull-Rom curve, resampled to the CD's node spacing (about 6 m). Up to 8 degrees a node
(a radius of 43 m) nothing is marked. Over that a point is drawn **amber**: the road is built, but the curve is tighter than almost all of the
CD's (the CD has some of 16 degrees: Alpine 3), so check the terrain in the game; the AI brakes there. A point is drawn **red** when it turns more
than 16.5 degrees from the point before (the CD's own most is 16.2), or the curve there is tighter than 20.9 m: Build refuses while any point is red. In a tight curve the
generator holds the terrain on the inside of the curve to 0.4 of its radius, as the CD does (`notes/dep59-editor-limits-vs-cd.md`): the ground is cut there, keeping its slope, and what lay further out (a hill) is left out; the outside is left as it is, except
where an S's easing runs out (the CD cuts both sides, but its scenery hides the outer hole and the generic template has none). The cut starts and ends as a slope, at most a node
length (6 m) of terrain edge from one node to the next, so an S bend has no step at its inflection. A
layout of `track new` does not turn the terrain and keeps its own limit of 8 degrees. The numbers are measured and provisional, not limits of the game.

How tight a curve is depends on how far apart its points are: two points close together make the curve turn within a short distance. Hover a red or amber
stretch to see it; the fix is to space the points out or to smooth them.

The **Problems** window (at the bottom) starts with the road against its limits: the point count against the 2397 a TRI holds (599 segments and the
closing point), the length and, in red or amber, a line for each rule some point breaks ("2 points turn more than 16.5° per point: the track can't be
built", "26 points turn more than 8° per point: they may not look right in the game"; the same for the radius). A rule no point breaks has no line. Under
them are the points themselves, one row each, red first and then by point number: "point 80: turns 9.4° (more than 8°) and radius 38 m (under 43 m), may
not look right". A click on a row selects the nearest point and centres the Viewport on that point. A click on a warning about the road as a whole opens the
step where it is fixed: Layout for a road not made or too short for a stage, Edges and scenery for asphalt shoulders, lanes, the barrier and objects. With none it says "No problems". It is dockable like
the other windows and its layout is kept.
In the first layout (and after Window > Reset this view) the right column is as wide as all the Points columns need and the Road profile as wide as its labels and
both sides' choices need, while the Viewport keeps the larger part (at 960x600 Problems gets the least). The Project window keeps each path on one line: a long one
shows its start and its end with "..." between, the whole path in its tooltip.

Both also say in red, above the rest, when the road is too short for a stage: a stage's race ends 181 nodes (about 1.1 km) before the road's last
node and the grid's front row starts at node 32, so a stage needs at least 214 nodes (about 1.29 km) of road for its finish to lie past the front row;
under that the race ends at its first tick with the car standing. The line gives the road's length and what it needs ("too short for a stage: 1.13 km
of road (188 nodes); a stage needs 1.29 km (214 nodes): ..."). The numbers come from the game's own constants (`core/formats/race_stage.h`, which the
race reads too). A new project is born just long enough (see above): shortening it brings the line back.

## Status bar

Along the bottom of every screen: the last message, what is running beside the window (with a spinner: a build, an install, a PSD conversion, a photo, a drive), and, when the
window itself stopped answering for a quarter of a second or more, how long it took and what it was doing (the window cannot draw while it is busy, so this is said as soon as it is
over). **Messages** lists the last 50 messages and stalls with their time of day.

## Start screen, cars, and projects: New, Open, recent, and unsaved changes

Studio is **two rooms behind one hub**: Cars and Tracks (the Track light window is in Tracks). It has one project open, a car in the Cars room or a track in
the Tracks room. Started with no folder given it shows the **main menu**, the Library: a column of buttons on the left, **Retouch an original...** (the game's own cars and tracks, see below), **Clone...** (the **Clone** window, see below), **New...** (the **New project** window) and **Import...** (the tracks of your own copy of Action Ware 6 and the cars of your own Need for Speed III and Over Drivin' Skyline Memorial (PlayStation) discs, see below);
**My projects** shows the workspace's cars, tracks and tweaks as cards (the car's card picture, or a drawn car or track; name, state, kind and origin), or as a table with **List**; two filters, by kind (the chips All / Cars / Tracks, each with its number) and by origin (All origins, New, Retouch, Clone, Imported), and a search box. The last opened come first, and the last one is also offered above the list to **Continue**. State is **Ready** when the last Check found nothing and no file of the project changed since (a car kit: Check or Build; a whole cloned track: Check, or whatever builds it; a tweak: Check; a track: what its Check shows when it is opened or saved) or after a test drive of the current package, **Delivered** when **Zip** made the package to share and no file of the project changed since, else **Draft**. The list is read in the background: on a slow disk the screen says so until it is there. The CD's and the game's presence and the workspace are in the status bar, with **Change**. On a first start (no project yet) with no CD found, the page shows two numbered steps, the CD's folder and the workspace, and **Import** is shaded until the CD is there. A track imported from Action Ware 6 says **Imported** in Origin (**Import...** makes one): it opens on its **Card** (name, author, id, stem, circuit or stages, and what the import had to limit), its **Name**, **Description** and **times of day** (Dawn and Dusk only when the track has dusk pictures) are changed there and kept by **Save**, **Drive** and **Install** work, its road, author and light are not edited, it is not duplicated. **Zip** (Deliver > Zip) makes the zip to share: a table of what it holds, then **Write zip**; none of the CD's files goes in it (the converted road is a patch over the CD track's, the art and settings are named and taken from the player's own CD at install), while the card, the picture and the README are in it whole. A project imported before its CD track was recorded has to be imported again to be zipped. A click on a row offers **Open**, **Duplicate** and **Delete...**: Duplicate copies a track or a car kit beside itself as `<id>-copy` with its own id and name (a car with its own stem too), without its build or what a Check or a test drive recorded; a Retouch has no Duplicate, and a track that replaces an original or a car that is not a kit says why it is not copied. Delete asks, then moves the project's folder to the system's trash (nothing is removed for good; a folder on another disk is left alone). The **Recent** projects (up to eight; a folder that is gone is greyed) are shown too while the default folder is in use and you opened projects elsewhere. A start never reopens a project by itself. An imported car whose disc holds no photo of it gets a card picture drawn from its own model; **Use as card photo** in the Model window replaces it.
**New project** makes an empty track (a **Stage** or a **Circuit**) or an empty car (**Name**, **Id**, **Create**). The empty car is a plain box on wheels with textures and figures of its own (no byte of the CD, so no CD is needed to make it and its zip can be shared), to shape in Blender and paint. **Clone** makes a car or a track that appears beside what it was made from: under **Originals** a car from one of the game's eight, or a track that follows a CD track's road (**Trace only, Studio art**,
or the CD's Alpine, City, Coastal or a circuit as **Whole track**); under **My projects** one of your own cars or tracks, copied under the name and id you give (`studio/origin.ini` in the copy says what it was cloned from). What each clone holds and what its zip carries: [modding/cloning.md](modding/cloning.md).
The **Import** window has a tab for each. **Action Ware 6 tracks** lists the tracks of the folder chosen in Settings > Sources (the one with `tracks1` and `tracks2`): title, author, the CD track each is made over, the stages it has and whether it can be imported (or why not). Tick the ones you want and press **Import**: each becomes a project of yours, and the State column says how it went, with what had to be limited. Your CD's folder is needed too, since an imported track takes its pictures and settings from the CD track it is made over.

The **Importable sources** tab is greyed: it comes later. **Retouch an original...** opens a window with the list of the game's cars and tracks (Escape or **Main menu** closes it).
A car or track folder anywhere on disk is opened with **File > Open car...** or **Open track...** on the main menu.
Each kind keeps its own docked layout
in the layout file.

Inside a room, the **File** menu holds that room's actions only, New before Open: in Tracks New track..., Open track..., Clone a track..., Open recent (tracks);
in Cars New car..., Clone a car..., Open car..., Open recent (cars); **Settings...** in both (the game, the workspace, the sources and the game repo's folder); in both Save, **Main menu** (Cmd+W on a Mac, Ctrl+W elsewhere) and Quit. Main menu
closes the project and goes back to the hub, asking once about unsaved changes; the recent list and the workspace stay. The workspace is chosen on the hub only (its File menu and the row at the top, which shows the whole path, cut in the middle when it is long, with all of it on hover). **Window** lists the room's panels, each a
toggle: ticked when the panel is open, a click closes it or opens it again where it was (kept between runs; Reset this view opens them all). Each step keeps its own arrangement (where the panels are, their sizes,
the tab in front and which are closed) and finds it again when you come back to it, also in the next run. **Reset this view** (Cmd+Shift+L) gives the step in sight its default; **Reset all views** every step. A project opens on the step used last (the first step when there is none). A panel of another step opened from **Window** comes docked as a tab of the side column, and the step keeps it; a panel this kind of project has not got is shaded there, with the reason.

**Sources** (Settings) are the folders Studio reads from: **TNFS CD** (required to retouch or copy an original), **AW6**, **NFS3** and **Over Drivin'** (optional). The TNFS CD is
judged by the game's own CD check and the message names a missing or different file; an AW6 folder is judged by the tracks under its `tracks1` and `tracks2`, the
message says how many were found and an empty folder is refused; NFS3 and Over Drivin' are only checked for being there: Import reads them and says what it finds. They are
kept in `workspace.txt`. `--cd DIR` wins over the kept TNFS CD folder. When the CD's files are not found, the first screen asks for that folder only
(**Choose the CD folder...**, or **Not now**, which is remembered). Where the game is, is not asked at start: the first Drive opens Settings if it is not found.

With a workspace set, New track asks only for a **name**: the id is made from it (lower case, a-z, 0-9 and '-'; shown, and you may type over it), the project is
made in `<workspace>/tracks/<id>` and opened, and a folder that already exists is refused in words with nothing written. With no workspace the window's folder dialog
is used as before.

Open track wants a folder that holds a project (a `project.ini`); New track wants one that holds none, and makes the project there (the window's folder dialog
can make the folder). The last eight project folders are kept in the editor's own folder (`recent.txt` beside its layout; a car's line starts with `car` and a tab,
and a file from the first Studio, all tracks, still reads). The view fits the project that was opened.

**Open car** takes a car kit's folder (the one that holds `coche/` and `modelo/`) or its `coche/`; given `coche/` with a `modelo/` beside it, the kit is opened.
What makes it a car: a `mod.ini` with `type=car` and a `stem=`, and the car's file `SIMDATA/CARFAMS/<STEM>.CFM` beside it. `car_masks/<STEM>/` may be missing (listed as
none). A folder that is not a car is refused with what was looked at and what is missing. The car window shows and edits the card (`mod.ini`): version, year, power, weight, make, model, country, category, author, description, ABS and traction
control (yes, no, or the default, which removes the line), sound from (the game's eight original cars) and the colors (add, remove, move up or down, name, and a
color picker; up to 16). Each field is checked by the game's own reader (`mod_ini_parse`, car_piece's words) and a field with a problem is red, with what is wrong
and its number ("Year: 17 characters; the card keeps up to 16"); **Save is blocked while any field has a problem**. Undo and Redo (the Edit menu,
Cmd+Z and Cmd+Shift+Z on a Mac, Ctrl+Z and Ctrl+Shift+Z elsewhere; every shortcut takes the platform's key) take back typing in a field as one step. **Save writes only `coche/mod.ini`**, through `mod_ini_set`: only the lines you changed,
every other byte (comments, order, line ends) stays, and a Save with no change writes nothing. A card with unsaved changes asks before it is left, as a track does.
The textures (`modelo/c1`, and how many far ones) and their mask files are listed in the Masks tab. `--set KEY=VALUE` sets a field before the first frame (headless
runs). The car window has no Save, Undo or Redo buttons: File > Save and Edit > Undo / Redo (and Cmd/Ctrl+S, Z) do them. Build (a kit) makes the car again from the kit's
files; the old Rehacer, which ran a kit's own `rehacer.command`, is gone. Installing only makes a piece available: the game uses it in Restomod, once an edition lists it (Stock and Restored load no mods; [modding.md](modding.md), *Editions*), and the status line after an Install says so. When an Install ends and the game says the files changed but the version did not, the status
line says to raise Version in the Car tab (and to which).

**The car's Model window** shows the car in 3D. **View** is *Model* (the car on its own), *Card* (the card's picture, 309 x 166 over a backdrop, what
**Use as card photo** saves) or *In race* (the car on its own, each colour drawn as the nearest one of the screen palette a race would have: the track and
race of Drive, the first game track for a track of your own or an added one; without the other cars, the HUD or the track's light). **Look** is Stock, Restored or Restomod and changes only this window: Restomod has the body shine and its soft mask edges, the
other two neither. **Shine** is Off, Soft or Full (Full by default); only Restomod can choose it. **Render scale** (1x to 3x, the game's own option until you
choose another here) draws the picture at that many times the frame's size and averages it down to what is shown (in *Card*, to 309 x 166). The Card
row, only in *Card*, has the **Backdrop**, **Palette** (*Full colour*, or *Menu*: Control Central's palette, dithered as the game does it) and the card photo button.

**Exhaust pipes** (a box on the Camera row of a car kit's Model window): where the vapour of a standing car comes out, 1 to 4 pipes. Ticked, the car is shown from behind with a numbered marker on each pipe; drag a marker, or the numbers (metres: side from the centre line, + right; up from the ground; back from the rear axle). Add mirrors the last pipe to the other side, Default takes the card's `pipes=` line out. Save writes that line in the card (`mod.ini`). One of the game's own cars shows the game's pipes until they are changed; its tweak carries them as `car_pipes/<STEM>.txt`, and Copy to game repo writes that file in `data/car_pipes/`. Traffic and police cars have no card: their pipes are not edited in Studio.

**Import a model** (Model window of a car kit): takes another shape from an OBJ with its MTL and textures (an optional far model and textures folder) and makes the
kit's model from it, as `car import` does. It replaces the shape and textures and, unless **Keep size** is ticked, the body size; the car masks no longer fit and are
removed, so paint them again in the Look step (Problems says so). Your own files beside the meshes stay. **Undo** brings everything back. The build runs after it.

**Model files...** (Model step of a car kit, Camera row): **Open in 3D editor** opens `art-source/mesh/near.obj` in the program your system has for OBJ files, **Show folder** shows it there. While an OBJ (near or far) has been saved after the car was last built, the row says **OBJ newer than the build**; **Build** takes it in.

**Add texture... / Resize...** (Look step of a car kit, under the textures list): **Add texture...** puts a PNG in the near or far bank under a four-character name,
fitted to the bank's palette; no face uses it until you assign it in Blender (the material `t<number>_name`). **Resize...** gives a texture another size, scaling the
old picture or taking a new PNG. Both write the Blender files again (open them again and export the OBJ), build the car, and are taken back with **Undo**.
The same folder on the command line opens as a track when it has a `project.ini`, as a car
when it holds a car's `mod.ini`, else as a new track project.

**Skins** (Look step of a car kit that is not a retouched original): **New skin...** asks for a name (a-z, 0-9 and `-`, up to 16) and makes `art-source/skins/<name>/` with a copy of every
texture PSD of the car (layers `texture` and `mask`) to paint over (`tnfs-studio car skin KIT_DIR NAME` does the same). A saved PSD shows as the car's do; a texture whose PSD is
deleted from the skin stays the car's. Each skin's row shows its folder and deletes it, moved to the trash after asking. A build takes the skins into the piece.

**Edit tweak** > **Car** > **Open** (and the headless `--export-car`) makes a project from one of the game's cars, to adjust its masks, and its tweak folder (see `originals-workflow.md`). It reads the player's own
copy of the game's files (`gamedata/` in the player folder: `--user`, else the system's) for the car files, and the game's own `data/` (the app's
`Contents/Resources/data`, or `data/` beside a build tree's program) for the masks; `--cd DIR` and `--port-data DIR` name either. The window lists the cars; one
the game has no masks for (probe) or no files for is greyed, with the reason as its tooltip. After the car, a folder is asked for and the project is made in it,
in a folder named for the car (`p911-original`, `wagon-masks`). It is made beside as `<folder>.exporting` and renamed when whole, so a failure leaves
nothing, and a folder that is already there is refused (a second export of the same car into the same folder changes nothing).
- **The eight cars you drive** (a normal car project, as `tnfs-studio car new` makes one, but with the car's own stem): `mod.ini` (the
  catalogue's colors as `paints=`, ABS and traction control from the PBS, a description that says the files are the game's), `SIMDATA/CARFAMS/<STEM>.CFM` and
  `.PDN`, `SIMDATA/CARSPECS/<STEM>.PBS`, `car_masks/<folder>/` and `dash_masks/<STEM>/`. It opens with the card editable, as any car does. A game stem is
  not a mod stem the game takes (`mod_validate` refuses it), so this project is for looking and for the masks, not for Build.
- **The twelve traffic cars and the police car** (a masks project; they have no PBS, so they cannot be driven): `project.ini` (`kind=masks`, `masks=<folder>`,
  `cfm=original/<X>.CFM`, `export_sizes=<mask>:<W>x<H> ...`), `original/<X>.CFM` (a copy kept to look at) and `car_masks/<folder>/`. It
  opens with the Car window (read only: what it is) and the Masks window only; there is no card and no Save.

The masks are the game's `data/car_masks/<folder>/` copied as they are (same names, same bytes, so the same 8-bit grey PNGs and sizes; the old `*.before-*_mask.png`
copies, which the game does not read, are left out). The Masks window's **Open PSD folder** shows the folder in the Finder, and says what it maps to in the
game's source tree (`data/car_masks/<folder>/`): the way to change a game mask is to copy the files there. Everything made this way says "Made from the game's
files: for your own use, do not share". `--export-car FOLDER --into PARENT` does it before the first frame (headless).

**Drive and In-game photo** (the Drive window, for a project of one of the game's own cars: the eight from Edit tweak, and the traffic and police ones).
Both run the game (the one Studio found; Locate game if it is not there) on a scratch player folder made for the run (`studio-race-XXXXXX` in the temporary folder,
Restomod whole, its look keys written out, no extra liveries, removed when the run ends): the player's own folder and the installed game are never touched. The game's settings in a drive (music and volumes, controls, units, graphics...) are the installed game's until Studio has **its own**, kept in `game-settings` inside Studio's settings folder, apart from the player's: a drive starts from them, what you change in the game is saved for the next one (when the game closes, **Stop** included), and the Live view uses them too. The window's choices (car, track, day or night, race) win over them. In-game photos keep fixed values. **Settings > Drive settings** says which of the two the drives use: **Change in the game...** opens the game in a window on Studio's folder, straight on its Options screen (the first time it asks for a player name before; a game older than this opens on its menus as usual; what you set there, controls included, is kept for Studio when you quit it), **Copy from the installed game's** Stock, Restored or Restomod takes that mode's options and graphics with its controls and sound, and **Use the installed game's** drops Studio's own. The window's **Drive**, and the
photos (**In-game photo**, **Sheet** and the dash's) of a car you drive, pack the car's tweak and install it into that folder, so the game takes your masks and textures as a
player's game would. The photos of a traffic or police car have no tweak: the project's masks are in front of the game's own (`TNFS_CAR_MASKS=<project>/car_masks`).
The person's own `TNFS_*` variables are dropped.
**Day** or **Night** (Night is `light_time=night` and `light_effects=1`), and a track from the list (default Rusty Springs, the night reference; Lost Vegas has no
time of day). **Look**, under the buttons and open (it folds by hand), has Reflections, Car colours, Soft shadow and Texture filter (all on: Restomod's) and the resolution, 1280 x 960
(render scale 2, the default; 1 on a machine with two logical cores or fewer) or 640 x 480; they are the session's, never saved in the project, and the header's title and the run's summary say what is off
("Look (Reflections off, 640x480)"). The window's explanations are behind the (?) beside the buttons. A car you drive is raced alone, a time trial (`--car N --racers 1`
for a photo, `--car N --type 0` for the window; N is the car's model for a photo, and the car menu's number for the window, whose race is
Control Central's: the game turns that number into the model by its own table, 00426620). A traffic or police car is raced in a race with traffic (`--type 1`), which
runs only on the City, Coastal and Alpine stages (the circuits are greyed for it; default Coastal 1); the player drives the Toyota Supra Turbo, and the window says so
and where the tested car is: the window's traffic is the game's own draw, so a given traffic car is on the road in some races and not in others. **Drive** opens the game's window; **Stop** ends it. **In-game photo** runs
the game headless and shows one frame in the window next to the masks (200 ticks in for a car you drive, 800 for a traffic car, 250 for the police car). For a
traffic or police car the camera has to follow the slot the car has in the race (`TNFS_FOLLOW_CAR`): the traffic's models are drawn by the race's seed, so a
probe run (1 tick) per seed reads the game's `race car: slot N is STEM` lines and Studio tries the game's own seed and then 24 more (`TNFS_DRIVE_SEED`) until the car
is in the draw; if none has it there is no photo, and the window says so. A traffic car waits parked high above the track until the player comes near, so the shot asks
the game to wait until the car has been on the road 64 ticks (`TNFS_FOLLOW_SETTLE`, past the 800); if it stays parked in a draw the next draw is tried (4 such draws at most), and the
summary says the tick of the frame. The police car is put 15 nodes behind the player, chasing (`TNFS_POLICE_NEAR`), so its camera
has it at any tick. Studio cannot see whether the car is on screen: look at the picture. A game older than this Studio does not log the slots: the photo says so, and
Drive still runs. The game's log (its output and its own `spirited-drive.log`) is in the window, errors red, the masks it took green; the game looks for every
car's mask in the override first and says "cannot read" for the cars the project has none for: those lines are dim, they are expected. `--race-photo` takes the
photo before the first frame (with `--night`, `--track STEM`, `--race-png FILE`), headless runs wait for it.

Closing the window, Escape and Quit with changes that are not in `trace.json` (a point moved, added or removed, or the road width changed since the last
save or open) ask "Save the changes to <project> before quitting?" with **Save** (Enter), **Discard** and **Cancel** (Escape). New, Open and Open recent ask
the same before they go on (the folder is asked for after the answer). A save that fails keeps the question open with the reason. Build and Install
use what is on screen, not the file, as before.

## Sending a mod to the catalogue

**Changes** of a clone or an import (a car kit, a whole track, an imported track) has a **Compare** button: it builds the project as **Deliver > Zip** does and lists the files that are changed against the CD (first) and those that are your own; the CD's files that are unchanged are only counted. It opens no zip window and writes no zip to share. The list is that of the last Compare.

Not offered yet: the catalogue does not take submissions. With `TNFS_STUDIO_CATALOGUE=1`, **Deliver > Catalogue...** asks for a licence (CC0-1.0, CC-BY-4.0, CC-BY-SA-4.0, GPL-3.0-or-later, or "no licence from its owner" for somebody else's content), a description and up to three PNG pictures. It writes the licence and description into the mod's card (a track keeps them in `project.ini`; a cloned track in its own `mod.ini`), makes the zip as **Deliver > Zip** does, copies the pictures to `build/catalogue/` and opens the catalogue's issue form in the browser with its fields filled in. Studio uploads nothing: attach the zip and the pictures to the form. Save your changes first. Where the catalogue is, the Spirited Drive server says, as for the Manager; with no address (no network, or no catalogue yet) Studio says so and nothing is written or sent. `TNFS_STUDIO_CATALOGUE_ADDRESS=https://github.com/<owner>/<repository>/releases/download/` names another catalogue instead.

## Original tracks: light and reflective masks

The game's 16 tracks are projects of the workspace, put there when their tweak is first opened (**Retouch an original...** > **Track** > **Open**, from the game's `data/`, found through File > Settings... or `--port-data DIR`, and `--art-dir DIR` for your
mask PSDs; headless, `--steps add-originals` or `tweak-open-row:<TRACK>`; an older workspace's folder is brought up to date by Open, what you edited is never touched). Each is `<workspace>/tracks/<TRACK>/`: `original.ini` (what marks it), `light/` (the track's light files, the layout the Track light window works on), `art-source/masks/` (the
your mask PSDs, copied, never moved; backups with a second dot in the name are skipped) and `art-generated/track_masks/`. Nothing that is already there is overwritten. The **Track** tab of **Retouch an original** lists all 16.

An original track opens in the Track light window on its own `light/` folder with the track fixed (its time of day still changes), and a **Track masks** panel beside the comparison: a row for each texture with a mask, its
size, the texels it marks and its state, and the picked mask over the game's texture (read from the game's files; without them the mask is shown alone). Above the list: **Open PSD folder** (in the Finder), **Update masks from PSD** (makes again the PNGs of the PSDs newer than them) and **Re-scan** (reads the folders again). Below it, **Changes from the game's masks** lists the PNGs that differ from the game repo's `data/track_masks` (when the repo's data/ is set), with **Copy list of changed files to clipboard**. The PSDs make the PNGs the game reads, in C (the rule of
`tools/track_mask_from_psd.py`: the layer named `mask`, alpha 128 or more and not black is reflective, yellow is a lamp's mark; grey PNG without lamps, RGBA with), when the track opens and when a PSD is saved
again. States: **ok**, **new**, **stale**, **painted in the PNG** (the PNGs are read-only; one somebody painted all the same is carried into the PSD's `mask` layer and made again, the PSD as it was kept as `NAME.before-masks.psd`; a PNG with no PSD gets one), **PNG is the source** (a PNG with no PSD), **no mask painted in the PSD** (an empty mask layer is never a source: a PNG made before the PNGs were read-only is kept, and one painted later is carried into the layer; **Deliver > Game repo...** removes the game repo's PNG of a PSD emptied on purpose, so the game keeps no mask there), **unreadable PSD**.

Textures whose PSD has no mask painted and no PNG (all of TR2, TR5 and TR7 at first) are not listed with the rest: they sit in one closed line at the bottom of the table, **Not painted yet (N)**, open on click. `tools/track_starter_psds.py <track_mask_draft> <original> <workspace tracks dir>` makes the starting PSD of every texture of TR2, TR5 and TR7 (the texture, an empty `mask` layer and a hidden `draft` guess); it never overwrites a PSD that is there, and needs Pillow.

On the **Light** step a retouched track has the **Live view**, which starts by itself the first time (**Stop** is respected): the game draws the track with the light being edited, and gives the values of the brightness band and the **Rows** tab. It shows the workspace's masks: the PNGs of `art-generated/track_masks` go in front of the game's own (`TNFS_TRACK_MASKS`, a copy in the view's scratch folder), and it starts again when a PSD is saved (the comparison pictures are made again too). The **Drive** window below opens the game's own window on the track, with car, race, time, weather and look; it starts at the node looked at and follows the edits.

**A/B with the original** (the button in the **Track light** window): the photo of your light, then one of the game's own at the same node, time of day, camera and HUD choice; one window flips between them (**Space**). The second is taken with no working copy and no workspace masks, so what differs is what you changed; an untouched retouch gives two identical pictures. Headless: the steps `ui-click:light_ab,ab`, then `print-ab` and `print-ab-diff`.

**Deliver > Game repo...** (the **Tweak** panel of an original track or car) needs the game repo's `data/`: File > Settings... (**Game repo** > Choose...; kept as `repo data<TAB><path to the repo>/data` in `workspace.txt`, beside the recent
list), or `--port-data DIR` for one run; the first Apply asks for it. It lists what would change in that `data/` (each light file by lines, each mask PNG by texels gained and lost, compared as marks, each file marked same, changed or new) and, on **Apply**, writes the changed and new ones into
`data/track_light` and `data/track_masks/<TRACK>/` (for a car, `car_masks`, `dash_masks` and the colors into `core/formats/car_paint.c`). A file the repo has changed by itself is listed apart: **Replace**, **Skip** or **Cancel**. It is all or nothing, and it never commits or pushes. `tools/track_mask_fill_psd.py <workspace>/tracks data/track_masks` is the one-time migration step for PSDs whose mask
layer is empty: it fills the layer of the workspace copy from the PNG the game uses today (other layers byte for byte); `--steps check-originals` compares every original's generated PNGs with `data/track_masks`. Steps: `add-originals`, `tweak-list`, `tweak-open-row:NAME`, `tweak-make`, `tweak-status`, `tweak-check`, `tweak-apply:ID`, `settings-open`,
`open-original:I`, `masks-print`, `masks-poll`, `mask-select:I`, `mask-regen`, `repo-ask`, `repo-copy`, `print-repo`, `print-original`, `check-originals`.

## Words Studio uses

The same word means the same thing on every screen and in every doc.

| Word | Means | Instead of |
|---|---|---|
| project | what you open and work on in Studio: a track, a car, a tweak of one of the game's own cars or tracks, or a track's light | kit, piece |
| mod | what leaves Studio to be played: the zip, or the files Install for testing puts in the game | package, piece |
| point | one point of a road's centre line | node |
| shoulder | the strip at the edge of the road | verge |
| internal name | the short name the files and the game use for a project (shown in the inspector, with a "(?)") | stem |
| Deliver | the top bar's menu: Zip, Install for testing and, when the game's data folder is known, Game repo... | Pack zip, Build + Install, Apply, Publish |
| Drive | the top bar's way to try the project in the game | Test drive |

The top bar's **Drive** drives what is open: a car's project asks for the track, a track's for the car, and both for day or night and the race (**Time trial**, the default, **Head to head** or **Single race**); the choice is kept per project. The piece picked can be one of the game's, a project of the workspace or a mod installed in the player's folder (under **Installed**, which is only read: the piece is copied into the run's scratch folder).

## Metres and the Point window

One track unit is one metre (`TRACE_METRES_PER_UNIT` in `core/formats/track_trace.h` says where that comes from), and the editor writes every distance in metres.
The Points table has a `width (m)` column (see Road keys) and two read-only columns beside x and z: `dist m`, the distance along the curve from the start to the point, and `turn`, the turn at the
point nearest the point ("R 5.3°" to the right, "L 3.1°" to the left). Hovering a point in the Viewport shows its number, its distance from the start and its
turn. The **Point** window (under Points) shows the selected point, picked by a click in the Viewport, in Points or in Problems: its number, x and z, the
distance from the start, the turn, the distance to the point before and to the next one, and the limits it breaks. With none it says "Select a point".
The distance between points is not the same on every road: the editor spaces them evenly along the curve and fits a whole number of segments (4 points
each) to its length, so it is about 6.03 m on a long road and can be a few per cent more or less on a short one (the CD's is about 6.0 m).
The Point window does not show the height; the road's heights are the control points' and are set with the slope tool (grade or rise over a run of points). The bank is per road key (see Road keys: the bank).

## Layout of a copy of a CD track: points on its road

A copy of a CD track has the **Layout** step too: the plan of the stage on show (stage buttons above it), the **Points** list and the **Point** window. A handle sits on one road node every 16 and on the last one. Drag a handle and the road between its two neighbours follows; **Undo** takes it back, and a move past the road's limits is refused, with the reason in the status bar. The two ends stay where they are. **Insert (I)** puts a handle halfway to the next one and **Remove (Del)** takes one away: neither changes the road, only where it can be taken hold of. **Mirror L/R** and **Mirror F/B** turn a picked stretch of 32 nodes or more: its bends go the other way, or come in the opposite order. The road after it moves with its end, and the scenery and lamps inside the stretch are not kept; Studio asks first, and **Undo** takes it back. A circuit's road cannot be mirrored. **Add (N)**, **Circuit** and **Reverse** are for tracks made from scratch and are shaded here. The handles are kept in the stage's `points.tsv`. The **Point** window also takes the point's **x** and **z** in metres, and **Drive from here** and the **Live view** start at the picked point. Yellow marks a curve under 43 m of radius, red where the road is near what a move refuses (about 23 m of radius, or nodes near 4 or 10 m apart).

A stretch of the road is picked by clicking the road in the plan and Shift+clicking to stretch the pick (or by its node numbers in the Point window). A stretch of 5 nodes or more has a round handle in its middle that reshapes it between its ends; **Repeat stretch** puts a second copy of its segments after it, **Cut stretch** takes them out, and **Take cut or repeat away** brings the road back. The **Distance strip** under the plan draws the road's height along its length with the points on it: drag a point up or down to set its height (written when the mouse is let go; Undo takes it back). A circuit's road cannot be cut or lengthened. **Road width (m)** under the stretch's node numbers sets every node of the picked stretch to that width, 2 to 30 m edge to edge (**Whole road** picks all of it): the road eases into it over 8 nodes on each side, the walls, shoulders and objects beside it move with its edge, and a point's width (below) adds to it or takes from it there. Walls, shoulders, ground and fences are on the **Edges and scenery** step, under **Edges of the picked stretch**; lanes, road property, speeds, textures and terrain are on the Card step. The **Road profile** window, a tab beside the Distance strip, sets most of these for the picked stretch too: shoulder, barrier, barrier kind, ground, lanes and fence on each side, the road property, the low fence and the fence picture. The **Point** window of a picked point takes its x and z, the road's height there, its bank (degrees, positive: the right side down) and its width (metres), typed as they are to be: the road between the neighbouring points follows, and a change past what the game's tracks do is refused, with the reason in the status bar.

## Road width: the Track window

The Track window (above Project in the first layout; a tab beside Project in a layout kept from before it) has the road's width in metres, tarmac edge to edge: 2 to 30 m, one pixel of drag is 0.25 m, 10 m by default. Past
the tarmac the surface changes and the walls start further out. In `trace.json` the width is still the node byte `width` (track_gen's byte 0 of every
node): the distance of each edge from the centre in eighths of a metre (VERGE_UNIT 0x2000 in 16.16, game/race/car_walls.c), so metres = byte / 4
and the template's 40 is 10 m. The terrain rows move by the same amount, 16 raw per byte (0.125 m).

## The Gameplay step

The step Gameplay has the keys of the piece's `mod.ini` that decide how it plays ([modding.md](modding.md#adding-a-track-development) says what each does): the road
(asphalt or dirt), the off-road ground (`edge`), the track it races as (`traits_from`), the times of day and the length its page shows. Each has a "(?)". The kind is
shown, not chosen here (see Circuits): a stage of one part or a circuit; a circuit has **Laps** in place of "races as". A length left empty is the length of the road drawn, to a tenth of a kilometre. Save writes what changed to
`project.ini`, Build puts it in the piece, and Undo takes it back. Under **Traffic, verge, sounds and dust** (closed until one is set) the track has its own values over what the off-road ground and "races as" give (`traffic`, `police`, `ground`, `sound_gravel`, `sound_water`, `rally_dust`); "As above" leaves a key out of the piece, and a circuit has no traffic or police.

Under **Start, finish and split points** (closed until one is set) are the road point of the grid's front row (`start`), the road left after the finish
(`run_off`) and the four split points in percent (`splits`); a circuit has only the split points. A box left empty leaves the key out, and the track races as the
CD's do. A start or a finish that leaves no road between them is the same "too short for a stage" line in Problems, and Build refuses it.

Road, off-road ground, "races as", those keys and the start, finish and split points are part of the track's print, so the step says, before they are
saved, that an installed copy starts its records anew.

A **Whole track** has the step too, with the lines of the race: **Start** and **Road after the finish** (`start`, `run_off`; a circuit has neither) and the four
**Split points** (`splits`). A box is written into the kit's `mod.ini` when you leave it, on every stage of the kit, and an empty one leaves the key out; a value the
game refuses is said under the boxes and not kept. Undo and Redo take them back one box at a time, as they do the Card step's fields. A road left with no race between start and finish is refused by Build. Like the other
keys that change how the track plays, they start an installed copy's records anew.

On the **Edges and scenery** step of a whole cloned track, **Add the model** takes an OBJ of your own as a new kind of object. **Take out the model**, shown while **New object's kind** is such a model, removes the kind once no object is of it, also after the project was closed and opened again; Undo brings it back (its file stays in the project).

## Edges and scenery: objects beside the road

The step **Edges and scenery** shows the Scenery window, with Problems and Road profile below. **Place by clicking** makes a click on the plan place the chosen
picture at the road point nearest the click, as far to the side as it was clicked (at most 100 m); a click on an object chooses it, and a drag moves it (no further than 100 m from the road). The chosen object's picture,
point, side, height and turn are edited below the list (which shows each object's picture in miniature); **Copy** makes another a few points on, **Remove** (or Delete, or X) takes it away (the keys take what was chosen last: a road point chosen after the object is what goes). A track holds 1000 objects. The
pictures are the scenery pictures of the project's art, and the project's own 3D models: type or **Choose...** an OBJ (its MTL and PNG pictures beside it, in metres, up to 1000 polygons and 200 m
across) and press **Add the model**; it is listed as Model 1, Model 2... and placed, moved and turned like a picture (at most 64; in `trace.json` their `picture` is 64 and up; the model is kept in the project as `stage1/objects/NN.pair`). **Take out** removes the model chosen above the button, once no object shows it: it leaves the list, Build and the zip, the other models keep their numbers, and Undo brings it back (its file stays in the project). The game paints a model with the track's palette: a colour the track's pictures do not have comes out as the nearest one they do (on the built-in art a pure red is painted ochre). An object past the road's end (after the road was shortened) is listed in Problems, and Build refuses it. An object standing on the road itself is listed too, as a warning: Build takes it.

## Road keys: the width per point

A control point can set the road's width from there on: in the Points table, drag its `width (m)` cell (2 to 30 m, one pixel is 0.25 m). That makes a **road key** on the
point. A point with no key shows the width it inherits, dimmed: from the Track window's width before the first key, and between two keys a smoothstep of the
distance along the curve (3t²-2t³, so the road widens gently at both ends; its steepest slope is 1.5 times the average), and after the last key the last key's
width holds. Right-click a key's cell and choose "Inherit again" to clear it. Inserting a point keeps the keys on their points, removing one drops its key. The
Point window shows the point's effective width.

Problems marks amber a point whose width changes by more than 1.25 m (5 bytes) from the point before: D metres over L metres of road on 6.25 m points (a 300 m road) steps 1.5 x D x 6.25 / L,
so an 8 to 14 m ramp is right at the limit at 45 m of road (5.00 bytes), clean from about 45 m on and amber under it (at 40 m). A width clause on a node that is red for another reason is covered by "can't be built". In `trace.json` the keys are written only when there are some, with `"version": 2`:

```json
{ "version": 2, "width": 32, "points": [[0,0],[60,0],[120,0],[180,0],[240,0],[300,0]],
  "keys": [ {"point": 1, "width_m": 8.0}, {"point": 4, "width_m": 14.0} ] }
```

### Shoulder surface

The **Road profile** window (beside Problems, so Point stays in sight; its header says "Road profile at point N") sets, for the selected point
and each side (Left | Right), the shoulder's surface from there on: **Asphalt** (grips as the road does) or **Off-road** (the Track window's Verge material:
the player's car loses grip; the rivals feel neither). A value the point inherits shows dimmed; right-click a set one and choose "Inherit again". (In
`trace.json` and in the code Asphalt is `tarmac` and Off-road `verge`.) An asphalt shoulder is drawn with asphalt in the game (bank 4 of Studio's
`GENERIC.FAM`, the TRI's shoulder band of each segment) and, in the Viewport, as an asphalt-grey line beside the road at its edge; a node's tip says
"shoulder: asphalt left/right", and the Point window "shoulder surface: left asphalt, right off-road". **A side changes at a segment's start** (every 4 nodes, 25 m): the game's texture is per segment, so the grip (the node's
surface) changes at the first node of the segment where the key's point falls, not at the point itself, and picture and grip always agree.

When the project's art is not Studio's current generic copy (`art=` of another name, or a `GENERIC.FAM` the author edited) Problems says that an asphalt
shoulder draws with that art's bank 4 and should be checked in the game; the art is not touched. An untouched copy from an older Studio is replaced
by the current one when the project opens (`editor/art/README.md`). In `trace.json` a key carries `"shoulder_l_surface": "tarmac"` and/or `"shoulder_r_surface": "verge"`,
and the file is `"version": 3` when any key sets a surface (2 otherwise).

A key whose point does not exist, twice on a point, or with a width outside 2..30 m refuses the file with a message naming it. Unknown fields are ignored. Lanes
per key are not read yet; their place is reserved in the key (`TRACE_KEY_*` bits in `core/formats/track_trace.h`).

## Road keys: the bank

The Points table's `bank (°)` column banks the road at a point, the same way as the width: drag or type a value (-60..60, a tenth of a degree; one pixel is
0.25°) and the point has a key; a point with none shows, dimmed, the bank it inherits: level before the first key, a smoothstep of the distance along the
curve between two keys, the last key's after it. Right-click "Inherit again (clear this bank)" clears it. Positive banks the road for a right-hand curve
(the outside edge up), as the CD's tracks do; the Point window says "bank: R 30.0°" or "L ...", or "level".

The limits (notes/dep59-banking-spike.md), in Problems, the Viewport and the column's colour:

- **amber over 25°**: built. The CD banks over 25° only in short stretches of three tracks, and the game measures the road's edge in plan, so at 25° the edge is
  about 10 % off (13 % at 30°, 18 % at 35°): on a banked curve the car can run over the inside line. Drive it.
- **red over 35°**: the track is not built, as with a red curve; Build refuses it naming the node. 35° is the CD's own most (TR4 banks 34.5°), and 35 itself is
  amber. The generator takes up to 35° on the editor's nodes (`TRACK_GEN_BANK_MAX_DEGREES`); a `track new` layout still 20°.

In `trace.json` the bank is `bank_deg` on a key, a field of version 3: a file with a bank is written as version 3, and a version 2 file's `bank_deg` is
not read. A value that is not a number, or outside -60..60, refuses the file naming the point:

```json
{ "version": 3, "width": 40, "points": [[0,0],[0,60],[0,120],[0,180],[0,240]],
  "keys": [ {"point": 1, "bank_deg": 0}, {"point": 2, "bank_deg": 30.0}, {"point": 4, "bank_deg": 0} ] }
```

## Road keys: the road picture

The Road profile's **Road picture** row sets the texture the road itself shows from the selected point until the next point that sets it: Default (the track's
usual road) or one added in Pictures > Add road texture. It changes the road's surface, not the shoulders or the
ground; a 1+2 or 2+1 stretch keeps its lane markings. The game keeps one picture per 4 nodes, the one at their first node.

In `trace.json` it is `road_picture` on a key, a field of version 8: the number of the texture's folder in `stage1/art/day-english/c0/` (0 = Default, at most
84). A file with one is written as version 8. Build refuses a number the project's art does not have, naming the segment.

## Sky: a whole track's Sky tab

On the **Look** step of a **Whole track**, the **Sky** tab (beside Pictures and Track masks) edits the sky of one stage, picked with the stage switch: how far down the
horizon picture sits and how tall it is, the 3D sky ring (on or off, its radius, height and offsets) and the midday tint (an added track races at midday). A value is
saved in `stage<n>/info.txt` when its box is left, the comments and the other lines kept. **Put it back** returns the file to what it was when the tab first read it,
**Read again** shows what another program saved. The two sky colours have no box: the game fills the sky from the horizon picture. The format is in
[modding.md](modding.md), "The sky".

## Light: the Light step

The bar's **Light** step opens the Track light window on the project's own file, `light/track_light/<NAME>1.txt` (`<NAME>` is the track's internal name, the format is
[track-light.md](track-light.md)); the first open makes it from the game's defaults. Save writes it, with the project's Save too. Build puts it in the track's piece, so
Drive and the race show it (Restomod). A build is refused when a line names a point the road no longer has; the message gives the line.

A **Whole track** has one file a stage (`stage<n>/light.txt`), chosen with the stage switch, and its own **Drive** button with a weather choice: it saves the light,
builds the track, installs it into a scratch player folder and drives the stage shown, following every edit while the game runs.

## Drive: the Drive window

The **Drive** window (a tab beside Problems; on a whole cloned track, on its Card step) runs the game on the open track. **Drive** builds the piece (as Build does), installs it into a
scratch player folder of its own (never yours: your player folder and its `mods/` are not touched), and starts the game in its window on the piece as a time
trial. **Stop**, or closing the game's window, ends it; the scratch folder goes with it.

- **Car**: the game's car menu, in its order; the first is the default, and the last one picked is kept in the editor's settings (`track-editor.ini`,
  `[StudioSettings][Editor] DriveCar=N`, the menu's number).
- **Look**: the same switches and resolution as the car's Drive window (`race_look_controls`, `editor/race_look_ui.cpp`), all on by default.
- A track with a red problem, or too short for a stage, is not run: the window says the Problems' text. No game found says what to do, as Install does.
- The install runs in the background: the state line says «Installing...» and the editor goes on; then the game starts. **Install (U)** in the Project
  window does the same (an «Installing...» line with a **Stop**); while either installs, Build waits (the installer reads the zip) and nothing else installs.
- The state line says what the game's own log says of the piece while it runs (`track piece: <id> is track N`, or why it refused it). The game's log is
  under a folded header.
- Not in this version: a in-game photo at the selected point.

Headless: `--test-drive` does the same and waits (60 s at most) for the game's line on the piece, prints it, then stops the game. `--race-off` and
`--race-scale` set the look, as for `--race-photo`; `--cd DIR` names the game's files.

The **Card** step of a **Whole track** edits its name, author, description and licence. Each box is kept as soon as you leave it, in the project and the built track, so there is no Save to press; a name the menus cannot show is not kept, and the line under the boxes says why.

**A/B with the original** (the **Card** step of a **Whole track** cloned from the CD): the game's photo of your track at the picked node, then of the

**Check** in the bar of a **Whole track** builds the track and says whether the game takes it: **No problems**, or the count in red with the reason in Problems. Drive and Live view build it too and update the same answer.
CD stage or circuit it was cloned from at the same node, with the Drive window's time of day; one window flips between them (**Space**). Both are taken
from the bumper with the same car and without the HUD, so an untouched clone gives two identical pictures. Headless: the steps `ui-click:kit_road_ab,ab`,
then `print-ab` and `print-ab-diff` (how many pixels differ).

## Drive from a point of the road

On a track made from scratch, **Drive from here** in the **Node** window runs a time trial from the selected point, with the car of the **Drive** window; on a stage the car is kept inside the raced part.

## Live view: the track in the game while you edit it

The **Live view** tab beside the top view (a track project) shows the game's picture of the open track. **Start** builds the track, installs it in a scratch player folder and runs the game with no window of its own; the picture follows the selected point. A click on the road, a fence or an object in the picture selects the point there, and the view goes to it. Drag the picture to look around the selected point, drag with the right or middle button to move the view, and turn the wheel to come closer or go back. **Follow the point** returns the camera behind it. **Shift** and the wheel go along the road instead, one road node (about 4.8 m) a notch, up forward and down back: the camera goes behind the node as **Follow the point** does and the car to the middle of the road, straight; a circuit goes round and a stage stops at its ends. **Next camera** steps through the game's cameras behind the selected point. The picture has no car unless **Show car** is ticked; the list beside it picks which car, and the view starts again with it. The car stands at the selected point, in the middle of the road, with the camera behind the point or turned; **across the road** moves it up to 10 m to either side, **turned** turns it where it stands, and **Straighten** puts it back. The row below picks the **time of day**, the **weather**, **Mirror** and **Rally** (shaded when the track has no rally art, as a track drawn in Studio): the time changes at once, the others start the view again at the same point. A time chosen in the Track light window is taken here too. A change to the road shows as you make it (at most every 50 ms while you drag); the light is made again when you let go, or after 0.3 s without a change, and "light updating" says it is still the old one. A copy of a CD track and an imported one have the tab too, shown as built: a slider or **Shift** and the wheel move along the road, the mouse moves the camera the same way, **Follow the road** goes back to the view along the road and **Show changes** builds it again. **Stop**, closing the tab from the Window menu or opening another project ends the game and removes the scratch folder. If the game ends by itself the tab says why, with the last lines it wrote, and offers **Restart**. No file is written while it runs. It needs the game's files, as Test drive does.

A **copy of a CD track** and an **imported track** have the tab too, beside their card. It shows the track as **Deliver > Zip** builds it, from behind a node of its road: the **along the road** slider moves it, and a click in the picture goes there. **Show changes** builds the track again with what was edited since. The camera is not dragged here, and a copy with several stages shows the one picked on the Card step.

## Preview

The **Preview** window (a tab beside Masks and Drive) shows each texture of the car file as the race has it: the game's own code (the fixed black of the masks, then the paint) runs on a copy of the car file with this project's masks in front of the game's, and an unsaved mask edit counts as if it were saved. Pick the paint from the card's `paints=` (a car you drive; a traffic or police car has none: the race does not paint it). It updates by itself when a mask is edited or saved, a paint or its colour changes, (not while a pencil stroke is going).

The bank's palette is taken to 6 bits a channel, as the race loads it. Not applied: the track's light and the screen palette's nearest-colour snapping (the Model window's *In race* view shows the snapping). Instead Preview counts the distinct colours of the body and says how many the car's entries in the race palette (23 of its own, 72 shared when several cars race) cannot hold: the rest will look like their nearest. Texels that name one of the race's screen entries (0xfa-0xfe) are hatched, and 0xff is a chequer. Headless: `--paint N` shows the card's N-th paint.

## Changes from the game's masks

At the top of the **Masks** window of a project made from one of the game's cars (Edit tweak > Car), **Changes from the game's masks** compares each `*_mask.png` of `car_masks/<folder>/` with the game's own copy, `data/car_masks/<folder>/`, the one the export started from: *unchanged*, *changed* (how many texels, and which classes gained and lost them), *new* (only the project has it) or *missing* (only the game has it). Masks are compared as classes, so a file written again by another picture editor with the same texels is unchanged; backups with an extra dot in the name (`frnt.before-1650_mask.png`) are left out, as the export leaves them. **Refresh** reads the files again; **Copy the changed list** puts plain text on the clipboard (the folder, then a line for each changed file with its texel count and classes, each new and each missing file, and how many are unchanged) for pasting into a hand-over. Read only. Headless: `--changes` prints the same text.

## Masks window: the list and the mask view

The **Masks** window (a tab beside Drive and Preview) is the one place for a car's masks, and it never paints them: masks are painted in an external editor, in the car kit's PSDs (the `mask` layer of a texture's PSD, `dash.psd` for the dash), and the window shows the result and reloads when the file changes. From the top: the project's changes from the game's masks and Update masks from PSD / Check dash (below), then **a row for each texture of the car file** with its size and the state of its mask, then the picked mask over its texture.

- The state is *in sync* (the PNG is as new as its PSD), *PSD newer* (the PSD was painted after the PNG: Update masks from PSD makes it again), *PSD found, no mask yet*, *PNG only* (no PSD found to compare with: the PNG is the source; a car kit's texture with its PSD in `art-source/textures/` reads *in sync*) or *no mask* (a texture the car has no mask for: its row is greyed).
- **Create dash PSD** (any car kit with no `art-source/masks/dash.psd`, clones and imported cars included): writes it from the car's own cockpit, or its donor's, with the layers `dash` (the dashboard, locked) and `mask` at 50 %. The mask starts as the car's night lighting today: its `dash_mask.png`, or, when it has none, the two dials. Paint it (the colours are in [modding.md](modding.md#dash-masks)); Studio converts it back by itself. The wheel and the wide sides are not in this PSD.
- **Update masks from PSD** reads the car's PSDs with Studio's own reader (nothing to install: no python, no psd-tools) and writes the mask PNGs, the dash's too when the folder has a `dash.psd`; it replaces the masks only when every PSD was read, and names the PSD that could not be read otherwise. A `.psd` with a second dot in its name (a backup) is not a PSD of the car. The PSDs are never written.
- Click a row: the mask is drawn over the texture, each class in its legend colour, with an Overlay switch, an Opacity slider and a switch per class. Zoom with the slider, the keys + - 0 or the wheel; move with the right or middle button.
- A mask whose size is not its texture's says both sizes: the game scales the mask to the texture (nearest neighbour), so the Studio shows it scaled the same way.
- **In-game photo** runs the game on the masks and shows the picture in the Drive window.
- Studio never writes a mask file from this window.

Headless: `--mask NAME` (`side`, `frnt_lo`) opens a mask; with `--shot` the picture is the window. (`--mask-rect` and `--mask-save` are gone.)

## Headless run

For a smoke run (no window events, no sound):

```sh
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_RENDER_DRIVER=software timeout -k 10 60 ./build/native/tnfs-track-editor PROJECT \
    --frames 3 --save --build --shot out.png
```

`--install --game ./build/native/tnfs --user SCRATCH` runs the game's installer into a scratch player folder; `--test-drive --game ./build/native/tnfs --cd original`
runs Drive (see Drive). `--select N` selects control point N first
(for a picture of the Point window). `--edit` adds a point first (something unsaved) and `--ask quit|new|open` asks for that action, to show the question
of the unsaved changes.

## What is missing

- A track with an unedited sky has a generic INFO: lines 9 and 10 (the sky colours) are a plain blue and the other lines zero. It differs from the template's, so the game reads it at midday like any edited INFO. Ticking the ring with its numbers at zero draws nothing new.
- The width and the bank are per road key (see Road keys); the heights are per control point (the slope tool).
- The install was not run end to end in this version: it invokes the game's `--install`, which needs a built game.
- The 3D free-flight view and scenery editing are later phases.

## The log
Studio writes `logs/studio.log` in its settings folder, one file per run, kept as the game keeps its own (4 MB a run, 20 MB and 50 runs in all, a run that did not end kept as
`studio-unclean.log`). It holds the version and system, where the game, its files and the workspace were looked for, every status message, and each action (open, close,
save, build, drive, install) with its result, a refused one with its reason. The home folder is written `~`; no file contents. The Log panel has **Open the log folder**;
attach `studio.log` to a bug report.

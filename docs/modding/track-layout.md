# Making a track from a text layout

`tnfs-studio track new LAYOUT --template SLOT --out DIR [--stem NAME]` builds a point-to-point track (a stage, like
Alpine, City and Coastal) from a few lines of text. The TRI is generated; the INFO and the FAMs (road textures and
scenery objects) are copied from the template slot, so every texture id stays valid. Add `--piece --id ID --stem STEM` to make a track piece the game can load (below); `--generic ART.FAM --piece` takes the port's own template and an art file instead of a CD slot ([../modding.md](../modding.md), *Adding a track*).

```
# comment
section SEGMENTS [turn=DEG] [grade=PERCENT] [bank=DEG] [width=VERGE]
```

- `SEGMENTS`: length in terrain segments (4 road nodes each, about 6 units per node). 8..599 in all.
- `turn`: total heading change over the section, positive to the right (at most 8 degrees per node: a layout's terrain is not turned; the track editor's road may turn up to 16, `docs/track-editor.md`).
- `grade`, `bank`, `width`: the value reached at the end of the section; the generator ramps linearly from the
  previous section (start: 0, 0 and the template's verge). A key left out keeps the previous value; `turn` does not carry over.
  Ranges: grade ±30 %, bank ±20 degrees, width 8..120 (the half road width in the node's verge byte, 16 terrain units each).
- Heights follow the grade, so a closed circuit is not made (the generator writes a stage: `circuit_segments = 0`).

What is written, from the node fields found on the CD (the formulas are checked against TR1 and AL1 in
`tests/test_track_gen.c`): position advances 395000 per node along (sin h, grade, cos h); `slope` is atan(grade) and
`slant_a` the bank, both 14-bit angles (0x4000 = full turn, negative values wrap); `orientation` is the heading;
`z_orientation`, `slant_b`, `x_orientation` are cos h·cos b, -sin b and -sin h·cos b times 32767. The cross-section of
each terrain strip is the template's strip 10, with `right[0].x`/`left[0].x` moved by 16 per unit of width change.
The scenery placements of the template are dropped (they name template nodes); add some in `scenery.tsv`
(`tnfs-studio unpack` / `pack`).

To play it, make it a piece: a changed TRI in a mod's slot is not given to the game (`--mods` serves no file that changes a race), and the piece is a track of its own. In Restomod, in a scratch `MYUSER` folder:

```
tnfs-studio track new loop.trk --template AL1 --piece --id my-loop --stem MYSTAGE --out build/loop --data original
mkdir -p MYUSER
printf 'profile=restomod\n' > MYUSER/port.cfg
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy tnfs --user MYUSER --data original --mods build/loop --drive my-loop --racers 1 --screenshot out.ppm
```

`--drive` takes the piece's `id`. To install it and put it in an edition, follow *Try your piece* in [../modding.md](../modding.md). `tests/track_new.sh` walks the pieces made from two templates, from the first node to the last.

## A track kit

A kit is the flat sources of a track piece made from one of the CD's tracks: a point-to-point one, Alpine (`AL`), Coastal (`CL`) or City (`CY`), with all three stages, or a circuit (`TR1` to `TR7`), with its one ring as stage 1. A circuit's card says `kind=circuit` and the lap set the CD races it with, and takes no `traits_from`. `core/formats/track_kit_paths.h` is the one place that spells its folders:

- `stage<n>/road/`: the stage's `.TRI` as tables (road nodes, scenery placements, terrain).
- `stage<n>/art/day-english/`, `day-german/`, `dusk/` (dawn and dusk), `mirror/`, `rally/`: the art banks, their pictures as PNG.
- `stage<n>/info.txt`: the INFO file. `stage<n>/light.txt` and `masks/`: the port's light and light masks.
- A kit of `TR1` also has `stage2/` (and `base/2/`): TR5's road and art, the road Rusty Springs' rally runs on. The piece carries it as its files of stage 2 (`<STEM>2.TRI` and the rest), and a race with Rally on runs there. Studio shows the two as `Road` and `Rally road`, edited the same way, and Drive on `Rally road` races it with Rally on. Any circuit piece with a whole second road is read the same way.
- `base/<n>/`: the files the tables and pictures are laid over. Do not edit them.
- `mod.ini`: the card of the piece; `studio/origin.ini`: the track the kit was made from.

```
tnfs-studio track kit --from CL --id my-road --stem MYROAD --out KIT
tnfs-studio track build KIT
```

`track kit` writes into an empty folder. `track build` makes `KIT/build/piece/` (the piece as the game installs it) and `KIT/build/<id>.zip` from the kit alone. A table or picture you did not edit gives the CD's bytes again, under the new stem. A kit holds the CD's data: it is yours to work with, not to publish.

`stage<n>/reshape.tsv`, written by Studio or by hand, moves a stretch of the road without adding or removing nodes: a `first at last dx dz` header and a line an edit, tab separated. The nodes `first` and `last` stay, the node `at` moves `dx`, `dz` metres and those between follow; the scenery and terrain follow the road, and `track build` applies the list to the built TRI (the tables keep the base's nodes). A line may end in three more numbers: metres up, degrees more bank (positive lowers the right side) and metres more road, reached at `at` along the same curve. The build refuses a move that spaces nodes outside 4 to 10 m or bends the road past the limits, or makes it steeper than 65 %, banked over 35 degrees or narrower than 2 m or wider than 30 m, and names the node. On a curve the move makes much tighter it lowers the computer drivers' speed, unless you set that segment's speed yourself in `road/brightness.tsv`. A line `width FIRST LAST METRES` (tab separated) sets the nodes `FIRST` to `LAST` that wide, 2 to 30 m, easing into it over 8 nodes on each side; a later line wins, and an edit's width adds to it (32 such lines at most).

The same file takes two more kinds of line, under the same header, that change how long a stage is (not a circuit): `cut<tab>node<tab>nodes` removes `nodes` nodes from `node`, and `insert<tab>node<tab>nodes` puts a second copy of the `nodes` nodes before `node` there. Both numbers are multiples of 4 (whole segments), the first segment cannot be cut, the stretches must not overlap and the road keeps 8 to 599 segments. All node numbers are the base's, the `first at last` lines apply first, and the road after a splice moves as one piece onto the join, climb and all. The built `light.txt` and places lines follow the new numbering (a range keeps what is left of it, one all cut goes); scenery on a cut node goes. A repeated stretch brings its objects, lamps and light ranges (such as a tunnel's) with it: objects as far as the road's 4096 allow (the Studio says how many did not fit), light ranges as long as a time of day has room for them (64 lines of a kind; past that the copy stays unlit).

In Studio, **Save** and **Discard** work on a clone as on a track made from scratch: a change marks the track unsaved, Save keeps it, and Discard on the way out puts the files back as they were at the last Save (kept until then in the kit's `.unsaved` folder, which no zip or copy takes).

`stage<n>/redraw.tsv`, written by Studio or by hand, draws a stretch of a stage's road anew (not a circuit): a line `redraw FIRST LAST X Z ...` keeps the nodes `FIRST` and `LAST` (a segment's first node, at least 8 segments apart) and lays a new road between them through up to 16 points, `x z` in metres. The road gets as many segments as its new length takes, keeps the cross-section it had at `FIRST`, and scenery inside the stretch is dropped; on its curves the computer drivers' speed is lowered to the curve's; the built `light.txt` and places lines past it follow their nodes. Node numbers are the base's, the move lines of `reshape.tsv` apply first, and a `cut` or `insert` may not touch a redrawn stretch. The build refuses points that bend the road past the limits or space its nodes outside 4 to 10 m. On the **Layout** step, **Draw stretch anew** takes the picked stretch of 32 nodes or more: click the plan where the road should pass, **Apply**, and confirm; **Take new drawing away** and **Undo** bring the road back. The Studio draws the redrawn road as the thin green line, and its Light step and test drives number the nodes as the build does.

The same file takes a `mirror FIRST LAST [lr] [fb]` line, which lays no new road: the stretch's own bends turn the other way (`lr`), come in the opposite order (`fb`), or both. It keeps its length, its heights and its first node, and the road after it is carried with its new end as one piece. As with a redrawn stretch, the terrain inside is generated anew and its scenery and lamps are not kept. In Studio, **Mirror L/R** and **Mirror F/B** in the Points window do this to the picked stretch (32 nodes or more); the same button again takes it back.

In Studio, a **Whole track**'s Card step writes those move lines: pick a stretch of 5 nodes or more and drag the round handle in its middle. The plan draws the road as the list moves it, **Undo** takes a drag back, a second drag of the same stretch adds to its line, and a move the build would refuse is refused with the node in the status line. **Repeat stretch** and **Cut stretch** on the same step write the `insert` and `cut` lines for the whole segments the picked nodes touch, and **Take cut or repeat away** removes those touching the pick. **Drive from here** runs a time trial on the stage from the first picked node (a node before or past a stage's race is brought inside it), with the car of the Drive dialog, so that an edit can be checked without driving up to it; such a run does not mark the project Tested. The plan keeps the base road's nodes, which is what the tables use: it colours a cut stretch red and a repeated one violet, and draws the road that will be built as a thin green line. It also shows where the light file and the places file put something on the road: a wide blue band for each tunnel and a yellow dot for each lamp. Its Layout step has the **Road profile** window as a tab beside the Distance strip: shoulder, barrier, barrier kind, ground, lanes and fence for each side of the picked stretch, and the road property, low fence and fence picture; a value typed there is set on every node of the stretch. Under the Distance strip's height profile a bar row for each of those values shows the runs of one value along the road; a click on a run picks its nodes.

In Spirited Drive Studio, **Clone… > Track > Whole track** makes a kit of Alpine, City, Coastal or one of the circuits in the workspace. Its window says what it is; Drive builds it. Deliver > Zip builds it, shows what the zip to share will hold and writes `build/<id>-<version>.zip`, with none of the CD's files in it ([mod-format.md](mod-format.md)). Its **Look** step lists the pictures of each stage and art bank, opens one in your picture program and puts the original's back. **Make texture PSDs** writes a PSD for every road and roadside texture of the stage into `stage<n>/art-source/textures`: its `texture` layer is the picture, its `mask` layer the headlight reflections. Saving a PSD makes the day pictures (English and German) and the mask PNG again, with the kit open or when it is built; a texture you did not paint keeps the original's pixels. A picture you replace or revert in the window goes into its PSD too, and the PSD before is kept beside it. Its **Track masks** tab shows each stage's reflective masks over their textures: **Create PSD** writes the texture's PSD, and a saved PSD makes the PNG of `stage<n>/masks` that the build takes. Mask PSDs of an older kit (`stage<n>/masks-psd`) are copied into the texture PSDs; the old files stay. The tables are edited as files, in the stage folders. Its **Light** step is the Track light panel on each stage's `stage<n>/light.txt` (a stage with none gets one with the game's own light); Drive builds the kit with it.


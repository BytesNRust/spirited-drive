# Track light file

In Restomod '26 the light of a track is one text file, `data/track_light/<TRACK>.txt` (`CY1.txt`). A mod can carry its own copy: `<mod>/track_light/<TRACK>.txt` is tried first. The file holds the **facts** of the track (where its
tunnels and halls are, whether it snows) and then **one block for each time of day** (A dawn, B day, C dusk, N night). The light rows are not stored: they are made when the track loads, from its terrain and tunnels, and a
block says only what is retouched. A track with no file has its light made in code with no retouches. A track imported from Need for Speed III or High Stakes is written one: its `paint` lines are the baked light of the disc's vertices, for dawn, day and dusk. Stock '96 and Restored '96 do not read the files at all.

A line the game does not understand refuses the whole file, with its line number in the log (`track light: <file> is not well-formed (line N), the light is made as before`): a bad file never half-applies.

## Grammar

`#` starts a comment; blank lines and indentation mean nothing; a word is a word (`50left` is no line). The first line with a word is `track STEM`, the file's own track. Facts come before the first `time`; a fact after it is a bad
line. A time appears at most once; a time with no block is the made light with no retouches.
Where it does not rain or snow (and the road stays dry) is set by the `tunnel` lines: a file that has some is the only source of the roofed stretches, a file with none leaves the road's own tunnels and galleries. A hall (`lit`) is roofed too and adds to either. Node numbers are inclusive, 0 to the track's last node (the number of nodes is the track's, the file does not say it).

    track CY1
    tunnel 1064 1171            # a tunnel (the same at every time of day)
    tunnel 1064 1171 gradient 5 # the light inside each mouth falls over 5 nodes (0: a straight cut; 1..8; 3 when the line has none)
    tunnel 1 62 lit             # a hall: a roofed straight lit by its own lamps (TR7's steelworks)
    snow 0                      # snow 1: the track's rain is snow
    snow_map FROM TO            # a snowy track's road art: texture slot FROM is drawn as slot TO
    over_made                   # the lines go over the made light, which stays (tones, tunnels, walls) as with no file: an imported track's; `lamp` lines, if any, take the place of its own pools

    time A
      sun 150 20 55             # AZIMUTH ELEVATION SHADOW (degrees, degrees, percent of light left in full shadow); a part may be -
      tunnel_look 104 ff5a0d    # no nodes: the default look of the time's tunnels: light in percent of the open road's light at that node (100 = the road as it is outside the tunnel, no cap) and the colour they are cast in
      tunnel_look 1064 1171 90 lamps 220 reach 2
    time N
      tunnel_look 115
      lamp 130 150 ff2000:80 8
      brightness 852 943 60 left
      tone 10 20 p2 p4 ff8000:50
      rows 5 6 255 255 255 255 255 255 255 255 255 255 255

| line | meaning |
|---|---|
| `sun AZ EL SHADOW [REACH]` | the time's sun (at night the moon). Read and kept; the generator uses it where the sun's shadows are on. Every number is finite (`nan` and `inf` are refused). |
| `tunnel_look [A B] [LIGHT] [COLOUR] [lamps S [COLOUR]] [reach R] [walls P]` | how the tunnels look at this time. Without `A B`: the default look of every tunnel with no look of its own. With `A B`: those nodes, which must lie inside a `tunnel` fact. LIGHT = percent of full light inside, COLOUR = `RRGGBB[:strength]` or `r/g/b`, `lamps S` = the lamps' strength in percent (0..1000), `reach R` = the pools' reach in nodes (0.5..4). What a line leaves out comes from the default look, and then from the code's. A hall takes neither Light nor Colour from the default look. Its `lamps` and `reach` act only on the pools under the track's tunnel lamp textures, so where it has none (CY1, CY2, CY3, TR3, TR4 and a track with lamp marks have some; TR7's steelworks has none) they change nothing. A `tunnel_look A B` with a LIGHT or a COLOUR over a hall's nodes makes them a plain tunnel with that look. `walls P` (50..400, 128 when no line says) is the walls' and ceiling's light as a percent of the road's, the default look's for every tunnel of the time or a tunnel's own for its nodes: 100 makes walls and road the same. |
| `lamp NODE PERCENT [COLOUR[:S]] [RADIUS] [STRIP]` | a street lamp or any light: its light in percent (1..1000), its colour (the warm street lamp's when none) and radius in nodes (1..64). STRIP (last word, as in `brightness`) is where across the road it stands: the mean place of those points of the row; with none it stands at a scenery post of its node, else at the road's centre. Allowed at every time. `inside` (the last word): the lamp stands under a tunnel's roof; with the second light engine its light is not cut at the mouth (without it, a lamp reaches into a tunnel only by the mouth, at least 2 nodes in). The old engine ignores the word. Studio's Add lamp writes it on a tunnel's node. |
| `brightness A B PERCENT [STRIP]` | the light of those nodes times PERCENT (0..1000) on the strip (the whole row when none). |
| `tone A B [STRIP] RRGGBB:PERCENT` | a colour cast on the strip (exact: a polygon takes it when its four corners have it). 16 different tones a time at most. |
| `rows A B p0..p10` | the hand override of the made rows of those nodes (11 values, 0..255). A time's `rows` lines may write each node of the track 64 times in all (a longer file is refused at the line that passes it). |
| `paint NODE o0..o10` | the painted layer: offsets (-255..255) added to the 11 values of the node's row after `rows` and `brightness` (clamped to 0..255), so a point at 0 can be lifted and the made light (the sun) still moves underneath. One line a node; a later line of the same node replaces the earlier. |

STRIP is `pA pB` (the points A..B of the row's 11, inclusive; `pA` alone is one point), a list in one word with commas and no spaces, `p1,p3,p7` (any points, in any order: the ones that are not a run), or a word: `right` = p1..p5, `left` = p6..p10, `road` = p0 p1 p6, `all` = p0..p10. Point 0 is the centre, 1..5 a chain to the right,
6..10 one to the left.

A tunnel's `gradient N` (Studio: the Tunnels table's Gradient column) grades the light at both mouths: the nodes outside the portal keep the open road's light, and inside it falls node by node over N nodes, the d-th node in (d = 0 .. N - 1) at (d + 1) / (N + 1) of the way from the open road's light to the tunnel's look (a zone's own look if it has one), the same at both mouths and in both directions; the tunnel's colour goes with it when it is the time's (faded by the same share), and stays whole on every step when the tunnel has a colour of its own (a `tunnel_look A B` colour); the road's own rows are the light of the tunnel (its road is the open row, no cap) and the walls are the road times the tunnel's `walls` word, its own or the default look's (1.28 when neither has one), its difference from 1 coming in over the gradient's steps by the same share as the light (whole only past them); the open road darkens over the N outer nodes toward the tunnel's road surface: each mouth takes the brightness of the tunnel's road texture over the open road's (computed once at load, never above 1), and the node e out of N is scaled by 1 - (1 - ratio) (N + 1 - e) / (N + 1), so the picture and the car meet the tunnel with no step at the portal, and the corner of the road's last polygon on the tunnel's first node takes the light at which it looks as the tunnel's own polygon does there (gradient 0 has no outer nodes: nothing); a tunnel shorter than 2N nodes
meets in the middle. It acts on the tunnel's polygons (road, walls, ceiling) and on the car, not on the headlights' pool or the tunnel lamps; each step is a scene tone slot (16 slots a time with the `tone` lines and the zones' own
looks: N steps for each distinct look; when they do not fit the tunnels keep the straight cut and the file is not refused). 0 is the straight cut of the earlier files. A hall (`lit`) has no gradient. Only Restomod, whose light it is, shows it.

Order of application: the made rows (terrain, tunnels, the looks) -> `rows` -> `brightness` and `tone` in file order -> `paint` -> the `lamp`s lift the row. A car reads the row by its lane after `brightness`, `tone` and `paint` and before the
lamps' lift. At most 64 `tunnel_look`, `brightness` and `tone` lines in a time and 2048 `lamp` lines.

## What decides what

* A tunnel whose lamps are written at `lamps 0` is an unlit tunnel: the car in it has the same light on every node. With the lamps at any other strength (or not written, the default 100) the car keeps the alternation of the tunnel's lamps, its light dropping to 75 % on every second node (40 % in the exe-faithful level 0). The setting is per time and per tunnel: a `tunnel_look A B ... lamps 0` line unlights only those nodes. A hall always has lamps.
* The car in a tunnel takes 100/128 of the tunnel's Light, so it is darker than the road around it, and its alternation under the lamps is whole from a written Lamps of 67 up (below that it fades with them).
* At night a `reach` written without `lamps` narrows the pools on the road and the walls, not the car's: the car takes the tunnel's lamps at the code's reach, as in 0.21.0, so it is not dark between two lamps (CY2).
* Light %, Lamps % and Walls % each do one thing: Light is the light on road, walls and ceiling; Lamps is the pools under the lamps (and the car's alternation), from 0 up, and never darkens; Walls is the walls and ceiling against the road. An empty Lamps is 100.
* The car's headlights light a file's tunnel at any time of day as they light the open road at night: where the pool reaches, the light is L + (1 - L) x beam, L being the surfaces' own, so it shows in a dark tunnel and adds little to a bright one. By day the darkened road just outside a mouth takes it too, ahead of a car only.
* At night, what the headlights do not reach of an unlit tunnel is the open night's dark (after the city's lift) times the tunnel's Light % (its own row's or the default's), easing in over the mouth's gradient steps: Light 100 is as dark as outside. A lit tunnel does not change.
* The made rows of the day and the dusk fall to the tunnels' look only inside tunnels; the road points are full light outdoors.
* In a tunnel that has its look written (`tunnel_look`), the time's tint is taken back at dawn, day and dusk: the walls, the road, the lamps' pools and the car in it keep the time's mean brightness and lose its hue, so the line's COLOUR is the only tint inside (the palette has few colours, so it comes close to neutral, not exactly). At night the night's tint stays. The open road is as the time has it.
* `TNFS_TRACK_LIGHT_FILE=0` ignores the files (the code's light only).
* What the file does not hold, the settings still decide: the night lift, the lamp pools' brightness (`city_lift`), the headlight beam.
* The weather (fog, rain, storm, snow) is chosen for the race, not in the file.

## The fingerprint test

`tests/track_light_fingerprint.sh` hashes the light the game makes for each of the 16 tracks at each time of day (SHA-256 of the rows, tunnel flags, halls, lamps and looks) against `tests/track_light_fingerprint.txt`. A change of
a file or of the generator that changes a light shows there; one that is meant is written in the same commit with `UPDATE=1 sh tests/track_light_fingerprint.sh <tnfs> original/`. It needs the CD's data (`original/`).

## The Studio

The **Track light** window of `tnfs-track-editor` edits these files (editor/light_track.h is its model: a file that was not changed is written back byte for byte, and a change the game would refuse is not
made, with its reason in red). Open it from the main menu: **Retouch an original...** > the **Track** tab > a track's row > **Open** (the list of the game's 16 tracks; Open puts the track in the workspace from the game's files the first time and makes its tweak, see `originals-workflow.md`). (`--ask light --light-dir DIR` opens the window on a plain folder of light files, with a **Light folder** / **Choose...** row
instead of the original track's.) What the window has, top to bottom:

* **Track** and the four moments **Dawn / Day / Dusk / Night**; changing the track with unsaved changes is refused ("Save or Revert before another track"). **View** (Bumper, Dash, Chase near/mid/far, High) and **HUD**
  are the photo's camera. **Photo at node**: the slider, **-10 -1 +1 +10** and a typed node.
* **Drive** (and **Stop drive**) with the weather (Clear, Fog, Rain, Storm): the game in a window of its own on this track, moment and node, following every edit without Save. It is always Restomod 16:9 at
  your own render scale (File > Settings of the game: 1, 2 or 3; when you have not set one, 2, or 1 on a machine with two logical cores or fewer) with every effect on (lamp halos, soft shine, reflectors, headlight beams, sun_shadow, light effects), whatever the person's own settings say. It is the game's time trial (`--type 0`): your car alone, with no rivals, no police and no traffic. The drive plays no music: Studio starts it with `TNFS_MUSIC=0`, which sets the game's music setting off for that run only (your own files are not touched).
  On the nine stages (AL, CL, CY) the car is put at a node from 12 to the race's last node minus 3 (the game runs no car before node 12 or past its race's end, nodes − 181): a node outside is brought to the nearest one, and the status line says the node used. Circuits have no limit. The photo shows any node.
* Below Drive, six sub-tabs: **Sun** (**Moon** at night), **Tunnels**, **Lamps**, **Brightness**, **Tone** and **Rows**, each but Sun with its number of lines when it has any. What is above them stays in place; the open tab's content scrolls under them.
* **Sun** (**Moon** at night): the compass and three sliders, **Direction**, **Height** and **Shadow strength** (100 = no shadow). The box to the left of each slider turns it on; unticked it shows
  "auto: N deg" (or "auto: 55 %"): the generator's own value for this moment, which is where the slider starts when you tick the box. Without a `sun` line the generator's sun stands at 90 (Dawn), 180 (Day),
  270 (Dusk) and 0 (Night) degrees, 15 / 50 / 12 / 12 degrees high, with a shadow strength of 55 % (100 at night: no shadow); the shadow only falls where `sun_shadow` is on (the default in Restomod).
  A sun with all three unticked is no `sun` line.
* **Tunnels**: one row for each `tunnel` fact (and one for each `tunnel_look A B` over some nodes inside a tunnel, "inside"): **Remove**, **From**, **To**, **Kind** (tunnel / hall; a fact of every moment) and the four moments,
  **Dawn**, **Day**, **Dusk**, **Night**, each with that moment's look of the row. **Show** (Light % / Lamps % / Reach / Colour) picks which value the four columns hold, and the open moment's column is tinted. An empty cell is
  inherited from the **default** row, and the row's cell, from the code; a hall has no Light % or Colour. To give a value to another moment, type it in that moment's column. Moving From / To takes the row's looks of all four
  moments with it, and **Remove** takes the tunnel and its looks of all four (both all or nothing: the game's rules refuse them as a whole). **Add tunnel** adds one from the photo's node to 50 nodes on. **Lamps % = 0** is an unlit tunnel:
  the car there does not blink (see What decides what).
  **Snow track** is the `snow` fact (of every moment): the track can be raced on snow. Tunnels and `snow` change how the track drives, so on an [added track](modding.md) they are part of its print: a change to them starts its records anew. Under it are the `snow_map` rows (**Add snow texture**, **Remove**): in the snow, the road texture slot typed on the left is drawn as the slot typed on the right (0..143).
* **Lamps (N)**, like the other lists, takes the photo to a line's node when its node number is clicked (a tunnel's, Brightness's or Tone's From or To too): **Add lamp** at the photo's node; per lamp **Remove**, **Node**, **Light %**, **Colour**, **Radius** and **Strip** (none, all, left, right, road: where across the road it stands).
* **Brightness (N)** and **Tone (N)**, the retouches, with **Add brightness** / **Add tone** (from the photo's node to 50 nodes on), the lines' numbers and the strip bar (in Brightness a line takes one row, with **Add brightness** above the list, its button saying the strip opens the bar, **x** removes it and **Copy** copies it; a click on a point 10 9 8 7 6 C 1 2 3 4 5 turns it on or off, so the points need not be a run; **All /
  Left / Right / Road** only set the picked points, which can then be changed one by one; the line under the buttons says the strip as the file has it, e.g. `p1,p3,p7`); **Remove** takes a line away. Tunnels, Lamps, Brightness and Tone are kept in the order of their first node: a line that is added goes to its place, and an edited one when its field is let go. The file's order is the order the game applies the lines in, so a Brightness does not pass one that shares a node and a point with it, nor a Tone one that shares a node (a node has one tone: the last line's): those stay as they are.
* **Copy to...** (on each Lamps, Brightness and Tone line): copies the line to another moment, or to **All others**; the menu marks each moment: nothing (the line would be added), "has it" (the same line is there) or "differs"
  (the same line with another value). A line is the same when its nodes and strip (a lamp: its node and strip) are, and its value is its percent (a tone's colour, a lamp's colour and radius). Nothing is ever replaced
  without asking: when a moment has the same line with another value a window asks **Replace** (changes those and adds the rest), **Skip** (only adds) or **Cancel**. A line that shares nodes with another of that moment
  is added all the same (the file's order is the order the game applies them in, so the result may not be what you expect: the detail says so). If the game's limits (64 lines a moment, 16 tones, 2048 lamps) would be passed at
  any moment, nothing is copied and the red line says which. The line beside Save says what was done, hour by hour in its hover, and the copied lines are tinted until the next change.
* **Rows (N)**: the made light of each point of the road, 0 to 255, for every node of the road (columns 10 9 8 7 6 C 1 2 3 4 5), in a list as tall as the panel that scrolls; the photo's node is marked and the list
  opens with it in view (and follows it when the panel moves the photo), and any node is edited without moving the photo there. The values are the ones the game made for the last photo of that
  moment; before one there is nothing to show. Drag a value (or double click to type it): the node gets a `rows` line of its own that replaces the made row, and the values not as made are coloured. **x** takes off every
  `rows` line over that node, a range as a whole. A click on a node's number moves the photo to it. **Copy to...** takes the node's line to another moment, and **Copy to the next [N] nodes** writes the node's values over the nodes
  after it as one line. `brightness` multiplies what the row holds, so a point made or set at 0 stays 0 whatever the percent: give it light here.
* **The band under the photo**: the light of the whole road, a cell for each node and point (rows 10 9 8 7 6 C 1 2 3 4 5, nodes along), grey as the value the file leaves: the game's made rows of the last photo of that time, then the Rows lines, then the Brightness lines, in file order, then the paint lines. Cells a Rows line wrote are outlined in orange, a Brightness line's in blue, a paint line's in green. The ruler above has the node numbers, the tunnels (bars) and the lamps (dots); a purple line runs down the band at each tunnel's mouths, and inside it a cell shows what the game draws there: that value x the tunnel's Light % (a gradient's steps included), in the tunnel's colour, at most 255; the tooltip says it ("Row 255 x tunnel 70% = 179"). Painting still edits the row. A lit hall with no look of its own is drawn as any road. In a tunnel a wall written 0 beyond a lit wall foot (64 or more on point 2 or 7) is no data: the game draws it lit, so the cell shows 255 x the Light % and the tooltip says "0 = no data, drawn lit". Walls %, tones, lamps, headlights and the night's darkness are not in the cells. The red line is the photo's node; with **Look** picked a click on a cell takes the photo there (in a tunnel it also opens **Tunnels** with that stretch's row marked) and a drag moves along. The wheel zooms about the mouse, **Whole track** shows the whole road.
* **The brush**: pick a tool above the cells and drag over them; it writes the time's `paint` lines. **Lighten** and **Darken** give a stroke up to its strength, once however long it stays on a cell; **Flatten** takes the cells to a value (a whole column of one point in one drag); **Erase** takes the paint out. The reach is ± nodes along the road and ± points across, **Soft** fades it towards the edge. The right button moves along while a tool is picked. Save keeps the paint, Revert drops it. A white frame shows what the brush would reach from the cell under the pointer. **Edit > Undo** (Cmd+Z) takes back the last change, up to 32: a brush stroke, or an edit of the lists (a line added, changed or removed, the sun); a number typed or a slider dragged is one change. **Redo** (Cmd+Shift+Z or Cmd+Y) makes them again, until a new change. **Select**: drag a rectangle of cells (or drag on the ruler for all the rows), then **Cut**, **Copy**, **Paste** or **Delete** (Cmd+X, C, V and Delete; Esc drops it). Click one node and Paste lands the copy from there, on the rows it came from, also at another time of day. Paste brings the values, written as paint; Delete takes the paint and the Rows values out. **Copy retouches to...** copies this time's paint and Rows lines to the other times of day, each marked "has it" or "differs"; where one is made differently it asks to replace or skip.
* **Save** and **Revert** (the file as it was read or saved), and, for an original track, the **Tweak** panel's **Deliver > Game repo...** (it lists what would change in the game repo's `data/`, the light file and the changed mask PNGs, and writes only on Apply;
  the repo's folder is asked the first time and kept in File > Settings...; Save first).
* **Light compare** (its own tab): **Off**, **Before** (the file on disk beside the edit) or **Four times** (dawn, day, dusk and night at the node).

The live mode `light_edit=1` in `port.cfg` (or `TNFS_LIGHT_EDIT=1`) shows in a race the node the car is at and the values there; **F10** holds the race where it is, and saving the light file in the folder given as
`--mods` makes the race read it again (that run keeps no records and no replays: a tunnel fact changes the grip).

### Files from before the open-tunnel scale

A file made before the tunnels followed the open road has its `tunnel_look` Light words in percent of full light (row 255). Run `python3 tools/light_tunnel_scale.py FILE...` once on such a file before it goes into `data/track_light/` (it multiplies each Light word by 100/255 and adds a marker line, `# tunnel looks: percent of the open road`, which stops a second run). A file with the marker is already in the new scale.

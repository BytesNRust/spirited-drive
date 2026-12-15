# Cloning a car or a track

A clone is a new car or track, with its own id and name, that appears in the game **beside** the one it was made from. The original is not changed. (To change one of the game's own so that yours replaces it, use **Retouch an original...** instead.)

In Spirited Drive Studio: **Clone...** on the main menu. `studio/origin.ini` in the new folder records what it was made from.

## What you can clone

| Choice | What you get | What you change in it |
|---|---|---|
| Car > Originals | a car kit from one of the game's eight cars: its model, specs, textures, masks and card; the dash is the original's, and the engine sound starts as the original's | the car's steps: model (also **Import a model...** for another shape), textures, specs, sound, card |
| Track > Originals > **Trace only, Studio art** | a track that follows the CD track's bends, hills, width and banking, to a few centimetres, with Studio's own scenery and textures. The longest tracks (more than 599 segments) cannot be made this way | the road and the card, in Studio |
| Track > Originals > **Whole track** | a [track kit](track-layout.md#a-track-kit) with its road, scenery, pictures, light and masks: all three stages of Alpine, City or Coastal, or the one ring of a circuit (TR1 to TR7) as stage 1 | the pictures and tables, as files in the stage folders. Its **Card** shows each stage's road, terrain outline and scenery in a plan (drag to move, wheel to zoom). Click the road to pick a node, Shift+click to stretch the pick, or type the node numbers: the **walls** and **shoulders** (metres from the centre), **lanes**, **wall kind**, **ground** past the shoulder and **road property** typed there go to every node of the stretch; so do the **fence** of each side (there or not, low or tall, one of 32 pictures) and the computer drivers' **speed limit**, **police chase speed** and **speed cap** (m/s), which belong to segments of 4 nodes, so every segment the stretch touches changes; under **Textures**, the picture of each of the 10 terrain strips (5 a side, from the centre outward) is set by its name, `37B` being picture B of group `c37` in the Pictures window; under **Terrain**, the ground across the road is drawn at the stretch's first node, and a picked point (5 a side) is raised or lowered in metres for the whole stretch while the others stay, or smoothed along it (each node between the ends takes the mean of itself and its neighbours) (the car drives at the road's own height: a point under the road is picture only); edited stretches show in orange, and Undo takes them back. A changed road starts the track's records anew. The **Scenery** step edits the roadside objects of a stage in the same plan: click one to pick it (or type its number), drag it to move it, copy, remove or turn it, change its height or its kind, or tick **Place by clicking** to add new ones. An object you place, drag or copy stands on the terrain under it; one whose height is not the terrain's (typed by you, or as the CD has it) keeps that height. The kinds are the road's own 64 boards and 3D models. To use a model of your own, give its OBJ file (the MTL and PNG pictures beside it, sizes in metres, 1000 polygons at most) and press **Add the model**: it takes a kind that no object uses, and you place it like any other. A stage holds 999 objects, and some are already almost full (Alpine has one with 998): remove some before adding. On its **Look** step, **Pictures** lists every bank (day, dawn and dusk, mirrored, rally): **Replace** puts a PNG of yours into a picture at its size, **Resize** changes the size (up to 256 a side; the horizon keeps its own; a picture you size in one bank and not the others is named in **Problems** as a warning, with its sizes), the colours are the nearest of the picture's palette and **Revert to the original** puts both back. **Add** puts a PNG of yours into the roadside pictures of the stage, in every bank, and gives it a free object kind to place on the **Scenery** step; Revert takes it out (the last one added first, and not while an object uses it) |
| My projects | a copy of one of your own car kits or tracks under a new name and id | as the project you copied |

A clone of a game car needs your copy of the CD. So does a clone of a game track.

## Racing a track clone

A whole clone of a point-to-point track says `traits_from=alpine`, `city` or `coastal` in its `mod.ini`, so it races as the track it came from: that track's traffic and police, its verges stage by stage and City's third stage's half-side models. You can write the same line in the card of any added stage track ([modding.md](../modding.md)); without it the track has no traffic. A clone's card also says `looks_like=` (the track it was made from), so its light, lamps and sky are that track's. A circuit clone takes no `traits_from`: its card says `kind=circuit` and the laps (`laps=`) the CD races it with. A clone of TR1 (Rusty Springs) races its rally on the same road the original does, TR5's, which its kit carries as `stage2/`.

## What goes in the zip

| Clone | Zip to share | What is in it |
|---|---|---|
| A car kit, or a whole track | **Deliver > Zip**: `build/<id>-<version>.zip` (format 2) | the files you made, and for each CD file either its name and hash, or a patch with only your changes. No file of the CD |
| Trace only, Studio art | **Deliver > Zip**: `build/<id>.zip` | the track as Studio built it, with Studio's art and no file of the CD |

`build/<id>.zip` of a car kit or a whole track is for Install and Drive on your own machine: it holds bytes of your CD, so do not share it. The player who installs a format 2 zip needs their own copy of the CD. Details: [what the Studio's zips hold](mod-format.md#what-the-studios-zips-hold).

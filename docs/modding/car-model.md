# The car model (CFM), measured

What a car's `.CFM` holds and how it is laid out, measured on the 39 CFM files of the CD (78 meshes, 78 texture banks). `tests/test_mesh_layout.c` checks every rule marked *checked* on the CD; the counts say in how many files each one holds and the exceptions are named. The field-by-field reference is in `core/formats/chunk.h`, `mesh.h` and `fsh.h`; this page is what a writer must do to produce what the game reads.

## The file

A `wwww` table of 4 children, in this order: the high-detail mesh (`ORIP`), its texture bank (`SHPI`), the low-detail mesh, its bank. *Checked*, 39 of 39:

- the table is 8 + 4 x 4 bytes and the first child follows it at offset 24;
- each child starts on a multiple of 4, and runs to the next one's start: its declared length padded up to 4;
- the padding bytes mean nothing (they are what was in memory: `JJ`, `1d 1d 1d`, `84 84`, `88 45 fc`, `14 02 33`); in 34 files there is none. A writer may write zeros.

## A mesh

### The header (0x70 bytes)

*Checked*, 77 of 77 (all but LDIABLO's low mesh, below):

| Offset | Value |
|--------|-------|
| `+04` | the declared length of the chunk |
| `+08` | `0x2BC` |
| `+0C` | 0 (the game stores a runtime value) |
| `+14` | the number of the model's own vertices; the ones after it are the front wheels' displaced vertices (*Section A*). `+14` equals the vertex count in every low mesh and in the high meshes without wheels |
| `+64` | 0 |
| `+68` | the polygon table's offset |
| `+6C` | 0 |

### The order of the tables

*Checked*, 77 of 77: right after the header, with no gap between them,

1. polygons (12 bytes each)
2. uvs (8)
3. texture references (20)
4. section A, the steered parts (20)
5. section B, the polygon groups (28)
6. section C, the named points (12)
7. labels (12)
8. vertices (12)
9. the vertex map, 4 bytes a slot, to the end of the chunk.

An empty table keeps its offset: the place where it would start.

### The vertex map

*Checked*, 77 of 77. The map holds, in this order and with no gap:

1. for each polygon, in polygon order: its uv run (if its `uv_slot` differs from its `vertex_slot`), then its vertex run. Each run has as many slots as the polygon has corners: 4 for a quad, **3 for a triangle**. A triangle's "fourth" slot, which the game reads, is therefore the first slot of whatever follows;
2. for each part of section A, in order, its list of vertices;
3. for each group of section B, in order, its list of polygons;

and it ends exactly at the chunk's declared end.

A polygon's corner count is `flags & 7`: 3 or 4 in every polygon of the CD (1938 polygons: 260 triangles, 1678 quads). Its texture index is below the texture count in all of them.

### Polygon flags and bytes 1 and 3

High meshes: flags `0x84` (940), `0x8c` (526), `0x83` (252), `0x8b` (8), `0x04` (6). Low meshes: `0x84` (16), `0x8c` (190). Byte 1 takes `0x00`..`0x03` and `0x10`..`0x13`, byte 3 `0`, `1`, `2` or `4`. Their meaning is the renderer's (`game/gfx/object3d.h`); a writer copies them from a donor polygon.

### Section A: the front wheels

Two parts, `left_tur` and `right_tu` (the names are 8 bytes: `left_turn` and `right_turn` cut), in the high mesh of the 15 cars that have them (the eight race cars, their copies, TRAFFC and the Warrior). They are **the front wheels the steering turns**, not turn signals (`game/race/car_struct.h`, `car_wheels.c`). *Checked*, 77 of 77, its three words:

| Word | Meaning |
|------|---------|
| 0 | how many vertices the part moves (8 on the race cars, 4 on TRAFFC and the Warrior) |
| 1 | the map slot where its list of those vertices starts |
| 2 | its first displaced vertex: the first part's is `+14`, the next one's follows; the last part's run ends at the vertex count |

The displaced vertices are not positions: each is an **offset** added to the matching vertex of the list, scaled by the steering (`object3d_morph_part`). Measured on all 15 (a least-squares fit in x z, `formats/car_steer.h`: the largest distance between a turned vertex and its offset's place is 1.84 units, MRX7's right wheel): the offsets turn the wheel's vertices about a vertical axis (y offset 0, except the RX-7 and the 911 by 1 to 4 units) by 22 to 37 degrees, through a point on the wheel's outer side halfway along it (within 2.4 units in x and 1.9 in z on the 24 wheels of 8 vertices; the flat wheels of 4 vertices of TRAFFC and the Warrior turn about a point 30 units inside) (DVIPER: left wheel 26.7 degrees about x -121, z 180; right 29.0 degrees about x 123, z 181). The list holds the wheel's vertices in descending order: one run (ANSX: 63, 62, ... 56) in 20 of the 30 parts, two runs of 4 in the other 10 (DVIPER's left wheel: 108..105 then 88..85).

### Section B: the groups

Names (12 bytes, the text then whatever was in memory): `inside`, `surface`, `outside`, `NON-SORT`, and once `badge` (empty). Every high mesh has `inside` and `surface`; 25 have `outside`; none has `convex`. Every low mesh has a single group, `NON-SORT`, holding all its polygons. *Checked*: word 0 is 0, 1 or `0xFFFFFFFF` (`outside` takes `0xFFFFFFFF` in 12), word 1 the map slot of the group's list, word 2 its length, word 3 is 0.

Measured: every polygon is in a group, in every mesh. In 20 high meshes some polygons are in both `NON-SORT` and `inside` (86 polygons); no other two groups share one.

### Section C: the points

High meshes only. `smok` (the exhaust, 15 meshes), `fl0 fl1 fr0 fr1 rl0 rl1 rr0 rr1` (13; the race calls them the lights' points, but they are the wheel quads' corners, "Importing a model"), `d` (5) and one nameless record. *Checked*: each value is a vertex index. Relative to the model's box (0 the least, 1 the most, x y z), typically: `fl*` at x 0.02, `fr*` at x 0.98, the `*0` points at z 0.84..0.89 (front) and 0.28..0.34 (rear), the `*1` points at z 0.70..0.73 and 0.14..0.18, y 0 for all; `smok` at x 0.5, y about 0.75, z 0.18 or 0.8 (the exhaust's end of the car).

### Labels

High meshes only: `lt_frnt rt_frnt lt_rear rt_rear` (the lights, 15 meshes), `bkll bklr bott` (12), and a few others once or twice (`W`, `bacr`, `mm`, ...). Each value is a polygon index, below the polygon count in all.

### Texture references

20 bytes: an 8-byte label, the 4-byte name of the bank's entry, two words. The labels the race looks up are `frntires`, `rertires`, `tire1`..`tire4` (15 high meshes); others seen: `pal`, `side`, `front`, `rear`, `tires`, `top`, `topp`, `bott`, `red`, `rtir1`..`rtir4`. Most references have no label. The two words: the first 0, `0x80000000`, `0x81000000` or `0x82000000` with few exceptions, the second a small number (0..252); their meaning is unknown and a writer copies them from a donor.

### The low-detail mesh

38 low meshes (LDIABLO's aside): 4 or 6 polygons, 3 texture references, 10 to 20 vertices; no parts, points or labels (*checked*); one `NON-SORT` group. Its box against the high mesh's, x y z: within 10 % in 27 cars, up to 25 % wider and 28 % shorter in the others.

## A texture bank

An `SHPI` with directory id `WRAP` in all 78 (*checked*). Each entry: a 16-byte header (type, a 24-bit "block size", width, height, four words), then its data: 768 bytes for a palette (type `0x22` 33 entries or `0x24` 60), width x height for a bitmap (`0x7b`, 464). *Checked*: palettes are 256 wide with the words (256, 0, 0, 0); every other entry is a `0x7b` bitmap; every bank has `!PAL`.

- **Order.** `!PAL` is the first entry in 31 of the 39 high banks and in all 39 low ones; in the others it is 2nd to 13th. The `!xxx` entry (the car's own colours) is in the high banks. The entries lie in the directory's order in 76 banks; in F512M and F512TR the file holds `circ` last though the directory names it first.
- **Gaps.** The first entry follows the directory in 75 banks, 2 bytes after it in 3.
- **Flat files.** An unpacked bank is `entries.tsv` (a row per entry in the directory's order: its header words, its file, the bytes after its pixels, and `pos`, its place in the file) and `bank.tsv` (`tag`, the head's bytes 12..15; `lead_hex`, the gap before the first entry; `size_word`, bytes 4..7: `auto` for the bank's length, or the number a bank stores when its CFM holds bytes of its own after it, which P911, VANDURA, CZR1 and SUNBIRD's near banks do; those bytes stay in the last entry's tail; a number that a resized or added picture makes stale is replaced by the length), with a PNG per bitmap and a `.bin` per palette. `shpi_from_flat` builds the bank from those alone, and gives each of the 78 back byte for byte (`tests/test_shpi_flat.c`). An `entries.tsv` without `pos` is in its directory's order; a bank with no `bank.tsv` is refused rather than given a made-up head.
- **After the data.** In 84 bitmaps an 8-byte record follows the pixels, starting with `0x7c` (an attachment); their block size is then 16 + the data. Otherwise 0 to 3 bytes of no meaning follow (and 4 to 8 in a few), and the block size is 0 (201 entries) or a value with no relation to the entry (`0xFFxxxx`, 272 bitmaps). A writer writes 0, or 16 + the data when it adds an attachment.
- **Pixels.** Indexes `0xFA`..`0xFF` are used by 374 of the 464 bitmaps, so a builder accepts every index; `0x00`..`0xF9` are the colours a texture may use freely. What the race does with each, when it fits a car's bank to the screen palette (`race_palette_remap_bank`, `game/race/race_palette.c`, after `0048f220`):

  | Index | What it is |
  |-------|------------|
  | `0x00`..`0xF9` | the bank's own colours (its `!PAL`), each matched to the nearest screen colour |
  | `0xFA`..`0xFD` | left as they are; on the police car (slot 2) they are the four lights the race animates |
  | `0xFE` | the car's own colour: the race puts there the screen colour it gave the car's slot (`slot_colours`) |
  | `0xFF` | transparent (`game/gfx/quad.c`, 00486950), on a polygon drawn with the transparent mapper: mode 1 in bits 3..6 of its flag byte (`game/gfx/object3d.c` `draw_polygon`; the Viper's `0x8C`, 10 of its 81 polygons, against `0x84`). With mode 0 the race draws `0xFF` as the palette's colour (black), so an importer gives mode 1 to the polygons of a bitmap with a clear texel |

  How much `0xFE` the CD's high-detail textures hold: on the race cars only `rsid` (the side seen from the right), and little: 1 % of its pixels on ANSX, CZR1, DVIPER, F512TR, F512M and TESTA, under 1 % on LDIABL, MRX7, P911 and TSUPRA. The rivals' reduced models put it on `rear`: 8 % (MANSX), 7 % (MCZR1, MDVIPER), 5 % (MMRX7, MP911), 2 % (MTSUPRA), 1 % (MLDIABL, MTRAFFC). TRAFFC's `lite` is 15 %. The other cars hold it in a few pixels of `rear`, `side`, `bott`, `frnt`, `topp`, and the Warrior in its tyres (1 %). So the body's paint is not `0xFE`: it is the bank's own colours (`!PAL`, and `!xxx`, the car's own colours, `game/race/car_model.c` `own_colours`); `0xFE` marks a few pixels, most on the rival models' rear, that take the slot's colour. An importer can leave `0xFE` out of a new texture.

  Every car, the bitmaps that hold `0xFE` (a share of the bitmap's pixels from 1 %, else a count of pixels; *checked*, all 39 CFMs):

  | Car | High bank | Low bank |
  |-----|-----------|----------|
  | ANSX | `rsid` 1 % | — |
  | AXXESS | `rear` 18 px | — |
  | BMW | `rear` 1 px | — |
  | COPMUST | — | — |
  | CRX | `rear` 8 px, `bott` 3 px | `side` 1 px |
  | CZR1 | `rsid` 1 % | — |
  | DVIPER | `rsid` 1 % | — |
  | F512M | `rsid` 1 % | — |
  | F512TR | `rsid` 1 % | — |
  | JEEP | `rear` 8 px, `side` 2 px | — |
  | JETTA | — | — |
  | LDIABL | `rsid` 50 px | — |
  | LDIABLO | `rsid` 17 px | `frnt` 2 px, `back` 1 %, `side` 15 px |
  | LEMANS | — | — |
  | MANSX | `rear` 8 % | — |
  | MCZR1 | `rear` 7 % | — |
  | MDVIPER | `rear` 7 %, `side` 109 px | — |
  | MF512M | — | — |
  | MF512TR | `frnt` 1 px, `rear` 7 px, `topp` 18 px, `bott` 9 px | — |
  | MLDIABL | `rear` 1 % | — |
  | MMRX7 | `topp` 1 px, `rear` 5 % | — |
  | MP911 | `rear` 5 %, `side` 15 px | — |
  | MP911T | `FRON` 2 px, `REAR` 17 px, `TRPR` 2 px, `TOP.` 18 px | — |
  | MRX7 | `rsid` 134 px | — |
  | MTRAFFC | `rear` 1 % | — |
  | MTSUPRA | `rear` 2 %, `topp` 4 px | — |
  | P911 | `rsid` 109 px | — |
  | P911T | `rsid` 115 px | — |
  | PICKUP | — | — |
  | PROBE | — | `frnt` 1 px |
  | RODEO | `back` 33 px | `back` 1 px |
  | SUNBIRD | `frnt` 2 px, `rear` 3 px | — |
  | TESTA | `rsid` 1 % | `back` 4 %, `side` 11 px |
  | TRAFFC | `lite` 15 % | `rear` 29 px |
  | TSUPRA | `rsid` 87 px | — |
  | VANDURA | `back` 1 px | — |
  | WAGON | — | — |
  | WARIOR | `frnt` 2 px, `rear` 11 px, `bott` 3 px, `tyr4` 1 %, `tyr1` 6 px, `tyr2` 1 %, `tyr3` 5 px, `rty4` 6 px, `rty1` 5 px, `rty2` 1 %, `rty3` 5 px, `topp` 17 px, `side` 49 px | — |
  | WARRIOR | `side` 51 px, `topp` 17 px, `frnt` 2 px, `rear` 11 px, `lite` 1 px, `bott` 3 px, `tyr4` 1 %, `tyr1` 6 px, `tyr2` 1 %, `tyr3` 5 px, `rty4` 6 px, `rty1` 5 px, `rty2` 1 %, `rty3` 5 px | — |

- The declared length equals the chunk's extent but in 4 high banks, where the CFM's padding follows.

## What the game accepts

Shown with the port by `tests/model_build.sh`: a piece made with `tnfs-studio car new` from the Viper, its CFM rewritten through the builders (`formats/mesh_build.h`, `shpi_build.h`, `cfm_build.h`) by `tests/model_build_piece.c`, validates with no finding and races in Restomod. The original executable was not run on these files.

- **Nothing changed**: describing the Viper and building it again gives its CFM byte for byte, and the same frame.
- **New geometry**: 8 vertices and 6 quads (a wing over the tail) are drawn. The vertices go after the last one, past the wheels' offsets: the port moves every vertex of the model, and the parts' words stay as they were. The quads go in `surface`. A polygon is culled by its winding on screen (`game/gfx/object3d.c`, `draw_polygon`), so each face's corners must turn as the donor's do seen from outside: the wing's take the turn of the roof's top, measured on the car. Byte 1 bit `0x02` draws a polygon when its winding is the other way (the Viper's `topv`, `rsid` and `frnt` polygons come in two sets, one with it and one without); the wing copies a roof quad without it.
- **A new texture**: a 48 x 20 bitmap `xfin` added at the end of the high bank and of its directory, a texture reference naming it added after the 22 the Viper has (copying the roof's other fields), and the wing's quads pointing at it. Its pixels are indexes of the car's own palette, 0x00..0xF9.
- **Size**: the body cut in 4 twice over, 996 polygons and 1490 vertices (the Viper has 81 and 125), draws and races.
- Through all of them the PDN, the low mesh and its bank are the Viper's.

Shown by `tests/car_import.sh` with `tnfs-studio car import` (`formats/car_import.h`):

- **A car modelled outside the game** (`tests/car_import/box.obj`: a body, a glass cabin clear in the middle, a seat inside, four wheels of 8 sides; nothing of the CD) validates with no finding, races, and draws another frame than the template's. Its far model is its near one. The clear texels show the body through the glass once the polygons take the transparent mapper (the `0xFF` row above).
- **The Viper back.** Its meshes unpacked and imported with `--raw` give, unpacked again, the same OBJ and tables (names included) and the same bitmaps and palettes byte for byte; the banks' order is the importer's (the palettes first, then as the references name them), so the CFM is not the Viper's bytes. The measured half sizes are within 0.2 % of its PDN's.
- **Not shown:** the low-detail model of the player's car. No camera of the command line puts it past `car_draw_far_z` (the 14 view kinds, `TNFS_VIEW`, with a low body three times taller: none draws it); the race draws it for a rival far ahead, and a piece cannot be a rival yet.

## Importing a model

What an importer has to turn a model into, measured by `tests/test_car_import_layout.c` on the 39 CFMs (77 meshes: LDIABLO's low mesh left out, see Exceptions) and the 8 race cars' PDNs.

- **Axes.** `y` is up, `-x` is the car's left, `+z` its front. *Checked* on the 8 race cars: the left front wheel (`left_tur`) is at negative `x` and the right one at positive, both wheels below the middle of the model's box, both at positive `z` like the `frnt` texture's polygons. That is a left-handed frame. An OBJ from Blender's defaults (Y up, -Z forward) has the car's right at `+x`, up at `+y`, its front at `-z`: an importer negates `z` and nothing else.
- **Winding.** A polygon whose byte 1 lacks bit `0x02` lists its corners clockwise seen from outside: `(v1 - v0) x (v2 - v0)` points into the car for 945 of the 1001 such polygons (3 or 4 corners), and for most of them in every one of the 77 meshes. With bit `0x02` set it is the other way: 882 point out, 51 in. The race culls by that winding (`game/gfx/object3d.c`, `draw_polygon`). An OBJ face is counter-clockwise from outside; negating `z` mirrors it to clockwise, so its corners keep their order.
- **Texture coordinates.** In pixels, as integers: `u` across, `v` down the bitmap's rows from the first one stored (the PNG's top; the texel is `u + v * row` from the start of the pixels, `game/gfx/quad.c` `texel_offset`). Of the 343 texture references used with uvs, 182 stay within `0..w-1` x `0..h-1` and 159 reach `w` or `h`: the range is `0..w` x `0..h`, edges included. Two exceed it, both a reduced model's roof (MF512M `topp` and MP911T `TOP.`, 171 wide, `u` to 234). An OBJ's `vt u v` (0..1, `v` up) becomes `u * w`, `(1 - v) * h`, rounded.
- **The wheels.** On the 8 race cars, TRAFFC and the Warrior, `frntires` and `rertires` each texture 2 quads, with no uvs (the whole bitmap), in the group `outside`: one at `+x` and one at `-x`, flat across `x` (within 5 units), so a wheel is one quad seen from the side. Of each pair, one has byte 1 bit `0x02`, the other not. The race puts the tyre frames on them (`game/race/car_model.c`, `tyres`). On the race cars these two references name no bank entry; `tire1`..`tire4` name `tyr1`..`tyr4` (38 to 60 pixels a side, the frames); on TESTA both name `tyre`, on TRAFFC and the Warrior `tyr4` and `rty4`.
- **The points.** `fl0`..`rr1` are corners of the wheel quads, all 8, on those 10 cars: the bottom corners of each wheel, two per wheel. The port stores them and reads them nowhere else (`game/race/car_model.c`, `signals`). `smok` is a vertex some polygon uses on all 10; the race takes the exhaust's place from that vertex (`game/race/car_render.c`). So an importer takes the 8 points from the wheel quads it builds, and `smok` from a vertex of the body.
- **The collision box.** The PDN's words 0, 4 and 8 are the model's half sizes in `x`, `y`, `z` as the race measures them (the first `+14` vertices, their extent `<< 9`, halved: `car_piece_check`'s `PIECE.BODY_SIZE`): within 2 % for all 24 on the 8 race cars, and within 0.1 % for 22 (ANSX and CZR1 are 1.7 % and 1.6 % over in `y`).
- **Palettes.** `!PAL` is of type `0x22` (6-bit colours) in 21 banks and `0x24` (8-bit) in 57. `!xxx`, the car's own colours, is `0x22` in 12 banks, `0x24` in 3, and a `0x7b` bitmap in 25. A quantizer compares colours in the scale of the bank's `!PAL`.
- **Another wheel.** `tnfs-studio car wheel PIECE [FILE.png] [--size PERCENT]` (`core/formats/car_wheel_set.h`) does on a car that is made already what `car import --wheel` does ("Wheels from one picture"): the bitmaps `tire1`..`tire4` name, in both models, are made from the picture (the donor's dark disc and wall stay), and `--size` (50 to 150) makes the wheels that percent of their present size, still on the ground, with the disc, the wall and the steering's offsets. In the Studio: **Wheels...** on the Model step, on any car of your projects; Undo takes it back.
- **Another size for a texture.** `tnfs-studio car resize PIECE NAME WxH [--image FILE.png] [--low]` (`core/formats/car_resize.h`) gives a bitmap of a piece's CFM another size: its pixels scaled nearest-neighbour, or the given picture fitted to the bank's palette, and every uv of the faces that show it scaled to it (rounded, halves away from zero), so the texture falls on the faces as before. A uv record a face of another bitmap also uses is split off, and faces with no uvs need nothing. No power of two is needed (the race multiplies by a width that is not one); a side is 1 to 32767; the uvs are two `i32`. Skins of that texture are scaled with it, since `validate` wants them its exact size; masks are scaled by the race. `car import --raw` keeps a piece's own banks when they name the donor's entries in its order and hold its palettes byte for byte, which is what a resize leaves. Names alone are not enough, since every car's far bank names `frnt`, `rear` and `side` alike. So a Blender round trip reads Blender's 0..1 uvs with the new sizes and does not undo it. Resizing to the size a bitmap has gives the same CFM.
- **A bitmap of the car's own.** `tnfs-studio car texture add PIECE NAME FILE.png [--low] [--label LABEL]` (`core/formats/car_texture_add.h`) adds a bitmap after the bank's last entry, fitted to that bank's palette: the high model's, or with `--low` the far model's, which has its own palette. It also adds a texture reference to it at the end of that model's references, with no face on it yet, and says the material that puts faces on it in Blender, `t<index>_<label>`. The race finds a reference's bitmap by its name in its own model's bank, with no fixed table of entries, so a far face needs the bitmap in the far bank too (raw import refuses it otherwise, naming `--low`). The limits:
  - 256 references a model, since a polygon's texture is one byte.
  - 256 entries a bank, as the importer reads them.
  - 2048 a side for the picture.
  - The bank's colours only. `0xFA..0xFE` come only from an indexed PNG drawn with the bank's palette.
  - A name is 4 of `a-z 0-9`, not one the bank has, and not one the race or the tools look up: `tyr1..tyr4`, `shad`, `circ`, the repaint classes `topv rsid bott wing frnt rear side back J000 J001`, or anything starting with `!`.
  - A label is up to 8 of `a-z 0-9 _`, but not `frntires`, `rertires`, `tire1..tire4` or `pal`.

  `car import --raw` keeps a bank that is the donor's entries with bitmaps of its own after them.

## Pop-up headlights

An object named `popup` in the model (`o popup` in an OBJ) is the lid of pop-up headlights, modelled raised: `car import` folds it on its hinge (its rearmost vertex) into the car and keeps the raise as offsets, as Section A keeps the wheels' turn. The race raises it in half a second when the head lights come on and lowers it 5 seconds after they go off, so by day it is down except in a tunnel; it changes the look only. Its lamps are the mask's *Pop-up headlight* class (`docs/modding.md`): they light only with the lids up. A car with a `popup` object and no such lamps keeps its lids down. In the Studio's Preview, **Headlights up** (`--lights up`) shows them raised.

A car whose model has no lid can have one drawn on it, without changing the model: a line `popup=ANGLE,HINGE;FACES`, in a car mod's `mod.ini`, or in `car_popup/<STEM>.txt` for one of the game's own cars (a tweak's file; those show in Restomod only, Stock and Restored keep the game's car). `FACES` are polygons of the high-detail model, as numbers from 0 and ranges (`7,12-15`, at most 64); `HINGE` says where across them the lid turns, 0 their rear edge to 100 their front edge; `ANGLE` is how far it rises, 5 to 60 degrees. The car is built with the lid as it loads: under it goes the car's dark `shad` picture, and walls close its sides. It rises and lights as an imported lid does, and the low-detail model (the far one) stays closed. A line naming a face the car has not is left out, with the reason in the log.

A lid can also be a rectangle inside each face (which must then have four corners): `popup=ANGLE,HINGE;FACES;U0-U1,V0-V1`, in percent of the face, `U` from the side nearer the car's middle outwards and `V` from its rear to its front, so one line places the left and the right lid alike. It is a closed box, its top, front and two sides, lying flush until it rises; the face itself stays. A lamp picture can be set on its front: `;NAME,U0,V0,U1,V1`, the name of one of the car's textures and the texels from its inner top to its outer bottom.

In the Studio, tick **Pop-up headlights** in the Model window and click the lid's faces on the car (again to take one off); angle and hinge are beside them, **Lid inside the face** places and sizes a rectangle within them (across, width, along, length), **Headlights up** shows them raised, and Save writes the car's `popup=` line. One of the game's own cars gets the same box in its tweak: Make tweak writes `car_popup/<STEM>.txt`.

## Wheels from one picture

`tnfs-studio car import ... --wheel FILE.png [--wheel-size PERCENT]` takes one picture of a wheel, filling it (the tyre's edge at the picture's edges), and makes the rest of the car's wheels from it, as the CD's cars have them: the four tyre frames `tyr1..tyr4` the race picks by speed (still; swirled; the swirl turned on a little; swirled into rings), the dark disc on the inner side of each wheel (`circ`) and the dark wall across each axle that is the tyre seen from behind (`shad`), both copied from the donor and laid on the model's wheels. `--wheel-size` (50 to 150) makes the wheels bigger or smaller, still on the ground. Without `--wheel` the donor's wheels' pictures stay.

## Cars of a Need for Speed III disc

`tnfs-studio nfs3 list DISC` reads the cars of your own Need for Speed III disc (the folder that holds `GAMEDATA`, or its `.iso`) and says, one line a car, its mesh's size, its mass and its gears. The disc is only read. After the cars come its traffic cars (`T000`..) and police cars (`P000`..), from `CARMODEL/TRAFFIC` and `TRAFFIC/PURSUIT`: the disc gives them no names, paints or photos, the traffic cars no sounds, and one with no gearing in its `carp.txt` keeps the donor's physics.

A High Stakes disc works the same way (its cars are under `DATA/CARS`; its traffic and police cars come after them too, as `T100`.. and `P100`.. in the order of their folders' names (`TRAFFIC/PICKUP`, `TRAFFIC/PURSUIT/SUV`), and are named after their folders; the Pursuit cars and the police are marked as police). Its imported cars bring their engine (one loop for both, under load and off the throttle) and their gear change, and have no photos.

A High Stakes car keeps its cabin apart from its body, so the import chooses what to do with it (Studio's **Import** tab, or the options below):

- `--interior discard`, or nothing: the cabin, the driver and the driver's head are left out (the mirrors stay) and the windows are painted, as the game's own cars have them; they take the glass's shine. An open car keeps its cabin unless you say `discard`.
- `--interior keep`: the cabin shows through clear glass.
- `--glass #RRGGBB` or `--glass texture`: the painted glass in one colour, or with the glass picture Studio makes for that car (the default): dark grey glass, lighter at the top, with a black frame around each window, baked into one 128 x 128 picture you can retouch by hand; `--glass-png FILE` uses yours (at most 256 x 256, not indexed).

The card's `interior=` and `glass=` lines say what was chosen. Need for Speed III cars have the cabin inside the body: the choice does nothing to them, and their windows always take that glass picture. Over Drivin' cars get the same.

`tnfs-studio nfs3 import DISC COD PIECE` makes a car mod of one of them (`COD` as `list` names it):

- its wheels, from the picture of its own wheel: as `car import --wheel` makes them (below);
- its mesh at the right scale (from the wheelbase of its `carp.txt`), its four wheels, its picture and its paint's shades, in the first colour the disc gives it;
- its colours: when the disc gives it more than one, they are the card's Color choices (`paints=`, under the disc's own names; one the disc does not name takes its hue: Red, Blue, Blue 2…), painted on the texels `car_masks/<STEM>/body_mask.png` and `body_lo_mask.png` mark (the ones the disc's picture calls paint);
- its name, from the disc's `fedata.eng` (`--name` overrides it);
- its pictures: up to eight of the disc's showroom photos (`FEDATA/ART/SHOWCASE`) as `photos=`, the first also as `card.png`; a car the disc has none of keeps a plain card;
- double-sided surfaces such as rear wings are drawn after the body; with opaque windows, a double-sided panel on a flank of the body (not behind the rear wheels) is drawn from its outside only, so the far side's never shows through the near one;
- the pop-up headlights of a car that has them (its "high headlights" parts; in High Stakes `:OL`), as a `popup` object with their lamps marked ("Pop-up headlights", above);
- its lamps, from the disc's light points, as the car's mask (headlights and brake lights; High Stakes' reversing points too). A police car's light bar flashes: the coloured lenses at the disc's siren points are marked as the left and right police lamps. Need for Speed III has no point for the reversing lights: they are the white lenses beside the tail lights, and on the two Corvettes the ones beside the plate. A car whose picture paints no white lens there has none; add it in Studio's **Masks** step;
- its physics from `carp.txt`: mass, torque curve, redline, gear ratios and shift points, drive and brake shares, ABS, wheelbase and top speed;
- its engine (under load and off the throttle) and its gear change, from its `car.bnk`, as `engine.wav`, `engine_off.wav` and `shift.wav`; a car with no bank, or one that cannot be read, sounds like the donor;
- its grip, steering, brakes' strength, horn and dashboard are the donor's (`--donor`, default the Viper), and so is the way a computer driver takes it.

`--wheel-size` is as for `car import`. `--id`, `--name`, `--data`, `--port-data` and `--force` are as in `car new`. Lights keep the places `car import` gives them, and the far model is the disc's medium one. The piece is a car mod like any other: tweak it as you would a cloned car and share it as a zip (`tnfs-studio mod pack`).

In the Studio: give the disc's folder in **Settings > Sources**, then **Import...** and the **NFS III cars** tab. Tick the cars, pick the car whose grips and horn they take and the wheels' size, and press **Import**: each becomes a car project under **My projects**. A car whose dashboard the disc has also comes in with its own cockpit (`nfs3 dash`, below); a High Stakes car whose dials' ends are not known keeps the donor's.

## Cars of a Gran Turismo 2 disc

`tnfs-studio gt2 list DISC` reads the cars of your own Gran Turismo 2 disc (the folder that holds `GT2.VOL`, its `.iso` or its raw `.bin`) and prints one line for each car that has a model: its code, name, mass and gears. The disc is only read.

`tnfs-studio gt2 import DISC CODE PIECE` makes a car mod of one of them: the disc's two meshes, its wheels, its picture and its decals, under the disc's name (`--name` overrides it). When the disc gives it more than one colour, they are the card's Color choices (`paints=`, named by their hue: Red, Blue, Blue 2…), painted on the texels where the disc's paints differ (`car_masks/<STEM>/`); a paint that is a whole livery becomes its main colour. The lamps the disc marks (in its night picture) are the car's headlights, brake, position and reversing lights. The weight and its share, torque curve, redline, gearbox, drive wheels, wheelbase and top speed come from the disc's tables. The disc stores no top speed, so it is estimated from the gearing and power. The car's engine is its own, a mid-revs loop from the disc as `engine.wav`; a car the disc gives none of its own sounds like the donor. Grip, brakes, gear change, other sounds and dashboard stay the donor's (`--donor`, default the Viper). If the disc's figures for a car cannot be used it keeps the donor's physics and the command says why. `--wheel-size` is as for `car import`; `--id` (default `gt2-CODE`), `--data`, `--port-data` and `--force` are as in `car new`. Studio does the same from its **Import** window, tab **Gran Turismo 2 cars** (choose the disc's folder in **Settings** first); **Search** narrows the disc's hundreds of cars by name or code.

## Cars of a Need for Speed II SE disc

`tnfs-studio nfs2 list DISC` reads the cars of your own Need for Speed II SE disc (the folder that holds `GAMEDATA`, or its `.iso`) and prints one line a car. The disc is only read.

`tnfs-studio nfs2 import DISC COD PIECE` makes a car mod of one of them (`COD` as `list` names it): the disc's mesh, its four wheels, its picture and its paint's shades, put on a copy of a donor car (`--donor`, default the Viper). The disc marks its paint with green; the car offers Color choices of our own (Red, Yellow, Blue, Silver, Black), not the disc's. The name is the disc's (`--name` overrides it). The gearbox, torque curve, shift points and top speed come from the car's `.dat` on the disc; the mass, sounds, dashboard and showroom pictures stay the donor's. If the `.dat` cannot be used the car keeps the donor's physics and the command says why. `--wheel-size` is as for `car import`; `--id`, `--name`, `--data`, `--port-data` and `--force` are as in `car new`.

In the Studio: give the disc's folder in **Settings > Sources**, then **Import...** and the **NFS II SE cars** tab. Tick the cars, pick the car whose grips and horn they take and the wheels' size, and press **Import**: each becomes a car project under **My projects**. A car the disc gives no mesh or textures for is shaded. A car whose dashboard the disc has also comes in with its own cockpit (`nfs2 dash`, below).

The disc's 16 traffic vehicles are in the list too, the school bus among them, and import as cars. The disc gives them a mesh and textures but no physics, so they keep the donor's. It has no police cars.

`tnfs-studio nfs2 dash DISC COD PIECE` gives a car piece or kit its own cockpit from the disc: the car's dashboard (640 x 480, its windscreen see-through), its mirror and its steering wheel, taking for each of the game's eleven turns the disc's own picture, written as `DASH` and `GDASH` files. Each needle mark is read from the disc, so the needles point at the painted numbers although they are not evenly spaced; both sets of files hold the same art, in the unit it is painted in. Nothing of your CD's cockpit goes into it: the mirror keeps the one painted on the disc's art (a car without one gets a frame at the top right), the radar detector is the port's own on the sun visor; the dashboard has no gear stick, and a gear change leaves it as painted. The Mach III draws its bodywork in green: `--paint RRGGBB` paints it (default: the piece's first colour, or `A01818` when it has none). `--art DIR` also writes `DIR/<stem>.png`, the dashboard in true colour on a 1344 x 576 canvas, the size of a wide dashboard. The Italdesign Cala's and the other cars' dashboards are read the same way; the Indigo's is digital and is refused, as is a car with no dashboard on the disc: they keep the cockpit of `dash_from`. The four files hold the NFS II SE disc's art (not the CD's): sharing them is a matter of that disc's licence.

## Cars of an Over Drivin' PS1 disc

`tnfs-studio od1 list DISC` reads the cars of your own Over Drivin' Skyline Memorial (PlayStation) disc (its raw `.bin` or `.iso`, or the folder that holds the image or its files) and prints one line a car. The disc is only read.

`tnfs-studio od1 import DISC COD PIECE` makes a car mod of one of them (`COD` as `list` names it): the disc's two meshes and its pictures, put on a copy of a donor car (`--donor`, default the Viper), with the disc's own `PDN` and `PBS` physics. The disc marks the lit area of a tail light with pure green; it becomes a dark red lamp, and the car gets a mask that marks it as a brake light, so in Restomod it lights when you brake. The disc holds each car in a second colour (`Z<COD>.WSM`): it becomes the car's skin `second-colour` (`skins/second-colour/`), which the player picks on the car's page; a car whose second colour has pictures of other sizes (the `EHR`) gets no skin. `--id`, `--name` (default `Skyline COD`), `--data`, `--port-data` and `--force` are as in `car new`. The disc's engine (its mid-revs loop) and gear change become the car's own `engine.wav` and `shift.wav`; its horn and crash sounds are not brought over: those stay the donor's. The dashboard is brought over by a second command, below; without it the car has the donor's.

Studio's import does this by itself for the eight Skylines. `tnfs-studio od1 dash DISC COD PIECE` gives an imported car its own cockpit: the disc's dashboard, steering wheel, pillar, roof and mirror frame, drawn twice their size, written as the four files `SIMDATA/DASH/<stem>DH.FSH` and `.FMM` (mph) and `SIMDATA/GDASH/...` (km/h). What the PlayStation game has no picture for (the warning lights) comes from the cockpit of the piece's `dash_from` car in `--data`; the dashboard has no gear stick. `--force` overwrites a cockpit that is there. `DISC COD PIECE` may also be a car kit: `car build` carries the four files into `build/piece/` and its zip. All eight Skylines of the disc are measured (`KPGC`, `BCNR`, `KHGC`, `EHR`, `KBNR`, `KDR`, `PGC`, `S54B`); the dials' angles are read off the low-resolution dial art, so a needle may be a few degrees from its mark. Because of the shapes taken from your CD (recoloured to the new palette), the four cockpit files hold CD art, and neither `mod pack` nor the Studio's Deliver > Zip leaves it out, the Studio counting them as files you made: once `od1 dash` has run, keep a zip of the piece for yourself.

`tnfs-studio nfs3 dash DISC COD PIECE` does the same from your Need for Speed III or High Stakes disc: the car's own dashboard (640 x 480, its windscreen see-through) and steering wheel, turned to the game's eleven positions, written as the same four files. The dials' needles sweep as the disc says, so they point at the painted numbers; both sets of files hold the same art, in the unit it is painted in. Nothing of your CD's cockpit goes into it: the mirror has a frame of its own at the top right, the radar detector is the port's own on the sun visor (unless the car's cabin has one painted), so the piece can be shared without CD art; the dashboard has no gear stick, and a gear change leaves it as painted. `--art DIR` also writes `DIR/<stem>.png`, the dashboard in true colour on a 1344 x 576 canvas, the size of a wide dashboard. From a High Stakes disc, whose cabins are in 3D (`dash.fce`), Studio draws the cabin from the driver's eyes into the same kind of dashboard, with the steering wheel apart; its `--art` picture shows more of the cabin at both sides instead of leaving them empty. The parts of the body seen from inside (a mirror's shell) are painted in the car's first colour, whatever paint the race is run in. The disc does not say what the painted dials read, so Studio keeps it for the cars it has been measured on, off each dashboard's art: `B911`, `BCAM`, `BMW5`, `BZ3R`, `CCAM`, `CCOR`, `FF50`, `FM50`, `JXKR`, `LDIA`, `MSLK`, `PBMW`, `PCAM`, `PCOR`, `PDIA`, `PFIR` and `PP91`, and the two Lotus Elise (`ELNI`, `PELN`), whose needles are only pointers at the dial's rim: Studio turns theirs about the painted hubs. The art is small: a needle can be a few km/h or a couple of hundred rpm from its number (`FF50`, painted as an oval, up to some 20 km/h in the middle of its speedometer). `MCF1` and `MCLK` have a digital speedometer: for a car not listed say what its dials end at with `--dials SPEED,RPM` (`180,8000` in mph, `260kmh,8000` in km/h), and check in a race that the needles fall on the painted numbers. Need for Speed III's police cars (`LCOP`, `PELN`, `VCOP`) come with their radio and radar painted on the dashboard: for `PELN` the game's detector lights are put on the painted radar (`radar_detector=` in `mod.ini`); `LCOP`'s and `VCOP`'s is under the right panel, so theirs is shown on the sun visor instead, as the outside view's radar panel (`radar_detector=visor`). The digital dashboard (`MERC`) and a car with no dashboard are refused: they keep the cockpit of `dash_from`. A new dashboard replaces the car's `radar_detector=`, as `od1 dash` and `nfs2 dash` do too: no disc's dashboard has the game's detector on it, so each gets `visor` unless said above. As with `od1 dash`, the four files hold art of your discs: keep a zip of such a piece for yourself.

In the Studio: give the disc in **Settings > Sources**, then **Import...** and the **Over Drivin' cars** tab. Tick the cars and press **Import**: each becomes a car project under **My projects**.

## A dashboard from your own art

In Studio, a car's page has **Your own dashboard**: choose the two pictures below, **Place points...** to drag the dials, the wheel and the mirror onto the picture, then **Make dashboard**. **Speed in figures** and **Revs as a bar** put figures or a bar in a needle's place, with their own colours. It keeps the pictures and `dash.ini` in the car's `art-source/dash_own`.

`tnfs-studio car dash-new PIECE DIR` gives a car piece its own cockpit from pictures you paint. `DIR` holds:

- `dash.png`, 640 x 480, saved as RGBA: the dashboard, see-through where the road shows. The game's cockpit holds 48 colours for it and the wheel together, so smooth shades band.
- `wheel.png`, RGBA, see-through round the wheel: it turns about its middle.
- `dash.ini`, one `key = values` a line (`#` starts a comment), positions in pixels of the 640 x 480 picture:

| Line | What it says |
|---|---|
| `speedo = X Y ZX ZY MX MY VALUE mph\|kmh` | the needle's centre, the painted 0, the painted `VALUE`, clockwise from the 0; the needle is as long as the centre to the 0 |
| `tach = X Y ZX ZY MX MY RPM` | the same for the rev counter |
| `wheel = X Y` | where the wheel's middle stands |
| `mirror = LEFT TOP RIGHT BOTTOM` | the mirror's glass on your picture; without it the donor's box, with a dark housing round it |
| `lever = none\|donor` | `donor` draws the gear lever of the car's `dash_from` over your picture; `none` (the default) draws none |
| `figures = X Y W H STEP LIT UNLIT` | optional: the speed in three figures of W x H pixels instead of its needle, the first at X Y and STEP from one to the next; the two colours as `RRGGBB` |
| `revbar = X Y W H LIT RED UNLIT` | optional: the revs as a bar of W x H pixels at X Y instead of the needle, red from the car's redline |

The warning lights come from the cockpit of the piece's `dash_from` car in `--data`, and the radar is shown on the sun visor. A dashboard already there is kept unless `--force`.

### The speed in figures

A car piece with a digital speedometer says in its `mod.ini` where the figures go: `speed_digits=X,Y,STEP`, the top left of the hundreds' figure on the 640 x 480 dashboard and how far each next figure stands to the right. Its dashboard file (all four, in mph and km/h) holds the pictures, `num0` to `num9` and `numb` (the blank), each covering its own box. The speed needle is then not drawn. A dashboard without all eleven keeps its needle.

### The rev counter as a bar

A car piece may show its revs as a bar instead of a needle: `rpm_bar=X,Y` in its `mod.ini` says where the bar's top left goes on the 640 x 480 dashboard. Its dashboard file (all four, in mph and km/h) holds three pictures of one size, so the car chooses the bar's size, shape and colours: `rpmd` is the bar at rest, `rpml` all of it lit and `rpmr` all of it in the red. The game draws `rpmd`, lights it from the left as the revs rise and shows `rpmr` from the car's redline on; the bar is full where the needle would stop, just past the redline. A dashboard without all three keeps its needle.

## A wide dashboard picture

A car with a dashboard of its own can carry the picture the game draws around it in a wide view: `dash_wide/<STEM>.png`, 1344 x 576, with the original's 640 x 480 screen at (352, 96) (the format, the `.txt` lines and the body and wiper pictures are under "Wide dash art" in `docs/settings.md`). Studio does both ends, on the car's page ("Wide dashboard") or with `tnfs-studio car wide-dash KIT`:

- `template` writes `art-source/dash_wide/<STEM>_template.png`: the car's screen in its place, the rest clear. Paint, or generate, what is around it.
- `apply PICTURE.png` takes the finished picture, a PNG of exactly that size. In a picture with no clear pixel, flat green becomes glass and the green windscreen gives the rear-view mirror its `mirror=` line. The screen's own place is blanked but for a soft join at its sides and top. A `.txt`, `_body.png` or `_wiper*.png` (the wiper drawings, `_wiper_side.png` and `_wiper_top.png`, among them) beside the picture, under its name, comes with it. The result goes to `art-generated/dash_wide/`.
- `wipers PX PY RX RY TX TY` (six numbers per blade, at most two blades) writes the picture's `wiper=` lines: the pivot, the tip at rest and the tip at the top. A new picture without its own keeps them; `wipers` alone takes them out.
- `remove` takes it out.

The build puts it in the car's `dash_wide/` folder and in the zip.

**Night lighting of the wide sides.** `dash_wide/<STEM>_mask.png` (optional, 1344 x 576) says what in the picture is lit at night, in the dash mask's colours (`game/race/dash_mask.h`): yellow or white lit, green lit where bright (a dial), anything else or unpainted takes the night's light like the rest of the dashboard. Without the file all of the picture does. In Studio, **Create mask PSD** on the car's page writes `art-source/dash_wide/<STEM>.psd` (the car's screen and the wide picture under a `mask` layer that starts with the car's own gauges painted, so the centre and the sides look alike); paint the `mask` layer and save: while the car has a wide picture, its page makes `_mask.png` again. A `_mask.png` edited after the PSD is left as it is.

## A car kit

A kit is a car's sources as flat files, the folders of `core/formats/car_kit_paths.h` (the one place that spells them): `mod.ini` and `card.png`; `art-source/mesh/near.obj` and `far.obj` (the Blender OBJs, each with its `.mtl`, which names the textures in `art-generated/model/near/bank/` and the previews in `art-generated/mesh-preview/`; not tested in Blender 3.6); `art-source/textures/near/` and `far/`, one PSD per texture (layer `texture`, painted by hand, and on body textures layer `mask`); `art-source/masks/dash.psd`; `art-generated/model/near/bank/` (the bank's flat files, "A texture bank" above, made from the PSDs), the same under `model/far/`; `art-generated/model/near/mesh/` (mesh_export's tables, the same for `far`); `specs/specs.tsv` and `specs/pdn.tsv` (optional); `art-generated/car_masks/<tex>_mask.png` (`_lo` for the far bank) and `art-generated/dash_masks/`, grey, with no stem level; `art-generated/dash_wide/` (the wide dashboard picture, above); `photos/`; `art-source/skins/<name>/near/` and `far/` (optional), a skin: copies of the PSDs of `art-source/textures/` to paint over, from which `art-generated/skins/<name>/` gets the PNG of each texture that has a PSD there and the skin's full set of masks (a texture with no PSD stays the car's, its mask too; the game replaces the car's masks with a skin's, it does not merge them); and `build/`, which a build writes and anything may delete. `tnfs-studio car kit PIECE KIT` lays a car piece out as one; `tnfs-studio car build KIT` makes `build/piece/` (the piece as the game installs it: the stem level of the masks added back) and `build/<id>.zip` from the sources alone, with no donor and no binary to start from; before that it brings the banks and `car_masks/` under `art-generated/` up to the PSDs. A kit of the older layout (`model/` at its top) is not built: `tnfs-studio car migrate KIT` brings its textures to PSDs, only if the same car file and masks come out, and leaves the old kit beside it as `KIT.before-textures` (`--check` tries without changing, `--undo` goes back). A kit with PNG skins at its top (`skins/`) has them brought over to PSDs by the next build or when Studio opens them, the old folder kept as `skins.before-psd`. A dash mask PNG with no PSD gets one too when `--cd` gives the original game's files; without them the PNG stays and is named.

**What Studio makes.** What is made from `art-source/` under `art-generated/` is read-only, with a `README.txt` there saying where to paint instead: a PNG changed by hand would be lost at the next conversion. Paint in the PSDs. While the car is open in Studio, saving a texture's PSD makes its bank and mask again (the Blender preview copy too), without a build; with the car closed, `car build` does it. A model import, a texture change or new wheels that replace a texture keep its PSD as `NAME.before-<action>.psd` (`<action>` is `model`, `texture` or `wheels`); such a file is not a source. A model import does not move the old mask onto the new model: copy what still fits from the kept PSD.

*Checked*: every CFM of the CD but LDIABLO (below) is built again byte for byte from its kit (`tests/test_car_kit.c`); the 9 PBS and 22 PDN records too, from a zeroed record (their tables cover every byte), but not their files: the CD's are EA's QFS streams and the build writes ours, as `pack` does. Our 911 kit, built from its own sources (an RGB painting among them, fitted to the palette), gives its installed C84.CFM and C84.PBS byte for byte and C84.PDN's record.

## Exceptions

- **LDIABLO.CFM, low mesh**: its texture references are 19 bytes long, not 20, so every table after them sits 3 bytes early and the map does not end on a slot. The game never opens LDIABLO (the race's Diablo is LDIABL; LDIABLO is not in the executable's names). The layout test leaves it out by name.

## Unresolved

- What polygon flags, byte 1 but its bit `0x02` (the winding, "Importing a model"), byte 3, the texture references' two words and section B's word 0 mean for the renderer: carried from a donor.
- Section C's `d` point and the nameless one; the labels other than the lights.
- The rule, if any, behind the steering angle of each wheel (22 to 37 degrees, left and right differ on the same car).
- The `0x7c` attachment's meaning, and the "block size" values that relate to nothing.

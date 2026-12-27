This folder is a car for Spirited Drive: its sources. Edit them, then Build (Studio) or `tnfs-studio car build` makes the car.

  mod.ini, card.png       the car's card: its name, its slot, its picture
  specs/specs.tsv         the car's physics (optional)
  specs/pdn.tsv           its body size and AI (optional)
  art-source/             what you edit with other programs: textures/, masks/ (dash.psd) and mesh/ (the OBJs)
  art-source/textures/    near/NAME.psd and far/NAME.psd, a PSD a texture: paint in the layer "texture"; on the body's, the layer "mask"
                          says what each texel is (paint, glass, lamps). Save as PSD, 8-bit RGB. Leave NAME.base.png as it is
  art-source/mesh/        near.obj and far.obj: open them in your 3D editor and export back over them. Each has its .mtl, whose textures are
                          ../../art-generated/model/near/bank (far: ../../art-generated/model/far/bank); that path is not tested in every
                          3D editor, so if a texture does not show, point the editor at art-generated/model/near/bank by hand
  art-generated/          what Studio writes: do not edit it
  art-generated/model/near/bank/, art-generated/model/far/bank/   the textures the game gets, made from the PSDs
  art-generated/model/near/mesh/, art-generated/model/far/mesh/   the mesh tables the OBJ does not carry
  art-generated/car_masks/   the colour masks, grey, made from the PSDs' "mask" layers
  art-generated/dash_masks/  dash_mask.png (and dash_color.png), the same way
  art-generated/dash_wide/   the wide dashboard picture: apply or remove it in Studio (or `tnfs-studio car wide-dash`)
  photos/                 your showcase pictures, NAME.png, listed in mod.ini's photos= (and photo_small=)
  engine.wav, engine_off.wav   optional: the car's own engine, under load and off the throttle (looped, pitched by revs)
  shift.wav                    optional: the car's own gear change click, heard from the driver's seat (played once)
  skins/                  optional: skins, skins/<name>/<texture>.png, each the size of the texture it repaints
  build/                  disposable: what a build makes (the game's files and the zip). Never edit it; delete it any time.

Colours. The body textures are fitted to the donor car's palette: a colour painted into them becomes the nearest the palette has.
For a new colour, add it to mod.ini's paints= (Name:rrggbb, separated by commas): the race paints it where the colour masks
(the "mask" layer of the PSDs) mark paint, and the car's page offers it as a choice.

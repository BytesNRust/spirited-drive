# studio/: the `tnfs-studio` command line and `tnfs_tools`

The command line for the game's files and for mods, and the library it shares with the Spirited Drive Studio window (`editor/`).

- **`tnfs-studio`** (`main.c`): unpack the game's files into editable trees (PNG, OBJ+MTL, TSV, WAV) and pack them back, validate a mod, replace a slot, make a new track or car, import a car model, resize or add a texture, build a car's masks and card, pack a mod's zip. `tnfs-studio help` lists every command; the guides are `docs/modding.md` and `docs/originals-workflow.md`.
- **`tnfs_tools`**: the static library of everything here but `main.c`. The command line and Studio's window both link it, so what one does the other does the same way.
- **No SDL, no Dear ImGui:** only `tnfs_core`. The one exception is `car_card_shot.c`, which starts the game as a separate process to take a car card's picture (a stub on Windows). Keep it so: this folder is built in every configuration, including the release and Windows builds that leave the window out.
- **Always built** (everywhere but the browser build), unlike `editor/`, which is optional.
- **Tests:** `test_car_masks` and `test_fsio` are its own; the others that link `tnfs_tools` are listed in `CMakeLists.txt`.

`studio/` never includes anything from `editor/`: the dependency goes one way, from `editor/` to here.

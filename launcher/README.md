# launcher/: Spirited Drive Manager

An optional window beside the game. Its binary is `tnfs-launcher`; the game still starts on its own, as before. The Play bar starts the game, Editions edits the editions, Installed manages the mods, and Settings shows the player folder and the game it found.

- **Editions:** New, Duplicate, Rename and Delete; each car, track and tweak switched on or off and put in order. The standard edition is locked, and an edition keeps at least one car and one track. They are the game's own files (`editions/` in the player folder), written by the game's code and saved at each change.

- **Play** starts the game with `--mode` and, for Restomod, `--edition` (`original` for the standard one), so nothing in the game's settings changes. The last choice is kept in `<player folder>/manager.ini`, the Manager stays open, and a game that ends with an error is said under the bar. `play.c` is this with no window.
- **Installed** lists the mods of the player folder (card picture, name, version, author, whether the game can read it and why not, the editions that use it), installs a zip picked or dropped on the window, removes one (after asking) and brings back its previous version, all through the game's own store (`game/sys/mod_store.h`); `installed.c` is this with no window.
- **Built with `-DTNFS_LAUNCHER=ON`**, which follows `TNFS_EDITOR` by default: releases and the nightly configure both OFF. It needs SDL3, Dear ImGui and a C++17 compiler.
- **Shares `ui_kit/`** (theme, «(?)», tables, elided text, the test probe) with `editor/`, through the library `tnfs_ui_kit`.
- **Finds** the player folder as the game does (`--user`, `TNFS_PREF_DIR`, SDL's), and the game beside itself, or where `editor/game_find.c` looks; `--game` names it.
- **Tests:** `tests/manager_pages.sh` opens each page by clicking it; `tests/manager_play.sh` chooses and plays by clicking, with a script for the game; `tests/test_manager_play.c` tests `play.c` on any system; `tests/manager_editions.sh` clicks through the Editions page and has the game read the result, and `tests/test_editions_model.c` covers that page's logic; `tests/manager_installed.sh` drops zips on the window and works the Installed page by clicking.

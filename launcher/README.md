# launcher/: Spirited Drive Manager

An optional window beside the game. Its binary is `tnfs-launcher`; the game still starts on its own, as before. For now it only has its frame: the Play bar (disabled), the pages Play, Editions, Installed and Settings, and in Settings the player folder and the game it found.

- **Built with `-DTNFS_LAUNCHER=ON`**, which follows `TNFS_EDITOR` by default: releases and the nightly configure both OFF. It needs SDL3, Dear ImGui and a C++17 compiler.
- **Shares `ui_kit/`** (theme, «(?)», tables, elided text, the test probe) with `editor/`, through the library `tnfs_ui_kit`.
- **Finds** the player folder as the game does (`--user`, `TNFS_PREF_DIR`, SDL's), and the game beside itself, or where `editor/game_find.c` looks; `--game` names it.
- **Tests:** `tests/manager_pages.sh` opens each page by clicking it.

# Notice

**Spirited Drive** — an unofficial restomod of *The Need for Speed SE* (PC, 1996).

© 2026 Bytes & Rust and contributors.

## This is not EA's game, and it ships none of EA's data

Spirited Drive is an unofficial, non-commercial fan project. It is not affiliated with, endorsed by or sponsored by
Electronic Arts Inc. *The Need for Speed* and *Need for Speed* are trademarks of Electronic Arts Inc. All other
trademarks belong to their owners. Car makes and models appear only through the original game's data, which the
player supplies.

This project contains **no game data**. To play it you need your own copy of *The Need for Speed SE* for PC
(the 1996 CD). We do not support piracy and will not answer requests for copies of the game.

Some of the original's tables (the in-race menu's map, the viewports, the AI drivers, the split times, the track renderer's
topology and the default records) are not stored in this repository: the game reads them at start-up from `NFS_WIN.EXE` in
your own copy, and checks first that the file is the PC Special Edition's (size and SHA-256 in `game/sys/data_manifest.c`).

The code is a reimplementation built by studying the original executable. The original game, its art, sound,
music, video, tracks and cars remain the property of Electronic Arts Inc. and their other owners.

## Original game

*The Need for Speed* was made by Electronic Arts Canada together with Road & Track magazine (1994–1996). This project exists out of admiration for their work. Their names are shown in the game's own credits,
which Spirited Drive displays from your CD.

## Licences

| What | Licence |
|------|---------|
| Source code (everything we wrote) | GNU General Public License v3.0 or later — [`LICENSE`](LICENSE) |
| Our own data: light maps, car masks, icon, artwork, documentation images | Creative Commons Attribution-ShareAlike 4.0 — [`LICENSES/CC-BY-SA-4.0.txt`](LICENSES/CC-BY-SA-4.0.txt) |

Each source file carries an `SPDX-License-Identifier` line.

## Third-party components

| Component | Licence | Where |
|-----------|---------|-------|
| [SDL 3](https://libsdl.org) | zlib | linked; bundled with the macOS app and the Windows zip (with the compiler runtime DLLs, whose texts are in `LICENSES/third-party/` inside the zip); inside the program of the Linux AppImage (static link; its licence in `usr/share/doc/spirited-drive/LICENSES/third-party/`) |
| [stb_image](https://github.com/nothings/stb) v2.30 by Sean Barrett | Public domain / MIT | `third_party/stb_image.h` |
| Generic road, gravel, rock, grass and plank textures by [ambientCG](https://ambientcg.com) | CC0 1.0 (no attribution needed) | `editor/art/GENERIC.FAM`, see `editor/art/README.md`; shipped in Studio's `Contents/Resources` |
| [Dear ImGui](https://github.com/ocornut/imgui) v1.92.9b (docking branch) by Omar Cornut | MIT — [`LICENSES/MIT-imgui.txt`](LICENSES/MIT-imgui.txt) | `third_party/imgui/`; linked into Spirited Drive Manager, which is in the downloads, and the track editor, which is not |
| [Copperplate CC](https://github.com/CowboyCollective/CopperplateCC) Bold, Copyright 2020 The Cowboy Collective | SIL Open Font License 1.1 — [`LICENSES/OFL-CopperplateCC.txt`](LICENSES/OFL-CopperplateCC.txt) | `launcher/fonts/`; compiled into Spirited Drive Manager (not in the downloads) |
| [Atkinson Hyperlegible](https://github.com/googlefonts/atkinson-hyperlegible) Regular, Copyright 2020 Braille Institute of America, Inc. | SIL Open Font License 1.1 — [`LICENSES/OFL-AtkinsonHyperlegible.txt`](LICENSES/OFL-AtkinsonHyperlegible.txt) | `launcher/fonts/`; compiled into Spirited Drive Manager (not in the downloads) |

## Names

The GPL covers the code, not the project's name or logo. Public forks are welcome; please give yours a different
name so players can tell the builds apart.

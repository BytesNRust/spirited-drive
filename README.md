<p align="center">
  <img src="data/logo/spirited_logo.png" alt="Spirited Drive" width="580" />
</p>

<p align="center">
  <em>The Need for Speed</em> Special Edition (1996) on a new open-source engine.<br/>
  Play it as it was, on a modern screen, or restomodded.
</p>

<p align="center">
  <a href="https://bytesnrust.com/spirited-drive/"><strong>Website</strong></a> ·
  <a href="https://github.com/BytesNRust/spirited-drive/releases/latest"><strong>Download</strong></a> ·
  <a href="https://github.com/BytesNRust/spirited-drive/discussions"><strong>Discussions</strong></a>
</p>

<p align="center">
  <img src="https://bytesnrust.com/assets/screens/readme/restomod-21x9-autumn-valley-viper-dash.jpg" width="100%" alt="The Viper's dashboard drawn out to an ultrawide screen: a straight on Autumn Valley between blue grandstands, a rival alongside." />
</p>

<p align="center">
  <a href="https://github.com/BytesNRust/spirited-drive/releases/latest"><img src="https://img.shields.io/github/v/release/BytesNRust/spirited-drive?include_prereleases" alt="Latest release" /></a>
  &nbsp;
  <a href="https://github.com/BytesNRust/spirited-drive/releases"><img src="https://img.shields.io/github/downloads/BytesNRust/spirited-drive/total" alt="Downloads" /></a>
  &nbsp;
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="License: GPL v3" /></a>
</p>

<p align="center">Free and open source. A star on GitHub helps other players find it.</p>

---

Spirited Drive is a new, open-source engine for the 1996 PC classic. Nothing of the old program runs inside it: every system was written again in portable C, by studying how the original behaves. You bring your own copy of the game, and the engine reads its tracks, cars and sounds. Because the engine is new, the game can do things the 1996 program never could, and you can still play it exactly as it shipped.

## Three ways to play

- **Stock '96** — *Factory spec, recalls done.* The 1996 game as it shipped: 4:3, original menus, only its bugs fixed. Nothing else is changed. Loads no mods.
- **Restored '96** — *Original paint, new bearings.* The same game on a modern screen: widescreen and smooth motion up to 144 fps. Nothing else is changed. Loads no mods. Start here if unsure.
- **Restomod '26** — *Original block, modern running gear.* Everything in Restored, plus weather, four times of day, night lighting, shining cars, a 360 degree camera and the lost moon track. Takes editions. Still being tuned: expect odd reflections and tunnels (always in the workshop). 8-bit colour.

<p align="center">
  <img src="https://bytesnrust.com/assets/screens/readme/stock-4x3-vertigo-ridge-tunnel.png" width="32%" alt="Stock '96 in 4:3: Vertigo Ridge by day, the same tunnel as the picture at the top." />
  <img src="https://bytesnrust.com/assets/screens/readme/stock-4x3-alpine-911.png" width="32%" alt="Stock '96 in 4:3: a Porsche 911 in its standard colour on the Alpine road, with the original dashboard." />
  <img src="https://bytesnrust.com/assets/screens/readme/stock-4x3-car-showcase-diablo.png" width="32%" alt="Stock '96 in 4:3: the original Car Showcase of the Lamborghini Diablo VT." />
  <br /><em>Stock '96: the game as it shipped, in 4:3.</em>
</p>

<p align="center">
  <img src="https://bytesnrust.com/assets/screens/readme/restomod-21x9-vertigo-ridge-dawn-rain.png" width="100%" alt="Restomod '26 on an ultrawide screen: a yellow car races towards the lit tunnel of Vertigo Ridge at dawn, in the rain, a rival throwing up spray ahead of it." />
</p>

<p align="center">
  <img src="https://bytesnrust.com/assets/screens/readme/restomod-16x9-city-night-viper.png" width="49%" alt="Restomod '26 in 16:9: a Viper at night in the city, headlights and street lamps on." />
  <img src="https://bytesnrust.com/assets/screens/readme/restomod-16x9-alpine-911-rain.png" width="49%" alt="Restomod '26 in 16:9: the same Porsche 911, now light blue, on the same Alpine road in the rain." />
  <br /><em>Restomod '26: the same tracks and cars, with night, weather and new colours, on a wide screen.</em>
</p>

All three play with keyboard, gamepad or wheel, and all three race over your LAN (on macOS, Windows and Linux; very beta). You can switch modes at any time from Game Mode, and each mode keeps its own settings.

## What Restomod adds

The game it could have been with a few more years of development: dozens of additions, large and small, all drawn the way a game of its time would have drawn them.

**All of it in 8-bit colour.** Every frame is 256-colour indexed art, drawn the way the 1996 game drew, with no true-colour stage anywhere. Light adds no paint: dusk, tunnels and street lamps recolour the palette, they never leave it. Glows and shine are dithered, the way 1996 faked a gradient. The patina stays.

- **Turn around: the world is all there.** In 1996 the camera never followed the car all the way round. Turn too far and the view stopped turning, because the road behind you was never drawn. In Restomod the camera follows the car through the full 360 degrees and the whole track is there, in front and behind. Spin, drive the wrong way, or hold **Look back** to see who is on your tail. In 1996 the only way to see behind you was the mirror of the cockpit view; we have kept it, and brought it to the bumper view too. It is real 3D now.
- **A mirror where you need it**: the original had a rear-view mirror in the cockpit view only. Restomod puts one in the bumper view as well.
- **Weather on every track**: rain, storms with lightning and thunder, fog, and snow in the mountains. Every car throws spray, the wet road mirrors the lamps, and in the rain everyone drives with their lights on.
- **Four times of day**: dawn, day, dusk and night, each with its own light and the sun's shadows across the road.
- **Night that glows**: headlight beams on the road and the walls, halos on street lamps, tunnel lights, brake lights and police lights, and reflectors that catch your beams.
- **Cars with a shine**: bodywork that reflects, and more colours for every car.
- **A dashboard that lives**: gauges lit at night in each car's own colour, wipers that keep pace with the rain, drops and snowflakes hitting the glass.
- **Every track again**: mirror, rally and, on circuits, reverse, as switches on the track itself. Gravel, dust and mud on the rally stages.
- **Lunar Springs**: the moon track the PC game never got to show (the story is below).
- **Sharper picture**: 2x and 3x render scale, correct perspective, view distance up to Ultra.
- **More cameras**: the police radar in every view, the replay cameras while you race.
- **Records your way**: a table per track, layout and lap count.

**Always in the workshop.** Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. This is art and tuning work, and it changes with every update. Stock '96 and Restored '96 are not affected.

**The engine is open, and an editor is coming.** **Spirited Drive Studio** *(work in progress, not available to download yet)* is the editor that goes with it. It will let you tweak what is already in the game, and build entirely new cars and tracks with your own art.

## How is this different from a recompilation or a patch?

There are several ways to play this game today: the original in DOSBox, the Windows version with compatibility patches, or a recompilation, which translates the 1996 program so that it runs on a modern machine. All of them run the 1996 program.

Spirited Drive runs none of it. It is a new engine that plays the 1996 game's data, the way OpenTTD does for Transport Tycoon Deluxe or OpenMW for Morrowind. That is why:

- **The game can grow.** Night, weather, the free camera, the rally, mirror and reverse layouts and Lunar Springs are not patches over old code. They are features of the new engine.
- **It is open to change.** Every line is in this repository, readable C under the GPL, and the releases are built from it. The light, the lamps and the masks of every track are plain files, and mods load from a folder without touching your game files (work in progress).
- **One codebase, three systems.** macOS, Windows and Linux are built from the same code.
- **The original is still there.** Stock '96 is the game as it shipped, with only its bugs fixed.

## Customize Spirited Drive: the garage door is open

One screen for everything the original hid behind typed codes and for what we added. It is in every mode. Stock and Restored keep the original's spirit: there it offers some of the original cheats as switches, the speed units, and the unlock level, so you can open the extras the 1996 game kept for tournament winners without winning them again. Restomod adds everything new, each thing with its own switch. Open it from Game Mode or Options.

- **The original cheats, as switches**: Explode, Nitro, Turbo and the Warrior. The typed codes still work, and races run with a cheat keep their own record table.
- **The hidden tracks**: Lost Vegas, and (Restomod only) **Lunar Springs**, a track on the moon. It was among the PC game's files, but the team ran out of time and the PC version shipped without it; PlayStation players did get to drive it. We found it where they left it, in the PC files, finished the job, and now you can drive it too, with the moon's gravity if you like.
- **Every track again**: mirrored and as a rally stage in every mode; the circuits in reverse (pick Reverse in Track Select) in Restomod.
- **The Warrior as your rival**, not only as your car.
- **Car colours** (Restomod): more paints for every car.
- **Difficulty** (Restomod): Easy, Original or Hard, for rivals, police and traffic together.
- **Traffic and police** (Restomod): in head-to-head, the original traffic, less of it or none, with or without the police.
- **Seeing behind** (Restomod): the full 360 camera with a Look back button, and a mirror in the bumper view as in the cockpit view.
- **More cameras** (Restomod): the replay cameras while you race, and the police radar in the exterior views.
- **Your dash**: speed in mph or km/h, the map (boxed or clear over the road), the gear lever or nothing in the right panel, and a rev counter you can hide.

## Network races

**Network races** work in all three modes, on macOS, Windows and Linux, over your **local network (LAN)**: start the game on each machine, and the games on your network appear in a list. They are **very beta**: they have had little testing, so expect problems and tell us what you find. The Multiplayer screen has three tiles: host, join or watch a race. Over the internet the host sends you an invitation and the race is encrypted; LAN races are not. [How to play](docs/online.md).

## Install

Download the file for your system from the [latest release](https://github.com/BytesNRust/spirited-drive/releases/latest):

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `.dmg` |
| Windows 10 or 11, 64-bit | `-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `.deb` |
| Other Linux distributions, 64-bit | `.AppImage` |

The first time you start the game, **Spirited Drive Manager** opens and takes you through it: choose your CD, a folder with its files or an ISO image, and where to keep your data. It copies what it needs; then pick a profile and press **Drive**. After that, Spirited Drive opens straight into the game, and the Manager is there when you want to change profile or move your data. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step, with what to do if something goes wrong: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**.

Updates: the game tells you when a new version is out.

## You need the original game

Spirited Drive contains no EA content. You need your own copy of ***The Need for Speed* Special Edition for PC (1996)**, in English and German; the European release works too. The 1995 DOS-only CD, the Japanese edition, the console versions and patched or "no-CD" copies don't: see [which file](docs/exe-tables.md#which-file). Please don't ask for, or share, copies of the game. No drive on your Mac? An external USB CD drive works, or an ISO image you made from your own disc.

## Questions

- **Can I play it like the original?** Yes: pick **Stock '96**.
- **Does it send anything?** An update check at start-up and a few anonymous counters. Each carries the game's version and your system (macOS, Windows or Linux); the API works out the country from the connection and keeps only daily totals: no IP, no ID. The Manager's welcome says so before anything is sent. Turn them off in **Customize Spirited Drive**, **Miscellaneous**, **Statistics** (**Off**). What the game sends and how to ask for deletion: [privacy](https://bytesnrust.com/spirited-drive/privacy/).
- **Usage data** is separate and off unless you say yes (a new install is asked once, when the game is installed): sessions, races and their settings, which screens and options you use, network games (never who you play with) and whether the game closed unexpectedly, linked only by a random ID made on your computer. No IP is stored. Switch it with **Customize Spirited Drive**, **Miscellaneous**, **Statistics** (**Usage data** or **Only updates**); the same page shows your ID, to ask for its data to be deleted. **Off**, **Only updates** or **New usage ID** forget the ID: ask first, as data sent under it cannot be asked for afterwards.

## Help and feedback

- Something wrong? [Open an issue](https://github.com/BytesNRust/spirited-drive/issues) and attach `spirited-drive.log` (**Customize Spirited Drive**, **Open the log folder**). Please don't attach files from the original game.
- [Playing](docs/playing.md) · [Keys](docs/keys.md) · [Settings](docs/settings.md) · [Network races](docs/online.md) · [Modding](docs/modding.md) · [Building from source](docs/building.md)

## Thanks

Spirited Drive stands on the work of people who opened this game up long before us.

- **Denis Auroux** wrote *The Unofficial Need for Speed File Format Specifications* (1995–96), the first map of the game's files, and TRACKED, a track editor for it.
- **Ian Brown** extended them to the Special Edition (1996).
- **Jeff H.** of 1amStudios worked the formats out further and rebuilt the game in [OpenNFS1](https://github.com/jeff-1amstudios/OpenNFS1).
- **Argento** found Lunar Springs among the PC version's leftover files and made it playable ([NFSAddons forum](https://www.nfsaddons.com/forums/index.php?topic=2678.0)).

Our file readers, and Spirited Drive Studio after them, started from their notes. We used their layouts, not their code, checked every field against the 1996 program and the CD, and kept their names where they fit.

The game is built with [SDL 3](https://libsdl.org) and [stb_image](https://github.com/nothings/stb) by Sean Barrett; Studio with [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut and textures from [ambientCG](https://ambientcg.com). Their licences are in [NOTICE.md](NOTICE.md).

## Credits

Made by **Bytes & Rust**. Much of the code is written with AI coding agents, directed, reviewed and tested by the maintainers. Code under the [GPL v3](LICENSE). The game data, names and trademarks belong to their owners. This project is not affiliated with or endorsed by Electronic Arts.

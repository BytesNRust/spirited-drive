<p align="center">
  <img src="data/logo/spirited_logo.png" alt="Spirited Drive" width="580" />
</p>

<p align="center">
  <em>The Need for Speed</em> Special Edition (1996) on a new open-source engine.<br/>
  Keep it stock as it played in 1996, play it restored for a modern screen, or go full restomod.<br/>
  Whichever you pick, the art stays dithered palette art, true to its SVGA look: the patina stays. Every picture is drawn pixel by pixel on the processor, as in 1996; your graphics card only puts it on the screen.
</p>

<p align="center">
  <a href="https://bytesnrust.com/spirited-drive/"><strong>Website</strong></a> ·
  <a href="https://github.com/BytesNRust/spirited-drive/releases/latest"><strong>Download</strong></a> ·
  <a href="https://github.com/BytesNRust/spirited-drive/discussions"><strong>Discussions</strong></a>
</p>

<p align="center">
  <img src="https://bytesnrust.com/assets/screens/readme/restomod-21x9-autumn-valley-viper-dash.jpg" width="100%" alt="The Viper's dashboard drawn out to an ultrawide screen: a straight on Autumn Valley between blue grandstands, a rival alongside." />
</p>

<!-- CLIP 8-10 s: night rain, a 360 camera turn, one TV camera shot -->

<p align="center">
  <a href="https://github.com/BytesNRust/spirited-drive/releases/latest"><img src="https://img.shields.io/github/v/release/BytesNRust/spirited-drive?include_prereleases" alt="Latest release" /></a>
  &nbsp;
  <a href="https://github.com/BytesNRust/spirited-drive/releases"><img src="https://img.shields.io/github/downloads/BytesNRust/spirited-drive/total" alt="Downloads" /></a>
  &nbsp;
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="License: GPL v3" /></a>
</p>

<p align="center">A public beta: the whole game is here to play, and it gets better with every release.</p>

<p align="center">Free and open source. A star on GitHub helps other players find it.</p>

---

Spirited Drive is a new, open-source engine for the 1996 PC classic. Nothing of the old program runs inside it: every system was written again in portable C, by studying the original program. You bring your own copy of the game, and the engine reads its tracks, cars and sounds. Because the engine is new, the game can do things the 1996 program never could, and you can still play it as it shipped, with its bugs fixed.

## Three ways to play

- **Stock '96** — *Factory spec, recalls done.* The 1996 game as it shipped: 4:3, original menus, only its bugs fixed. Nothing else is changed. Loads no mods.
- **Restored '96** — *Original paint, new bearings.* The same game on a modern screen: widescreen and smooth motion up to 144 fps. Nothing else is changed. Loads no mods. Start here if unsure.
- **Restomod '26** — *Original block, modern running gear.* Everything in Restored, plus weather, four times of day, night lighting, shining cars, new tournaments, a 360 degree camera and the lost moon track. Loads mods (none to download yet).

<p align="center">
  <img src="https://bytesnrust.com/assets/screens/readme/restomod-16x9-city-night-viper.png" width="49%" alt="Restomod '26 in 16:9: a Viper at night in the city, headlights and street lamps on." />
  <img src="https://bytesnrust.com/assets/screens/readme/restomod-16x9-alpine-911-rain.png" width="49%" alt="Restomod '26 in 16:9: a light blue Porsche 911 on the Alpine road in the rain." />
  <br /><em>Restomod '26: night, weather and new colours, on a wide screen.</em>
</p>

<p align="center">
  <img src="https://bytesnrust.com/assets/screens/readme/stock-4x3-vertigo-ridge-tunnel.png" width="32%" alt="Stock '96 in 4:3: Vertigo Ridge by day, the same tunnel as the Restomod picture under World." />
  <img src="https://bytesnrust.com/assets/screens/readme/stock-4x3-alpine-911.png" width="32%" alt="Stock '96 in 4:3: a Porsche 911 in its standard colour on the Alpine road, with the original dashboard." />
  <img src="https://bytesnrust.com/assets/screens/readme/stock-4x3-car-showcase-diablo.png" width="32%" alt="Stock '96 in 4:3: the original Car Showcase of the Lamborghini Diablo VT." />
  <br /><em>Stock '96: the same road and the same 911 as the game shipped, in 4:3.</em>
</p>

All three play with keyboard, gamepad or wheel, and all three race over your LAN. You can switch modes at any time from Game Mode, and each mode keeps its own settings.

## What Restomod adds

The game it could have been with a few more years of development, all drawn the way a game of its time would have drawn it.

**All of it in SVGA style.** Dithered palette art and flat colours. Dusk, tunnels and street lamps recolour what is there, and the patina stays.

<!-- PICTURE: close-up where the dithering shows -->

### World

<p align="center">
  <img src="https://bytesnrust.com/assets/screens/readme/restomod-21x9-vertigo-ridge-dawn-rain.png" width="100%" alt="Restomod '26 on an ultrawide screen: a yellow car races towards the lit tunnel of Vertigo Ridge at dawn, in the rain, a rival throwing up spray ahead of it." />
</p>

Rain, storms with lightning and thunder, fog, and snow in the mountains. Four times of day, each with its own light and the sun's shadows across the road. At night, headlight beams, halos on street lamps, lit tunnels and reflectors that catch your beams. A sharper picture too: 2x or 3x render scale, correct perspective and view distance up to Ultra.

### Car

<!-- PICTURE: car -->

Bodywork that reflects and more colours for every car, gauges lit at night, wipers that keep pace with the rain. Dashboards drawn out to wide screens for nine cars, instead of stretched (in Restored too). Sparks when a car scrapes a wall or lands a long jump, and vapour at the exhaust of a car standing near yours.

### Race

<!-- PICTURE: tournament card -->

Three new tournaments, Circuit Masters, Dust Devil Rally and Midnight Cup, beside the 1996 one. Head-to-head with the original traffic, less of it or none, with or without police. A ghost of your best lap in time trial. Every track mirrored and as a rally stage, the circuits in reverse, with a record table per track, layout and lap count. Difficulty is yours to pick: Easy, Original or Hard for rivals, police and traffic.

And **Lunar Springs**, a track on the moon. It was among the PC game's files, but the team ran out of time and the PC version shipped without it; PlayStation players did get to drive it. Argento found it among the PC files; we finished the job in this engine, and now you can drive it too, with the moon's gravity if you like.

### Camera

<!-- PICTURE: TV camera shot -->

**Turn around: the world is all there.** In 1996 the camera never followed the car all the way round, and the only way to see behind you was the mirror of the cockpit view. Now it turns through the full 360 degrees, with a **Look back** button. **A mirror where you need it:** the bumper view has one too. Replays can be shown like a television broadcast, and the police radar is there in every view. The replay cameras can film you while you race, too.

## Controls

Keyboard, gamepad or steering wheel. A wheel gets force feedback, a steering curve and a rotation setting, and each controller model keeps its own buttons and settings. Every race key can be put on a button: see [Keys](docs/keys.md).

## How is this different from a recompilation or a patch?

A recompilation or a compatibility patch still runs the 1996 program. Spirited Drive runs none of it: it is a new engine that plays the 1996 game's data, the way OpenTTD does for Transport Tycoon Deluxe or OpenMW for Morrowind. So the game can grow, the code is open under the GPL, mods load from a folder without touching your game files, and one codebase serves macOS, Windows and Linux. The original is still there, in Stock '96.

## Customize Spirited Drive: the garage door is open

One screen, in every mode, for what the original hid behind typed codes and for what we added: the original cheats as switches, the extras the 1996 game kept for tournament winners (Lost Vegas, and the Warrior as your car or your rival), and in Restomod a switch for each new thing. Open it from Game Mode or Options; every row is in [Settings](docs/settings.md).

## Network races

Race over your **local network (LAN)** or over the internet, in all three modes, on macOS, Windows and Linux. LAN games appear in a list. The Multiplayer screen has three tiles: host, join or watch a race. Over the internet the host sends you an invitation and the race is encrypted (LAN races are not). [How to play](docs/online.md).

## Status

- **Always in the workshop.** Restomod's car shine and colours, track lighting and the replay cameras are tuned track by track and car by car: expect some things that look off. Stock and Restored are not affected.
- **Known issues:** each release lists them in its [release notes](https://github.com/BytesNRust/spirited-drive/releases/latest).
- **Wheels differ:** tell us how yours feels.
- **Mods:** the game loads them, but there is no catalogue and no editor to download yet.
- **Network races are very beta.** Expect problems and tell us what you find; everyone needs the same version.
- **The new tournaments are in beta.** You can race them, and the way they are presented will change. Tell us what you would like to see.
- **An editor is coming.** **Spirited Drive Studio** will let you tweak what is in the game and build new cars and tracks with your own art. It is a work in progress, not available to download yet.

<!-- PICTURE: Studio -->

## Install

Download the file for your system from the [latest release](https://github.com/BytesNRust/spirited-drive/releases/latest):

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `.dmg` |
| Windows 10 or 11, 64-bit | `-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `.deb` |
| Other Linux distributions, 64-bit | `.AppImage` |

On the first start, **Spirited Drive Manager** takes you through choosing your CD (a folder or an ISO image) and where to keep your data; then press **Drive**. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. The game tells you when a new version is out.

## You need the original game

Spirited Drive contains no EA content. You need your own copy of ***The Need for Speed* Special Edition for PC (1996)**, in English and German; the European release works too. The 1995 DOS-only CD, the Japanese edition, the console versions and patched or "no-CD" copies don't: see [which file](docs/exe-tables.md#which-file). Please don't ask for, or share, copies of the game. No drive on your Mac? An external USB CD drive works, or an ISO image you made from your own disc.

## Questions

- **Can I play it like the original?** Yes: pick **Stock '96**.
- **Does it send anything?** An update check and a few anonymous counters, which you can turn off; usage data only if you say yes. Both are in **Customize Spirited Drive**, **Miscellaneous**, **Statistics**. What the game sends and how to ask for deletion: [privacy](https://bytesnrust.com/spirited-drive/privacy/).

## Help and feedback

- Something wrong? [Open an issue](https://github.com/BytesNRust/spirited-drive/issues) and attach `spirited-drive.log` (**Customize Spirited Drive**, **Open the log folder**). Please don't attach files from the original game.
- [Playing](docs/playing.md) · [Keys](docs/keys.md) · [Settings](docs/settings.md) · [Network races](docs/online.md) · [Modding](docs/modding.md) · [Building from source](docs/building.md)

## Thanks

Spirited Drive stands on the work of people who opened this game up long before us: **Denis Auroux**, who wrote the first map of the game's files and a track editor; **Ian Brown**, who extended it to the Special Edition; **Jeff H.** of 1amStudios, who rebuilt the game in [OpenNFS1](https://github.com/jeff-1amstudios/OpenNFS1); and **Argento**, who found Lunar Springs among the PC files and made it playable ([NFSAddons forum](https://www.nfsaddons.com/forums/index.php?topic=2678.0)). We used their layouts, not their code. Built with [SDL 3](https://libsdl.org), [stb_image](https://github.com/nothings/stb), [Dear ImGui](https://github.com/ocornut/imgui) and textures from [ambientCG](https://ambientcg.com): see [NOTICE.md](NOTICE.md).

## Credits

Made by **Bytes & Rust**. Much of the code is written with AI coding agents, which we direct, review and test. Code under the [GPL v3](LICENSE). The game data, names and trademarks belong to their owners. This project is not affiliated with or endorsed by Electronic Arts.

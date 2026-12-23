**Spirited Drive** 0.20.0.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.20.0-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.20.0-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.20.0-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.20.0-linux-x86_64.AppImage` |

On the first start, Spirited Drive Manager asks for your CD (a folder with its files, or an ISO image of your own disc) and where to keep your data. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept, in the same folder as before. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.20.0

Restomod gets new things to race: tournaments of its own, a head-to-head you can set up, and police that give chase. Replays get television cameras.

### Three new tournaments

In Restomod, the Tournament card on Control Central now steps through Class A, B and C and three new ones, each with its own painted card. They keep their own standings and progress, unlock nothing, and leave your saved 1996 tournament as it is.

- **Circuit Masters.** The five circuits, each with its own conditions: Rusty Springs at dusk, Autumn Valley the reverse way round, Burnt Sienna mirrored, Vertigo Ridge in fog and Transtropolis.
- **Dust Devil Rally.** The rally versions of the same five.
- **Midnight Cup.** City, Coastal and Transtropolis at night.

### Head-to-head, your way

Customize Spirited Drive, Driving now has a Head-to-head block, in Restomod.

- **Traffic:** None, Less or Original.
- **Police:** Off, Original or Pursuit.
- **Pursuit** is a different race. Five police cars are spread over the track, some waiting at the roadside, and they chase whoever speeds past, your rival too. A chaser stays on your tail or brakes ahead of you. Get far enough away and you escape; get pinned down and you are stopped and ticketed, and too many tickets mean arrest. It is off until you choose it.

Records set with less traffic, no police or in pursuit say so in their row. These settings do not apply to network races.

### Television cameras in replays

In Restomod, a replay is now shown like a broadcast: cameras beside the road that turn and zoom after the car, a fixed one and two helicopter shots, picked for you as the race goes. The camera button goes round them and the race's own views, and you can follow your rivals.

### Sparks and exhaust vapour

In Restomod, cars throw sparks from the side that rubs a wall or fence, and from underneath when they land a long jump on asphalt. A car standing near yours lets out exhaust vapour, a thin thread when dry, more on a wet road and most in snow. They change only the picture; Graphics Detail, Effects turns both off.

### Network races

**Everyone needs 0.20.0:** it does not play online with 0.19.0. A wheel now steers as finely in a network race as on your own.

### Wheels

- Walls, landings and crashes now knock the wheel back and forth, and a crash is a jolt instead of a long buffeting.
- A wheel with three axes reads its brake pedal.
- Wheel rotation takes effect at once, and a wheel can drive the on-screen keyboard.

### Fixed

- The pause menu has its sounds again.
- Replay from the pause menu starts the replay.
- The replay controls no longer break up when the police give you a ticket.
- The time-of-day tint is back in Stock and Restored.
- The mouse no longer leaves trails over the replay controls.
- New menu entries have the same shadow as the original ones.
- The wide dashboards no longer show stray dots, and the Warrior and NSX keep their right pillar.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Wheels:** the new force feedback was tuned on a few wheels, so how it feels will differ from one wheel to another. If yours feels wrong, tell us the model and what it does, with `spirited-drive.log`.
- **Network races** work in all three modes, on macOS, Windows and Linux, over your local network (LAN) and over the internet. They are **very beta**: expect problems and let us know what you find. Use the same version on every computer. There is no server to find games: the host sends an invitation. Internet races are encrypted; LAN races are not. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Let us know how it goes on yours.

## Bugs and ideas

Found a bug? Got an idea? Or just want to say hi? We read everything, in the open, on [GitHub Discussions](https://github.com/BytesNRust/spirited-drive/discussions).

For a bug, [open an issue](https://github.com/BytesNRust/spirited-drive/issues) with `spirited-drive.log` (Customize Spirited Drive, Open the log folder). Please don't attach files from the original game.

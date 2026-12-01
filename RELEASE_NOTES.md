**Spirited Drive** 0.12.0: *The Need for Speed* Special Edition (1996), rebuilt from scratch to run
natively on today's computers. This release has a new Multiplayer screen and a round of fixes for
network races and replays.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.12.0-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.12.0-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.12.0-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.12.0-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The apps are not signed yet, so macOS and Windows ask you to allow them the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.12.0

- **A new Multiplayer screen**: three tiles, **Host**, **Join** or **Watch** a race. If no race is
  found, it says what to check.
- **Replays play in the mode they were recorded in** (Stock, Restored or Restomod), and the game
  goes back to yours afterwards. The list says which mode a replay uses when it is not the current
  one.
- **Leaving an online game asks first**: Esc or Cancel in Control Central.
- **Different versions say so**: from this version on, a race that your version cannot join is
  shown as "Different version". 0.12.0 still races with 0.9.0 to 0.11.0.

## Fixes

- **Network play**: the host's game no longer freezes after players leave and join its race.
- **Network play**: the tyres squeal again.
- **Network play**: a race set to night runs at night.
- **Network play**: a guest's Control Central and track card show what the host chose.
- **Network play**: players who drop are counted once, and joining again after a failed try works.
- **Network play**: a yes or no question left open no longer drops you from the game.
- **Tunnel lamps**: their glow no longer shows through rock, tunnel walls or the road.
- **Sound**: after leaving a paused or wound replay, the next races keep their sound effects.
- **Wide screens**: the pointer in replay controls reaches the whole screen.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car
by car. Expect some reflections in the wrong place, paint that does not take its colour, and
tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets
better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- No app is signed: macOS and Windows ask you to allow it the first time (see Install).
- **Network races** work in all three modes, on macOS, Windows and Linux, over your **local network (LAN)**. They are **very beta**: expect problems and tell us what you find. Use the same version on every computer: an older one in the race may show a night race at dusk. There is no way to join an internet game from the menus yet. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux is new: it has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland.
  Tell us how it goes on yours.

## Tell us

This game is not finished and is not meant to be: what you find shapes what comes next.
Bugs: [Open an issue](https://github.com/BytesNRust/spirited-drive/issues), with `spirited-drive.log` (Customize Game, page 3, Open the log folder).
Ideas and questions: [Discussions](https://github.com/BytesNRust/spirited-drive/discussions). Please don't attach files from the original game.


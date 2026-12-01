**Spirited Drive** 0.11.0: *The Need for Speed* Special Edition (1996), rebuilt from scratch to run
natively on today's computers. This release brings network races to Windows, fixes the rear
mirror on reversed tracks, and makes the log more useful for bug reports.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.11.0-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.11.0-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.11.0-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.11.0-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The apps are not signed yet, so macOS and Windows ask you to allow them the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.11.0

- **Network races on Windows**: Windows now races on your LAN too, as macOS and Linux do. If the
  Windows firewall asks, allow the game.
- **A better log for bug reports**: the game keeps the logs of the last five runs, and keeps the
  one of the last run that did not end cleanly. Each starts with the date, system version, mode
  and data folder. The log files write your player's folder as `<user>` and your home folder as `~`.

## Fixes

- **Network play**: safer handling of data received from other computers.
- **Network play**: the mouse pointer keeps moving while the network games box looks for games.
- **Network play**: the chat in the pause menu can be typed in.
- **macOS**: when the system asks whether the game may reach your local network, it now says why.
- **Reversed tracks**: the rear mirror draws the road again, and a tunnel's roof no longer shows
  as a slab across it.
- **2x and 3x rendering**: skid marks, tyre smoke and rally dust keep their size.
- **Track map**: its frame no longer turns red with some cars (the Diablo and the Viper among them).
- **Intro**: the mouse pointer no longer shows over the movies.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car
by car. Expect some reflections in the wrong place, paint that does not take its colour, and
tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets
better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- No app is signed: macOS and Windows ask you to allow it the first time (see Install).
- **Network races** work in all three modes, on macOS, Windows and Linux, over your **local network (LAN)**: start the game on each machine, and the games on your network appear in a list. They are **very beta**: they have had little testing, so expect problems and tell us what you find. A simpler, better-looking multiplayer screen is on the way. There is no way to join an internet game from the menus yet. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux is new: it has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland.
  Tell us how it goes on yours.

## Tell us

This game is not finished and is not meant to be: what you find shapes what comes next.
Bugs: [Open an issue](https://github.com/BytesNRust/spirited-drive/issues), with `spirited-drive.log` (Customize Game, page 3, Open the log folder).
Ideas and questions: [Discussions](https://github.com/BytesNRust/spirited-drive/discussions). Please don't attach files from the original game.


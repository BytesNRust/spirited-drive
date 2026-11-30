**Spirited Drive** 0.11.0: *The Need for Speed* Special Edition (1996), rebuilt from scratch to run
natively on today's computers. This release brings network races to Windows, fixes the rear
mirror on reversed tracks, and makes the log more useful for bug reports.

## Install

**macOS** (11 or later, Apple Silicon and Intel)
1. Download `Spirited-Drive-0.11.0-macos.dmg`, open it and drag **Spirited Drive** to Applications.
2. The first time, macOS will say it cannot check the app. Right-click the app, **Open**, then
   **Open** again; or System Settings → Privacy & Security → **Open Anyway**.

**Windows 10 or 11, 64-bit**
1. Download `Spirited-Drive-0.11.0-windows-x64-setup.exe` and run it. It needs no administrator:
   it installs for you alone, in `%LOCALAPPDATA%\Programs\Spirited Drive`, and adds Spirited Drive
   to the Start menu.
2. The first time, Windows will warn that the app is from an unknown publisher, because it is not
   signed yet: **More info**, then **Run anyway**.

No installer? Download `Spirited-Drive-0.11.0-windows-x64.zip` instead, unzip it anywhere you can
write to (not Program Files) and run **Spirited Drive**. Same game, same warning.

**Linux, 64-bit (x86_64)**
- **Debian-based distributions** (Debian 12, Ubuntu 22.04 or newer, including those based on them, such as Linux Mint): download
  `Spirited-Drive-0.11.0-linux-amd64.deb` and open it with your software installer, or run
  `sudo apt install ./Spirited-Drive-0.11.0-linux-amd64.deb`. Spirited Drive appears in the
  applications menu.
- **Any other distribution:** download `Spirited-Drive-0.11.0-linux-x86_64.AppImage`, make it
  executable (`chmod +x`) and run it. It needs FUSE (the `fuse3` package on most systems); if
  you cannot install it, run the file with `--appimage-extract-and-run`.

`SHA256SUMS.txt` lists the checksum of every download, for all three systems.

On first start, point the game at your CD, folder or ISO. It copies what it needs. You need your own copy of the game: the PC Special Edition CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content.

**Updating?** On macOS, replace the old app. On Windows, run the new installer: it updates the old version in place. With the zip, delete the old Spirited Drive folder and unzip the new one in its place; do not unzip over it, because files a version removed would stay. On Linux, install the new .deb over the old one, or replace the AppImage file. Your profile, settings, records, mods and copied game files are kept (on Windows in `%APPDATA%\Spirited Drive`, on Linux in `~/.local/share/Spirited Drive`; no installer or uninstaller touches them).

**Uninstalling** on Windows: Settings → Apps → Spirited Drive. On Linux: `sudo apt remove spirited-drive`, or delete the AppImage. Your player folder stays.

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
- Network races work in all three modes, on macOS, Linux and Windows, and are made for your LAN.
  They are very beta, little tested so far; Windows is the newest.
- Linux is new: it has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland.
  Tell us how it goes on yours.

## Network races: LAN, and internet as an experiment

**On your LAN** the games appear in a list by themselves. If one does not show up, start the joiner
with the host's address (`--net-host IP:PORT`).

**Over the internet: experimental and very beta.** The connection is not encrypted and you play at
your own risk. Play only with people you trust, and close the forwarded port afterwards.
[How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).

## Tell us

This game is not finished and is not meant to be: what you find shapes what comes next.
Bugs: [Open an issue](https://github.com/BytesNRust/spirited-drive/issues), with `spirited-drive.log` (Customize Game, page 3, Open the log folder).
Ideas and questions: [Discussions](https://github.com/BytesNRust/spirited-drive/discussions). Please don't attach files from the original game.


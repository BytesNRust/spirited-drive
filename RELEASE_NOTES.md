**Spirited Drive** 0.10.0: *The Need for Speed* Special Edition (1996), rebuilt from scratch
to run natively on today's computers. Now on Linux as well as macOS and Windows. This release also brings a picture that fits your screen and its refresh rate, more paint colours for four cars in Restomod, and the same night light on every system.

## Install

**macOS** (11 or later, Apple Silicon and Intel)
1. Download `Spirited-Drive-0.10.0-macos.dmg`, open it and drag **Spirited Drive** to Applications.
2. The first time, macOS will say it cannot check the app. Right-click the app, **Open**, then
   **Open** again; or System Settings → Privacy & Security → **Open Anyway**.

**Windows 10 or 11, 64-bit**
1. Download `Spirited-Drive-0.10.0-windows-x64-setup.exe` and run it. It needs no administrator:
   it installs for you alone, in `%LOCALAPPDATA%\Programs\Spirited Drive`, and adds Spirited Drive
   to the Start menu.
2. The first time, Windows will warn that the app is from an unknown publisher, because it is not
   signed yet: **More info**, then **Run anyway**.

No installer? Download `Spirited-Drive-0.10.0-windows-x64.zip` instead, unzip it anywhere you can
write to (not Program Files) and run **Spirited Drive**. Same game, same warning.

**Linux, 64-bit (x86_64)**
- **Debian-based distributions** (Debian 12, Ubuntu 22.04 or newer, including those based on them, such as Linux Mint): download
  `Spirited-Drive-0.10.0-linux-amd64.deb` and open it with your software installer, or run
  `sudo apt install ./Spirited-Drive-0.10.0-linux-amd64.deb`. Spirited Drive appears in the
  applications menu.
- **Any other distribution:** download `Spirited-Drive-0.10.0-linux-x86_64.AppImage`, make it
  executable (`chmod +x`) and run it. It needs FUSE (the `fuse3` package on most systems); if
  you cannot install it, run the file with `--appimage-extract-and-run`.

`SHA256SUMS.txt` lists the checksum of every download, for all three systems.

On first start, point the game at your CD, folder or ISO. It copies what it needs. You need your own copy of the game: the PC Special Edition CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content.

**Updating?** On macOS, replace the old app. On Windows, run the new installer: it updates the old version in place. With the zip, delete the old Spirited Drive folder and unzip the new one in its place; do not unzip over it, because files a version removed would stay. On Linux, install the new .deb over the old one, or replace the AppImage file. Your profile, settings, records, mods and copied game files are kept (on Windows in `%APPDATA%\Spirited Drive`, on Linux in `~/.local/share/Spirited Drive`; no installer or uninstaller touches them).

**Uninstalling** on Windows: Settings → Apps → Spirited Drive. On Linux: `sudo apt remove spirited-drive`, or delete the AppImage. Your player folder stays.

## New in 0.10.0

- **Linux (64-bit)**: a .deb for Debian, Ubuntu and the systems built on them, and an AppImage for the rest. Pads rumble and wheels keep their force feedback. The game finds its files whatever their case, so a mounted CD or a copied folder works as it is. If your desktop has no file chooser, the first start says what to install.
- **Your screen's shape** (Restored and Restomod): Graphics Detail → Screen Format now has 16:10 and **Auto**, which takes the shape of your display, up to 21:9 (a 32:9 screen keeps bars at the sides). Auto is the new default; a format you picked yourself is kept.
- **Your screen's refresh rate**: Graphics Detail → Refresh Rate now has **Auto**, which draws at the rate of the display the game is on (75, 100, 165 Hz and so on), with vertical sync. The race itself runs at the same speed. Auto is the new default in Restored and Restomod; a rate you picked yourself is kept, and Stock stays at 30.
- **Replays without controls**: double click on the picture during a replay to hide its controls and the pointer; double click again to bring them back.
- **More paint** (Restomod): six colours for the Supra (Alpine Silver, Black, Deep Jewel Green and Royal Sapphire among them), eight for the 911 Carrera, eight for the 512TR with a darker Blu Sera, and six for the RX-7 with Brave Blue and Montego Blue Pearl. The detail masks of the 512TR, the RX-7 and the Supra have been touched up, so paint and lights sit where they should on those cars.
- **The same night on every system** (Restomod): the night light made from the terrain is now computed the same way on macOS, Windows and Linux, on Intel and Apple Silicon. A track at night looks the same wherever you play.

## Fixes

- **Network play**: safer handling of data received from other computers.
- **Windows**: with the display scaled to 125% or 150%, Whole scaling in a window no longer leaves a thick black frame around the picture.
- **Windows**: frames follow the display's vertical sync when its refresh rate fits the game's, for a steadier picture.
- **Windows**: game files of 2 GB or more are accepted.
- **Windows**: the installer and the installed-apps list name the publisher, Bytes & Rust.
- **Sound**: a sound device connected after the game started with none is now picked up.
- **Car Showcase** (Restomod): the SETUP tile no longer overlaps General.
- **Updates**: when the update check cannot reach the server, the log says why (offline, a timeout, no `curl`) instead of a bare error code.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car
by car. Expect some reflections in the wrong place, paint that does not take its colour, and
tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets
better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- No app is signed: macOS and Windows ask you to allow it the first time (see Install).
- Network races work in all three modes, on macOS and Linux: the Windows version has none
  yet. They are very beta, little tested so far.
- Linux is new: it has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland.
  Tell us how it goes on yours.

## Tell us

This game is not finished and is not meant to be: what you find shapes what comes next.
Bugs: [Open an issue](https://github.com/BytesNRust/spirited-drive/issues), with `spirited-drive.log` (Customize Game, page 3, Open the log folder).
Ideas and questions: [Discussions](https://github.com/BytesNRust/spirited-drive/discussions). Please don't attach files from the original game.

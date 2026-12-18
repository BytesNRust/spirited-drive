**Spirited Drive** 0.17.0 adds Spirited Drive Manager, which sets the game up step by step and lets you choose where your data lives.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.17.0-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.17.0-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.17.0-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.17.0-linux-x86_64.AppImage` |

On the first start, Spirited Drive Manager asks for your CD (a folder with its files, or an ISO image of your own disc) and where to keep your data. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept, in the same folder as before. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.17.0

### Manager

- **Spirited Drive Manager.** The downloads now include it beside the game: pick a profile and press Drive, with mouse, keys or gamepad. Its Setup page shows where your CD data, the game and your player folder are. This is the foundation for what comes next: installing mods and making the game your own, all from one place.
- **First-start assistant.** With no CD data yet, the Manager welcomes you, says what it is going to do and takes you through it step by step: your CD, where to keep your data, the copy, one question about usage data, then Drive.
- **Choose your data folder.** On a first install you can put the CD copy, saves, replays, settings and mods in another folder, for example on a second drive.
- **Move it later.** CHANGE on the Player folder row of Setup moves your data folder: it copies, checks the copy and only then deletes the old one. If the game is started with `--user` (a portable setup, or RecompLauncher), CHANGE is shaded.
- **Where to find the Manager.** On Windows it is in the Start menu, and the installer offers to open it when it finishes. On macOS it is the second app in the DMG. With the .deb and the AppImage it has its own entry in the applications menu (the AppImage's entries can be removed in Setup).
- **RecompLauncher:** its new "Open at start" setting chooses what Play opens: "Game" or "Manager".

### Game

- **Wheels and gamepads:** one with a switch or axis that stays pressed no longer locks the menus and the mouse.
- **Clear map** (Restomod): the clear minimap now lines up with the rev counter on 16:9 and 21:9 screens, as it does on 4:3.
- **Closing from outside** (kill, logout, shutdown) on macOS and Linux now also works while the first start's box is open.
- **Wide views:** cars you pass in wide views (21:9, higher field of view) no longer vanish at the side of the screen while still partly visible.
- **Skid marks** are a bit narrower.
- **Hiding the map** with M no longer makes it jump for a frame on wide screens.
- **Warrior as rival:** a single race can now use the Warrior as the rival when the Warrior Rival Car switch is on.
- **Rev counter** (Restomod '26): the T key hides and shows the rev counter in the external views.
- **Replay from the race menu:** the gamepad no longer vibrates in it.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Network races** work in all three modes, on macOS, Windows and Linux, over your local network (LAN) and over the internet. They are **very beta**: expect problems and let us know what you find. Use the same version on every computer. There is no server to find games: the host sends an invitation. Internet races are encrypted; LAN races are not. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Let us know how it goes on yours.

## Bugs and ideas

Found a bug? Got an idea? Or just want to say hi? We read everything, in the open, on [GitHub Discussions](https://github.com/BytesNRust/spirited-drive/discussions).

For a bug, [open an issue](https://github.com/BytesNRust/spirited-drive/issues) with `spirited-drive.log` (Customize Spirited Drive, Open the log folder). Please don't attach files from the original game.

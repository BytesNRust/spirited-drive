**Spirited Drive** 0.14.0 reworks Controls Setup and gives Restomod '26 a HUD cycle on F7, cars that keep their detail, and a Warrior the host decides for the whole game.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.14.0-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.14.0-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.14.0-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.14.0-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.14.0

- **Controls Setup in two levels.** The first screen has **Controller** (Device and Test), **Set up** (Keyboard keys, Controller buttons, Controller tuning, each marked Default or Changed), **Restore all defaults** and a **Help** section. The three old pages are one level down: Done keeps and Cancel undoes, each going up one level. The same screen in every mode.
- **Choose your controller.** **Device**: Auto, or a pad picked from the list, taking effect at once; Cancel puts the game back on the pad it had. **Test** shows the last button or axis you moved, live.
- **In-race hotkeys help.** Controls Setup, Help, **In-race hotkeys** lists the keys a race has, for the mode you are in.
- **Restomod: F7 cycles the HUD.** One press per step: everything shown, the map hidden, the map, the rev counter and (in an external view) the police radar hidden, then a clean screen with the top row hidden too, and back to everything. The start lights stay and M still hides and shows the map in the first three steps. The step lasts for the session and a race starts at it. Stock '96 and Restored '96 keep the original's F7.
- **Restomod: cars keep their detail.** Cars are always the high detail model, in the view and in the mirror, so none changes shape on its way near, and a far car seen from behind in low light has its pair of tail lamps. Cars come into view where the road does, following **View Distance**.
- **Network games: the host's Warrior decides.** The host's setting for the Warrior holds for the whole game: guests are offered the Warrior or not as the host is, and their Customize row shows "On (host)" or "Off (host)". Use the same version on every computer.
- **Network games: a new network version.** From 0.14.0 the network protocol is updated: a 0.14.0 game can't join games of older versions, and older versions can't join a 0.14.0 game. Everyone should update to the latest version to play together.
- **Restomod: the Warrior's mirrors are as sharp as the other cars'.** In the cockpit view the Warrior's mirror was low resolution; it is the same sharpness as the other cars' now. On the dash, the mirror no longer shows a comb of thin lines on wide screens (16:9 and 21:9).
- **Usage data counts the run you turn it on in.** Turning **Statistics: Usage data** on in Customize Game starts that run's session at once. The log now has one line for each post saying only whether it went out and the answer's status: no ID, no content. A support log can show that a post was sent.
- **Restomod: the Warrior in the car showcase.** A rival's page opens whatever your own car is (also when you drive the Warrior), the Warrior as a rival has its own page, and Next car and Previous go through the Warrior too.
- **Restomod: the car page, as the original's.** The red column titles of Best Times (TRACK, BEST TIME, TOP SPEED) always carry their shadow. The SETUP tile has no arrow and sits like the original's tiles: a 2 pixel frame, a 6 pixel shadow, and only its frame turning yellow when lit. In Car Setup, a row that takes a key lights up under the pointer, and the rows are the size of the original's Options rows.
- **Multiplayer: the tiles sit as Control Central's.** Host and Join are 7 pixels apart and Watch 12 below them, with the original's shadow, instead of far apart.
- **Opening a replay from another mode resizes the window less.** Stock '96 opening a Restomod '26 replay (or the other way round) resizes the window once going in and once coming back, where it did so at every step of the change; two modes with the same picture shape leave the window alone.

## README

The README now has a keys table ([docs/keys.md](https://github.com/BytesNRust/spirited-drive/blob/main/docs/keys.md)): every key the game reads in a race, in Control Central and for full screen, with its default and the modes where it differs. It also links the privacy page where it says what the game sends. The F7 row says what F7 does in each mode.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Network races** work in all three modes, on macOS, Windows and Linux, over your **local network (LAN)**. They are **very beta**: expect problems and tell us what you find. Use the same version on every computer. There is no way to join an internet game from the menus yet. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Tell us how it goes on yours.

## Tell us

This game is not finished and is not meant to be: what you find shapes what comes next.

Bugs: [Open an issue](https://github.com/BytesNRust/spirited-drive/issues), with `spirited-drive.log` (Customize Game, page 3, Open the log folder).

Ideas and questions: [Discussions](https://github.com/BytesNRust/spirited-drive/discussions). Please don't attach files from the original game.

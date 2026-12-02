**Spirited Drive** 0.13.0: *The Need for Speed* Special Edition (1996) on a new open-source engine, for today's computers. This release makes network games sturdier, uses any gamepad you plug in, adds optional usage statistics, and brings the Warrior's Car Showcase page to Restomod.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.13.0-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.13.0-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.13.0-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.13.0-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.13.0

- **Network games: leaving and coming back.** Leaving a link game now tells you why and takes you back to the Multiplayer screen, not to Game Mode: "You left the race.", "The host closed the game." or "Connection to the host lost." The other players are told once who left. When the last guest leaves a race, the host stays in its game and takes joins again in Control Central, and a second client can join after a race has ended.
- **Guests play in the host's mode** (Stock '96, Restored '96 or Restomod '26), told on joining, and get their own back when they leave.
- **Games of three or more players**: the game keeps going when a guest leaves or drops, the pause menu no longer gets stuck, and everyone is told who left.
- **Controllers**: a pad plugged in at any time is used, with no restart, and gamepads are preferred over other devices (Discussion #10).
- **Usage statistics, optional and off until you say yes.** The install asks once, at the end of setup. **Customize Game**, page 3, has one **Updates and statistics** control: Off, Only updates, or Usage data. Usage data covers sessions, races and their settings, the screens and options you use, network tries (never who you play with) and whether the game closed unexpectedly. It is pseudonymous: linked only by a random ID made on your computer, with no IP stored, and you can make a new ID or switch it off at any time. It is stored in the EU. What is sent and why: [privacy](https://bytesnrust.com/spirited-drive/privacy/).
- **Restomod: the Warrior has a Car Showcase page.** Its card opens the page, and Next and Previous from the other showcases reach it once it is unlocked. It is a first look at the page that added cars will have too. Stock '96 and Restored '96 are unchanged.
- **The radar detector in the cockpit lights its LEDs again** as the police get closer, along with the beeps (issue #14).

## README

The README now has a keys table ([docs/keys.md](https://github.com/BytesNRust/spirited-drive/blob/main/docs/keys.md)): every key the game reads in a race, in Control Central and for full screen, with its default and the modes where it differs. It also links the privacy page where it says what the game sends.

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

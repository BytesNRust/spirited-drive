**Spirited Drive** 0.14.1 fixes network games of three or more when a guest is lost during a race.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.14.1-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.14.1-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.14.1-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.14.1-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## Fixed in 0.14.1

- **Network games of three or more: a lost guest no longer takes another one with it.** When a guest left or lost the connection during a race, the other guest was thrown out about a minute later. Now both stay in and the race ends normally.
- **Network cups and tournaments go on after a guest is lost.** The host no longer waits for the lost guest between segments, and the lost guest stays out of the next segments instead of holding the race up. A guest who stood aside on purpose still races the next segment.
- **The host can take a new guest again.** After a race in which a guest was lost, the host frees that seat, so another player can join the next race.
- **Network games: a player waiting in the lobby keeps their place.** When the host opened the game again after a race, a guest who had been waiting while the host's game was shut could be dropped from the list after a while although they were still there. They now keep their seat.
- **Controls Setup: the screens fade like the other menus.** Going from the main Controls Setup screen to a page and back now goes through black, as the other menus do.
- **Controls Setup: the mouse over Defaults no longer lights Done.** On the Keyboard keys page, the mouse over the lower part of Defaults lit Done, and a click there closed the page. Defaults now lights and does its own job.
- **Customize Game: one key press moves one row.** On the Customize Game screen the arrow keys moved the focus two rows at a time, skipping every other row, and Page Down turned two pages. Each press now moves one row or one page.
- Update every computer: the fixes are on both the host and the guests.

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

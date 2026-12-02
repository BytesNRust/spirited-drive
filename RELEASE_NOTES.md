**Spirited Drive** 0.12.1: *The Need for Speed* Special Edition (1996), rebuilt from scratch to run
natively on today's computers. This release adds the European release of the game, explains clearly
when a copy of the game does not work, and the macOS download is now signed and notarized by Apple.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.12.1-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.12.1-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.12.1-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.12.1-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.12.1

- The European English/German Special Edition (July 1996) now works (#7, #9).
- **macOS: signed and notarized by Apple.** The download opens without the Gatekeeper warning.

## Fixes

- **A different NFS_WIN.EXE** now ends the game with a clear message box that says what differs and
  to choose the folder of the PC Special Edition CD, instead of only writing a line in the log.
- **First-run window**: when the different file is NFS_WIN.EXE, the window names it and no longer
  offers "Use anyway" (the game would stop at every start).

## README

The README now lists which copies of the game work: the PC Special Edition (June 1996) and the
European English/German release (July 1996). The 1995 DOS-only CD, the Japanese edition, console
versions and patched exes do not. Bug reports now ask which copy you have and the text printed on
the disc.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car
by car. Expect some reflections in the wrong place, paint that does not take its colour, and
tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets
better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Network races** work in all three modes, on macOS, Windows and Linux, over your **local network (LAN)**. They are **very beta**: expect problems and tell us what you find. Use the same version on every computer: an older one in the race may show a night race at dusk. There is no way to join an internet game from the menus yet. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux is new: it has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland.
  Tell us how it goes on yours.

## Tell us

This game is not finished and is not meant to be: what you find shapes what comes next.
Bugs: [Open an issue](https://github.com/BytesNRust/spirited-drive/issues), with `spirited-drive.log` (Customize Game, page 3, Open the log folder).
Ideas and questions: [Discussions](https://github.com/BytesNRust/spirited-drive/discussions). Please don't attach files from the original game.


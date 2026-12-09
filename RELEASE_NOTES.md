**Spirited Drive** 0.16.1 makes network races drop a guest whose game stopped answering, and makes joining a race easier.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.16.1-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.16.1-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.16.1-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.16.1-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.16.1

- **A silent guest is dropped from a network race.** When a guest's game stops answering for 40 seconds, the host now always drops it from the race and its car is taken over, as when a guest leaves.
- **The menu music no longer goes quiet.** It was silent on one start in twelve, and it stopped while a Port, IP or name box was open.
- **The host's invitation message leaves no pieces of its frame** on the screen after it disappears.
- **One paste fills the whole address.** Copying the invitation as a host now copies IP:PORT#KEY; pasting it in the guest's IP field fills the IP, the port and the key at once.
- **Clearer red messages** in the Port and IP boxes tell you what is wrong.
- **The join and watch screen** shows the game version in its network check, has a CANCEL of its own in the race box, and no longer cuts long connection messages at the right edge.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Network races** work in all three modes, on macOS, Windows and Linux, over your local network (LAN) and over the internet. They are **very beta**: expect problems and tell us what you find. Use the same version on every computer. There is no server to find games: the host sends an invitation. Internet races are encrypted; LAN races are not. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Tell us how it goes on yours.

## Tell us

This game is not finished and is not meant to be: what you find shapes what comes next.

Bugs: [Open an issue](https://github.com/BytesNRust/spirited-drive/issues), with `spirited-drive.log` (Customize Game, page 3, Open the log folder).

Ideas and questions: [Discussions](https://github.com/BytesNRust/spirited-drive/discussions). Please don't attach files from the original game.

**Spirited Drive** 0.16.0 brings races over the internet from the menus, encrypted with an invitation key, new Host a race and Join a race screens, steadier network races, an easier keyboard walk along the bottom of Customize Game, and its own colours for the Lunar Springs pause map.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.16.0-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.16.0-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.16.0-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.16.0-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.16.0

- **Host a race, on its own screen.** Host a race now opens a screen laid out like Join a race: choose the connection type, LAN or INTERNET, see your computer's local IP (HOST IP), and set the port, 9495 for LAN and 9496 for INTERNET; each type remembers its own. HOST RACE below the port opens the race. An internet race is encrypted with a new invitation key each time you host: everything the game sends is encrypted, and only players with the key can join or even get an answer. The host sees the invitation (port and key), already copied to the clipboard, to send to friends; the new INVITE... button on Control Central shows it again. Your router must let that UDP port through to the HOST IP; your public IP is shown on the router. [How it works](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- **Join a race and Watch a race, redesigned.** The screen now asks how to connect: LAN or INTERNET, the host's IP and port (each type remembers its own), and on INTERNET the host's key. SEARCH RACES lists the races on your LAN that use port 9495 (for a LAN race on another port, type its IP and port); CONNECT joins the host you typed. Paste a whole invitation into any field to fill everything at once. The keys walk the whole screen, and the races box scrolls to the race you pick.
- **Customize Game, along the bottom.** Left and Right now walk Done, the left page arrow, the right page arrow and Cancel, one lit at a time, and go round from Cancel back to Done. Return or a click on a page arrow turns the page its way; Page Down still turns it too.
- **New network ports: 9495 and 9496.** LAN races now use UDP port 9495 instead of 15000, and internet races 9496. Update every computer: a 0.15.0 game no longer finds this version's races on your LAN, nor this version a 0.15.0 game's. To join a 0.15.0 host, type its IP and the port 15000 in Join a race. If your firewall or router has a rule for port 15000, change it to 9495 (LAN) or 9496 (internet).
- **The key stays in memory.** The invitation key is never written to disk or to the log. The key you type to join is wiped from memory when you leave the Multiplayer screens or quit.
- **Steadier network races.** A race no longer drops a player when one computer stalls for a second or two (a window dragged, a slow disk, a Wi-Fi hiccup): the others wait for it, as for a slow player. And a race no longer goes on forever after the host's game froze for a long time; a guest that fell too far behind now leaves the race instead.
- **Lunar Springs pause map.** On Lunar Springs, the pause menu's track map is now in the moon's greys, with its red racing line, instead of Rusty Springs' desert colours.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Network races** work in all three modes, on macOS, Windows and Linux, over your **local network (LAN)**. They are **very beta**: expect problems and tell us what you find. Use the same version on every computer. You can join a game over the internet by typing the host's address, but there is no server to find games. A game is encrypted only when its host gives it an invitation key. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Tell us how it goes on yours.

## Tell us

This game is not finished and is not meant to be: what you find shapes what comes next.

Bugs: [Open an issue](https://github.com/BytesNRust/spirited-drive/issues), with `spirited-drive.log` (Customize Game, page 3, Open the log folder).

Ideas and questions: [Discussions](https://github.com/BytesNRust/spirited-drive/discussions). Please don't attach files from the original game.

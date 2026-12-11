**Spirited Drive** 0.16.2.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.16.2-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.16.2-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.16.2-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.16.2-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.16.2

- **Play with the gamepad alone.** Start opens the Race menu and Back / Select pauses; B cancels in the menus of every mode. Every in-race hotkey (F1 F2 F3 F5 F6 F7 F8 F9 F12 and M) can be given a pad button on the new Controller hotkeys page, and there are new Next car view and Previous car view actions. The replay controls answer the pad too: the D-pad moves, A presses, B leaves.
- **An on-screen keyboard for the pad.** In the name box and in the address, port and key boxes, a pad button opens a keyboard under the box: A types, X deletes, Start accepts and B cancels. A row of Space, Shift, OK and Cancel sits under the keys, and the name box has a 123 key for symbols. Customize Game has a switch for it (Miscellaneous, on by default). The selection box sits on its key and the typed name stays yellow. Customize's confirm hint says «A again» when you last used a pad button.
- **Control Central's INVITE... button** can be reached with the keys and the pad, also in a head to head race (Up from the car).
- **Controls Setup is tidier.** The Help section is gone, Keyboard hotkeys come right after Keyboard keys, and a row's background no longer cuts the bottom of the row above it.
- **Every car's own colour has a name.** The player's card and the colour choice in Car Setup show it (Rosso Corsa, Sebring Silver and the rest) instead of «Default»; the Warrior's colour is Phantom Purple. The card's colour and ABS/TC badges stand on the same rows on every car and keep their colours while the card fades in.
- **Restore the controller's buttons.** The buttons page ends with a Defaults row that brings back the default bindings and leaves your tuning and keyboard alone.
- **The host's invitation message** stays three times as long on screen and says only that it is copied. A LAN race now copies IP:PORT, and INVITE... shows it.
- **Tunnels in Restomod.** The car and the road no longer come out brighter at a tunnel's mouth than the shaded road just outside, and inside the tunnel the light follows the road. The mouths darken toward the tunnel road's texture.
- **Night in Restomod.** Road signs, road paint and walls that share a colour with a lamp are darkened and haloed like the rest of the scene, and no longer glow as if they were lamps. Lamp halos and lightning flashes cost much less time per frame; the pictures are the same.
- **A smoother start to a race.** The light tables are made while the race loads, not inside its first frame, so the first moments hitch less.
- **Slower computers start at 1x.** A computer with two logical cores or fewer now starts at 1x render scale in every mode: a 2010 MacBook went from 13 to 35 frames a second. Computers with more cores keep the mode's scale, and a scale you saved stays as you saved it and can be raised.
- **Software renderer on a 60 Hz screen** no longer stops at 30 frames a second.
- **New reflective masks** for the Probe, the Warrior, the Wagon, the SunBird and the Vandura (low detail), for scenery on TR6, and a corrected set for Coastal 1, which had a few reflective pixels left.
- **Smaller fixes.** The SETUP tile on the CD pages casts its shadow again (it was solid black). Customize page 3 names the Start Screen choices Single player, Multiplayer and Game Mode, and its groups have a blank line between them; your saved choice is unchanged.
- **Higher CPU priority.** The game now asks macOS and Windows for a higher priority so other programs steal less time from a race. It may help the micro-stutter some of you see (#417), which this release does not fix; we are still working on it. `TNFS_PRIORITY=0` turns it off. `TNFS_FRAME_STATS=1` logs the frames that took 50 ms or more, what each one built, the race's loading phases and the files that took long to save, and the log now says the render scale and threads when a race starts. That helps us map the stutter.
- Under the hood: the automated tests run faster and more reliably.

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

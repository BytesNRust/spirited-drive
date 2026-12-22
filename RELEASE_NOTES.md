**Spirited Drive** 0.18.1.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.18.1-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.18.1-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.18.1-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.18.1-linux-x86_64.AppImage` |

On the first start, Spirited Drive Manager asks for your CD (a folder with its files, or an ISO image of your own disc) and where to keep your data. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept, in the same folder as before. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.18.1

- **Every tuning row for any device.** Controls Setup, Controller, Tuning now shows every row whatever the device is: a gamepad can set Wheel rotation and the wheel's force rows, and a wheel base the pad's rows. Wheel rotation under 360 degrees now also works on a stick or pad, for a quicker full steer.
- **Device type.** A new row under Controller, between Device and Test: Auto (what the device says it is), Wheel or Gamepad. Use it when a wheel is read as something else, for example a wheel base in a console (PS4 or PS5) compatibility mode: set it to Wheel and the wheel's rows and menu buttons appear. Refs #549.
- **Added cars with many textures.** A car's masks now reach every one of its textures, not only the first 32, so an added car with more shows its masked paint, glass and lamps on all of them.
- **Digital speed with the ZR-1's cockpit.** An added car that borrows the ZR-1's cockpit now shows its digital speed.
- **Distance on added tracks.** Added and imported tracks now show the right distance and average speed.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Wheels:** the new force feedback was tuned on a few wheels, so how it feels will differ from one wheel to another. If yours feels wrong, tell us the model and what it does, with `spirited-drive.log`.
- **Network races** work in all three modes, on macOS, Windows and Linux, over your local network (LAN) and over the internet. They are **very beta**: expect problems and let us know what you find. Use the same version on every computer. There is no server to find games: the host sends an invitation. Internet races are encrypted; LAN races are not. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Let us know how it goes on yours.

## Bugs and ideas

Found a bug? Got an idea? Or just want to say hi? We read everything, in the open, on [GitHub Discussions](https://github.com/BytesNRust/spirited-drive/discussions).

For a bug, [open an issue](https://github.com/BytesNRust/spirited-drive/issues) with `spirited-drive.log` (Customize Spirited Drive, Open the log folder). Please don't attach files from the original game.

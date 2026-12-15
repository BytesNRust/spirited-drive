**Spirited Drive** 0.16.5 asks before the window closes, keeps your saves and replays in their own folders, and smooths the picture when traffic is moved.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.16.5-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.16.5-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.16.5-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.16.5-linux-x86_64.AppImage` |

On the first start, point the game at your CD, a folder with its files, or an ISO image of your own disc. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.16.5

- **No more jumps when traffic is moved.** Above 30 fps, the whole picture could jump ahead and stand still for a frame when the road moved a traffic car. Now only that car is affected and the rest stays smooth. This was the cause of the periodic stutter some of you reported (#417); let us know if you still see it.
- **Closing the window asks first.** The window's close button (or Cmd-Q) now asks the game's Exit question on any screen after the first-run wizard. Yes leaves; No takes you back to exactly where you were. A race is paused first, and Customize and Controls Setup with unsaved changes say so. In a network race the race keeps running; a guest or host who closes the window leaves like the race's own Quit, and the others are told.
- **Saves and replays in their own folders.** Saved games (.SAV, .VAR) go to a saves folder and replays (.RPL, .RPX) to a replays folder inside your player folder. What is at the root moves there once, at the first start; a file already in the way stays where it is and nothing is overwritten.
- **Body shine in Customize.** A new row, Off / Soft / Full, sets the reflection on the cars' paint (glass and lamps are as before). Restomod only; Full by default.
- **Audio sliders** move further the longer you hold Left or Right (and the pad), and dragging a knob with the mouse follows the pointer exactly.
- **Rain on a slope.** A car sliding across its heading on a hill no longer makes the rain's centre jump from the sky to under the car.
- **Ferrari 512 TR.** The rear marker lamp strip on its right side shines like glass instead of matte. Restomod only.
- **Smaller:** a race's log now says its render scale and render threads, which helps when you send a log; the smooth sky is a little cheaper to draw, with the same picture.

## Always in the workshop

Restomod's car shine and colours and its track lighting are being tuned track by track and car by car. Expect some reflections in the wrong place, paint that does not take its colour, and tunnels or shadows that look off. The engine is solid; this is art and tuning, and it gets better with every update. Stock '96 and Restored '96 are not affected.

## Known issues

- The Windows app is not signed: Windows asks you to allow it the first time (see Install).
- **Network races** work in all three modes, on macOS, Windows and Linux, over your local network (LAN) and over the internet. They are **very beta**: expect problems and let us know what you find. Use the same version on every computer. There is no server to find games: the host sends an invitation. Internet races are encrypted; LAN races are not. [How to play](https://github.com/BytesNRust/spirited-drive/blob/main/docs/online.md).
- Linux has been tried on Ubuntu, Linux Mint, Debian and Fedora, on X11 and Wayland. Let us know how it goes on yours.

## Bugs and ideas

Found a bug? Got an idea? Or just want to say hi? We read everything, in the open, on [GitHub Discussions](https://github.com/BytesNRust/spirited-drive/discussions).

For a bug, [open an issue](https://github.com/BytesNRust/spirited-drive/issues) with `spirited-drive.log` (Customize Spirited Drive, Open the log folder). Please don't attach files from the original game.

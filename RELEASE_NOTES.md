**Spirited Drive** 0.18.0 brings a new feel to steering wheels: finer steering, a choice of steering curve, real force feedback and tyre-slip vibration.

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.18.0-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.18.0-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.18.0-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.18.0-linux-x86_64.AppImage` |

On the first start, Spirited Drive Manager asks for your CD (a folder with its files, or an ISO image of your own disc) and where to keep your data. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept, in the same folder as before. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.18.0

### Steering wheels

Everything in this section is for wheels only. The keyboard and gamepads steer and feel as before.

- **Fine steering.** A wheel now steers with its full resolution in every profile, not in coarse steps. A race recorded with a wheel keeps those values, so its replay plays back the same.
- **Steering curve.** A new row on the Steering page: Linear, Soft or Very soft. Soft and Very soft make small turns of the wheel count for less around the centre, for easier straights. Original and Auto read as Linear.
- **Wheel rotation.** A new row on the Steering page, from 180 to 900 degrees (360 to start): the full steer is at the rotation you set. On Logitech wheels the range is set for you at start; on other wheels a spring pushes back past the stop.
- **Steering force.** The wheel now feels the front tyres: the force follows the sideways load on the front axle, grows with speed and gets lighter as the tyres let go. A centring spring grows with speed too.
- **Feedback page.** New rows for Steering force, Centring and Tyre slip, and Test feedback now fires each effect on its own, over a road with a light texture.
- **Tyre slip vibration.** The wheel vibrates when you lock the brakes, when ABS pulses, when the wheels spin and when the front or rear tyres slide. The strongest cue wins, and a change of strength no longer restarts the effect.
- **Menus with a wheel.** In the menus a wheel now uses its hat and two buttons, Menu accept and Menu back (the gear paddles work too), and no longer reacts to its steering or pedals. Controls Setup, Controller buttons page, has the two rows, with their defaults shown.
- **Pedals:** a pedal on an axis the wheel has not reported yet now reads as released. Before, a pedal that rests at one end could brake by itself with the brake lights on.
- **Steady force fix:** the steady steering force now goes to the steering axis only. On some Logitech drivers it could be weakened or kick at full strength with the wheel centred.
- **Replays:** a replay keeps the wheel's fine steering. Replays from earlier versions play as before. An older version of the game still plays a `Replay.rpl` that has it, but refuses a `Replay.rpx` that has it.

### First start and Manager

- **First Play opens the Manager once.** With the Manager's easy setup, your first Play shows its welcome, one question about usage data, and Play with Restored '96.
- **RecompLauncher:** it can copy your CD in a step without a window, and the usage question comes at the first start when the copy came before it. Under RecompLauncher, Setup says "RecompLauncher keeps your files here." and its data folder button is shaded.
- **Usage data row.** Setup has a USAGE DATA ON or OFF row with a TURN ON or TURN OFF button. The CD row is gone: PLAYER DATA covers it.
- **First start fixes:** a first start whose box could not be shown is now still a first start the next time, and it keeps the mode you picked in the meantime.
- **Steam Deck and small screens:** the game now opens full screen on a Deck or a screen too small for the Manager's window, as the Manager does.

### Controls and screen

- **Rev counter key.** Controls Setup lists the T key, on the controller hotkeys and the keyboard hotkeys pages, with Follow a car (Alt+Ctrl+1 to 8). In Stock '96 and Restored '96 the row says "only in Restomod".
- **Map turn** (Restomod '26): M turns the map round, as T turns the rev counter. It stays turned while you step through F7 views and across the races of a session, and it works in the clean screen too.
- **Headlights** (Restomod '26): a headlight's lens now shines like the car's body instead of glass. It was too bright, even with Soft.
- **Single Race:** the Warrior rival's card now shows its name, as Head to Head does.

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

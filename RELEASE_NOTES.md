**Spirited Drive** 0.21.0 is our Christmas release, three days after 0.20.0: replays you hear from the television camera, traffic in single races, rivals that slip in rain and snow, and tournaments that remember where you were.

<p>
<img width="425" alt="A replay seen from a helicopter camera, two cars on a wet road" src="IMAGE-1" />
<img width="320" alt="A single race on City at dusk with traffic on the road" src="IMAGE-2" />
</p>

## Install

Download the file for your system below:

| System | File |
|---|---|
| macOS 11 or later, Apple Silicon and Intel | `Spirited-Drive-0.21.0-macos.dmg` |
| Windows 10 or 11, 64-bit | `Spirited-Drive-0.21.0-windows-x64-setup.exe` (no administrator needed), or the `.zip` |
| Debian 12, Ubuntu 22.04 or newer, Linux Mint | `Spirited-Drive-0.21.0-linux-amd64.deb` |
| Other Linux distributions, 64-bit | `Spirited-Drive-0.21.0-linux-x86_64.AppImage` |

On the first start, Spirited Drive Manager asks for your CD (a folder with its files, or an ISO image of your own disc) and where to keep your data. Spirited Drive contains no EA content. The Mac app is signed and notarized by Apple. The Windows app is not signed yet, so Windows asks you to allow it the first time. Step by step: **[Windows 11](https://bytesnrust.com/spirited-drive/windows-11/)** · **[Mac](https://bytesnrust.com/spirited-drive/macos/)** · **[Linux](https://bytesnrust.com/spirited-drive/linux/)**. `SHA256SUMS.txt` has the checksum of every download.

**Updating?** Install the new version over the old one; your profile, settings and records are kept, in the same folder as before. With the Windows zip, delete the old folder first: don't unzip over it.

## New in 0.21.0

There is a lot under the tree: a steadier television helicopter, more say over a wheel's force feedback, more traffic in Head-to-head, a better ghost car and a few new switches as well. Try them and tell us how it goes.

### Television cameras in replays

- **Sound from the camera.** In Restomod, you hear a replay from where the television camera stands: engines, tyres, sirens and crashes grow louder as they come near and pass from one side to the other.
- **The cameras look for the car.** Where the ground, trees, signs or house fronts would hide it, a camera changes side, distance or height, and the helicopter changes side or comes nearer.
- **A news helicopter.** The helicopter shots now film the way television news does: the distance changes along the road, the zoom moves, the camera drifts slowly round the car and the picture trembles a little. The view widens when another car is close.
- **Steady helicopter.** The car no longer shakes when seen from the helicopter cameras.
- **Police chases.** While a police car with its lights on is after the car, AUTO often looks back at the chase from ahead, and the helicopter widens its view as the police car gets close.
- **Calmer AUTO.** It opens on the helicopter ahead, and no longer jumps between frames when it shows the race's own views.
- **AUTO skips hidden shots.** When something would hide the car for a good part of a shot, AUTO shows the helicopter ahead or the chase view instead.
- **What is in front stays in front.** The car being followed is no longer drawn on top of rivals and scenery that are nearer the camera.
- **Pause is still.** Tyre smoke no longer keeps moving in a paused replay, the front wheels stay as they were when you paused, and after a rewind or fast-forward the picture shows the new moment as soon as you let go of the button.

### Traffic in single races

In Restomod, a single race can now have traffic: five cars on City, Coastal and Alpine, and a police car where the track has police. The traffic stays around you, so rivals far away do not meet it. It is off by default: turn it on in Customize Spirited Drive, Driving, under Single race. The original circuits and tournaments stay as they were. Records set with it say MORE CARS in their row, and 0.20.0 cannot play its replays. This is new and little tested.

### Rivals in rain and snow

In Restomod, the computer's rivals now lose grip in rain and snow as you do: they brake earlier and take bends more slowly. You notice it most on snow; in rain the difference is small. Dry races are unchanged.

### Tournaments

In Restomod, each new tournament's card shows your best place and the race you are on. A tournament you left half way says which race it is at when you choose RACE, and offers Continue or Start again.

The card also shows the race's own weather, time of day and laps, finished races stay in the track selector, and the car page steps through every car.

### Wheels

- **Weight when slow.** The wheel is heavier while the car is slow or stopped and lightens as you speed up. Set it on the Force feedback page.
- **A Test beside each effect** plays it on its own. Effects now go up to 200 %, there is a new minimum force row, and the page warns you when steering force and vibration together are more than the wheel can give.
- **Menu buttons.** In the menus, Accept and Back can now use a button you already use in the race.
- **Gamepads.** The Road effects Test now rumbles instead of saying it is for wheels only.

### More traffic in Head-to-head

In Restomod, Traffic in the Head-to-head block has a new choice, **More**: ten traffic cars instead of six, whatever the difficulty, with up to eight of them on the road at once instead of four. Records set with it say MORE CARS in their row, and the replay keeps every car (0.20.0 cannot play those replays). It does not apply to network races. New and little tested.

### The ghost car

In Restomod's time trial, the ghost of your best lap now wears the colour the lap was driven in, and you can see it in the rear view mirror. Customize Spirited Drive, Driving has a Ghost car row to show or hide it, the same as the G key. 360 Camera has moved from that page to Race screen.

**Going back to 0.20.0** after playing this version loses your ghosts.

### New switches

In Customize Spirited Drive:

- **Pedal and steering gauges.** Restomod can show how far you press the gas and the brake, and how far you turn the wheel, while you race. It is off by default, on the Race screen page. New and little tested.
- **Police radar beep.** Restomod can turn the beep off; the lights stay on. New and little tested.
- **No flip on crash.** A new cheat: your car takes every crash as a bump and stays on the road. Its records are kept apart, marked NO FLIP, and it is off in network races. New and little tested.
- **Particle effects,** Original or Improved, in Restomod. It replaces the Effects row in Graphics Detail, and now covers the wheels' spray and dust as well as sparks and exhaust vapour.

### Traffic colours

In Restomod, with car colours on, the traffic comes in varied colours. New and little tested.

### Network races

**Everyone needs 0.21.0:** it does not play online with 0.20.0 or older, so update every computer before you play together.

**Traffic for two.** Online, a single race of exactly two players has it when the host is in Restomod and has it on: five traffic cars and no police. With more players the race has none. New and little tested.

### Fixed

- With traffic on, your race place no longer counts traffic and police cars, and a traffic car's horn no longer sounds like a rival's.
- Exhaust vapour stays at the pipes of a standing car on slopes and banked roads.
- The silver shine is back on the cars' dark window glass. It had been missing since 0.18.0.
- At night and in tunnels, a car is no longer drawn all black for a moment.
- Clicking Done with the mouse in a replay opened from the pause menu no longer freezes the screen.
- The text we added to the menus (Graphics Detail, Controls Setup, Customize Spirited Drive, Game Mode, our credits and the CHEATS ENABLED banner) now has the soft shadow of the original menus.
- The shadow under menu items is a little lighter.
- On a very slow computer, one tap of a key in a menu no longer counts more than once.

Mods cannot be installed from the downloads yet. For those already building them: a tournament file can leave the time of day and the weather to the player, a track with only midday art can be raced mirrored, an added circuit can have traffic and police in Restomod (in a single race, traffic only, new and little tested), an added car can show its speed in figures and its revs as a bar, a car without pop-up headlights can be given them, and an added track can hold up to 2048 scenery objects, placed up to 4096 times ([modding guide](https://github.com/BytesNRust/spirited-drive/blob/main/docs/modding.md)).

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

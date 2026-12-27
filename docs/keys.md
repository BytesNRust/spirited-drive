# Keys and their defaults

Every key the game reads in a race and in Control Central, with its default and what it does, read from the code (`game/race/race_keys.c`, `hud_keys.c`, `game/viewer/drive_keys.c`, `drive_input.c`, `drive_bumper.h`, `drive_pause.c`, `game/race/race_schedule.c`, `game/frontend/central_keys.c`, `config_dat.c`, `game/sys/port_controls.*`, `game/platform/fullscreen_key.h`).

The driving keys can be changed in Options → Controls setup (the keyboard's keys, pad buttons and axes). Everything else on this page is fixed. Where a key differs by mode, the last column says so: Stock '96, Restored '96 and Restomod '26 are the three modes of [playing.md](playing.md).

## Driving, keyboard (Options → Controls setup)

| Action | Default key | Notes |
|---|---|---|
| Steer left | Left arrow | |
| Steer right | Right arrow | |
| Accelerate | Up arrow | |
| Brake | Down arrow | |
| Gear up | A | |
| Gear down | Z | With the German game language the default is the key marked Y on a German keyboard. |
| Handbrake | Space | |
| Horn | H | |
| Camera (the chase camera's next view) | C | With the German game language the default is K. It acts once per press. |
| Nitro start | N | Only with the Nitro cheat on: hold it at the start for the launch. Not in config.dat; set in Controls setup. |
| Look back | B | Only with the 360 Camera on (Customize Spirited Drive, Race screen, 360 Camera): hold it to turn the 360 camera about. Not in config.dat; set in Controls setup. |

Escape, the function keys and P are kept by the game and cannot be given to a driving key.

## Driving, pad or wheel (defaults, as an SDL gamepad names them)

| Action | Default | Notes |
|---|---|---|
| Steer | Left stick, or D-pad left and right | |
| Accelerate | Right trigger | |
| Brake | Left trigger | |
| Gear up | South button (A on Xbox, Cross on PlayStation) | |
| Gear down | East button (B, Circle) | |
| Camera | West button (X, Square) | |
| Handbrake | North button (Y, Triangle) | |
| Nitro start | Right shoulder | |
| Look back | Left shoulder | 360 Camera only. |
| Race menu | Start | Presses Esc: opens the race menu, and in a pause ends it (the same rules as the key). |
| Pause | Back / Select | Presses P. |
| Horn | none | A button can be given to it: it presses the horn's key. |

Dead zone 0 %, sensitivity 100 %, force feedback strength 30 %. All of it is set in Options → Controls setup and kept in `controls.cfg`.

## In a race

| Key | Does | Default | Modes |
|---|---|---|---|
| F1 | Turns the bumper view's rear-view mirror on and off | Off | Restomod only. In Stock and Restored the key does nothing (the exe's F1 is off in the port). |
| F2 | Turns the bumper view's police radar on and off | Off | Restomod only, and not for a guest in a network race (the host decides). In Stock and Restored the key does nothing. |
| F3 | Steps the view distance: Far, Medium, Close, Ultra, then Far again | Far, or Ultra when the mode starts at Ultra (Graphics Detail: View Distance) | Restomod has the Ultra step. Stock and Restored cycle the exe's three: Far, Medium, Close. |
| F4 | No function | | The exe's sky toggle is off in the port. |
| F5 | Sound off and on | On | All modes. The choice stays for the next race. |
| F6 | Rival car markers (the coloured triangles over the other cars) on and off | On | All modes. In Restomod the choice is written to the mode's file and is the same as Customize Spirited Drive, Race screen, Rival car markers. In Stock and Restored it lasts the race you are in. |
| F7 | Restomod: cycles the HUD, one press per step: everything shown, the map hidden, the map, the rev counter and (in an external view) the police radar hidden, a clean screen with the top row hidden too, then back to everything. Stock and Restored: flips the top row's redraw and redraws its labels | Everything shown | Restomod: the start lights stay; M turns round what the step says about the map in every step, as T does the rev counter (its turn is kept through the steps, so M's choice is not lost when F7 goes on); the step is kept for the session, not saved, and a race starts at it; the Race screen's Rev counter gauge row (Hidden) combines with the steps and keeps the police radar. Stock '96 and Restored '96 keep the original's F7. |
| F8 | Switches the top row between its layouts; on the drag strip there is a third one, with the splits | The first layout | All modes. |
| F9 | Asks for the replay of the race you are in (the directed replay while racing). In the dash and bumper views it also flips the dash's camera | | All modes. A recording must be running. |
| T | Restomod: hides the rev counter of the external views, and shows it again on the next press | Shown (or as the Rev counter gauge row and F7's step set it) | The press turns round what the row and the step say; the dash and bumper views' dial stays; the police radar follows F7's step alone; the choice is kept for the session, not saved. Stock '96 and Restored '96 have no T. |
| G | Restomod, time trial: hides the ghost car, and shows it again on the next press | Shown | The dash keeps comparing against the ghost's times; the choice is kept (`ghost`) and is the same as Customize Spirited Drive, Driving, Ghost car. Stock '96 and Restored '96 have no ghost. |
| F12 | Shows the 3D render stats overlay | Off | Restomod only. The choice is written to the mode's file (Customize Spirited Drive, Race screen, 3D render stats). |
| M | In the dash view, hides and shows the map in the dash's box (the box can hold the gear lever instead) | The map | All modes (Restomod: the turn is kept for the session, not saved, and goes with F7's steps, see F7). The start is Customize Spirited Drive, Race screen, Right panel: Map, Clear map (the outside views' map over the road with no box), Gear lever or Hidden. M is config.dat's "parts" key. |
| Alt + Ctrl + 1 to 8 | Follows car 1 to 8 (the view of that car) | Your own car | Cars 3 to 8 only in a race with more than two cars, or with Right Shift held too. |
| P | Pauses; P again resumes | Pad: Back / Select | All modes. |
| Esc | Opens the race menu. In a pause, Esc also ends the pause | Pad: Start | All modes. Not in a replay, not in the first 2 seconds of a race, and a second press within 3 seconds of the last is ignored. |

Options → Controls setup → Keyboard hotkeys lists the race's keys, read only (T and Alt + Ctrl + 1 to 8 among them).

Each of the hotkeys above (F1, F2, F3, F5, F6, F7, F8, F9, F12, M and T) can also be put on a pad or wheel button: Options → Controls setup → Controller → Hotkeys has a row for each, with no button by default, and the button then presses the key. Everything the table says of the key holds for the button (the modes, the Restomod-only ones, the replay having to be running); the keys stay as they are. Pause and Race menu have their rows on the same page, with their default buttons (Back / Select and Start). The page also has Next car view and Previous car view: each press takes the view to the next or the previous car of the race, as Alt + Ctrl + 1 to 8 do (the same cars: cars 3 to 8 only in a race of more than two cars), wrapping round. The buttons are kept in `controls.cfg` (`mirror`, `radar`, `view_distance`, `sound`, `markers`, `hud`, `top_row`, `replay`, `stats`, `dash_map`, `next_car`, `prev_car`, `tach`).

The function keys act only while Ctrl is not held, so Alt + Ctrl + n never also changes the view distance or the sound.

## Anywhere

| Key | Does | Modes |
|---|---|---|
| Alt + Enter | Full screen on and off (Windows and Linux) | All modes, in a menu or in a race. Exactly Alt and Enter: Enter alone and Alt + F are the game's. |
| Cmd + Ctrl + F | Full screen on and off (macOS) | All modes, in a menu or in a race. |

## Control Central and the menus

| Key | Does |
|---|---|
| Up arrow, Down arrow | Moves between the rows (car, track, race type, race and the rest) |
| Left arrow, Right arrow | Changes the value of the row (opponent, car, track, race type); on the buttons moves between them |
| Esc | Leaves Control Central; in a tournament or a network game it asks first ("Exit game ?" or "Quit tournament ?") |
| Typed letters | The original's cheat codes, as in the exe |

The other screens (the menus of Game Mode, Options, Graphics Detail and Customize Spirited Drive) are driven with the arrow keys, Enter and Esc and with the mouse; with a gamepad, the stick or D-pad moves, A accepts and B goes back (in every mode). This page lists only what the code was read for.

## By mode

- Stock '96 and Restored '96: F1, F2, F12 and the Ultra step of F3 are not there; F6 lasts the race. Everything else is the same as Restomod.
- Restomod '26: all the keys above.
- Network races: F2 (the radar) follows the host's choice; Alt + Ctrl + n follows the cars of the race.

## Read but not verified

- The exe's camera keys (numpad 1, 0, 8, 2, 4, 6, 9, 3, then Space, Enter and Tab, which here are the keys with the same set-1 codes: End, Insert, Up, Down, Left, Right, Page Up, Page Down) go into the replay director's key word (`race_keys.c`). Only numpad 0's, the end of a replay, is named in the code. The effect of the others was not traced.
- Shift + numpad 1 (the End key) calls the race's reset of the player's stand-in after 100 ticks outside a replay. What a player sees was not traced.
- Shift + Esc while a playback runs drops the playback (`race_schedule.c`); what a player sees was not traced.
- Alt + M flips `w4c2d80` in the race keys' state. Its effect was not traced.
- The replay controls on a pad: the D-pad steps the cursor over the eight buttons, A presses it, B (the menu cancel) leaves the replay as Esc does (after the first moments), and Start leaves it too. The camera keys have no traced effect, so they have no pad button.
- Restomod only: a replay plays with television cameras. The camera button of the replay controls goes round AUTO, TV PAN (a post that turns after the car), TV FIXED, HELI SIDE, HELI FRONT and the race's own camera views; HELI SIDE and HELI FRONT go by turns from close on the car to far off, the car small in its surroundings, where the ground lets it be seen from there; AUTO mixes all of them, about one stretch of road in five from the race's own views. While a patrol with its lights on is after the car, AUTO also looks back from ahead at the chase every other stretch, and the helicopter widens its view to take the patrol in. The view buttons take any car, rivals included.
- The keys of the replay controls and of the editor are not listed here.

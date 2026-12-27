# Known Level 1 limitations

Level 1 replaces the files of existing slots; it does not patch the executable (that is Level 2). A new car or track of
your own, or one that drives differently, is a **piece** instead ([modding.md](../modding.md): *Adding a car*, *Adding a
track*; [cloning.md](cloning.md)).

## Car names

- A car piece has its own name in the game.
- A car slot takes the model (CFM) only: the game leaves a mod's `.PBS` and `.PDN` out, so `tnfs-studio slot replace
  car` refuses them.
- A replaced car's full name on the selection screens is a QFS bitmap (`tnfs-studio unpack`, edit the PNG, `pack`; name
  the file with `slot replace --also`). Its **short name on the results and records screens stays the original
  model's**: text in the EXE (table `004c5c84`, `inventory.md` §8.1).

## Slots

- `tnfs-studio slot replace` writes over the files of one of the CD's track or car slots; it cannot add one. Pieces are
  what add.

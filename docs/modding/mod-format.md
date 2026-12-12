# The format of a mod's zip

A mod's zip says which format it is written in with `format=N` in its `mod.ini`. Without the line it is format 1. The game reads the formats from 1 up to its own; a newer one is refused with `This mod uses format N; this game reads up to M. Update the game.` A game older than the `format=` line refuses a format 2 zip by the kind of its new files.

    tnfs --mods-format          the lowest and highest format this game reads, on one line: "1 2"

**This game reads formats 1 and 2.** The Studio writes format 2 for the zip of a kit car (Deliver > Zip, `build/<id>-<version>.zip`) and format 1 for the rest.

## Format 1

A zip of the files the mod installs, with `mod.ini` at its root (or in the one folder that holds everything). What it may carry, by kind, and how it is installed are in [modding.md](../modding.md).

## Format 2

Format 2 lets a mod that starts from files of the CD leave the CD's bytes out of its zip: the player's own copy of the CD gives them at install. It is format 1 plus:

* `format=2` in `mod.ini`;
* `files.ini` at the zip's root;
* patch files under `patches/`.

Files that are the mod's own are in the zip as in format 1 and are not listed in `files.ini`. The installer makes each listed file first, then checks the whole mod as it checks a format 1 one: the same kinds, rules and limits (the mod with its files made is at most 256 MB).

### files.ini

One line per file the installed mod must hold that the zip does not carry as such. Lines as `mod.ini`'s: blank lines and lines starting with `#` are left out, CR LF or LF.

    <target> = cd <CD path> <sha256>
    <target> = patch patches/<name>.sdp <CD path> <base sha256>

* `cd`: the CD's file as it is. `<sha256>` is its hash.
* `patch`: the CD's file with the patch applied. `<base sha256>` is the hash of the CD's file.
* `<target>` is the path in the installed mod, under the same rules as a zip entry's name. A target is listed once and is not also in the zip.
* `<CD path>` is relative to the CD's root, with `/`, never absolute and with no `..`.
* Paths hold no spaces. Hashes are 64 lower-case hex digits.

The CD is the copy the game itself runs on (`--data DIR` names another). A CD that lacks a named file, or whose file has another hash, refuses the whole mod and names the file.

### Patch files (.sdp)

Numbers are unsigned 32 bits, little-endian.

| Field | Bytes |
|-------|-------|
| magic `SDP1` | 4 |
| base size | 4 |
| base SHA-256 | 32 |
| target size | 4 |
| target SHA-256 | 32 |
| operations | the rest |

Each operation starts with one byte:

| Byte | Operation |
|------|-----------|
| `1` | COPY: offset (4), length (4): that many bytes of the base, from that offset |
| `2` | ADD: length (4), then that many bytes, as they are |
| `0` | END: the last byte of the file |

The operations write the target from its start, in order. A patch is refused when its base is not of the size and hash it names, when the target size is over the limit of a zip entry (64 MB), when an operation has no length, reads outside the base or writes past the target size, when it ends before END or goes on after it, and when what it wrote is not of the target's size and hash.

### The mod's notes

`notes=` in `mod.ini`, one line of text: what is new in this version.

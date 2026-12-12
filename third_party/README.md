# third_party

- `stb_image.h` — stb_image v2.30 by Sean Barrett (nothings/stb), unmodified, fetched from
  `https://raw.githubusercontent.com/nothings/stb/master/stb_image.h`. Public domain / MIT (the file ends with both
  notices). Used by `src/formats/png.c` (the only file defining `STB_IMAGE_IMPLEMENTATION`) to read PNG files
  that are not 8-bit indexed.
- `stb_image_write.h` — stb_image_write v1.19 by Sean Barrett (nothings/stb), unmodified, fetched from
  `https://raw.githubusercontent.com/nothings/stb/master/stb_image_write.h`. Public domain / MIT (the file ends with both
  notices). `core/formats/png.c` (the only file defining `STB_IMAGE_WRITE_IMPLEMENTATION`) uses only its zlib compressor, `stbi_zlib_compress`, to pack the IDAT of the PNGs
  the tools write; the file writers of stb_image_write are not called.
- `imgui/` — Dear ImGui v1.92.9b, **docking** branch, tag `v1.92.9b-docking` (ocornut/imgui), unmodified, fetched from
  `https://raw.githubusercontent.com/ocornut/imgui/v1.92.9b-docking/` (the core `imgui*.cpp/.h`, `imconfig.h`, `imstb_*.h`, `LICENSE.txt`) and
  its `backends/imgui_impl_sdl3.*` and `backends/imgui_impl_sdlrenderer3.*`. MIT (`LICENSES/MIT-imgui.txt`). Only the track editor
  (`editor/`, option `TNFS_EDITOR`) and Spirited Drive Manager (`launcher/`, option `TNFS_LAUNCHER`) link it; `editor/`, `ui_kit/` and `launcher/` are the only C++ in the tree. Do not move to another tag
  without running the editor's headless test (`tests/editor_headless_track.sh` and `tests/editor_headless_car.sh`); the docking branch is not the stable one.
- `monocypher/` — Monocypher 4.0.2 by Loup Vaillant (`monocypher.c`, `monocypher.h`, `LICENCE.md`, and from `src/optional` `monocypher-ed25519.c` and `.h`), unmodified, from the release tarball
  `https://github.com/LoupVaillant/Monocypher/archive/refs/tags/4.0.2.tar.gz` (sha256 `bc1ca30b1b2654e4e7daf2492c0d204200e55137f23fda6b7142fd7d523bd6b4`).
  Dual-licensed 2-clause BSD / CC0. It is built as its own library `monocypher` and linked by the network driver for the encrypted games
  (`game/net/net_seal.c`, to come); the game uses only X25519, BLAKE2b, ChaCha20 and Poly1305. The catalogue's index (`core/catalogue/`) is checked with the
  optional Ed25519 (SHA-512), which is what openssl signs; `crypto_eddsa_*` is over BLAKE2b and is not. Do not edit it: change the pinned release instead.

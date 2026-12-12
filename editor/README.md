# editor/: Spirited Drive Studio, the window

The optional graphical editor for the game's cars and tracks. Its binary is `tnfs-track-editor`; the window and the macOS app are called "Spirited Drive Studio". Guides: `docs/track-editor.md`, `docs/track-light.md`, `docs/originals-workflow.md`.

- **What is here:** the app and its panels (Dear ImGui, the `*.cpp` files, the C++ it does not share through `ui_kit/`), undo, the car and track projects, car export, PSD conversion, masks, the race and photo jobs, the light tools, the status bar. Much of it is plain C with no window, which the tests and `tools/car_export_kits` use directly.
- **Built only with `-DTNFS_EDITOR=ON`** (the default). Releases, the nightly and most CI jobs configure it OFF, and it is not built on Windows. It needs SDL3, Dear ImGui and Threads, and a C++17 compiler.
- **Depends on `studio/`** (through `tnfs_tools`), and `studio/` never depends on it. That keeps the command line free of SDL and ImGui, so a build without the window still has all of `tnfs-studio`. When a file of `editor/` is useful to the command line, it moves to `studio/` first.
- **Not to be confused with `studio/`:** that folder is the command line `tnfs-studio`; this one is the window.
- **Tests:** the `test_editor_*` targets, each compiling the `editor/` sources it checks, and the walks `tests/editor_*.sh`.

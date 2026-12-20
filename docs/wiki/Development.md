# Development

**English** · [Français](fr/Development.md) · [Deutsch](de/Development.md)

## Code layout

- `app/`: the Quest app (C++, OpenXR, OpenGL ES). `core_host.cpp` runs ScummVM; the headset app is split by theme, listed at the top of `app.h` (`xr_platform.cpp` the headset, `input.cpp` the controllers, `render.cpp` the layers, `game_events.cpp` the haptics, `dungeon_view.cpp` the 3D dungeon...). What is specific to Meta headsets (mixed reality, Touch controllers) is gathered in `xr_meta.cpp`: a port to another standalone OpenXR headset would start there.
- `app/src/scene.cpp`, `room.cpp`, `props.cpp`, `proctex.cpp`, `ambience.cpp`: rendering, room and props, generated textures, spatial sound.
- `app/src/ui.cpp` (the interface's public side), `ui_compose.cpp` (windows rebuilt from the game's picture and their cut-outs), `ui_pages.cpp` (windows the app draws: VR controls, help, keyboard, gear, checklist, notes), `ui_frame.cpp` (each frame: placing the windows, aiming, clicks, what the scene draws), `ui_impl.h` (what they share).
- `app/src/dungeon.cpp`, `dungeon_textures.cpp`, `dungeon_mesh.cpp`: the immersive mode's 3D dungeon (textures from the engine's own drawings; the mesh, solid blocks and aiming in the dungeon; sprites).
- `app/test/`: test benches that run on a PC without a headset.
- `core/` and `patches/`: ScummVM settings and patches (libretro core limited to Lands of Lore). The first patch adds the absolute VR pointer; the second tells the app the game area, the screen in use (character sheet, menus) and events (hits, sounds); the third holds two fixes for ScummVM itself (the compass of a loaded save, a broken save in the list), kept apart (they are to be reported to ScummVM as bugs, not submitted as code: ScummVM does not accept AI-written code); the fourth publishes the level, the engine's drawings of walls, doors, monsters and items, the light for the 3D dungeon, and adds "VR controls" to the game menu.
- `scripts/build.sh`: builds the APK.
- Signing (since 1.5.4): released APKs are signed with the project's own private key, kept as two repository secrets on GitHub (`LOLVR_KEYSTORE_B64`, `LOLVR_KEYSTORE_PASS`) and used only by the publishing job (`scripts/sign_apk.sh`). `keystore/debug.keystore` is a public key for local and test builds only: those don't install over the official version. Up to 1.5.3, releases were signed with that public key, so going from 1.5.3 or earlier to 1.5.4 needs an uninstall first (back up the app's folder before).
- `core/lolvr_abi.h` (since 1.5.5): the structures the engine and the app share (game state, level, sprites, flights), defined once; the build copies it into ScummVM (`engines/kyra/engine/lolvr_abi.h`) and the app includes it. Add fields only at the end of a structure. The signing script checks that the certificate is the project's; `scripts/check_hardening.sh` checks the native libraries (RELRO, stack, no text relocations) at each build; the build stops if `android/jni/Android.mk` doesn't list exactly the sources of `app/src`.
- `scripts/release_notes.py`: release notes from CHANGELOG.md, and their sync on GitHub.

Code comments are in French.

## Building and versions

Every push is built automatically by GitHub Actions (`.github/workflows/build.yml`).

To **publish a version**:

1. Add a `## [X.Y.Z]` section at the top of `CHANGELOG.md`.
2. Put the same number in the `VERSION` file.
3. Push to the `main` branch: the build publishes version `vX.Y.Z` with the APK and the changelog notes.

Numbering (semantic versioning): the first digit changes for a major milestone, the second for a new feature, the third for a fix. While the number starts with 0, the project is in development.

## License

GPL version 3 or later, like ScummVM (see `COPYING`). *Lands of Lore* is a trademark of its respective owners; this project is not affiliated with Westwood, Electronic Arts or the ScummVM team.

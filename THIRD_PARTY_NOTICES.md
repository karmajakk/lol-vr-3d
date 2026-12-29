# Third-party notices

The app's own code (`app/src`, `scripts`, `android`, `core`) is this project's work, released
under GPL-3.0 (see `COPYING`). The APK also contains or is built with the components below. Their
license texts are in this repository and, in the APK, under `assets/licenses/`.

| Component | What it does here | License | Text |
|---|---|---|---|
| [ScummVM](https://www.scummvm.org/) (built from source, with the patches in `patches/`) | Runs the game (Kyra engine) as a libretro core | GPL-3.0-or-later | `COPYING`; ScummVM's own `COPYRIGHT`, `AUTHORS` and `LICENSES/` are packaged in the APK |
| libretro API header (`libretro.h`), the RetroArch team | Interface between the app and the core | MIT | `LICENSES/libretro-MIT.txt` |
| [Khronos OpenXR loader for Android](https://github.com/KhronosGroup/OpenXR-SDK) | Talks to the headset | Apache-2.0 | `LICENSES/Apache-2.0.txt` |
| `android_native_app_glue` (Android NDK) | Native Android app entry point | Apache-2.0 | `LICENSES/Apache-2.0.txt` |
| [OpenAL Soft](https://github.com/kcat/openal-soft) 1.25.2 (built unmodified from its source by `scripts/build.sh`, `libopenal.so` in the APK, loaded by the app only when "3D sound" is on; its headers in `app/src/third_party/AL`) | 3D sound: binaural rendering (HRTF) of the game's sound effects | LGPL-2.0-or-later; parts BSD-3-Clause (Archontis Politis), pffft (BSD-like), fmt (MIT) | `LICENSES/LGPL-2.0.txt`, `LICENSES/OpenAL-Soft-BSD-3-Clause.txt`, `LICENSES/pffft.txt`, `LICENSES/fmt-MIT.txt` |
| [Basis Universal](https://github.com/BinomialLLC/basis_universal) 1.16.4, transcoder only (built from its source, fetched by `scripts/get_basisu.sh`; one include path changed), Binomial LLC, with the [Zstandard](https://github.com/facebook/zstd) decoder it carries (Meta Platforms) | Decodes the pictures of the controllers' 3D model, which the headset itself gives to the app while it runs (no model in the APK) | Apache-2.0; Zstandard: BSD-3-Clause | `LICENSES/Apache-2.0.txt`, `LICENSES/zstd-BSD-3-Clause.txt` |
| [stb_image](https://github.com/nothings/stb) (`app/src/third_party/stb_image.h`), Sean Barrett | Loads pictures | MIT or public domain | `LICENSES/stb_image-MIT.txt` |
| [DejaVu Sans Mono Bold](https://dejavu-fonts.github.io/) (bitmap made by `scripts/gen_font.py` into `app/src/font8x16.h`) | Text of the in-headset windows | Bitstream Vera license (DejaVu changes public domain) | `LICENSES/DejaVu-Fonts.txt` |

Source code: this repository, ScummVM at the tag given in `scripts/build.sh` with the patches
in `patches/`, and OpenAL Soft at the tag given in `scripts/build.sh` (unmodified; it can be rebuilt
and replaced in the APK).

The APK also carries `kyra.dat` and `fonts.dat`, data files that ScummVM itself distributes with its engine;
`kyra.dat` holds small tables and texts that the engine needs for the games it supports.

No game files are included: *Lands of Lore: The Throne of Chaos* is © its respective owners and
must be supplied by the player.

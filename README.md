# Lands of Lore VR

**English** · [Français](README.fr.md) · [Deutsch](README.de.md)

An **unofficial fan mod** to play *Lands of Lore: The Throne of Chaos* (Westwood, 1993) in VR on
Meta Quest 3, standalone, no PC needed.
The original game runs on [ScummVM](https://www.scummvm.org) and decides everything (combat,
items, spells, saves). Two ways to play, switched at any time from "VR controls" in the game menu (the gear on your left wrist):

- **Immersive mode**: the dungeon rebuilt **in true 3D around you**, at full scale, from the level
  the game has loaded. One view only; the game screen comes up when needed (shops, conversations,
  the map, menus).
- **Classic view**: the game on a floating screen in a medieval library, in your own room (mixed
  reality) or on an old 486 PC, with the interface in movable windows.

At first launch, once at the title menu, the gear on your arm opens a window to pick one, and your language (English, French or German).

This project now includes [lol-vr](https://github.com/karmajakk/lol-vr), where the classic view
was first developed (its history is kept here; its changelog is in
[docs/lol-vr-CHANGELOG.md](docs/lol-vr-CHANGELOG.md)). Documentation: [docs/wiki](docs/wiki/Home.md).

**The game files are not included.** You need your own copy of the game (CD or GOG version).

## Status

Playable, and still being tested in the headset (a complete playthrough there remains to be done).
What works:

- The walls of every level, taken from your own game files, at real size around you, with their
  decorations and doors drawn by the game engine itself.
- Floor and ceiling rebuilt from the game's own background.
- The party's moves and turns glide smoothly; doors that open or close update the walls.
- Everything from lol-vr: the game screen, the detached windows, controllers and keyboard. On
  the left wrist: the rest button, the gear (game menu) and the floppy (quick save). The spellbook, the inventory, the
  characters and the messages float in windows you place where you like.
- Shop doors and passages to other regions stay in front of you, like a wall with their picture:
  walk into them and the game screen shows the shop, or the new region appears.
- Dark places stay dark until you light the lamp.
- "VR mode" in "VR controls" (game menu): Immersive, Classic (library) or Mixed reality; in the last
  two, L3 switches the view: big screen, windows, column, 486 PC.
- Conversations and remarks: the game's text box, with the speaker's portrait, appears in its own
  window just under the frame of the game screen, which keeps the whole view.
- Monsters and items near the party, drawn by the game itself and always facing you.
- Clicks in the 3D dungeon: on the walls around the party (door buttons, levers, keyholes, bushes,
  nests) and on the floor in front of you (items).
- Spell effects are shown in 3D, as the game draws them. The game screen appears by itself for
  scenes, dialogues, the map and menus.

- Doors rise into their frame step by step, like in the game; thrown items and projectiles fly
  through the 3D dungeon at the height the game gives them.

Version details: [CHANGELOG.md](CHANGELOG.md).

## Installation (nothing to compile)

Full guide, step by step, with the common problems: **[Installation](docs/wiki/Installation.md)**. In short:

1. Turn on the headset's **developer mode** (once; needed for any app from outside Meta's store).
2. Install `lol-vr-3d.apk` from the [latest release](https://github.com/karmajakk/lol-vr-3d/releases/latest) with [SideQuest](https://sidequestvr.com).
3. Launch **Lands of Lore VR 3D** once (Library → "Unknown sources"). A screen says the game files are
   missing: that's expected, this launch creates their folder.
4. Copy the game into `Android/data/com.karmajakk.lolvr3d/files/lol`:
   - **GOG version**: the single file `GAME.DAT` (about 293 MB), as it is. The app extracts the game
     from it, then deletes it.
   - **CD version**: an image of the CD (`.iso` or `.bin`), or its whole content.
5. The game starts by itself. Allow about 650 MB free in the headset during the installation.

> **Coming from 1.5.3 or earlier?** The new version won't install over it: see
> [Updating](docs/wiki/Installation.md#updating) before you uninstall anything, or you lose your saves.

Saves are kept in `Android/data/com.karmajakk.lolvr3d/files/sauvegardes`. You can copy your lol-vr
saves there.

## Controls

Aim and pull the trigger to click, hold the trigger on a character to use the item in hand
(drink a potion, read), Y to store it in the bag, X for the
next spell of the spellbook (with the spell levels open: the next level), left stick to walk, right
stick to turn, A to attack, B for magic, the grips to change character. In immersive mode, clicking the left
stick opens the map. Look at your left hand and click the gear for the game menu; in it, "VR controls" holds the
headset settings (VR mode, the view in Classic and Mixed reality, comfort, controller mapping). The
floppy next to it makes a quick save (a new one each time, named with the date and time, a small floppy before its name); held 1 s, it loads the newest one. For 8 s after a load, an arrow takes its place and undoes the load. "Comfort"
sets the vignette while moving, the steps (glide, fade, instant), vibrations, brightness, your
height and 3D sound (the dungeon's sound effects around you); taking the headset off opens the game menu (the game pauses). The app speaks the language set in the game's options (English, French or German). The
keyboard comes up by itself to name a save.

In the dungeon, the party's position is under your feet. You walk where you look: the left stick
points relative to your gaze (forward is where you look, sideways is a side step), and when you
stand still the party quietly turns to face where you look. Turning with the right stick is
instant, with a very short fade, to stay comfortable.

## How it works (for the curious)

The engine is patched (`patches/0004-niveau-pour-le-donjon-3d.patch`) to publish the current
level: the wall type of each side of the 32 x 32 blocks and the party's block and direction. When a
level loads, the engine also draws each wall type the way it shows a wall right in front of the
party (128 x 96 pixels, decorations and doors included); those pictures dress the 3D walls. The
floor and ceiling come from the game's background picture.
Format notes: [KForestland/lands-of-lore-1-re](https://github.com/KForestland/lands-of-lore-1-re)
and the ScummVM source (`engines/kyra/engine/scene_rpg.cpp`).

## Building

Pushes are built by GitHub Actions (`.github/workflows/build.yml`, `scripts/build.sh`). A version
is published when the `VERSION` file holds a number without a release. To test on a Linux PC
without the headset, see [scripts/dev](scripts/dev/README.md).

## Earlier versions: the virtual screen (lol-vr)

This project started as [lol-vr](https://github.com/karmajakk/lol-vr), Lands of Lore on a floating
screen in VR, before the real 3D dungeon. Its whole history is part of this repository (its last
commit is `a1d2cb2`, "v0.12.0"), and its releases stay downloadable there:

- [Lands of Lore VR 0.12.1](https://github.com/karmajakk/lol-vr/releases/tag/v0.12.1) (2026-11-24)
- [Lands of Lore VR 0.12.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.12.0) (2026-11-18)
- [Lands of Lore VR 0.11.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.11.0) (2026-11-18)
- [Lands of Lore VR 0.10.1](https://github.com/karmajakk/lol-vr/releases/tag/v0.10.1) (2026-11-18)
- [Lands of Lore VR 0.10.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.10.0) (2026-11-17)
- [Lands of Lore VR 0.9.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.9.0) (2026-11-17)
- [Lands of Lore VR 0.8.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.8.0) (2026-11-17)
- [Lands of Lore VR 0.7.1](https://github.com/karmajakk/lol-vr/releases/tag/v0.7.1) (2026-11-17)
- [Lands of Lore VR 0.7.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.7.0) (2026-11-17)
- [Lands of Lore VR 0.6.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.6.0) (2026-11-17)
- [Lands of Lore VR 0.5.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.5.0) (2026-11-17)
- [Lands of Lore VR 0.4.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.4.0) (2026-11-17)
- [Lands of Lore VR 0.3.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.3.0) (2026-11-17)
- [Lands of Lore VR 0.2.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.2.0) (2026-11-17)
- [Lands of Lore VR 0.1.0](https://github.com/karmajakk/lol-vr/releases/tag/v0.1.0) (2026-11-17)

## How this mod was made

The maintainer does not program: he decides, directs and tests in the headset. The code and the
documentation are written by an AI, Claude (Anthropic). Claude Fable made the first versions, with some
help from Claude Sonnet; Claude Opus then took over and has written most of the mod.

The code review was done mainly by Muse, with a one-off audit by Gemini Helium.

## Thanks

To the [ScummVM](https://www.scummvm.org/) team, whose engine runs the game. Thanks for their
hard work. (Also in "VR controls", under "Credits & Requirements", and on the first-launch
window.)

## Disclaimer

Unofficial fan project, made by a hobbyist, free and not monetized in any way. It is not affiliated
with or endorsed by Electronic Arts, Westwood Studios, Virgin Interactive or GOG. No original game
files are included or redistributed: you need to own a legal copy of *Lands of Lore: The Throne of
Chaos*. Lands of Lore and related trademarks belong to their respective owners.

No copy yet? The game is sold [on GOG](https://www.gog.com/en/game/lands_of_lore_1_2), together with
its sequel.

## License

GPL-3.0, like ScummVM (see `COPYING`). Third-party components (ScummVM, OpenXR loader, Android
NDK glue, stb_image, DejaVu font) and their licenses are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md); the texts are also inside the APK
(`assets/licenses/`).

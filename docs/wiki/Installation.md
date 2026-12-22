# Installation

**English** · [Français](fr/Installation.md) · [Deutsch](de/Installation.md)

Nothing to compile.

> Unofficial fan project, made by a hobbyist, free and not monetized in any way. It is not affiliated with or endorsed by Electronic Arts, Westwood Studios, Virgin Interactive or GOG. No original game files are included or redistributed: you need to own a legal copy of *Lands of Lore: The Throne of Chaos*. Lands of Lore and related trademarks belong to their respective owners.

## 1. Install the app

1. Download `lol-vr-3d.apk` from the [latest release](https://github.com/karmajakk/lol-vr-3d/releases/latest).
2. Connect the headset to your PC, open [SideQuest](https://sidequestvr.com) and install the APK (the "Install APK file from folder" icon).
3. In the headset: Library → "Unknown sources" filter → **Lands of Lore VR**.

At first launch, a window asks whether you want the **classic view** or the **immersive mode**, and in which language (English, French or German, under their flags) (you can change it later: gear on your left wrist, then "VR controls"), and a screen says the game files are missing: that's expected. This launch creates the folder where they go.

## 2. Copy the game files

Copy **the whole content of the game CD** (the `.PAK` files, including `GENERAL.PAK`) into this headset folder:

`Android/data/com.karmajakk.lolvr3d/files/lol`

Use SideQuest's file manager, or Windows Explorer once the headset is connected and file access is allowed.

No copy yet? The game is sold [on GOG](https://www.gog.com/en/game/lands_of_lore_1_2), together with its sequel.

**GOG version (simplest)**: copy `GAME.DAT` (the image of the CD, about 293 MB) as it is into this folder, nothing else. On the first start the app extracts the game from it (a progress shows), checks every file, then deletes `GAME.DAT` to free the room. An image of your own CD (`.iso` or `.bin`) works the same way, but is kept. The headset needs about 350 MB free.

The game starts by itself as soon as the files are in place.

If you used the older `lol-vr` app: this app is installed next to it and has its own folders. Copy the game files a second time, and your saves from `Android/data/com.karmajakk.lolvr/files/sauvegardes` if you want to keep them.

## Language

The language picked in the first window is the app's and the game's (CD version, which has the three). Later, the app follows the language chosen in the game's options: gear on your left wrist, "Game controls", "Language is". Before the game has started, it uses the last language seen, and at the very first launch the headset's language (English, French or German).

## Updating

Just install the new APK **over** the old one: the game files and the saves are kept.

## Saves

They are in `Android/data/com.karmajakk.lolvr3d/files/sauvegardes`.

**Warning: uninstalling the app erases this folder.** Copy it to your PC before uninstalling.

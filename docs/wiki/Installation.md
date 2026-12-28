# Installation

**English** · [Français](fr/Installation.md) · [Deutsch](de/Installation.md)

Nothing to compile.

> Unofficial fan project, made by a hobbyist, free and not monetized in any way. It is not affiliated with or endorsed by Electronic Arts, Westwood Studios, Virgin Interactive or GOG. No original game files are included or redistributed: you need to own a legal copy of *Lands of Lore: The Throne of Chaos*. Lands of Lore and related trademarks belong to their respective owners.

## What you need

- A **Meta Quest 3**, with about **650 MB free** (the game keeps about 300 MB of it).
- Your own copy of the game: [GOG](https://www.gog.com/en/game/lands_of_lore_1_2) (sold together with its sequel) or your CD.
- A PC, a USB-C cable **that carries data** (some only charge), and [SideQuest](https://sidequestvr.com), which is free.
- The Meta Horizon app on your phone, paired with the headset.

## 1. Developer mode (once per headset)

The headset only accepts apps from outside Meta's store in developer mode. If you already install apps with SideQuest, skip to step 2.

1. Create a free developer organization and verify your Meta account (a phone number or a payment card): [Meta's instructions](https://developers.meta.com/vr/documentation/native/android/mobile-device-setup-quest/).
2. On your phone: Meta Horizon app → your headset → headset settings → **Developer mode** → on.
3. Connect the headset to the PC, put it on, and accept **Allow USB debugging** ("Always allow from this computer").

## 2. Install the app

1. Download `lol-vr-3d.apk` from the [latest release](https://github.com/karmajakk/lol-vr-3d/releases/latest).
2. Open SideQuest. The dot at the top left must be green (headset connected). Click "Install APK file from folder" and choose the APK.
3. In the headset: Library → "Unknown sources" filter → **Lands of Lore VR 3D**.
4. Choose your language and the **immersive mode** or the **classic view** (you can change later: floppy on your left wrist, then "VR controls").

A screen then says that the game files are missing: that's expected. This first launch creates the folder where they go.

## 3. Copy the game files

They all go into this folder of the headset:

`Android/data/com.karmajakk.lolvr3d/files/lol`

In SideQuest, the folder icon opens the headset's files. Windows Explorer can work too; if you don't see the folder there, use SideQuest.

### GOG version

1. Install the game on the PC. In GOG Galaxy: the settings button next to "Play", then "Manage installation" → "Show folder".
2. In that folder, find **`GAME.DAT`** (about 293 MB, the image of the CD).
3. Copy this one file, as it is, into the folder above. Nothing else is needed.

The app waits for the end of the copy, extracts the game (a minute or two, keep the headset on), checks every file, deletes `GAME.DAT` to free the room, and starts the game.

### CD version

- **An image of your CD** (`.iso` or `.bin`): copy it, it works like `GAME.DAT` but is kept.
- **The files of the CD**: quit the app first, copy the **whole content** of the CD (the `.PAK` and `.TLK` files and the `ENG`, `FRE`, `GER` folders), and launch the app once the copy is finished.

## If something goes wrong

| What you see | What to do |
|---|---|
| SideQuest does not see the headset | Try another cable, check developer mode, put the headset on and accept USB debugging |
| The app is not in the library | Choose the "Unknown sources" filter |
| The folder `com.karmajakk.lolvr3d` does not exist | Launch the app once, then refresh the file list |
| "The game files were not found" after copying | The files must be in `files/lol`, not next to it |
| "is incomplete" or "could not be loaded" | Copy the files again, then start the app again |
| "App not installed" when updating from 1.5.3 or earlier | See [Updating](#updating) |

More in [Troubleshooting](Troubleshooting.md).

If you used the older `lol-vr` app: this app is installed next to it and has its own folders. Copy the game files a second time, and your saves from `Android/data/com.karmajakk.lolvr/files/sauvegardes` if you want to keep them.

## Language

The language picked in the first window is the app's and the game's (CD version, which has the three). Later, the app follows the language chosen in the game's options: floppy on your left wrist, "Game controls", "Language is". Before the game has started, it uses the last language seen, and at the very first launch the headset's language (English, French or German).

## Updating

Install the new APK **over** the old one: the game files and the saves are kept.

**From 1.5.3 or earlier**, this is refused, because the app is signed with the project's own key since 1.5.4. Once only: copy the folder `Android/data/com.karmajakk.lolvr3d/files` to your PC (saves, settings, game files), uninstall the app, install the new APK, launch it once, then copy the folder back.

## Saves

They are in `Android/data/com.karmajakk.lolvr3d/files/sauvegardes`.

**Warning: uninstalling the app erases this folder.** Copy it to your PC before uninstalling.

# Troubleshooting

**English** · [Français](fr/Troubleshooting.md) · [Deutsch](de/Troubleshooting.md)

**The screen says the game files are missing.**
Expected at first launch. Copy the CD content into `Android/data/com.karmajakk.lolvr3d/files/lol` (see [Installation](Installation.md)). With the GOG version, copying `GAME.DAT` as it is is enough: the app extracts the game from it.

**The app is in the wrong language.**
The app follows the game: floppy on your left wrist, "Game controls", then "Language is".

**I don't remember the buttons.**
Look at your left hand, click the floppy, then "VR controls" and "Controller mapping". See also [Controls](Controls.md).

**My pictures (window, portrait) don't show up.**
Check that the files are in `Android/data/com.karmajakk.lolvr3d/files/decor`, in PNG or JPEG (not WebP or HEIC). See [Scenery and pictures](Scenery-and-pictures.md).

**The windows or the screen are badly placed.**
Click the right stick to recenter.

**A reflection or stray light on the game image.**
Report it in the [Issues](https://github.com/karmajakk/lol-vr-3d/issues), saying where on the screen.

**Strafing is hard.**
The left stick gives one direction at a time, the one it leans the most toward; push it clearly sideways rather than diagonally.

**I lost my saves.**
Uninstalling the app erases the `sauvegardes` folder. To update, install the APK over the old one without uninstalling.

**A scene is stuck and the floppy is greyed.**
Hold the menu button of the left controller for 2 seconds: the ScummVM menu opens, even there. Load a save, or "Resume" to go back. Avoid "Return to Launcher", which leaves the game.

**Something else.**
Open an [Issue](https://github.com/karmajakk/lol-vr-3d/issues) with the version (see the [Releases](https://github.com/karmajakk/lol-vr-3d/releases) page) and what you were doing.

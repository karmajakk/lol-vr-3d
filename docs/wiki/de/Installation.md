# Installation

[English](../Installation.md) · [Français](../fr/Installation.md) · **Deutsch**

Nichts zu kompilieren.

> Inoffizielles Fanprojekt eines Hobbyentwicklers, kostenlos und ohne jede Monetarisierung. Es ist weder mit Electronic Arts, Westwood Studios, Virgin Interactive oder GOG verbunden noch von ihnen unterstützt. Es sind keine Originaldateien des Spiels enthalten und es werden keine weitergegeben: Du musst eine legale Kopie von *Lands of Lore: The Throne of Chaos* besitzen. Lands of Lore und die zugehörigen Marken gehören ihren jeweiligen Inhabern.

## 1. Die App installieren

1. Lade `lol-vr-3d.apk` aus der [neuesten Version](https://github.com/karmajakk/lol-vr-3d/releases/latest) herunter.
2. Verbinde das Headset mit deinem PC, öffne [SideQuest](https://sidequestvr.com) und installiere die APK (das Symbol „Install APK file from folder“).
3. Im Headset: Bibliothek → Filter „Unbekannte Quellen“ → **Lands of Lore VR**.

Beim ersten Start fragt ein Fenster, ob du die **klassische Ansicht** oder den **immersiven Modus** möchtest, und in welcher Sprache (Englisch, Französisch oder Deutsch, unter ihren Flaggen) (du kannst das später ändern: Diskette an deinem linken Handgelenk, dann „VR-Optionen“), und ein Bildschirm meldet, dass die Spieldateien fehlen: Das ist normal. Dieser Start legt den Ordner an, in den sie gehören.

## 2. Die Spieldateien kopieren

Kopiere **den ganzen Inhalt der Spiel-CD** (die `.PAK`-Dateien, auch `GENERAL.PAK`) in diesen Ordner des Headsets:

`Android/data/com.karmajakk.lolvr3d/files/lol`

Nutze den Dateimanager von SideQuest oder den Windows-Explorer, sobald das Headset verbunden und der Dateizugriff erlaubt ist.

Noch keine Kopie? Das Spiel gibt es [bei GOG](https://www.gog.com/en/game/lands_of_lore_1_2), zusammen mit dem Nachfolger.

**GOG-Version (am einfachsten)**: Kopiere `GAME.DAT` (das Abbild der CD, etwa 293 MB) so wie sie ist in diesen Ordner, sonst nichts. Beim ersten Start entpackt die App das Spiel daraus (der Fortschritt wird angezeigt), prüft jede Datei und löscht dann `GAME.DAT`, um Platz zu schaffen. Ein Abbild deiner eigenen CD (`.iso` oder `.bin`) geht genauso, bleibt aber erhalten. Im Headset müssen etwa 350 MB frei sein.

Das Spiel startet von selbst, sobald die Dateien da sind.

Falls du die ältere App `lol-vr` benutzt hast: Diese App wird daneben installiert und hat ihre eigenen Ordner. Kopiere die Spieldateien ein zweites Mal, und deine Spielstände aus `Android/data/com.karmajakk.lolvr/files/sauvegardes`, wenn du sie behalten willst.

## Sprache

Die im ersten Fenster gewählte Sprache gilt für die App und das Spiel (CD-Version, die alle drei hat). Danach folgt die App der Sprache, die in den Optionen des Spiels gewählt ist: Diskette an deinem linken Handgelenk, „Game controls“, „Language is“. Bevor das Spiel gestartet ist, nimmt sie die zuletzt gesehene Sprache, und beim allerersten Start die Sprache des Headsets (Englisch, Französisch oder Deutsch).

## Aktualisieren

Installiere einfach die neue APK **über** die alte: Spieldateien und Spielstände bleiben erhalten.

## Spielstände

Sie liegen in `Android/data/com.karmajakk.lolvr3d/files/sauvegardes`.

**Achtung: Wenn du die App deinstallierst, wird dieser Ordner gelöscht.** Kopiere ihn vor dem Deinstallieren auf deinen PC.

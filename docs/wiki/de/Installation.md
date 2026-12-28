# Installation

[English](../Installation.md) · [Français](../fr/Installation.md) · **Deutsch**

Nichts zu kompilieren.

> Inoffizielles Fanprojekt eines Hobbyentwicklers, kostenlos und ohne jede Monetarisierung. Es ist weder mit Electronic Arts, Westwood Studios, Virgin Interactive oder GOG verbunden noch von ihnen unterstützt. Es sind keine Originaldateien des Spiels enthalten und es werden keine weitergegeben: Du musst eine legale Kopie von *Lands of Lore: The Throne of Chaos* besitzen. Lands of Lore und die zugehörigen Marken gehören ihren jeweiligen Inhabern.

## Was du brauchst

- Eine **Meta Quest 3** mit etwa **650 MB freiem Speicher** (das Spiel behält davon etwa 300 MB).
- Deine eigene Kopie des Spiels: [GOG](https://www.gog.com/en/game/lands_of_lore_1_2) (zusammen mit dem Nachfolger) oder deine CD.
- Einen PC, ein USB-C-Kabel, **das Daten überträgt** (manche laden nur), und [SideQuest](https://sidequestvr.com), kostenlos.
- Die App Meta Horizon auf deinem Handy, mit dem Headset gekoppelt.

## 1. Entwicklermodus (einmal pro Headset)

Apps von außerhalb des Meta-Stores nimmt das Headset nur im Entwicklermodus an. Wenn du schon Apps mit SideQuest installierst, geh zu Schritt 2.

1. Lege eine Entwicklerorganisation an (kostenlos) und lass dein Meta-Konto bestätigen (Telefonnummer oder Zahlungskarte): [die Anleitung von Meta](https://developers.meta.com/vr/documentation/native/android/mobile-device-setup-quest/) (auf Englisch).
2. Auf dem Handy: App Meta Horizon → dein Headset → Headset-Einstellungen → **Entwicklermodus** → an.
3. Verbinde das Headset mit dem PC, setz es auf und erlaube das **USB-Debugging** („Von diesem Computer immer zulassen“).

## 2. Die App installieren

1. Lade `lol-vr-3d.apk` aus der [neuesten Version](https://github.com/karmajakk/lol-vr-3d/releases/latest) herunter.
2. Öffne SideQuest. Der Punkt oben links muss grün sein (Headset verbunden). Klicke auf „Install APK file from folder“ und wähle die APK.
3. Im Headset: Bibliothek → Filter „Unbekannte Quellen“ → **Lands of Lore VR 3D**.
4. Wähle deine Sprache und den **immersiven Modus** oder die **klassische Ansicht** (später änderbar: Diskette an deinem linken Handgelenk, dann „VR-Optionen“).

Danach meldet ein Bildschirm, dass die Spieldateien fehlen: Das ist normal. Dieser erste Start legt den Ordner an, in den sie gehören.

## 3. Die Spieldateien kopieren

Sie kommen alle in diesen Ordner des Headsets:

`Android/data/com.karmajakk.lolvr3d/files/lol`

In SideQuest öffnet das Ordnersymbol die Dateien des Headsets. Der Windows-Explorer kann auch gehen; siehst du den Ordner dort nicht, nimm SideQuest.

### GOG-Version

1. Installiere das Spiel auf dem PC. In GOG Galaxy: die Einstellungen neben „Spielen“, dann „Installation verwalten“ → „Ordner anzeigen“.
2. Suche in diesem Ordner **`GAME.DAT`** (etwa 293 MB, das Abbild der CD).
3. Kopiere nur diese eine Datei, so wie sie ist, in den Ordner des Headsets. Mehr ist nicht nötig.

Die App wartet auf das Ende des Kopierens, entpackt das Spiel (ein bis zwei Minuten, lass das Headset an), prüft jede Datei, löscht `GAME.DAT`, um Platz zu schaffen, und startet das Spiel.

### CD-Version

- **Ein Abbild deiner CD** (`.iso` oder `.bin`): kopiere es, es geht wie `GAME.DAT`, bleibt aber erhalten.
- **Die Dateien der CD**: Beende zuerst die App, kopiere **den ganzen Inhalt** der CD (die `.PAK`- und `.TLK`-Dateien und die Ordner `ENG`, `FRE` und `GER`) und starte die App, wenn das Kopieren fertig ist.

## Wenn etwas nicht klappt

| Was du siehst | Was du tun kannst |
|---|---|
| SideQuest sieht das Headset nicht | Anderes Kabel versuchen, Entwicklermodus prüfen, Headset aufsetzen und USB-Debugging erlauben |
| Die App ist nicht in der Bibliothek | Filter „Unbekannte Quellen“ wählen |
| Der Ordner `com.karmajakk.lolvr3d` existiert nicht | Die App einmal starten, dann die Dateiliste aktualisieren |
| „Die Spieldateien wurden nicht gefunden“ nach dem Kopieren | Die Dateien müssen in `files/lol` liegen, nicht daneben |
| „ist unvollständig“ oder „konnte nicht geladen werden“ | Die Dateien noch einmal kopieren, dann die App neu starten |
| Die Installation wird abgelehnt, wenn du von 1.5.3 oder älter kommst | Siehe [Aktualisieren](#aktualisieren) |

Mehr unter [Problemlösung](Troubleshooting.md).

Falls du die ältere App `lol-vr` benutzt hast: Diese App wird daneben installiert und hat ihre eigenen Ordner. Kopiere die Spieldateien ein zweites Mal, und deine Spielstände aus `Android/data/com.karmajakk.lolvr/files/sauvegardes`, wenn du sie behalten willst.

## Sprache

Die im ersten Fenster gewählte Sprache gilt für die App und das Spiel (CD-Version, die alle drei hat). Danach folgt die App der Sprache, die in den Optionen des Spiels gewählt ist: Diskette an deinem linken Handgelenk, „Game controls“, „Language is“. Bevor das Spiel gestartet ist, nimmt sie die zuletzt gesehene Sprache, und beim allerersten Start die Sprache des Headsets (Englisch, Französisch oder Deutsch).

## Aktualisieren

Installiere die neue APK **über** die alte: Spieldateien und Spielstände bleiben erhalten.

**Von 1.5.3 oder älter** wird das abgelehnt, weil die App seit 1.5.4 mit dem eigenen Schlüssel des Projekts signiert ist. Nur einmal: Kopiere den Ordner `Android/data/com.karmajakk.lolvr3d/files` auf deinen PC (Spielstände, Einstellungen, Spieldateien), deinstalliere die App, installiere die neue APK, starte sie einmal und kopiere den Ordner dann zurück.

## Spielstände

Sie liegen in `Android/data/com.karmajakk.lolvr3d/files/sauvegardes`.

**Achtung: Wenn du die App deinstallierst, wird dieser Ordner gelöscht.** Kopiere ihn vor dem Deinstallieren auf deinen PC.

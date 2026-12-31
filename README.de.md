# Lands of Lore VR

[English](README.md) · [Français](README.fr.md) · **Deutsch**

Eine **inoffizielle Fan-Mod**, um *Lands of Lore: The Throne of Chaos* (Westwood, 1993) in VR auf der
Meta Quest 3 zu spielen, eigenständig, ohne PC.
Das Originalspiel läuft in [ScummVM](https://www.scummvm.org) und entscheidet alles (Kämpfe,
Gegenstände, Zauber, Spielstände). Zwei Arten zu spielen, jederzeit umschaltbar unter
„VR-Optionen“ im Spielmenü (das Zahnrad an deinem linken Handgelenk):

- **Immersiver Modus**: der Dungeon **in echtem 3D um dich herum** nachgebaut, in Originalgröße, aus
  dem Level, das das Spiel geladen hat. Nur eine Ansicht; der Spielbildschirm erscheint bei Bedarf
  (Läden, Gespräche, Karte, Menüs).
- **Klassische Ansicht**: das Spiel auf einem schwebenden Bildschirm in einer mittelalterlichen
  Bibliothek, in deinem eigenen Zimmer (Mixed Reality) oder auf einem alten 486er-PC, mit der
  Oberfläche in verschiebbaren Fenstern.

Beim ersten Start öffnet im Titelmenü das Zahnrad an deinem Arm ein Fenster, in dem du eine auswählst, und deine Sprache (Englisch, Französisch oder Deutsch).

Dieses Projekt enthält jetzt [lol-vr](https://github.com/karmajakk/lol-vr), in dem die klassische
Ansicht zuerst entwickelt wurde (seine Geschichte bleibt hier erhalten; sein Änderungsprotokoll
liegt in [docs/lol-vr-CHANGELOG.md](docs/lol-vr-CHANGELOG.md)). Dokumentation:
[docs/wiki/de](docs/wiki/de/Home.md).

**Die Spieldateien sind nicht enthalten.** Du brauchst deine eigene Kopie des Spiels (CD- oder
GOG-Version).

## Stand

Spielbar und noch im Test im Headset (ein vollständiger Durchlauf dort steht noch aus). Was funktioniert:

- Die Wände jedes Levels, aus deinen eigenen Spieldateien, in Originalgröße um dich herum, mit ihren
  Verzierungen und Türen, gezeichnet von der Spiel-Engine selbst.
- Boden und Decke, nachgebaut aus dem Hintergrundbild des Spiels.
- Die Schritte und Drehungen der Gruppe gleiten sanft; Türen, die sich öffnen oder schließen,
  aktualisieren die Wände.
- Alles aus lol-vr: der Spielbildschirm, die losgelösten Fenster, die Controller und die Tastatur.
  Am linken Handgelenk: der Rast-Knopf, das Zahnrad (Spielmenü) und die Diskette (Schnellspeichern). Zauberbuch, Inventar,
  Figuren und Nachrichten schweben in Fenstern, die du platzierst, wo du willst.
- Ladentüren und Durchgänge in andere Gegenden bleiben vor dir, wie eine Wand mit ihrem Bild: geh
  hinein, und der Spielbildschirm zeigt den Laden, oder die neue Gegend erscheint.
- Dunkle Orte bleiben dunkel, bis du die Laterne anzündest.
- „VR-Modus“ in den „VR-Optionen“ (Spielmenü): Immersiv, Klassisch (Bibliothek) oder Mixed Reality;
  in den letzten beiden wechselt L3 die Ansicht: Großbild, Fenster, Spalte, 486er-PC.
- Gespräche und Bemerkungen: das Textfeld des Spiels, mit dem Porträt des Sprechenden, erscheint
  in einem eigenen Fenster direkt unter dem Rahmen des Spielbildschirms, der die ganze Sicht behält.
- Monster und Gegenstände nahe der Gruppe, vom Spiel selbst gezeichnet und immer dir zugewandt.
- Klicks im 3D-Dungeon: auf die Wände um die Gruppe (Türknöpfe, Hebel, Schlüssellöcher, Büsche,
  Nester) und auf den Boden vor dir (Gegenstände).
- Zaubereffekte werden in 3D gezeigt, so wie das Spiel sie zeichnet. Der Spielbildschirm erscheint
  von selbst für Szenen, Dialoge, die Karte und Menüs.

- Türen heben sich Schritt für Schritt in ihren Rahmen, wie im Spiel; geworfene Gegenstände und
  Geschosse fliegen in der Höhe, die das Spiel ihnen gibt, durch den 3D-Dungeon.

Versionsdetails: [CHANGELOG.md](CHANGELOG.md) (auf Englisch).

## Installation (nichts zu kompilieren)

Die ganze Anleitung, Schritt für Schritt, mit den häufigen Problemen: **[Installation](docs/wiki/de/Installation.md)**. Kurz:

1. Schalte den **Entwicklermodus** des Headsets ein (einmal; nötig für jede App von außerhalb des Meta-Stores).
2. Installiere `lol-vr-3d.apk` aus der [neuesten Version](https://github.com/karmajakk/lol-vr-3d/releases/latest) mit [SideQuest](https://sidequestvr.com).
3. Starte **Lands of Lore VR 3D** einmal (Bibliothek → „Unbekannte Quellen“). Ein Bildschirm meldet, dass
   die Spieldateien fehlen: Das ist normal, dieser Start legt ihren Ordner an.
4. Kopiere das Spiel nach `Android/data/com.karmajakk.lolvr3d/files/lol`:
   - **GOG-Version**: nur die Datei `GAME.DAT` (etwa 293 MB), so wie sie ist. Die App entpackt das Spiel
     daraus und löscht sie dann.
   - **CD-Version**: ein Abbild der CD (`.iso` oder `.bin`) oder ihren ganzen Inhalt.
5. Das Spiel startet von selbst. Während der Installation sollten im Headset etwa 650 MB frei sein.

> **Du kommst von 1.5.3 oder älter?** Die neue Version lässt sich nicht darüber installieren: Lies
> [Aktualisieren](docs/wiki/de/Installation.md#aktualisieren), bevor du etwas deinstallierst, sonst verlierst du deine Spielstände.

Die Spielstände liegen in `Android/data/com.karmajakk.lolvr3d/files/sauvegardes`. Du kannst deine
Spielstände aus lol-vr dorthin kopieren.

## Steuerung

Zielen und den Abzug drücken, um zu klicken, ihn auf einer Figur halten, um den Gegenstand in
der Hand zu benutzen (Trank trinken, lesen), Y zum Einpacken in die Tasche, X für den nächsten Zauber im Zauberbuch (bei offenen Zauberstufen: die nächste Stufe), die
Griffe zum Wechseln der Figur, linker Stick zum Gehen, rechter Stick zum Drehen, A zum Angreifen, B
für Magie. Im immersiven Modus öffnet der Klick auf den linken Stick die Karte. Schau auf deine linke Hand und klicke auf das
Zahnrad für das Spielmenü; dort findest du „VR-Optionen“, die Einstellungen des Headsets (VR-Modus,
die Ansicht in Klassisch und Mixed Reality, Komfort, Steuerung und Tasten). Die Diskette daneben
speichert schnell (jedes Mal ein neuer Spielstand, nach Datum und Uhrzeit benannt, mit einer kleinen Diskette vor dem Namen); 1 s gehalten, lädt sie den neuesten. 8 s lang nach einem Laden steht ein Pfeil an ihrer Stelle und macht es rückgängig. „Komfort“
regelt die Vignette beim Bewegen, die Schritte (gleiten, Blende, sofort), die Vibration, die
Helligkeit, deine Höhe und den 3D-Klang (die Geräusche des Dungeons um dich herum); das Headset abnehmen öffnet das Spielmenü (das Spiel pausiert). Die App spricht die Sprache, die in den Optionen des Spiels gewählt
ist (Englisch, Französisch oder Deutsch). Die Tastatur erscheint von selbst, um einen Spielstand zu
benennen.

Im Dungeon ist die Position der Gruppe unter deinen Füßen. Du gehst dorthin, wohin du schaust: Der
linke Stick richtet sich nach deinem Blick (vorwärts ist, wohin du schaust, seitwärts ist ein
Seitenschritt), und wenn du stehst, dreht sich die Gruppe ruhig in deine Blickrichtung. Drehen mit
dem rechten Stick geschieht sofort, mit einer sehr kurzen Abblendung, damit es angenehm bleibt.

## Wie es funktioniert (für Neugierige)

Die Engine ist angepasst (`patches/0004-niveau-pour-le-donjon-3d.patch`), um das aktuelle Level zu
veröffentlichen: den Wandtyp jeder Seite der 32 x 32 Felder sowie Feld und Richtung der Gruppe.
Wenn ein Level lädt, zeichnet die Engine außerdem jeden Wandtyp so, wie sie eine Wand direkt vor der
Gruppe zeigt (128 x 96 Pixel, Verzierungen und Türen inklusive); diese Bilder kleiden die 3D-Wände.
Boden und Decke stammen aus dem Hintergrundbild des Spiels.
Hinweise zu den Formaten: [KForestland/lands-of-lore-1-re](https://github.com/KForestland/lands-of-lore-1-re)
und der Quellcode von ScummVM (`engines/kyra/engine/scene_rpg.cpp`).

## Bauen

Jeder Push wird von GitHub Actions gebaut (`.github/workflows/build.yml`, `scripts/build.sh`). Eine
Version wird veröffentlicht, wenn die Datei `VERSION` eine Nummer ohne veröffentlichte Version
enthält. Zum Testen auf einem Linux-PC ohne Headset siehe [scripts/dev](scripts/dev/README.md)
(auf Englisch).

## Wie dieser Mod entstanden ist

Der Projektleiter programmiert nicht: Er entscheidet, leitet und testet im Headset. Code und
Dokumentation schreibt eine KI, Claude (Anthropic). Claude Fable hat die ersten Versionen gemacht, mit
etwas Hilfe von Claude Sonnet; danach hat Claude Opus übernommen und den größten Teil des Mods geschrieben.

Die Code-Prüfung kam hauptsächlich von Muse, dazu ein einmaliges Audit von Gemini Helium.

## Dank

An das Team von [ScummVM](https://www.scummvm.org/), dessen Engine das Spiel antreibt. Danke für die
Arbeit.

## Haftungsausschluss

Inoffizielles Fanprojekt eines Hobbyentwicklers, kostenlos und ohne jede Monetarisierung. Es ist
weder mit Electronic Arts, Westwood Studios, Virgin Interactive oder GOG verbunden noch von ihnen
unterstützt. Es sind keine Originaldateien des Spiels enthalten und es werden keine weitergegeben:
Du musst eine legale Kopie von *Lands of Lore: The Throne of Chaos* besitzen. Lands of Lore und die
zugehörigen Marken gehören ihren jeweiligen Inhabern.

Noch keine Kopie? Das Spiel gibt es [bei GOG](https://www.gog.com/en/game/lands_of_lore_1_2),
zusammen mit dem Nachfolger.

## Lizenz

GPL-3.0, wie ScummVM (siehe `COPYING`). Die Fremdkomponenten (ScummVM, OpenXR-Loader,
Android-NDK-Glue, stb_image, DejaVu-Schrift) und ihre Lizenzen stehen in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) (auf Englisch); die Texte liegen auch im APK
(`assets/licenses/`).

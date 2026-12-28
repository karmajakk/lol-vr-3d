# Problemlösung

[English](../Troubleshooting.md) · [Français](../fr/Troubleshooting.md) · **Deutsch**

**Der Bildschirm sagt, dass die Spieldateien fehlen.**
Beim ersten Start normal. Kopiere den Inhalt der CD nach `Android/data/com.karmajakk.lolvr3d/files/lol` (siehe [Installation](Installation.md)). Bei der GOG-Version genügt es, `GAME.DAT` so wie sie ist zu kopieren: Die App entpackt das Spiel daraus.

**Die App ist in der falschen Sprache.**
Sie folgt dem Spiel: Diskette an deinem linken Handgelenk, „Game controls“, dann „Language is“.

**Ich erinnere mich nicht an die Tasten.**
Schau auf deine linke Hand, klicke auf die Diskette, dann „VR-Optionen“ und „Steuerung und Tasten“. Siehe auch [Steuerung](Controls.md).

**Meine Bilder (Fenster, Porträt) erscheinen nicht.**
Prüfe, dass die Dateien in `Android/data/com.karmajakk.lolvr3d/files/decor` liegen, als PNG oder JPEG (nicht WebP oder HEIC). Siehe [Umgebungen und Bilder](Scenery-and-pictures.md).

**Die Fenster oder der Bildschirm sind schlecht platziert.**
Klicke den rechten Stick, um alles neu auszurichten.

**Eine Spiegelung oder ein Streulicht auf dem Spielbild.**
Melde es in den [Issues](https://github.com/karmajakk/lol-vr-3d/issues) und sag, wo auf dem Bildschirm.

**Seitwärtsgehen ist schwierig.**
Der linke Stick gibt eine Richtung auf einmal, die, in die er am stärksten geneigt ist; drücke ihn deutlich zur Seite statt schräg.

**Ich habe meine Spielstände verloren.**
Das Deinstallieren der App löscht den Ordner `sauvegardes`. Zum Aktualisieren installiere die APK über die alte, ohne zu deinstallieren.

**Eine Szene hängt und die Diskette ist grau.**
Halte die Menütaste des linken Controllers 2 Sekunden: Das ScummVM-Menü öffnet sich auch dort. Lade einen Spielstand („Load“) oder geh mit „Resume“ zurück. Meide „Return to Launcher“, das verlässt das Spiel.

**Etwas anderes.**
Öffne ein [Issue](https://github.com/karmajakk/lol-vr-3d/issues) mit der Version (siehe die Seite [Releases](https://github.com/karmajakk/lol-vr-3d/releases)) und was du gerade gemacht hast.

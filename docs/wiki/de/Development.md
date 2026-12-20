# Entwicklung

[English](../Development.md) · [Français](../fr/Development.md) · **Deutsch**

## Aufbau des Codes

- `app/`: die Quest-App (C++, OpenXR, OpenGL ES). `core_host.cpp` lässt ScummVM laufen; die Headset-App ist nach Themen aufgeteilt, die Liste steht oben in `app.h` (`xr_platform.cpp` das Headset, `input.cpp` die Controller, `render.cpp` die Ebenen, `game_events.cpp` die Vibration, `dungeon_view.cpp` der 3D-Dungeon...). Was nur Meta-Headsets betrifft (Mixed Reality, Touch-Controller), steht in `xr_meta.cpp`: Eine Portierung auf ein anderes eigenständiges OpenXR-Headset würde dort beginnen.
- `app/src/scene.cpp`, `room.cpp`, `props.cpp`, `proctex.cpp`, `ambience.cpp`: Darstellung, Raum und Gegenstände, erzeugte Texturen, Raumklang.
- `app/src/ui.cpp` (die öffentliche Seite der Oberfläche), `ui_compose.cpp` (aus dem Spielbild neu zusammengesetzte Fenster und ihre Ausschnitte), `ui_pages.cpp` (von der App gezeichnete Fenster: VR-Optionen, Hilfe, Tastatur, Zahnrad, Checkliste, Hinweise), `ui_frame.cpp` (jedes Bild: Fenster platzieren, Zielen, Klicks, was die Szene zeichnet), `ui_impl.h` (Gemeinsames).
- `app/src/dungeon.cpp`, `dungeon_textures.cpp`, `dungeon_mesh.cpp`: der 3D-Dungeon des immersiven Modus (Texturen aus den Zeichnungen der Engine; Gitter, feste Felder und Zielen im Dungeon; Sprites).
- `app/test/`: Prüfstände, die am PC ohne Headset laufen.
- `core/` und `patches/`: Einstellungen und Änderungen an ScummVM (libretro-Kern nur für Lands of Lore). Die erste Änderung fügt den absoluten VR-Zeiger hinzu; die zweite meldet der App den Spielbereich, den aktuellen Bildschirm (Figurenbogen, Menüs) und Ereignisse (Treffer, Töne); die dritte enthält zwei Korrekturen für ScummVM selbst (der Kompass eines geladenen Spielstands, ein beschädigter Spielstand in der Liste), getrennt gehalten (sie werden ScummVM als Fehler gemeldet, nicht als Code eingereicht: ScummVM nimmt keinen von einer KI geschriebenen Code an); die vierte veröffentlicht das Level, die Zeichnungen der Engine für Wände, Türen, Monster und Gegenstände, das Licht für den 3D-Dungeon, und fügt „VR-Optionen“ ins Spielmenü ein.
- `scripts/build.sh`: baut die APK.
- Signatur (seit 1.5.4): veröffentlichte APKs werden mit dem eigenen privaten Schlüssel des Projekts signiert, als zwei Repository-Secrets auf GitHub gespeichert (`LOLVR_KEYSTORE_B64`, `LOLVR_KEYSTORE_PASS`) und nur vom Veröffentlichungsschritt benutzt (`scripts/sign_apk.sh`). `keystore/debug.keystore` ist ein öffentlicher Schlüssel nur für lokale und Test-Builds: diese lassen sich nicht über die offizielle Version installieren. Bis 1.5.3 waren die Versionen mit diesem öffentlichen Schlüssel signiert: von 1.5.3 oder früher auf 1.5.4 muss man zuerst deinstallieren (vorher den Ordner der App sichern).
- `core/lolvr_abi.h` (seit 1.5.5): die Strukturen, die Engine und App teilen (Spielzustand, Level, Sprites, fliegende Objekte), nur einmal definiert; der Build kopiert sie nach ScummVM (`engines/kyra/engine/lolvr_abi.h`), die App bindet sie ein. Felder nur am Ende einer Struktur hinzufügen. Das Signaturskript prüft, dass das Zertifikat das des Projekts ist; `scripts/check_hardening.sh` prüft bei jedem Build die nativen Bibliotheken (RELRO, Stack, keine Text-Relokationen); der Build bricht ab, wenn `android/jni/Android.mk` nicht genau die Quellen von `app/src` auflistet.
- `scripts/release_notes.py`: Versionshinweise aus dem CHANGELOG und ihr Abgleich auf GitHub.

Die Kommentare im Code sind auf Französisch.

## Bauen und Versionen

Jeder Push wird automatisch von GitHub Actions gebaut (`.github/workflows/build.yml`).

Um **eine Version zu veröffentlichen**:

1. Füge oben in `CHANGELOG.md` einen Abschnitt `## [X.Y.Z]` hinzu.
2. Schreibe dieselbe Nummer in die Datei `VERSION`.
3. Pushe auf den Zweig `main`: Der Build veröffentlicht die Version `vX.Y.Z` mit der APK und den Notizen aus dem Änderungsprotokoll.

Nummerierung (semantische Versionierung): Die erste Ziffer ändert sich für einen großen Meilenstein, die zweite für eine neue Funktion, die dritte für eine Korrektur. Solange die Nummer mit 0 beginnt, ist das Projekt in Entwicklung.

## Lizenz

GPL Version 3 oder später, wie ScummVM (siehe `COPYING`). *Lands of Lore* ist eine Marke ihrer jeweiligen Eigentümer; dieses Projekt steht in keiner Verbindung zu Westwood, Electronic Arts oder dem ScummVM-Team.

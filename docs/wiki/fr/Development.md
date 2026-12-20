# Développement

[English](../Development.md) · **Français** · [Deutsch](../de/Development.md)

## Organisation du code

- `app/` : l'application Quest (C++, OpenXR, OpenGL ES). `core_host.cpp` fait tourner ScummVM ; l'application du casque est découpée par thème, la liste en tête d'`app.h` (`xr_platform.cpp` le casque, `input.cpp` les manettes, `render.cpp` les calques, `game_events.cpp` les vibrations, `dungeon_view.cpp` le donjon 3D...). Ce qui est propre aux casques Meta (réalité mixte, manettes Touch) est regroupé dans `xr_meta.cpp` : un portage vers un autre casque autonome OpenXR commencerait là.
- `app/src/scene.cpp`, `room.cpp`, `props.cpp`, `proctex.cpp`, `ambience.cpp` : le rendu, la pièce et les objets, les textures générées, le son dans l'espace.
- `app/src/ui.cpp` (le côté public de l'interface), `ui_compose.cpp` (les fenêtres recomposées de l'image du jeu et leurs découpes), `ui_pages.cpp` (les fenêtres dessinées par l'application : réglages VR, aide, clavier, engrenage, liste de contrôle, notes), `ui_frame.cpp` (chaque image : la pose des fenêtres, la visée, les clics, ce que la scène dessine), `ui_impl.h` (ce qu'ils partagent).
- `app/src/dungeon.cpp`, `dungeon_textures.cpp`, `dungeon_mesh.cpp` : le donjon en 3D du mode immersif (textures tirées des dessins du moteur ; le maillage, les cases pleines et la visée dans le donjon ; sprites).
- `app/test/` : des bancs d'essai qui tournent sur PC, sans casque.
- `core/` et `patches/` : réglages et modifications de ScummVM (cœur libretro limité à Lands of Lore). La première modification ajoute le pointeur absolu de la VR ; la deuxième donne à l'application la zone du jeu, l'écran en cours (fiche de personnage, menus) et les événements (coups, sons) ; la troisième contient deux correctifs pour ScummVM lui-même (la boussole d'une partie chargée, une sauvegarde abîmée dans la liste), gardés à part pour être proposés à ScummVM ; la quatrième publie le niveau, les dessins du moteur pour les murs, les portes, les monstres et les objets, la lumière pour le donjon en 3D, et ajoute « Réglages VR » au menu du jeu.
- `scripts/build.sh` : construit l'APK.
- `keystore/debug.keystore` : une clé de signature de test, publique, qui sert seulement à installer les mises à jour par-dessus la version précédente.

Les commentaires du code sont en français.

## Compilation et versions

Chaque envoi est compilé automatiquement par GitHub Actions (`.github/workflows/build.yml`).

Pour **publier une version** :

1. Ajoute une section `## [X.Y.Z]` en haut de `CHANGELOG.md`.
2. Mets le même numéro dans le fichier `VERSION`.
3. Envoie sur la branche `main` : la compilation publie la version `vX.Y.Z` avec l'APK et les notes du journal.

Numérotation (versionnage sémantique) : le premier chiffre change pour une grande étape, le deuxième pour une nouvelle fonction, le troisième pour une correction. Tant que le numéro commence par 0, le projet est en développement.

## Licence

GPL version 3 ou ultérieure, comme ScummVM (voir `COPYING`). *Lands of Lore* est une marque de ses propriétaires respectifs ; ce projet n'est affilié ni à Westwood, ni à Electronic Arts, ni à l'équipe de ScummVM.

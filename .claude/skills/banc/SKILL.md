---
name: banc
description: Faire tourner Lands of Lore et la scène VR sans casque, pour reproduire un bogue ou vérifier un changement de lol-vr-3d. À lire avant de lancer un essai ou de remonter le banc dans un espace neuf.
---

# Le banc d'essai

Toutes les actions et variables sont dans `scripts/dev/README.md`. Ici, l'ordre et les pièges.

**Espace neuf.** Demander au mainteneur ses fichiers du jeu et une sauvegarde (privés, jamais dans le dépôt), puis :
`export LOLVR_GAME=<dossier du jeu>` à chaque commande (l'environnement ne reste pas d'un appel à l'autre),
`scripts/dev/build_core.sh`, `scripts/dev/build_tests.sh`. Garder le même `LOLVR_DEV` partout, sinon on teste un ancien programme.

**Reproduire un bogue.** Partir de la sauvegarde du rapport : `E2E_SAVE=<fichier> scripts/dev/e2e_save.sh <dossier> "actions"`.
Sans reproduction, le dire ; une correction par hypothèse s'annonce comme telle.

**Après un changement**
- du moteur (`$SCUMMVM/engines/kyra`) : `build_core.sh --kyra` ;
- de l'app ou des tests : `build_tests.sh`, puis `scene_test <dossier> uitest`.

**Pièges**
- Jamais de `make` nu dans le dossier libretro ; jamais de `git checkout` ou `reset` dans l'arbre ScummVM : les changements
  du moteur n'y sont pas enregistrés, ils ne vivent que dans les patchs.
- Compter 50 s de démarrage. Un essai coupé peut laisser son `e2e_test` derrière lui : arrêter celui-là.
- Dans le moteur, `_mouseX` et `_mouseY` ne suivent que les clics : `getMousePos()`.
- Dans les murs 3D, une lumière au-dessus de 1,5 veut dire autre chose (surface noire) : 1,45 au plus.
- Le banc prouve la géométrie et la logique. Ni confort, ni vraies mains : cela reste « à vérifier dans le casque ».

**Un lieu de plus** (auberge, marina) : `places.sh NIVEAU CASE` donne la direction à mettre dans `placeFacing` (`dungeon_view.cpp`).

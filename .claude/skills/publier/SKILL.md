---
name: publier
description: Publier une version de lol-vr-3d (numéro, journal, envoi, vérification, compte rendu au mainteneur). À lire avant tout changement de VERSION ou tout envoi vers GitHub.
---

# Publier une version

1. **Numéro.** Troisième chiffre par défaut (correction, retouche) ; deuxième pour une nouveauté que le joueur remarque ;
   premier jamais sans l'accord du mainteneur. Un point encore flou se demande avant, pas après.
2. **Vérifier** : `scripts/dev/build_tests.sh`, puis `scene_test <dossier> uitest` et `file_test` doivent dire « TOUT EST BON ».
   Regarder en image ce qui se voit. Un nouveau repère visible a son test (principe 71).
   Les fichiers propres à Android ne se compilent que dans la CI : le dire comme « non testé ».
3. **Préparer** : `scripts/dev/new_version.py X.Y.Z "ligne de suivi" < notes` (format en tête du script). Journal en anglais. Mettre à jour `docs/suivi.md` (date, décisions, bogues) et
   le wiki (`docs/wiki`, trois langues) si un geste ou un écran change.
4. **Contrôler** : `scripts/dev/publish.sh --check`.
5. **Envoyer** : `scripts/dev/publish.sh < message`, en arrière-plan avec un journal (10 à 15 minutes), jusqu'à « PUBLIÉE » ou
   « ARRÊT ». Le message se termine par les lignes d'attribution de la session. Interrompu : `--resume`.
   Pour sauvegarder sans publier : `--branch`.
6. **Rendre compte**, court, par effet visible : ce qui change ; testé / non testé / à vérifier dans le casque ;
   dans la feuille des billets du mainteneur, passer les points corrigés à « À valider » et ajouter les nouveaux ;
   « installe-la par-dessus, sans désinstaller » ; le lien de la version et celui du dépôt.

Jamais : pousser une étiquette, forcer `main`, contourner un refus de GitHub, mettre au dépôt un fichier du jeu, une sauvegarde,
une capture ou une clé.

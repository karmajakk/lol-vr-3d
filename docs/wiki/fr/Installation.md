# Installation

[English](../Installation.md) · **Français** · [Deutsch](../de/Installation.md)

Rien à compiler.

> Projet de fan non officiel, fait par un amateur, gratuit et sans aucune monétisation. Il n'est ni affilié à Electronic Arts, Westwood Studios, Virgin Interactive ou GOG, ni approuvé par eux. Aucun fichier du jeu original n'est inclus ni redistribué : il faut posséder une copie légale de *Lands of Lore: The Throne of Chaos*. Lands of Lore et les marques associées appartiennent à leurs ayants droit.

## Ce qu'il te faut

- Un **Meta Quest 3**, avec environ **650 Mo libres** (le jeu en garde environ 300).
- Ta propre copie du jeu : [GOG](https://www.gog.com/en/game/lands_of_lore_1_2) (vendu avec sa suite) ou ton CD.
- Un PC, un câble USB-C **qui transporte les données** (certains ne font que charger), et [SideQuest](https://sidequestvr.com), gratuit.
- L'application Meta Horizon sur ton téléphone, associée au casque.

## 1. Le mode développeur (une seule fois par casque)

Le casque n'accepte les applications hors de la boutique de Meta qu'en mode développeur. Si tu installes déjà des applications avec SideQuest, passe à l'étape 2.

1. Crée une organisation de développeur (gratuit) et fais vérifier ton compte Meta (un numéro de téléphone ou une carte de paiement) : [les instructions de Meta](https://developers.meta.com/vr/documentation/native/android/mobile-device-setup-quest/) (en anglais).
2. Sur ton téléphone : application Meta Horizon → ton casque → paramètres du casque → **Mode développeur** → activé.
3. Branche le casque au PC, mets-le, et accepte **Autoriser le débogage USB** (« Toujours autoriser depuis cet ordinateur »).

## 2. Installer l'application

1. Télécharge `lol-vr-3d.apk` depuis la [dernière version](https://github.com/karmajakk/lol-vr-3d/releases/latest).
2. Ouvre SideQuest. Le point en haut à gauche doit être vert (casque connecté). Clique sur « Install APK file from folder » et choisis l'APK.
3. Dans le casque : Bibliothèque → filtre « Sources inconnues » → **Lands of Lore VR 3D**.
4. Choisis ta langue, puis le **mode immersif** ou la **vue classique** (tu pourras changer plus tard : engrenage sur ton poignet gauche, puis « Réglages VR »).

Un écran dit ensuite que les fichiers du jeu manquent : c'est normal. Ce premier lancement crée le dossier où ils vont.

## 3. Copier les fichiers du jeu

Ils vont tous dans ce dossier du casque :

`Android/data/com.karmajakk.lolvr3d/files/lol`

Dans SideQuest, l'icône de dossier ouvre les fichiers du casque. L'Explorateur Windows peut marcher aussi ; si tu n'y vois pas le dossier, utilise SideQuest.

### Version GOG

1. Installe le jeu sur le PC. Dans GOG Galaxy : le bouton de réglages à côté de « Jouer », puis « Gérer l'installation » → « Afficher le dossier ».
2. Dans ce dossier, trouve **`GAME.DAT`** (environ 293 Mo, l'image du CD).
3. Copie ce seul fichier, tel quel, dans le dossier du casque. Rien d'autre n'est nécessaire.

L'application attend la fin de la copie, extrait le jeu (une minute ou deux, garde le casque allumé), vérifie chaque fichier, efface `GAME.DAT` pour libérer la place, puis démarre le jeu.

### Version CD

- **Une image de ton CD** (`.iso` ou `.bin`) : copie-la, elle marche comme `GAME.DAT`, mais elle est gardée.
- **Les fichiers du CD** : quitte d'abord l'application, copie **tout le contenu** du CD (les fichiers `.PAK` et `.TLK`, et les dossiers `ENG`, `FRE` et `GER`), puis lance l'application une fois la copie finie.

## Si quelque chose bloque

| Ce que tu vois | Quoi faire |
|---|---|
| SideQuest ne voit pas le casque | Essaie un autre câble, vérifie le mode développeur, mets le casque et accepte le débogage USB |
| L'application n'est pas dans la bibliothèque | Choisis le filtre « Sources inconnues » |
| Le dossier `com.karmajakk.lolvr3d` n'existe pas | Lance l'application une fois, puis actualise la liste des fichiers |
| « Les fichiers du jeu sont introuvables » après la copie | Les fichiers doivent être dans `files/lol`, pas à côté |
| « est incomplet » ou « n'a pas pu se charger » | Copie les fichiers à nouveau, puis relance l'application |
| L'installation est refusée en venant de la 1.5.3 ou d'avant | Voir [Mettre à jour](#mettre-à-jour) |

La suite dans [Dépannage](Troubleshooting.md).

Si tu utilisais l'ancienne application `lol-vr` : celle-ci s'installe à côté et a ses propres dossiers. Copie les fichiers du jeu une deuxième fois, et tes sauvegardes de `Android/data/com.karmajakk.lolvr/files/sauvegardes` si tu veux les garder.

## Langue

La langue choisie dans la première fenêtre est celle de l'application et du jeu (version CD, qui a les trois). Ensuite, l'application suit la langue choisie dans les options du jeu : engrenage sur ton poignet gauche, « Game controls », « Language is ». Avant que le jeu ait démarré, elle prend la dernière langue vue, et au tout premier lancement celle du casque (anglais, français ou allemand).

## Mettre à jour

Installe le nouvel APK **par-dessus** l'ancien : les fichiers du jeu et les sauvegardes sont gardés.

**Depuis la 1.5.3 ou avant**, c'est refusé, car l'application est signée avec la clé du projet depuis la 1.5.4. Une seule fois : copie le dossier `Android/data/com.karmajakk.lolvr3d/files` sur ton PC (sauvegardes, réglages, fichiers du jeu), désinstalle l'application, installe le nouvel APK, lance-le une fois, puis remets le dossier.

## Sauvegardes

Elles sont dans `Android/data/com.karmajakk.lolvr3d/files/sauvegardes`.

**Attention : désinstaller l'application efface ce dossier.** Copie-le sur ton PC avant de désinstaller.

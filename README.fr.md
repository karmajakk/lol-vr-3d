# Lands of Lore VR

[English](README.md) · **Français** · [Deutsch](README.de.md)

Un **mod de fan non officiel** pour jouer à *Lands of Lore: The Throne of Chaos* (Westwood, 1993) en VR
sur Meta Quest 3, en autonome, sans PC.
Le jeu original tourne sur [ScummVM](https://www.scummvm.org) et décide de tout (combats,
objets, sorts, sauvegardes). Deux façons de jouer, à changer quand on veut dans « Réglages VR », dans
le menu du jeu (l'engrenage sur ton poignet gauche) :

- **Mode immersif** : le donjon reconstruit **en vraie 3D autour de toi**, à taille réelle, à partir
  du niveau chargé par le jeu. Une seule vue ; l'écran du jeu apparaît au besoin (boutiques,
  conversations, carte, menus).
- **Vue classique** : le jeu sur un écran flottant dans une bibliothèque médiévale, dans ta propre
  pièce (réalité mixte) ou sur un vieux PC 486, avec l'interface dans des fenêtres déplaçables.

Au premier lancement, une fois au menu du titre, l'engrenage sur ton bras ouvre une fenêtre pour en choisir une, et ta langue (anglais, français ou allemand).

Ce projet inclut maintenant [lol-vr](https://github.com/karmajakk/lol-vr), où la vue classique a
d'abord été développée (son historique est conservé ici ; son journal des versions est dans
[docs/lol-vr-CHANGELOG.md](docs/lol-vr-CHANGELOG.md)). Documentation :
[docs/wiki/fr](docs/wiki/fr/Home.md).

**Les fichiers du jeu ne sont pas fournis.** Il te faut ta propre copie du jeu (version CD ou GOG).

## État

Jouable, et encore à l'essai dans le casque (une partie complète y reste à faire). Ce qui fonctionne :

- Les murs de chaque niveau, tirés de tes propres fichiers du jeu, à taille réelle autour de toi,
  avec leurs décorations et leurs portes dessinées par le moteur du jeu lui-même.
- Le sol et le plafond, reconstruits à partir du fond d'image du jeu.
- Les déplacements et les rotations du groupe glissent en douceur ; les portes qui s'ouvrent ou se
  ferment mettent les murs à jour.
- Tout ce que faisait lol-vr : l'écran du jeu, les fenêtres détachées, les manettes et le clavier. Au
  poignet gauche : le repos, l'engrenage (menu du jeu) et la disquette (sauvegarde rapide). Le livre de sorts,
  l'inventaire, les personnages et les messages flottent dans des fenêtres que tu places où tu veux.
- Les portes des boutiques et les passages vers d'autres régions restent devant toi, comme un mur
  avec leur image : avance dedans et l'écran du jeu montre la boutique, ou la nouvelle région
  apparaît.
- Les endroits sombres restent sombres tant que tu n'as pas allumé la lanterne.
- « Mode VR » dans « Réglages VR » (menu du jeu) : Immersif, Classique (bibliothèque) ou Réalité
  mixte ; dans les deux derniers, L3 change la vue : grand écran, fenêtres, colonne, PC 486.
- Les conversations et les remarques : la boîte de texte du jeu, avec le portrait de celui qui
  parle, apparaît dans sa propre fenêtre juste sous le cadre de l'écran, qui garde toute la vue.
- Les monstres et les objets près du groupe, dessinés par le jeu lui-même et toujours tournés vers
  toi.
- Les clics dans le donjon en 3D : sur les murs autour du groupe (boutons de porte, leviers,
  serrures, buissons, nids) et sur le sol devant toi (objets).
- Les effets des sorts sont montrés en 3D, comme le jeu les dessine. L'écran du jeu apparaît tout
  seul pour les scènes, les dialogues, la carte et les menus.

- Les portes montent dans leur cadre par étapes, comme dans le jeu ; les objets lancés et les
  projectiles traversent le donjon en 3D à la hauteur que le jeu leur donne.

Détail des versions : [CHANGELOG.md](CHANGELOG.md) (en anglais).

## Installation (rien à compiler)

Le guide complet, étape par étape, avec les problèmes courants : **[Installation](docs/wiki/fr/Installation.md)**. En bref :

1. Active le **mode développeur** du casque (une seule fois ; il le faut pour toute application hors de la
   boutique de Meta).
2. Installe `lol-vr-3d.apk`, de la [dernière version](https://github.com/karmajakk/lol-vr-3d/releases/latest), avec [SideQuest](https://sidequestvr.com).
3. Lance **Lands of Lore VR 3D** une fois (Bibliothèque → « Sources inconnues »). Un écran dit que les
   fichiers du jeu manquent : c'est normal, ce lancement crée leur dossier.
4. Copie le jeu dans `Android/data/com.karmajakk.lolvr3d/files/lol` :
   - **Version GOG** : le seul fichier `GAME.DAT` (environ 293 Mo), tel quel. L'application en extrait le
     jeu, puis l'efface.
   - **Version CD** : une image du CD (`.iso` ou `.bin`), ou tout son contenu.
5. Le jeu démarre tout seul. Prévois environ 650 Mo libres dans le casque pendant l'installation.

> **Tu viens de la 1.5.3 ou d'avant ?** La nouvelle version ne s'installe pas par-dessus : lis
> [Mettre à jour](docs/wiki/fr/Installation.md#mettre-à-jour) avant de désinstaller, sinon tu perds tes sauvegardes.

Les sauvegardes sont dans `Android/data/com.karmajakk.lolvr3d/files/sauvegardes`. Tu peux y copier
tes sauvegardes de lol-vr.

## Commandes

Vise et appuie sur la gâchette pour cliquer, garde-la sur un personnage pour utiliser l'objet
en main (boire une potion, lire), Y pour le ranger dans le sac, X pour le sort suivant du livre de sorts (niveaux du sort ouverts : le niveau suivant), les
poignées pour changer de personnage, joystick gauche pour marcher, joystick droit pour
tourner, A pour attaquer, B pour la magie. En mode immersif, le clic du joystick
gauche ouvre la carte. Regarde ta main gauche et clique sur
l'engrenage pour le menu du jeu ; on y trouve « Réglages VR », les réglages du casque (mode VR,
la vue en Classique et en Réalité mixte, confort, manettes et boutons). La disquette, à côté, fait
une sauvegarde rapide (une nouvelle à chaque fois, nommée de la date et de l'heure, une petite disquette devant son nom) ; tenue 1 s, elle charge la plus récente. Pendant 8 s après un chargement, une flèche prend sa place et l'annule. « Confort »
règle la vignette pendant les mouvements, les pas (glissés, en fondu, instantanés), les vibrations,
la luminosité, ta hauteur et le son 3D (les bruitages du donjon autour de toi) ; enlever le casque ouvre le menu du jeu (le jeu en pause). L'application parle la langue choisie dans les options du jeu (anglais,
français ou allemand). Le clavier apparaît tout seul pour nommer une sauvegarde.

Dans le donjon, la position du groupe est sous tes pieds. Tu marches là où tu regardes : le joystick
gauche s'oriente par rapport à ton regard (devant, c'est là où tu regardes ; de côté, c'est un pas
de côté), et quand tu ne bouges pas, le groupe se tourne doucement vers ton regard. Tourner avec le
joystick droit est instantané, avec un très court fondu, pour rester confortable.

## Comment ça marche (pour les curieux)

Le moteur est modifié (`patches/0004-niveau-pour-le-donjon-3d.patch`) pour publier le niveau en
cours : le type de mur de chaque côté des 32 x 32 cases, la case et la direction du groupe. Quand un
niveau se charge, le moteur dessine aussi chaque type de mur comme il montre un mur juste devant le
groupe (128 x 96 pixels, décorations et portes comprises) ; ces images habillent les murs en 3D. Le
sol et le plafond viennent de l'image de fond du jeu.
Notes sur les formats : [KForestland/lands-of-lore-1-re](https://github.com/KForestland/lands-of-lore-1-re)
et les sources de ScummVM (`engines/kyra/engine/scene_rpg.cpp`).

## Compilation

Chaque envoi est compilé par GitHub Actions (`.github/workflows/build.yml`, `scripts/build.sh`). Une
version est publiée quand le fichier `VERSION` contient un numéro sans version publiée. Pour
tester sur un PC Linux sans le casque, voir [scripts/dev](scripts/dev/README.md) (en anglais).

## Comment ce mod a été fait

Le mainteneur ne programme pas : il décide, dirige et essaie dans le casque. Le code et la documentation
sont écrits par une IA, Claude (Anthropic). Claude Fable a fait les premières versions, avec un peu d'aide
de Claude Sonnet ; Claude Opus a ensuite pris le relais et écrit la plus grande partie du mod.

La revue de code a été faite principalement par Muse, avec un audit ponctuel de Gemini Helium.

## Remerciements

À l'équipe de [ScummVM](https://www.scummvm.org/), dont le moteur fait tourner le jeu. Merci pour leur
travail.

## Avertissement

Projet de fan non officiel, fait par un amateur, gratuit et sans aucune monétisation. Il n'est ni
affilié à Electronic Arts, Westwood Studios, Virgin Interactive ou GOG, ni approuvé par eux. Aucun
fichier du jeu original n'est inclus ni redistribué : il faut posséder une copie légale de *Lands of
Lore: The Throne of Chaos*. Lands of Lore et les marques associées appartiennent à leurs ayants
droit.

Pas encore de copie ? Le jeu se vend [sur GOG](https://www.gog.com/en/game/lands_of_lore_1_2), avec
sa suite.

## Licence

GPL-3.0, comme ScummVM (voir `COPYING`). Les composants tiers (ScummVM, chargeur OpenXR, colle
Android du NDK, stb_image, police DejaVu) et leurs licences sont listés dans
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) (en anglais) ; les textes sont aussi dans l'APK
(`assets/licenses/`).

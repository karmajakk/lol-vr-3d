# Suivi : où on en est

Décisions prises, bogues ouverts, ce qui vient. Mis à jour à chaque version (dernière : 1.38.1, 1er janvier 2027).
Le détail de chaque version est dans [`CHANGELOG.md`](../CHANGELOG.md).

## Ce qui vient

| Version | Contenu |
|---|---|
| 1.10.1 (publiée) | Les lieux et les images : réponses à la liste de 27 points du 22 décembre 2026 |
| 1.10.2 (publiée) | Fenêtres et confort : vibration de l'atlas, nom de sauvegarde au poignet, clavier, onglet de l'inventaire, nouvelle partie comme à l'installation, ZZZ plus tôt, trou vide, ordre des sauvegardes, livre de sorts invisible |
| 1.11.0 (publiée) | Tutoriels, dans l'esprit du manuel (nos mots) : engrenage, première porte, atlas, forêt, Timothy, personnage tombé, coup dans le dos |
| 1.12.2 (publiée) | Liste du 23 décembre, corrections : portes, herse, notes, faisceau |
| 1.13.0 (publiée) | Accueil et modes : grand écran par défaut, choix flottant, menus cohérents, réalité mixte, cadre plus fin, boussole |
| 1.15.0 (publiée) | Retour des textes dans le bloc des personnages ; bloc fixe en scène ; clavier au-dessus du menu au bras |
| 1.15.1 (publiée) | Corrections de la forêt : fin de Scotia, sortie de la marina, vibration de la boussole, confirmations au bras, sortie de la grotte, icônes du bras, notes repos/lanterne/sac plein |
| 1.16.0 (publiée) | Autour d'une scène en immersif : le donjon à peine éclairé, le noir contre l'image (`kCinemaAround` dans `render.cpp` ; 0 : le noir complet d'avant) |
| 1.16.1 (publiée) | Décor autour des scènes sans fondu et en 16:9 ; boussole synchronisée ; pas de fenêtre de lieu quand on lui tourne le dos |
| 1.16.2 (publiée) | L'icône de l'application (`android/res`, `scripts/dev/make_icon.py`) |
| 1.16.3 (publiée) | Corrections : ordre des sauvegardes rapides (d'après leur date, plus de fichier d'ordre), image de Roland au fond, sortie du manoir au noir, copie du monstre pendant un sort, objets empilés, carré noir de la défaite |
| 1.17.0 (publiée) | Interface : fiche sans cadre doré ni carré noir, icônes au bras pendant la fiche, cadre du personnage choisi plus épais, rien sur les bras au grand écran et au PC 486, cadre gardé autour de la vue Fenêtres derrière le menu |
| 1.18.0 (publiée) | Demi-tour au joystick droit vers le bas, note « fuir » (manuel : Fight or flee), grand écran légèrement courbé (`kScreenCurve` dans `scene.h`) |
| 1.19.0 (publiée) | Essai, éteint par défaut : attaque et sorts par gestes en immersif (`app/src/gestures.h`) ; peut être retiré sans rien toucher d'autre. Plus treize corrections du 26 décembre : réalité mixte avec cadre et gants, demi-tour, images de Roland et de Lyle, tailles du cinéma, sol de la Tour blanche |
| 1.20.0 (publiée) | Deux interfaces de plus en immersif, à essayer : tout aux deux bras, tout à un seul bras (`armFace` dans `ui.h`, `hudMode` 3 et 4). Boutons sous le poignet, inventaire côté pouce, personnages sur l'autre bras, livre de sorts sur le dessus ; textes des scènes sous l'image, largeur du 4:3. Les autres interfaces ne changent pas |
| 1.21.0 (publiée) | Interface aux bras (1.20) retirée, à la demande du mainteneur ; le mode se choisit au menu du titre, par l'engrenage, avec « Confirmer » ; cinéma : place et hauteur prises sur les yeux au début de chaque scène ; astuce des fenêtres en double retirée |
| 1.21.1 (publiée) | La disquette ouvre le menu partout, comme dans le jeu (elle remplace l'engrenage au bras) ; la plume fait la sauvegarde rapide ; après un chargement, la flèche prend la place de la plume 8 s, au lieu d'un bouton de plus |
| 1.22.0 (publiée) | Liste du 27 décembre : tri de l'inventaire et option des gestes retirés ; éclairs noirs de la forêt, mur vert avant le château, bateau du retour, éboulement de la grotte, scène noire de Baccata, parchemin des sorts, textes superposés, scènes à leur place d'un coup, sol des grottes. Règles du mod vérifiées sur les 29 niveaux : voir « Audit des règles » |
| 1.23.0 (publiée) | Vue immersive à l'essai « Grouped-fade » : le bloc regroupé s'efface devant ce que la tête regarde (objet, ou n'importe quel mur tout près) et le doigt passe au travers ; la colonne de personnages attend l'avis du mainteneur |
| 1.24.0 (publiée) | Vue immersive à l'essai « Colonne », d'après Lands of Lore 2 ; chaque interface garde sa place quand on passe de l'une à l'autre |
| 1.25.0 (publiée) | « Colonne » : plaque de la pierre du jeu, boussole entre le sac et le livre, livre au-dessus des personnages, flèches gauche-droite, nouvelles icônes |
| 1.25.1 (publiée) | « Colonne » : hauteur fixe, barre rapide encadrée, tout le sac et tri, livre dessous, icônes plus sobres ; boussole sans retard, niveau de sort encadré de nouveau, fondu à la fermeture |
| 1.25.2 (publiée) | « Colonne » : proportions de la bourse, de la boussole et du parchemin, dessins plus fins |
| 1.25.3 (publiée) | « Colonne » : sac et livre ouverts ensemble, sac contre la plaque, cases à la même taille, textes à la bonne taille et courbés ; boussole qui ne se fige plus, auberge retrouvée en se retournant |
| 1.26.0 (publiée) | « Colonne » : le sac et le livre se décollent et se recollent, livre reçu dans l'histoire montré à sa place ; Fenêtres et Grouped-fade retirées du mode immersif ; places gardées au redémarrage |
| 1.27.0 (publiée) | Page des contrôles : les vraies manettes du casque en 3D, à l'essai ; « Grouped-fade » remise |
| 1.27.1 (publiée) | Colonne seule en immersif : socle sous le sac, boîte de texte déplaçable, place à côté des scènes ; liste des astuces ; plume à 1 s ; auberge et marina en se retournant ; manettes habillées et étiquetées |
| 1.27.2 (publiée) | Page des contrôles en deux pages, texte au long et d'une seule taille ; étiquettes des manettes : l'action seule |
| 1.27.3 (publiée) | Sac à la proportion du jeu, grands boutons, cadre de pierre ; menus au poignet dès leur première image ; mur qui grandissait derrière un lieu ; liste de contrôle allégée (215 points, puis 25) |
| 1.28.0 (publiée) | B tenu pour la magie ; sac à gauche ou à droite ; Colonne cachée pendant les scènes, effacée devant un bouton de porte ; vue Regroupée de retour en immersif |
| 1.28.1 (publiée) | Réponses de Lyle, Colonne cachée dans toutes les scènes, boîte de texte, clavier, sortie de l'auberge |
| 1.28.2 (publiée) | Magie au joystick droit (B tenu retiré), engrenage pour le menu et disquette pour la sauvegarde rapide, dans l'image du jeu aussi ; menu VR aussi net que celui du jeu ; escaliers des mines ; manettes repérées par leurs os |
| 1.29.0 (publiée) | Nouvelle « Colonne » : sac de six cases de haut à la hauteur de la colonne, onglets dehors, livre de sorts en bloc de pierre sous les personnages, fiche collée à l'opposé du sac, coins autour de l'ensemble |
| 1.30.0 (publiée) | Objet en main : gâchette tenue sur un personnage ou joystick droit vers le haut pour l'utiliser, Y ou la bourse pour le ranger |
| 1.30.1 (publiée) | Engrenage argent partout, filet d'or autour de la barre rapide, auberge en se retournant, plus de boîte de texte vide |
| 1.30.2 (publiée) | Billets 2, 3, 4, 7, 16, 18, 23, 24 et 28 : menus de l'app nets, auberge de côté, éclairs du menu, boussole, objet en main, encadré du sort, plafond des mines, boîte des boutiques |
| 1.31.0 (publiée) | Billets 17 et 29 : interface effacée dans les menus, manettes coupées du jeu pendant les réglages VR, page des contrôles devant le groupe, étiquettes, liste déroulante, B tenu ; liste de contrôle retirée |
| 1.32.0 (publiée) | Billets 11, 12 et 27 : fiche à la hauteur de la colonne et qui n'arrête plus le jeu, livre de sorts au-dessus, boîte de texte des scènes à déplacer et redimensionner |
| 1.33.0 (publiée) | Billets 2, 11, 12, 23, 27, 30 et 31 : le jeu continue sous la fiche, la pierre entoure le livre, boîte de texte des scènes, sous-titres au premier choix, escaliers de la Tour blanche |
| 1.34.0 (publiée) | Billet 17 : la page des contrôles, ce sont les manettes ; étiquettes complètes, lettres sur les boutons, fils au bon endroit, rotation à la gâchette |
| 1.34.1 (publiée) | Billets 2, 11, 17 et 33 à 36 : manettes qui bougent, sauvegarde rapide grisée pendant les scènes, sortie de Richard dos à la porte, Colonne qui ne clignote plus à la marina, équerres fines |
| 1.34.2 (publiée) | Billets 11, 17, 23 et 36 : long escalier de la Tour blanche, « Icônes au poignet », deux autres sorties dos à la porte |
| 1.34.3 (publiée) | Classique : la boîte de texte d'origine, plus de marche toute seule après l'immersif |
| 1.35.0 (publiée) | Billets 17, 23, 33 et 40 : vrai étage du bas des escaliers, Colonne classique, fiche décollable, manettes sans trous, atlas barré en scène |
| 1.36.0 (publiée) | Billets 17, 23, 40 et 41 : grands escaliers dans les deux sens, dessus gravé des manettes, prise des fenêtres dès l'appui, objet au bout du doigt en classique |
| 1.37.0 (publiée) | Fenêtres qui se collent aux bords de l'écran, et écran légèrement courbé, dans les vues Fenêtres et Colonne |
| 1.37.1 (publiée) | Billets 17, 23, 40 et 41 : soixante marches et vrai carrefour dans la Tour, fiche des deux côtés, objet au bout du faisceau, clavier qui se range |
| 1.38.0 (publiée) | Page des contrôles allégée (magie sans maintien, fil allumé, astuces dans les réglages VR), pièce assombrie en réalité mixte |
| 1.38.1 (publiée) | Billet 48 : les sauvegardes dont le nom a un accent se copient depuis le casque |
| 1.14.1 (publiée) | Retrait de quatre notes absentes du manuel : leviers, première porte, forêt, boussole |
| 1.14.0 (publiée) | Vue Fenêtres : l'inventaire de l'immersif ; textes sous l'image, courbes |
| 1.12.1 (publiée) | Boussole décalée d'un quart de tour après un mur de côté cliqué (rapport « north? ») |
| 1.12.0 (publiée) | Les textes du jeu dans la vue ; la voix du titre |
| Après la première version annoncée : les gestes | Attaque et sorts par gestes : l'option est retirée en 1.22 ; le code reste (`gestures.h`, réglage forcé à 0) |
| À l'essai | « Colonne » (1.24 à 1.25.3), d'après Lands of Lore 2 : (refaite en 1.29 sur la maquette du mainteneur) personnages empilés à droite sur une plaque de pierre, sac en trois états, boussole au milieu (plus sur le bras), livre de sorts dessous, barre rapide encadrée et jamais triée, texte de passage. Le tri n'est revenu que dans cette vue. Une « LOL2 UI » où tout restait affiché avait été retirée en 0.45 |
| Après l'annonce : les mains, sans manettes | D'abord au grand écran : pincer pour cliquer, les flèches du jeu pour marcher ; l'immersif ensuite, si on nous le demande |
| Après l'annonce : livres, version à part | Les livres du joueur (PDF de GOG déposés dans un dossier) : à feuilleter, et des encarts selon les lieux et les monstres |
| À l'essai | Les vraies manettes en 3D de chaque côté de la page des contrôles (1.27), données par le casque (`XR_FB_render_model`) |
| À l'essai | L'habillage des manettes 3D, une étiquette par bouton, le bouton enfoncé s'allume (1.27.1). Si leurs pièces ne sont pas reconnues, elles gardent l'aspect du casque ; un rapport (`manettes.txt`) dit alors pourquoi |
| Après l'annonce : aide et bestiaire | Bouton « ? » au poignet ; page du bestiaire proposée après un combat |
| Après l'annonce : la liste | L'onglet « Après la sortie » de la feuille des billets |
| Fin du projet | Consolider les principes de `CLAUDE.md` (75 principes, à ramener à environ 45, un noyau en tête), avec un tableau avant / après à approuver, avant Eye of the Beholder |
| Avant une grande diffusion | Une partie complète dans le casque, du début à la fin |

## Audit des règles (27 décembre 2026, 1.22.0)

Les règles du mod comparées aux scripts des 29 niveaux du jeu (lecture automatique), pas à une partie jouée.

| Règle | Résultat |
|---|---|
| Pas qui quitte la région (noir) | La règle marquait toute case dont le script *peut* le faire : 17 cases sur 19 à tort au Northwood, 17 sur 18 au Southland. Corrigé : le script est suivi à blanc au moment du pas |
| Fin de scène qui mène ailleurs | Aucune règle générale. Ajoutée (`stepLeaves`) |
| Conversation sans image propre | Seul l'orc du manoir était traité. Règle générale : grotte du Draracle, trois conversations du marais, l'orc |
| Animation sur le mur d'en face | Par préfixe de nom : « DR » prenait le Draracle et Droek pour des portes ; MELTDOWN manquait. Corrigé |
| Animation hors de la vue 3D | Parchemin des sorts, boussole, gaz des pièges : invisibles. Ajoutés (`giftRect`) |
| Séquence jouée hors conversation | Le bateau du retour. Corrigé (`lolvrSceneOn`) |
| Plafonds | Chaque décor du jeu a le sien |
| Sols | Traités à la main : Tour blanche, manoir, grottes. Les autres décors gardent la bande étirée ; à juger à l'œil |
| Cas par case (Scotia, Lyle, Roland, Timothy, l'orc) | Restent des cas particuliers voulus |

Limites : les lieux d'après la Tour blanche (niveaux 22 à 29) n'ont presque pas été joués dans le casque.

## Décisions

- **La fiche « Mon test » (2 janvier 2027, application d'essai seulement)** : « pas de liste de contrôle en jeu » vaut toujours pour le mod publié.
  Dans l'essai, une fiche montre un seul billet à la fois : bouton menu tenu une demi-seconde. Marche, Presque, Ne marche pas ; passer, revenir,
  « J'ai terminé ». « Presque » et « Ne marche pas » font le paquet du geste « bug », avec la voix. La séance est `rapports/seance.txt`, les
  réponses `rapports/reponses.txt`, écrites sur le coup (`app/src/test_cards.h`). Ramassage par câble, aucune permission Internet.
- **Les vues classiques restent celles du jeu (1.34.3)** : le moteur sait quelle vue le casque montre (`g_lolvrView` : 0 donjon en 3D, 1 fenêtres,
  2 écran entier). Grand écran et PC 486 : la boîte de texte et les fondus d'origine. Toutes les vues classiques : ni pause avant une scène, ni
  demi-tour en sortant d'un lieu. L'application oublie les états du donjon (`leaveDungeon`) dès qu'on le quitte : passé en classique face à
  l'auberge, le pas automatique repartait à chaque case. Tout nouveau changement du moteur fait pour l'immersif passe par `g_lolvrView`.
- **La Colonne en classique et en réalité mixte (1.35.0)** : quatrième vue de L3
  (grand écran, fenêtres, colonne, PC 486). À droite de l'écran, déplaçable ; le sac s'ouvre vers l'extérieur. Choix du mainteneur : la fiche
  d'un personnage est dans l'écran du jeu et l'arrête, comme dans l'original. Elle déborde à gauche, pour ne pas couvrir la Colonne. Les textes
  sont sous l'écran. Chaque vue garde sa disposition (`modePlacement`) ; après un redémarrage, seule celle de la vue en cours est reprise.
- **Noms des sauvegardes (1.38.1)** : les copies nommées (« 980 - Rapide … Forêt du Sud.lol ») sont en UTF-8. Avant, le nom gardait l'écriture
  DOS du jeu, et SideQuest ne pouvait pas copier le fichier (billet 48, trouvé en copiant les sauvegardes du casque). Une vieille copie
  garde son nom illisible jusqu'à la prochaine sauvegarde au même emplacement ; son double `lol.NNN` se copie bien.
- **Essais dans le casque par Claude (1er janvier 2027)** : par l'ordinateur du mainteneur et SideQuest, Claude peut installer une version,
  lancer le mod, copier les fichiers et voir le stream en images fixes ; pas les manettes. Un essai limité de Meta VR CLI et de Meta XR
  Operator se fait dans sa propre conversation, avec une application séparée : jamais de fichier de Meta ni de permission Internet dans la
  version publique.
- **Magie (1.38.0)** : le bouton tenu est retiré pour de bon (1.28, retiré en 1.28.2, remis en 1.31). Il doublait le joystick droit et
  chargeait la page des contrôles. Un appui ouvre les niveaux, un autre lance.
- **Page des contrôles (1.38.0)** : le fil du bouton enfoncé s'allume avec son étiquette ; gâchette gauche, « Comme à droite » ; compteur de
  profils ; les astuces ont leur ligne dans les réglages VR, plus de bouton dans la page.
- **Réalité mixte (1.38.0)** : la vraie pièce s'assombrit de 0 à 70 % (Confort, « Pièce », réglage `piece_sombre`) par l'opacité du calque
  passthrough (`metaPassthroughLayer`). Les autres idées de réalité mixte attendent l'après-sortie (onglet « Après la sortie » des billets) ;
  écarté : le portail dans le mur, gros chantier pour un effet de quelques secondes.
- **L'étage au bout des escaliers (1.37.1)** : construit par le même code que le niveau (`buildDungeonMesh`), portes comprises, montrées ouvertes.
  Avant, une porte comptait pour un mur : au bas des deux escaliers du niveau 20, le carrefour et l'escalier d'en face étaient cachés, et ils
  avaient été décrits à tort comme un T.
- **Manettes 3D (1.37.1)** : tenues à la gâchette, tournées au joystick droit seul. Le grip, essayé en 1.35 et 1.36, est refusé.
- **Fiche (1.37.1)** : se colle à gauche ou à droite de la Colonne, contre le sac s'il y est (`fiche_cote`).
- **Fenêtres collées à l'écran, écran courbé (1.37.0)** : classique et réalité mixte, vues Fenêtres et Colonne (`stickTo` dans `ui_frame.cpp`, réglages
  `colles` et `colle`). Aimant à gauche, à droite, dessus, dessous ; la fenêtre suit l'écran et sa courbe (`kScreenCurve`, celle du grand écran).
  Peuvent se coller : les personnages et ce qui y tient, le sac et le livre décollés, l'atlas. La fiche s'ouvre dans l'écran. Une fois, à la mise à
  jour, les personnages se remettent contre l'écran.
- **Grands escaliers (1.36.0)** : `dungeon_stairs.cpp`, pour la descente comme pour la montée, d'un mur à l'autre. Choix du mainteneur sur image :
  dans la Tour, un puits au plafond haut (`stairsGrand`), soixante marches et des murs de pierre nue (1.37.1 ; trente et des arches en 1.36) ; dans les grottes et les mines, quinze marches sous un plafond en
  pente. Les branches d'un carrefour, à l'arrivée, sont éclairées pour se deviner des marches. Le niveau 23, case 1009, garde l'ancienne montée.
- **Dessus des manettes (1.36.0)** : acier bleui gravé, choisi sur image contre un cuir cousu et un noyer. Elles tournent au joystick droit seul.
- **Prise des fenêtres (1.36.0)** : ce qu'on déplace est décidé à l'appui, et tirer de trois degrés et demi suffit. Avant, c'était ce que le doigt
  visait 0,4 s plus tard : cause possible, pas confirmée, de la fiche qu'il ne pouvait pas décoller (billet 41).
- **Le vrai étage du bas (1.35.0)** : au chargement d'un niveau, le moteur suit à blanc le script de chaque escalier qui descend
  (`lolvrFindStairs`) : où il mène, et les murs de ce niveau, tels que le groupe les a laissés. L'application dessine quinze marches et les cases
  autour de l'arrivée (quatre de large et de profond), dans toutes les régions. Limites : les portes de l'étage du bas sont des murs ; ni
  monstres ni objets ; du niveau 12 au 13, le bas a l'aspect du niveau 12. Deux escaliers restent dans le noir, faute d'étage du bas : niveau 8,
  case 254 (le jeu le ferme) et niveau 12, case 248 (il ne change pas de niveau). Au niveau 20, les deux escaliers s'enfoncent l'un vers l'autre :
  seul le plus proche s'ouvre.
- **Manettes trouées (1.35.0)** : cause probable, la transparence de l'image du casque, qu'une matière opaque doit ignorer. Reproduit au banc
  (`LOLVR_TROUS`), pas confirmé sur le vrai modèle : `manettes.txt` dit maintenant la transparence de chaque pièce.
- **Fiche décollable (1.35.0)** : comme le sac et le livre ; réglage `fiche_decollee`. L'atlas est barré quand la disquette l'est.
- **Escalier de la Tour blanche (1.34.2)** : l'option C (voir l'étage du bas), très long, dans la Tour seulement (`stairsLong`). Les mines et
  les grottes gardent le trou noir ; si le mainteneur aime celui de la Tour dans le casque, la même chose pour les mines. Au niveau 20,
  deux escaliers se font face (cases 330 et 334) : entier seulement devant le groupe, sinon leurs descentes se croisent.
- **Sorties de scène (1.34.2)** : les scripts des 29 niveaux relevés (chaque endroit où le jeu replace le groupe). Deux salles quittées par
  EXIT restaient face à la porte : le conseil de la Tour blanche (niveau 22, case 145) et la salle du commandant (niveau 23, case 780).
  Laissés tels quels : les refus de passer avec un message, et les scènes qui choisissent elles-mêmes la direction.
- **Sauvegarde rapide (1.34.1)** : grisée pendant une cinématique ou une réplique (la boucle du jeu arrêtée), à la demande du
  mainteneur. Permise dans une boutique qui attend.
- **Sortie de la salle du trône (1.34.1)** : cas codé en dur, niveau 1, case 273 (`olol_setGlobalVar`) : après l'empoisonnement de
  Richard, dos à la porte. Le drapeau des autres boutiques (`_needSceneRestore`) y manque.
- **Équerres (1.34.1)** : fines partout, celles de la boîte de texte des scènes.
- **Fiche de personnage ouverte (1.33)** : dans la Colonne, le moteur la dessine à part (`lolvrSheetService`) et le jeu continue sans
  limite (attaquer, sorts, objets) ; un pas, même bloqué par un monstre, ou un virage la ferme (1.34.1 : pour fuir). Dans les autres interfaces, comme en 1.32 : les monstres
  continuent, un pas ou un virage la referme.
- **Escaliers qui descendent (1.33)** : partout ceux des mines (6 marches, plafond de l'option B). Accord du mainteneur.
- **Boîte de texte des scènes (1.33)** : par défaut à la proportion du jeu (l'écran de 320 pixels sur la largeur de l'image).
- **Tenir B pour la magie : remis en 1.31**, à la demande du mainteneur (retiré en 1.28.2 quand le joystick l'a remplacé) : les deux marchent.
- **Réglages VR ouverts (1.31)** : rien des manettes ne va au jeu, joysticks compris. (De la 1.8.3 à la 1.30, ils marchaient encore ; le
  jeu gardait les gestes et les jouait à la fermeture.) L'interface s'efface dans tous les menus, en immersif.
- **Listes sur les étiquettes des manettes** : remplacées par une vraie liste déroulante dans « Modifier » (1.31).
- **Menus de l'app sur leur propre couche (1.30.2)** : le menu VR, sa fenêtre et la page des contrôles passent par une couche du casque
  (`renderSharpLayer`), comme l'écran du jeu. C'était la seule cause du flou : les redessiner sur les mêmes pixels (1.28.2) n'y changeait rien.
- **Escalier des mines (1.30.2)** : plafond en pente douce (option B sur image), le noir plus haut.
- **Colonne du sac au joystick droit (2 janvier 2027, à l'essai, à valider au casque)** : choisi par Daniel contre les poignées et un bouton à
  programmer (aucun n'est libre dans « Classique »). Seulement quand on vise le sac ouvert sur une colonne ; une par poussée, en boucle ;
  la poussée est au sac jusqu'au retour au centre (`bag_stick.h`). Risque connu : le pointeur qui traîne sur le sac en combat empêche de
  tourner. Huit points sous le sac disent la colonne montrée. Les profils ne changent pas. Voulu avant la sortie.
- **Tri du sac vertical (2 janvier 2027, billet 50, application d'essai)** : colonne par colonne, de haut en bas, depuis la barre rapide,
  parce que le sac à demi fermé montre une colonne à la fois (le tri par rangées, choisi la veille, est remplacé). Les objets de même image
  restent ensemble, dans une seule colonne s'ils sont six au plus ; un groupe plus court passe devant pour finir une colonne. Sac presque
  plein : un objet d'une autre sorte peut finir une colonne. Vu au banc, pas encore au casque.
- **Un test par bogue corrigé (2 janvier 2027)** : `scripts/dev/cas.sh`, un fichier par cas dans `scripts/dev/cas/`, sur de vraies
  sauvegardes gardées hors du dépôt. Chaque cas a été vu en échec sur la version d'avant la correction, puis réussi. À lancer avant
  chaque version de jeu. Il ne prouve ni le confort, ni la lisibilité, ni le ressenti.
- **Signaler un bug par un geste (1er janvier 2027, application d'essai seulement)** : deux poignées serrées une seconde, gâchettes et
  joysticks au repos, écrivent `rapports/paquet_DATE_HEURE.zip` (sauvegarde 998, deux yeux, image du jeu, journal de 30 s, commit). Un coup
  dans les mains : pris ; trois longs : raté. Compilé seulement avec `LOLVR_ESSAI=1` (toutes les branches sauf `main`). Ensuite, une étape
  à la fois après essai au casque : voix, journaux complets, sauvegardes de secours, petites images.
- **La voix après le geste (application d'essai seulement, accord de Daniel du 1er janvier 2027)** : `app/src/mic.cpp`, 20 s, mono, dans
  `voix.wav` du même paquet ; rien ne l'envoie. Le coup dans les mains part quand le micro écoute ; deux longs : pris, sans la voix ; trois
  longs : paquet raté. Un nouveau geste coupe la voix d'avant. `scripts/build.sh` refuse un mod publié qui demande le micro ou contient son
  code. Pas encore essayé au casque ; la transcription reste à choisir avec lui.
- **Sauvegarder ne finit plus les portes en mouvement dans la partie** : seulement dans le fichier (`saveGameStateIntern`). Essayé au
  casque le 1er janvier 2027 (essai 336) : la porte continue normalement ; recharger cette sauvegarde n'est pas essayé.
- **Essai 336 au casque** : 9 gestes, 9 paquets, 72 images par seconde, sauvegarde présente dès qu'une partie est ouverte. Les menus VR
  sortaient en noir dans les photos des yeux : corrigé ensuite, pas encore revu au casque. Le grand écran du jeu aussi (redessiné après coup). Reste :
  le journal ne dit pas qu'une porte ordinaire bouge (`porte` ne suit que les portes des scènes) : étape des journaux.
- **Deux canaux de publication (préversions d'essai, puis version stable) : juste avant l'annonce publique**, pas avant (30 décembre 2026).
  D'ici là, le rythme actuel : troisième chiffre par défaut, deuxième pour une nouveauté, premier jamais sans demander.
- **Lieux codés en dur (1.30.1)** : `placeFacing` dans `dungeon_view.cpp` donne la direction où le jeu montre l'image d'un lieu
  (niveau 2 case 328, niveau 3 cases 526, 688, 712 et 804), relevée au banc ; ses quatre murs sont pareils, rien d'autre ne la dit.
**Les astuces (1.9.0), 21 décembre 2026**

- Montrées à tout le monde, une seule fois par installation ; un réglage « Revoir les astuces » les remet.
- Une note à la fois, la suivante attend. Elle disparaît quand le geste est fait, pas après un délai.
- On peut la fermer en la visant avec la gâchette. Même endroit que la note de l'engrenage.
- Elles attendent pendant les scènes, les dialogues et les menus.
- Jamais un mot sur un élément absent de l'écran dans le mode en cours.
- Astuce du ZZZ : dès que la barre de vie de quelqu'un est au jaune (sous la moitié), 2 s après le dernier coup, même si un monstre rôde (1.15.1).
- Ajoutées en 1.11 : menu ouvert la première fois, première porte à bouton, carte ouverte, première forêt, personnage à
  terre, coup dans le dos ; « Tu n'es pas seul » dès l'arrivée de Timothy. Une note sur ce qu'on a devant soi passe avant
  les générales.
- Déclencheurs : entrée dans le donjon (disquette), premier combat (A, poignées), premier sort (B, X), première
  potion (Y), groupe fatigué (ZZZ), atlas, inventaire plein, fenêtres (barrette, coin), vue classique ou mixte (L3).
- Rien ne change dans les sauvegardes, les profils de boutons ni les gestes.
- Précisé en les faisant (à confirmer en jouant) : « Revoir les astuces » est un bouton de la page des contrôles ;
  L3 garde son rappel d'avant, que ce bouton remet aussi ; « inventaire plein » = la rangée visible est pleine (dans
  l'interface en fenêtres) ; un combat commence au premier coup donné ou reçu, pour ne jamais dire d'attaquer un ami ;
  la potion = tout objet en main qui s'utilise. La règle est dans `app/src/tips.cpp`.

**Liste du 22 décembre 2026 (27 points)**

- Lieux : dans le jeu, la voix du manoir part en arrivant sur sa case ; à l'auberge, à un clic. Les deux sont
  automatiques ; on entre ensuite d'un clic ou d'un pas. Seulement aux niveaux 2 et 3 (à Yvel, le pas entre déjà).
- La cloche de Buck fait entrer : c'est le jeu d'origine, on le garde.
- Un trou vide dans un arbre : le jeu ne répond rien ; le mod affiche « il n'y a rien ».
- Trois notes figent le jeu : attaque, coup dans le dos, personnage tombé.
- « Nouvelle partie comme à l'installation » : astuces et réglages VR remis à zéro, sauvegardes intactes.

**Liste du 23 décembre 2026 (19 points)**

- Notes : vue une fois, une note ne revient pas ; seule celle qui parle de placer les fenêtres attend un clic. Un seul
  rappel « changer de vue ».
- Menus : immersif et vue Fenêtres (classique ou mixte), au bras ; grand écran, dans l'écran ; PC 486, dans le moniteur.
- Première installation : grand écran classique, la fenêtre du choix (mode, langue, notes) devant l'écran.
- Scènes : image à 2,5 m, un peu plus petite. Textes : voir le 24 décembre.
- Réalité mixte : pas de mains 3D, pas de cadre doré.

**Textes du jeu (24 décembre 2026) : comme avant la 1.12**

- La ligne de messages est toujours visible au-dessus des portraits ; la boîte d'une conversation descend sur eux, comme
  dans le jeu de 1993. Immersif et vue fenêtres.
- Essayé puis retiré (1.12 à 1.14) : une fenêtre à part, au-dessus du sac ou sous l'image. Le portrait de celui qui parle
  y était en double, sa taille changeait d'une scène à l'autre, et elle restait vide un instant. Ne pas y revenir.
- Vue Fenêtres (classique, mixte) : pendant une scène, le bloc ne bouge pas. En immersif, voir plus haut.

**Les vues du mode immersif (29 décembre 2026)**

- Depuis la 1.28.0, **Colonne** (d'origine) ou **Regroupée**, à la demande du mainteneur : certains joueurs n'aimeront pas la
  colonne. De la 1.27.1 à la 1.27.3, la Colonne seule. Le code des autres dort (interfaces 1 à 3) ; le bloc
  regroupé sert encore à la vue Fenêtres, en classique et en réalité mixte.
- 1.28.0 : la Colonne se cache quand le jeu retire les commandes (`controlMode`), ou quand quelqu'un parle dans le donjon sans
  image de scène. Une boutique, la dame de la marina : le jeu laisse les commandes, elle reste (il faut le sac pour donner).
- 1.28.0 : elle s'efface devant le bouton d'une porte (`doorButton`, dit par le moteur), jamais devant un bouton secret : ce
  serait le révéler.
- « Grouped-fade », retirée après essai dans le casque (29 décembre 2026) : elle ne marche pas. Elle voulait corriger un bloc
  posé dans le chemin du regard ; la Colonne, sur le côté, règle la cause.
- « Regroupée », « Classique » et « Fenêtres », retirées : la Colonne, dont le sac et le livre se décollent, les remplace.
- Pendant une scène, la Colonne se pose à côté de l'image, d'un coup, puis reprend sa place. (En novembre, l'interface qui
  bougeait à chaque scène avait été retirée ; à juger dans le casque.)

**Règle des notes (23 décembre 2026)**

- Sur le jeu : une note seulement si le manuel le dit. S'il n'en parle pas, au joueur de le découvrir.
- Sur le mod : les notes propres à la VR restent (fenêtres, disquette, poignées, confort, sac, éclair rouge).

**Autres**

- Boutons (1.10.0) : le bouton menu ouvre le menu du jeu ; celui de ScummVM reste une sortie de secours (tenu 2 s). L3
  ouvre la carte en immersif. Le niveau de sort est retenu par personnage. Recentrer est toujours possible.
- Aide et livres (22 décembre 2026, après l'annonce) : bouton « ? » au poignet avec réglage Oui / Non ; après un combat,
  une fois tous les monstres vaincus et aucun à proximité, une fenêtre propose la nouvelle page du bestiaire.
- Avis de projet de fan (22 décembre 2026) : un seul texte par langue, le même dans les README, le wiki et les
  releases. On écrit « aucun fichier du jeu », pas « aucun code ni image » (`kyra.dat` de ScummVM contient de petites
  tables tirées des jeux). C'est de la clarté, pas une protection juridique. On ne contacte pas Electronic Arts.
- Leviers de côté : on ne change rien. Bezel Cup : on garde le mystère.
- Trois notes arrêtent le jeu : « Aux armes ! » (1.9.2), le coup dans le dos et le personnage à terre (1.11).
- « Tout recommencer à neuf » (réglages VR, 1.10.2) remplace « Rejouer la première fois » ; il reste dans le menu.
- Les sauvegardes se trient par la date de leur fichier : celle qu'elles contenaient était fausse avant la 1.10.2.
- Un rapport de bug raconte le moment où l'on clique l'engrenage, pas celui où l'on enregistre (1.9.1).
- Page des contrôles ouverte : les boutons allument leur ligne sans agir dans le jeu, sauf Recentrer ; les joysticks
  marchent toujours (1.8.3).
- Lyle : sa prison reste 1,5 s de plus à l'écran. Lyle seulement, pas les autres rencontres (1.8.2).
- Les bogues de ScummVM (patch 0003) se signalent par le mainteneur, dans ses mots, sur bugs.scummvm.org.
- Un jeu par dépôt : Eye of the Beholder aura le sien.

## Bogues ouverts

- Les bogues vivent maintenant dans la feuille des billets du mainteneur (« À vérifier dans le casque », claude.ai), numérotés.

| Bogue | État | Ce qu'il manque |
|---|---|---|
| Mauvaise sauvegarde jointe à un rapport | Ne peut plus arriver depuis la 1.6.0, cause jamais trouvée | Rien |

Fermés le 29 décembre 2026, constaté par le mainteneur dans le casque : la ligne mince à la place de Lyle, les portes du
château. Jamais reproduits sur PC : on ne sait pas quelle version les a réglés.
Le 30 décembre 2026 : la sortie du manoir de Roland, cochée par lui dans la liste (rapport de la 1.28.0).

## À vérifier dans le casque

La feuille des billets du mainteneur (« À vérifier dans le casque », claude.ai) remplace la liste de contrôle du casque, retirée en
1.31 : un numéro par billet, un statut (À corriger, À valider, OK, Pas pu essayer), sa note. Un rapport de bogue porte le numéro.

## Ce que la surveillance mémoire a couvert

Le 21 décembre 2026, avec `scripts/dev/build_asan.sh` et le geste `visite` du banc : les 29 niveaux, 5 à 12 cases chacun,
trois sorts lancés, deux combats. Deux lectures hors limites trouvées et corrigées (1.8.2). Ce n'est **pas** une partie
complète : l'histoire, les longues séances et le casque lui-même restent à vérifier en jouant.

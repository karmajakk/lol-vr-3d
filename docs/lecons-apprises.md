# Lands of Lore VR 3D — leçons apprises et principes pour la suite

20 décembre 2026 · copie de travail dans le dépôt (`docs/lecons-apprises.md`) ; le mettre à jour ici, dans le même commit que la leçon qu'il décrit.

## À qui sert ce document

Ce document est écrit pour les **futures sessions de Claude** qui reprendront le mod Lands of Lore VR 3D (dépôt [karmajakk/lol-vr-3d](https://github.com/karmajakk/lol-vr-3d)) ou qui en démarreront un autre sur le même modèle, à commencer par Eye of the Beholder. Il condense un mois de travail (novembre–décembre 2026, de la 0.1 à la 1.5.4) : ce qui a marché, ce qui a coûté cher, et les règles à suivre dès le premier jour.

À lire en entier au début d’une session, avant de toucher au code. Les sections « Principes directeurs » et « Do’s and don’ts » sont les plus courtes à relire ensuite. Les règles du mainteneur (section « Travailler avec le mainteneur ») priment sur tout le reste.

## Le projet en bref

Un mod VR autonome pour Meta Quest 3 qui fait jouer Lands of Lore: The Throne of Chaos (1993) : ScummVM (moteur Kyra) compilé en cœur libretro et patché, piloté par une application OpenXR en C++, avec un donjon reconstruit en vraie 3D à partir des dessins du jeu. Projet de fan, non commercial, sans aucun fichier du jeu dans le dépôt.

| Étape | Versions | Ce qui s’est joué |
| --- | --- | --- |
| Écran virtuel (dépôt lol-vr, archivé) | 0.1 à 0.12 | Le jeu sur un écran flottant dans une bibliothèque médiévale |
| Donjon 3D | 0.1 à 0.57 | Murs, portes, monstres, objets, clics dans le donjon, confort |
| Lieux, scènes, interface au bras | 0.58 à 0.99 | Lieux en cinéma, menus au poignet, son 3D, rangement du code (0.87) et signaux du moteur (0.88) |
| Corrections du casque | 1.0 à 1.5 | Retours par lots de 15 à 30 points, testés au casque |
| Fiabilité | 1.5.1 à 1.5.4 | Plantage de Lyle trouvé avec ASan, audits, nouvelle clé de signature |

En chiffres au 20 décembre 2026 : 122 versions, environ 22 800 lignes dans l’application (`app/src`), un patch moteur de 3 900 lignes en quatre fichiers, six bancs d’essai PC, une compilation GitHub de 5 minutes.

Architecture, en une phrase par pièce :

- `patches/` : 0001 pointeur VR, 0002 état du jeu pour l’application, 0003 vrais bugs de ScummVM (gardés à part ; à signaler sur bugs.scummvm.org, pas à soumettre comme code : ScummVM refuse le code écrit par une IA), 0004 tout le reste (niveau, dessins des murs, son 3D, menus).
- `app/src` : un fichier par thème (rendu, scène, donjon, interface, entrées, placement, son, plateforme Meta isolée dans `xr_meta.cpp`).
- `app/test` : les bancs PC, dont `scene_test` (interface, images comparées à l’octet) et `e2e_test` (le vrai jeu, à partir d’une sauvegarde).
- `scripts/build.sh` et `.github/workflows/build.yml` : la compilation, la signature et la publication.

## Principes directeurs

Dix principes, tirés de ce qui a fait réussir ou échouer le projet.

1. **Le casque est le juge final, le banc est le juge quotidien.** Tout se vérifie d’abord sur le banc PC (images comparées à l’octet), puis le mainteneur valide au casque. Ce qui ne se reproduit pas au banc est dit comme tel, jamais présenté comme réglé.
2. **Demander avant de construire.** Le mainteneur veut une analyse, des questions sur les points flous, puis seulement l’action. Rien ne part en production tant qu’une précision manque.
3. **Le moteur dit, l’application montre.** Ce que le jeu sait (case, direction, menu ouvert, cases des personnages, voix) doit venir du moteur par un signal explicite plutôt que d’être deviné dans l’image. Exception : quand on découpe l’image affichée, regarder cette image reste plus sûr que l’état du moteur, qui peut avoir une image d’avance.
4. **Fidèle au jeu d’origine.** On reproduit ce que le jeu fait ; quand un comportement surprend (la boussole qui tournait), on vérifie dans une partie enregistrée (YouTube) avant de le garder.
5. **Un rangement ne change rien dans le casque.** Le prouver : mêmes images à l’octet près avant et après, sur tout le banc.
6. **Le code de l’auteur se fait relire par quelqu’un d’autre.** Audits externes (Muse) aux grandes étapes, avec une réponse point par point ; un relecteur qui n’a pas pris les décisions voit ce que l’auteur ne voit plus.
7. **La documentation fait partie du code.** Un changement de comportement visible (boutons, menus) met à jour README et wiki dans les trois langues, et un test vérifie si possible que la doc dit vrai.
8. **Rien de téléchargé sans être figé et vérifié.** Versions et commits épinglés, empreintes SHA-256, clé de signature privée, droits d’écriture seulement à l’étape qui publie.
9. **Échouer avec un message, pas en silence.** Fichier abîmé, structure décalée, shader raté : on le dit à l’écran ou dans le journal, on ne ferme pas l’application sans un mot.
10. **Petites versions, souvent, avec un journal clair.** Une version par lot de retours, un CHANGELOG lisible par un non-programmeur, et un billet numéroté par point à vérifier.

## Ce qui a bien fonctionné

Ce qui a le plus fait avancer le projet, et qu’il faut refaire dès le départ du suivant.

- **Le banc d’essai PC.** `e2e_test` fait tourner le vrai jeu à partir d’une sauvegarde du casque (`E2E_SAVE=…`), avec des actions écrites (`key`, `click`, `goto`, `film`, `mort`, `dungeon`). `scene_test` dessine l’interface sans jeu et fait environ 140 vérifications. Presque tout s’est réglé là, sans aller-retour au casque.
- **Les comparaisons à l’octet près.** Une référence d’images capturée avant un rangement, comparée après : c’est ce qui a permis de découper ui.cpp, dungeon\_data.cpp et la grosse fonction de 1 900 lignes sans rien casser.
- **Les retours du mainteneur par lots numérotés.** Des messages de 15 à 30 points, avec captures, vidéos et rapports zip du casque. Chaque point devient un billet numéroté dans la feuille partagée, que le mainteneur valide lui-même.
- **Les rapports intégrés à l’application.** Rapport de bug zip depuis le casque (sauvegarde, image, état), journal de plantage décodé dans la compilation GitHub. C’est ce rapport qui a mené au plantage de Lyle.
- **AddressSanitizer.** Un plantage introuvable depuis la 1.1 (lire un parchemin dans les mines, tourner vers Lyle) trouvé au premier scénario : notre code écrivait au-delà d’une table de 80 cases. `scripts/dev/build_asan.sh` le refait en une commande.
- **Les signaux du moteur.** Depuis la 0.88, le moteur publie ce que montre sa vue, la case, les menus, le rectangle de la boîte : beaucoup de détections fragiles par l’image ont disparu.
- **La compilation GitHub comme garde.** Les tests d’interface bloquent une publication défectueuse ; la publication est un job séparé, seul à avoir la clé et le droit d’écrire.
- **Les audits externes.** L’audit de Muse du 20 décembre a trouvé trois problèmes critiques que l’auteur ne voyait plus.

## Les petits outils et réflexes qui comptent

Ce sont les détails qui ont fait gagner le plus de temps au quotidien. Les remettre en place dès la première version du prochain projet.

### Les retours venus du casque

- **La liste de contrôle dans le casque (retirée en 1.31, remplacée par la feuille des billets ; gardé ici pour mémoire, à ne pas refaire).** Une case par point corrigé, avec un identifiant stable (`tour3`, `lyle1`), la version, l’endroit et le résultat attendu. Le mainteneur la coche en jouant et l’exporte (`liste.txt`). À chaque version : retirer les cases cochées, ajouter les nouvelles, garder celles qui restent à vérifier. (Remplacée en 1.31 par une feuille de billets numérotés, avec statut et note, lue directement par Claude : plus simple à remplir hors du casque, et rien à recopier.)
- **Le rapport de bug depuis le casque.** Un zip fait sur place : la sauvegarde du moment (`lol.998`), une capture, l’état du jeu (niveau, case, direction) et un titre tapé au clavier virtuel (`sortie-roland9`). La sauvegarde du zip se rejoue au banc telle quelle (`E2E_SAVE=…`) : on reproduit exactement là où il était.
- **Le journal de plantage.** `plantage.txt` contient la pile d’appels (bibliothèque + décalage) et le contexte de la dernière image. Les symboles de débogage sont gardés 90 jours sur GitHub. Comme Claude ne peut pas télécharger les artefacts, la pile se décode dans le journal de la compilation (`scripts/dev/pile.txt`).
- **Les sauvegardes du mainteneur, rangées par endroit.** Auberge (Timothy), marina, sortie du manoir, Lyle, forêt de la Tour blanche : une bibliothèque de points de départ pour le banc. Les garder hors du dépôt, mais les redemander au début d’une nouvelle conversation.
- **Une case de contrôle aussi pour ce qui ne se reproduit pas** (`plantage1`) : elle reste tant que le mainteneur n’a pas confirmé.

### Images et vidéos

- **Une vidéo se lit en images, pas en entier.** `ffmpeg -vf "fps=6,scale=320:-1,tile=6x6"` donne une planche de 36 vignettes ; on repère l’image qui pose problème, puis on l’extrait en grand (`-ss` avant `-i`).
- **Plusieurs captures envoyées d’un coup : une planche contact d’abord**, avec les noms de fichiers, puis on ouvre seulement celle qui compte.
- **Recadrer et agrandir** la zone en cause (pixels nets, `resize` sans lissage) avant de juger un détail de quelques pixels.
- **Avant/après côte à côte** dans une seule image, pour soi et pour le mainteneur.
- **Les défauts d’une seule image** (une fenêtre devant soi pendant une image, deux menus mêlés) se voient au banc avec `film S NOM`, qui garde chaque nouvelle image avec sa luminosité et l’état de la scène.

### Le banc, en pratique

- `goto NIVEAU CASE DIR` téléporte le groupe ; `LOLVR_CAM=x,y,z,lacet,tangage` place la caméra où l’on veut ; `escaliers`, `dungeon`, `mort`, `etat` disent ce que le moteur voit.
- `LOLVR_SHOT_GAME=<image>` fait dessiner l’interface de `scene_test` sur une vraie image du jeu ; un drapeau d’environnement par situation rare (menu seul, défaite) vaut mieux qu’une partie entière.
- Lancer deux fois la même chose pour savoir ce qui varie d’un passage à l’autre (un portrait qui cligne) avant de conclure à une régression.
- Modifier un fichier par script avec un remplacement exact qui vérifie qu’il n’existe qu’une fois (`assert s.count(a) == 1`) : un remplacement raté s’arrête au lieu d’abîmer le fichier.
- Copier un fichier dans `/tmp` avant un essai risqué ; pour défaire, restaurer cette copie.
- Retirer tout code de débogage temporaire avant le commit, et le vérifier dans le diff du patch.

### L’environnement de Claude

- Chaque conversation repart d’un espace de travail vide : le jeu (zip de 370 Mo), les sauvegardes et le moteur compilé sont à redemander ou à refaire (environ 20 minutes de compilation).
- Le contexte d’une longue conversation est résumé et perd des détails : ce qui doit durer va dans le dépôt (scripts, README des outils, ce document).
- Claude ne peut ni pousser un tag, ni créer une release ou un secret par l’API, ni télécharger un artefact. Tout ce qu’il doit lire passe par le journal de la compilation ; tout secret est collé par le mainteneur, avec des fichiers séparés (pas dans un zip) et des étapes écrites.
- Les pannes passagères de GitHub (429, coupures) se règlent en relançant le run ; ce n’est pas le code.
- Une commande destructive peut être bloquée par une vérification de sécurité : ne pas la contourner, comprendre pourquoi.

### Conception VR

- Le joueur remarque un défaut d’une seule image : passer chaque transition (menus, scènes, chargements) au banc image par image.
- Quand une valeur dépend du goût (angle, distance, taille), la rendre réglable dans le menu VR et la sauvegarder, plutôt que de deviner : c’est ce qui a réglé les fenêtres du poignet.
- Pas de fondu ni de bande noire autour des fenêtres VR : des changements instantanés, des bords nets.
- Avant de « corriger » un comportement étrange, vérifier dans une vidéo du jeu original s’il est d’origine.

## Ce qui a mal tourné, et pourquoi

Le coût le plus lourd est venu de problèmes connus mais laissés de côté, et de décisions de départ jamais remises en question. Les incidents, du plus récent au plus ancien :

| Version | Incident | Cause | Leçon |
| --- | --- | --- | --- |
| 1.5.3 | L’audit externe trouve 3 problèmes critiques : clé de signature publique, chargeur OpenXR « dernière version », publication qui peut rester sans APK | Signalés dès un audit du 9 décembre, jamais traités ; l’audit interne ne regardait que la propreté et la performance | Suivre chaque audit jusqu’au bout, avec une réponse point par point. Un audit maison doit aussi couvrir la sécurité et les pannes |
| 1.5.3 | README et wiki décrivent de mauvais boutons depuis la 0.81 | Boutons changés sans toucher la documentation, aucun test sur la doc | Doc mise à jour dans le même commit que le comportement, et un test qui la vérifie |
| 1.5.1 | Plantage en lisant un parchemin dans les mines, puis devant Lyle, depuis la 1.1 | Notre patch cherchait un type de mur libre jusqu’à 255 et écrivait au-delà de la table de la carte du jeu (80 cases) ; le plantage arrivait bien plus tard, ailleurs | Connaître la taille de chaque tableau du moteur qu’on touche. Passer AddressSanitizer dès qu’un plantage ne se reproduit pas |
| 1.5 | Une commande `git checkout` sur ui.cpp aurait effacé tout le travail de la version | Vouloir annuler un seul essai avec une commande qui annule tout le fichier | Jamais `git checkout` ni `reset` sur un fichier modifié : copie dans /tmp avant un essai, annulation à la main |
| 1.5 | Le menu du jeu et le menu VR se mêlent un quart de seconde | Le « pont » de 0,25 s ajouté en 1.4 pour un autre cas s’appliquait aussi à ce passage | Chaque mécanisme temporisé liste les cas où il ne doit pas jouer |
| 1.4 | Les fenêtres du poignet penchées dans le mauvais sens | « Anti-horaire » interprété sans confirmer le point de vue | Pour un sens ou un angle, confirmer avec une image, ou rendre le réglage accessible au joueur (fait en 1.5) |
| 1.4 | L’escalier de la Tour blanche a perdu trop de texture | Correctif plus large que le problème (un aplat noir) | Corriger le minimum, montrer un avant/après au banc |
| 1.4.1 | L’aiguille de la boussole tourne après le chargement d’une partie | Bug de ScummVM : direction lue non signée (-1 devient 65535) | Vérifier dans une partie enregistrée si un comportement est d’origine. Un vrai bug de ScummVM va dans le patch 0003 |
| 0.x | Pousser un tag déconnecte la session ; créer une référence ou une release par l’API est refusé (403) | Limites de l’environnement de Claude | Publier en changeant `VERSION` sur main, jamais par tag, et ne pas chercher à contourner |
| Toutes | 18 % de l’utilisation hebdomadaire pour trois versions ; contexte résumé en plein chantier | Conversation très longue relue à chaque message | Un gros chantier dans une conversation neuve quand c’est possible ; garder les outils du banc dans le dépôt, pas dans /tmp |

## Travailler avec le mainteneur

Le mainteneur (karmajakk) n’a aucune compétence en programmation, écrit en français (Québec) et teste tout lui-même dans un Quest 3 avec SideQuest. Ses règles sont non négociables :

- **Analyser, demander, attendre, puis agir.** Poser les questions sur les points flous avant de partir, et ne jamais publier tant qu’une précision manque. Quand il dit « fais tout », le travail part, mais la publication se confirme quand elle a une conséquence pour lui (réinstallation, sauvegardes).
- **Expliquer simplement, en français.** Pas de jargon sans traduction ; dire ce qui change dans le casque, pas dans le code.
- **Jamais de fichiers du jeu** dans le dépôt ni dans une version ; projet non commercial ; mentions légales gardées ; crédits à ScummVM seulement.
- **Chaque commit** a le mainteneur (karmajakk) pour auteur et finit par `Assisted-by: Claude (Anthropic)`. Claude n’est ni auteur ni co-auteur : pas de `Co-Authored-By` ni de `Claude-Session` (décision du 2 janvier 2027 ; les anciens commits restent tels quels).
- **Dire ce qui n’est pas vérifié.** Un point non reproduit au banc est annoncé « à vérifier au casque » ; une erreur ou une commande bloquée est racontée franchement.

Ce qui marche avec lui : des réponses courtes qui disent ce qui est fait et ce qui reste à vérifier ; des questions à choix avec une option recommandée ; un billet par point corrigé ; des estimations honnêtes du coût en utilisation avant un gros chantier. Il juge au casque des détails fins (angle de 15°, une image de trop, la teinte du sang) : ses mots sont précis, il faut les prendre au pied de la lettre et confirmer ceux qui ont deux lectures (« anti-horaire » vu d’où ?).

### La façon de travailler depuis janvier 2027

1. **Une application d’essai séparée**, à côté du mod installé. Elle ne touche ni au mod ni à ses sauvegardes, et seule elle peut demander le micro.
2. **Un bug se signale en jouant** : un geste, et l’application écrit un paquet dans le casque. Rien n’est envoyé.
3. **Chaque correction a sa preuve**, quand le banc peut la voir : la même sauvegarde avant et après, puis un test (`scripts/dev/cas.sh`) qui doit échouer sur l’ancienne version et réussir sur la nouvelle. Sinon, on le dit.
4. **Une fiche dans le casque montre un billet à la fois** : quoi faire, quoi voir.
5. **Le mainteneur a le dernier mot, dans le casque.** Un test automatique ne remplace jamais sa validation ; confort, lisibilité et ressenti restent « à valider au casque ». Rien n’est publié sans son accord.

## Règles techniques

### Le moteur (ScummVM, patches/)

- Modifier l’arbre `$SCUMMVM`, puis `scripts/dev/regen_patch.sh` pour régénérer `0004` ; un vrai bug de ScummVM va à la main dans `0003`.
- Pas de `fprintf` ni de `getenv` dans le moteur ; `warning()` seulement pour un débogage temporaire, retiré avant le commit.
- Avant d’indexer un tableau du moteur, vérifier sa taille réelle (la table de la carte de LoL fait 80 cases, les autres 256).
- Toute donnée partagée avec l’application passe par `LolvrLevelData` ou `LolvrGameState`, champs ajoutés à la fin des deux côtés ; `retro_lolvr_struct_size` détecte un oubli.
- Les cas codés en dur (Scotia, Paulson, Lyle, le gouffre) sont commentés avec le niveau, la case et la raison ; en tenir la liste.

### L’application (app/src)

- Un fichier par thème ; un fichier qui dépasse \~1 500 lignes se découpe, en prouvant au banc que rien ne change.
- Conventions du donjon : case = x + y × 32, directions 0 N, 1 E, 2 S, 3 O ; vue du jeu x 112..288, y 0..120 sur 320 × 200.
- Tout ce qui est propre à Meta reste dans `xr_meta.cpp`.
- Commentaires en français, avec la version entre parenthèses quand ils expliquent un correctif : « (1.5.4) … ».

### Le banc d’essai

- Environnement : `SCUMMVM`, `LOLVR_DEV`, puis `build_core.sh --kyra` et `build_tests.sh`.
- `scene_test <dossier> uitest` doit afficher « TOUT EST BON » avant tout commit.
- Avant un rangement, capturer une référence (images de `scene_test` et de quelques parties `e2e_test`), puis comparer à l’octet. Attention : un portrait qui cligne dans l’image du jeu varie d’un passage à l’autre.
- Dans `e2e_test`, `wait` compte en secondes.
- Plantage non reproductible : `build_asan.sh`, puis rejouer les scénarios autour.

### La publication

1. Branche, commit, push : la compilation de la branche doit être verte (relancer en cas de panne passagère de GitHub).
2. Lire les avertissements du journal : il ne doit en rester aucun dans le code de l’application.
3. `CHANGELOG.md` (section `## [X.Y.Z]` lisible par un non-programmeur), puis `VERSION`, fusion rapide dans `main`, push.
4. Le job `publish` signe avec la clé privée (secrets `LOLVR_KEYSTORE_B64` et `LOLVR_KEYSTORE_PASS`) et crée la release ; vérifier l’empreinte du certificat (`e216b742…`) dans son journal.
5. Jamais de tag poussé à la main, jamais d’écriture de référence par l’API.

## Do’s and don’ts

| À faire | À ne pas faire |
| --- | --- |
| Poser ses questions avant de construire, avec une option recommandée | Publier alors qu’une précision manque |
| Analyser la demande d’abord ; dès qu’un point est flou, trop vague ou imprécis, demander au mainteneur avant de partir | Deviner, construire, puis refaire : du temps et des jetons dépensés pour rien |
| Découper une demande massive en plusieurs versions publiées : un lot par version, chacun vérifié au banc puis testé au casque | Tout livrer d’un bloc : plus de risques, des retours difficiles à attribuer, un contexte qui sature |
| Vérifier au banc, puis dire clairement ce qui reste à vérifier au casque | Annoncer « corrigé » ce qu’on n’a pas pu reproduire |
| Demander au moteur ce qu’il sait (signal explicite) | Deviner dans l’image ce que le moteur pourrait dire, sauf pour découper l’image affichée |
| Connaître la taille des tables du moteur avant d’y écrire | Parcourir 0..255 sur une table dont on ignore la taille |
| Lancer AddressSanitizer quand un plantage ne se reproduit pas | Chercher à l’aveugle, ou corriger au hasard |
| Copier un fichier dans /tmp avant un essai risqué | `git checkout` ou `reset` sur un fichier modifié |
| Comparer les images à l’octet avant et après un rangement | Ranger et « supposer » que rien n’a changé |
| Mettre à jour README et wiki (3 langues) dans le même commit que le comportement | Laisser la doc dériver (les boutons, de la 0.81 à la 1.5.3) |
| Corriger le minimum, montrer un avant/après | Un correctif plus large que le problème (l’escalier de la 1.4) |
| Donner une sortie à chaque mécanisme temporisé (pont de menu, délais) | Un délai qui s’applique partout « par sécurité » |
| Confirmer un sens, un angle, une couleur avec une image ou un réglage | Interpréter « anti-horaire » sans savoir vu d’où |
| Épingler et vérifier tout ce qui est téléchargé (commit, SHA-256) | Prendre « la dernière version » à chaque compilation |
| Garder la clé et l’écriture pour l’étape qui publie | Exposer secrets ou jeton en écriture au code tiers qu’on compile |
| Faire auditer par un regard externe aux grandes étapes, et répondre point par point | Laisser un constat critique attendre onze jours |
| Garder les outils du banc dans le dépôt | Laisser un script utile dans /tmp, perdu à la prochaine session |
| Un message à l’écran ou au journal quand quelque chose échoue | Fermer l’application sans un mot |
| Des commentaires qui disent pourquoi, avec la version | Des fichiers de 4 000 lignes ou des fonctions de 1 900 |

## Repartir du bon pied

Le prochain projet prévu est Eye of the Beholder, dans son propre dépôt, créé à partir d’une copie de lol-vr-3d (décision du 20 décembre 2026 : un jeu par dépôt, pour le nom, les versions, le nom de paquet et les retours). Dans ScummVM, Eye of the Beholder passe lui aussi par le moteur Kyra et sa partie commune aux jeux de rôle (`kyra_rpg`, `text_rpg`), ce qui permet d’en réutiliser une partie, à vérifier avant de s’y fier. Ce qu’il faut mettre en place avant d’écrire la première fonctionnalité :

- [ ] Lire le CLAUDE.md du dépôt (les principes directeurs rédigés par Muse), ce document, le README, `scripts/dev/README.md` et la mémoire du projet ; demander au mainteneur ses priorités et ce qu’il attend de la première version.
- [ ] Créer le nouveau dépôt à partir d’une copie de lol-vr-3d : son propre nom de paquet, son CHANGELOG qui repart de 0.1, sa clé (la même ou une nouvelle, au choix du mainteneur) ; y recopier le CLAUDE.md (sections 1 à 3) et retirer ce qui est propre à Lands of Lore ; un patch moteur séparé par jeu.
- [ ] Monter le banc avant tout le reste : `e2e_test` qui charge une sauvegarde du nouveau jeu, `scene_test` pour son interface, une référence d’images.
- [ ] Définir dès le départ les structures partagées moteur ↔ application, avec leur contrôle de taille, plutôt que de les faire grossir au fil des versions.
- [ ] Lister les tables du moteur que le patch touche, avec leur taille ; compiler une fois avec AddressSanitizer dès que le donjon s’affiche.
- [ ] Garder la même chaîne de publication : versions épinglées, job de publication séparé, clé privée (la même, ou une nouvelle si c’est une autre app), tests en CI.
- [ ] Documentation des contrôles et feuille des billets dès la première version, en trois langues, vérifiées par un test.
- [ ] Prévoir un audit externe à la première version jouable, puis à chaque grande étape, avec une réponse point par point.
- [ ] Ouvrir le projet dans une conversation neuve, et y revenir pour chaque gros chantier, pour ménager l’utilisation et le contexte.

* [ ] Dès la première version au casque : la feuille des billets, le rapport de bug zip (sauvegarde + capture + état), le journal de plantage décodé dans la compilation, et une bibliothèque des sauvegardes du mainteneur par endroit.

Pour Lands of Lore lui-même, avant de le dire terminé : la Tour blanche et la fin du jeu au casque, la liste des cas codés en dur dans `Development.md`, le signalement des deux bogues du patch 0003 sur bugs.scummvm.org, par le mainteneur, dans ses mots, et un dernier audit externe.

// lol-vr-3d — mode développeur : voir devtools.h.
#include "devtools.h"

#include <cstdio>
#include <cstring>

namespace lolvr {

// Les points qui restent à vérifier (mis à jour à chaque version). Une ligne par point :
// identifiant | région | point | ce que tu devrais voir.
static const char *const kChecklist = R"(controles1272a|Interface|1.27.2 : Réglages VR → Manettes et boutons, page 1 puis « Page 2 »|Tout se lit sans s'approcher ; aucune ligne plus petite que les autres
controles1272b|Interface|1.27.2 : la page 1 ouverte, enfoncer le joystick gauche|La page 2 arrive, sa ligne s'allume ; la gâchette et les joysticks ne tournent pas la page
controles1272c|Interface|1.27.2 : les étiquettes des manettes|L'action seule, au long ; on voit quel bouton grâce au fil
colonne1271a|Interface|1.27.1 : ouvrir le sac, puis tout le sac|Les boutons sont sous les cases, sur un socle de pierre ; rien ne dépasse
colonne1271b|Interface|1.27.1 : décoller le sac, l'agrandir par un coin, le recoller ; pareil pour le livre|L'équerre paraît au coin ; recollé, il reprend sa taille
texte1271a|Textes|1.27.1 : foncer dans une porte fermée ou cliquer la bourse, gâchette tenue sur le texte, le déplacer|Il suit le doigt et reste tant que tu tiens ; le texte suivant paraît là
texte1271b|Textes|1.27.1 : le même texte, par un coin|Il grandit et rapetisse
texte1271c|Textes|1.27.1 : un clic bref à travers le texte|Il agit sur le donjon derrière
scene1271|Scènes|1.27.1 : l'auberge, puis une boutique, sac ouvert|La Colonne est à côté de l'image, sans la couvrir ; après, elle est où tu l'avais
auberge1271|Lieux|1.27.1 : face à l'auberge, deux quarts de tour, puis deux autres|Son image d'un coup, jamais le mur de forêt
marina1271|Lieux|1.27.1 : la même chose à la marina|Pas de noir en se détournant, pas de forêt en revenant
plume1271|Menus|1.27.1 : la plume tenue une seconde|La sauvegarde rapide se recharge
astuces1271|Astuces|1.27.1 : Manettes et boutons → Astuces|Trois pages à lire ; rien ne revient en jeu
manettes1271|Interface|1.27.1 : Réglages VR → Manettes et boutons|La page devant toi ; les manettes à l'endroit, habillées, avec leurs étiquettes ; un bouton enfoncé s'allume
manettes1270a|Interface|1.27 : Réglages VR → Manettes et boutons|Tes vraies manettes de chaque côté de la page, la gauche à gauche, les boutons visibles ; elles pivotent doucement
manettes1270b|Interface|1.27 : fermer la page, la rouvrir, au bras puis au grand écran|Les manettes suivent la page, à sa taille, et disparaissent avec elle
colonne1260a|Interface|1.26 (Colonne) : gâchette tenue sur le sac ouvert, le tirer, le lâcher|Il se décolle avec une petite vibration et reste là ; les personnages ne bougent pas ; ses boutons le suivent
colonne1260b|Interface|1.26 (Colonne) : rapporter le sac près de sa place|Il se recolle à la pierre, une vibration
colonne1260c|Interface|1.26 (Colonne) : la même chose avec le livre de sorts|Il se décolle et se recolle ; la pierre se referme et se rouvre
colonne1260d|Interface|1.26 (Colonne) : sac décollé, passer d'une rangée à tout le sac, l'agrandir par un coin, le fermer et le rouvrir|La barre rapide ne bouge pas ; il garde sa place et sa taille
colonne1260e|Interface|1.26 (Colonne) : tout placer, quitter, relancer|La colonne, le sac et le livre sont où tu les as laissés
livre1260|Scènes|1.26 (Colonne) : recevoir les sorts après l'empoisonnement de Richard|Le livre s'ouvre seul et se forme sur la pierre, sous les boutons ; il reste ouvert
colonne1253a|Interface|1.25.3 : montrer la boussole du doigt, puis marcher et tourner ; continuer dans plusieurs lieux|L'aiguille suit toujours
colonne1253b|Interface|1.25.3 : sortir de l'auberge, puis se retourner vers elle sans bouger|L'image de l'auberge revient. Pareil pour la hutte, la marina
colonne1253c|Interface|1.25.3 (Colonne) : ouvrir le sac et le livre ensemble, puis tout le sac|Les deux restent ouverts ; le sac touche la plaque ; les cases gardent leur taille
colonne1253d|Interface|1.25.3 (Colonne) : parler à l'aubergiste|Le texte sous l'image, courbé comme elle, à la taille de ce qu'il dit ; les choix se cliquent bien
colonne1253e|Interface|1.25.3 (Colonne) : sortir de l'auberge avec Timothy|Pas de boîte vide avant qu'il parle
colonne1253f|Combat|1.25.3 (Colonne) : foncer dans un mur, puis dans un monstre|Plus de message ; le choc et le son restent
colonne1253g|Interface|1.25.3 (Colonne) : recevoir la boussole|Elle apparaît à sa place, entre la bourse et le parchemin
colonne1252|Interface|1.25.2 (Colonne) : regarder la bourse, la boussole et le parchemin|Bien proportionnés entre eux ; les lettres de la boussole se lisent encore
colonne1251a|Interface|1.25.1 (Colonne) : ouvrir le sac, puis tout le sac|La barre rapide encadrée d'or ; le bouton sous les flèches ouvre tout ; le sac a la hauteur de la plaque
colonne1251b|Interface|1.25.1 (Colonne) : trier tout le sac|La barre rapide ne bouge pas, le reste se range
colonne1251c|Interface|1.25.1 (Colonne) : une partie à un, puis à deux personnages|La plaque garde sa hauteur ; un seul au milieu, deux bien répartis
colonne1251d|Interface|1.25.1 (Colonne) : ouvrir le livre de sorts|Il s'ouvre sous les boutons, lisible sans trop baisser la tête
sort1251|Combat|1.25.1 : B, puis X pour changer de niveau, puis B|Le niveau choisi est encadré de jaune ; il se choisit aussi au doigt
boussole1251|Interface|1.25.1 : tourner|L'aiguille part en même temps que le virage. En Colonne, plus de boussole sur le bras
quitter1251|Menus|1.25.1 : Exit game, Yes|Un fondu au noir, puis plus rien jusqu'à la fermeture
colonne1250a|Interface|1.25 (Colonne) : regarder la colonne au repos|La pierre du jeu derrière les personnages et les boutons, qui dépasse un peu ; le sac, la boussole, le parchemin noué
colonne1250b|Interface|1.25 (Colonne) : tourner sur soi plusieurs fois, dans le jeu|La boussole de la colonne tourne avec celle du bras
colonne1250c|Interface|1.25 (Colonne) : ouvrir le livre de sorts, choisir un sort|Il s'ouvre au-dessus des personnages, sur la pierre ; lisible sans trop lever la tête, chaque ligne se clique
colonne1250d|Interface|1.25 (Colonne) : une rangée du sac, puis ses flèches|Gauche : la rangée suivante ; droite : la précédente. Assez grosses pour les viser
colonne1250e|Interface|1.25 (Colonne) : déplacer et agrandir la colonne, livre ouvert puis fermé|Tout suit ensemble ; la poignée est sous la pierre
colonne1240b|Interface|1.24 (Colonne) : cliquer le sac trois fois|Une rangée, tout le sac, fermé ; un objet tenu se range dans la bonne case
colonne1240c|Interface|1.24 (Colonne) : ouvrir le livre, choisir un sort, le lancer|Le parchemin se clique ; ouvrir le sac le ferme
colonne1240d|Textes|1.24 (Colonne) : cliquer sur la bourse, ou foncer dans un mur|Le texte paraît en bas devant soi, puis s'efface après 4 secondes ; le clic passe au travers
colonne1240e|Scènes|1.24 (Colonne) : une conversation, une boutique|Le texte sous l'image, lisible, et les réponses se cliquent
flash1220|Monde|1.22 : marcher longtemps dans la forêt du Northwood|Aucun éclair noir. Sortir de la région fait toujours le noir
cinema1220|Scènes|1.22 : entrer dans plusieurs scènes, avec chaque taille de cinéma|L'écran est là d'un coup, à sa place : il ne grandit pas et ne s'approche pas
gladstone1220|Scènes|1.22 : retourner à Gladstone depuis la forêt|Du garde au château : le noir, jamais le mur de forêt
bateau1220|Scènes|1.22 : prendre le bateau du retour, du Southwood au Northwood|La traversée se voit en entier, puis le noir, puis la forêt
eboulement1220|Monde|1.22 : Baccata ouvre la grotte du Draracle|Les rochers fondent sur le mur devant soi
baccata1220|Scènes|1.22 : le premier pas dans la grotte du Draracle|Baccata parle, la grotte reste visible autour, pas d'écran noir
parchemin1220|Interface|1.22 : recevoir le livre des sorts (après le conseil, avec Baccata)|Le parchemin apparaît devant soi, sans fond de pierre
viktor1220|Textes|1.22 : prendre l'objet chez Viktor pendant qu'il parle|Seul son dialogue s'écrit
sol1220|Monde|1.22 : le sol de la grotte des bandits et de celle du Draracle|De la roche nette, sans traînées ; rien d'imprimé dessus
tri1220|Interface|1.22 : ouvrir tout l'inventaire|Plus de bouton de tri, plus de note
disquette1211|Interface|1.21.1 : au bras, la disquette|Elle ouvre le menu du jeu, comme celle de l'écran en grand écran.
plume1211|Sauvegardes|1.21.1 : la plume : un clic, puis tenue 2 s|Sauvegarde rapide, puis chargement de la plus récente.
fleche1211|Sauvegardes|1.21.1 : juste après un chargement|La flèche est à la place de la plume pendant 8 s, puis la plume revient. Assez long ?
debut121|Interface|1.21 : « Première fois » (ou une installation neuve), jusqu'au menu du titre|L'introduction d'abord ; au menu, la note montre la disquette du bras, qui ouvre le choix.
confirme121|Interface|1.21 : la fenêtre du choix : un mode, une langue, les notes, puis Confirmer|Rien ne se ferme avant « Confirmer » ; la partie commence dans la langue choisie.
cinema121|Interface|1.21 : immersif, cinéma « Petit, proche », puis « Sans » : une scène, assis puis debout|L'image droit devant les yeux chaque fois.
cinema121b|Interface|1.21 : déplacer l'image d'une scène, puis en revoir une autre|Elle garde la place choisie.
bleu121|Interface|1.21 : le cadre bleu du personnage choisi|Un seul pixel ; encore visible ?
mixte119|Interface|1.19 : réalité mixte, grand écran puis fenêtres|Le cadre doré autour de l'image, les gants aux mains.
cadre119|Interface|1.19 : classique, vue Fenêtres : ouvrir et fermer le menu, changer de vue, passer en immersif|Aucun cadre ne reste à flotter.
demitour119|Confort|1.19 : joystick droit vers le bas, même un peu de travers|Un demi-tour chaque fois, jamais un quart de tour.
flinch119|Combat|1.19 : lancer Étincelle sur un monstre|Il réagit au moment où le sort le touche.
roland119|Manoir|1.19 : première visite à la cave de Roland|Son image à plat sur le mur ; le coffre, tout de suite après la scène.
lyle119|Tour blanche|1.19 : première visite à Lyle|Son image est au mur dès l'arrivée ; elle dure un peu moins avant le gros plan.
sol119|Tour blanche|1.19 : le sol|Des dalles unies et polies, raccordées d'une case à l'autre.
cinema119|Interface|1.19 : réglages VR, Cinéma : les trois tailles|Petit et proche, moyen, grand et loin. Laquelle est la plus nette et la plus confortable ?
portrait119|Interface|1.19 : une scène où un personnage du groupe parle|Le haut de son portrait est au niveau du haut du texte.
bleu119|Interface|1.19 : le cadre bleu du personnage choisi|Plus mince, encore visible d'un coup d'œil.
geste-off1|Combat|1.19 (essai) : Gestes à « Non » (par défaut)|Rien n'a changé : A frappe, B ouvre les niveaux, agiter les mains ne fait rien.
geste-attaque1|Combat|1.19 (essai) : Confort > Gestes > « Amples », puis « Petits, poignet » ; un monstre devant soi|La lame de lumière ; un geste, un coup. Lequel des deux réglages est le bon ?
geste-attaque2|Combat|1.19 (essai) : marcher, tourner, viser, ramener la main pendant un combat|Aucun coup par accident.
geste-suite1|Combat|1.19 (essai) : plusieurs coups de suite, plusieurs personnages prêts|Celui qui est encadré, puis les suivants vers la droite.
geste-tir1|Combat|1.19 (essai) : un arc ou une arbalète, un monstre à deux ou trois cases|Une flèche de lumière ; le geste fait tirer celui qui a l'arme, personne d'autre.
geste-sort1|Combat|1.19 (essai) : tenir B, puis pousser la main devant soi|La lumière grossit, un point par niveau ; le sort part à ce niveau. Est-ce plus lent que B deux fois ?
geste-sort2|Combat|1.19 (essai) : tenir X (l'autre main), pousser ; tenir puis relâcher sans pousser|Même chose de la main gauche ; relâcher éteint la lumière sans rien lancer.
demitour118|Confort|1.18 : joystick droit vers le bas|Un demi-tour. Aucun demi-tour par accident en tournant normalement.
fuir118|Combat|1.18 : un personnage au rouge en plein combat|La note « Tu peux aussi fuir », une seule fois.
courbe118|Interface|1.18 : grand écran, classique puis réalité mixte|Image et cadre légèrement courbés, bien alignés ; le pointeur tombe juste jusque dans les coins.
menu118|Interface|1.18 : grand écran : ouvrir les réglages VR|La page est devant l'écran, ses bords ne passent pas derrière.
fiche117|Interface|1.17 : immersif : ouvrir la fiche d'un personnage|Pas de cadre doré, pas de bande noire, les icônes restent au bras. Le fond de pierre derrière les personnages est-il parti ?
choisi117|Interface|1.17 : changer de personnage choisi|Son cadre bleu pâle se voit d'un coup d'œil.
bras117|Interface|1.17 : classique ou réalité mixte, grand écran puis fenêtres|Rien sur les bras au grand écran ; les boutons du bras reviennent en vue Fenêtres.
cadre117|Interface|1.17 : classique, vue Fenêtres, ouvrir la disquette|Le cadre doré reste autour de la vue du jeu.
rapide1163|Interface|1.16.3 : sauvegarde rapide, puis plume tenue 2 s|C'est bien la dernière partie sauvegardée qui revient. La flèche ramène celle d'avant.
roland1163|Manoir de Roland|1.16.3 : se tourner vers Roland|Son image au fond de la cave, puis la scène.
sortie1163|Manoir de Roland|1.16.3 : sortir du manoir|Le noir dès le dernier pas, jamais dans un mur, puis la forêt.
sort1163|Combat|1.16.3 : lancer Spark sur un monstre|Un seul monstre.
alcove1163|Manoir de Roland|1.16.3 : l'alcôve aux objets empilés|Ils ne clignotent plus, même en bougeant la tête.
defaite1163|Interface|1.16.3 : mourir, puis « Load a game »|Pas de carré noir.
icone1162|Interface|1.16.2 : la bibliothèque du Quest, sources inconnues|L'icône (un anneau de pierre, une lueur rouge) et le nom « Lands of Lore VR 3D ».
large1161|Scènes|1.16.1 : l'auberge (scène large), en immersif|Le lieu se devine autour, dès la première image, sans fondu.
boussole1161|Forêt|1.16.1 : l'auberge : parler à l'homme derrière la porte de droite, puis sortir|Le bruit, l'animation de la boussole au bras et la vibration en même temps.
dos1161|Forêt|1.16.1 : entrer à reculons ou de côté dans l'auberge, la marina, le manoir|Pas de fenêtre : la forêt. De face, la fenêtre s'ouvre comme avant.
autour116|Scènes|1.16 : immersif : une scène dans la forêt (Timothy, l'auberge, la marina)|On devine le lieu autour, très sombre, et l'image reste au centre de l'attention. Trop, pas assez ?
passage116|Scènes|1.16 : entrer et sortir d'une scène|Le noir complet pendant le passage : aucun éclair du donjon.
fluide116|Scènes|1.16 : tourner la tête pendant une scène|Fluide, comme dans le donjon.
scotia1151|Forêt|1.15.1 : la fin de la scène avec Scotia|Le noir, puis le donjon en 3D. Jamais la vue du jeu à plat avec Scotia dedans.
marina1151|Forêt|1.15.1 : entrer à la marina, puis EXIT|Le groupe lui tourne le dos.
boussole1151|Forêt|1.15.1 : Timothy donne la boussole|La vibration vient pendant que la boussole arrive dans l'inventaire.
quitter1151|Interface|1.15.1 : menu au bras : quitter, effacer, écraser une partie|La question est au poignet et se lit bien.
sauve1151|Interface|1.15.1 : sauvegarder|Aucune fenêtre ne saute devant toi en se fermant.
grotte1151|Forêt|1.15.1 : la sortie de la grotte des voyous|L'image remplit le fond du tunnel et rejoint la pierre.
repos1151|Interface|1.15.1 : laisser une barre de vie passer au jaune|La note du ZZZ vient 2 secondes après le dernier coup.
boutons1151|Interface|1.15.1 : l'auberge, puis en ressortir|Les boutons atlas, boussole et lanterne gardent leur dessin.
texte115|Interface|1.15 : une conversation avec des choix (Buck, l'auberge, le roi), en 4:3 puis en scène large|La boîte descend sur les portraits, toujours de la même largeur, sans vignette en double. Les choix se cliquent au bon endroit.
ligne115|Interface|1.15 : dans le donjon, la ligne de messages|Elle est toujours là, entre l'inventaire et les portraits, et se remplit quand le jeu parle.
fixe115|Interface|1.15 : l'inventaire et les personnages pendant une scène|Ils ne bougent pas. S'ils cachent EXIT, tu peux les déplacer.
clavier115|Interface|1.15 : sauvegarder depuis le menu au bras|Le clavier est juste au-dessus du menu et le suit. L'autre main tape, du rayon ou du doigt.
fenetres114|Interface|1.14 : la vue fenêtres, en classique puis en réalité mixte|L'inventaire est celui de l'immersif (rangées, ouverture, tri).
grand114|Interface|1.14 : passer de la vue fenêtres au grand écran (L3), aller et retour|Les flèches de l'inventaire du jeu répondent en grand écran, et rien ne manque dans le sac.
accueil113|Menus|1.13 : « Tout recommencer à neuf »|L'intro est sur le grand écran de la bibliothèque, la fenêtre du choix flotte devant, avec les notes Oui / Non. Le faisceau se voit.
menus113|Menus|1.13 : dans chaque mode et chaque vue, ouvrir la disquette puis les réglages VR|Au bras en immersif et en vue fenêtres, dans l'image en grand écran, dans le moniteur du PC 486. Jamais dans le vide.
mixte113|Général|1.13 : la réalité mixte|Pas de gants par-dessus tes mains, pas de cadre doré, le faisceau est là.
cadre113|Interface|1.13 : le grand écran classique|Le cadre est fin, l'or ressort sur la bande sombre.
scene113|Interface|1.13 : une scène en immersif|L'image est plus loin et un peu plus petite. La distance te convient.
porte1122|Donjon|1.12.2 : ouvrir plusieurs portes du château (boutiques, trône, bureau)|L'image ne bouge plus d'un cran quand la porte commence à s'ouvrir.
herse1122|Donjon|1.12.2 : sortir du château par la grille de fer|La grille levée, la vue s'éteint aussitôt : plus de trou noir dans le mur.
note1141|Astuces|1.14.1 : « Revoir les astuces », puis jouer : une porte, un levier, la forêt, la boussole|Aucune note sur ces quatre-là. Les autres viennent toujours.
fenetre1122|Astuces|1.12.2 : la note qui parle de placer les fenêtres|Elle reste jusqu'à ce que tu cliques dessus.
tri1122|Astuces|1.12.2 : ouvrir tout le sac, puis l'atlas, la première fois|La note du tri est à côté du sac, avec le vrai onglet. Celle de l'atlas est devant lui.
rayon1122|Interface|1.12.2 : une scène en réalité mixte, viser l'image|Le faisceau du doigt se voit aussi dans le noir.
boussole1121|Général|1.12.1 : dans la forêt, cliquer un mur de côté, puis tout de suite ZZZ ou la disquette, plusieurs fois|Une à deux secondes après, la boussole montre de nouveau la direction que tu regardes.
bloc112|Interface|1.12 : regarder les portraits, l'inventaire, la colonne et le livre de sorts|Tout est aligné, sans trou entre l'inventaire et les portraits.
titre112|Menus|1.12 : lancer le jeu, passer l'introduction|Une voix dit le titre à l'arrivée au menu principal, une seule fois.
menu111|Astuces|1.11 : « Tout recommencer à neuf », puis ouvrir la disquette la première fois|Une note explique les coins dorés et la barre. Elle se lit sans cacher le menu.
atlas111|Astuces|1.11 : recevoir l'atlas, puis l'ouvrir|Une note dit où il est, puis une autre comment le lire.
timothy111|Astuces|1.11 : Timothy rejoint le groupe|La scène finie, une note dit comment choisir qui se bat.
dos111|Astuces|1.11 : le premier coup dans le dos|Le jeu s'arrête, une note explique l'éclair rouge. Gâchette dessus ou A : il reprend.
terre111|Astuces|1.11 : un premier personnage à terre|Le jeu s'arrête, une note dit quels remèdes le relèvent. Gâchette dessus ou A : il reprend.
ordre1102|Sauvegardes|1.10.2 : une sauvegarde rapide, une sauvegarde par le menu, puis Charger|La plus récente est en haut, quelle que soit sa sorte.
nom1102|Sauvegardes|1.10.2 : disquette, Sauvegarder, une case|La fenêtre du nom reste au poignet, le clavier est devant toi.
onglet1102|Inventaire|1.10.2 : pendant une scène, ouvrir l'inventaire puis le refermer|L'onglet reste à la rangée du bas et le referme.
feuille1102|Général|1.10.2 : au début, sans livre de sorts, prendre un objet au sol à gauche|L'objet se prend du premier coup.
zzz1102|Astuces|1.10.2 : « Revoir les astuces », puis perdre un tiers de sa vie|La note du ZZZ arrive peu après le combat.
trou1102|Général|1.10.2 : cliquer un trou d'arbre vide dans la forêt|La ligne de messages dit qu'il n'y a rien.
vibre1102|Général|1.10.2 : recevoir l'atlas (bibliothèque du château)|Trois vibrations nettes dans la main de l'atlas.
neuf1102|Menus|1.10.2 : Réglages VR, « Tout recommencer à neuf », deux clics|L'introduction, le menu, le choix de la vue et les astuces reviennent. Les sauvegardes sont toujours là.
manoir1101|Lieux|1.10.1 : arriver devant le manoir de Roland|La réplique part toute seule dès que l'image paraît. Un clic ou un pas fait entrer.
auberge1101|Lieux|1.10.1 : une nouvelle partie, arriver devant l'auberge avant d'avoir Timothy|La réplique part toute seule. Un clic sur la porte entre sans attendre.
marina1101|Lieux|1.10.1 : entrer à la marina, puis sortir par EXIT|Un court noir, puis la forêt : tu tournes le dos à la marina.
disquette1101|Lieux|1.10.1 : devant l'image d'un lieu, la disquette, puis Reprendre|Le menu s'ouvre. En le fermant, l'image du lieu revient devant toi, jamais au poignet.
choisi1101|Interface|1.10.1 : à deux personnages, choisir l'un puis l'autre|Les deux restent visibles, le choisi a un bord bleu pâle.
parchemin1101|Interface|1.10.1 : lancer le jeu, charger une partie, lire un parchemin|Le parchemin paraît sans montrer d'abord la vue du jeu.
musique1101|Manoir de Roland|1.10.1 : rester plus de deux minutes dans le manoir|La musique s'éteint peu à peu, puis recommence.
equerre1101|Interface|1.10.1 : pendant une scène, viser les coins de l'écran|L'équerre dorée est au coin exact, pas sur l'image.
niveau110|Combat|1.10 : lancer un sort au niveau 2 ou plus, puis rouvrir avec B|Le menu s'ouvre sur ce niveau. B le relance. Y referme sans lancer.
l3carte110|Boutons|1.10 : immersif, clic du joystick gauche|La carte s'ouvre, puis se referme. X passe toujours au sort suivant.
boutonmenu110|Boutons|1.10 : bouton menu, court, puis tenu 2 s ; et court dans une boutique|Court : le menu du jeu, et encore pour le fermer. Tenu : le menu de ScummVM. En boutique : une note dit que le menu revient.
r3110|Boutons|1.10 : profil où R3 fait autre chose, tenir R3 une seconde|La vue se recentre.
titre110|Menus|1.10 : le menu principal|La version du mod est écrite en bas à gauche.
clavier110|Interface|1.10 : nommer une sauvegarde, au doigt puis à la gâchette|Le clavier commence par les chiffres. Chaque touche vibre. Entrée ou Échap le ferme.
coins110|Interface|1.10 : viser les coins de l'inventaire, fermé puis ouvert|Les équerres font le tour des onglets. Plus de cadre doré autour de la rangée choisie.
yeux110|Interface|1.10 : déplacer l'inventaire en bas, puis en haut, puis recentrer (R3)|Il reste tourné vers tes yeux où que tu le poses. Après R3, il regarde ta place.
carte110|Interface|1.10 : agrandir la carte du poignet par un coin|Le coin se prend facilement, et la carte ne bouge pas pendant que tu l'agrandis.
menu110|Menus|1.10 : disquette, puis Réglages VR|Le menu VR est aussi large que le menu du jeu, et reste lisible.
fleche110|Interface|1.10 : un objet en main, passer sur la ligne de messages|Plus de flèche de déplacement à la place de l'objet.
fondu193|Scènes|1.9.3 : au menu principal, commencer une partie, choisir un personnage|Le menu puis l'écran des personnages s'éteignent jusqu'au noir, sans image rouge sombre qui reste.
trone193|Portes|1.9.3 : ouvrir la porte de la salle du trône|La porte ne saute plus vers le haut quand elle s'ouvre.
lieux193|Lieux|1.9.3 : auberge, marina, hutte de Buck : cliquer à côté de la porte, puis sur la porte, puis revenir et entrer d'un pas|À côté : on n'entre pas. Sur la porte : on entre. Un pas en avant : on entre.
nom193|Menus|1.9.3 : disquette, Save this game, choisir une place|La fenêtre du nom s'affiche tout de suite, sans morceau du donjon dedans.
armes192|Astuces|1.9.2 : « Revoir les astuces », puis premier coup d'un combat|La note « Aux armes » paraît et le jeu s'arrête. Il reprend dès l'appui sur le bouton d'attaque, ou quand on ferme la note. Une seule fois.
sansastuces192|Astuces|1.9.2 : Réglages VR, Confort, « Astuces » sur Non|Plus aucune note, et le jeu ne s'arrête plus au premier combat. « Revoir les astuces » les remet.
sorts192|Astuces|1.9.2 : après ce combat, la note de la magie|Elle reste jusqu'au sort lancé ou jusqu'à ce qu'on la ferme, et dit comment choisir le niveau.
profil192|Astuces|1.9.2 : changer un bouton (Manettes et boutons), puis « Revoir les astuces »|Les notes nomment le bouton que tu as choisi.
poignet192|Astuces|1.9.2 : prendre l'atlas, la boussole ou la lanterne|Deux coups dans la main qui les porte. L'atlas et la lanterne ont leur note, avec le bon poignet.
premiere191|Outils|1.9.1 : réglages VR, « Rejouer la première fois », quitter l'application et la relancer|Le choix de la vue revient, puis la note de la disquette, puis les astuces. Les sauvegardes et les profils de boutons sont toujours là. On peut recommencer autant qu'on veut.
rapport191|Outils|1.9.1 : devant quelque chose de reconnaissable, ouvrir la disquette, Signaler un bug, attendre une minute, Enregistrer|Le ZIP du rapport montre ce qu'on voyait avant le menu (vue.ppm), pas la fenêtre du rapport ; l'ouverture de la disquette reste fluide.
astuces19|Astuces|1.9 : page des contrôles, « Revoir les astuces », Fermer, puis jouer|Une petite note sous le regard, une à la fois : la plume, puis en combat le bouton d'attaque, les poignées, les sorts. Elle part quand le geste est fait. Lisible, et pas dans le chemin.
astucesferme19|Astuces|1.9 : viser une note et appuyer sur la gâchette|Elle se ferme et ne revient plus ; rien d'autre n'est cliqué derrière.
astucesscene19|Astuces|1.9 : une note affichée, entrer dans une boutique ou ouvrir un menu|La note se cache, et revient après.
allume183|Interface|1.8.3 : ouvrir la page des contrôles et appuyer sur chaque bouton, les poignées, les joysticks et le bouton menu|La ligne du bouton s'allume tant qu'on appuie. Rien ne se passe dans le jeu (pas d'attaque, pas de menu), sauf Recentrer et les joysticks. Après Fermer, tout marche comme avant.
lyle182|Tour blanche|1.8.2 : se tourner vers Lyle dans sa cellule (sauvegarde d'avant sa scène)|On a le temps de le voir enchaîné, environ deux secondes, puis son gros plan ; la conversation se passe normalement.
rafale181|Sauvegardes|1.8.1 : sauvegarder avec la plume en plein combat ou en tournant, plusieurs fois|Trois petites vibrations à chaque fois ; la partie est dans la liste Charger. Aucune sauvegarde ne se perd.
son181|Son|1.8.1 : brancher puis débrancher des écouteurs pendant le jeu|Le son revient en une ou deux secondes, sans relancer l'application.
reglages181|Interface|1.8.1 : déplacer une fenêtre, appuyer sur le bouton Meta et fermer l'application, puis la relancer|La fenêtre est là où tu l'avais laissée.
carte181|Interface|1.8.1 : carte sur « classique » (menu VR), un bouton réglé sur Carte|Le bouton ouvre la carte du jeu, et la referme.
vue181|Interface|1.8.1 : la page des contrôles en mode immersif, ligne « Clic joystick gauche »|Elle dit « Sort suivant ; maintenu : taille écran », ce que le bouton fait vraiment.
controles18|Interface|1.8 : ouvrir la page des contrôles (menu VR), puis changer un bouton avec Modifier et revenir|Quatre groupes (se déplacer, combattre, sauvegarder, menus) ; plume, flèche, ZZZ et disquette avec la même icône qu'au poignet ; le bouton changé passe dans le groupe de sa nouvelle action. Lisible sans se pencher.
entrer172|Lieux|1.7.2 : entrer dans l'auberge, la hutte de Buck, le manoir de Roland et la marina, en avançant puis en cliquant sur l'image|La fenêtre du lieu apparaît devant le mur ; un seul pas, ou un seul clic n'importe où sur l'image, et on entre. Plus de clic de trop.
gamedat4|Installation|1.7.2 : installer à partir de GAME.DAT (garder une copie sur le PC)|L'avancement va jusqu'à 100 % (écriture puis relecture), le jeu démarre, GAME.DAT est effacé. Une image .iso ou .bin, elle, reste dans le dossier.
tunnel1|Tour blanche|1.7.1 : approcher l'escalier qui descend, puis descendre|Comme un tunnel qui descend : des marches raides, un plafond en pente dès l'entrée, plus de linteau bas ; on ne se cogne pas la tête.
tunnel2|Mines|1.7.1 : approcher un escalier qui descend dans les mines (niveau 14), puis descendre|Le même tunnel : des marches plus marquées, une ouverture noire bien plus haute qu'avant.
gamedat1|Installation|1.7.0 : sur une copie de test, déplacer le dossier DATA hors de « lol » (le garder !), copier GAME.DAT seul dans « lol », lancer|« GAME.DAT trouvé », puis l'avancement de l'extraction ; le jeu démarre seul à la fin ; GAME.DAT a disparu, un dossier DATA est revenu. Les sauvegardes sont intactes.
gamedat2|Installation|1.7.0 : relancer l'application après l'extraction|Le jeu démarre tout de suite, sans nouvelle extraction.
gamedat3|Installation|1.7.0 (facultatif) : retirer le casque du câble au milieu d'une copie de GAME.DAT, puis lancer|Message « GAME.DAT est incomplet », avec le dossier où le recopier ; pas de jeu à moitié installé.
annuler1|Sauvegardes|1.6.2 : sauvegarde rapide, avancer de quelques cases, tenir la plume 2 s, puis cliquer la flèche, à sa place|Le chargement ramène à la sauvegarde ; la flèche, 8 s, ramène où on était ; recliquée (dans ses 8 s), elle refait le chargement. Le jeu ne s'arrête pas pendant ces 8 s.
tuiles2|Tour blanche|1.6.1 : regarder le sol d'un couloir de la tour, au loin et de près|Des dalles d'un ton pâle égal, comme dans le jeu, avec leurs joints ; plus de dalles sombres au fond de chaque case.
sang3|Général|1.6.1 : tuer un monstre et regarder son sang au sol|Un rouge brun plus clair, comme dans le jeu d'origine : bien visible, pas noirâtre.
quitter2|Général|1.6.1 : menu du jeu > Quitter le jeu > Oui|Le casque passe au noir puis l'application se ferme ; plus de cadre doré un instant.
cadre3|Interface|1.6 : choisir un personnage (A et B), aussi avec un seul personnage|Le cadre bleu pâle du jeu d'origine autour de son portrait ; plus de cadre jaune.
menu16|Menus au poignet|1.6 : ouvrir le menu de la disquette, puis le menu VR|Le menu VR de la même largeur que celui du jeu, boutons et texte de même taille ; plus haut seulement s'il a plus de lignes.
icones16|Interface|1.6 : mode immersif regroupé, carte classique|La boussole, l'atlas, la lanterne et la bourse sur le bras, plus dans l'interface ; l'atlas du bras ouvre la carte du jeu.
scotia1|Interface|1.6 : mode classique, la scène de Scotia|La bourse entière dans la barre, et pas de cadre en trop pendant la scène.
scene2|Menus au poignet|1.6 : devant l'auberge, la fenêtre du lieu affichée, cliquer la disquette|Le menu du jeu seul : plus l'image de la scène au poignet.
clavier2|Mode développeur|1.6 : Signaler un bug, fermer le clavier, puis cliquer dans le nom ou la note|Le clavier se rouvre.
rapport2|Mode développeur|1.6 : faire deux rapports à deux endroits différents|Chaque rapport emporte sa propre sauvegarde, à l'endroit du rapport (je le vérifie à la réception).
disquette2|Sauvegardes|1.6 : une sauvegarde rapide, puis Charger une partie|Le message montre une plume et le nom de la sauvegarde ; dans la liste, une plume devant les sauvegardes rapides.
onglet1|Inventaire|1.4 : l'onglet de gauche de l'inventaire et le parchemin|Un espace entre les deux.
mur1|Manoir de Roland|1.5 : sortir du manoir de Roland vers la forêt|Plus de mur de briques traversé avant la forêt : le paysage dès la sortie.
tuiles1|Manoir de Roland|1.5 : regarder le sol du manoir|Des dalles d'un ton pâle et égal, alignées ; plus de cône répété.
poignet4|Menus au poignet|1.5 : menu VR > Confort > Fenêtres du poignet ; régler, puis rouvrir le menu et la carte|Les réglages changent la place du menu et de la carte, et restent après un redémarrage. Penchés de 15° dans l'autre sens (anti-horaire).
bord1|Menus au poignet|1.5 : ouvrir la liste de contrôle, le menu VR et le menu du jeu|Aucune bande noire autour des fenêtres VR.
defaite1|Général|1.5 : mode immersif, perdre un combat (la défaite)|Les cases des personnages restent découpées, sans pierre autour.
texte3|Général|1.5 : une longue conversation (plusieurs pages)|Plus de bouton MORE : les pages tournent avec la voix ; un clic les tourne tout de suite.
menu15|Menus au poignet|1.5 : cliquer la disquette, puis « Contrôles VR », puis charger une partie|Le menu va directement au poignet ; les fenêtres changent d'un coup, sans se mêler ; pas de morceau de l'écran du jeu dans la fenêtre au chargement.
lyle1|Tour blanche|1.5.1 : devant Lyle, tourner à gauche et à droite plusieurs fois, lui parler|Plus de plantage.
poignet1|Menus au poignet|1.2 : ouvrir le menu de la disquette (et le menu VR), puis la carte au poignet|Leur bord côté main au-dessus du poignet, sur le milieu de l'avant-bras, plus haut qu'avant ; ils ne dépassent plus loin après le coude.
poignet3|Menus au poignet|1.2 : le menu ouvert, ouvrir le coude (l'avant-bras vers l'avant), puis tourner le poignet sur lui-même|Le coude : le menu tourne à moitié avec l'avant-bras. Le poignet : il ne bouge pas. Toujours droit.
plantage1|Général|1.1 : si le jeu plante (un livre, un parchemin), le relancer puis faire un rapport|Le rapport emporte plantage.txt : ce qui se passait et où le programme a planté.
)";

std::vector<DevItem> devChecklist() {
	std::vector<DevItem> out;
	const char *p = kChecklist;
	while (*p) {
		const char *e = strchr(p, '\n');
		if (!e)
			e = p + strlen(p);
		std::string line(p, e);
		p = *e ? e + 1 : e;
		DevItem it;
		std::string *f[4] = {&it.id, &it.region, &it.point, &it.expect};
		size_t k = 0, s = 0;
		for (int i = 0; i < 4; i++) {
			k = i < 3 ? line.find('|', s) : std::string::npos;
			*f[i] = line.substr(s, k == std::string::npos ? std::string::npos : k - s);
			if (k == std::string::npos)
				break;
			s = k + 1;
		}
		if (!it.id.empty() && !it.point.empty())
			out.push_back(it);
	}
	return out;
}

void devLoadChecks(std::vector<DevItem> &items, const std::string &path) {
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return;
	char buf[1024];
	while (fgets(buf, sizeof buf, f)) {
		char *tab = strchr(buf, '\t');
		if (!tab)
			continue;
		*tab = 0;
		const bool on = tab[1] == '1';
		for (DevItem &it : items)
			if (it.id == buf)
				it.checked = on;
	}
	fclose(f);
}

std::string devChecksText(const std::vector<DevItem> &items) {
	std::string s;
	for (const DevItem &it : items)
		s += it.id + "\t" + (it.checked ? "1" : "0") + "\t" + it.region + " : " + it.point + "\n";
	return s;
}

bool devSaveChecks(const std::vector<DevItem> &items, const std::string &path) {
	FILE *f = fopen(path.c_str(), "wb");
	if (!f)
		return false;
	const std::string s = devChecksText(items);
	const bool ok = fwrite(s.data(), 1, s.size(), f) == s.size();
	fclose(f);
	return ok;
}

void DevJournal::add(double t, const std::string &line) {
	if (line == last_)
		return;
	last_ = line;
	entries_.push_back({t, line});
	// (30 s gardées, et pas plus de 4000 lignes)
	size_t drop = 0;
	while (drop < entries_.size() && (t - entries_[drop].t > 30.0 || entries_.size() - drop > 4000))
		drop++;
	if (drop > 0)
		entries_.erase(entries_.begin(), entries_.begin() + (long)drop);
}

std::string DevJournal::text(double now, double seconds) const {
	std::string s;
	char head[32];
	for (const Entry &e : entries_) {
		if (now - e.t > seconds)
			continue;
		snprintf(head, sizeof head, "%8.2f s : ", e.t - now);
		s += head + e.line + "\n";
	}
	return s;
}

static uint32_t crc32(const uint8_t *p, size_t n) {
	static uint32_t table[256];
	static bool ready = false;
	if (!ready) {
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;
			for (int k = 0; k < 8; k++)
				c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			table[i] = c;
		}
		ready = true;
	}
	uint32_t c = 0xFFFFFFFFu;
	for (size_t i = 0; i < n; i++)
		c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
	return c ^ 0xFFFFFFFFu;
}

void ZipWriter::add(const std::string &name, const std::vector<uint8_t> &data) {
	files_.push_back({name, data, crc32(data.data(), data.size())});
}

void ZipWriter::add(const std::string &name, const std::string &text) {
	add(name, std::vector<uint8_t>(text.begin(), text.end()));
}

static void put16(std::vector<uint8_t> &o, uint32_t v) {
	o.push_back(v & 0xFF);
	o.push_back((v >> 8) & 0xFF);
}
static void put32(std::vector<uint8_t> &o, uint32_t v) {
	put16(o, v & 0xFFFF);
	put16(o, v >> 16);
}

bool ZipWriter::write(const std::string &path) const {
	std::vector<uint8_t> out, central;
	for (const File &f : files_) {
		const uint32_t offset = (uint32_t)out.size();
		// en-tête local : version 1.0, drapeau 0x800 (noms en UTF-8), sans compression
		put32(out, 0x04034b50);
		put16(out, 10);
		put16(out, 0x800);
		put16(out, 0);
		put16(out, 0);
		put16(out, 0x21); // (1980-01-01)
		put32(out, f.crc);
		put32(out, (uint32_t)f.data.size());
		put32(out, (uint32_t)f.data.size());
		put16(out, (uint32_t)f.name.size());
		put16(out, 0);
		out.insert(out.end(), f.name.begin(), f.name.end());
		out.insert(out.end(), f.data.begin(), f.data.end());
		put32(central, 0x02014b50);
		put16(central, 10);
		put16(central, 10);
		put16(central, 0x800);
		put16(central, 0);
		put16(central, 0);
		put16(central, 0x21);
		put32(central, f.crc);
		put32(central, (uint32_t)f.data.size());
		put32(central, (uint32_t)f.data.size());
		put16(central, (uint32_t)f.name.size());
		put16(central, 0);
		put16(central, 0);
		put16(central, 0);
		put16(central, 0);
		put32(central, 0);
		put32(central, offset);
		central.insert(central.end(), f.name.begin(), f.name.end());
	}
	const uint32_t cdOffset = (uint32_t)out.size();
	out.insert(out.end(), central.begin(), central.end());
	put32(out, 0x06054b50);
	put16(out, 0);
	put16(out, 0);
	put16(out, (uint32_t)files_.size());
	put16(out, (uint32_t)files_.size());
	put32(out, (uint32_t)central.size());
	put32(out, cdOffset);
	put16(out, 0);
	FILE *fp = fopen(path.c_str(), "wb");
	if (!fp)
		return false;
	const bool ok = fwrite(out.data(), 1, out.size(), fp) == out.size();
	return fclose(fp) == 0 && ok;
}

std::vector<uint8_t> devPpm(const uint8_t *rgba, int w, int h, int shrink, bool flipY) {
	if (shrink < 1)
		shrink = 1;
	const int ow = w / shrink, oh = h / shrink;
	char head[64];
	const int n = snprintf(head, sizeof head, "P6\n%d %d\n255\n", ow, oh);
	std::vector<uint8_t> out(head, head + n);
	out.reserve(out.size() + (size_t)ow * oh * 3);
	for (int y = 0; y < oh; y++) {
		const int sy = (flipY ? oh - 1 - y : y) * shrink;
		for (int x = 0; x < ow; x++) {
			const uint8_t *p = rgba + ((size_t)sy * w + (size_t)x * shrink) * 4;
			out.push_back(p[0]);
			out.push_back(p[1]);
			out.push_back(p[2]);
		}
	}
	return out;
}

bool devReadFile(const std::string &path, std::vector<uint8_t> &out) {
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	out.clear();
	uint8_t buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, f)) > 0)
		out.insert(out.end(), buf, buf + n);
	fclose(f);
	return true;
}

} // namespace lolvr

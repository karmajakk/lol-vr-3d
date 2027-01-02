// lol-vr — interface détachée : panneaux flottants (groupe, inventaire, sorts, commandes,
// boussole, atlas), clavier avec options, poignées pour tout déplacer, et calcul du pointeur.
// Indépendant de la plateforme (OpenGL ES 3 pour la texture du clavier seulement).
#pragma once

#include <stdint.h>

#include <string>
#include <vector>

#include "devtools.h"
#include "scene.h"

namespace lolvr {

enum UiPanelId {
	kPanelParty = 0, // à droite : les personnages, l'atlas (lampe, bourse), dessous les options et le repos
	kPanelInventory, // rangée d'objets
	kPanelSpells,    // à gauche : parchemin des sorts, et dessous les lignes de messages
	kPanelAtlas,     // l'atlas : la carte du niveau, à jour à chaque pas (repliable)
	kPanelColumn,    // la colonne de la boussole détachée du livre de sorts (atlas, lampe, bourse)
	kPanelKeyboard,  // clavier et options
	kPanelHelp,      // aide : les manettes et les boutons
	kUiPanelCount
};

// Position d'un panneau, indépendante de l'écran : a = lacet, b = tangage, c = distance depuis
// le point d'ancrage (la place du joueur) ; scale en mètres par pixel.
struct UiPlacement {
	float a = 0.0f, b = 0.0f, c = 0.0f, scale = 0.002f;
	Vec3 eye = {0, 0, 0}; // (1.10) les yeux quand on l'a posée, par rapport à la place du joueur : elle les regarde (non gardé)
};

// Vue du donjon seule : hauteur et décalage vers le haut, en fractions de la largeur de l'image entière.
const float kSplitViewHeight = 0.54f;
const float kSplitViewLift = 0.16f;
// La disquette du poignet, dans le repère de la manette gauche (visée) : sur le dessus de la main
// (-X : le dos de la main gauche), vers le poignet (+Z).
// Les boutons des poignets (repère de visée de la main droite ; la gauche en miroir) : sur le côté du
// bracelet de laiton du gant, côté pouce, tournés vers le haut et un peu vers l'avant-bras.
const Vec3 kWristFloppy = {0.016f, -0.0045f, 0.1447f}; // (un peu en saillie, hors du bracelet)
// Les boutons des poignets sont côté intérieur (paume) : +X à gauche, -X à droite.
inline Vec3 wristButtonOffset(bool left) { return {left ? -kWristFloppy.x : kWristFloppy.x, kWristFloppy.y, kWristFloppy.z}; }
inline Vec3 wristButtonNormal() { return {0.0f, 0.941f, 0.339f}; }
// (1.0) Les boutons des bras, rangée par rangée (k : 0 le plus près de la main, un pas de 5,4 cm vers le
// coude) : glissés vers la main de 0,8 pas (tous visibles, là où le bras est mince) et plus près du bras.
// (plus haut vers le coude, où l'avant-bras du gant s'épaissit : 4 mm de plus par pas)
const float kWristSlide = -0.8f, kWristLift = 0.010f, kWristRise = 0.004f;
inline Vec3 wristSlotAlong() { const Vec3 n0 = wristButtonNormal(); return Vec3{0.0f, -n0.z, n0.y}; }
inline Vec3 wristSlotOffset(bool left, float k) {
	const float a = k + kWristSlide;
	return wristButtonOffset(left) + wristSlotAlong() * (0.054f * a) + wristButtonNormal() * (kWristLift + kWristRise * a); // (1.2 : en ligne droite)
}
// (0.94-0.96) Les fenêtres au-dessus d'un poignet (la carte, les menus) : leur point d'appui, sur le dessus
// du poignet (repère de visée de cette main) ; elles montent de là, tournées vers les yeux.
// (0.98 : au milieu de l'avant-bras, 10 cm après le poignet, pour qu'elles restent droites quand on les regarde)
// (1.2) Les fenêtres du poignet (les menus de l'engrenage au bras de l'engrenage, la carte à l'autre) :
// - leur pied sur l'axe de la manchette du gant, au milieu de l'avant-bras en largeur, et la rotation du
//   poignet sur lui-même ne les bouge pas (l'axe reste en place) ;
// - leur bord côté main au-dessus du poignet (du côté main du ZZZ), elles s'étendent vers le coude ;
// - droites ; tournées vers les yeux, mais à moitié avec l'avant-bras quand le coude s'ouvre ;
// - lift : la hauteur de leur bord du bas au-dessus de la manchette (réglée par leur tige).
const float kWristCuffTop = 0.035f;     // (de l'axe de la manchette à son dessus)
const float kWristTowardHand = 0.04f;  // (1.4) la fenêtre du poignet dépasse le poignet de 4 cm vers la main
const float kWristLiftDefault = 0.12f, kWristLiftMin = 0.03f, kWristLiftMax = 0.40f;
inline Vec3 wristCuffPoint(const Vec3 &pos, const Quat &rot) { return pos + rotate(rot, {0.0f, -0.012f, 0.080f}); }
struct WristWindow {
	Vec3 c, r;   // le centre, la droite (horizontale)
	float yaw;   // l'orientation (quatYaw(yaw) a r pour droite)
	float armTop; // la hauteur (y) du dessus de la manchette sous la fenêtre
	Vec3 foot, toElbow; // le point de la manchette au poignet ; le long de la fenêtre, vers le coude
};
// (1.5) Le réglage à la main d'une fenêtre du poignet (le menu VR « Poignet ») : gauche-droite et
// avant-arrière (m), rotation sur elle-même (degrés, sens inverse des aiguilles vu du dessus) ; haut-bas,
// c'est sa hauteur (lift).
struct WristAdjust {
	float x = 0.0f, z = 0.0f, yawDeg = 0.0f;
};

inline WristWindow wristWindow(const Vec3 &pos, const Quat &rot, const Vec3 &head, float hw, float hh, float lift, const WristAdjust &adj = WristAdjust()) {
	const Vec3 p = wristCuffPoint(pos, rot);
	Vec3 nh = head - p;
	nh.y = 0.0f;
	const float nl = sqrtf(nh.x * nh.x + nh.z * nh.z);
	nh = nl > 1e-3f ? nh * (1.0f / nl) : Vec3{0, 0, 1};
	const Vec3 rh = normalize(cross({0, 1, 0}, nh));
	const Vec3 ax = rotate(rot, {0.0f, -0.322f, 0.947f}); // (l'axe de la manchette, vers le coude)
	Vec3 ah{ax.x, 0.0f, ax.z};
	const float al = sqrtf(ah.x * ah.x + ah.z * ah.z);
	Vec3 r = rh, toElbow = rh;
	if (al > 0.2f) {
		ah = ah * (1.0f / al);
		const Vec3 ra = rh.x * ah.x + rh.z * ah.z >= 0.0f ? ah : ah * -1.0f;
		r = normalize(rh + ra); // (la moitié du chemin entre « face aux yeux » et « le long du bras »)
		// (1.4) Puis 15° dans le sens inverse des aiguilles d'une montre, vu du dessus (1.5 : sur les deux
		// bras — la 1.4 tournait l'autre bras dans l'autre sens).
		const float a0 = atan2f(-rh.z, rh.x);
		float d = atan2f(-r.z, r.x) - a0;
		while (d > 3.14159265f)
			d -= 6.2831853f;
		while (d < -3.14159265f)
			d += 6.2831853f;
		const float k15 = 15.0f * 3.14159265f / 180.0f;
		d += k15;
		r = {cosf(a0 + d), 0.0f, -sinf(a0 + d)};
		toElbow = r.x * ah.x + r.z * ah.z >= 0.0f ? r : r * -1.0f;
	}
	WristWindow w;
	w.r = r;
	w.yaw = atan2f(-r.z, r.x);
	w.armTop = p.y + kWristCuffTop;
	w.foot = p;
	w.toElbow = toElbow;
	w.c = p + toElbow * fmaxf(hw - kWristTowardHand, hw * 0.5f); // (1.4 : 4 cm plus vers la main)
	w.c.y = w.armTop + lift + hh;
	// (1.5) Le réglage à la main : déplacée le long d'elle-même et vers les yeux, puis tournée sur elle-même.
	if (adj.x != 0.0f || adj.z != 0.0f || adj.yawDeg != 0.0f) {
		const Vec3 n = normalize(cross(w.r, {0, 1, 0})); // (vers les yeux)
		w.c = w.c + w.r * adj.x + n * adj.z;
		const float a = w.yaw + adj.yawDeg * 3.14159265f / 180.0f;
		w.r = {cosf(a), 0.0f, -sinf(a)};
		w.yaw = a;
	}
	return w;
}

// (1.13) La largeur du cadre doré autour de l'image, en part de la largeur de l'image (avant : 0,092).
const float kFrameRim = 0.046f;

enum UiAction { kUiActionNone = 0, kUiActionToggleFire, kUiActionCloseKeyboard, kUiActionToggleHelp, kUiActionCloseHelp, kUiActionToggleLanguage, kUiActionToggleKeyboard, kUiActionToggleDungeon, kUiActionToggleScreenAlways, kUiActionChooseClassic, kUiActionChooseImmersive, kUiActionGameMenu, kUiActionCycleView, kUiActionChooseLanguage, kUiActionToggleAtlas, kUiActionOpenKeyboard, kUiActionAtlasPrev, kUiActionAtlasNext, kUiActionCycleCinema, kUiActionToggleCinemaIntro, kUiActionToggleMapClassic, kUiActionChooseMixed, kUiActionComfortChanged, kUiActionCalibrateHeight, kUiActionQuickSave, kUiActionToggleHanded, kUiActionQuickLoad, kUiActionUndoLoad, kUiActionFirstTime, kUiActionChooseTips, kUiActionOpenChooser, kUiActionToggleHud, kUiActionChooseSubtitles };

// Les réglages de confort (sous-menu « Confort » des réglages VR). Tous désactivés par défaut, sauf la
// pause au retrait du casque.
struct UiComfort {
	int vignette = 0;   // bords assombris pendant un pas ou un virage : 0 aucune, 1 légère, 2 forte
	int step = 0;       // les pas : 0 glissés, 1 fondu au noir, 2 instantanés (les virages : fondu, fondu, instantanés)
	int haptics = 2;    // vibrations : 0 coupées, 1 faibles, 2 normales, 3 fortes
	int brightness = 0; // luminosité de la vue du jeu : 0 normale .. 4 (+4)
	int roomDim = 0;    // (1.38) réalité mixte : la vraie pièce assombrie, de 0 à 7 (0 à 70 %)
	bool presencePause = true; // casque enlevé : le menu du jeu s'ouvre (le jeu en pause)
	bool spatialAudio = false; // son 3D : les bruitages du donjon autour du joueur (mode immersif)
	bool tips = true;          // (1.9.2) les astuces en jeu
	bool spriteRelief = false; // le relief des monstres et des personnages (mode immersif)
	int gestures = 0;          // (essai) attaque et sorts par gestes, en immersif : 0 non, 1 poignet, 2 ample
};
const int kBrightnessSteps = 5, kRoomDimMax = 7;
// La texture du menu VR (réglages, confort...) : (1.6 : 360 et 44 avant) aux proportions du menu du jeu,
// 208 pixels de large et des boutons de 15, à l'échelle 2 de sa police (aussi vérifié par scene_test).
const int kMenuW = 416, kMenuRowH = 34, kMenuFootH = 50; // (le pied : trois lignes, les remerciements et la mention)

// Les boutons qu'on peut changer dans un profil de manettes, et ce que chacun peut faire. La gâchette,
// les joysticks (marcher, tourner), le bouton menu et la disquette restent fixes.
enum UiButtonSlot { kSlotA = 0, kSlotB, kSlotX, kSlotY, kSlotGrip, kSlotL3, kSlotR3, kSlotCount };
enum UiButtonFn {
	kFnNone = 0,
	kFnAttack,     // attaquer (personnage encadré) ; hors combat : Entrée
	kFnMagic,      // magie du personnage encadré ; hors combat : Échap
	kFnRightClick, // clic droit (boire, utiliser)
	kFnMap,        // la carte du jeu
	kFnRecenter,   // recentrer ; menu de magie ouvert : niveau de sort suivant
	kFnView,       // vue suivante ; maintenu : taille et distance de l'écran
	kFnEnter,
	kFnEscape,
	kFnAtlas,      // replier ou ouvrir la fenêtre de l'atlas
	kFnNextChar,   // personnage suivant
	kFnKeyboard,   // ouvrir ou fermer le clavier
	kFnNextSpell,  // le sort suivant ; menu des niveaux ouvert : le niveau suivant
	kFnStore,      // (1.30) ranger l'objet en main ; menu des niveaux ouvert : le refermer
	kFnCount
};

enum UiLanguage { kLangEnglish = 0, kLangFrench = 1, kLangGerman = 2 };

const unsigned kUiModShift = 1;

// L'atlas du niveau, tel que le groupe l'a exploré (pour la fenêtre de la carte).
struct UiMap {
	uint32_t serial = 0;       // change avec la carte, les murs ou la place du groupe
	bool available = false;    // le groupe a la carte
	int block = 0, direction = 0;
	const uint8_t *flags = nullptr; // 1024 cases : bits 0-2 posés = case vue
	const uint8_t *cls = nullptr;   // 256 types de mur : 0xC0 plein, 5 bits bas un symbole (0x1F aucun)
	const uint8_t *walls = nullptr; // 1024 x 4 : le mur de chaque côté (N, E, S, O) de chaque case
	std::string title;              // le nom du niveau (page de code du jeu)
	struct Mark {
		int trigger = 0, mark = 0xFFFF;
		std::string text;
	};
	std::vector<Mark> legend;       // les lieux nommés : affichés quand leur case a été vue
	const uint8_t *rgb = nullptr;   // la page de l'atlas dessinée par le jeu (320 x 200, RVB)
};

enum { kHeldLeftStick = 1 << 16, kHeldRightStick = 1 << 17, kHeldTrigger = 1 << 18, kHeldMenu = 1 << 19 }; // (1.8.3)
struct UiFrameInput {
	float dt = 0.016f;
	float coverT = 1e9f;     // (1.33) la boîte de texte est sous le doigt à cette distance : rien derrière elle ne se vise
	bool itemInHand = false; // (1.30) un objet en main : un clic sur la bourse le range
	bool itemHold = false;   // (1.30) la gâchette gardée sert l'objet en main : elle ne déplace pas la fenêtre
	// Ancrage
	Vec3 anchorPos = {0, 0, 0};
	float anchorYaw = 0.0f;
	// Pointeur (main active)
	bool aimValid = false;
	Vec3 tip = {0, 0, 0}, dir = {0, 0, -1};
	bool triggerDown = false, triggerPressed = false;
	// Gâchette maintenue sur une fenêtre ou l'écran : on la déplace (plus de poignées) ; un appui
	// bref est un clic, envoyé au relâcher.
	bool holdToMove = false;
	// Le bout de l'index de chaque main : on tape au clavier en touchant ses touches.
	Vec3 poke[2] = {{0, 0, 0}, {0, 0, 0}};
	bool pokeValid[2] = {false, false};
	bool spellsCovered = false; // une scène large couvre le parchemin des sorts : garder l'image d'avant
	float stickX = 0.0f, stickY = 0.0f; // joystick droit
	// Repère des panneaux : centre et largeur de l'image entière
	Vec3 basePos = {0, 0, -2.2f};
	float fullW = 2.4f;
	// La pièce (bibliothèque) : les panneaux ne traversent ni le plancher, ni les murs.
	bool roomClamp = false;
	Vec3 roomPos = {0, 0, 0};
	float roomYaw = 0.0f;
	// Écran principal : pose, taille affichée, portion de l'image du jeu (pixels 320x200)
	Vec3 screenPos = {0, 0, -2.2f};
	Quat screenRot = {0, 0, 0, 1};
	float dispW = 2.4f, dispH = 1.8f;
	float cropX = 0, cropY = 0, cropW = 320, cropH = 200;
	float bandH = 0; // ligne de messages collée sous la vue (hauteur en pixels du jeu, à la largeur de la vue)
	// Ce que montre cette bande dans l'image du jeu (x, y, largeur, hauteur) : la ligne de messages,
	// ou toute la boîte de dialogue agrandie (avec le portrait de celui qui parle).
	float bandRect[4] = {83, 122, 234, 20};
	bool crt = false;
	// État du jeu
	bool split = false;       // l'interface détachée est affichée
	bool keyboardOpen = false;
	bool helpOpen = false;
	// (1.8.3) Ce que le joueur tient enfoncé : un bit par bouton changeable (1 << kSlotA ...), puis les autres
	uint32_t heldButtons = 0;
	float stickAt[2][2] = {}, pull[2] = {0, 0}, squeeze[2] = {0, 0}; // (1.34.1) les joysticks, les gâchettes et les grips, en direct
	bool controllerKnown[2] = {false, false}; // (1.28) la vraie manette est là et ses pièces repérées : elle a ses étiquettes
	// Premier lancement : la fenêtre « vue classique ou immersive » (à la place de l'aide).
	bool chooserOpen = false;
	bool subtitles = true;     // (1.33) le jeu écrit les paroles sous les voix
	bool modePending = false;  // (1.21) premier lancement : l'engrenage est au bras dans toutes les vues et ouvre le choix du mode
	// Mode développeur (le temps des travaux) : « Liste » et « Signaler » au menu du poignet.
	bool devMode = false;
	bool freshAsked = false; // (1.9.1) le prochain lancement se fera comme après une installation neuve
	std::string devNote;   // la note du rapport, écrite au clavier
	std::string devName;   // le nom du rapport (celui de son fichier)
	std::string devStatus; // une ligne sous la note : « Rapport enregistré : ... »
	// (application d'essai) La fiche « Mon test » (test_cards.h)
	std::string testTitle, testPlace, testSave, testTodo, testSee, testStatus;
	int testAnswer = 0;   // la réponse déjà donnée (TestAnswer)
	bool testEnd = false; // le bilan (« J'ai terminé »), au lieu d'un billet
	// Poignet gauche : l'engrenage (le menu du jeu) et la disquette (une sauvegarde rapide).
	bool wristValid = false;
	bool atlasBarred = false; // (1.35) pendant une scène, l'atlas ne s'ouvre ni ne se ferme : son icône est barrée
	int aimHand = 0;          // (1.35) la main qui vise (0 gauche)
	bool quickSaveOk = false; // la disquette sert (une partie en cours, pas de menu du jeu ouvert)
	bool quickSaveShown = false; // (1.1) la disquette se montre, grisée si !quickSaveOk (le menu du jeu ouvert)
	bool undoButton = false;     // (1.6.2) le bouton « annuler le chargement », à côté de la disquette (15 s après un chargement)
	bool gearOk = true;       // l'engrenage ouvre le menu du jeu (pas dans une scène, une boutique : grisé)
	Vec3 wristPos = {0, 0, 0};
	Quat wristRot = {0, 0, 0, 1};
	// Main droite (manette droite, visée) : le repos (ZZZ) apparaît sur son dessus tourné vers soi.
	bool palmValid = false;
	Vec3 palmPos = {0, 0, 0};
	Quat palmRot = {0, 0, 0, 1};
	Vec3 headPos = {0, 0, 0}, headDir = {0, 0, -1};
	// (1.23) Interface « Grouped-fade » : ce que la tête regarde dans le donjon, derrière les fenêtres (0 rien de
	// proche, 1 un mur tout près — n'importe lequel : un bouton secret ne se trahit pas —, 2 un objet), et si le
	// doigt vise lui aussi un objet.
	int fadeBehind = 0;
	bool fadeAim = false;
	// (1.28) La colonne : cachée pendant une scène ou un dialogue ; le bouton de la porte devant, regardé, ou visé par la main
	bool menuHide = false; // (1.31) un menu est ouvert : plus rien de l'interface autour
	bool columnHide = false, doorSeen = false, doorAim = false;
	// Zone à mettre en valeur dans la fenêtre du groupe (pixels de l'image du jeu ; largeur 0 = aucune) :
	// le personnage choisi pour les boutons d'attaque et de magie.
	float partyMark[4] = {0, 0, 0, 0};
	// Le niveau de sort en surbrillance dans le menu de magie ouvert (rectangle de l'image du jeu)
	float magicMark[4] = {0, 0, 0, 0};
	// La fiche d'un personnage occupe l'écran : la colonne de la boussole est éteinte.
	bool compassBlank = false;
	// Le jeu a agrandi sa zone de texte par-dessus les portraits (remarque, conversation) : les
	// fenêtres des personnages et des sorts gardent l'image d'avant (la boîte a sa propre fenêtre).
	bool textBoxActive = false;
	bool gameModal = false; // un menu du jeu (ou la défaite) couvre l'image : les fenêtres gardent celle d'avant
	bool mapOver = false;   // (0.92) l'atlas du jeu couvre l'image : toutes les fenêtres gardent celle d'avant
	bool partyMarkOff = false;    // la zone de texte du jeu couvre les portraits : pas de cadre jaune
	// L'image du jeu (RGBA, première ligne en haut) et son numéro : la colonne du groupe en est
	// recomposée (portraits empilés sous la colonne de la boussole).
	// L'atlas du jeu ouvert depuis la fenêtre d'atlas (ses flèches) : la fenêtre montre l'écran du jeu
	// (sa page, 320 x 200 agrandie deux fois) et lui passe les clics.
	bool atlasLive = false;
	const uint8_t *gameRgba = nullptr;
	int gameW = 0, gameH = 0;
	uint32_t gameSerial = 0;
	int characters = 0;
	int portraitX[4] = {0, 0, 0, 0};
	// Premier lancement : un petit mot invite à regarder l'engrenage du poignet, qui bat doucement,
	// tant que le menu n'a jamais été ouvert.
	bool gearHint = false;
	// (1.9) L'astuce à montrer au même endroit (TipId, tips.h ; -1 : aucune), et les cases d'inventaire
	// occupées (48), pour savoir quelle rangée est pleine.
	int tipId = -1;
	int spellCount = 7;      // (1.33) les sorts du livre : la hauteur de son bloc de pierre
	bool spellsNone = false; // (1.10.2) le jeu ne montre pas encore son livre : pas de fenêtre
	bool spellsMany = false; // le livre a plus d'un sort (l'astuce des sorts parle alors du suivant)
	// Le grand écran est caché (donjon 3D : il n'apparaît que lorsqu'on en a besoin).
	bool screenHidden = false;
	// Mode cinéma : l'écran est courbe (un cylindre de ce rayon autour du joueur ; 0 = plat) et ne se
	// déplace ni ne se redimensionne à la main (sa taille est un réglage).
	float curveRadius = 0.0f;
	bool screenLocked = false;
	bool sceneOverLine = false;
	const uint8_t *compassRgb = nullptr; // (1.25.3) la boussole du jeu, 32 x 28, RVB ; change avec compassSerial
	uint32_t compassSerial = 0;
	const uint8_t *sheetRgb = nullptr; // (1.33) la fiche d'un personnage ouverte à part, 208 x 120, RVB (nul : fermée)
	uint32_t sheetSerial = 0;
	bool scrollGift = false;      // (1.26) le livre de sorts est en train d'apparaître, sur la pierre du jeu
	bool compassGift = false;     // (1.25.3) la boussole est en train d'apparaître, dans la colonne du jeu
	int partyHas = 0;             // (1.16.1) bit 0 la boussole, 1 l'atlas, 2 la lanterne
	bool stripUnsafe = false;     // (1.15.1) l'image du jeu n'est pas (ou vient de cesser d'être) celle du donjon : ne pas y relever les icônes du bras
	bool sceneOverColumn = false; // (1.1) l'image d'une scène sur la colonne de la boussole (x 288-320 en haut)   // (0.98) l'image d'une scène descend sur la ligne de messages (les textes du jeu coupés)
	bool screenFrameless = false; // (0.98) l'écran sans cadre doré (le cinéma, un menu du jeu montré seul) : les coins tout contre
	bool screenOnWrist = false; // (0.96) un menu du jeu montré seul, au-dessus du poignet de l'engrenage : il ne se déplace pas
	// Mode cinéma en partie. (1.15 : les fenêtres du jeu ne bougent pas pendant une scène.)
	// L'atlas est caché. Elles ne se déplacent pas à la main pendant ce temps.
	bool cinemaOn = false;
	bool columnBeside = false; // (1.30.2) une image de scène est là : la Colonne se range à côté
	float cinemaYaw = 0.0f;
	// L'atlas : sa fenêtre est montrée (réglage) et la carte (nulle : pas de fenêtre).
	bool atlasOn = false;
	const UiMap *map = nullptr;
	// Les 48 cases d'inventaire dessinées par le jeu (8 par rangée, 6 rangées, 176 x 132, RVB) : la
	// fenêtre d'inventaire de l'application (barre rapide + grille). Nul : la bande du jeu.
	const uint8_t *invRgb = nullptr;
	uint32_t invSerial = 0;
	double time = 0.0;

};

struct UiFrameOutput {
	// Pointeur de la souris du jeu
	bool pointerValid = false;
	bool tipsOn = true; // (1.13) kUiActionChooseTips : les notes d'aide, oui ou non
	bool subtitlesOn = true; // (1.33) kUiActionChooseSubtitles
	int language = -1; // kUiActionChooseLanguage : la langue choisie (UiLanguage)
	float gu = 0, gv = 0; // 0..1 dans l'image du jeu
	bool buttonsToGame = false; // les clics de cette image vont au jeu
	// Lueur du pointeur
	bool hitValid = false;
	Vec3 hit = {0, 0, 0}, hitRight = {0, 0, 0}, hitUp = {0, 0, 0};
	float hitRadius = 0.0f;
	float hitPixel = 0.0f;    // l'écran ou une fenêtre du jeu visé : mètres par pixel du jeu (0 : autre chose)
	bool pointerLong = false; // le doigt ne vise ni l'écran ni un panneau : rayon entier, pour viser les poignées
	// Déplacement à la poignée
	bool dragging = false;        // un panneau ou l'écran est tenu (le joystick droit le règle)
	bool screenDragging = false;  // … et c'est l'écran principal
	bool wristLiftChanged = false; // (1.2) une tige lâchée : la hauteur d'une fenêtre du poignet a changé
	bool screenResizing = false;  // un coin de l'écran est tenu : appliquer screenZoom à sa taille
	Vec3 screenCenter = {0, 0, 0}; // où le joueur veut l'écran
	float screenZoom = 1.0f;      // facteur à appliquer à sa taille
	bool layoutChanged = false;   // à mémoriser
	bool grabbed = false, released = false; // retours haptiques
	bool snapped = false;                   // (1.26) le sac ou le livre vient de se décoller ou de se recoller
	// Clavier
	int keyCount = 0;
	unsigned keys[4] = {0, 0, 0, 0}, keyMods[4] = {0, 0, 0, 0};
	int action = kUiActionNone;
	int invSlot = -1;      // la case d'inventaire cliquée (0..47)
	// Le bloc des personnages (la ligne de messages au-dessus) tel qu'il est posé : la bande de texte
	// du jeu (une conversation) vient s'y poser, à l'endroit où le jeu la dessine.
	bool partyBlockValid = false;
	Vec3 partyBlockTopLeft = {0, 0, 0}, partyBlockRight = {1, 0, 0}, partyBlockUp = {0, 1, 0};
	float partyBlockPixel = 0.0f;                // mètres par pixel du jeu (en largeur)
	float partyBlockGameX = 0.0f, partyBlockGameY = 0.0f; // le coin haut gauche, dans l'image du jeu
	float partyBlockGameW = 0.0f, partyBlockGameBottom = 0.0f; // sa largeur, sa dernière ligne (+1)
	int colBag = 0; bool colBook = false;        // (1.24) « Colonne » : le sac (0, 1, 2) et le livre de sorts ouverts
	// (1.27) La page des contrôles, quand elle est ouverte : les vraies manettes se posent de chaque côté
	bool controlsShown = false;
	SceneState::Controller controls[2]; // (gauche, droite ; 1.28 : ce qui s'allume et les fils vers les étiquettes)
	// (1.26) « Colonne » : où montrer le livre de sorts qui apparaît, à la place du livre ouvert (l'image du jeu, 104 sur 64)
	bool giftValid = false;
	Vec3 giftCenter = {0, 0, 0}, giftRight = {1, 0, 0}, giftUp = {0, 1, 0};
	float giftHalfW = 0.0f, giftHalfH = 0.0f;
	bool partyBlockLiveLine = false;             // sa ligne de messages est celle du moment
	float floppyHold = 0.0f;     // (0.97) la disquette tenue : de 0 à 1, vers le chargement rapide (2 s)
	bool restClick = false;      // le repos (ZZZ) du dessus de la main droite cliqué : un clic sur le bouton du jeu
	// (1.9) Pour les astuces : ce qui est à l'écran en ce moment, et ce que le joueur vient de faire
	bool tipClosed = false;      // la note visée, fermée de la gâchette
	bool zzzShown = false, atlasIconShown = false, windowsShown = false;
	bool tipShown = false;       // (1.9.2) la note est vraiment à l'écran
	// (1.29) « Colonne » : la place d'une fiche de personnage, contre elle, du côté opposé au sac
	bool sheetValid = false;
	Vec3 sheetCenter{0, 0, 0}, sheetRight{1, 0, 0}, sheetUp{0, 1, 0};
	float sheetHalfW = 0.0f, sheetHalfH = 0.0f;
	int sheetX = -1, sheetY = -1; // (1.33) un clic sur la fiche à part, en pixels du jeu
	int invRow = -1;             // la rangée visible de l'inventaire fermé (-1 : ouvert, ou pas de fenêtre)
	bool bagAim = false;         // le sac ouvert sur une seule colonne est visé : le joystick droit en change
	bool invStore = false;       // (1.30) la bourse cliquée, un objet en main : le ranger
	int quickSlots = 8;          // (1.30) les cases de la barre rapide (« Colonne » : six)
	bool invSort = false;        // (1.25.1) trier le sac, sans la barre rapide
	int invSortColumns = 0;      // le sac en colonnes : la barre rapide à droite (1) ou à gauche (2)
	bool invTabUsed = false;     // un onglet de l'inventaire cliqué
	bool gearMenuOpened = false; // le joueur a ouvert le menu du poignet (l'invitation peut disparaître)
	bool clicked = false;
	bool keyPressed = false; // (1.10) une touche du clavier vient d'être tapée (au doigt ou à la gâchette)
	bool keyTick = false;  // (0.91) la touche visée du clavier vient de changer
	int pokeHand = -1;         // une touche du clavier touchée du doigt (la main, pour vibrer)
	bool gameClick = false;    // (gâchette maintenue pour déplacer) un appui bref : un clic au jeu, ici
	bool pressPending = false; // la gâchette vient d'être enfoncée sur une fenêtre : rien au jeu encore
	// Mode développeur
	bool devSubmit = false; // « Enregistrer le rapport »
	int devTicket = 0;      // le billet choisi pour le rapport (0 : aucun)
	bool devReportOpen = false; // la fenêtre du rapport est ouverte (le clavier écrit la note)
	int devFocus = 0;           // ... et où : 0 la note, 1 le nom
	int testAnswer = 0;         // (application d'essai) la réponse cliquée sur la fiche (TestAnswer)
	int testBrowse = 0;         // ... ou la fiche d'avant (-1), d'après (+1)
	bool testDone = false;      // ... ou « J'ai terminé »
};

class Ui {
public:
	Ui();
	~Ui();

	// À appeler une fois, contexte OpenGL actif.
	void initGl(bool srgb);
	// Étiquettes des boutons d'options.
	void setOptions(bool fireOn, bool detached);
	// Le donjon en 3D (menu du poignet) : 0 non, 1 oui avec l'écran au besoin, 2 oui avec l'écran toujours.
	void setDungeonOption(int mode);
	// Mode immersif : l'interface en fenêtres (0) ou classique (1, la barre du bas du jeu : les
	// personnages, les flèches et la ligne d'objets d'origine), montrée dans les réglages VR.
	void setHudClassic(bool classic);
	bool hudClassic() const;
	// L'interface du mode immersif : 0 tout regroupé (un seul bloc dans un cadre), 1 classique (la
	// barre du bas du jeu), 2 des fenêtres séparées (chacune se place et se redimensionne seule).
	void setHudMode(int mode);
	int hudMode() const;
	void showTips(int page); // (1.27.1) la liste des astuces, à cette page (le banc d'essai)
	int helpPage() const;          // (1.27.2) la page des contrôles montrée : 0 ou 1
	void setHelpPage(int page);
	bool helpFullSize() const;     // … son texte a sa taille normale (sinon : trop de lignes)
	void setStick(int id, int side, float off, float scale); // (1.37) collée à un bord de l'écran du jeu
	int stickSide(int id, float &off, float &scale) const;
	void replaceParty(); // les personnages à leur place par défaut, à la prochaine image
	void setSheetOff(bool off, const UiPlacement &at); // (1.35)
	bool sheetOff(UiPlacement &at) const;
	void setSheetSide(int side); // (1.37.1)
	int sheetSide() const;
	void setColumnOff(bool bag, bool book, int last); // (1.26) … ce qui est décollé, et comment le sac se rouvre (réglages)
	void columnOff(bool &bag, bool &book, int &last) const;
	void setBagRight(bool right); // (1.28) le sac se colle, et s'ouvre, à droite de la colonne (à gauche d'origine)
	bool bagRight() const;
	void setBookTop(bool top); // (1.32) le livre de sorts collé au-dessus de la colonne
	bool bookTop() const;
	void stepBag(bool right); // « Colonne », le sac à une colonne : celle d'à côté, en boucle (ses flèches, ou le joystick)
	void setColumn(int bag, bool book); // (1.24) « Colonne » : ce qui est ouvert (le banc d'essai)
	// Le mode cinéma, montré dans les réglages VR : la taille de l'écran (0 moyen, 1 grand, 2 petit,
	// 3 sans), et l'intro et les menus d'avant la partie dans le noir aussi.
	void setCinema(int size, bool intro);
	// L'inventaire collé sous les personnages (fenêtres) ; détaché par son bouton, recollé en le
	// reposant contre eux. Enregistré avec les fenêtres.
	void setInventoryGrouped(bool grouped);
	bool inventoryGrouped() const;
	// Pareil pour la colonne de la boussole, collée à droite du livre de sorts.
	void setColumnGrouped(bool grouped);
	bool columnGrouped() const;
	// Langue des textes (UiLanguage).
	void setLanguage(int language);
	// Deux lignes d'information affichées sous le clavier (Latin-1).
	void setInfo(const std::string &line1, const std::string &line2);
	// La police des menus du jeu (FONT9P.FNT), cherchée dans les .PAK du dossier du jeu : les
	// fenêtres de l'application prennent alors l'écriture du jeu. Sans elle, une police de secours.
	bool loadGameFont(const std::string &gameDir);
	// Disposition par défaut : autour de l'écran tel qu'il est placé à cet instant.
	void resetLayout(const UiFrameInput &in);
	// La fenêtre des personnages seule, à sa place par défaut (l'interface vient de changer).
	void placeParty(const UiFrameInput &in);
	// Les réglages VR (choisis dans le menu du jeu) : la fenêtre s'ouvre devant le joueur.
	void openMenu();
	bool testOpen() const; // (application d'essai) la fiche « Mon test » est à l'écran
	void closeMenu(); // (1.10.2) les réglages VR, leurs sous-menus et leurs fenêtres
	int stripVersion() const; // (1.16.1, le banc) change avec le dessin des icônes du bras
	bool settingsOpen() const; // les réglages VR (ou un de leurs sous-menus) sont ouverts
	// Le mode VR (0 immersif, 1 classique, 2 réalité mixte) et, hors immersif, la vue (0 grand écran,
	// 1 fenêtres, 2 PC 486), montrés dans les réglages VR.
	void setVrState(int mode, int view);
	// Rappel (la première fois en vue classique ou en réalité mixte) : L3 change la vue.
	void openViewNotice();
	void openDevPanel(int kind); // mode développeur : 3 un rapport
	// Livre de sorts replié (le bandeau et les messages seulement) ou ouvert.
	bool spellsCollapsed() const;
	void setSpellsCollapsed(bool collapsed);
	// L'atlas : la fenêtre repliée (le bandeau seul) ou ouverte ; le réglage montré dans le menu VR.
	bool inventoryExpanded() const;
	void setInventoryExpanded(bool expanded);
	bool atlasCollapsed() const;
	void setAtlasCollapsed(bool collapsed);
	void setAtlasOption(bool on);
	void setMapClassic(bool on); // la carte comme dans le jeu : pas de minicarte, la page du jeu en mode cinéma
	void setMapWrist(int side);  // (0.94) la minicarte au-dessus d'un poignet : 0 non (flottante), 1 oui (0.96 : celui de l'engrenage)
	void setLeftHanded(bool on); // (0.96) gaucher : les boutons des poignets changent de main, les fenêtres du poignet aussi
	float wristMenuScale() const; // (0.96) les menus au poignet : mètres par pixel, réglés par un coin
	float wristMenuLift() const; // (1.2) la hauteur des menus au poignet au-dessus de la manchette (m), réglée par leur tige
	void setWristMenuLift(float m);
	float wristMapLift() const;  // (1.2) celle de la carte au poignet
	void setWristMapLift(float m);
	WristAdjust wristAdjust(int k) const;          // (1.5) le réglage à la main : 0 les menus, 1 la carte
	void setWristAdjust(int k, const WristAdjust &a);
	void setWristMenuScale(float s);
	float wristMapWidth() const;      // (0.95) sa largeur en mètres (10 à 40 cm), réglée par un coin
	void setWristMapWidth(float w);
	// Le confort (sous-menu des réglages VR) : montré, et changé par le joueur (kUiActionComfortChanged).
	void setComfort(const UiComfort &c);
	const UiComfort &comfort() const;
	// Profils de manettes : « Classique » (toujours là, intouchable) et ceux du joueur. buttonMap :
	// ce que fait chaque bouton (UiButtonSlot -> UiButtonFn) en ce moment, changements en cours dans
	// la fenêtre de modification compris.
	const uint8_t *buttonMap() const;
	void addProfile(const std::string &name, const uint8_t *fns);
	void selectProfile(const std::string &name);
	std::string profilesText() const; // lignes « profil … » et « profilactif … » des réglages
	bool hasLayout() const { return placed; }
	void setHasLayout(bool v) { placed = v; }
	void setClassicColumn(bool on); // (1.35) la Colonne dans les vues classiques

	// Une fois par image : calcule le pointeur, gère les poignées et le clavier, et remplit
	// les panneaux et poignées de la scène.
	void update(const UiFrameInput &in, UiFrameOutput &out, SceneState &scene);

private:
	void updateFrame(const UiFrameInput &in, UiFrameOutput &out, SceneState &scene);
	struct Frame; // (1.5.3) une image, en étapes (ui_frame.cpp)

public:

	UiPlacement placement[kUiPanelCount];
	// Mode cinéma : la disposition des fenêtres du jeu pendant les scènes, réglée à la main (à la
	// première fenêtre déplacée ; le lacet est relatif à l'écran courbe). Sans elle, elles suivent
	// l'écran et passent dessous d'elles-mêmes.
	UiPlacement cinePlacement[kUiPanelCount];
	bool cineCustom = false;
	static UiPlacement defaultHelpPlacement(float yaw);
	static const char *panelKey(int id);

private:
	struct Impl;
	void switchMode(int mode, bool column);
	Impl *d;
	bool placed = false;
};

} // namespace lolvr

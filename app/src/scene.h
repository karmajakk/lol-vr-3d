// lol-vr — rendu du décor 3D autour de l'écran du jeu (OpenGL ES 3, indépendant de la plateforme).
#pragma once

#include "vecmath.h"

namespace lolvr {

enum Environment {
	kEnvLibrary = 0,          // bibliothèque médiévale, écran dans un cadre ouvragé
	kEnvPassthroughFrame = 1, // la vraie pièce du joueur, écran dans le cadre
	kEnvPassthroughCrt = 2,   // la vraie pièce du joueur, moniteur cathodique
	kEnvLibraryCrt = 3,       // la bibliothèque, moniteur cathodique (le PC 486)
	kEnvCount
};
// La bibliothèque est autour (avec l'écran dans son cadre ou le PC 486)
inline bool isLibraryEnv(int env) { return env == kEnvLibrary || env == kEnvLibraryCrt; }
// L'écran est un moniteur cathodique (le PC 486)
inline bool isCrtEnv(int env) { return env == kEnvPassthroughCrt || env == kEnvLibraryCrt; }


struct HandState {
	bool visible = false;
	Vec3 pos = {0, 0, 0}; // pose de visée de la manette
	Quat rot = {0, 0, 0, 1};
	float trigger = 0.0f;
	float grip = 0.0f;
	bool pointing = false; // cette main dirige le pointeur
};

struct SceneState {
	int environment = kEnvLibrary;
	int theme = 0;
	double time = 0.0;

	// Écran du jeu : centre, orientation, largeur de l'image en mètres, rapport hauteur / largeur
	// (0,75 pour l'image entière ; autre valeur quand seule la vue du donjon est affichée).
	Vec3 screenPos = {0, 0, -2.2f};
	Quat screenRot = {0, 0, 0, 1};
	float screenWidth = 2.4f;
	float screenAspect = 0.75f;

	// Origine de la pièce (au sol, sous le joueur) et son orientation.
	Vec3 roomPos = {0, -1.2f, 0};
	float roomYaw = 0.0f;

	HandState hands[2];
	bool hitValid = false;
	Vec3 hit = {0, 0, 0};
	float clickPulse = 0.0f; // 1 au moment du clic, retombe vers 0

	Vec3 screenGlow = {0.1f, 0.1f, 0.1f}; // couleur moyenne de l'image du jeu (linéaire)
	unsigned gameTexture = 0;             // texture OpenGL de l'image du jeu (mode cathodique)
	int gameWidth = 320, gameHeight = 200;

	// Panneaux flottants : une portion d'image (celle du jeu, ou une texture à part) agrandie avec
	// des pixels nets, dans une bordure en laiton. Repère : right/up unitaires, demi-dimensions en mètres.
	struct Panel {
		bool visible = false;
		float alpha = 1.0f;
		Vec3 center = {0, 0, 0}, right = {1, 0, 0}, up = {0, 1, 0};
		float halfW = 0.1f, halfH = 0.05f;
		float u0 = 0, v0 = 0, u1 = 1, v1 = 1; // portion de l'image (0..1, v vers le bas)
		unsigned texture = 0;                 // 0 = image du jeu
		int texW = 0, texH = 0;
		float border = 0.009f;                // largeur de la bordure, en mètres
		float hot[4] = {0, 0, 0, 0};          // zone mise en valeur (u0, v0, u1, v1), vide = aucune
		bool hotOutline = false;              // la zone mise en valeur n'est qu'encadrée (pas de voile)
		bool hotKey = false;                  // (0.91) la zone mise en valeur est la touche visée du clavier
		bool blank = false;                   // fenêtre éteinte : du noir à la place de l'image
		bool cutout = false;                  // image détourée (alpha), sans bordure : le curseur du jeu
		bool onTop = false;                   // dessiné par-dessus tout (sans test de profondeur)
		bool likeGame = false;                // (1.28.2) une fenêtre de l'app qui imite celles du jeu : éclaircie comme elles
		float fine = 2.0f;                    // (1.28.2) à partir de cette hauteur (v), des pixels deux fois plus fins : le petit texte du pied
		float edgeBrown = 0.0f;               // un bord brun, en pixels du jeu, à la place des siens (la zone de texte)
		float light = 1.0f;                   // (1.12.2) la lumière du donjon sur la vue en direct posée sur un mur
		// (1.12.2) Découpé en bandes de colonnes, chacune étirée jusqu'en bas du panneau : (de, à, en part de la
		// largeur ; le bas de l'image de cette bande). nullptr : l'image entière.
		const float (*bands)[3] = nullptr;
		int bandCount = 0;
		float bend = 0.0f;                    // (1.25.3) courbé autour de celui qui regarde, comme l'écran du cinéma : le rayon (0 : plat)
		int sharp = -1;                       // (1.30.2) 0 ou 1 : montré par sa propre couche du casque, à pleine résolution, comme l'écran du jeu (Scene::renderSharp)
		int layer = 0;                        // ordre de dessin : rapproché de 4 cm par cran (-1 le cadre d'un groupe, 1 l'inventaire ouvert, 2 les onglets)
	};
	static const int kMaxPanels = 24;         // 21 pour l'interface (fenêtres, boutons, poignets : 0.96, les icônes), un mur vivant, la bande de texte, le curseur du jeu
	Panel panels[kMaxPanels];
	static const int kSharp = 3; // (1.34 : la page des manettes en a trois, ses boutons et une colonne d'étiquettes par main)
	bool sharpReady[kSharp] = {};      // (1.30.2) cette couche est prête : le panneau n'est plus qu'une ouverture dans le décor

	// Poignées en laiton : on les attrape pour déplacer un panneau ou l'écran.
	struct Handle {
		bool visible = false;
		float alpha = 1.0f;
		Vec3 center = {0, 0, 0}, right = {1, 0, 0}, up = {0, 1, 0};
		float halfW = 0.05f, halfH = 0.012f;
		float glow = 0.0f; // 1 = visée ou tenue
	};
	static const int kMaxHandles = 16; // (1.2 : et les deux tiges du poignet)
	Handle handles[kMaxHandles];

	// (1.27) Les vraies manettes, à côté de la page des contrôles (leur modèle : Scene::setController)
	struct Controller {
		bool visible = false;
		Mat4 at = identity();
		bool dressed = false;                        // (1.28) ses pièces sont repérées : fer, cuir et laiton
		float lit[7] = {0, 0, 0, 0, 0, 0, 0};        // … celles qu'on enfonce (ControllerPiece)
		float press[7] = {0, 0, 0, 0, 0, 0, 0};      // (1.34.1) … de combien, de 0 à 1
		unsigned letters = 0;                        // … l'image de ses lettres (A, B, X, Y, menu : cinq cases)
		float stick[2] = {0, 0};                     // … et où penche le joystick (droite, haut)
		static const int kMaxWires = 16;
		int wires = 0;                               // … les fils vers ses étiquettes, dans le monde
		Vec3 wire[kMaxWires][2] = {};
		bool wireLit[kMaxWires] = {};                // (1.38) … ceux du bouton qu'on enfonce
		float wireR = 0.0008f;
	};
	Controller controllers[2];

	// Lueur du pointeur : repère du plan touché (par défaut, celui de l'écran).
	Vec3 hitRight = {0, 0, 0}, hitUp = {0, 0, 0};
	float hitRadius = 0.0f; // 0 = valeurs par défaut
	bool pointerLong = false; // rayon entier (le doigt ne vise ni l'écran ni un panneau)

	// Donjon en 3D (lol-vr-3d) : remplace la pièce autour du joueur quand il est affiché.
	bool dungeonVisible = false;
	bool screenVisible = true; // le grand écran (et son cadre) est affiché
	Mat4 dungeonModel = identity(); // repère du niveau -> monde
	float dungeonLight = 1.0f;
	bool screenFrameless = false; // l'écran sans son cadre (le menu du jeu seul ; 1.13 : la réalité mixte)
	float dungeonReach = 11.0f; // jusqu'où porte la lumière (la lanterne)
	float dungeonTint[10] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0}; // un sort qui change les couleurs de toute la vue (matrice, part)

	// Mode cinéma (une scène, une boutique, une cinématique) : le monde s'efface au noir et l'image
	// du jeu apparaît sur un écran courbe, sans cadre, avec un halo de ses couleurs. 0 éteint, 1 plein.
	float cinema = 0.0f;
	Vec3 cinemaPos = {0, 0, -2.0f};  // centre de l'écran
	Quat cinemaRot = {0, 0, 0, 1};   // son repère (l'axe du cylindre est en +Z local, à cinemaRadius)
	float cinemaRadius = 2.0f;       // rayon du cylindre (la distance du joueur)
	float cinemaHalfAngle = 0.45f;   // demi-largeur, en radians
	float cinemaHalfH = 0.5f;        // demi-hauteur, en mètres
	float cinemaRect[4] = {0, 0, 1, 1}; // portion de l'image du jeu (u0, v0, u1, v1)
	Vec3 cinemaEdge[4] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}}; // couleurs des bords (gauche, droite, haut, bas ; linéaires)
	unsigned int cinemaTexture = 0;  // l'image de l'écran courbe (0 : celle du jeu)
	unsigned int cinemaPrevTexture = 0; // une image d'avant, en fondu par-dessus (le garde avant son gros plan)
	float cinemaPrevMix = 0.0f;         // sa part (1 : elle seule ; 0 : plus du tout)
	bool cinemaBlack = false;      // l'écran courbe tout noir (la dernière image d'avant le noir du jeu qui revient un instant)
	// La zone de texte du jeu (et ses boutons de réponse), collée sous l'image sur l'écran courbe :
	// la part de la hauteur qu'elle prend (0 : aucune), et ce qu'elle montre (u0, v0, u1, v1).
	float cinemaBandFrac = 0.0f;
	float cinemaBandRect[4] = {0, 0, 1, 1};
	float cinemaScreenAlpha = 1.0f;  // l'écran et son halo (éteints quand rien n'est à montrer)
	// (1.16) Le donjon autour de la scène, à peine éclairé : la part qu'on en voit (0 : le noir complet), telle que
	// l'œil la perçoit. Rien contre l'image, il ne paraît que peu à peu en s'en éloignant.
	float cinemaAround = 0.0f;
	// (Essai, gestures.h) La lumière du sort dans une main (-1 : aucune), et la lame de celui qui est prêt à frapper.
	int orbHand = -1, orbLevel = 0, bladeHand = -1;
	float orbAge = 0.0f;
	bool bladeShoots = false; // une flèche au lieu de la lame : le monstre est au loin
	bool screenCurved = false; // (1.18) l'écran, son cadre et son trou courbés (kScreenCurve)
	// (1.17) Le cadre doré autour de la vue du jeu gardée derrière un menu passé au poignet (vue Fenêtres).
	bool keepFrame = false;
	Vec3 keepPos = {0, 0, 0};
	Quat keepRot = {0, 0, 0, 1};
	float keepW = 1.0f, keepAspect = 0.75f;
	Vec3 cinemaVoid = {0, 0, 0};     // la teinte du fond (linéaire), presque noire

	// --- Confort ---
	float gamma = 1.0f;     // luminosité de la vue du jeu (donjon 3D, écran, mode cinéma) : une puissance < 1 l'éclaircit
	float vignette = 0.0f;  // bords de la vue assombris (0 aucun .. 1), pendant un pas ou un virage
	float vignetteInner = 0.8f, vignetteOuter = 1.4f; // (en tangente de l'angle depuis l'axe du regard)
	float blackout = 0.0f;  // (1.25.1) tout au noir (0 .. 1) : le jeu se ferme
	float flash = 0.0f;     // un coup dans le dos : les bords de la vue rougissent un instant (0 .. 1)
};

// L'écran courbe du mode cinéma : le point (repère local de l'écran) à l'angle a (radians, 0 au
// centre) et à la hauteur y. L'axe du cylindre est vertical, en (0, y, radius).
// (1.18) Le grand écran courbé : son rayon, en largeurs d'écran.
const float kScreenCurve = 2.6f;

inline Vec3 cinemaPoint(float radius, float a, float y) { return Vec3{radius * sinf(a), y, radius * (1.0f - cosf(a))}; }

class Dungeon;

class Scene {
public:
	Scene();
	~Scene();

	// srgbTarget : vrai si l'image de destination est au format sRGB.
	bool init(bool srgbTarget);
	// Image fournie par le joueur. slot 0 : vue par la fenêtre ; slot 1 : portrait au-dessus de la
	// cheminée ; slots 2 et 3 : deux autres tableaux. rgba : w x h pixels, première ligne en haut. À appeler après init(), sur le fil OpenGL.
	void setController(int hand, const struct Model3D &model); // (1.27 ; images déjà décodées)
	void setImage(int slot, const unsigned char *rgba, int w, int h);
	// À appeler une fois par image, avant render() : thèmes, objets animés.
	void prepare(const SceneState &state);
	// Dessine une vue. Le tampon de destination (couleur + profondeur) doit être lié et le
	// viewport réglé ; la fonction l'efface elle-même. Le résultat est en alpha prémultiplié :
	// alpha 0 = transparent (image du jeu en dessous, ou passthrough).
	// (1.30.2) Dessine à plat, dans le tampon lié (w x h), le panneau « sharp == slot » préparé par prepare(). Rend ce panneau, ou nullptr.
	const SceneState::Panel *renderSharp(const SceneState &s, int slot, int w, int h);
	void render(const Mat4 &view, const Mat4 &proj, const SceneState &state);

	// Vrai quand l'image du jeu doit être affichée par un calque « quad » sous le décor.
	static bool usesQuadLayer(int environment) { return !isCrtEnv(environment); }
	// Vrai quand les textures sont prêtes (le décor apparaît alors en fondu).
	bool ready() const;
	// Le donjon en 3D, dessiné à la place de la pièce quand state.dungeonVisible est vrai.
	void setDungeon(const Dungeon *dungeon);

private:
	struct Impl;
	Impl *d;
};

} // namespace lolvr

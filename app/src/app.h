// lol-vr-3d — l'application du casque : ce que tous ses fichiers partagent (l'état de l'application,
// les types, les constantes) et la liste de leurs fonctions. Le découpage (0.87) :
//   main_xr.cpp       la boucle principale (android_main)
//   xr_platform.cpp   OpenXR, EGL, les images des yeux, les événements du casque, la présence
//   xr_meta.cpp       ce qui est propre aux casques Meta (la réalité mixte, XR_FB_passthrough)
//   audio_out.cpp     la sortie du son (AAudio)
//   mic.cpp           la voix après le geste « bug » (application d'essai seulement)
//   game.cpp          le cœur du jeu (ScummVM) : lancement, fichiers manquants
//   input.cpp         les manettes, les touches envoyées au jeu
//   settings.cpp      les réglages mémorisés
//   placement.cpp     la place de l'écran, de la pièce, le mode VR, la luminosité
//   game_events.cpp   ce qui se passe dans le jeu : vibrations, sons, coups
//   screen_layout.cpp ce que montre l'écran, le mode cinéma, la bande de texte
//   decor.cpp         les images du joueur pour le décor
//   ui_bridge.cpp     l'interface (ui*.cpp) branchée sur le jeu, le doigt dans le donjon
//   devreport.cpp     le mode développeur : rapports de bug
//   dungeon_view.cpp  le donjon 3D, les objets en vol, le son 3D
//   render.cpp        le rendu : l'image du jeu, la scène, chaque image du casque
//   util.cpp          petites conversions, fichiers, journal
#pragma once

#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <jni.h>

#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <aaudio/AAudio.h>
#include <android/asset_manager.h>
#include <android/configuration.h>
#include <android/log.h>
#include <android/native_activity.h>
#include <android_native_app_glue.h>

#define XR_USE_PLATFORM_ANDROID
#define XR_USE_GRAPHICS_API_OPENGL_ES
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#if __has_include("lolvr_version.h")
#include "lolvr_version.h"
#endif
#ifndef LOLVR_VERSION_NAME
#define LOLVR_VERSION_NAME "dev"
#endif
// Le commit de la compilation ; et l'application d'essai (scripts/build.sh, LOLVR_ESSAI=1) : le geste « bug » n'existe que là.
#ifndef LOLVR_COMMIT
#define LOLVR_COMMIT "inconnu"
#endif
#ifndef LOLVR_ESSAI
#define LOLVR_ESSAI 0
#endif

#include "spatial.h"
#include "tips.h"
#include "frame_checks.h"
#include "ambience.h"
#include "core_host.h"
#include "devtools.h"
#include "bug_marker.h"
#include "test_cards.h"
#include "wrist_arrival.h"
#include "libretro.h"
#include "proctex.h"
#include "room.h"
#include "dungeon.h"
#include "dungeon_data.h"
#include "gestures.h"
#include "bag_stick.h"
#include "item_use.h"
#include "spell_stick.h"
#include "scene.h"
#include "model3d.h"
#include "ui.h"
#include "vecmath.h"

#include <ctype.h>
#include <dirent.h>



#define LOG_TAG "lolvr"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

#ifndef GL_SRGB8_ALPHA8
#define GL_SRGB8_ALPHA8 0x8C43
#endif

using lolvr::Ambience;
using lolvr::CoreHost;
using lolvr::Frame;
using lolvr::Mat4;
using lolvr::Quat;
using lolvr::Scene;
using lolvr::SceneState;
using lolvr::Vec3;
using lolvr::clampf;
using lolvr::wrapAngle;
using lolvr::quatYaw;

namespace lolvrapp {

struct Egl {
	EGLDisplay display = EGL_NO_DISPLAY;
	EGLConfig config = nullptr;
	EGLContext context = EGL_NO_CONTEXT;
	EGLSurface surface = EGL_NO_SURFACE;
};

#define XR_CHECK(call)                                                        \
	do {                                                                      \
		XrResult xrCheckRes = (call);                                         \
		if (XR_FAILED(xrCheckRes)) {                                          \
			LOGE("OpenXR : %s a échoué (%d)", #call, (int)xrCheckRes);        \
			return false;                                                     \
		}                                                                     \
	} while (0)

struct Swapchain {
	XrSwapchain handle = XR_NULL_HANDLE;
	int32_t width = 0;
	int32_t height = 0;
	std::vector<XrSwapchainImageOpenGLESKHR> images;
};

enum Hand { kLeft = 0, kRight = 1 };

// Images du joueur : fenêtre, portrait, quatre tableaux.
const int kImageSlots = 6;

struct Button {
	bool down = false;
};

// Image du jeu dans son calque : 1600x1200 au centre, plus une marge noire.
const int kSharpSize = 1440; // (1.30.2) les couches des menus de l'app
const int kQuadImageW = 1600, kQuadImageH = 1200, kQuadMarginX = 16, kQuadMarginY = 12;

// Extension GL_EXT_multisampled_render_to_texture (anticrénelage sans copie, standard sur Quest).
typedef void(GL_APIENTRY *RenderbufferStorageMultisampleFn)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);

typedef void(GL_APIENTRY *FramebufferTexture2DMultisampleFn)(GLenum, GLenum, GLenum, GLuint, GLint, GLsizei);

const int kEnvCount = lolvr::kEnvCount;

// (1.9.1) Le moment qu'un rapport de bug raconte (devreport.cpp) ; oublié après deux minutes.
const double kDevMomentFor = 120.0;
// (application d'essai) mic.cpp : vingt secondes de voix après le geste « bug ». Un fil à part ; l'appli ne lit que l'état, puis le
// son quand l'état est fini.
struct MicClip {
	enum State { kOpening, kListening, kDone, kFailed };
	std::atomic<int> state{kOpening};
	std::atomic<bool> stop{false};
	int rate = 0;
	std::vector<int16_t> samples;
	std::string error;
};

struct DevMoment {
	bool ok = false, viewWanted = false;
	double at = 0.0;
	int level = 0, block = 0, direction = 0;
	std::string journal;
	std::vector<uint8_t> game;         // l'image du jeu, en PPM
	std::vector<uint8_t> view;         // l'œil gauche, brut
	int viewW = 0, viewH = 0;
	bool bothEyes = false;             // (le geste « bug ») l'œil droit aussi
	std::vector<uint8_t> viewRight;
	int gameW = 0, gameH = 0;
	lolvr::DevEye eyes[2];
	lolvr::DevScreen screen;           // (l'écran du jeu, s'il est dans une couche à part : w > 0)
};

// (1.27.1) La boîte de texte, d'origine : en bas devant soi (0,8 m sous les yeux, à 2 m).
const lolvr::UiPlacement kTextPlace = {0.0f, -0.3805f, 2.1541f, 1.30f / 234.0f};

struct App {
	android_app *androidApp = nullptr;
	bool resumed = false;

	Egl egl;

	XrInstance instance = XR_NULL_HANDLE;
	XrSystemId systemId = XR_NULL_SYSTEM_ID;
	XrSession session = XR_NULL_HANDLE;
	XrSpace localSpace = XR_NULL_HANDLE;
	XrSpace viewSpace = XR_NULL_HANDLE;
	XrSpace stageSpace = XR_NULL_HANDLE; // facultatif : donne la hauteur du sol
	XrSessionState sessionState = XR_SESSION_STATE_UNKNOWN;
	bool sessionRunning = false;
	bool exitRequested = false;
	bool gameQuitting = false; // (1.6.1) « Quitter » confirmé dans le menu du jeu : le casque passe au noir (1.25.1 : en fondu) jusqu'à la fermeture
	double quitAt = 0.0;       // … depuis quand

	bool srgb = false;
	std::vector<XrViewConfigurationView> viewConfigs;
	Swapchain eyeSwapchains[2];
	Swapchain quadSwapchain;
	Swapchain sharpSwapchains[lolvr::SceneState::kSharp];        // (1.30.2) le menu VR et une fenêtre de l'app, chacun sa couche (SceneState::Panel::sharp)

	// Réalité mixte (XR_FB_passthrough, xr_meta.cpp)
	bool metaPassthroughExt = false; // le casque la propose
	// (1.27) Les vraies manettes, dont le casque donne le modèle 3D (XR_FB_render_model) : lues à la première
	// ouverture de la page des contrôles, dans un fil à part, jamais gardées sur le disque.
	bool renderModelExt = false;
	struct ControllerJob {
		std::thread thread;
		std::atomic<bool> done{false};
		lolvr::Model3D model[2];
		bool ok[2] = {false, false}, known[2] = {false, false};
		std::string notes;
	};
	std::unique_ptr<ControllerJob> controllerJob;
	bool controllerReady[2] = {false, false}, controllerTried = false;
	bool controllerKnown[2] = {false, false}; // (1.28) ses pièces sont repérées (findControllerPieces)
	std::string controllerNotes; // ce que le casque a donné, pour les rapports (des noms et des tailles, pas le modèle)
	bool controlsShown = false;  // la page des contrôles est à l'écran, avec la place de chaque manette
	lolvr::SceneState::Controller controls[2];
	bool passthroughSupported = false;
	bool passthroughActive = false;
	XrPassthroughFB passthrough = XR_NULL_HANDLE;
	XrPassthroughLayerFB passthroughLayer = XR_NULL_HANDLE;
	PFN_xrCreatePassthroughFB xrCreatePassthroughFB = nullptr;
	PFN_xrPassthroughStartFB xrPassthroughStartFB = nullptr;
	PFN_xrPassthroughPauseFB xrPassthroughPauseFB = nullptr;
	PFN_xrCreatePassthroughLayerFB xrCreatePassthroughLayerFB = nullptr;
	PFN_xrPassthroughLayerSetStyleFB xrPassthroughLayerSetStyleFB = nullptr; // (1.38) facultative : la pièce assombrie
	int roomDimSet = 0; // … l'assombrissement donné au casque
	PFN_xrPassthroughLayerResumeFB xrPassthroughLayerResumeFB = nullptr;
	PFN_xrPassthroughLayerPauseFB xrPassthroughLayerPauseFB = nullptr;

	// Actions
	XrActionSet actionSet = XR_NULL_HANDLE;
	XrPath handPaths[2] = {XR_NULL_PATH, XR_NULL_PATH};
	XrAction aimAction = XR_NULL_HANDLE;
	XrAction triggerAction = XR_NULL_HANDLE;
	XrAction squeezeAction = XR_NULL_HANDLE;
	XrAction stickAction = XR_NULL_HANDLE;
	XrAction stickClickAction = XR_NULL_HANDLE;
	XrAction aAction = XR_NULL_HANDLE, bAction = XR_NULL_HANDLE;
	XrAction xAction = XR_NULL_HANDLE, yAction = XR_NULL_HANDLE;
	XrAction menuAction = XR_NULL_HANDLE;
	XrAction hapticAction = XR_NULL_HANDLE;
	XrSpace aimSpaces[2] = {XR_NULL_HANDLE, XR_NULL_HANDLE};

	// OpenGL
	GLuint fbo = 0;
	GLuint eyeFbo[2] = {0, 0};
	GLuint eyeDepth[2] = {0, 0};
	int msaa = 1; // échantillons par pixel des images des yeux
	bool eyeTargetsChecked = false;
	RenderbufferStorageMultisampleFn renderbufferStorageMultisample = nullptr;
	FramebufferTexture2DMultisampleFn framebufferTexture2DMultisample = nullptr;
	GLuint blitProgram = 0;
	GLint blitTexSize = -1, blitOutSize = -1, blitRect = -1, blitGamma = -1;
	GLuint srcTex = 0;
	int srcTexW = 0, srcTexH = 0;

	// Décor
	Scene scene;
	// Le donjon en 3D (lol-vr-3d)
	lolvr::Dungeon dungeon;
	bool dungeonOk = false;
	char tileset[16] = {0};         // région du niveau (« KEEP », « FOREST1 »...)
	int dungeonMode = 0;            // 0 vue classique, 1 mode immersif (l'écran du jeu seulement quand il le faut)
	int classicEnv = lolvr::kEnvLibrary; // décor de la vue classique (le mode immersif n'en a qu'un)
	bool viewChosen = false;        // le joueur a choisi sa vue au premier lancement
	bool chooserOpen = false;       // la fenêtre du choix de la vue est ouverte
	bool chooserPlaced = false;
	bool titleMenu = false;         // (1.21) le menu du titre du jeu est à l'écran
	bool environmentReset = false;  // (1.13) « Tout recommencer à neuf » : revenir à la bibliothèque à la prochaine image
	bool screenShown = true;        // le grand écran est affiché
	double screenNeededAt = 0;
	double charSceneSince = -1.0; // (une scène d'un personnage devant le donjon : depuis quand)
	// Début d'une nouvelle partie : le noir jusqu'à la première scène, qui passe en mode cinéma.
	bool startWait = false, prevStartGame = false, forceCinema = false, forceSeen = false;
	double guardCloseAt = -1.0; // le gros plan du garde (la première scène) annoncé par le jeu
	double startWaitUntil = 0.0;
	bool startLoaded = false; // (1.34.1) la partie qui commence est une partie chargée
	int startBlock = -1;
	// Mode cinéma (mode immersif) : pendant une scène qui montre sa propre image (boutique, lieu,
	// personnage, cinématique), le monde s'efface au noir et l'image du jeu passe sur un écran courbe,
	// sans cadre, avec un halo de ses couleurs. Taille : 0 moyen, 1 grand, 2 petit, 3 sans (l'ancien
	// écran plat). Avant la partie (intro, menus) aussi, si cinemaIntro.
	int cinemaSize = 0;
	bool cinemaIntro = false;
	bool everStarted = false; // une partie a commencé (après l'intro)
	bool cinemaWanted = false;
	double cinemaSeenAt = -10.0, cinemaTime = 0.0;
	float cinema = 0.0f;   // 0 éteint, 1 plein (le fondu)
	float cinemaW = 0.0f;  // la largeur d'écran qui donne l'angle voulu
	float cinemaScreen = 0.0f; // l'écran courbe lui-même (0..1) : éteint quand rien n'est à montrer
	// L'écran courbe est posé devant la tête (au début de la scène ou au recentrage), à cinemaR, la
	// ligne des yeux des personnages (38 % du haut de l'image) à hauteur des yeux.
	bool cinemaArmed = true, prevGameStarted = false;
	Vec3 cinemaHead = {0, 1.6f, 0}, cinemaCenter = {0, 1.6f, -1.5f};
	float cinemaYaw = 0.0f, cinemaR = 2.0f; // (voir cinemaPresetR)
	// Réglés à la main (poignée, coins, joystick) et gardés : la taille (facteur), la hauteur (en plus
	// de la ligne des yeux). La distance est cinemaR.
	float cinemaZoom = 1.0f, cinemaLift = 0.0f;
	// Sa place, fixe d'une scène et d'une partie à l'autre : face au groupe (l'écart à sa direction), le
	// centre de l'image à une hauteur fixe (prise la première fois à hauteur des yeux), à cinemaR du
	// joueur. Seul le joueur la change, en le déplaçant pendant une scène. (Avant : placé devant la tête
	// à chaque scène, à une hauteur qui suivait la taille de l'image — plus haut, plus bas.)
	float cinemaYawOff = 0.0f;
	bool cinemaHeld = false;         // (1.21) la place des yeux est prise pour la scène en cours (cinemaHead)
	// L'image de l'écran courbe, sa place et sa taille : figées dès que la scène se termine, pour
	// que l'écran s'éteigne sur elle (et non sur la vue du donjon qui revient derrière).
	bool cinemaLive = false, cinemaTexFresh = false;
	float aroundLight = 1.0f;  // (1.16) la clarté du donjon à peine éclairé autour d'une scène (voir render.cpp)
	int placeFaceLevel = -1, placeFaceBlock = -1, placeFaceDir = -1; // (1.27.1) d'où l'on a vu l'image du dernier lieu, sur sa case
	bool placeWasShown = false; // (1.33) le jeu montrait déjà l'image de ce lieu à l'image d'avant
	bool placeBack = false;    // (1.27.1) on vient de se retourner vers elle : son image tout de suite
	bool holdAway = false;     // (1.16.1) sur la case d'un lieu, sans lui faire face
	int holdDir = 0;           // la direction du groupe en y arrivant
	lolvr::Gestures gestures;        // (essai) l'attaque et les sorts par gestes
	lolvr::GestureOutput gestureOut;
	uint32_t gestureBlocked = 0;     // boutons déjà enfoncés quand les gestes reprennent : pas avant leur relâchement
	int gestureFn[2] = {0, 0};       // ce que fait le bouton tenu de chaque main (magie, sort suivant)
	bool cylinderSupported = false; // (1.18) le casque sait courber l'image du grand écran
	bool turnBackArmed = false;     // (1.18) le joystick droit est repassé par son centre : le demi-tour peut venir
	double turnBackSince = -1.0;
	bool turnBackLock = false;      // (1.19) demi-tour fait : pas de virage avant de repasser par le centre
	bool compassPulsed = false; // (1.16.1) la vibration de la boussole, partie avec son bruit
	GLuint cinemaTex = 0;
	int cinemaTexW = 0, cinemaTexH = 0;
	Vec3 cineShowPos = {0, 0, 0};
	Quat cineShowRot = {0, 0, 0, 1};
	float cineShowHalfA = 0.0f, cineShowHalfH = 0.0f, cineShowRect[4] = {0, 0, 1, 1};
	float cineShowBandFrac = 0.0f, cineShowBand[4] = {0, 0, 1, 1};
	Vec3 cinemaEdge[4] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
	float dunYaw = 0;               // lacet (monde) vers lequel le groupe regarde
	bool dunYawSet = false;
	int shownDir = -1;              // direction du groupe déjà prise en compte
	float turnFade = 0, turnTarget = 0; // virage : bref fondu au noir, la pièce pivote au plus sombre
	int alignTurn = 0, alignExpect = -1; // le groupe se tourne vers le regard du joueur
	double alignUntil = 0, moveBlockUntil = 0;
	int moveAbs = -1;        // direction du donjon (0 nord .. 3 ouest) où le joueur marche
	double gazeOffSince = 0; // depuis quand le regard s'écarte de la direction du groupe
	float wallDim = 0;              // la tête du joueur entre dans un mur : on assombrit
	float dungeonLight = 1.0f;
	float dungeonReach = 11.0f; // jusqu'où porte la lumière (lanterne), adouci
	float dungeonTint[10] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0}; // les couleurs d'un sort (Freeze), en matrice, et leur part adoucie
	bool dungeonVisible = false;
	lolvr::LevelSnapshot level;
	GLuint cursorTex = 0;       // le curseur du jeu (l'objet tenu), pour le donjon en 3D
	uint32_t cursorTexSerial = 0;
	lolvr::DungeonTextures dunTex;
	uint32_t builtGfx = 0, builtWalls = 0, builtCapture = 0, builtSprites = 0, builtPlaces = 0;
	uint32_t spriteVersion[32] = {0};
	// Objets en vol (lancés, projectiles) : le jeu les avance par petits sauts ; on glisse de l'un à
	// l'autre. spriteList garde les images posées, flightOf[i] le vol de l'image i (-1 : aucun).
	struct Flight {
		int id = -1;
		float fx = 0, fz = 0, tx = 0, tz = 0; // de, vers
		float t0 = 0, interval = 0.1f, last = 0;
	};
	Flight flights[8];
	std::vector<lolvr::DungeonSprite> spriteList;
	int flightOf[32] = {}; // (1.5.4 : zéro au départ)
	float clock = 0.0f;
	uint32_t seenFlights = 0;
	int spriteId[32] = {0};
	int spriteLevel = -1; // (le niveau des images de sprites en place : un autre niveau les recharge toutes)
	int shownLevel = 0;
	uint32_t gfxWaitSerial = 0;     // décor attendu (ses murs dessinés par le jeu pas encore là)
	int builtLevelNo = -1;          // le niveau et la région des textures en place
	char builtTileset[16] = {0};
	uint64_t builtTexHash = 0;
	double gfxWaitSince = 0;
	double darkSince = -1.0;        // depuis quand le jeu a éteint sa vue
	int levelSeen = 0;
	// La première scène de la partie : le garde debout dans le couloir, puis son visage en gros plan.
	// Sa vue dans le couloir est montrée, gardée en copie, puis passe en fondu au gros plan.
	GLuint guardTex = 0;
	int guardTexW = 0, guardTexH = 0;
	bool guardPhase = false, guardHasFrame = false;
	double guardFadeAt = -10.0;
	double cineFreezeUntil = 0.0;   // l'écran du mode cinéma garde sa dernière image (changement de région)
	bool doorHold = false;          // une porte vient de finir de s'ouvrir : sa vue en direct reste un instant
	// (une porte qu'on ouvre soi-même, hors d'une scène : sa vue en direct sur la porte en 3D. Celle que le
	// jeu anime à la fin d'une scène — la porte qui se referme derrière le groupe, dos à elle — : non,
	// c'était l'image étrange de la fontaine, en gros, à la sortie du bureau du writ)
	bool doorLive = false, barrierAnim = false;
	bool doorIsExit = false;  // (1.12.2) la porte animée est la herse : elle mène à une autre région
	float exitFade = 1.0f;    // ... et le donjon qui s'éteint, une fois qu'elle est levée
	float doorRefLuma = 0.0f;       // (la clarté de la vue du jeu pendant que la porte s'ouvre : son plus haut)
	double doorDarkAt = -10.0;      // la vue du jeu s'éteint derrière la porte ouverte (le jeu passe à sa scène)
	// La clarté moyenne (0..1) de la vue du jeu (112..288 x 0..120) et de la partie que montre le mode cinéma.
	float viewLuma = 1.0f, cropLuma = 1.0f;
	bool frameIsDungeon = false; // l'image du jeu montre le donjon (dit par le moteur, 0.88)
	float viewEdge[12] = {0}, doorEdgeRef[12] = {0}; // les bords de la vue du jeu (le jeu qui avance par la porte ouverte : ils bougent)
	bool doorEdgeSet = false;
	// La dernière image d'une scène avant le noir du jeu : la même qui revient un instant juste après (la
	// dame de la marina, entre son fondu et le bateau) reste noire.
	// (les pixels de la vue, dits par le moteur : les dernières images montrées, celles d'avant le noir ;
	// 0.89 : plusieurs — la dame de la marina parle pendant son fondu, sa bouche bouge)
	uint32_t brightHash[8] = {0}, blackHash[8] = {0};
	int brightPos = 0;
	bool cropWasBlack = false, cineStale = false;
	double cropBlackAt = -10.0, cineStaleSince = -10.0, relightAt = -10.0;
	// La sortie d'une scène du mode cinéma : le noir reste jusqu'à ce que le jeu ait fini de revenir au
	// donjon (ses fondus, sa porte qui se referme, la vieille image encore dans la vue), puis un seul fondu.
	bool exitHold = false, sceneWasCinema = false;
	double exitHoldSince = 0.0, exitSettledSince = -1.0;
	// Entrée par une porte (le trône de Richard, une boutique) : en ressortant, dos à la porte.
	int doorSceneBlock = -1, doorSceneDir = 0, doorSceneLevel = 0;
	double turnAskedAt = -1.0;
	int turnFromDir = 0;
	// La palette du jeu : quand elle a changé pour la dernière fois (fondus).
	uint32_t palHash = 0;
	double palChangedAt = 0.0;
	// L'écran courbe attend une image (pas le noir du jeu entre deux scènes) avant d'apparaître.
	double picWaitSince = -1.0;
	// Le passage de l'image connue d'un lieu à celle du jeu : un court fondu.
	double previewEndAt = -10.0;
	bool previewWasOn = false;
	// Un pas dans un grand décor (le gouffre d'Yvel Wood) : le noir tout de suite, la scène suit.
	double sceneryEnterAt = -10.0;
	double placeExitAt = -10.0; // la sortie d'un lieu (l'auberge) : retour au jeu tout de suite, sans écran
	bool afterDeath = false;     // (1.1) la défaite, puis la liste des parties : devant, pas au poignet
	int moveRetryBlock = -1;     // (1.0) un pas tenu juste après un lieu : la case d'où il part, et quand le redemander
	double moveRetryAt = 0.0;
	bool atScenery = false;
	// La boîte de texte du jeu qui redescend sur les portraits après une scène : encore un instant.
	double textBoxUntil = 0.0;
	double doorHoldUntil = 0.0;
	int doorHoldBlock = -1, doorHoldDir = 0, doorHoldLevel = 0;
	double exitStepAt = 0.0;
	bool exitStepPortal = false; // (le pas dans un portail : le noir tout de suite, sans attendre celui du jeu)
	double leavesSince = -1.0;      // (1.22) depuis quand la scène ou le pas mène à une autre région
	bool exitStep = false;          // un pas vers la sortie du niveau (un faux mur plein) : la vue reste devant
	bool exitStepDark = false;      // (1.16.3) la sortie par une case ordinaire : le jeu vient d'éteindre sa vue
	int stepBlock = -1, stepLight = 0; // le dernier pas : sa case, la clarté du jeu juste avant
	double stepAt = -1.0;
	int exitStepBlock = -1;
	float levelFadeIn = 1.0f;       // fondu d'arrivée d'un nouveau décor (0 noir, 1 fini)
	float gfxWaitAt = -10.0f;       // la dernière image où le nouveau décor était attendu
	float partyX = 0, partyZ = 0, partyYaw = 0; // position affichée du groupe (glisse vers la vraie)
	SceneState ss;
	bool sceneOk = false;
	int environment = lolvr::kEnvLibrary;
	bool environmentRestored = false;
	int shownTheme = 0, wantedTheme = 0;
	double wantedThemeSince = 0;
	double startTime = 0;
	Vec3 screenGlow = {0.05f, 0.05f, 0.05f};

	// Écran virtuel. La taille et la distance sont mémorisées pour chaque décor.
	bool screenPlaced = false;
	Vec3 screenPos = {0, 0, -2.2f};
	float screenYaw = 0.0f;
	float widths[kEnvCount] = {1.1f, 1.8f, 0.62f, 0.62f}; // mètres : largeur de l'image entière (hauteur = 3/4)
	float menuWidths[kEnvCount] = {0, 0, 0, 0};             // la même chose pour un menu du jeu montré seul (0 : comme l'écran)
	float distances[kEnvCount] = {1.15f, 2.0f, 0.95f, 0.95f};
	// Ce que l'écran affiche en ce moment : portion de l'image du jeu (pixels) et taille réelle (mètres).
	float cropX = 0, cropY = 0, cropW = 320, cropH = 200;
	float dispW = 2.4f, dispH = 1.8f;
	float bandH = 0;   // hauteur (pixels du jeu, à la largeur de la vue) de la ligne de messages collée sous la scène
	float bandRect[4] = {83, 122, 234, 20}; // ce qu'elle montre de l'image du jeu (x, y, largeur, hauteur)
	// (1.24) « Colonne » : la ligne de messages du jeu, montrée le temps d'un texte
	bool lineText = false;               // il y a un texte dans cette ligne
	double lineTextAt = -100.0;          // … depuis quand il n'a pas changé
	uint32_t lineHash = 0;
	uint32_t lineClosed = 0;             // (1.28.1) … celui que le joueur a fermé d'un clic
	uint32_t turnsSeen = 0;              // (1.28.1) la boucle du jeu tourne : le joueur a la main (columnState)
	double turnsAt = -100.0;
	uint64_t lineSerial = 0;
	// (1.25.3) La boîte de texte de la colonne, à la taille de ce qu'elle dit (columnBox, screen_layout.cpp)
	uint64_t boxSerial = 0;
	GLuint boxTex = 0;                   // (1.30.1) la moitié basse de l'image du jeu, la dernière fois qu'un texte y était
	int boxTexW = 0, boxTexH = 0;
	uint64_t boxTexSerial = 0;
	double boxLitAt = -100.0;            // … la dernière fois qu'un texte y était
	float boxH = 0.0f;                   // sa hauteur, en pixels du jeu (0 : rien à montrer)
	// (1.27.1) « Colonne » : la boîte de texte, dans le donjon, se déplace à la gâchette tenue et se redimensionne par ses coins.
	// Sa place, par rapport au joueur (lacet, tangage, distance du milieu de son bord du bas), et sa largeur par pixel du jeu.
	lolvr::UiPlacement textPl = kTextPlace;
	lolvr::UiPlacement sceneTextPl;      // (1.32) pendant une scène, si le joueur l'a déplacée : vue des yeux, par rapport au milieu de l'image
	bool sceneTextMoved = false;
	bool sheetStep = false;              // (1.34.1) un pas a déjà demandé de la fermer
	int viewSent = -1;                   // (1.34.3) dit au jeu : la vue choisie (CoreHost::setView)
	int sheetLiveSent = -1;              // (1.32) dit au jeu : la fiche ouverte n'arrête pas les monstres
	struct BandQuad { // (1.33) où elle est, pour le doigt
		bool on = false;
		lolvr::Vec3 c{0, 0, 0}, r{1, 0, 0}, u{0, 1, 0}, n{0, 0, 1};
		float hw = 0.0f, hh = 0.0f, bend = 0.0f;
	} bandQuad;
	int bandHold = 0;            // 0 rien, 1 la gâchette vient d'être enfoncée dessus, 2 tenue, 3 un coin tenu
	double bandHoldAt = 0.0;
	bool bandAim = false, bandCorner = false; // ce que vise le doigt sur elle
	float bandAimT = 1.0f;       // … à quelle distance
	Vec3 bandAnchor = {0, 0, 0}, bandOff = {0, 0, 0}; // son point d'attache dans le monde ; de la main à lui
	Vec3 rayTip = {0, 0, 0}, rayDir = {0, 0, -1}; // le rayon du doigt de cette image
	bool bandShown = false;              // la bande (messages, conversation) : fenêtre sous le cadre de l'écran
	int quadRectW = 0, quadRectH = 0; // zone du calque quad réellement utilisée
	float quadScaleX = 1.0f, quadScaleY = 1.0f; // marge noire comprise

	// Interface détachée : l'écran ne garde que la vue du donjon, le reste part sur des panneaux.
	lolvr::Ui ui;
	bool detached = false;       // choix du joueur
	bool classicColumn = false;  // (1.35) … et la Colonne à la place des fenêtres (seulement si « detached »)
	int hudMode = 4;             // mode immersif : 4 depuis la 1.27.1, la colonne seule (les autres dorment) ; 0 tout regroupé, 1 la barre du bas du jeu, 2 des fenêtres séparées, 3 regroupé qui s'efface (1.23), 4 colonne (1.24)
	bool split = false;          // en vigueur en ce moment
	bool splitWanted = false;
	double splitWantedSince = 0;
	bool gameStarted = false, automapOpen = false, noteShown = false, sleeping = false, doorAnim = false;
	bool cutscene = false;       // une scène a pris la main (mode de contrôle du jeu non nul)
	bool gameMenuOpen = false;   // un menu du jeu est affiché
	bool menuAlone = false;
	double cinemaSceneAt = -100.0; // la dernière scène vraiment en cours, en mode cinéma
	bool atlasLive = false;      // l'atlas du jeu, ouvert par une flèche de la fenêtre d'atlas, y est montré
	bool mapClassic = false;     // la carte comme dans le jeu : pas de minicarte ; la page du jeu, en mode cinéma
	int mapWrist = 1;            // (0.94) la minicarte : 0 flottante, 1 au-dessus du poignet (par défaut ; 0.96 : celui de l'engrenage)
	bool leftHanded = false;     // (0.96) gaucher : l'engrenage, la disquette et les fenêtres du poignet à droite
	float wristGameMenuW = 0.24f; // (1.2 : 0,35 avant, il dépassait du bras) // (0.96) un menu du jeu montré seul au poignet : la largeur (comme celle de l'écran), réglée par un coin
	bool menuOnWrist = false;    // (0.96) ce menu est au-dessus du poignet de l'engrenage (pas la défaite : devant)
	lolvr::UiComfort comfort;    // le confort (vignette, pas, vibrations, luminosité, pause au retrait du casque)
	// Casque enlevé (XR_EXT_user_presence) : le menu du jeu ouvert, ou à défaut le jeu figé jusqu'au retour.
	bool presenceExt = false, userPresent = true, presenceFroze = false, presenceMenuWanted = false;
	double vrUiSeenAt = -10.0; // (0.90) la dernière image où une fenêtre des réglages VR était ouverte
	double presenceSince = 0.0;
	float stepFade = 0.0f;       // les pas en fondu : bref fondu au noir, le groupe posé sur sa case au plus sombre
	float stepFadeX = 0.0f, stepFadeZ = 0.0f;
	float motion = 0.0f;         // le groupe bouge (pas, virage), adouci : la vignette
	int bumpSeen = -1;           // le groupe a marché contre un mur : une secousse dans les deux mains
	struct DelayedPulse {
		double at = 0.0; // 0 : libre
		int hand = 0;
		float amp = 0.0f, dur = 0.0f;
	};
	DelayedPulse delayed[8];
	float hurtFlash = 0.0f;      // un coup dans le dos : l'éclair rouge au bord de la vue (1 .. 0)
	bool spatialOn = false;      // le son 3D est en marche (réglage, mode immersif, partie en cours)
	int atlasBrowse = 0;         // flèche de la fenêtre d'atlas : l'atlas du jeu s'ouvre, puis tourne d'une page
	bool atlasWentOther = false;        // l'atlas du jeu a montré un autre niveau
	double atlasPageSentAt = 0.0;       // quand la page de l'atlas du jeu a été tournée (0 : rien en attente)
	double atlasBrowseSince = 0.0;      // mode immersif : ce menu seul à l'écran, sans cadre
	int langRequested = -1;      // langue choisie dans le casque, en attente que le jeu la prenne
	double langRequestAt = 0;
	int viewNotices = 0;         // rappels « L3 change la vue » déjà montrés (1 : classique, 2 : réalité mixte)
	int vrMenuSerial = -1;       // « Réglages VR » dans le menu du jeu (-1 : pas encore lu)
	// Combat aux boutons : dans le donjon, A attaque et B ouvre la magie du personnage choisi.
	bool inDungeon = false;
	int characters = 0, selectedChar = 0;
	int selCharSent = -2; // (1.6) le dernier personnage signalé au jeu pour son encadré
	bool attackDown = false, magicDown = false, charFlick = false;
	// Le menu des niveaux de sort : le niveau en surbrillance (0 = niveau 1), R3 le change, B le lance.
	double columnHideUntil = -1.0; // (1.28) la colonne cachée jusque-là
	lolvr::ItemHold itemHold; // (1.30) la gâchette gardée sur un personnage, un objet en main
	lolvr::StickUp useStick;  // (1.30) … ou le joystick droit vers le haut
	int quickSlots = 8;       // (1.30) les cases de la barre rapide de la vue en cours
	int cursorRing = -1;      // (1.30) le cercle autour de l'objet tenu, tel que dessiné (-1 : aucun)
	bool stickWait = false;       // (1.31) un menu VR était ouvert : les joysticks attendent d'être relâchés
	lolvr::BagStick bagStick;     // la colonne du sac au joystick droit, le sac visé
	lolvr::SpellStick spellStick; // (1.28.2) le niveau du sort au joystick droit
	int spellLevel = 0, spellMenuChar = -1;
	int spellLast[4] = {0, 0, 0, 0}; // (1.10) le dernier niveau lancé par chacun : le menu s'ouvre dessus
	double menuHeldSince = -1.0;     // (1.10) le bouton menu tenu, depuis (-1 : relâché, ou déjà servi)
	bool menuServed = false;
	double scummMenuUntil = 0;       // … tenu 2 s : le menu de ScummVM demandé jusque-là
	double menuLaterUntil = 0;       // la note « le menu revient après la scène »
	double r3Since = -1.0;           // (1.10) R3 tenu : recentre toujours, quel que soit le profil
	bool r3Down = false;
	double synthClickUntil = 0;   // clic envoyé au jeu à la place du pointeur (bouton de magie)
	// Un clic sur un mur de côté (buisson, nid, trou d'arbre) : le jeu ne clique que sur le mur
	// d'en face. Le groupe se tourne d'abord vers ce mur, puis le clic part.
	int pickFace = -1;            // le mur visé : 0 nord .. 3 ouest (-1 : sol, au loin)
	int pickItem = -1;            // l'objet posé visé (sa case ou celle devant) : son numéro dans le jeu
	int pendingFace = -1;
	int pendingFrom = -1;          // la direction du groupe avant ce demi-tour vers un mur de côté
	double quickSaveAsked = -1;    // une sauvegarde rapide demandée (boutique) : sa confirmation
	bool undoAvailable = false;    // (1.6.2) le dernier chargement peut s'annuler (jusqu'à la prochaine sauvegarde)
	int undoSerialSeen = -1;       // (1.6.2) le dernier chargement vu ; et son heure (le bouton du poignet, 15 s)
	double undoShownAt = -1e9;
	double hasNewAt = -1.0;
	double floppyPulseAt = 0;      // (0.97) la disquette tenue : la prochaine vibration, qui monte
	int quickSaveSeen = -1;
	bool quickSaveNow = false;       // (1.34.1) la disquette sert en ce moment
	uint32_t saveTurns = 0;
	double saveTurnsAt = -10.0;
	int quickSavePulses = 0;
	double quickSavePulseAt = 0;           // après le clic : s'y retourner (le groupe regarde de nouveau devant le joueur)
	double returnAt = 0;
	float pendingU = 0, pendingV = 0;
	double pendingUntil = 0;
	bool holdTrigger = false;     // la gâchette du clic reporté est encore enfoncée
	float synthU = 0, synthV = 0;
	bool keyboardOpen = false, keyboardButtonDown = false;
	// Mode développeur (le temps des travaux) : la liste de contrôle et « Signaler un bug » du menu
	// du poignet. Les rapports vont dans rapports/ (un .zip chacun), les coches dans rapports/liste.txt.
	bool devMode = true;
	std::string devDir, devNote, devName, devStatus;
	lolvr::DevJournal devJournal;
	bool devReportOpen = false, devKbAuto = false;
	int devTicket = 0;
	// Un rapport en cours : la sauvegarde 998 demandée, la vue de l'œil gauche à lire au rendu.
	bool devPending = false, devSaveAsked = false;
	double devAskedAt = 0, devSubmitAt = 0;
	DevMoment devMoment; // (1.9.1)
	time_t devAskedWall = 0; // (1.6) l'heure du rapport demandé : la sauvegarde jointe doit être plus récente
	int devSaveSerial = -1, devPendingTicket = 0;
	std::string devPendingNote, devPendingName;
	// (application d'essai) Le geste « bug » : deux poignées serrées une seconde. Le paquet s'écrit dans un fil à part.
	lolvr::BugMarker bugMarker;
	bool devPendingMark = false;
	// La fiche « Mon test » (test_cards.h) : le bouton menu tenu une demi-seconde. Elle attend que la photo du moment soit prise.
	lolvr::TestSession tests;
	std::string testStatus;
	double testAnsweredAt = -1.0; // (un clic doublé ne répond pas au test suivant)
	double testOpenAt = -1.0; // demandée, depuis (-1 : non)
	bool testEnd = false;     // le bilan
	std::thread markWriter;
	std::shared_ptr<MicClip> mic;  // la voix après le dernier geste
	double micPulseBy = 0.0;       // le coup dans les mains attend que le micro écoute, au plus jusque-là (0 : rien à dire)
	std::atomic<int> markState{0}; // 0 rien, 1 en cours, 2 écrit, 3 raté
	// Le clavier ouvert tout seul pour écrire le nom d'une sauvegarde : il se referme à la fin.
	double stripUnsafeUntil = 0.0; // (1.15.1) voir UiFrameInput::stripUnsafe
	bool nameEntry = false, keyboardAuto = false;
	lolvr::Tips tips;            // (1.9) les astuces en jeu : laquelle montrer, lesquelles sont vues
	double freshAskedAt = -1.0; // (1.10.2) « Tout recommencer à neuf » cliqué une fois : le second clic, dans les 6 s, le fait
	std::string defaultSettings;
	// (1.22) Le parchemin des sorts, la boussole qui apparaît : son image, la pierre du jeu retirée (giftPanel, render.cpp)
	uint32_t giftRect = 0;
	bool giftHeld = false; // (1.26) … à la place du livre de sorts, dans la colonne (sinon devant le joueur)
	lolvr::Vec3 giftC = {0, 0, 0}, giftR = {1, 0, 0}, giftU = {0, 1, 0};
	float giftHW = 0.0f, giftHH = 0.0f;
	std::vector<uint8_t> giftStone; // l'écran du jeu juste avant, 320 x 200
	unsigned giftTex = 0;
	Vec3 giftPos = {0, 0, 0};
	float giftYaw = 0.0f;
	uint32_t tipGestures = 0;    // les gestes faits à cette image (1 << TipId)
	bool hitBehind = false;      // (1.11) un coup vient d'arriver de dos
	bool tipPause = false;       // (1.9.2) le jeu attend devant la note du premier combat
	lolvr::WristArrival arrival; // (1.9.2) boussole, atlas, lanterne : l'objet tout juste arrivé au poignet
	double hasQuietUntil = 0.0;  // (un chargement : rien de neuf)
	double foughtAt = -1e9;      // le dernier coup d'un monstre, ou contre un monstre
	double tipsAt = 0.0;         // la dernière mise à jour des astuces
	bool gearKnown = false;      // le joueur a déjà ouvert le menu du poignet (plus d'invitation)
	double gearNudgeAt = 0;      // prochaine petite vibration de la main gauche pour l'invitation
	bool fireOn = false;
	bool layoutLoaded = false;
	// Atlas : copie de la dernière carte consultée
	float viewLift = 0.0f; // la vue du donjon seule est remontée d'autant (mètres)
	float viewShift = 0.0f; // la fiche d'un personnage, plus large, déborde d'autant vers la droite
	bool charSheet = false; // la fiche d'un personnage est ouverte
	// (1.29) En immersif, vue Colonne : la fiche se colle à elle (sa place, d'après l'interface à l'image précédente)
	bool sheetValid = false;
	bool atlasBarred = false; // (1.35) une scène joue : ni ouvrir ni fermer l'atlas
	lolvr::Vec3 sheetC{0, 0, 0};
	lolvr::Quat sheetRot{0, 0, 0, 1};
	float sheetW = 1.0f;
	uint32_t heldButtons = 0; // (1.8.3) les boutons enfoncés (lolvr::kHeld...), pour la page des contrôles
	uint32_t helpSwallow = 0; // (1.8.3) ceux appuyés page ouverte : sans effet jusqu'à ce qu'on les relâche
	bool helpOpen = false;  // panneau d'aide (ouvert depuis le menu du poignet)
	int language = lolvr::kLangEnglish; // langue des textes de l'application
	int moveDir = 0;       // direction tenue au joystick gauche
	uint32_t frameSerial = 0; // numéro de la dernière image du jeu reçue
	uint32_t spriteWalls = 0; // murs pour lesquels les objets ont été placés
	uint32_t builtSpell = 0;  // image des effets du sort déjà posée
	bool effectShown = false;
	int builtDir = -1;        // direction du groupe pour laquelle le donjon a été construit (dessins au sol)
	// (1.3) Les paysages au loin (la Tour blanche) : la vue du jeu relevée une fois par niveau et par type
	std::vector<uint8_t> landRgb[256];
	int landLevel = -1;
	uint32_t landSerial = 0, builtLand = 0;
	int builtStairsMain = -1;      // (1.35) … celui dont l'étage du bas se montre, et ce que le moteur en a dit
	uint32_t builtStairs = 0;
	int builtStairsSide = -1; // (0.99) la case du groupe, quand un escalier qui descend la borde (il s'ouvre de son côté)
	bool aimOnUi = false;     // le doigt vise une fenêtre ou l'écran
	int visBlock = -1;        // case où se tient la vue 3D (elle ne suit pas le groupe dans une porte de boutique)
	bool holdScene = false;   // une scène s'est jouée pendant que le groupe était dans un bloc d'entrée
	bool prevHold = false;    // le groupe était dans un bloc d'entrée à l'image d'avant
	bool holdOver = false;    // le groupe a quitté un bloc d'entrée : la vue reste devant l'image du lieu pendant sa scène
	bool holdOverScene = false;
	double holdOverUntil = 0.0;
	int holdOverBlock = -1;
	double holdOverIdle = 0.0; // depuis quand aucune scène ne tourne
	bool atHold = false;       // le groupe est sur le bloc d'entrée d'un lieu (sa porte)
	int holdFromBlock = -1;    // la dernière case ordinaire où se tenait le groupe
	// Un pas vers l'image d'un lieu (la marina, l'auberge, le gouffre) : le jeu éteint sa vue, puis montre
	// le lieu un peu plus tard. Le mode cinéma commence tout de suite, avec l'image du lieu (celle que le
	// jeu a déjà montrée sur le mur), jusqu'à ce que le jeu montre la sienne.
	bool previewOn = false;
	bool previewEntered = false; // le groupe est entré dans ce lieu par un pas (son image a été montrée)
	int previewPic = -1;       // l'image du lieu (rang dans placeTypes)
	double previewSince = 0.0;
	GLuint previewTex = 0;
	// (1.13) La vue du jeu d'avant le menu, vue Fenêtres : elle reste à sa place pendant que le menu est au bras.
	std::vector<uint8_t> keepView, keepViewOld;
	int keepW = 0, keepH = 0;
	GLuint keepTex = 0;
	bool keepShown = false;
	GLuint barrierTex = 0; int barrierTexBlock = -1, barrierTexLevel = -1; // la barrière de Scotia vue à un pas (128 x 96), pour la montrer pareille de plus loin
	int previewTexPic = -1;
	uint32_t previewTexSerial = 0;
	double lastSceneSeen = -10.0; // la dernière fois qu'une scène tournait
	bool holdPlaceShown = false;  // la vue du jeu montre l'image du lieu où se tient le groupe
	// Un mur vivant : l'image d'un lieu sur le côté d'une case de passage, que le jeu dessine (et fait
	// changer : la porte de la pompe qui s'ouvre, l'engrenage posé) sur sa vue quand on la regarde de
	// la case voisine. On y montre alors la vue du jeu elle-même. Repère local du niveau.
	bool liveWall = false;
	double holdEnteredAt = -10.0; // le pas dans un lieu (le noir du mode cinéma d'un coup)
	double holdSnapFor = -10.0;   // (0.89) le pas pour lequel l'écran de la scène a été allumé d'un coup
	double placeSnapAt = -10.0;   // (0.90) l'écran d'un lieu à allumer d'un coup (face à son image, ou le pas dedans)
	bool facePlace = false;       // (0.90) le groupe fait face à l'image d'un lieu, sur la case d'à côté : sa fenêtre
	double dungeonFrameAt = -10.0; // (0.90) la dernière image du jeu qui montrait son donjon
	// (0.92) un fondu du jeu dans une scène : l'écran garde sa dernière image (voir render.cpp)
	bool fadeHold = false;
	bool placeClickPending = false; // (0.92) un clic sur la fenêtre d'un lieu, à rejouer quand le jeu le montre
	uint32_t menuBridgeRect = 0;    // (1.4) la fenêtre du menu du jeu, gardée d'une fenêtre à la suivante
	double menuBridgeUntil = 0.0;
	bool menuBridging = false;
	double menuUndrawnSince = -1.0; // (1.9.3) sa fenêtre annoncée mais pas encore dessinée, depuis
	double menuAloneAt = -1e9;      // (1.30.2) la dernière image où un menu du jeu se montrait seul
	bool menuGap = false;           // (1.30.2) entre deux fenêtres du menu du jeu : rien à montrer, ni écran ni cadre
	double magicCastAt = -1e9;      // (1.30.2) un niveau de sort vient d'être choisi : plus d'encadré
	double menuOpenSince = -1.0;    // (1.5) le menu du jeu ouvert depuis (sa fenêtre arrive un peu après)
	bool placeAutoEnter = false;    // (1.4) un pas sur la case d'un lieu : on y entre dès que le jeu le montre
	double placeAutoEnterUntil = 0.0;
	// (1.10.1) Face à l'image d'un lieu : le pas qui y mène se fait seul, une fois par arrivée (la voix du jeu
	// part sur cette case) ; on y entre ensuite d'un clic ou d'un pas.
	int placeStepKey = -1;          // la case et la direction d'où ce pas est déjà parti
	double placeFacedAt = -1.0, placeStepAt = -10.0;
	bool placeStickWait = false;    // le joystick tenu en y arrivant n'y fait pas entrer : à relâcher d'abord
	bool placeHail = false;         // devant l'auberge, avant Timothy : le clic qui fait dire la réplique, à faire
	double menuAskedAt = -100.0;    // (1.30.1) l'engrenage cliqué : pas de pas automatique vers un lieu par-dessus
	double menuAfterStep = -1.0;    // l'engrenage cliqué devant un lieu : le menu après le pas en arrière
	bool menuOverPlace = false;     // le menu du jeu ouvert devant un lieu : à sa fermeture, le lieu tout de suite
	// Ressortir de l'intérieur (la marina) : le jeu remet devant sa porte, tourné vers elle ; un pas en arrière et
	// un demi-tour, dans le noir.
	double placeInsideAt = -10.0, placeLeavingAt = -1.0;
	int placeLeavingStep = 0, placeLeavingBlock = -1;
	// Une note qu'on lit : la dernière image du donjon d'avant, tant que son parchemin n'est pas là.
	uint32_t noteBeforeHash = 0;
	double noteSince = -1.0;
	bool noteReady = false;
	bool placeClickAtHold = false;  // (0.98) … cliqué déjà sur sa case, avant l'image du jeu : rejoué dès qu'elle est là
	float placeClickU = 0, placeClickV = 0;
	double placeClickUntil = 0;
	double sceneWaitFrom = -1.0; // (0.92) une scène commencée en plein donjon : sa première image attendue, la 3D restant
	double fadeHoldAt = -10.0;
	uint32_t fadeLastHash = 0, fadeHoldHash = 0, fadeLastPal = 0, fadeHoldPal = 0;
	float fadeLastLuma = -1.0f;
	Vec3 liveWallC = {0, 0, 0}, liveWallR = {1, 0, 0};
	int openBlock = -1;       // bloc d'entrée où l'on se tient (montré ouvert), -1 sinon
	int builtOpen = -1;
	float lightLevel = 1.0f;  // clarté du jeu (pénombre, lampe), adoucie
	double imagesCheckedAt = -100.0;
	bool imageLoaded[kImageSlots] = {false, false, false, false, false, false};
	std::string imageFile[kImageSlots];                    // fichier affiché dans chaque emplacement
	std::map<std::string, long> imageRejected;   // fichiers illisibles (chemin -> taille au moment de l'essai)
	std::string imageInfo[2];                    // état lisible, affiché sous le clavier
	// Direction de l'écran choisie par le joueur, par décor (lacet par rapport au regard de départ, tangage)
	float aimYaw[kEnvCount] = {0, 0, 0, 0}, aimPitch[kEnvCount] = {0, 0, 0, 0};
	bool aimSaved[kEnvCount] = {false, false, false, false};
	double automapSince = 0;
	// Touches du clavier virtuel à relâcher
	struct PendingKey {
		unsigned key, mods;
		double releaseAt;
	};
	std::vector<PendingKey> pendingKeys;
	float anchorYaw = 0.0f; // orientation de la pièce et des panneaux (regard au dernier recentrage)
	Vec3 anchorPos = {0, 0, 0}; // tête du joueur au moment du placement
	Vec3 anchorDir = {0, 0, -1}; // direction tête -> écran
	Vec3 roomPos = {0, -1.25f, 0};
	float floorY = -1.25f;
	bool headValid = false;
	Vec3 headPos = {0, 0, 0};
	Quat headRot = {0, 0, 0, 1};

	// Pointeur
	int activeHand = kRight;
	bool aimValid[2] = {false, false};
	XrPosef aimPose[2] = {{{0, 0, 0, 1}, {0, 0, 0}}, {{0, 0, 0, 1}, {0, 0, 0}}};
	bool hitValid = false;
	Vec3 hitPoint = {0, 0, 0};
	Vec3 hitRight = {0, 0, 0}, hitUp = {0, 0, 0};
	float hitRadius = 0.0f;
	bool pointerLong = false;
	bool triggerDown[2] = {false, false};
	bool squeezeDown[2] = {false, false};
	float triggerValue[2] = {0, 0}, squeezeValue[2] = {0, 0};
	float clickPulse = 0.0f;

	// Touches
	Button kUp, kDown, kSlideL, kSlideR, kTurnL, kTurnR, kEsc, kMap, kEnter;
	bool recenterDown = false;
	bool zoomDown = false, zoomUsed = false;
	double zoomSince = 0;
	bool settingsDirty = false;
	double settingsSavedAt = -10.0; // (1.8.1) leur dernière écriture
	double audioCheckAt = 0.0;      // (1.8.1) la sortie du son, vérifiée chaque seconde (game.cpp)
	// L'atlas : sa fenêtre (réglage « Atlas » du menu VR), et la carte montrée (refaite quand la carte,
	// les murs ou la place du groupe changent).
	bool atlasOn = false; // la fenêtre de l'atlas est ouverte (l'icône de l'atlas, un bouton, ou « Fermer »)
	bool fnWasDown[lolvr::kFnCount] = {false}; // les fonctions des boutons à l'image précédente
	lolvr::UiMap atlasMap;
	uint32_t atlasMapSerial = 0, atlasWallsSerial = 0;
	int atlasBlock = -1, atlasDir = -1;
	int spellsSeen = -1, spellsLevel = 0; // sorts du parchemin vus au dernier coup d'œil, et dans quel niveau

	// Jeu
	std::string systemDir, saveDir, gameRoot, gameDir, settingsPath, decorDir;
	bool imagesLoaded = false;
	bool coreStarted = false;
	bool loadFailShown = false; // (1.5.4) le message « le jeu n'a pas pu se charger » est à l'écran
	double nextScan = 0;
	bool cdMessageShown = false; // (1.7.0) un message de l'image du CD à l'écran (à remplacer s'il n'y a plus d'image)
	Frame frame;
	bool frameDirty = false;
	AAudioStream *audio = nullptr;
	int audioRate = 48000;

	// Événements du jeu déjà traités (vibrations)
	bool eventsPrimed = false;
	uint32_t sfxSerial = 0, hurtSerial = 0, hitSerial = 0;
};

// Mode cinéma : l'écran courbe a sa propre place (voir updateLayout). Par défaut, le centre de
// l'écran est sous les yeux de cette fraction de sa hauteur (la ligne des yeux des personnages,
// vers le quart du haut de l'image, à hauteur des yeux).
const float kCinemaEyeLine = 0.24f;

struct Limits {
	float wMin, wMax, dMin, dMax;
};

// Dans la bibliothèque, l'écran doit tenir entre les étagères et devant le mur du fond.
const Limits kLimits[kEnvCount] = {{0.5f, 3.0f, 0.6f, 2.9f}, {0.4f, 5.0f, 0.4f, 5.0f}, {0.25f, 2.0f, 0.35f, 3.0f}, {0.25f, 2.0f, 0.35f, 2.9f}};

// Le mode VR, comme le montrent les réglages : immersif, classique (la bibliothèque) ou réalité mixte ;
// hors immersif, la vue que L3 fait tourner : grand écran, fenêtres, PC 486.
enum { kVrImmersive = 0, kVrClassic = 1, kVrMixed = 2 };

enum SfxKind { kSfxNone = 0, kSfxDoor, kSfxMechanism, kSfxSwing, kSfxSpell, kSfxExplosion };

// La ligne de messages dans l'image du jeu (320 x 200) ; agrandie (conversations, boutiques), la
// zone de texte descend jusqu'à la ligne 179, sur les portraits du groupe.
const float kBandX = 83, kBandY = 122, kBandW = 234, kBandH = 20;

// ---------------------------------------------------------------------------
// Les fonctions, par fichier

// util.cpp
Vec3 toVec3(const XrVector3f &v);
Quat toQuat(const XrQuaternionf &q);
XrVector3f toXr(Vec3 v);
XrQuaternionf toXr(Quat q);
double nowSeconds();
void makeDirs(const std::string &path);
void extractAssetDir(AAssetManager *mgr, const char *assetDir, const std::string &destDir);
bool findGameDir(const std::string &dir, int depth, std::string &found);
// (1.7.0) game_cd.cpp : l'image du CD dans le dossier du jeu ; vrai si elle occupe l'écran
bool updateCdImage(App &app, double now);
void coreLog(int level, const char *msg);

// audio_out.cpp
aaudio_data_callback_result_t audioCallback(AAudioStream *, void *, void *audioData, int32_t numFrames);
AAudioStream *startAudio(int sampleRate);
bool audioLost(AAudioStream *stream);
void stopAudio(AAudioStream *&stream);

// xr_platform.cpp
bool initEgl(Egl &egl);
bool createSwapchain(App &app, int32_t width, int32_t height, Swapchain &out);
bool createAction(App &app, XrAction &action, const char *name, const char *label, XrActionType type, bool perHand);
bool initActions(App &app);
bool initXr(App &app);
void createEyeDepth(App &app);
void attachEyeColor(App &app, GLuint texture);
void bindEyeTarget(App &app, int eye, GLuint texture);
bool initGl(App &app);
bool sessionActive(const App &app);
void applyPause(App &app);
void presenceFreeze(App &app, bool freeze);
void presenceChanged(App &app, bool present, double now);
void updatePresence(App &app, double now);
void pollXrEvents(App &app);
void onAppCmd(android_app *androidApp, int32_t cmd);

// xr_meta.cpp
void metaPickExtensions(App &app, const std::vector<XrExtensionProperties> &offered, std::vector<const char *> &enable);
bool suggestMetaTouchBindings(App &app, const std::vector<XrActionSuggestedBinding> &bindings);
const XrCompositionLayerBaseHeader *metaPassthroughLayer(App &app);
void initPassthrough(App &app);
void updateControllerModels(App &app); // (1.27)
void stopControllerModels(App &app);   // … avant de fermer la session
void setPassthrough(App &app, bool on);

// game.cpp
void showMissingFilesMessage(App &app);
void updateGame(App &app);

// input.cpp
float getFloat(App &app, XrAction action, int hand);
bool getBool(App &app, XrAction action, int hand);
XrVector2f getStick(App &app, int hand);
bool threshold(bool wasDown, float value);
void setKey(Button &b, bool down, unsigned key, unsigned mods = 0);
void typeKey(App &app, unsigned key, unsigned mods, double now);
void releaseTypedKeys(App &app, double now, bool all);
void updateInput(App &app, XrTime time, float dt, double now);
void gameMenuButton(App &app, double now); // (1.10) ouvrir ou refermer le menu du jeu
void releaseAllKeys(App &app);

// settings.cpp
void loadSettings(App &app, int &environment);
void saveSettings(App &app);
void rememberDefaultSettings(App &app);
void resetSettings(App &app);

// placement.cpp
float &screenWidth(App &app);
float &menuWidth(App &app);
float &shownWidth(App &app);
bool sheetGlued(const App &app); // (1.29) la fiche d'un personnage contre la Colonne
float &screenDistance(App &app);
float cinemaBaseY(const App &app); // (1.21) la hauteur du centre des scènes, avant le déplacement du joueur
bool cinemaPlaced(const App &app);
Quat screenRot(const App &app);
Vec3 wristMenuCenter(const App &app); // (0.96) un menu du jeu au poignet : son centre
void updateHead(App &app, XrTime time);
void updateFloor(App &app, XrTime time);
void placeScreen(App &app, bool newAnchor);
void dragScreen(App &app, Vec3 center, float zoom);
void resizeScreen(App &app, float zoom);
bool usesPassthrough(int env);
bool screenFrameless(const App &app);
bool windowsView(const App &app);
float screenCurveRadius(const App &app);
void setEnvironment(App &app, int env, XrTime time);
void setViewMode(App &app, int mode, XrTime time);
int vrModeOf(const App &app);
int classicViewOf(const App &app); // 0 grand écran, 1 fenêtres, 2 PC 486, 3 Colonne (1.35)
int nextClassicView(const App &app);
bool columnShown(const App &app); // la Colonne, en immersif ou en classique
void setClassic(App &app, int mode, int view, XrTime time);
float brightnessGamma(int step);

// game_events.cpp
void pulse(App &app, int hand, float amplitude, float seconds);
int classifySfx(const char *name);
bool hurtAngle(const App &app, int from, float &theta);
void delayedPulse(App &app, double at, int hand, float amplitude, float seconds);
void updateGameEvents(App &app, double now);

// screen_layout.cpp
void drawGameCursor(App &app, Vec3 pos, Vec3 right, Vec3 up, float pixel, float ring = 0.0f);
void storeItem(App &app, int hand); // (1.30) l'objet en main, dans le sac
void showHeldItem(App &app, Vec3 hit);
Vec3 viewCenter(const App &app);
float cinemaRadius(const App &app);
// (1.19) La distance de chaque taille des scènes : moyenne, grande et loin, petite et proche (2,5 m pour toutes avant)
inline float cinemaPresetR(int size) { return size == 1 ? 3.2f : size == 2 ? 1.3f : 2.0f; }
inline float cinemaAngle(int size) { return (size == 1 ? 64.0f : size == 2 ? 37.0f : 48.0f) * 3.14159265f / 180.0f; }
void placeBand(App &app, const lolvr::UiFrameInput &in, lolvr::UiFrameOutput &out);
float bandCover(const App &app, lolvr::Vec3 tip, lolvr::Vec3 dir); // (1.33) ce que la boîte de texte cache au doigt
void updateLayout(App &app, double now);
void frameLuma(App &app);
void updateScreenShown(App &app, double now);

// decor.cpp
bool loadImageFile(App &app, int slot, const std::string &path);
std::string plainName(const std::string &name);
void scanDecorImages(App &app);

// ui_bridge.cpp
int portraitX(int count, int index);
bool dungeonPick(App &app, Vec3 tip, Vec3 dir, float &gu, float &gv, Vec3 &hitW, Vec3 &rightW, Vec3 &upW);
void updateUi(App &app, XrTime time, float dt, double now, bool pointer, bool triggerPressed, XrVector2f rightStick, lolvr::UiFrameOutput &out);

// devreport.cpp
void devMark(App &app, double now);
void devReportOpened(App &app, double now);
void devStartReport(App &app, double now);
void devFinishReport(App &app, double now);
void devFrame(App &app, double now);
void testOpen(App &app, double now);                          // (application d'essai) la fiche « Mon test »
void testFill(App &app, double now, lolvr::UiFrameInput &in);
void testOutput(App &app, double now, const lolvr::UiFrameOutput &out);
void markUpdate(App &app, double now, bool both, bool quiet); // (application d'essai) le geste « bug »
std::shared_ptr<MicClip> micStart(std::shared_ptr<MicClip> before); // mic.cpp
void micAskPermission(ANativeActivity *activity);                   // une fois, au démarrage
void markFlush(App &app);                                     // attend le paquet en cours d'écriture

// render.cpp
void uploadPreview(App &app);
void uploadFrame(App &app);
bool acquireImage(Swapchain &sc, uint32_t &index);
void releaseImage(Swapchain &sc);
bool renderQuad(App &app);
void fillSceneState(App &app, double now, bool focused);
void renderFrame(App &app, float dt, int savedEnvironment);

// dungeon_view.cpp
bool isOutdoorTileset(const char *t);
int findFlight(App &app, int id);
int flightFor(App &app, int id, float x, float z);
void placeFlights(App &app);
void updateSpatialGate(App &app);
void updateSpatialSources(App &app, const lolvr::LevelSnapshot &l, const lolvr::DungeonGfx &g);
void updateDungeon(App &app, float dt);
bool barrierWallAhead(const App &app);

} // namespace lolvrapp

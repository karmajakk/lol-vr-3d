// lol-vr-3d — placement.cpp (voir app.h)
#include "app.h"

namespace lolvrapp {

float &screenWidth(App &app) { return app.widths[app.environment]; }

// Un menu du jeu montré seul (options, sauvegarde, défaite) a sa propre taille : agrandir l'écran
// pour une cinématique ne le grossit pas.
float &menuWidth(App &app) {
	// (au départ, la taille de l'écran par défaut, pas celle d'un écran agrandi pour une cinématique)
	static const float kDefault[kEnvCount] = {1.1f, 1.8f, 0.62f, 0.62f};
	if (app.menuWidths[app.environment] <= 0.0f)
		app.menuWidths[app.environment] = kDefault[app.environment];
	return app.menuWidths[app.environment];
}

bool sheetGlued(const App &app) { return app.dungeonMode && app.charSheet && app.split && app.sheetValid && !app.menuAlone && !app.menuOnWrist && !cinemaPlaced(app); }

float &shownWidth(App &app) { return sheetGlued(app) ? app.sheetW : app.menuOnWrist ? app.wristGameMenuW : app.menuAlone && app.split ? menuWidth(app) : screenWidth(app); }

// (0.96) Un menu du jeu montré seul, au-dessus du poignet de l'engrenage : son bord du bas juste
// au-dessus du poignet, tourné vers les yeux (de côté seulement, comme l'écran).
static bool wristMenuPose(const App &app, Vec3 &center, float &yaw) {
	const int h = app.leftHanded ? kRight : kLeft;
	if (!app.menuOnWrist || !app.aimValid[h])
		return false;
	// (1.2) Comme les autres fenêtres du poignet : voir lolvr::wristWindow (et la tige des menus).
	const lolvr::WristWindow w = lolvr::wristWindow(toVec3(app.aimPose[h].position), toQuat(app.aimPose[h].orientation), app.headPos,
	                                                app.dispW * 0.5f, app.dispH * 0.5f, app.ui.wristMenuLift(), app.ui.wristAdjust(0));
	yaw = w.yaw;
	center = w.c;
	return true;
}

float &screenDistance(App &app) { return app.distances[app.environment]; }

// (1.21) Un peu sous les yeux tels qu'ils sont au début de la scène ; d'après la taille choisie, pas d'après l'écran
// d'avant la scène : « petit et proche », calculé avec le grand écran, tombait sous le regard.
float cinemaBaseY(const App &app) {
	const float h = 2.0f * cinemaPresetR(app.cinemaSize) * tanf(cinemaAngle(app.cinemaSize) * 0.5f) * 120.0f * 1.2f / 176.0f; // (la vue du donjon)
	return app.cinemaHead.y - (app.cinemaSize == 2 ? 0.12f : kCinemaEyeLine) * h;
}

bool cinemaPlaced(const App &app) { return app.cinemaWanted || app.cinema > 0.0f; }

Quat screenRot(const App &app) {
	Vec3 c;
	float yaw;
	if (wristMenuPose(app, c, yaw))
		return quatYaw(yaw);
	if (sheetGlued(app))
		return app.sheetRot;
	return quatYaw(cinemaPlaced(app) ? app.cinemaYaw : app.screenYaw);
}

Vec3 wristMenuCenter(const App &app) {
	Vec3 c{0, 0, 0};
	float yaw;
	wristMenuPose(app, c, yaw);
	return c;
}

void updateHead(App &app, XrTime time) {
	XrSpaceLocation head{XR_TYPE_SPACE_LOCATION};
	app.headValid = XR_SUCCEEDED(xrLocateSpace(app.viewSpace, app.localSpace, time, &head)) &&
	                (head.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT) &&
	                (head.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT);
	if (app.headValid) {
		app.headPos = toVec3(head.pose.position);
		app.headRot = toQuat(head.pose.orientation);
	}
}

// Hauteur du sol : donnée par le casque si possible, sinon on suppose un joueur assis.
void updateFloor(App &app, XrTime time) {
	if (app.dungeonMode) {
		// Le donjon 3D : les yeux du joueur, assis ou debout, à la hauteur de ceux du jeu (l'horizon
		// à mi-hauteur des murs, un peu au-dessus) ; R3 le refait.
		app.floorY = app.headPos.y - lolvr::kWallHeight * 0.55f;
		return;
	}
	float y = app.headPos.y - 1.25f;
	if (app.stageSpace != XR_NULL_HANDLE) {
		XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
		if (XR_SUCCEEDED(xrLocateSpace(app.stageSpace, app.localSpace, time, &loc)) &&
		    (loc.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT)) {
			float below = app.headPos.y - loc.pose.position.y;
			if (below > 0.6f && below < 2.3f)
				y = loc.pose.position.y;
		}
	}
	app.floorY = y;
}

// Place l'écran devant le joueur. newAnchor : repart de la position et du regard actuels
// (premier affichage, recentrage, changement de décor) ; sinon seule la distance a changé.
void placeScreen(App &app, bool newAnchor) {
	bool library = lolvr::isLibraryEnv(app.environment);
	if (newAnchor) {
		app.cinemaArmed = true; // (l'écran courbe du mode cinéma aussi, devant soi)
		app.cinemaHeld = false;
		Vec3 fwd = rotate(app.headRot, {0, 0, -1});
		float yaw = atan2f(-fwd.x, -fwd.z);
		Vec3 flat = rotate(quatYaw(yaw), {0, 0, -1});
		app.screenYaw = yaw;
		app.anchorYaw = yaw;
		app.anchorPos = app.headPos;
		if (app.aimSaved[app.environment]) {
			// Le joueur a déjà choisi où il veut l'écran : on le remet au même endroit par rapport à lui.
			float y = yaw + app.aimYaw[app.environment], p = app.aimPitch[app.environment];
			app.anchorDir = rotate(quatYaw(y), {0, 0, -1}) * cosf(p) + Vec3{0, sinf(p), 0};
			app.screenYaw = y;
		} else if (library) {
			// Un peu sous la ligne des yeux, à portée de main : les fenêtres du jeu se logent dessous,
			// et le donjon reste dégagé droit devant.
			float d = screenDistance(app);
			app.anchorDir = normalize(flat * d + Vec3{0, -0.12f * d, 0});
		} else {
			// En réalité mixte, l'écran se pose là où l'on regarde (sur un bureau, par exemple).
			float pitch = clampf(asinf(clampf(fwd.y, -1.0f, 1.0f)), -0.6f, 0.45f);
			app.anchorDir = flat * cosf(pitch) + Vec3{0, sinf(pitch), 0};
		}
		app.roomPos = {app.headPos.x, app.floorY, app.headPos.z};
	}
	Vec3 pos = app.anchorPos + app.anchorDir * screenDistance(app);
	if (library) {
		// Sans jamais toucher le plancher ni le plafond : on mesure le cadre réellement affiché
		// (la vue du donjon seule est moins haute et remontée), moulure dorée comprise.
		float w = screenWidth(app), h, lift, dw;
		if (app.split) {
			h = w * lolvr::kSplitViewHeight;
			lift = w * lolvr::kSplitViewLift;
			dw = h * 176.0f / (120.0f * 1.2f);
		} else {
			h = w * 0.75f;
			lift = 0.0f;
			dw = w;
		}
		float rim = (lolvr::isCrtEnv(app.environment) ? 0.095f : lolvr::kFrameRim) * dw;
		float below = h * 0.5f - lift + rim + 0.03f; // du centre au bas du cadre, plus un doigt d'air
		float above = h * 0.5f + lift + rim + 0.15f; // du centre au haut du cadre et à sa poignée
		float lo = app.floorY + below, hi = app.floorY + lolvr::kRoomHeight - above;
		pos.y = clampf(pos.y, lo, fmaxf(lo, hi));
	}
	app.screenPos = pos;
	app.screenPlaced = true;
}

// Le joueur tient la poignée de l'écran : il le pose où il veut (et le joystick le rapproche ou l'agrandit).
void dragScreen(App &app, Vec3 center, float zoom) {
	const Limits &lim = kLimits[app.environment];
	Vec3 v = center - app.anchorPos;
	float dist = length(v);
	if (dist < 1e-3f)
		return;
	Vec3 dir = v * (1.0f / dist);
	if (lolvr::isLibraryEnv(app.environment)) {
		// Dans la bibliothèque, l'écran reste devant le mur du fond.
		float yaw = atan2f(-dir.x, -dir.z) - app.anchorYaw;
		while (yaw > 3.14159265f) yaw -= 6.2831853f;
		while (yaw < -3.14159265f) yaw += 6.2831853f;
		yaw = clampf(yaw, -0.45f, 0.45f);
		float pitch = clampf(asinf(clampf(dir.y, -1.0f, 1.0f)), -0.70f, 0.45f);
		Vec3 flat = rotate(quatYaw(app.anchorYaw + yaw), {0, 0, -1});
		dir = flat * cosf(pitch) + Vec3{0, sinf(pitch), 0};
	}
	app.anchorDir = dir;
	screenDistance(app) = clampf(dist, lim.dMin, lim.dMax);
	screenWidth(app) = clampf(screenWidth(app) * zoom, lim.wMin, lim.wMax);
	// L'écran reste tourné vers le joueur.
	app.screenYaw = atan2f(-dir.x, -dir.z);
	float rel = app.screenYaw - app.anchorYaw;
	while (rel > 3.14159265f) rel -= 6.2831853f;
	while (rel < -3.14159265f) rel += 6.2831853f;
	app.aimYaw[app.environment] = rel;
	app.aimPitch[app.environment] = asinf(clampf(dir.y, -1.0f, 1.0f));
	app.aimSaved[app.environment] = true;
	placeScreen(app, false);
}

// Le joueur tient un coin de l'écran : seule sa taille change.
void resizeScreen(App &app, float zoom) {
	if (app.menuOnWrist) {
		app.wristGameMenuW = clampf(app.wristGameMenuW * zoom, 0.12f, 1.0f);
		return;
	}
	const Limits &lim = kLimits[app.environment];
	shownWidth(app) = clampf(shownWidth(app) * zoom, lim.wMin, lim.wMax);
	placeScreen(app, false);
}

bool usesPassthrough(int env) { return env == lolvr::kEnvPassthroughFrame || env == lolvr::kEnvPassthroughCrt; }

void setEnvironment(App &app, int env, XrTime time) {
	if (env < 0 || env >= kEnvCount)
		env = lolvr::kEnvLibrary;
	if (usesPassthrough(env) && !app.passthroughSupported)
		env = lolvr::kEnvLibrary;
	setPassthrough(app, usesPassthrough(env));
	if (usesPassthrough(env) && !app.passthroughActive)
		env = lolvr::kEnvLibrary;
	app.environment = env;
	LOGI("décor : %d", env);
	if (app.headValid) {
		updateFloor(app, time);
		placeScreen(app, true);
	}
}

// Vue classique (mode 0 : bibliothèque, réalité mixte ou PC 486, au choix) ou mode immersif (1 et 2 :
// le donjon en 3D, une seule vue, sans réalité mixte ni PC 486).
void setViewMode(App &app, int mode, XrTime time) {
	const bool was = app.dungeonMode != 0, immersive = mode != 0;
	if (immersive && !was)
		app.classicEnv = app.environment;
	app.dungeonMode = mode;
	if (immersive != was)
		setEnvironment(app, immersive ? lolvr::kEnvLibrary : app.classicEnv, time);
	app.settingsDirty = true;
}

// L'écran sans son cadre doré : un menu du jeu montré seul ; (1.13) la réalité mixte, où l'image flotte dans la pièce.
// (1.17) La fiche d'un personnage aussi, en immersif : posée dans le donjon, sans cadre.
bool screenFrameless(const App &app) { return (app.menuAlone && app.split) || (app.dungeonMode && app.charSheet); }

// (1.14) La vue Fenêtres (classique ou réalité mixte) : l'inventaire et les textes du mode immersif.
// (1.35) La Colonne classique aussi : seule son interface change.
bool windowsView(const App &app) { return !app.dungeonMode && (classicViewOf(app) == 1 || classicViewOf(app) == 3); }

bool columnShown(const App &app) { return app.dungeonMode ? app.hudMode == 4 : classicViewOf(app) == 3; }

// (1.18) Le grand écran (classique ou réalité mixte), légèrement courbé vers le joueur : le rayon, 0 s'il est plat. La
// vue Fenêtres et le PC 486 restent comme ils sont.
float screenCurveRadius(const App &app) {
	// (1.37 : les fenêtres et la Colonne aussi, sauf un menu montré seul)
	const bool big = !app.dungeonMode && !app.menuAlone && !app.menuOnWrist && (app.split ? windowsView(app) : classicViewOf(app) == 0) && !lolvr::isCrtEnv(app.environment);
	return big && app.cylinderSupported ? app.dispW * lolvr::kScreenCurve : 0.0f;
}

int vrModeOf(const App &app) { return app.dungeonMode ? kVrImmersive : usesPassthrough(app.classicEnv) ? kVrMixed : kVrClassic; }

int classicViewOf(const App &app) { return lolvr::isCrtEnv(app.classicEnv) ? 2 : !app.detached ? 0 : app.classicColumn ? 3 : 1; }

// Grand écran, fenêtres, Colonne, PC 486.
int nextClassicView(const App &app) {
	static const int next[4] = {1, 3, 0, 2};
	return next[classicViewOf(app) & 3];
}

void setClassic(App &app, int mode, int view, XrTime time) {
	if (mode == kVrMixed && !app.passthroughSupported)
		mode = kVrClassic;
	if (view != 2) {
		app.detached = view == 1 || view == 3;
		app.classicColumn = view == 3;
	}
	app.classicEnv = mode == kVrMixed ? (view == 2 ? lolvr::kEnvPassthroughCrt : lolvr::kEnvPassthroughFrame)
	                                  : (view == 2 ? lolvr::kEnvLibraryCrt : lolvr::kEnvLibrary);
	if (app.dungeonMode)
		setViewMode(app, 0, time);
	else
		setEnvironment(app, app.classicEnv, time);
	app.classicEnv = app.environment; // (la réalité mixte peut avoir échoué)
	// La première fois en vue classique ou en réalité mixte : rappeler que L3 change la vue. (1.12.2 : une seule
	// fois en tout ; avant, une par mode.)
	if (!app.viewNotices && app.comfort.tips) {
		app.viewNotices = 3;
		app.ui.openViewNotice();
	}
	app.settingsDirty = true;
}

// La luminosité (le confort) : une puissance appliquée à la vue du jeu (< 1 éclaircit les ombres sans
// brûler les clairs).
float brightnessGamma(int step) {
	static const float kGamma[lolvr::kBrightnessSteps] = {1.0f, 0.86f, 0.74f, 0.64f, 0.56f};
	return kGamma[step < 0 ? 0 : step >= lolvr::kBrightnessSteps ? lolvr::kBrightnessSteps - 1 : step];
}

} // namespace lolvrapp

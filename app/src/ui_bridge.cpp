// lol-vr-3d — ui_bridge.cpp (voir app.h)
#include "app.h"

namespace lolvrapp {

// Bord gauche du cadre d'un personnage dans l'image du jeu (même calcul que le jeu).
int portraitX(int count, int index) {
	int t = (235 - count * 66) / (count + 1);
	return index * 66 + t * (index + 1) + 83;
}

// Le rayon du doigt dans le donjon 3D : le mur droit devant le groupe, ou le sol jusqu'à ce mur.
// Renvoie la position correspondante dans l'image du jeu (0..1), et le point touché (monde).
bool dungeonPick(App &app, Vec3 tip, Vec3 dir, float &gu, float &gv, Vec3 &hitW, Vec3 &rightW, Vec3 &upW) {
	const lolvr::LevelSnapshot &l = app.level;
	app.pickFace = -1;
	app.pickItem = -1;
	if (l.level <= 0)
		return false;
	Mat4 model = lolvr::dungeonModel(app.roomPos, app.dunYaw, app.partyX, app.partyZ, app.partyYaw);
	Vec3 c0{model.m[0], model.m[1], model.m[2]}, c1{model.m[4], model.m[5], model.m[6]}, c2{model.m[8], model.m[9], model.m[10]};
	Vec3 t{model.m[12], model.m[13], model.m[14]};
	auto toLevel = [&](Vec3 p) { Vec3 r = p - t; return Vec3{dot(c0, r), dot(c1, r), dot(c2, r)}; };
	auto dirLevel = [&](Vec3 v) { return Vec3{dot(c0, v), dot(c1, v), dot(c2, v)}; };
	Vec3 o = toLevel(tip), v = dirLevel(dir);
	lolvr::DungeonPick pk;
	lolvr::pickDungeon(l.walls, l.block, l.direction, app.dunTex, o, v, pk);
	// Un objet posé par terre, visé sur son image : le clic va à l'endroit du sol où le jeu le dessine
	// (sinon le rayon traverse l'objet et touche le sol derrière, une case plus loin).
	if (app.headValid) {
		const Vec3 cam = toLevel(app.headPos);
		const float wallT = pk.px >= 0.0f ? length(pk.hit - o) : 1e30f;
		float bestT = 1e30f;
		for (size_t j = 0; j < app.spriteList.size(); j++) {
			const lolvr::DungeonSprite &d = app.spriteList[j];
			if (d.layer < 0 || (size_t)d.layer >= l.sprites.size() || l.sprites[d.layer].kind != 1)
				continue;
			if (d.ceiling || app.flightOf[j] >= 0)
				continue;
			// Posé dans une alcôve (en hauteur, contre le mur) : toute l'alcôve se clique, pas seulement
			// les quelques pixels de l'objet que le jeu teste.
			const bool niche = d.base > 0.02f;
			if (niche && (l.sprites[d.layer].flying <= 1 || d.base > lolvr::kWallHeight * 0.8f))
				continue;
			float tx = cam.x - d.x, tz = cam.z - d.z;
			const float tl = sqrtf(tx * tx + tz * tz);
			if (tl < 1e-3f)
				continue;
			const float nx = tx / tl, nz = tz / tl, rx = nz, rz = -nx;
			const float cx = d.x + rx * d.offset, cz = d.z + rz * d.offset;
			const float den = v.x * nx + v.z * nz;
			if (fabsf(den) < 1e-4f)
				continue;
			const float t = ((cx - o.x) * nx + (cz - o.z) * nz) / den;
			// (posé dans la case devant, une porte ouverte : le rayon touche d'abord le plan du cadre, que
			// l'on traverse ; l'objet de la case devant se prend quand même, comme dans le jeu)
			const lolvr::LevelSprite &ls = l.sprites[d.layer];
			static const int adx[4] = {0, 1, 0, -1}, adz[4] = {-1, 0, 1, 0};
			const int aheadB = (l.block + adx[l.direction & 3] + adz[l.direction & 3] * 32) & 1023;
			const bool inAhead = !niche && (((ls.y >> 8) & 31) * 32 + ((ls.x >> 8) & 31)) == aheadB;
			if (t <= 0.0f || t >= bestT || (t > wallT + 0.02f && !inAhead))
				continue;
			const Vec3 h = o + v * t;
			const float u = (h.x - cx) * rx + (h.z - cz) * rz;
			// Une prise généreuse : un peu plus large que l'image, et plus haute (un petit objet se
			// vise sans pointer le sol, et sans se pencher).
			const float pad = 0.06f, top = fmaxf(d.height + pad, 0.28f);
			const float halfW = niche ? fmaxf(d.width * 0.5f + pad, lolvr::kBlockSize * 0.22f) : d.width * 0.5f + pad;
			const float below = niche ? 0.25f : pad, above = niche ? fmaxf(top, 0.7f) : top;
			if (fabsf(u) > halfW || h.y < d.base - below || h.y > d.base + above)
				continue;
			float spx, spy;
			if (!lolvr::floorGamePoint(l.block, l.direction, d.x, d.z, spx, spy))
				continue;
			bestT = t;
			app.pickItem = l.sprites[d.layer].id;
			pk.px = spx;
			pk.py = spy;
			pk.face = -1;
			pk.hit = Vec3{d.x, 0.0f, d.z};
			pk.forward = Vec3{0, 1, 0};
			static const int ddx[4] = {0, 1, 0, -1}, ddz[4] = {-1, 0, 1, 0};
			const int dd = l.direction & 3;
			pk.right = Vec3{-(float)ddz[dd], 0.0f, (float)ddx[dd]};
			if (niche) { // (le pointeur sur l'alcôve, pas au sol)
				pk.hit = h;
				pk.forward = Vec3{nx, 0.0f, nz};
				pk.right = Vec3{rx, 0.0f, rz};
			}
		}
	}
	static const int dx[4] = {0, 1, 0, -1}, dz[4] = {-1, 0, 1, 0};
	const int d = l.direction & 3;
	const Vec3 fAhead{(float)dx[d], 0.0f, (float)dz[d]};
	const float px = pk.px, py = pk.py;
	const int face = pk.face;
	const Vec3 hit = pk.hit, finalF = pk.forward, finalR = pk.right;
	if (px < 0.0f)
		return false;
	// (1.1) Un mur de côté qui ne répond pas au clic (ni levier, ni bouton, ni niche, ni script) : rien. Avant,
	// le groupe s'y tournait le temps du clic, puis revenait — la boussole et la flèche de la carte tournaient
	// pour rien, et le clic tombait dans la vue de face.
	if (face >= 0 && face != d && app.pickItem < 0) {
		const int nb = (int)l.block + dz[face] * 32 + dx[face];
		const uint8_t t = nb >= 0 && nb < 1024 ? l.walls[nb * 4 + ((face + 2) & 3)] : 0;
		if (!t || (!l.wallSpecial[t] && !app.dunTex.place[t])) // (1.3 : l'image d'un lieu répond toujours)
			return false;
	}
	app.pickFace = face;
	gu = px / 320.0f;
	gv = py / 200.0f;
	hitW = transformPoint(model, hit);
	rightW = normalize(transformDir(model, finalR));
	upW = finalF.y > 0.5f ? normalize(transformDir(model, fAhead)) : normalize(transformDir(model, Vec3{0, 1, 0}));
	return true;
}

// (1.23) « Grouped-fade » : ce que la tête regarde derrière les fenêtres. Un objet posé (par terre, dans une niche) ou planté
// dans la case voisine : 2. Un mur de la case du groupe : 1, le même pour tous, bouton secret ou non. Rien pendant une scène,
// un menu, un objet tenu ; pas les murs quand un monstre est près (les personnages restent bien visibles au combat).
static void fadeBehind(App &app, lolvr::UiFrameInput &in) {
	const lolvr::LevelSnapshot &l = app.level;
	if (app.hudMode != 3 || !app.dungeonMode || !app.dungeonVisible || !app.inDungeon || !app.headValid || l.level <= 0 || l.sceneBusy || l.scenePicture ||
	    l.itemInHand || in.gameModal || in.mapOver || in.cinemaOn || !in.screenHidden)
		return;
	const float kNear = 4.5f; // (la case du groupe et celle d'à côté)
	auto look = [&](Vec3 o, Vec3 v) {
		float gu, gv;
		Vec3 hit, r, u;
		if (dungeonPick(app, o, v, gu, gv, hit, r, u) && app.pickItem > 0 && length(hit - o) < kNear)
			return 2;
		const Mat4 model = lolvr::dungeonModel(app.roomPos, app.dunYaw, app.partyX, app.partyZ, app.partyYaw);
		const Vec3 c0{model.m[0], model.m[1], model.m[2]}, c1{model.m[4], model.m[5], model.m[6]}, c2{model.m[8], model.m[9], model.m[10]};
		const Vec3 p = o - Vec3{model.m[12], model.m[13], model.m[14]};
		lolvr::DungeonPick pk;
		const Vec3 lo{dot(c0, p), dot(c1, p), dot(c2, p)};
		lolvr::pickDungeon(l.walls, l.block, l.direction, app.dunTex, lo, Vec3{dot(c0, v), dot(c1, v), dot(c2, v)}, pk);
		if (pk.face < 0 || length(pk.hit - lo) > kNear)
			return 0;
		static const int dx[4] = {0, 1, 0, -1}, dz[4] = {-1, 0, 1, 0};
		const uint8_t t = l.walls[((l.block + dz[pk.face] * 32 + dx[pk.face]) & 1023) * 4 + ((pk.face + 2) & 3)];
		return app.dunTex.kind[t] == lolvr::kWallObject ? 2 : 1;
	};
	const int face0 = app.pickFace, item0 = app.pickItem;
	in.fadeBehind = look(in.headPos, in.headDir);
	in.fadeAim = in.aimValid && in.fadeBehind == 2 && look(in.tip, in.dir) == 2;
	app.pickFace = face0;
	app.pickItem = item0;
	if (in.fadeBehind == 1)
		for (const lolvr::LevelSprite &s : l.sprites) {
			const int bx = abs(((s.x >> 8) & 31) - (l.block & 31)), by = abs(((s.y >> 8) & 31) - ((l.block >> 5) & 31));
			if (s.kind == 0 && bx <= 2 && by <= 2)
				in.fadeBehind = 0;
		}
}

// (1.28) La colonne. Cachée quand le jeu retire les commandes (une scène, un personnage qui parle dans le donjon) : les portraits
// de la boîte de texte ne sont plus en double. Dans une boutique, ou devant quelqu'un à qui l'on peut donner un objet, le jeu
// laisse les commandes : elle reste. Et le bouton de la porte droit devant : la tête le regarde, la main le vise.
static void columnState(App &app, lolvr::UiFrameInput &in, double now) {
	const lolvr::LevelSnapshot &l = app.level;
	// (1.31) Un menu ouvert, du jeu ou de l'app : l'interface s'efface partout, en immersif.
	in.menuHide = app.dungeonMode && app.gameStarted && (app.gameMenuOpen || app.ui.settingsOpen() || app.helpOpen);
	if (!columnShown(app) || !app.gameStarted)
		return;
	// (1.28.1) Le jeu dit s'il attend le joueur : sa boucle tourne. Arrêtée pendant une image de scène ou une réplique (Lyle, ses
	// réponses comprises), la colonne se cache ; elle revient quand la boucle repart (un objet à donner, une boutique).
	if (l.mainTurns != app.turnsSeen) {
		app.turnsSeen = l.mainTurns;
		app.turnsAt = now;
	}
	const bool waits = now - app.turnsAt < 0.25;
	// (1.34.1) Devant un lieu (la marina, l'auberge), sans personne qui parle : elle reste. Le jeu s'arrête un instant en y arrivant :
	// elle s'effaçait, puis revenait.
	const bool atPlace = l.textRect == 0 && (app.previewOn || app.facePlace || (app.atHold && app.holdPlaceShown) || (!app.dungeonMode && l.viewPlace >= 0)); // (1.35 : en classique, c'est le jeu qui le dit)
	const bool talk = (app.cutscene && !atPlace) || (!waits && ((l.scenePicture && !atPlace) || l.textRect != 0)) || (l.sceneBusy && l.textRect != 0 && !l.scenePicture && !l.itemInHand);
	if (talk && l.giftRect == 0 && !app.gameMenuOpen && !app.charSheet)
		app.columnHideUntil = now + 0.3; // (d'une réplique à l'autre, elle ne revient pas)
	in.columnHide = now < app.columnHideUntil && l.giftRect == 0;
	const uint32_t r = l.doorButton;
	if (!r || !app.dungeonVisible || !app.inDungeon || !app.headValid || l.sceneBusy || l.scenePicture || l.itemInHand || (l.charReady & 16) || in.gameModal || in.mapOver || in.cinemaOn)
		return;
	const float x0 = (float)(r & 511), y0 = (float)((r >> 9) & 127), x1 = x0 + (float)((r >> 16) & 511), y1 = y0 + (float)((r >> 25) & 127) * 2.0f;
	const int face0 = app.pickFace, item0 = app.pickItem;
	auto near = [&](Vec3 o, Vec3 v, float pad) {
		float gu, gv;
		Vec3 hit, a, b;
		if (!dungeonPick(app, o, v, gu, gv, hit, a, b) || app.pickFace != (l.direction & 3) || app.pickItem >= 0)
			return false;
		const float x = gu * 320.0f, y = gv * 200.0f;
		return x >= x0 - pad && x <= x1 + pad && y >= y0 - pad && y <= y1 + pad;
	};
	in.doorSeen = near(in.headPos, in.headDir, 30.0f); // (un regard n'est jamais précis)
	in.doorAim = in.aimValid && near(in.tip, in.dir, 12.0f); // (1.28.1 : tout le bouton et son montant ; 2 avant)
	app.pickFace = face0;
	app.pickItem = item0;
}

// L'engrenage du poignet, ou le bouton menu (1.10) : ouvre le menu du jeu, ou le referme.
void gameMenuButton(App &app, double now) {
	if (!app.viewChosen && !app.gameMenuOpen) { // (1.21 : comme l'engrenage : le choix du mode d'abord)
		app.chooserOpen = true;
		app.chooserPlaced = false;
		app.helpOpen = false;
		return;
	}
	// La disquette du poignet : le bouton des options du jeu (11..32, 179..199), ou referme le menu.
	app.menuAskedAt = now;
	if (app.gameMenuOpen) {
		typeKey(app, RETROK_ESCAPE, 0, now);
	} else if (app.gameStarted && app.inDungeon && app.level.sceneBusy && app.atHold && app.holdPlaceShown && app.placeLeavingStep == 0) {
		// (1.10.1) Devant un lieu (l'auberge, le manoir) : un pas en arrière d'abord (voir menuAfterStep).
		typeKey(app, RETROK_DOWN, 0, now);
		app.placeHail = false;
		app.menuAfterStep = now;
	} else if (app.gameStarted && app.inDungeon && app.level.sceneBusy) {
		// Une boutique, un dialogue : le menu du jeu ne s'y ouvre pas (la disquette, elle, y sauvegarde).
		app.menuLaterUntil = now + 4.0; // (1.10 : une note le dit)
	} else if (app.gameStarted && (app.inDungeon || app.charSheet)) {
		if (!app.devReportOpen && !app.devPending)
			devMark(app, now); // (1.9.1 : si c'est pour signaler un bug, voilà ce qu'on voyait)
		app.synthU = 21.5f / 320.0f;
		app.synthV = 189.0f / 200.0f;
		app.synthClickUntil = now + 0.16;
	} else if (app.gameStarted && app.cutscene) {
		app.menuLaterUntil = now + 4.0;
	}
	pulse(app, app.leftHanded ? kRight : kLeft, 0.3f, 0.03f); // (1.8.1 : la main de l'engrenage)
}

// (1.9) Les astuces : ce qui se passe et ce qui est à l'écran à cet instant (la règle elle-même : tips.cpp).
static void updateTips(App &app, const lolvr::UiFrameOutput &out, double now) {
	const uint8_t *map = app.ui.buttonMap();
	auto has = [&](int fn) {
		for (int i = 0; i < lolvr::kSlotCount; i++)
			if (map[i] == fn)
				return true;
		return false;
	};
	lolvr::TipInputs t;
	t.now = now;
	t.calm = app.comfort.tips && app.gearKnown && app.gameStarted && app.inDungeon && !app.level.sceneBusy && app.level.textRect == 0 && !app.cutscene &&
	         !app.gameMenuOpen && !app.charSheet && !app.automapOpen && !app.chooserOpen && !app.ui.settingsOpen() && !app.helpOpen &&
	         !app.keyboardOpen && !app.devReportOpen && !app.sleeping && app.cinema <= 0.0f && !app.cinemaWanted;
	// (1.11) Le menu du jeu ouvert, ou la carte, sans rien d'autre : une note parle de chacun
	const bool tipsOn = app.comfort.tips && app.gearKnown && app.gameStarted && !app.level.sceneBusy && !app.cutscene && !app.chooserOpen && !app.ui.settingsOpen() && !app.helpOpen &&
	                    !app.keyboardOpen && !app.devReportOpen;
	t.menuOpen = tipsOn && app.gameMenuOpen && app.menuAlone && !app.afterDeath && !app.nameEntry;
	t.mapCalm = tipsOn && app.automapOpen && !app.gameMenuOpen;
	t.hitBehind = app.hitBehind;
	app.hitBehind = false;
	t.foughtNow = now - app.foughtAt < 0.1;
	t.characters = app.characters;
	t.selected = app.selectedChar;
	t.sleeping = app.sleeping;
	t.attackButton = has(lolvr::kFnAttack);
	t.charButton = has(lolvr::kFnNextChar);
	t.magicButton = has(lolvr::kFnMagic);
	t.zzzShown = out.zzzShown;
	t.floppyShown = app.gameStarted && app.inDungeon && !app.gameMenuOpen && (app.dungeonMode || windowsView(app)); // (1.17 : pas au grand écran)
	t.atlasIconShown = out.atlasIconShown || !app.split; // (grand écran, PC 486 : l'icône du jeu)
	t.lanternIconShown = t.atlasIconShown;
	t.windowsShown = out.windowsShown;
	t.invRow = out.invRow;
	t.mapOpen = app.automapOpen || (app.atlasOn && !app.mapClassic);
	uint32_t g = app.tipGestures; // (attaquer, changer de personnage, lancer, utiliser : input.cpp)
	app.tipGestures = 0;
	if (out.restClick)
		g |= 1u << lolvr::kTipRest;
	if (out.action == lolvr::kUiActionQuickSave || out.action == lolvr::kUiActionQuickLoad)
		g |= 1u << lolvr::kTipFloppy;
	if (app.ui.settingsOpen())
		g |= 1u << lolvr::kTipComfort;
	if (out.invTabUsed)
		g |= 1u << lolvr::kTipInventory;
	if (t.mapOpen || out.action == lolvr::kUiActionToggleAtlas)
		g |= 1u << lolvr::kTipAtlas;
	t.gestures = g;
	t.closed = out.tipClosed;
	app.tips.update(t, app.level);
	app.tipsAt = now;
	if (app.tips.appeared())
		pulse(app, app.activeHand, 0.25f, 0.05f); // (une petite vibration : une note vient de paraître)
	if (app.tips.takeChanged())
		app.settingsDirty = true;
	// (1.9.2) « Aux armes ! » : la seule note où le jeu attend, le temps d'appuyer sur le bouton ou de la
	// fermer. Seulement si elle est vraiment à l'écran : jamais un jeu figé sans dire pourquoi.
	const bool freeze = app.tips.freezes() && out.tipShown;
	if (freeze != app.tipPause) {
		app.tipPause = freeze;
		applyPause(app);
	}
}

void updateUi(App &app, XrTime time, float dt, double now, bool pointer, bool triggerPressed, XrVector2f rightStick, lolvr::UiFrameOutput &out) {
	devFrame(app, now);
	lolvr::UiFrameInput in;
	in.dt = dt;
	in.anchorPos = app.anchorPos;
	in.anchorYaw = app.anchorYaw;
	int hand = app.activeHand;
	in.aimValid = pointer && app.aimValid[hand] && app.screenPlaced;
	if (in.aimValid) {
		Quat aimRot = toQuat(app.aimPose[hand].orientation);
		in.tip = toVec3(app.aimPose[hand].position) + rotate(aimRot, lolvr::gloveFingertip(hand == kLeft, 0.0f));
		in.dir = rotate(aimRot, {0, 0, -1});
	}
	in.triggerDown = pointer && app.triggerDown[hand];
	for (int h = 0; h < 2; h++) {
		in.pokeValid[h] = app.aimValid[h] && app.screenPlaced;
		if (in.pokeValid[h])
			in.poke[h] = toVec3(app.aimPose[h].position) + rotate(toQuat(app.aimPose[h].orientation), lolvr::gloveFingertip(h == kLeft, 0.0f));
	}
	in.triggerPressed = pointer && triggerPressed;
	in.holdToMove = true;
	const bool windows = windowsView(app); // (1.14)
	{
		const uint32_t sr = app.level.sceneRect;
		in.spellsCovered = (app.dungeonMode || windows) && app.level.scenePicture && app.level.sceneBusy && sr != 0 && (int)(sr & 511) < 112;
		// (0.98) Les textes coupés : l'image de la scène descend jusqu'à la ligne de messages.
		in.sceneOverLine = (app.dungeonMode || windows) && app.level.scenePicture && app.level.sceneBusy && sr != 0 && (int)((sr >> 9) & 127) + (int)((sr >> 25) & 127) * 2 > 121;
		in.sceneOverColumn = app.level.scenePicture && app.level.sceneBusy && sr != 0 && (int)(sr & 511) + (int)((sr >> 16) & 511) > 288 && (int)((sr >> 9) & 127) < 122;
		// (1.15.1) Les icônes du bras (atlas, boussole, lanterne) : relevées seulement quand le jeu montre son donjon,
		// depuis un instant. L'auberge, sans tous les drapeaux d'une scène, y mettait un bout de son image.
		if (app.level.scenePicture || app.level.sceneBusy || app.cutscene || app.cinema > 0.0f || !app.frameIsDungeon)
			app.stripUnsafeUntil = now + 0.3;
		in.stripUnsafe = now < app.stripUnsafeUntil;
		in.partyHas = app.level.partyHas;
		in.compassRgb = app.level.compassRgb.size() == 32 * 28 * 3 ? app.level.compassRgb.data() : nullptr;
		in.compassSerial = app.level.compassSerial;
		in.sheetRgb = app.level.sheetChar >= 0 && app.level.sheetRgb.size() == 208 * 120 * 3 ? app.level.sheetRgb.data() : nullptr;
		in.sheetSerial = app.level.sheetSerial;
		in.scrollGift = app.gameStarted && app.split && app.level.giftRect != 0 && (app.level.giftRect & 511) < 112;
		in.compassGift = app.level.giftRect != 0 && (app.level.giftRect & 511) >= 288;
	}
	in.aimHand = hand;
	in.stickX = rightStick.x;
	in.stickY = rightStick.y;
	in.screenPos = viewCenter(app);
	in.basePos = app.screenPos;
	in.fullW = screenWidth(app);
	in.roomClamp = lolvr::isLibraryEnv(app.environment);
	in.roomPos = app.roomPos;
	in.roomYaw = app.anchorYaw;
	in.screenRot = screenRot(app);
	in.dispW = app.dispW;
	in.dispH = app.dispH;
	in.cropX = app.cropX; in.cropY = app.cropY; in.cropW = app.cropW; in.cropH = app.cropH;
	in.bandH = app.bandH;
	for (int i = 0; i < 4; i++)
		in.bandRect[i] = app.bandRect[i];
	in.crt = lolvr::isCrtEnv(app.environment);
	in.split = app.split;
	in.keyboardOpen = app.keyboardOpen;
	in.devMode = app.devMode;
	in.freshAsked = app.freshAskedAt > 0.0 && now - app.freshAskedAt < 6.0;
	in.devNote = app.devNote;
	in.devName = app.devName;
	in.devStatus = app.devStatus;
#if LOLVR_ESSAI
	testFill(app, now, in);
#endif
	// (1.6) Le personnage des boutons A et B : c'est le jeu qui l'encadre, de son bleu pâle d'origine
	// (couleur 212), dans son image ; plus d'encadré jaune dessiné par le casque.
	{
		const int sel = app.characters > 0 ? app.selectedChar : -1;
		if (sel != app.selCharSent) {
			CoreHost::get().setSelectedCharacter(sel);
			app.selCharSent = sel;
		}
	}
	if (app.inDungeon && app.characters > 0) {
		if (app.level.magicMenu >= 0 && app.level.magicMenu < app.characters && now - app.magicCastAt > 1.5) { // (1.30.2 : plus dès qu'il est lancé)
			// Le niveau en surbrillance, dans la colonne des niveaux à droite du portrait
			in.magicMark[0] = (float)portraitX(app.characters, app.level.magicMenu) + 44.0f;
			in.magicMark[1] = 144.0f + 8.0f * (float)app.spellLevel;
			in.magicMark[2] = 22.0f;
			in.magicMark[3] = 8.0f;
		}
	}
	app.ui.setOptions(app.fireOn, app.detached);
	app.ui.setDungeonOption(app.dungeonMode);
	app.ui.setHudMode(app.hudMode);
	app.ui.setCinema(app.cinemaSize, app.cinemaIntro);
	app.ui.setAtlasOption(app.atlasOn && !app.mapClassic);
	app.ui.setMapClassic(app.mapClassic);
	app.ui.setMapWrist(app.mapClassic ? 0 : app.mapWrist);
	app.ui.setLeftHanded(app.leftHanded);
	app.ui.setComfort(app.comfort);
	if (!app.dungeonMode && !windows) {
		// (grand écran, PC 486 : l'inventaire d'origine du jeu, ses flèches comprises — avant, il restait
		// dans celui du mode immersif, 48 places, quand on venait de ce mode : ses flèches ne répondaient plus)
		CoreHost::get().inventoryDisable();
	} else if (app.dungeonMode && app.hudMode == 1) {
		CoreHost::get().inventoryDisable(); // la ligne d'objets du jeu, avec ses flèches
	} else {
		CoreHost::get().inventoryEnable();
		if (app.level.invSerial != 0 && app.level.invRgb.size() == 176 * 132 * 3) {
			in.invRgb = app.level.invRgb.data();
			in.invSerial = app.level.invSerial;
		}
	}
	{
		const lolvr::LevelSnapshot &l = app.level;
		lolvr::UiMap &m = app.atlasMap;
		if (l.map.serial != app.atlasMapSerial || l.wallsSerial != app.atlasWallsSerial || l.block != app.atlasBlock || l.direction != app.atlasDir) {
			app.atlasMapSerial = l.map.serial;
			app.atlasWallsSerial = l.wallsSerial;
			app.atlasBlock = l.block;
			app.atlasDir = l.direction;
			m.serial++;
			m.available = l.map.available && l.level > 0 && l.map.serial != 0;
			m.block = l.block;
			m.direction = l.direction;
			m.flags = l.map.flags;
			m.cls = l.map.cls;
			m.walls = l.walls;
			m.title = l.map.title;
			m.rgb = l.map.rgb.size() >= 320 * 200 * 3 ? l.map.rgb.data() : nullptr;
			m.legend.clear();
			for (const lolvr::MapSnapshot::Legend &e : l.map.legend) {
				lolvr::UiMap::Mark k;
				k.trigger = e.trigger;
				k.mark = e.mark;
				k.text = e.text;
				m.legend.push_back(k);
			}
		}
		in.atlasOn = app.atlasOn && !app.mapClassic && (app.inDungeon || app.atlasLive);
		in.atlasLive = app.atlasLive;
		in.map = &app.atlasMap;
	}
	app.ui.setVrState(vrModeOf(app), classicViewOf(app));
	app.ui.setLanguage(app.language);
	// Menu du poignet : sur la main gauche, quand on la regarde.
	in.palmValid = app.aimValid[kRight];
	if (in.palmValid) {
		in.palmPos = toVec3(app.aimPose[kRight].position);
		in.palmRot = toQuat(app.aimPose[kRight].orientation);
	}
	in.wristValid = app.aimValid[kLeft];
	// La disquette : une partie en cours (le donjon, une boutique, une fiche), aucun menu du jeu ouvert.
	// (1.34.1) Pas pendant une cinématique ni une réplique : la partie s'y rechargeait dans la pièce de la scène, sans la scène (la
	// porte de Richard). La boucle du jeu y est arrêtée ; elle tourne dans le donjon, et dans une boutique qui attend.
	if (app.level.mainTurns != app.saveTurns) {
		app.saveTurns = app.level.mainTurns;
		app.saveTurnsAt = now;
	}
	const bool sceneRuns = app.cutscene || ((app.level.sceneBusy || app.level.scenePicture) && now - app.saveTurnsAt > 0.4);
	in.quickSaveOk = app.gameStarted && !app.gameMenuOpen && !sceneRuns && (app.inDungeon || app.charSheet || app.level.sceneBusy);
	app.quickSaveNow = in.quickSaveOk;
	in.atlasBarred = app.atlasBarred = app.gameStarted && sceneRuns; // (1.35)
	in.quickSaveShown = in.quickSaveOk || (app.gameStarted && (app.gameMenuOpen || sceneRuns)); // (1.1 : grisée pendant le menu)
	// (1.6.2) Annuler le dernier chargement : 15 s au poignet après le chargement (le jeu ne s'arrête pas),
	// et dans le menu VR tant qu'il n'y a pas eu de nouvelle sauvegarde
	in.undoButton = app.gameStarted && app.undoAvailable && in.quickSaveOk && now - app.undoShownAt < 8.0;
	// (1.4) Le menu VR au poignet aussi large que le menu du jeu (1.6 : 416 pixels de large, le double
	// des 208 du menu du jeu, à la même taille de texte) : un coin de l'un
	// agrandit l'autre.
	{
		static float lastW = -1.0f, lastScale = -1.0f;
		if (app.wristGameMenuW != lastW)
			app.ui.setWristMenuScale(app.wristGameMenuW / 416.0f);
		else if (app.ui.wristMenuScale() != lastScale)
			app.wristGameMenuW = clampf(app.ui.wristMenuScale() * 416.0f, 0.12f, 1.0f);
		lastW = app.wristGameMenuW;
		lastScale = app.ui.wristMenuScale();
	}
	// (0.89 : l'engrenage grisé là où le menu du jeu ne s'ouvre pas — une scène, une boutique, l'intro ;
	// voir kUiActionGameMenu)
	in.gearOk = app.gameMenuOpen || (app.gameStarted && (app.inDungeon || app.charSheet) && !(app.inDungeon && app.level.sceneBusy && !(app.atHold && app.holdPlaceShown)));
	if (in.wristValid) {
		in.wristPos = toVec3(app.aimPose[kLeft].position);
		in.wristRot = toQuat(app.aimPose[kLeft].orientation);
	}
	in.headPos = app.headPos;
	in.headDir = rotate(app.headRot, {0, 0, -1});
	in.helpOpen = app.helpOpen;
	in.heldButtons = app.heldButtons;
	for (int h = 0; h < 2; h++) {
		in.controllerKnown[h] = app.controllerReady[h] && app.controllerKnown[h];
		const XrVector2f at = app.helpOpen ? getStick(app, h) : XrVector2f{0.0f, 0.0f};
		in.stickAt[h][0] = at.x;
		in.stickAt[h][1] = at.y;
		in.pull[h] = app.triggerValue[h];
		in.squeeze[h] = app.squeezeValue[h];
	}
	in.compassBlank = app.split && app.charSheet;
	in.textBoxActive = (app.bandShown && app.level.textRect != 0) || app.cutscene || ((app.dungeonMode || windows) && app.level.sceneBusy && !app.charSheet) || app.atlasLive;
	// (0.92 : l'atlas du jeu ouvert — les autres cartes, au poignet — : les fenêtres gardent l'image d'avant,
	// sinon elles prenaient sa couleur de parchemin)
	in.mapOver = app.automapOpen;
	// (l'éclair fait flasher tout l'écran du jeu : les fenêtres de l'interface gardent l'image d'avant)
	if (app.dungeonMode && app.level.spellBusy && app.level.spellKind == 6)
		in.textBoxActive = true;
	// (la boîte de texte du jeu redescend encore un instant sur les portraits après la scène, et le jeu
	// noircit un moment le bord de son écran : les fenêtres gardent l'image d'avant, sans l'encadré jaune
	// du personnage par-dessus la boîte, ni la barre noire)
	if (in.textBoxActive)
		app.textBoxUntil = now + 0.7;
	else if (now < app.textBoxUntil && !app.charSheet && !app.atlasLive)
		in.textBoxActive = true;
	in.partyMarkOff = app.level.textRect != 0 || in.textBoxActive;
	in.gameModal = app.gameMenuOpen; // (le menu du jeu, la défaite : les fenêtres gardent l'image d'avant)
	if (!app.frame.rgba.empty()) {
		in.gameRgba = app.frame.rgba.data();
		in.gameW = app.frame.width;
		in.gameH = app.frame.height;
	}
	in.gameSerial = app.frameSerial;
	in.itemInHand = app.level.itemInHand != 0;
	in.itemHold = app.itemHold.active();
	// (1.5 : aussi sous un menu du jeu — la défaite — : sans personnages, la découpe de leurs cases tombait
	// et la pierre revenait autour)
	in.characters = app.inDungeon || app.cutscene || app.gameMenuOpen ? app.characters : 0;
	for (int i = 0; i < in.characters && i < 4; i++)
		in.portraitX[i] = portraitX(in.characters, i);
	if (app.gameMenuOpen && app.gameStarted && !app.gearKnown) { // (1.17 : ouvert du bouton menu, il est trouvé aussi)
		app.gearKnown = true;
		app.settingsDirty = true;
	}
	// (1.21) Premier lancement : l'invitation au menu du titre (ou en jeu, si on l'a passée) ; le mode choisi, celle de
	// l'engrenage attend la partie.
	in.modePending = !app.viewChosen && !app.chooserOpen;
	in.gearHint = !app.gearKnown && !app.chooserOpen && (app.gameStarted || (in.modePending && app.titleMenu));
	in.tipId = now < app.menuLaterUntil ? lolvr::kTipMenuLater : app.gearKnown && now - app.tipsAt < 0.5 ? app.tips.shown() : -1;
	in.spellCount = app.level.spellCount;
	in.subtitles = app.level.textOn;
	in.spellsMany = app.level.spellCount > 1;
	in.spellsNone = !(app.level.partyHas & 8);
	in.chooserOpen = app.chooserOpen;
	in.screenHidden = !app.screenShown && app.cinema <= 0.0f;
	in.curveRadius = app.cinema > 0.0f ? cinemaRadius(app) : screenCurveRadius(app);
	in.screenLocked = sheetGlued(app); // (1.29 : la fiche tient à la Colonne ; sinon l'écran du mode cinéma se déplace et se redimensionne aussi)
	in.screenOnWrist = app.menuOnWrist;
	in.screenFrameless = screenFrameless(app);
	in.cinemaOn = (app.cinemaWanted || app.cinema > 0.0f) && app.gameStarted;
	// (1.30.2) La Colonne n'est à côté de l'image que tant qu'il y en a une. À la sortie de l'auberge, elle paraissait là, avec la
	// boussole, puis se décalait à sa place une fois le noir levé.
	in.columnBeside = in.cinemaOn && app.level.scenePicture && app.level.giftRect == 0;
	// (1.35) La Colonne classique ne se range que si l'image est plus large que la vue : sinon elle y est déjà, à côté.
	if (!app.dungeonMode && columnShown(app))
		in.columnBeside = app.level.scenePicture && !app.charSheet && app.cropW > 180.0f;
	if (in.cinemaOn) {
		float dy = app.cinemaYaw - app.screenYaw;
		while (dy > 3.14159265f) dy -= 6.2831853f;
		while (dy < -3.14159265f) dy += 6.2831853f;
		in.cinemaYaw = dy;
	}
	in.time = now;
	app.ui.setInfo(app.imageInfo[0], app.imageInfo[1]);
	if (!app.ui.hasLayout() && app.screenPlaced)
		app.ui.resetLayout(in);
	// La fenêtre du choix de la vue s'ouvre droit devant le joueur.
	if (app.chooserOpen && !app.chooserPlaced && app.screenPlaced && app.ui.hasLayout()) {
		Vec3 f = rotate(app.headRot, {0, 0, -1});
		app.ui.placement[lolvr::kPanelHelp] = lolvr::Ui::defaultHelpPlacement(wrapAngle(atan2f(-f.x, -f.z) - app.anchorYaw));
		app.chooserPlaced = true;
	}
	fadeBehind(app, in);
	columnState(app, in, now);
	in.coverT = in.aimValid ? bandCover(app, in.tip, in.dir) : 1e9f;
	app.ui.update(in, out, app.ss);
	app.rayTip = in.tip;
	app.rayDir = in.dir;
	placeBand(app, in, out);
	// Donjon 3D : le doigt qui ne vise ni l'écran ni une fenêtre peut viser le mur droit devant le
	// groupe (boutons, leviers, serrures, portes) ou le sol devant lui (objets à ramasser). Le clic
	// part dans le jeu, là où le jeu dessinerait ce point.
	app.aimOnUi = out.pointerValid || out.hitValid || out.dragging;
	if (in.aimValid && !out.pointerValid && !out.hitValid && !out.dragging && app.dungeonVisible) {
		float gu = 0, gv = 0;
		Vec3 hit, hr, hu;
		if (dungeonPick(app, in.tip, in.dir, gu, gv, hit, hr, hu)) {
			out.pointerValid = true;
			out.buttonsToGame = true;
			out.gu = gu;
			out.gv = gv;
			out.hitValid = true;
			out.hit = hit;
			out.hitRight = hr;
			out.hitUp = hu;
			out.hitRadius = 0.012f * length(hit - in.tip);
			out.pointerLong = false;
			showHeldItem(app, hit);
		}
	}

	if (app.menuOnWrist) {
		// (0.96) Un menu du jeu au poignet : il ne se déplace pas ; un coin change sa taille.
		if (out.screenResizing) {
			app.wristGameMenuW = clampf(app.wristGameMenuW * out.screenZoom, 0.12f, 1.0f);
			app.settingsDirty = true;
		}
	} else if (cinemaPlaced(app)) {
		// Mode cinéma : l'écran courbe se déplace autour du joueur (distance, hauteur ; le côté pour
		// cette scène seulement) et se redimensionne ; distance, hauteur et taille sont gardées.
		if (out.screenDragging) {
			const Vec3 v = out.screenCenter - app.cinemaHead;
			const float hd = sqrtf(v.x * v.x + v.z * v.z);
			if (hd > 0.1f) {
				app.cinemaYawOff = wrapAngle(atan2f(-v.x, -v.z) - app.dunYaw);
				app.cinemaR = clampf(hd, 0.6f, 4.0f);
				// (librement, plus haut ou plus bas : l'espace est local, 0 est la hauteur de la tête au
				// lancement ; la limite d'avant, 20 cm, bloquait l'écran sous les yeux)
				app.cinemaLift = clampf(out.screenCenter.y - cinemaBaseY(app), -1.5f, 1.5f);
			}
			app.cinemaZoom = clampf(app.cinemaZoom * out.screenZoom, 0.4f, 2.5f);
			app.settingsDirty = true;
		}
		if (out.screenResizing) {
			app.cinemaZoom = clampf(app.cinemaZoom * out.screenZoom, 0.4f, 2.5f);
			app.settingsDirty = true;
		}
	} else {
		if (out.screenDragging)
			dragScreen(app, out.screenCenter - Vec3{0, app.viewLift, 0} - rotate(screenRot(app), {app.viewShift, 0, 0}), out.screenZoom);
		if (out.screenResizing)
			resizeScreen(app, out.screenZoom);
	}
	// Mode développeur : la fenêtre du rapport ouverte, le clavier écrit la note (rien ne va au jeu).
	if (out.devReportOpen != app.devReportOpen) {
		app.devReportOpen = out.devReportOpen;
		if (app.devReportOpen)
			devReportOpened(app, now);
		else if (!app.devPending)
			app.devSaveAsked = false;
		if (out.devReportOpen && !app.keyboardOpen) {
			app.keyboardOpen = true;
			app.devKbAuto = true;
		} else if (!out.devReportOpen) {
			if (app.devKbAuto && app.keyboardOpen)
				app.keyboardOpen = false;
			app.devKbAuto = false;
			app.devStatus.clear();
		}
	}
	app.devTicket = out.devTicket;
	if (out.devSubmit && !app.devPending)
		devStartReport(app, now);
#if LOLVR_ESSAI
	testOutput(app, now, out);
#endif
	for (int i = 0; i < out.keyCount; i++) {
		if (app.devReportOpen && out.devFocus == 1) {
			// le nom du rapport : lettres, chiffres, tirets (un espace devient un tiret)
			const unsigned k = out.keys[i];
			if (k == 8) {
				if (!app.devName.empty())
					app.devName.pop_back();
			} else if (app.devName.size() < 40 && ((k >= 'a' && k <= 'z') || (k >= '0' && k <= '9') || k == '-' || k == '_' || k == ' ')) {
				const bool letter = k >= 'a' && k <= 'z';
				app.devName += k == ' ' ? '-' : (char)(letter && (out.keyMods[i] & lolvr::kUiModShift) ? k - 32 : k);
			}
			continue;
		}
		if (app.devReportOpen) {
			const unsigned k = out.keys[i];
			if (k == 8) {
				while (!app.devNote.empty() && ((unsigned char)app.devNote.back() & 0xC0) == 0x80)
					app.devNote.pop_back();
				if (!app.devNote.empty())
					app.devNote.pop_back();
			} else if (k == 13) {
				app.devNote += ' ';
			} else if (k >= 32 && k < 127 && app.devNote.size() < 600) {
				const bool letter = k >= 'a' && k <= 'z';
				app.devNote += (char)(letter && (out.keyMods[i] & lolvr::kUiModShift) ? k - 32 : k);
			}
			continue;
		}
		typeKey(app, out.keys[i], out.keyMods[i], now);
	}
	// L'atlas du jeu ouvert par une flèche de la fenêtre d'atlas : on tourne la page demandée.
	if (app.atlasBrowse != 0) {
		if (app.automapOpen && now - app.atlasBrowseSince > 0.6) {
			typeKey(app, app.atlasBrowse > 0 ? RETROK_RIGHT : RETROK_LEFT, 0, now);
			app.atlasBrowse = 0;
			app.atlasPageSentAt = now;
		} else if (now - app.atlasBrowseSince > 4.0) {
			app.atlasBrowse = 0;
		}
	}
	if (out.invSlot >= 0)
		CoreHost::get().inventoryClick(out.invSlot);
	app.quickSlots = out.quickSlots;
	if (out.invStore)
		storeItem(app, app.activeHand);
	if (out.sheetX >= 0)
		CoreHost::get().sheetClick(out.sheetX, out.sheetY);
	if (out.invSort)
		CoreHost::get().inventorySort(out.invSortColumns);
	switch (out.action) {
	case lolvr::kUiActionToggleFire:
		app.fireOn = !app.fireOn;
		app.settingsDirty = true;
		break;
	case lolvr::kUiActionToggleHelp:
		app.helpOpen = !app.helpOpen;
		if (app.helpOpen) {
			// Les manettes s'ouvrent par-dessus l'écran du jeu (ou droit devant, l'écran caché),
			// un peu en avant de lui, à la même taille apparente qu'avant.
			// (1.31) En immersif : droit devant le groupe, à hauteur des yeux, où que l'on regarde (le menu est au bras).
			const bool party = app.dungeonMode && app.gameStarted;
			const Vec3 target = party ? app.headPos + Vec3{-sinf(app.dunYaw), 0.0f, -cosf(app.dunYaw)} * 1.5f : app.screenShown ? viewCenter(app) : app.headPos + rotate(app.headRot, {0, 0, -1.5f});
			const Vec3 v = target - app.anchorPos;
			const float len = length(v) > 0.1f ? length(v) : 0.1f;
			const float dist = clampf(len - 0.35f, 0.7f, 1.05f);
			lolvr::UiPlacement pl = lolvr::Ui::defaultHelpPlacement(wrapAngle(atan2f(-v.x, -v.z) - app.anchorYaw));
			pl.b = asinf(clampf(v.y / len, -0.9f, 0.9f));
			pl.c = dist;
			pl.scale *= dist / 1.05f;
			app.ui.placement[lolvr::kPanelHelp] = pl;
		}
		break;
	case lolvr::kUiActionOpenKeyboard:
		app.keyboardOpen = true;
		app.keyboardAuto = false;
		break;
	case lolvr::kUiActionToggleMapClassic:
		// (0.96) Flottante, au poignet, classique, puis flottante.
		if (app.mapClassic) {
			app.mapClassic = false;
			app.mapWrist = 0;
		} else if (!app.mapWrist) {
			app.mapWrist = 1;
		} else {
			app.mapWrist = 0;
			app.mapClassic = true;
		}
		app.settingsDirty = true;
		break;
	case lolvr::kUiActionToggleHanded:
		app.leftHanded = !app.leftHanded;
		app.settingsDirty = true;
		break;
	case lolvr::kUiActionComfortChanged:
		app.comfort = app.ui.comfort();
		app.settingsDirty = true;
		break;
	case lolvr::kUiActionCalibrateHeight:
		// La hauteur seule (R3 recentre aussi la vue) : debout ou assis, tel que le joueur se tient.
		if (app.headValid) {
			updateFloor(app, time);
			app.roomPos.y = app.floorY; // (le sol du donjon, ou de la pièce, sous les pieds ; la vue ne tourne pas)
		}
		pulse(app, kRight, 0.3f, 0.03f);
		break;
	case lolvr::kUiActionQuickSave:
		// La disquette du poignet : une sauvegarde rapide (1.1 : trois places tour à tour, la plus ancienne
		// remplacée), nommée de la date, de l'heure et du niveau ; la confirmation : trois petites
		// vibrations de la main de la disquette, quand elle est faite. Deux clics en moins de 3 s : le
		// second ne fait rien (un double clic), une petite vibration.
		if ((app.quickSaveAsked >= 0 && now - app.quickSaveAsked < 3.0) || !app.quickSaveNow) { // (1.1 : grisée, rien)
			pulse(app, app.leftHanded ? kRight : kLeft, 0.15f, 0.02f);
			break;
		}
		CoreHost::get().quickSaveNew();
		app.quickSaveAsked = now;
		pulse(app, app.leftHanded ? kRight : kLeft, 0.3f, 0.03f);
		break;
	case lolvr::kUiActionUndoLoad:
		// (1.6.2) Annuler le dernier chargement : comme le chargement rapide, entre deux tours, dans le donjon
		if (app.gameStarted && app.undoAvailable && app.inDungeon && !app.level.sceneBusy && !app.gameMenuOpen) {
			CoreHost::get().undoLoad();
			app.undoShownAt = -1e9; // (le bouton s'efface ; un nouvel échange le remontre 8 s)
			pulse(app, kLeft, 0.9f, 0.12f);
			pulse(app, kRight, 0.9f, 0.12f);
		} else {
			// (1.16.3 : rien à annuler — le groupe était mort avant ce chargement, ou une sauvegarde est passée depuis — :
			// le jeu le dit, au lieu d'un bouton muet)
			if (app.gameStarted && !app.undoAvailable && app.inDungeon && !app.level.sceneBusy && !app.gameMenuOpen)
				CoreHost::get().undoLoad();
			pulse(app, app.leftHanded ? kRight : kLeft, 0.2f, 0.03f);
		}
		break;
	case lolvr::kUiActionQuickLoad:
		// (0.97) La disquette tenue 2 s : la sauvegarde rapide la plus récente (sans confirmation). Dans le
		// donjon seulement (le jeu charge entre deux tours) ; ailleurs, deux petites vibrations.
		if (app.gameStarted && app.inDungeon && !app.level.sceneBusy && !app.gameMenuOpen) {
			CoreHost::get().quickLoad();
			pulse(app, kLeft, 0.9f, 0.12f);
			pulse(app, kRight, 0.9f, 0.12f);
		} else {
			pulse(app, app.leftHanded ? kRight : kLeft, 0.2f, 0.03f);
			app.quickSavePulses = 1;
			app.quickSavePulseAt = now + 0.15;
		}
		break;
	case lolvr::kUiActionToggleAtlas:
		if (app.atlasBarred)
			break;
		app.atlasOn = !app.atlasOn;
		if (!app.atlasOn && app.atlasLive)
			typeKey(app, RETROK_ESCAPE, 0, now); // (l'atlas du jeu ouvert dans la fenêtre : il se ferme aussi)
		break;
	case lolvr::kUiActionAtlasPrev:
	case lolvr::kUiActionAtlasNext:
		if (!app.automapOpen) {
			app.atlasBrowse = out.action == lolvr::kUiActionAtlasNext ? 1 : -1;
			app.atlasBrowseSince = now;
			typeKey(app, RETROK_m, 0, now);
		}
		break;
	case lolvr::kUiActionFirstTime:
		// (1.10.2) Tout recommencer comme après une installation : au second clic (le premier prévient), les réglages
		// VR et les astuces d'origine, et le jeu repart avec son introduction. Les sauvegardes restent.
		if (app.freshAskedAt > 0.0 && now - app.freshAskedAt < 6.0) {
			app.freshAskedAt = -1.0;
			resetSettings(app);
			app.ui.closeMenu();
			app.startWait = app.forceCinema = false;
			app.everStarted = false;
			app.levelFadeIn = 1.0f;
			CoreHost::get().restartFresh();
		} else {
			app.freshAskedAt = now;
		}
		pulse(app, hand, 0.3f, 0.03f);
		break;
	case lolvr::kUiActionCloseHelp:
		app.helpOpen = false;
		break;
	case lolvr::kUiActionToggleLanguage:
		app.language = app.language == lolvr::kLangFrench ? lolvr::kLangEnglish : lolvr::kLangFrench;
		app.imagesCheckedAt = 0; // refaire les lignes d'information dans la nouvelle langue
		app.settingsDirty = true;
		break;
	case lolvr::kUiActionToggleHud: // (1.28) en immersif : la colonne, ou le grand bloc regroupé
		app.hudMode = app.hudMode == 4 ? 0 : 4;
		app.ui.setHudMode(app.hudMode);
		app.settingsDirty = true;
		break;
	case lolvr::kUiActionCycleCinema:
		// Moyen, grand, petit, sans
		app.cinemaSize = (app.cinemaSize + 1) % 4;
		// (une taille choisie : l'écran revient à sa place et à sa taille d'origine)
		app.cinemaZoom = 1.0f;
		app.cinemaR = cinemaPresetR(app.cinemaSize);
		app.cinemaLift = 0.0f;
		app.cinemaYawOff = 0.0f;
		app.cinemaHeld = false;
		app.ui.setCinema(app.cinemaSize, app.cinemaIntro);
		app.settingsDirty = true;
		break;
	case lolvr::kUiActionToggleCinemaIntro:
		app.cinemaIntro = !app.cinemaIntro;
		app.ui.setCinema(app.cinemaSize, app.cinemaIntro);
		app.settingsDirty = true;
		break;
	case lolvr::kUiActionCycleView:
		setClassic(app, vrModeOf(app), nextClassicView(app), time);
		break;
	case lolvr::kUiActionCloseKeyboard:
		app.keyboardOpen = false;
		app.keyboardAuto = false;
		break;
	case lolvr::kUiActionToggleDungeon: {
		// Le mode VR suivant : immersif, classique, réalité mixte (si le casque la permet).
		const int mode = vrModeOf(app);
		if (mode == kVrImmersive)
			setClassic(app, kVrClassic, classicViewOf(app), time);
		else if (mode == kVrClassic && app.passthroughSupported)
			setClassic(app, kVrMixed, classicViewOf(app), time);
		else
			setViewMode(app, 1, time);
		break;
	}
	case lolvr::kUiActionOpenChooser:
		app.chooserOpen = true;
		app.chooserPlaced = false;
		app.helpOpen = false;
		break;
	case lolvr::kUiActionChooseClassic:
	case lolvr::kUiActionChooseMixed:
	case lolvr::kUiActionChooseImmersive:
		// (la bibliothèque, ta pièce, ou le noir de l'immersif, où l'intro et les menus d'avant la partie restent)
		if (out.action == lolvr::kUiActionChooseImmersive) {
			setViewMode(app, 1, time);
			app.cinemaIntro = true;
			app.ui.setCinema(app.cinemaSize, app.cinemaIntro);
		} else {
			setClassic(app, out.action == lolvr::kUiActionChooseMixed ? kVrMixed : kVrClassic, classicViewOf(app), time);
		}
		app.viewChosen = true;
		app.chooserOpen = false;
		pulse(app, kRight, 0.3f, 0.03f);
		break;
	case lolvr::kUiActionChooseLanguage:
		// La langue, dans la fenêtre du premier lancement : l'application, et le jeu avec elle.
		if (out.language >= 0 && out.language <= 2) {
			app.language = out.language;
			app.langRequested = out.language;
			app.langRequestAt = now;
			if (app.coreStarted)
				CoreHost::get().setGameLanguage(out.language);
			app.settingsDirty = true;
		}
		pulse(app, kRight, 0.2f, 0.02f);
		break;
	case lolvr::kUiActionChooseSubtitles: // (1.33) comme dans le menu du jeu, qui les retient
		CoreHost::get().setSubtitles(out.subtitlesOn);
		pulse(app, kRight, 0.2f, 0.02f);
		break;
	case lolvr::kUiActionChooseTips:
		app.comfort.tips = out.tipsOn;
		app.settingsDirty = true;
		pulse(app, kRight, 0.2f, 0.02f);
		break;
	case lolvr::kUiActionGameMenu:
		gameMenuButton(app, now);
		break;
	case lolvr::kUiActionToggleKeyboard:
		app.keyboardOpen = !app.keyboardOpen;
		app.keyboardAuto = false;
		break;
	default:
		break;
	}
	if (now < app.menuLaterUntil && out.tipClosed) {
		app.menuLaterUntil = 0;
		out.tipClosed = false; // (cette note-là n'est pas une astuce)
	}
	updateTips(app, out, now);
	if (out.gearMenuOpened && !app.gearKnown) {
		app.gearKnown = true;
		app.settingsDirty = true;
	}
	// Invitation du premier lancement : une petite vibration de la main gauche de temps en temps.
	if (in.gearHint && app.screenPlaced && now >= app.gearNudgeAt) {
		if (app.gearNudgeAt > 0)
			pulse(app, app.leftHanded ? kRight : kLeft, 0.35f, 0.06f); // (0.96 : la main de l'engrenage)
		app.gearNudgeAt = now + 8.0;
	}
	if (out.wristLiftChanged) // (1.2)
		app.settingsDirty = true;
	if (out.layoutChanged)
		app.settingsDirty = true;
	// (0.97) La disquette tenue : une vibration qui monte jusqu'au chargement.
	if (out.floppyHold > 0.0f && now >= app.floppyPulseAt) {
		pulse(app, hand, 0.08f + 0.6f * out.floppyHold, 0.03f);
		app.floppyPulseAt = now + 0.10;
	}
	app.controlsShown = out.controlsShown; // (1.27)
	for (int h = 0; h < 2; h++)
		app.controls[h] = out.controls[h];
	app.sheetValid = out.sheetValid; // (1.29)
	if (out.sheetValid) {
		const float yaw = atan2f(-out.sheetRight.z, out.sheetRight.x);
		const Quat turn = quatYaw(yaw);
		app.sheetC = out.sheetCenter;
		app.sheetRot = multiply(turn, lolvr::quatAxisAngle({1, 0, 0}, atan2f(dot(out.sheetUp, rotate(turn, {0, 0, 1})), out.sheetUp.y)));
		app.sheetW = 2.0f * out.sheetHalfH / lolvr::kSplitViewHeight;
	}
	app.giftHeld = out.giftValid;
	app.giftC = out.giftCenter;
	app.giftR = out.giftRight;
	app.giftU = out.giftUp;
	app.giftHW = out.giftHalfW;
	app.giftHH = out.giftHalfH;
	if (out.snapped) // (1.26 : le sac ou le livre, contre la colonne ou libre)
		pulse(app, hand, 0.45f, 0.03f);
	if (out.grabbed)
		pulse(app, hand, 0.45f, 0.03f);
	if (out.released)
		pulse(app, hand, 0.25f, 0.02f);
	if (out.clicked && !out.keyPressed) // (une touche du clavier : voir input.cpp)
		pulse(app, hand, 0.35f, 0.02f);
	else if (out.keyTick)
		pulse(app, hand, 0.12f, 0.012f); // (0.91 : un tic, à peine, d'une touche du clavier à l'autre)
	app.hitValid = out.hitValid;
	app.hitPoint = out.hit;
	app.hitRight = out.hitRight;
	app.hitUp = out.hitUp;
	app.hitRadius = out.hitRadius;
	app.pointerLong = out.pointerLong;
}

} // namespace lolvrapp

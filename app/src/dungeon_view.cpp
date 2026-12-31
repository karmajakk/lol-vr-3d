// lol-vr-3d — dungeon_view.cpp (voir app.h)
#include "app.h"

namespace lolvrapp {

// (1.30.1) Sur la case d'un lieu, la direction où le jeu en montre l'image : ses quatre murs sont pareils, rien d'autre ne le dit.
// Relevé au banc d'essai (dirs : « lieu »). Ailleurs, elle s'apprend en y passant (placeFaceDir).
static int placeFacing(int level, int block) {
	static const struct {
		int level, block, dir;
	} known[] = {{2, 328, 2}, {3, 526, 0}, {3, 688, 1}, {3, 712, 2}, {3, 804, 0}}; // (la marina ; l'auberge ; les autres lieux du niveau 3)
	for (const auto &k : known)
		if (k.level == level && k.block == block)
			return k.dir;
	return -1;
}

// (1.33) … le relevé d'abord : en tournant le dos au lieu, le jeu dit encore un quart de seconde qu'il en montre l'image,
// et c'est la direction d'à côté qui s'apprenait : sa scène y paraissait (l'auberge, la hutte de Buck).
static int facingOf(const App &app, int level, int block) {
	const int known = placeFacing(level, block);
	return known >= 0 ? known : app.placeFaceLevel == level && app.placeFaceBlock == block ? app.placeFaceDir : -1;
}

// Les régions à ciel ouvert : pas de plafond, le ciel.
bool isOutdoorTileset(const char *t) {
	return !strcmp(t, "FOREST1") || !strcmp(t, "SWAMP") || !strcmp(t, "YVEL1");
}

// Le donjon en 3D : suit le niveau publié par le moteur, reconstruit les murs quand ils changent
// (portes) et fait glisser le groupe d'une case à l'autre.
int findFlight(App &app, int id) {
	for (int i = 0; i < 8; i++)
		if (app.flights[i].id == id && app.clock - app.flights[i].last < 1.0f)
			return i;
	return -1;
}

// Le vol d'un objet : la position où le jeu vient de le mettre devient la nouvelle cible ; on part
// de là où on le montre, et on y arrive au rythme des pas du jeu.
int flightFor(App &app, int id, float x, float z) {
	const float now = app.clock;
	int slot = -1, freeSlot = -1;
	for (int i = 0; i < 8; i++) {
		App::Flight &f = app.flights[i];
		if (f.id == id && now - f.last < 1.0f)
			slot = i;
		else if (freeSlot < 0 && (f.id < 0 || now - f.last >= 1.0f))
			freeSlot = i;
	}
	if (slot < 0) {
		if (freeSlot < 0)
			return -1;
		App::Flight &f = app.flights[freeSlot];
		f.id = id;
		f.fx = f.tx = x;
		f.fz = f.tz = z;
		f.t0 = f.last = now;
		f.interval = 0.1f;
		return freeSlot;
	}
	App::Flight &f = app.flights[slot];
	if (x != f.tx || z != f.tz) {
		const float k = f.interval > 0.0f ? (now - f.t0) / f.interval : 1.0f;
		const float c = k < 1.0f ? k : 1.0f;
		f.fx = f.fx + (f.tx - f.fx) * c;
		f.fz = f.fz + (f.tz - f.fz) * c;
		const float gap = now - f.t0;
		f.interval = 0.5f * f.interval + 0.5f * (gap < 0.03f ? 0.03f : gap > 0.3f ? 0.3f : gap);
		f.tx = x;
		f.tz = z;
		f.t0 = now;
	}
	f.last = now;
	return slot;
}

// Pose les objets en vol à leur position du moment, entre deux pas du jeu.
void placeFlights(App &app) {
	for (size_t i = 0; i < app.spriteList.size() && i < 32; i++) {
		const int fl = app.flightOf[i];
		if (fl < 0)
			continue;
		const App::Flight &f = app.flights[fl];
		const float k = f.interval > 0.0f ? (app.clock - f.t0) / f.interval : 1.0f;
		const float c = k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
		app.spriteList[i].x = f.fx + (f.tx - f.fx) * c;
		app.spriteList[i].z = f.fz + (f.tz - f.fz) * c;
	}
	{
		static const int rdx[4] = {0, 1, 0, -1}, rdz[4] = {-1, 0, 1, 0};
		const int d = app.level.direction & 3;
		app.dungeon.setPartyRight((float)-rdz[d], (float)rdx[d]);
	}
	app.dungeon.setSprites(app.spriteList);
}

// Le son 3D (le confort, mode immersif) : le cœur mélange à part les bruitages venus d'une case, et
// OpenAL les rend autour du joueur. Coupé ailleurs (vue classique, réalité mixte, avant la partie) : le
// son du jeu reste tel quel.
void updateSpatialGate(App &app) {
	const bool want = app.comfort.spatialAudio && app.dungeonMode && app.gameStarted && app.dungeonVisible;
	if (want != app.spatialOn) {
		const bool ok = lolvr::Spatial::get().setEnabled(want, app.audioRate);
		CoreHost::get().setSpatial(want && ok);
		app.spatialOn = want;
		LOGI("son 3D : %s", want ? (ok ? "actif" : "indisponible (OpenAL)") : "coupé");
	}
}

// Où est chaque bruitage : le centre de sa case, à mi-hauteur, dans le monde ; étouffé si un mur plein
// se trouve entre lui et le groupe.
void updateSpatialSources(App &app, const lolvr::LevelSnapshot &l, const lolvr::DungeonGfx &g) {
	if (!app.spatialOn)
		return;
	int blocks[lolvr::kSpatialSlots];
	CoreHost::get().spatialSlots(blocks);
	const Mat4 model = lolvr::dungeonModel(app.roomPos, app.dunYaw, app.partyX, app.partyZ, app.partyYaw);
	for (int sIdx = 0; sIdx < lolvr::kSpatialSlots; sIdx++) {
		const int b = blocks[sIdx];
		if (b < 0 || (b >> 10) != l.level) {
			lolvr::Spatial::get().setSource(sIdx, false, {0, 0, 0}, 0.0f);
			continue;
		}
		const int block = b & 1023;
		float bx, bz;
		lolvr::blockCenter(block, bx, bz);
		const Vec3 world = transformPoint(model, {bx, 1.2f, bz});
		// (le long du trait de la case du groupe à celle du bruit, tous les quarts de case)
		float occ = 0.0f;
		const float dx = bx - app.partyX, dz = bz - app.partyZ;
		const int steps = (int)(sqrtf(dx * dx + dz * dz) / (lolvr::kBlockSize * 0.25f));
		for (int k = 1; k < steps && occ < 1.0f; k++) {
			const float t = (float)k / (float)steps;
			const int cx = (int)floorf((app.partyX + dx * t) / lolvr::kBlockSize), cz = (int)floorf((app.partyZ + dz * t) / lolvr::kBlockSize);
			if (cx < 0 || cx > 31 || cz < 0 || cz > 31)
				continue;
			const int cb = cz * 32 + cx;
			if (cb != block && cb != (int)l.block && lolvr::isSolidBlock(l.walls, cb, g))
				occ = 1.0f;
		}
		lolvr::Spatial::get().setSource(sIdx, true, world, occ);
	}
}

// (1.34.3) Hors du mode immersif, rien ne reste de ce qui guidait le groupe devant un lieu, une porte ou un mur. Passé en
// classique devant l'auberge, « face à un lieu » restait vrai pour toujours : à chaque case, le pas automatique qui y mène
// repartait, et le groupe marchait jusqu'au premier mur.
static void leaveDungeon(App &app) {
	app.facePlace = app.previewOn = app.previewEntered = app.atHold = app.holdAway = app.holdPlaceShown = app.holdScene = false;
	app.placeAutoEnter = app.placeHail = app.placeClickPending = app.placeStickWait = app.menuOverPlace = false;
	app.placeStepKey = -1;
	app.placeFacedAt = -1.0;
	app.placeExitAt = -10.0;
	app.holdFromBlock = -1;
	app.alignTurn = 0;
	app.pendingFace = -1;
	app.returnAt = 0.0;
	app.moveAbs = -1;
	app.exitStep = app.exitStepPortal = app.exitStepDark = false;
	app.turnFade = app.turnTarget = 0.0f;
	app.liveWall = app.doorHold = false;
}

void updateDungeon(App &app, float dt) {
	app.clock += dt;
	app.dungeonVisible = false;
	if (!app.coreStarted || !app.gameStarted)
		return;
	// Le niveau et le curseur du jeu, dans toutes les vues : en vue classique aussi, l'appli dessine
	// le curseur elle-même (l'objet tenu), il doit suivre celui du jeu.
	lolvr::LevelSnapshot &l = app.level;
	const bool gotLevel = CoreHost::get().levelSnapshot(l);
	// Un sort de plus (le jeu l'écrit sur le parchemin, avec son animation ; le premier fait apparaître
	// le parchemin) : le livre de sorts s'ouvre. Pas au chargement d'une partie (le niveau change).
	if (gotLevel && l.level > 0) {
		if (app.spellsSeen >= 0 && l.spellCount > app.spellsSeen && l.level == app.spellsLevel && app.ui.spellsCollapsed()) {
			app.ui.setSpellsCollapsed(false);
			app.settingsDirty = true;
		}
		app.spellsSeen = l.spellCount;
		app.spellsLevel = l.level;
	}
	if (gotLevel) {
		// (la palette à l'écran : un fondu du jeu la change à chaque image)
		uint32_t h = 2166136261u;
		for (int i = 0; i < 768; i++)
			h = (h ^ l.screenPalette[i]) * 16777619u;
		if (h != app.palHash) {
			app.palHash = h;
			app.palChangedAt = nowSeconds();
		}
	}
	if (gotLevel && l.level > 0) {
		if (app.levelSeen > 0 && app.levelSeen != l.level)
			app.cineFreezeUntil = app.clock + 0.6;
		app.levelSeen = l.level;
	}
	if (!app.dungeonOk || !app.dungeonMode) {
		leaveDungeon(app);
		return;
	}
	if (!gotLevel || l.level <= 0 || l.vmp.empty())
		return;
	// Une porte qui vient de s'ouvrir (la herse du château de Richard) : le jeu montre encore un instant
	// la porte ouverte avant de passer à l'autre région. La porte en 3D garde la vue du jeu jusque-là,
	// au lieu de revenir une fraction de seconde au mur de la porte fermée.
	if (app.doorAnim && app.doorLive) {
		app.doorHoldUntil = app.clock + (app.doorIsExit ? 2.5 : 0.8);
		app.doorHoldBlock = l.block;
		app.doorHoldDir = l.direction & 3;
		app.doorHoldLevel = l.level;
	}
	app.doorHold = !app.doorAnim && app.clock < app.doorHoldUntil && l.block == app.doorHoldBlock &&
	               (l.direction & 3) == app.doorHoldDir && l.level == app.doorHoldLevel;
	if (!app.doorAnim && app.clock < app.doorHoldUntil && l.level != app.doorHoldLevel) {
		// (passée par la porte, vers l'autre région : noir tout de suite, sans revoir l'ancien niveau)
		app.lightLevel = 0.0f;
		app.doorHoldUntil = 0.0;
	}
	lolvr::DungeonGfx g;
	g.vmpMap = l.vmpMap;
	g.wallFlags = l.wallFlags;
	g.vmp = l.vmp.data();
	g.vmpLen = (int)l.vmp.size();
	g.vcn = l.vcn.data();
	g.vcnShift = l.vcnShift.data();
	g.vcnCount = (int)(l.vcn.size() / 32);
	g.colTable = l.colTable;
	g.palette = l.palette;
	if (l.wallCaptureSerial == l.gfxSerial && l.wallSlots > 0) {
		g.wallSlot = l.wallSlot;
		g.wallPixels = l.wallPixels.data();
		g.wallAlpha = l.wallAlpha.data();
		g.wallSlots = l.wallSlots;
		g.screenPalette = l.screenPalette;
		if (!l.doorPixels.empty() && !l.doorAlpha.empty()) {
			g.doorPixels = l.doorPixels.data();
			g.doorAlpha = l.doorAlpha.data();
			g.doorRaise = l.doorRaise;
		}
	}
	g.outdoor = isOutdoorTileset(app.tileset);
	g.stairs = l.stairs.data();
	g.stairsCount = (int)l.stairs.size();
	g.lower = l.lower.data();
	g.lowerCount = (int)l.lower.size();
	g.stairsMain = lolvr::stairsMainBlock(g.stairs, g.stairsCount, (int)l.block);
	g.ceilingStyle = lolvr::ceilingStyleOf(app.tileset);
	g.stoneCeiling = !strncmp(app.tileset, "MINE", 4);
	g.floorWholeBlock = !strncmp(app.tileset, "TOWER", 5);
	g.stairsGrand = !strncmp(app.tileset, "TOWER", 5);
	g.floorAsCeiling = !strncmp(app.tileset, "CAVE", 4);
	g.floorNearPale = !strncmp(app.tileset, "MANOR", 5);
	// Un nouveau décor (sortie du château, arrivée devant le garde) : les murs tels que le jeu les
	// dessine arrivent un instant après ses graphismes. On attend ces dessins, la pièce dans le noir,
	// plutôt que de montrer une fraction de seconde le décor tiré des seuls graphismes, puis l'autre.
	// (le même niveau rechargé — retour d'une boutique, d'un lieu — : l'ancien décor est le bon, on le
	// garde allumé ; seul un vrai changement de région attend dans le noir)
	const bool sameScene = l.level == app.builtLevelNo && !strcmp(app.tileset, app.builtTileset);
	if (l.gfxSerial != app.builtGfx && l.wallCaptureSerial != l.gfxSerial && !sameScene) {
		if (app.gfxWaitSerial != l.gfxSerial) {
			app.gfxWaitSerial = l.gfxSerial;
			app.gfxWaitSince = app.clock;
		}
		if (app.clock - app.gfxWaitSince < 1.0) {
			app.dungeonLight = 0.0f;
			app.levelFadeIn = 0.0f;
			app.gfxWaitAt = app.clock;
			app.dungeonVisible = app.dungeon.hasContent(); // (l'ancien décor, éteint)
			return;
		}
	}
	const bool gfxChanged = l.gfxSerial != app.builtGfx || l.wallCaptureSerial != app.builtCapture;
	if (gfxChanged && app.shownLevel != 0 && !sameScene)
		app.levelFadeIn = 0.0f; // (le nouveau décor apparaît en fondu)
	// (1.3) Un paysage au loin devant le groupe (la Tour blanche au bout de la forêt) : la vue du jeu, là où
	// est la face de la case devant, devient son image — exactement ce que le jeu montre de là.
	if (app.landLevel != (int)l.level) {
		for (auto &v : app.landRgb)
			v.clear();
		app.landLevel = (int)l.level;
	}
	if (app.frameIsDungeon && !l.sceneBusy && !l.scenePicture && l.cursorW > 0 && !l.itemInHand && app.frame.width >= 320 && app.frame.height >= 200 &&
	    app.frame.rgba.size() >= (size_t)app.frame.width * app.frame.height * 4 && !gfxChanged) {
		const int d = l.direction & 3, ahead = ((int)l.block + (d == 0 ? -32 : d == 1 ? 1 : d == 2 ? 32 : -1)) & 1023;
		for (int k = 0; k < 4; k++) {
			const uint8_t t = l.walls[ahead * 4 + k];
			if (!t || !app.dunTex.sceneryNear[t] || !app.landRgb[t].empty())
				continue;
			std::vector<uint8_t> &v = app.landRgb[t];
			v.resize((size_t)176 * 120 * 3);
			const int fw = app.frame.width, fh = app.frame.height;
			for (int y = 0; y < 120; y++)
				for (int x = 0; x < 176; x++)
					memcpy(&v[((size_t)y * 176 + x) * 3], app.frame.rgba.data() + ((size_t)(y * fh / 200) * fw + (size_t)((112 + x) * fw / 320)) * 4, 3);
			app.landSerial++;
		}
	}
	// Une image de lieu de plus (le jeu vient de la montrer) : seulement les textures et le maillage.
	bool texChanged = gfxChanged || l.placeSerial != app.builtPlaces || app.landSerial != app.builtLand;
	if (texChanged) {
		app.builtCapture = l.wallCaptureSerial;
		app.builtPlaces = l.placeSerial;
		lolvr::decodeDungeonTextures(g, app.dunTex);
		for (size_t i = 0; i < l.placeTypes.size() && (i + 1) * 176 * 120 * 3 <= l.placeRgb.size(); i++)
			lolvr::applyPlacePicture(app.dunTex, l.placeTypes[i], &l.placeRgb[i * 176 * 120 * 3], i < l.placeFlat.size() && l.placeFlat[i]);
		app.builtLand = app.landSerial;
		for (int t = 1; t < 256; t++)
			if (!app.landRgb[t].empty())
				lolvr::applyLandscapeView(app.dunTex, t, app.landRgb[t].data());
		// Les mêmes textures qu'avant (le niveau rechargé à la sortie d'une boutique) : rien à
		// renvoyer à la carte graphique ni à refaire — c'était l'à-coup du retour.
		uint64_t h = 1469598103934665603ull ^ (uint64_t)app.dunTex.layers;
		for (size_t i = 0; i < app.dunTex.rgba.size(); i += 7)
			h = (h ^ app.dunTex.rgba[i]) * 1099511628211ull;
		for (int i = 0; i < 256; i++)
			h = (h ^ (uint64_t)(app.dunTex.typeLayer[i] + 1)) * 1099511628211ull;
		if (h == app.builtTexHash && app.builtLevelNo == l.level) {
			texChanged = false;
		} else {
			app.builtTexHash = h;
			app.dungeon.setTextures(app.dunTex);
			LOGI("donjon 3D : niveau %d, %d textures, %d lieux", l.level, app.dunTex.layers, (int)l.placeTypes.size());
		}
		app.builtGfx = l.gfxSerial;
		app.builtLevelNo = l.level;
		memcpy(app.builtTileset, app.tileset, sizeof(app.builtTileset));
	}
	const int stairsSide = lolvr::stairsSideBlock(l.walls, app.dunTex, (int)l.block); // (0.99)
	if (texChanged || l.wallsSerial != app.builtWalls || (l.direction & 3) != app.builtDir || app.openBlock != app.builtOpen || stairsSide != app.builtStairsSide || g.stairsMain != app.builtStairsMain || l.stairsSerial != app.builtStairs) {
		app.builtStairsMain = g.stairsMain;
		app.builtStairs = l.stairsSerial;
		app.builtDir = l.direction & 3;
		app.builtStairsSide = stairsSide;
		app.builtOpen = app.openBlock;
		std::vector<lolvr::DungeonVertex> verts;
		// Le bloc d'entrée où se tient le groupe : sans ses murs, comme le jeu le dessine de l'intérieur.
		uint8_t walls[4096];
		memcpy(walls, l.walls, sizeof(walls));
		if (app.openBlock >= 0 && app.openBlock < 1024)
			memset(walls + app.openBlock * 4, 0, 4);
		lolvr::buildDungeonMesh(walls, g, app.dunTex, verts, app.builtDir, app.builtStairsSide);
		app.dungeon.setMesh(verts);
		app.builtWalls = l.wallsSerial;
	}
	// Monstres et objets proches : des images tournées vers le joueur.
	if (l.spriteSerial != app.builtSprites || l.wallsSerial != app.spriteWalls) {
		app.builtSprites = l.spriteSerial;
		app.spriteWalls = l.wallsSerial;
		static std::vector<uint8_t> rgba((size_t)lolvr::kSpriteTexW * lolvr::kSpriteTexH * 4);
		std::vector<lolvr::DungeonSprite> list;
		const size_t one = (size_t)lolvr::kSpriteW * lolvr::kSpriteH;
		// (un autre niveau : ses monstres reprennent les mêmes numéros ; l'image d'un personnage du
		// château pouvait réapparaître un instant devant la grotte)
		if (l.level != app.spriteLevel) {
			app.spriteLevel = l.level;
			for (int i = 0; i < 32; i++) {
				app.spriteVersion[i] = 0xFFFFFFFFu;
				app.spriteId[i] = -1;
			}
		}
		for (size_t i = 0; i < l.sprites.size() && i < (size_t)lolvr::kMaxSprites; i++) {
			const lolvr::LevelSprite &s = l.sprites[i];
			if ((i + 1) * one > l.spritePixels.size())
				break;
			if (app.spriteVersion[i] != s.version || app.spriteId[i] != s.id) {
				lolvr::spriteToRgba(&l.spritePixels[i * one], &l.spriteAlpha[i * one], l.screenPalette, rgba.data());
				if ((s.id & 0xFC00) == (0x4000 | (3 << 10))) // (0.99 : le sang)
					lolvr::tintBloodSprite(rgba.data());
				app.dungeon.setSpriteImage((int)i, rgba.data());
				app.spriteVersion[i] = s.version;
				app.spriteId[i] = s.id;
			}
			lolvr::DungeonSprite d;
			d.x = (float)s.x / 256.0f * lolvr::kBlockSize;
			d.z = (float)s.y / 256.0f * lolvr::kBlockSize;
			d.ceiling = s.ceiling;
			d.layer = (int)i;
			d.u0 = (float)s.x0 / lolvr::kSpriteTexW;
			d.u1 = (float)s.x1 / lolvr::kSpriteTexW;
			d.v0 = (float)s.y0 / lolvr::kSpriteTexH;
			d.v1 = (float)s.y1 / lolvr::kSpriteTexH;
			d.width = (float)(s.x1 - s.x0) * lolvr::kSpritePixel;
			d.height = (float)(s.y1 - s.y0) * lolvr::kSpritePixel * 1.2f;
			d.offset = ((float)(s.x0 + s.x1) * 0.5f - 88.0f) * lolvr::kSpritePixel;
			d.faceParty = false; // (à plat dans la vue du groupe : de côté selon où l'on regarde ; ils restent tournés vers nous)
			// Un effet de la case (un téléporteur des mines, numéro 0x4000 | type << 10 | case) : flotte au
			// milieu de la case, à hauteur des yeux, comme le jeu le dessine
			if (s.kind == 0 && (s.id & 0xC000) == 0x4000)
				d.base = fmaxf(0.0f, lolvr::kWallHeight * 0.5f - d.height * 0.5f);
			// (0.99) La bave bleue (type 2) et le sang d'un monstre tué (type 3) : à plat sur le sol, au milieu
			// de la case. Le jeu les dessine déjà vus en perspective (larges et bas) : on les étire en profondeur.
			if (s.kind == 0 && (s.id & 0xC000) == 0x4000 && ((s.id >> 10) & 3) >= 2) {
				d.floor = true;
				d.base = 0.0f;
				d.depth = fminf(d.width * 0.8f, lolvr::kBlockSize * 0.9f);
				d.width = fminf(d.width, lolvr::kBlockSize * 0.9f);
				d.offset = 0.0f;
			}
			// (0.89 : le relief pour les monstres et les personnages — les gardes en sont —, pas pour les objets
			// ni les effets d'une case ; il n'était demandé qu'aux images « à plat dans la vue du groupe »,
			// qu'aucune n'est plus depuis la 0.64 : aucun effet)
			d.relief = s.kind == 0 && (s.id & 0xC000) != 0x4000;
			// Un objet rangé dans un mur (niche, cachette) : le jeu ne le montre que si ce côté du mur
			// laisse voir les objets (drapeau 0x80), comme vu depuis la case voisine. On le pose alors
			// contre le mur, là où il apparaît dans le jeu ; sinon il reste caché.
			const int ob = ((s.y >> 8) & 31) * 32 + ((s.x >> 8) & 31);
			bool inFlight = false;
			for (const auto &fo : l.flights)
				inFlight = inFlight || (fo.item && fo.item == s.id);
			if (s.kind == 1 && !inFlight && lolvr::isSolidBlock(l.walls, ob, g)) {
				static const int sdx[4] = {0, 1, 0, -1}, sdz[4] = {-1, 0, 1, 0};
				int best = -1;
				float bestD = 1e9f;
				for (int k = 0; k < 4; k++) {
					int nx = (ob & 31) + sdx[k], nz = (ob >> 5) + sdz[k];
					if (nx < 0 || nx > 31 || nz < 0 || nz > 31 || lolvr::isSolidBlock(l.walls, nz * 32 + nx, g))
						continue;
					if (!(l.wallFlags[l.walls[ob * 4 + k]] & 0x80))
						continue;
					float cx, cz;
					lolvr::blockCenter(nz * 32 + nx, cx, cz);
					float dd = (cx - app.partyX) * (cx - app.partyX) + (cz - app.partyZ) * (cz - app.partyZ);
					if (dd < bestD) {
						bestD = dd;
						best = k;
					}
				}
				if (best < 0)
					continue;
				const float S = lolvr::kBlockSize, eyeY = lolvr::kWallHeight * 0.5f;
				float vx, vz;
				lolvr::blockCenter(ob + sdz[best] * 32 + sdx[best], vx, vz);
				// Distances au mur et à l'objet, le long de la normale du mur.
				float nx = (float)sdx[best], nz = (float)sdz[best];
				float faceD = S * 0.5f;
				float itemD = (vx - d.x) * nx + (vz - d.z) * nz;
				if (itemD < faceD + 0.01f)
					itemD = faceD + 0.01f;
				// Le point du mur où l'œil, au centre de la case voisine, voit le pied de l'objet ; un
				// peu en avant du mur.
				float r = faceD / itemD;
				d.x = vx + (d.x - vx) * r + nx * 0.012f;
				d.z = vz + (d.z - vz) * r + nz * 0.012f;
				d.base = eyeY * (1.0f - r);
				// Posé en hauteur dans le mur (une alcôve) : le jeu le dessine plus haut, de 6 pixels par
				// cran (pixels du mur vu de face : sa hauteur fait 96 pixels).
				if (s.flying > 1) {
					const float rows = (float)(s.flying - 1) * 6.0f - 13.0f + 5.0f; // (+5 : au fond de l'alcôve, pas sur son bord)
					d.base += (rows > 0.0f ? rows : 0.0f) * lolvr::kWallHeight / 96.0f * r;
				}
				d.width *= r;
				d.height *= r;
				d.offset *= r;
				d.ceiling = false;
				// (0.92 : à plat contre le mur, comme vu de face, et non tourné vers l'œil — de côté, le
				// parchemin de l'alcôve des mines dépassait de l'alcôve)
				d.fixed = true;
				d.fx = nz;
				d.fz = -nx;
			}
			// (1.16.3) Des objets empilés au même endroit (l'alcôve du manoir de Roland) : tous à la même profondeur, ils
			// clignotaient l'un dans l'autre. Le premier est dessus, comme dans le jeu : 3 mm devant le suivant.
			if (s.kind == 1 && !inFlight) {
				int under = 0;
				for (size_t j = i + 1; j < l.sprites.size() && j < (size_t)lolvr::kMaxSprites; j++)
					under += l.sprites[j].kind == 1 && l.sprites[j].x == s.x && l.sprites[j].y == s.y && l.sprites[j].flying == s.flying ? 1 : 0;
				float tx = d.fixed ? -d.fz : app.partyX - d.x, tz = d.fixed ? d.fx : app.partyZ - d.z;
				const float tl = sqrtf(tx * tx + tz * tz);
				if (under > 0 && tl > 0.001f) {
					d.x += tx / tl * 0.003f * (float)under;
					d.z += tz / tl * 0.003f * (float)under;
				}
			}
			int fl = -1;
			if (s.kind == 1 && s.flying && inFlight) {
				// En vol : à la hauteur où le jeu le dessine (un peu sous les yeux, comme lancé de la main),
				// et sa position glisse d'un pas du jeu au suivant.
				const float base = (float)(s.flying - 1) * 4.5f * lolvr::kSpritePixel;
				d.base = base < lolvr::kWallHeight * 0.6f ? base : lolvr::kWallHeight * 0.6f;
				d.ceiling = false;
				// La position vient des pas du vol (exportés à chaque pas) ; la capture, plus lente,
				// ne sert qu'à la première image.
				fl = findFlight(app, s.id);
				if (fl < 0)
					fl = flightFor(app, s.id, d.x, d.z);
			}
			app.flightOf[list.size()] = fl;
			list.push_back(d);
		}
		app.spriteList = list;
		placeFlights(app);
	}
	if (l.flightSerial != app.seenFlights) {
		app.seenFlights = l.flightSerial;
		for (const auto &fo : l.flights)
			if (fo.item)
				flightFor(app, fo.item, (float)fo.x / 256.0f * lolvr::kBlockSize, (float)fo.y / 256.0f * lolvr::kBlockSize);
	}
	{
		for (size_t i = 0; i < app.spriteList.size() && i < 32; i++)
			if (app.flightOf[i] >= 0) {
				placeFlights(app);
				break;
			}
	}
	// Le groupe glisse vers sa case (quelques dixièmes de seconde). Les virages ne glissent pas (cela
	// donne mal au cœur) : un bref fondu au noir, et la pièce a pivoté. Quand le groupe se tourne de
	// lui-même vers l'endroit que le joueur regarde, rien ne bouge. Un changement de niveau ou une
	// téléportation pose le groupe directement.
	if (!app.dunYawSet) {
		app.dunYaw = app.anchorYaw;
		app.dunYawSet = true;
	}
	// Un sort : ses effets (boule de feu, éclair, brume...) tels que le jeu les dessine sur sa vue,
	// posés devant le groupe dans le donjon.
	if (l.spellBusy && l.spellPixels.size() == (size_t)lolvr::kEffectW * lolvr::kEffectH) {
		const int fxMode = l.spellKind < 0 ? lolvr::Dungeon::kEffectPerson : l.spellKind == 6 ? lolvr::Dungeon::kEffectRaised : lolvr::Dungeon::kEffectSpell;
		if (l.spellSerial != app.builtSpell || !app.effectShown) {
			app.builtSpell = l.spellSerial;
			static std::vector<uint8_t> fx((size_t)lolvr::kEffectW * lolvr::kEffectH * 4);
			lolvr::effectToRgba(l.spellPixels.data(), l.spellAlpha.data(), l.screenPalette, fx.data());
			float bx, bz;
			lolvr::blockCenter(app.visBlock >= 0 ? app.visBlock : l.block, bx, bz);
			app.dungeon.setEffect(fx.data(), bx, bz, l.direction, fxMode);
			app.effectShown = true;
		}
	} else if (app.effectShown) {
		app.dungeon.setEffect(nullptr, 0, 0, 0);
		app.effectShown = false;
	}
	// Porte d'une boutique, entrée d'une autre région : le jeu fait entrer le groupe dans un bloc
	// plein. La vue reste devant, face à l'image ; le jeu montre la scène ou change de région.
	// (un décor entier au fond d'un bloc plein qu'on ne traverse pas — le gouffre d'Yvel Wood, la sortie
	// d'une grotte — : le jeu y fait entrer le groupe avant sa scène ou l'autre région ; la vue reste
	// devant, au lieu d'entrer dans le décor)
	updateSpatialSources(app, l, g);
	app.dungeon.setRelief(false); // (0.90 : le relief des monstres retiré — trop peu visible pour valoir la peine)
	bool sceneryBlock = lolvr::isSolidBlock(l.walls, l.block, g);
	for (int k = 0; k < 4 && sceneryBlock; k++) {
		const uint8_t t = l.walls[(l.block & 1023) * 4 + k];
		// (un paysage au loin, drapeaux 0x84 — le gouffre d'Yvel Wood — : sans attendre que son image soit
		// relevée ; avant, le premier pas entrait dans le décor, puis la vue en ressortait)
		sceneryBlock = t == l.walls[(l.block & 1023) * 4] && app.dunTex.kind[t] == lolvr::kWallObject &&
		               (app.dunTex.scenery[t] || (g.wallFlags[t] & 0x84) == 0x84);
	}
	const bool hold = lolvr::isHoldBlock(l.walls, l.block, g) || sceneryBlock;
	// (1.16.1) Entré dans un lieu à reculons ou de côté (l'auberge dans le dos), ou tourné ailleurs une fois dedans : le
	// jeu y montre la forêt, pas le lieu. Ni fenêtre ni noir ; la vue y va comme sur une case ordinaire. La fenêtre
	// s'ouvrait 3 secondes, quelle que soit la direction.
	if (!hold) {
		app.holdAway = false;
	} else if (!app.atHold) {
		static const int step[4] = {-32, 1, 32, -1};
		const int moved = app.holdFromBlock >= 0 && app.shownLevel == l.level ? ((int)l.block - app.holdFromBlock) & 1023 : 0;
		app.holdAway = false;
		for (int k = 0; k < 4; k++)
			if (moved == (step[k] & 1023) && k != (l.direction & 3))
				app.holdAway = true;
		// (1.30.2) Arrivé tout droit, mais sans faire face au lieu (le long de l'auberge) : sa scène paraissait trois secondes.
		const int faces = facingOf(app, l.level, (int)l.block);
		if (faces >= 0 && l.viewPlace < 0 && !l.sceneBusy)
			app.holdAway = faces != (l.direction & 3);
		// (1.34.1) Une partie chargée là où rien ne se montre (sauvée pendant une scène) : ni lieu ni scène, pas huit secondes de noir.
		else if ((app.holdFromBlock < 0 || app.shownLevel != l.level || gfxChanged) && l.viewPlace < 0 && !l.sceneBusy && !l.scenePicture)
			app.holdAway = true;
		app.holdDir = l.direction & 3;
	} else if (app.holdAway && l.viewPlace < 0 && !l.sceneBusy &&
	           facingOf(app, l.level, (int)l.block) == (l.direction & 3)) {
		// (1.30.1 : ce cas d'abord, et sans l'avoir déjà vu de face : arrivé de côté, ou une partie chargée dessus, la forêt
		// paraissait encore un instant)
		// (1.27.1) … sans attendre qu'il l'ait redessinée : une demi-seconde à l'auberge, où l'on voyait le mur de forêt.
		app.holdAway = false;
		app.holdDir = l.direction & 3;
		app.placeBack = true;
	} else if ((l.direction & 3) != app.holdDir && !l.sceneBusy && l.viewPlace < 0) {
		app.holdAway = true;
	} else if (app.holdAway && l.viewPlace >= 0) {
		// (1.25.3) Retourné vers le lieu sans changer de case (l'auberge, une fois sorti) : le jeu en montre de nouveau
		// l'image, et la vue 3D gardait la forêt.
		for (int k = 0; k < 4; k++)
			if ((int)l.walls[(l.block & 1023) * 4 + k] == l.viewPlace)
				app.holdAway = false;
		if (!app.holdAway) {
			app.holdDir = l.direction & 3;
			app.cinema = 1.0f; // (d'un coup, comme en y entrant)
			app.cinemaSeenAt = nowSeconds();
			app.placeSnapAt = nowSeconds();
		}
	}
	// Un pas dans un grand décor (le gouffre) : le mode cinéma tout de suite (le noir), sa scène suit.
	if (sceneryBlock && !app.holdAway && !app.atScenery && app.holdFromBlock >= 0 && app.holdFromBlock != (int)l.block && !l.sceneBusy && !l.scenePicture &&
	    !gfxChanged && app.shownLevel == l.level)
		app.sceneryEnterAt = nowSeconds();
	app.atScenery = sceneryBlock;
	{
		// L'image du lieu de ce bloc, si le jeu l'a déjà montrée (sur le mur, en s'en approchant).
		int pic = -1;
		if (hold)
			for (int k = 0; k < 4 && pic < 0; k++) {
				const uint8_t t = l.walls[(l.block & 1023) * 4 + k];
				if (t && app.dunTex.place[t])
					for (size_t i = 0; i < l.placeTypes.size(); i++)
						if (l.placeTypes[i] == (int)t && (i + 1) * 176 * 120 * 3 <= l.placeRgb.size())
							pic = (int)i;
			}
		// (la vue du jeu montre-t-elle ce lieu ? sa porte où l'on clique, la hutte de Buck : oui ; un
		// personnage qui parle devant le donjon à la sortie d'un lieu, Timothy : non, c'est la forêt)
		// (0.88 : dit par le moteur — la vue montre exactement les pixels de l'image de ce lieu —, et non
		// plus deviné en comparant l'image du jeu à celle du lieu)
		app.holdPlaceShown = pic >= 0 && (size_t)pic < l.placeTypes.size() && l.viewPlace == l.placeTypes[pic];
		// (1.33 : et la direction d'où il a paru, pas celle où l'on se tourne ensuite)
		const bool placeNew = app.holdPlaceShown && !app.placeWasShown;
		app.placeWasShown = app.holdPlaceShown;
		if (hold && placeNew && !app.holdAway) {
			app.placeFaceLevel = l.level;
			app.placeFaceBlock = l.block;
			app.placeFaceDir = l.direction & 3;
		}
		if (app.placeBack && hold && pic >= 0) {
			app.previewOn = app.previewEntered = true;
			app.previewPic = pic;
			app.previewSince = app.clock;
			app.cinema = 1.0f;
			app.cinemaSeenAt = nowSeconds();
			app.placeSnapAt = nowSeconds();
		}
		app.placeBack = false;
		// Un pas qui y entre, en marchant (pas la sortie d'une scène : le groupe sort de l'auberge et se
		// retrouve sur ce bloc, tourné vers la forêt) : l'image du lieu en mode cinéma, tout de suite.
		if (hold && !app.holdAway && !app.atHold && pic >= 0 && !gfxChanged && app.shownLevel == l.level && app.holdFromBlock >= 0 &&
		    app.holdFromBlock != (int)l.block && app.clock - app.lastSceneSeen > 0.6 && !l.sceneBusy && !l.scenePicture) {
			app.previewOn = true;
			app.previewEntered = true;
			app.previewPic = pic;
			app.previewSince = app.clock;
			// (1.4) Et on y entre : dès que le jeu montre le lieu, un pas de plus (il n'y a plus l'étape où
			// l'on attendait devant sa porte avant de cliquer)
			// (1.9.3 : pas quand c'est un clic sur son image qui y mène : le jeu décide, sur la porte il entre,
			// ailleurs il répond. Avant, on entrait où que l'on ait cliqué.)
			// (1.10.1 : ni quand on y marche. Le jeu dit sa réplique devant le lieu — le manoir —, et on entre
			// ensuite, d'un clic sur la porte ou d'un pas ; entrer tout de suite la coupait.)
			app.placeAutoEnter = false;
			app.placeStickWait = true;
			app.placeHail = l.level == 3 && l.block == 688 && app.characters == 1 && !app.placeClickPending;
			// (0.81 : le noir d'un coup, sans fondu : en fondu, l'image du lieu sur le mur, en gros, se mêlait
			// un instant à celle de l'écran de la scène, plus petite — comme une mise au point de caméra)
			app.cinema = 1.0f;
			app.cinemaSeenAt = nowSeconds();
			app.placeSnapAt = nowSeconds();
		}
		// (0.80 : un pas dans un lieu dont le jeu montre déjà l'image — la marina — : le mode cinéma tout de
		// suite, comme pour le gouffre ; avant, la vue avançait vers l'image du lieu sur le mur, en gros,
		// puis reculait dans l'écran de la scène, comme une mise au point)
		if (hold && !app.holdAway && !app.atHold && pic >= 0 && !gfxChanged && app.shownLevel == l.level && app.holdFromBlock >= 0 &&
		    app.holdFromBlock != (int)l.block && app.clock - app.lastSceneSeen > 0.6) {
			app.sceneryEnterAt = nowSeconds();
			app.cinema = 1.0f;
		}
		// (0.90) Devant l'image d'un lieu — sur la case d'à côté, tourné vers elle : l'auberge, la hutte de
		// Buck, le manoir, la marina — : sa fenêtre s'ouvre tout de suite, avec l'image du lieu, et reste
		// tant qu'on lui fait face. Un pas en avant : le jeu y entre, la fenêtre reste, son image aussi,
		// jusqu'à ce que le jeu montre la sienne (la même) ; on y clique pour entrer. Un pas en arrière ou
		// un quart de tour : la fenêtre se ferme. (Avant : l'image en gros sur le mur, puis la fenêtre au
		// pas suivant — le passage d'une image à l'autre, la mise au point, les fondus.)
		// (une scène du jeu en cours — rare à cet endroit — : pas de fenêtre ; sauf en reculant hors du lieu,
		// où le jeu garde un instant son drapeau de scène : la fenêtre reste ouverte, sans clignoter)
		int facePic = -1;
		const bool sceneOn = l.sceneBusy || l.scenePicture;
		if (!hold && !app.cutscene && !gfxChanged && app.shownLevel == l.level && !app.exitStep &&
		    (!sceneOn || app.previewOn || app.facePlace || app.atHold || nowSeconds() - app.placeExitAt < 1.0)) {
			static const int fdx[4] = {0, 1, 0, -1}, fdz[4] = {-1, 0, 1, 0};
			const int fd = l.direction & 3, ahead = (l.block + fdx[fd] + fdz[fd] * 32) & 1023;
			const uint8_t ft = l.walls[ahead * 4 + ((fd + 2) & 3)];
			// (1.4 : pas Lyle — niveau 18, case 73 — : le jeu lance sa scène de lui-même dès qu'on lui fait face ;
			// la fenêtre du lieu se montrait une fraction de seconde avant. 1.5 : par sa case, son type n'est
			// plus 255)
			if (ft && !(l.level == 18 && ahead == 73) && app.dunTex.place[ft] && lolvr::isHoldBlock(l.walls, ahead, g))
				for (size_t i = 0; i < l.placeTypes.size(); i++)
					if (l.placeTypes[i] == (int)ft && (i + 1) * 176 * 120 * 3 <= l.placeRgb.size())
						facePic = (int)i;
		}
		// (1.6) Le menu du jeu ouvert (l'engrenage) : pas de fenêtre du lieu ; c'est le menu que l'écran
		// montre (au poignet, on voyait l'image de l'auberge dans un cadre noir au lieu du menu)
		if (app.gameMenuOpen) {
			app.menuOverPlace = app.menuOverPlace || facePic >= 0 || (hold && app.holdPlaceShown);
			facePic = -1;
		} else if (app.menuOverPlace && nowSeconds() < app.menuBridgeUntil) {
			facePic = -1; // (1.27.3) d'une fenêtre du menu à la suivante (« Charger ») : le lieu ne revient pas entre les deux
		} else {
			app.menuOverPlace = false;
		}
		// (1.10.1) Ressorti de l'intérieur (la marina) : le jeu remet devant sa porte, tourné vers elle. Le pas en
		// arrière et le demi-tour se font dans le noir : on se retrouve dos au lieu, comme à l'auberge.
		{
			const double t = nowSeconds();
			if (l.sceneBusy && l.scenePicture && l.viewPlace < 0 && app.gameStarted)
				app.placeInsideAt = t;
			// (1.15.1 : l'intérieur est une autre case ; en sortant, on revient sur celle du lieu juste après la dernière
			// image du dedans, et la condition « dedans après y être arrivé » était manquée une fois sur deux)
			if (app.placeLeavingStep == 0 && hold && app.holdPlaceShown && app.placeInsideAt > app.holdEnteredAt - 1.5 && t - app.placeInsideAt < 3.0 && !app.placeHail) {
				app.placeLeavingStep = 1;
				app.placeLeavingAt = t;
				app.placeLeavingBlock = (int)l.block;
				app.cinema = 1.0f;
				app.cinemaScreen = 0.0f;
				app.previewOn = false;
			}
			if (app.placeLeavingStep > 0) {
				if (t - app.placeLeavingAt > 3.0 || app.shownLevel != l.level || !app.gameStarted) {
					app.placeLeavingStep = 0;
				} else if (app.placeLeavingStep == 1 && t - app.placeLeavingAt > 0.25 && l.sceneBusy) {
					typeKey(app, RETROK_DOWN, 0, t);
					app.placeLeavingStep = 2;
				} else if (app.placeLeavingStep <= 2 && (int)l.block != app.placeLeavingBlock && !l.sceneBusy) {
					app.placeLeavingBlock = l.direction & 3;
					CoreHost::get().turnAround();
					app.placeLeavingStep = 3;
				} else if (app.placeLeavingStep == 3 && (l.direction & 3) != app.placeLeavingBlock) {
					app.placeLeavingStep = 0;
				}
				app.placeInsideAt = -10.0;
				facePic = -1;
			}
		}
		if (facePic >= 0) {
			if (!app.facePlace || !app.previewOn || app.previewPic != facePic) {
				app.placeSnapAt = nowSeconds(); // (l'écran d'un coup, déjà allumé)
				app.cinema = 1.0f;
			}
			app.previewOn = true;
			app.previewPic = facePic;
			app.previewSince = app.clock;
			app.cinemaSeenAt = nowSeconds();
		}
		app.facePlace = facePic >= 0;
		// (jusqu'à ce que le jeu montre la sienne, ou qu'il passe à autre chose)
		if (app.previewOn && !app.facePlace && (app.gameMenuOpen || !hold || app.holdAway || pic != app.previewPic || l.scenePicture || (l.sceneBusy && app.holdPlaceShown) ||
		                      gfxChanged || app.shownLevel != l.level || app.clock - app.previewSince > 3.0))
			app.previewOn = false;
		if (l.sceneBusy || l.scenePicture || app.cutscene)
			app.lastSceneSeen = app.clock;
	}
	if (!hold) {
		app.previewEntered = false;
		app.placeAutoEnter = false;
	}
	app.holdFromBlock = hold ? app.holdFromBlock : (int)l.block;
	if (hold && !app.atHold)
		app.holdEnteredAt = nowSeconds();
	app.atHold = hold;
	{
		static const int ddx[4] = {0, 1, 0, -1}, ddz[4] = {-1, 0, 1, 0};
		const int d = l.direction & 3, ahead = (l.block + ddx[d] + ddz[d] * 32) & 1023;
		const uint8_t t = l.walls[ahead * 4 + ((d + 2) & 3)];
		app.liveWall = t && app.dunTex.place[t] && app.dunTex.typeLayer[t] >= 0 && !lolvr::isSolidBlock(l.walls, ahead, g) && !l.sceneBusy;
		// (seulement quand le jeu la dessine vraiment : sa vue ressemble à l'image du lieu ; sinon,
		// pendant qu'il tourne ou redessine, l'image fixe du mur reste)
		if (app.liveWall) {
			int pi = -1;
			for (size_t i = 0; i < l.placeTypes.size(); i++)
				if (l.placeTypes[i] == (int)t && (i + 1) * 176 * 120 * 3 <= l.placeRgb.size())
					pi = (int)i;
			const int fw = app.frame.width, fh = app.frame.height;
			// (en clarté, et corrélées : la mine peut être assombrie par la lanterne)
			double sa = 0, sb = 0, saa = 0, sbb = 0, sab = 0;
			int n = 0;
			if (pi >= 0 && fw >= 320 && fh >= 200 && app.frame.rgba.size() >= (size_t)fw * fh * 4) {
				const uint8_t *pic = &l.placeRgb[(size_t)pi * 176 * 120 * 3];
				for (int y = 4; y < 120; y += 7)
					for (int x = 4; x < 176; x += 9, n++) {
						const uint8_t *a = pic + ((size_t)y * 176 + x) * 3;
						const uint8_t *b = app.frame.rgba.data() + ((size_t)(y * fh / 200) * fw + (size_t)((112 + x) * fw / 320)) * 4;
						const double la = a[0] * 0.3 + a[1] * 0.59 + a[2] * 0.11, lb = b[0] * 0.3 + b[1] * 0.59 + b[2] * 0.11;
						sa += la; sb += lb; saa += la * la; sbb += lb * lb; sab += la * lb;
					}
			}
			double corr = 0.0;
			if (n > 0) {
				const double ca = saa - sa * sa / n, cb = sbb - sb * sb / n, cab = sab - sa * sb / n;
				corr = ca > 1e-6 && cb > 1e-6 ? cab / sqrt(ca * cb) : 0.0;
			}
			app.liveWall = corr > 0.6;
		}
		if (app.liveWall) {
			float bx, bz;
			lolvr::blockCenter(ahead, bx, bz);
			const float S = lolvr::kBlockSize;
			app.liveWallC = Vec3{bx - ddx[d] * (S * 0.5f - 0.03f), lolvr::kWallHeight * 0.5f, bz - ddz[d] * (S * 0.5f - 0.03f)};
			app.liveWallR = Vec3{(float)-ddz[d], 0.0f, (float)ddx[d]};
		}
	}
	// Une scène jouée sur ce bloc (l'intérieur de la hutte de Buck) : à la fin, le jeu y laisse le
	// groupe tourné vers la sortie. C'est une arrivée, comme dans une nouvelle région.
	bool leftScene = false;
	// (la scène du lieu, avec son image. Après elle, un personnage qui parle devant le donjon — Timothy
	// à la sortie de l'auberge, sans image — : la scène du lieu est finie, la vue rejoint le groupe tout
	// de suite, dans le noir ; avant, elle le rejoignait après Timothy, comme un pas en arrière)
	// (devant la porte de l'auberge, le jeu attend un clic sur sa porte : une scène sans image de scène,
	// mais sa vue montre bien le lieu — elle continue)
	if (!hold) {
		// (0.81 : la sortie par EXIT pose le groupe sur la case d'avant, hors du lieu : c'est aussi une
		// sortie de lieu ; avant, rien ne coupait l'écran de la scène, qui montrait la forêt un instant)
		if (app.holdScene)
			app.placeExitAt = nowSeconds();
		app.holdScene = false;
	} else if (l.sceneBusy && (l.scenePicture || app.holdPlaceShown || app.holdScene))
		// (0.82 : une fois là, la scène du lieu le reste tant que le jeu la joue ; avant, l'image du lieu,
		// comparée à celle du jeu, ratait d'un rien un instant — une animation, le curseur — : on « sortait »
		// du lieu, l'écran de la scène se coupait au noir, puis revenait, un peu ailleurs)
		app.holdScene = true;
	else if (app.holdScene) {
		app.holdScene = false;
		leftScene = true;
		app.placeExitAt = nowSeconds();
	}
	// Un bloc plein qu'on traverse (ses murs portent le drapeau 0x80 : un faux mur, l'entrée d'une
	// maison à Yvel) : le jeu y fait entrer le groupe et dessine ce qui l'entoure ; ici aussi.
	const bool fake = !hold && lolvr::isSolidBlock(l.walls, l.block, g);
	// (sauf la sortie d'un niveau dans un tel bloc — la porte de la Tour blanche vers Yvel Wood — : le jeu
	// éteint sa vue dès ce pas, puis charge l'autre région. La vue reste devant, et s'éteint tout de suite,
	// sans entrer dans le bloc ni revoir les murs autour.)
	// (un portail — une case aux quatre côtés du même type qu'on traverse, drapeau 0x80 — : le jeu éteint sa
	// vue dès le pas et téléporte le groupe une seconde plus tard ; on ne reste pas pris dans l'image du
	// portail : tout devient noir tout de suite, comme à la sortie d'un niveau)
	const uint8_t *pw = l.walls + (l.block & 1023) * 4;
	// (0.92 : drapeaux 84, pas seulement 80 — les flaques du Northwood et les plaques de la Tour blanche, des
	// dalles aux quatre faces pareilles, drapeau 80 seul, passaient pour des portails : tout devenait noir)
	const bool portal = !hold && pw[0] && pw[0] == pw[1] && pw[1] == pw[2] && pw[2] == pw[3] &&
	                    (g.wallFlags[pw[0]] & 0x84) == 0x84 && app.dunTex.kind[pw[0]] != lolvr::kWallDecal;
	// (0.82 : un portail, dès le pas, même si le jeu n'éteint sa vue qu'un peu plus tard — certains
	// portails des mines, une demi-seconde après : on y restait pris un instant)
	// (1.16.3) La sortie d'un niveau par une case ordinaire (le manoir de Roland vers la forêt) : le jeu éteint sa vue
	// à ce pas. La vue avançait encore d'une case, jusque dans le mur, un tiers de seconde avant le noir. Près de
	// l'image d'un lieu, ce noir n'est que celui du pas (voir lightTarget, plus bas) : rien ne change.
	bool leaving = false;
	if (l.block != app.stepBlock) {
		app.stepBlock = l.block;
		app.stepAt = app.clock;
	}
	// (1.22 : le moteur dit si ce pas mène vraiment ailleurs, maintenant ; avant, chaque case de la forêt dont le script
	// peut le faire dans une seule direction, ou selon un drapeau, donnait un éclair noir)
	if (l.stepLeaves && l.light == 0 && app.stepLight >= 64 && app.clock - app.stepAt < 0.4 && !hold && !l.sceneBusy && !app.cutscene && !app.gameMenuOpen && !app.sleeping) {
		static const int around[5] = {0, -32, 1, 32, -1};
		leaving = true;
		for (int d : around)
			for (int k = 0; k < 4; k++) {
				const uint8_t t = l.walls[(((int)l.block + d) & 1023) * 4 + k];
				leaving = leaving && !(t && app.dunTex.place[t]);
			}
	}
	app.stepLight = l.light;
	if (leaving && !gfxChanged && app.shownLevel == l.level && app.visBlock >= 0 && !app.exitStep) {
		app.exitStep = true;
		app.exitStepBlock = l.block;
		app.exitStepAt = app.clock;
		app.exitStepPortal = false;
		app.exitStepDark = true;
	}
	if ((portal || (fake && l.light < 64)) && !gfxChanged && app.shownLevel == l.level && app.visBlock >= 0 && app.visBlock != (int)l.block && !app.exitStep) {
		app.exitStep = true;
		app.exitStepBlock = l.block;
		app.exitStepAt = app.clock;
		app.exitStepPortal = portal;
		app.exitStepDark = false;
	}
	// (0.90 : un « portail » qui ne l'est plus — dans la forêt du Southland, près des basiliques, une case
	// aux quatre faces d'un même faux mur qui disparaît dès qu'on y entre — : la vue revient tout de suite ;
	// avant, la condition de retour voulait encore un portail, et tout restait noir jusqu'au pas suivant.
	// Les portails des mines, eux, font tourner le groupe sur place, allumé, avant de l'emmener.)
	if (app.exitStep && (l.block != app.exitStepBlock || gfxChanged || app.shownLevel != l.level ||
	                     (app.exitStepPortal && !portal) ||
	                     (app.exitStepDark && l.light >= 64) ||
	                     ((l.light >= 64 || !app.exitStepPortal) && app.clock - app.exitStepAt > 2.5)))
		// (un portail qui n'emmène nulle part : la vue revient ; 1.8.1 : un faux mur traversé dans le noir aussi,
		// sinon la vue restait une case en arrière jusqu'au pas suivant)
		app.exitStep = false;
	// De la porte d'un lieu (le bloc de l'image) à l'intérieur (l'auberge, la marina) : le groupe fait un
	// pas hors du bloc de l'image et le jeu y joue sa scène. La vue reste devant l'image du lieu, comme
	// avant ; autrement on voit, derrière la scène, le mur de forêt de la case où le groupe est entré.
	{
		const bool pictureScene = l.sceneBusy && l.scenePicture;
		// (seulement quand une scène est en cours : celle du lieu, qui va montrer son intérieur ; en
		// repartant d'une porte, ou après la sortie d'un lieu, la vue suit le groupe aussitôt)
		if (app.prevHold && !hold && l.sceneBusy && !gfxChanged && app.shownLevel == l.level && app.visBlock >= 0) {
			app.holdOver = true;
			app.holdOverScene = false;
			app.holdOverUntil = app.clock + 1.0;
			app.holdOverBlock = l.block;
			app.holdOverIdle = 0.0;
		}
		app.prevHold = hold;
		if (app.holdOver) {
			if (pictureScene) {
				app.holdOverScene = true;
				app.holdOverUntil = app.clock + 120.0;
			}
			if (!l.sceneBusy && !app.holdOverScene) {
				if (app.holdOverIdle <= 0.0)
					app.holdOverIdle = app.clock;
			} else {
				app.holdOverIdle = 0.0;
			}
			if ((app.holdOverIdle > 0.0 && app.clock - app.holdOverIdle > 0.2) || gfxChanged || app.shownLevel != l.level || hold || (!app.holdOverScene && l.block != app.holdOverBlock) || (app.holdOverScene && !pictureScene) || app.clock > app.holdOverUntil)
				app.holdOver = false;
		}
	}
	if (app.holdOver) {
		// (la vue ne bouge pas)
	} else if (((app.doorAnim && app.doorLive) || app.doorHold) && app.visBlock >= 0 && !gfxChanged && app.shownLevel == l.level) {
		// (une porte qui s'ouvre, la herse du château : la vue reste devant elle le temps qu'elle s'ouvre)
	} else if (app.exitStep) {
		// (la vue ne bouge pas)
	} else if (gfxChanged || app.shownLevel != l.level || app.visBlock < 0 || !hold || leftScene || (app.holdAway && !l.sceneBusy)) {
		app.visBlock = l.block;
		// Arrivée sur une entrée (le bloc de l'image, à la sortie du château, du manoir, de la hutte de
		// Buck) : comme le jeu, on se tient dans ce bloc, ouvert (ses murs ne se voient que de dehors).
		// On en repart comme d'une case ordinaire, et les clics visent les murs autour.
		app.openBlock = hold || fake ? l.block : -1;
	} else if (!hold || app.openBlock != l.block) {
		app.openBlock = -1;
	}
	float tx, tz;
	lolvr::blockCenter(app.visBlock, tx, tz);
	const int dir = l.direction & 3;
	float dx = tx - app.partyX, dz = tz - app.partyZ;
	{
		// Pas au-delà du bord du plan (le jeu passe à la case suivante de sa suite de 1024 : une forêt
		// qui boucle) : la case d'arrivée est à côté, dans la bordure recopiée ; on y reporte le groupe
		// pour qu'il y marche comme ailleurs.
		const float S = lolvr::kBlockSize;
		const int cbx = (int)floorf(app.partyX / S), cbz = (int)floorf(app.partyZ / S);
		const int vbx = app.visBlock & 31, vbz = app.visBlock >> 5;
		if (!gfxChanged && app.shownLevel == l.level && (abs(vbx - cbx) > 16 || abs(vbz - cbz) > 16)) {
			int delta = (app.visBlock - (cbz * 32 + cbx)) & 1023;
			if (delta >= 512)
				delta -= 1024;
			const int dzv = (int)lroundf((float)delta / 32.0f), dxv = delta - dzv * 32;
			if (abs(dxv) <= 2 && abs(dzv) <= 2) {
				const float vtx = ((float)(cbx + dxv) + 0.5f) * S, vtz = ((float)(cbz + dzv) + 0.5f) * S;
				app.partyX += tx - vtx;
				app.partyZ += tz - vtz;
				dx = tx - app.partyX;
				dz = tz - app.partyZ;
			}
		}
	}
	// (1.1) À la sortie d'un lieu (la hutte de Buck), le jeu remet le groupe une case en arrière, tourné
	// vers le chemin : posé directement, sans le pas en arrière glissé.
	bool snap = gfxChanged || app.shownLevel != l.level || app.shownDir < 0 ||
	            dx * dx + dz * dz > 1.6f * lolvr::kBlockSize * 1.6f * lolvr::kBlockSize || nowSeconds() - app.placeExitAt < 1.0 ||
	            // (1.27.3) Derrière l'image d'un lieu ou d'une scène, le donjon assombri est à sa place d'un coup : le pas glissé faisait
	            // grandir le mur du fond autour de l'image (l'auberge, la marina)
	            app.cinema >= 1.0f;
	auto wrapPi = [](float a) {
		while (a > 3.14159265f) a -= 6.2831853f;
		while (a < -3.14159265f) a += 6.2831853f;
		return a;
	};
	// (pendant un fondu de virage, le lacet du groupe n'a pas encore rejoint sa cible : c'est d'elle
	// qu'on part, sinon deux virages rapprochés — ceux mis en attente pendant un repos, par exemple —
	// décalaient la pièce d'un quart de tour par rapport au jeu, jusqu'au rechargement)
	const float yawBase = app.turnFade > 0.0f ? app.turnTarget : app.partyYaw;
	const float dyaw = wrapPi((float)dir * 1.5707963f - yawBase);
	if (snap) {
		app.partyX = tx;
		app.partyZ = tz;
		app.partyYaw = yawBase + dyaw;
		app.turnFade = 0;
		app.stepFade = 0;
	} else {
		// Les pas (le confort) : glissés (d'origine), en fondu au noir, ou instantanés.
		if (app.comfort.step == 2) {
			app.partyX = tx;
			app.partyZ = tz;
			app.stepFade = 0;
		} else if (app.comfort.step == 1) {
			const bool away = fabsf(tx - app.partyX) > 0.002f || fabsf(tz - app.partyZ) > 0.002f;
			if (away && (app.stepFade <= 0.0f || app.stepFadeX != tx || app.stepFadeZ != tz)) {
				// (une nouvelle case pendant que la vue revient : elle s'assombrit de nouveau, d'où elle en est)
				if (app.stepFade <= 0.0f)
					app.stepFade = 0.0001f;
				else if (app.stepFade > 0.5f)
					app.stepFade = 1.0f - app.stepFade;
				app.stepFadeX = tx;
				app.stepFadeZ = tz;
			}
		} else {
			float k = clampf(dt * 12.0f, 0.0f, 1.0f);
			app.partyX += dx * k;
			app.partyZ += dz * k;
			if (fabsf(tx - app.partyX) < 0.002f && fabsf(tz - app.partyZ) < 0.002f)
				app.partyX = tx, app.partyZ = tz;
			app.stepFade = 0;
		}
		if (dir != app.shownDir && app.comfort.step == 2 && !(app.alignTurn != 0 && dir == app.alignExpect)) {
			// Virages instantanés : la pièce a pivoté, sans fondu.
			app.partyYaw = yawBase + dyaw;
			app.turnTarget = app.partyYaw;
			app.turnFade = 0;
		} else if (dir != app.shownDir) {
			if (app.alignTurn != 0 && dir == app.alignExpect) {
				app.dunYaw -= dyaw; // le monde reste immobile : c'est le groupe qui s'est tourné
				app.partyYaw += dyaw;
				if (app.turnFade > 0.0f)
					app.turnTarget += dyaw;
				app.alignTurn = 0;
			} else {
				app.turnTarget = yawBase + dyaw;
				if (app.turnFade <= 0.0f)
					app.turnFade = 0.0001f;
			}
		}
	}
	app.shownDir = dir;
	if (app.alignTurn != 0 && nowSeconds() > app.alignUntil)
		app.alignTurn = 0;
	// Garde-fou : hors virage, la pièce suit toujours la direction du jeu.
	if (app.turnFade <= 0.0f) {
		const float drift = wrapPi((float)dir * 1.5707963f - app.partyYaw);
		if (fabsf(drift) > 0.01f)
			app.partyYaw += drift;
	}
	float light = 1.0f;
	if (app.turnFade > 0.0f) {
		app.turnFade += dt / 0.22f;
		if (app.turnFade >= 0.5f)
			app.partyYaw = app.turnTarget;
		if (app.turnFade >= 1.0f)
			app.turnFade = 0.0f;
		light = app.turnFade > 0.0f ? clampf(fabsf(app.turnFade - 0.5f) * 2.0f, 0.0f, 1.0f) : 1.0f;
	}
	if (app.stepFade > 0.0f) {
		// Un pas en fondu : au plus sombre, le groupe est sur sa case.
		app.stepFade += dt / 0.22f;
		if (app.stepFade >= 0.5f) {
			app.partyX = app.stepFadeX;
			app.partyZ = app.stepFadeZ;
		}
		if (app.stepFade >= 1.0f)
			app.stepFade = 0.0f;
		light = fminf(light, app.stepFade > 0.0f ? clampf(fabsf(app.stepFade - 0.5f) * 2.0f, 0.0f, 1.0f) : 1.0f);
	}
	{
		// La vignette (le confort) : le groupe bouge — il glisse vers sa case, il tourne, un fondu de pas.
		const bool moving = fabsf(tx - app.partyX) > 0.01f || fabsf(tz - app.partyZ) > 0.01f || app.turnFade > 0.0f || app.stepFade > 0.0f;
		const float rate = moving ? 10.0f : 3.0f; // (vite en place, doucement retirée)
		app.motion += ((moving ? 1.0f : 0.0f) - app.motion) * clampf(dt * rate, 0.0f, 1.0f);
	}
	// La tête du joueur entre dans un mur (il s'est penché, ou a marché dans sa pièce) : pénombre.
	{
		Vec3 rel = app.headPos - app.roomPos;
		Vec3 p = rotate(quatYaw(-(app.dunYaw + app.partyYaw)), rel);
		float lx = p.x + app.partyX, lz = p.z + app.partyZ;
		const float S = lolvr::kBlockSize, m = 0.20f;
		bool inWall = false;
		for (int k = 0; k < 4 && !inWall; k++) {
			float sx = lx + ((k & 1) ? m : -m), sz = lz + ((k & 2) ? m : -m);
			int bx = (int)floorf(sx / S), bz = (int)floorf(sz / S);
			const int wb = (bz * 32 + bx) & 1023; // au bord, la case suivante
			inWall = wb != app.openBlock && lolvr::isSolidBlock(l.walls, wb, g);
		}
		app.wallDim += ((inWall ? 1.0f : 0.0f) - app.wallDim) * clampf(dt * 8.0f, 0.0f, 1.0f);
		light *= 1.0f - 0.92f * app.wallDim;
	}
	// (une sortie du niveau — l'entrée d'une grotte, de la mine — : le moteur éteint le donjon dès le pas
	// qui y mène ; un grand décor qu'on traverse — la forêt, la grotte du Draracle — ne l'éteint plus,
	// ce qui faisait un bref éclair noir en marchant)
	// Pénombre du jeu (lieux sombres, lampe, fondus) : la clarté de la palette à l'écran.
	// (the view cleared by the game — a level exit about to load the next one — : dark at once)
	// (un menu montré seul — la défaite, où le jeu éteint tout — : comme dans le jeu, tout le reste est
	// noir autour de la boîte)
	float lightTarget = (float)l.light / 256.0f;
	// (un pas vers l'image d'un lieu, dans la forêt : le jeu éteint sa vue un instant, le temps de dessiner
	// la suivante — un quart de seconde — ; le donjon en 3D ne suit pas ce noir, c'était le bref éclair
	// noir en marchant. Un noir qui dure — une sortie du niveau — l'éteint, un tiers de seconde plus tard.)
	if (lightTarget < 0.25f && !app.sleeping) {
		if (app.darkSince < 0.0)
			app.darkSince = app.clock;
		if (app.clock - app.darkSince < 0.3 && !app.exitStep)
			lightTarget = app.lightLevel;
	} else {
		app.darkSince = -1.0;
	}
	// (0.90 : après un cinquième de seconde — le faux mur du Southland disparaît en 0,17 s : pas de noir)
	if (app.exitStep && app.exitStepPortal && app.clock - app.exitStepAt > 0.2)
		lightTarget = 0.0f;
	// (le groupe dort : le jeu noircit sa vue, le donjon s'éteint en fondu jusqu'au réveil)
	if (app.sleeping)
		lightTarget = 0.0f;
	// (1.16.1) La clarté du lieu avant la scène : celle du décor autour d'elle, que les fondus du jeu n'éteignent pas.
	if (app.cinema <= 0.0f && !l.sceneBusy && !app.cutscene && l.light >= 64)
		app.aroundLight = (float)l.light / 256.0f;
	app.lightLevel += (lightTarget - app.lightLevel) * clampf(dt * (lightTarget > 0.0f || app.sleeping ? 6.0f : 25.0f), 0.0f, 1.0f);
	light *= app.lightLevel;
	// (1.12.2) La herse du château, une fois levée, mène à une autre région : le fondu au noir commence tout de
	// suite. Avant, un trou noir restait dans le cadre du mur le temps que le jeu charge la suite.
	if (app.doorHold && app.doorIsExit)
		app.exitFade = fmaxf(0.0f, app.exitFade - dt / 0.20f);
	else
		app.exitFade = fminf(1.0f, app.exitFade + dt / 0.20f);
	light *= app.exitFade;
	if (app.levelFadeIn < 1.0f) {
		app.levelFadeIn = fminf(1.0f, app.levelFadeIn + dt / 0.30f);
		light *= app.levelFadeIn;
	}
	app.dungeonLight = light;
	// La lanterne dans un lieu sombre : pleine d'huile, on voit loin ; presque vide, moins ; éteinte,
	// comme dans le jeu : une pénombre où l'on voit encore la case devant, sans plus. Sa flamme vacille un peu.
	{
		static const float reachOf[9] = {10.0f, 10.0f, 8.5f, 8.5f, 7.0f, 7.0f, 6.0f, 6.0f, 4.8f};
		float want = l.lamp < 0 || l.lamp > 8 ? 11.0f : reachOf[l.lamp];
		if (l.lamp >= 0 && l.lamp < 8) {
			const float t = (float)app.clock;
			want *= 1.0f + 0.035f * sinf(t * 13.1f) + 0.025f * sinf(t * 7.3f + 1.0f);
		}
		app.dungeonReach += (want - app.dungeonReach) * clampf(dt * 3.0f, 0.0f, 1.0f);
	}
	// Un sort qui change les couleurs de toute la vue du jeu (Freeze : tout en bleu, par la palette) : le
	// donjon aussi.
	{
		if (l.spellTint)
			memcpy(app.dungeonTint, l.spellMatrix, sizeof(float) * 9);
		app.dungeonTint[9] += ((l.spellTint ? 1.0f : 0.0f) - app.dungeonTint[9]) * clampf(dt * 12.0f, 0.0f, 1.0f);
	}
	app.shownLevel = l.level;
	app.dungeonVisible = app.dungeon.hasContent();
}

// La barrière de Scotia (un objet sur certains côtés seulement de sa case), à un ou deux pas devant le
// groupe immobile : sa vue du jeu, en direct, la montre sur sa face (voir le panneau des portes).
bool barrierWallAhead(const App &app) {
	if (!app.dungeonMode || app.visBlock < 0 || app.visBlock != (int)app.level.block || app.alignTurn != 0 || app.level.sceneBusy)
		return false;
	static const int ddx[4] = {0, 1, 0, -1}, ddz[4] = {-1, 0, 1, 0};
	const int d = app.level.direction & 3;
	int bb = app.visBlock;
	for (int k = 1; k <= 2; k++) {
		bb = (bb + ddx[d] + ddz[d] * 32) & 1023;
		const uint8_t *w = &app.level.walls[(size_t)bb * 4];
		const uint8_t t = w[(d + 2) & 3];
		if (t)
			return app.dunTex.kind[t] == lolvr::kWallObject && app.dunTex.typeLayer[t] >= 0 && !(w[0] == w[1] && w[1] == w[2] && w[2] == w[3]);
	}
	return false;
}

} // namespace lolvrapp

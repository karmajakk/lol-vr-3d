// lol-vr — interface détachée : panneaux, poignées, clavier et pointeur (l'interface publique, Ui).

#include "ui_impl.h"

namespace lolvr {

namespace uiimpl {
GameFont g_font;
}

Ui::Ui() : d(new Impl()) {
	d->buildKeys();
	Impl::Profile classic;
	memcpy(classic.fn, kClassicMap, kSlotCount);
	d->profiles.push_back(classic);
	d->selectProfileIndex(0);
}

const uint8_t *Ui::buttonMap() const {
	return d->draft;
}

void Ui::addProfile(const std::string &name, const uint8_t *fns) {
	if (name.empty())
		return;
	Impl::Profile p;
	p.name = name.substr(0, 18);
	for (int i = 0; i < kSlotCount; i++)
		p.fn[i] = fns[i] < kFnCount ? fns[i] : (uint8_t)kFnNone;
	for (size_t i = 1; i < d->profiles.size(); i++)
		if (d->profiles[i].name == p.name) {
			d->profiles[i] = p;
			return;
		}
	d->profiles.push_back(p);
}

void Ui::selectProfile(const std::string &name) {
	for (size_t i = 0; i < d->profiles.size(); i++)
		if (d->profiles[i].name == name) {
			d->selectProfileIndex((int)i);
			return;
		}
	d->selectProfileIndex(0);
}

std::string Ui::profilesText() const {
	std::string out;
	char buf[128];
	for (size_t i = 1; i < d->profiles.size(); i++) {
		const Impl::Profile &p = d->profiles[i];
		snprintf(buf, sizeof(buf), "profil %d %d %d %d %d %d %d %s\n", p.fn[0], p.fn[1], p.fn[2], p.fn[3], p.fn[4], p.fn[5], p.fn[6], p.name.c_str());
		out += buf;
	}
	out += "profilactif " + d->profiles[d->activeProfile].name + "\n";
	return out;
}

Ui::~Ui() {
	delete d;
}

const char *Ui::panelKey(int id) {
	static const char *names[kUiPanelCount] = {"groupe3", "inventaire", "sorts2", "atlas", "colonne", "clavier", "aide"};
	return id >= 0 && id < kUiPanelCount ? names[id] : "";
}

void Ui::initGl(bool srgb) {
	d->srgb = srgb;
	d->kbDirty = true;
}

void Ui::setLanguage(int language) {
	if (language != d->language) {
		d->language = language;
		d->kbDirty = true;
		d->helpDirty = true;
		d->editDirty = true;
		d->menuDirty = true;
		d->hintDirty = true;
		d->chooserDirty = true;
		d->noticeDirty = true;
	}
}

void Ui::setVrState(int mode, int view) {
	if (mode != d->vrMode || view != d->classicView) {
		d->vrMode = mode;
		d->classicView = view;
		d->menuDirty = true;
	}
	setClassicColumn(view == 3); // (1.35)
}

void Ui::openDevPanel(int kind) {
	d->noticeKind = kind == 3 || kind == 4 ? kind : 2;
	d->noticeDirty = true;
	d->noticeOpen = true;
	d->noticeAhead = true;
}

void Ui::openViewNotice() {
	if (d->noticeKind != 0)
		d->noticeDirty = true;
	d->noticeKind = 0;
	d->noticeOpen = true;
	d->noticeAhead = true;
}

void Ui::setOptions(bool fireOn, bool detached) {
	if (fireOn != d->fireOn || detached != d->detached)
		d->kbDirty = true;
	if (detached != d->detached)
		d->menuDirty = true;
	d->fireOn = fireOn;
	d->detached = detached;
}

void Ui::closeMenu() { d->menuOpen = d->noticeOpen = false; }

void Ui::openMenu() {
	d->menuOpen = true;
	d->menuPage = 0;
	d->menuAhead = true;
	d->menuDirty = true;
}

int Ui::stripVersion() const { return d->stripStamp; }
bool Ui::testOpen() const { return d->noticeOpen && d->noticeKind == 4; }

bool Ui::settingsOpen() const { return d->menuOpen || d->noticeOpen; } // (et leurs fenêtres : liste, rapport, crédits)

bool Ui::spellsCollapsed() const {
	return d->spellsCollapsed;
}

void Ui::setSpellsCollapsed(bool collapsed) {
	collapsed = false; // (le livre de sorts ne se replie plus)
	if (collapsed != d->spellsCollapsed) {
		d->spellsCollapsed = collapsed;
		d->comp[kCompSpells].key = -1;
	}
}

bool Ui::inventoryExpanded() const { return d->invExpanded; }
void Ui::setInventoryExpanded(bool expanded) {
	d->invExpanded = expanded;
	d->comp[kCompInv].key = -1;
}
bool Ui::atlasCollapsed() const {
	return d->atlasCollapsed;
}

void Ui::setAtlasCollapsed(bool collapsed) {
	if (collapsed != d->atlasCollapsed) {
		d->atlasCollapsed = collapsed;
		d->atlasKey = -1;
	}
}

void Ui::setComfort(const UiComfort &c) {
	UiComfort &o = d->comfort;
	if (c.vignette != o.vignette || c.step != o.step || c.haptics != o.haptics || c.brightness != o.brightness || c.roomDim != o.roomDim || c.presencePause != o.presencePause ||
	    c.spatialAudio != o.spatialAudio || c.spriteRelief != o.spriteRelief || c.tips != o.tips || c.gestures != o.gestures) {
		d->chooserDirty = d->chooserDirty || c.tips != o.tips;
		o = c;
		d->menuDirty = true;
	}
}

const UiComfort &Ui::comfort() const {
	return d->comfort;
}

void Ui::setMapClassic(bool on) {
	if (on != d->mapClassic) {
		d->mapClassic = on;
		d->menuDirty = true;
	}
}

float Ui::wristMapWidth() const { return d->wristMapHalfW * 2.0f; }
void Ui::setLeftHanded(bool on) {
	if (on != d->leftHanded) {
		d->leftHanded = on;
		d->menuDirty = d->helpDirty = d->hintDirty = true;
	}
}
float Ui::wristMenuLift() const { return d->wristMenuLift; }
void Ui::setWristMenuLift(float m) { d->wristMenuLift = clampf(m, kWristLiftMin, kWristLiftMax); }
float Ui::wristMapLift() const { return d->wristMapLift; }
void Ui::setWristMapLift(float m) { d->wristMapLift = clampf(m, kWristLiftMin, kWristLiftMax); }
WristAdjust Ui::wristAdjust(int k) const { return d->wristAdj[k ? 1 : 0]; }
void Ui::setWristAdjust(int k, const WristAdjust &a) {
	WristAdjust &o = d->wristAdj[k ? 1 : 0];
	o.x = clampf(a.x, -0.30f, 0.30f);
	o.z = clampf(a.z, -0.30f, 0.30f);
	o.yawDeg = clampf(a.yawDeg, -90.0f, 90.0f);
	d->menuDirty = true;
}
float Ui::wristMenuScale() const { return d->wristMenuScale; }
void Ui::setWristMenuScale(float s) { d->wristMenuScale = clampf(s, kWristMenuMinScale, kWristMenuMaxScale); }
void Ui::setWristMapWidth(float w) { d->wristMapHalfW = clampf(w * 0.5f, kWristMapMinHalfW, kWristMapMaxHalfW); }

void Ui::setMapWrist(int side) {
	if (side != d->mapWrist) {
		d->mapWrist = side;
		d->menuDirty = true;
	}
}

void Ui::setAtlasOption(bool on) {
	if (on != d->atlasOn) {
		d->atlasOn = on;
		d->menuDirty = true;
	}
}

// La disposition de chaque mode (classique en fenêtres, immersif, Colonne classique) : gardée en le quittant, reprise en y revenant.
void Ui::switchMode(int mode, bool column) {
	const int from = d->modeSlot();
	const bool wasCol = d->columnView();
	const bool settled = placed && !d->partyReplace; // (une disposition pas encore posée ne se garde pas)
	d->dungeonMode = mode;
	d->classicCol = column;
	const int to = d->modeSlot();
	if (from == to)
		return;
	if (placed && (settled || (from != 2 && to != 2))) {
		for (int i = 0; i < kUiPanelCount; i++)
			d->modePlacement[from][i] = placement[i], d->modeStick[from][i] = d->stick[i];
		d->modeSaved[from] = true;
	}
	d->modeParts[from] = {d->bagOff, d->bookOff, d->bookTop, d->bagRight};
	const Impl::ColumnParts &p = d->modeParts[to];
	d->bagOff = p.bagOff;
	d->bookOff = p.bookOff;
	d->bookTop = p.bookTop;
	d->bagRight = p.bagRight;
	if (placed) {
		if (d->modeSaved[to]) {
			for (int i = 0; i < kUiPanelCount; i++)
				placement[i] = d->modePlacement[to][i], d->stick[i] = d->modeStick[to][i];
			d->partyReplace = false;
		} else if (from == 2 || to == 2 || !(d->hudMode == 0 || d->hudMode == 3)) {
			d->partyReplace = true; // (la barre du bas et les fenêtres séparées n'existent qu'en mode immersif)
		}
	}
	if (wasCol != d->columnView() || to == 2 || from == 2) {
		d->colBag = 0;
		d->colBook = false;
		d->drag = d->resize = -1;
		d->comp[kCompParty].key = d->comp[kCompSpells].key = d->comp[kCompInv].key = -1;
	}
}

void Ui::setDungeonOption(int mode) {
	if (mode != d->dungeonMode) {
		d->helpDirty = d->editDirty = true; // (1.8.1 : le bouton « Vue » n'y fait pas la même chose)
		switchMode(mode, d->classicCol);
		d->menuDirty = true;
	}
}

void Ui::setClassicColumn(bool on) {
	if (on != d->classicCol) {
		d->helpDirty = true;
		switchMode(d->dungeonMode, on);
	}
}

void Ui::setInfo(const std::string &line1, const std::string &line2) {
	if (line1 != d->info[0] || line2 != d->info[1])
		d->kbDirty = true;
	d->info[0] = line1;
	d->info[1] = line2;
}

namespace {

// Une entrée d'une archive .PAK du jeu : une table (position sur 4 octets, nom terminé par un zéro)
// jusqu'à la première donnée.
bool readPakEntry(const std::string &path, const char *wanted, std::vector<uint8_t> &out) {
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	fseek(f, 0, SEEK_END);
	const long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	std::vector<uint8_t> head((size_t)(size < 65536 ? (size > 0 ? size : 0) : 65536));
	head.resize(fread(head.data(), 1, head.size(), f));
	bool found = false;
	size_t pos = 0;
	long first = -1;
	while (pos + 4 <= head.size()) {
		long off = (long)(head[pos] | head[pos + 1] << 8 | head[pos + 2] << 16 | (uint32_t)head[pos + 3] << 24);
		pos += 4;
		size_t end = pos;
		while (end < head.size() && head[end])
			end++;
		if (end >= head.size())
			break;
		std::string name((const char *)&head[pos], end - pos);
		pos = end + 1;
		if (name.empty() || off <= 0 || off > size)
			break;
		if (first < 0)
			first = off;
		if (!strcasecmp(name.c_str(), wanted)) {
			// La fin : la position de l'entrée suivante, ou la fin du fichier.
			long next = size;
			if (pos + 4 <= head.size()) {
				long n = (long)(head[pos] | head[pos + 1] << 8 | head[pos + 2] << 16 | (uint32_t)head[pos + 3] << 24);
				if (n > off && n <= size)
					next = n;
			}
			if (next - off > 0 && next - off < 65536) {
				out.resize((size_t)(next - off));
				fseek(f, off, SEEK_SET);
				found = fread(out.data(), 1, out.size(), f) == out.size();
			}
			break;
		}
		if ((long)pos >= first)
			break;
	}
	fclose(f);
	return found;
}

} // namespace

bool Ui::loadGameFont(const std::string &gameDir) {
	if (g_font.ok())
		return true;
	DIR *dir = opendir(gameDir.c_str());
	if (!dir)
		return false;
	std::vector<std::string> paks;
	while (dirent *e = readdir(dir)) {
		size_t n = strlen(e->d_name);
		if (n > 4 && !strcasecmp(e->d_name + n - 4, ".PAK"))
			paks.push_back(gameDir + "/" + e->d_name);
	}
	closedir(dir);
	// FONT9P.FNT (le menu du jeu), sinon sa variante FONT9PN.FNT.
	for (const char *name : {"FONT9P.FNT", "FONT9PN.FNT"})
		for (const std::string &p : paks) {
			std::vector<uint8_t> data;
			if (readPakEntry(p, name, data) && g_font.parse(std::move(data))) {
				d->kbDirty = d->helpDirty = d->menuDirty = d->hintDirty = d->chooserDirty = d->editDirty = true;
				d->comp[kCompSpells].key = -1;
				d->atlasKey = -1;
				return true;
			}
		}
	return false;
}

void Ui::placeParty(const UiFrameInput &in) {
	// Comme resetLayout : dans le plan de l'écran, autour de la vue du donjon.
	const float fullW = in.fullW > 0.05f ? in.fullW : 0.05f;
	const float viewH = kSplitViewHeight, viewW = viewH * 176.0f / 144.0f, viewY = kSplitViewLift;
	const float bottom = viewY - viewH * 0.5f;
	auto set = [&](int id, float x, float y, float scale) {
		Vec3 c = in.basePos + rotate(in.screenRot, Vec3{x, y, 0.0f} * fullW);
		Vec3 v = c - in.anchorPos;
		float dist = clampf(length(v), 0.20f, 6.0f);
		UiPlacement &pl = placement[id];
		pl.c = dist;
		pl.b = clampf(asinf(clampf(v.y / dist, -1.0f, 1.0f)), -1.35f, 1.35f);
		pl.a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw);
		pl.scale = clampf(scale * fullW, 0.0004f, 0.02f);
	};
	for (Impl::Stick &st : d->stick)
		st = Impl::Stick();
	if (d->classicBar()) {
		// La barre du bas du jeu, centrée sous la vue.
		const float s = 0.0024f, hh = 79.0f * 1.2f * s * 0.5f;
		set(kPanelParty, 0.0f, bottom - 0.03f - hh, s);
	} else if (d->columnView() && !d->dungeonMode) {
		// (1.35) En classique : à droite de l'écran, contre son cadre, la plaque de la hauteur de la vue.
		d->bagOff = d->bookOff = d->bookTop = false;
		const float s = viewH / ((float)(Impl::kPartyH + 2 * Impl::kPlateRim + 2 * Impl::kPlateGap + Impl::kPlateRow) * 1.2f);
		const float drop = (float)(2 * Impl::kPlateGap + Impl::kPlateRow - Impl::kPlateRim) * 0.5f * 1.2f * s; // (les boutons sont sous les personnages)
		set(kPanelParty, viewW * 0.5f + kFrameRim * viewW + 0.03f + (33.0f + (float)Impl::kPlateRim) * s, viewY + drop, s);
		d->stick[kPanelParty] = {2, drop, s}; // (1.37 : collée à son bord droit)
		d->bagRight = true;
	} else if (d->columnView()) {
		d->bagOff = d->bookOff = d->bookTop = d->sheetOff = false; // (1.26 : tout recollé)
		// (1.24) La colonne des personnages à droite, un peu sous le regard : le milieu et le bas restent au donjon.
		// (1.25.1 : plus haut, 7 degrés sous le regard au lieu de 14 : le livre s'ouvre dessous)
		set(kPanelParty, 0.0f, 0.0f, 0.0026f); // (1.27.3 : 0,0030 ; un peu plus petite, le sac plus grand)
		placement[kPanelParty].a = wrapAngle(placement[kPanelParty].a - 0.50f);
		placement[kPanelParty].b = -0.12f;
		placement[kPanelParty].eye = {0, 0, 0};
	} else if (d->splitWins()) {
		// Des fenêtres séparées, comme avant le grand bloc : le livre de sorts à gauche de la vue, la
		// colonne de la boussole à sa droite (le haut au niveau du haut de la vue) ; sous la vue, les
		// personnages (la ligne de messages au-dessus) et, à leur droite, l'inventaire (ses onglets
		// au-dessus), le bas au même niveau.
		const float s = 0.0026f, hh = 57.0f * 1.2f * s * 0.5f, pw = 235.0f * s, iw = 176.0f * s, gap = 0.04f;
		const float frame = kFrameRim * viewW, top = viewY + viewH * 0.5f, frameBelow = frame + 0.015f;
		const float py = bottom - frameBelow - hh, total = pw + gap + iw;
		set(kPanelParty, -total * 0.5f + pw * 0.5f, py, s);
		set(kPanelInventory, total * 0.5f - iw * 0.5f, py - hh + 22.0f * 1.2f * s * 0.5f, s);
		const float sSp = 0.0018f, spH = 244.0f * 1.2f * sSp;
		set(kPanelSpells, -(viewW * 0.5f + frame + 0.035f + 236.0f * sSp * 0.5f), top - spH * 0.5f, sSp);
		const float sCol = 0.0026f, colH = 122.0f * 1.2f * sCol;
		set(kPanelColumn, viewW * 0.5f + frame + 0.035f + 32.0f * sCol * 0.5f, top - colH * 0.5f, sCol);
	} else {
		// Un seul grand bloc sous la vue, comme le bas de l'écran du jeu : à gauche le livre de sorts,
		// au milieu les messages, les personnages et l'inventaire, à droite la colonne de la boussole
		// (posés autour des personnages à chaque image). Le bloc entier est centré.
		// (l'inventaire et ses onglets au-dessus : le haut des onglets un peu sous la vue)
		const float s = 0.0026f, hh = 57.0f * 1.2f * s * 0.5f, inv = 235.0f / 176.0f * s * 1.2f;
		const float stackH = 2.0f * hh + 22.0f * inv, left = 112.0f * stackH / (244.0f * 1.2f), right = 32.0f * stackH / (122.0f * 1.2f);
		const float frameBelow = kFrameRim * viewW + 0.015f; // (le cadre doré déborde sous l'image)
		set(kPanelParty, (left - right) * 0.5f, bottom - frameBelow - 22.0f * inv - 2.0f * hh + hh, s);
		if (!d->dungeonMode)
			d->stick[kPanelParty] = {4, (left - right) * 0.5f, s}; // (1.37 : collé à son bord du bas)
	}
	// À côté des personnages : l'atlas.
	d->placeAtlas(placement);
}

void Ui::Impl::sceneColumn(const UiFrameInput &in, const UiPlacement &own) {
	const Vec3 v = in.screenPos - in.anchorPos;
	const float dist = length(v);
	if (dist < 0.1f)
		return;
	const float yaw = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw), pitch = asinf(clampf(v.y / dist, -0.9f, 0.9f));
	if (!sceneCol)
		sceneRight = wrapAngle(own.a - yaw) < 0.0f; // (le côté où il l'avait)
	const float edge = atanf(in.dispW * 0.5f / (in.curveRadius > 0.05f ? in.curveRadius : dist)); // (la demi-largeur de l'image, vue des yeux)
	const int w = comp[kCompParty].w > 0 ? comp[kCompParty].w : 66;
	const float px = (float)w * own.scale / 66.0f, half = (33.0f + (float)kPlateRim) * px;
	// (1.28) Le sac garde le côté choisi par le joueur : s'il s'ouvre vers l'image, la colonne lui laisse la place.
	const float bag = colBag > 0 && bagRight != sceneRight ? 142.0f / 6.0f * (colBag == 2 ? 8.0f : 1.0f) * px : 0.0f; // (1.29)
	scenePl = own;
	scenePl.a = wrapAngle(yaw + (sceneRight ? -1.0f : 1.0f) * (edge + 0.05f + atanf((half + bag) / own.c)));
	scenePl.b = clampf(pitch + 14.0f * 1.2f * px / own.c, -1.0f, 1.0f); // (la plaque entière à la hauteur de l'image, le livre fermé)
}

void Ui::setHudClassic(bool classic) { setHudMode(classic ? 1 : 0); }

bool Ui::hudClassic() const { return d->hudMode == 1; }

void Ui::setHudMode(int mode) {
	mode = mode < 0 || mode > 4 ? 0 : mode;
	if (mode != d->hudMode) {
		const bool same = (mode == 0 || mode == 3) && (d->hudMode == 0 || d->hudMode == 3); // (le même bloc, à la même place)
		const int old = d->hudMode;
		if (placed && d->dungeonMode && !d->partyReplace) {
			for (int i = 0; i < kUiPanelCount; i++)
				d->hudPlacement[old][i] = placement[i];
			d->hudSaved[old] = true;
		}
		d->hudMode = mode;
		d->menuDirty = true;
		d->colBag = 0;
		d->colBook = false;
		d->invRow = 0;
		if (same)
			return;
		d->comp[kCompParty].key = -1;
		d->comp[kCompSpells].key = -1;
		d->comp[kCompInv].key = -1;
		if (placed && d->dungeonMode) {
			d->partyReplace = !d->hudSaved[mode];
			if (d->hudSaved[mode])
				for (int i = 0; i <= kPanelColumn; i++)
					placement[i] = d->hudPlacement[mode][i];
		}
	}
}

int Ui::hudMode() const { return d->hudMode; }

void Ui::setColumn(int bag, bool book) {
	d->colBag = bag < 0 || bag > 2 ? 0 : bag;
	if (d->colBag > 0)
		d->colLast = d->colBag;
	d->colBook = book;
	d->comp[kCompInv].key = -1;
}

void Ui::stepBag(bool right) {
	// (1.25) Vers la gauche, la colonne suivante : elles sont rangées ainsi dans le sac ouvert en entier. (1.28 : à droite, l'inverse)
	d->invRow = (d->invRow + (right != d->bagRight ? 7 : 1)) % 8; // (1.29 : huit colonnes de six)
	d->comp[kCompInv].key = -1;
}

int Ui::helpPage() const { return d->helpPage; }
bool Ui::helpFullSize() const { return d->helpScale == 2; }

void Ui::setHelpPage(int page) {
	d->helpPage = page ? 1 : 0;
	d->helpDirty = true;
}

void Ui::showTips(int page) {
	d->helpMode = 2;
	d->tipPage = page;
	d->tipListDirty = true;
}

void Ui::setColumnOff(bool bag, bool book, int last) {
	d->bagOff = bag;
	d->bookOff = book;
	d->colLast = last == 2 ? 2 : 1;
}

void Ui::setBagRight(bool right) {
	if (right != d->bagRight)
		d->comp[kCompInv].key = -1;
	d->bagRight = right;
}

bool Ui::bagRight() const { return d->bagRight; }
void Ui::setBookTop(bool top) { d->bookTop = top; }
bool Ui::bookTop() const { return d->bookTop; }

void Ui::setStick(int id, int side, float off, float scale) {
	if (id >= 0 && id < kUiPanelCount && side >= 0 && side <= 4)
		d->stick[id] = {side, off, scale};
}
int Ui::stickSide(int id, float &off, float &scale) const {
	off = d->stick[id].off;
	scale = d->stick[id].scale;
	return d->stick[id].side;
}
void Ui::replaceParty() { d->partyReplace = true; }

void Ui::setSheetOff(bool off, const UiPlacement &at) {
	d->sheetOff = off;
	if (off)
		d->sheetPl = at;
}
void Ui::setSheetSide(int side) { d->sheetSide = side < 0 ? -1 : side > 0 ? 1 : 0; }
int Ui::sheetSide() const { return d->sheetSide; }
bool Ui::sheetOff(UiPlacement &at) const {
	at = d->sheetPl;
	return d->sheetOff;
}

void Ui::columnOff(bool &bag, bool &book, int &last) const {
	bag = d->bagOff;
	book = d->bookOff;
	last = d->colLast;
}

void Ui::setCinema(int size, bool intro) {
	size = size < 0 || size > 3 ? 0 : size;
	if (size != d->cinemaSize || intro != d->cinemaIntro) {
		d->cinemaSize = size;
		d->cinemaIntro = intro;
		d->menuDirty = true;
	}
}

void Ui::setInventoryGrouped(bool) {} // (plus de fenêtres détachables : tout reste collé)

bool Ui::inventoryGrouped() const { return true; }

void Ui::setColumnGrouped(bool) {}

bool Ui::columnGrouped() const { return true; }

UiPlacement Ui::defaultHelpPlacement(float yaw) {
	// Devant soi, à hauteur des yeux, bien lisible.
	return {yaw, 0.03f, 1.05f, 0.0013f};
}

void Ui::resetLayout(const UiFrameInput &in) {
	cineCustom = false; // (la disposition des scènes repart de l'automatique)
	d->bagOff = d->bookOff = d->bookTop = d->sheetOff = false;
	// Au départ, tout est dans le plan de l'écran, autour de la vue du donjon. Chaque fenêtre est
	// ensuite indépendante : sa position est notée par rapport au joueur (lacet, tangage, distance),
	// et plus rien ne la lie à l'écran. Unités de travail : fractions de la largeur de l'image entière.
	const float fullW = in.fullW > 0.05f ? in.fullW : 0.05f;
	const float viewH = kSplitViewHeight, viewW = viewH * 176.0f / 144.0f, viewY = kSplitViewLift;
	const float frame = kFrameRim * viewW, top = viewY + viewH * 0.5f;
	auto set = [&](int id, float x, float y, float scale) {
		Vec3 c = in.basePos + rotate(in.screenRot, Vec3{x, y, 0.0f} * fullW);
		Vec3 v = c - in.anchorPos;
		float dist = clampf(length(v), 0.20f, 6.0f);
		UiPlacement &pl = placement[id];
		pl.c = dist;
		pl.b = clampf(asinf(clampf(v.y / dist, -1.0f, 1.0f)), -1.35f, 1.35f);
		pl.a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw);
		pl.scale = clampf(scale * fullW, 0.0004f, 0.02f);
	};
	auto srcW = [&](int id) { int c = d->compOf(id); return c >= 0 && d->comp[c].w ? (float)d->comp[c].w : kSources[id].w; };
	auto srcH = [&](int id) { int c = d->compOf(id); return c >= 0 && d->comp[c].h ? (float)d->comp[c].h : kSources[id].h; };
	auto halfW = [&](int id, float scale) { return srcW(id) * scale * 0.5f; };
	auto halfH = [&](int id, float scale) { return srcH(id) * pixelAspect(id) * scale * 0.5f; };

	// À gauche : le parchemin des sorts (pixels doublés dans la fenêtre recomposée) et la colonne de
	// la boussole, le haut à la hauteur du haut de la vue.
	const float sSpells = 0.0018f, spellsW = 236.0f, spellsH = 244.0f * 1.2f * sSpells;
	set(kPanelSpells, -(viewW * 0.5f + frame + 0.035f + spellsW * sSpells * 0.5f), top - spellsH * 0.5f, sSpells);
	(void)halfW; (void)halfH;
	// Les personnages (et les messages au-dessus) sous la vue, l'inventaire juste dessous.
	placeParty(in);

	// Le clavier vient se poser devant soi, par-dessus le reste.
	Vec3 v = in.basePos - in.anchorPos;
	float screenYaw = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw);
	placement[kPanelKeyboard] = {screenYaw, -29.0f * 3.14159265f / 180.0f, 0.58f, 0.0011f};
	placement[kPanelHelp] = defaultHelpPlacement(screenYaw);
	placed = true;
}

// Gâchette maintenue sur une fenêtre (ou l'écran) : au bout d'un instant, la fenêtre suit le doigt.
// Relâchée avant, c'est un clic ordinaire, joué au relâcher.
void Ui::update(const UiFrameInput &in0, UiFrameOutput &out, SceneState &scene) {
	if (!in0.holdToMove) {
		d->pendPress = false;
		updateFrame(in0, out, scene);
		return;
	}
	static const double kHoldToMove = 0.4;
	UiFrameInput in = in0;
	bool synth = false, startDrag = false;
	if (d->pendPress) {
		if (!in0.triggerDown || !in0.aimValid) {
			d->pendPress = false;
			synth = in0.aimValid;
			in.triggerPressed = synth;
			in.triggerDown = synth;
		} else if ((in0.time - d->pendSince >= kHoldToMove || (in0.time - d->pendSince > 0.08 && length(in0.dir - d->pendDir) > 0.06f)) && !in0.itemHold) { // (1.36 : ou dès que la main tire, de trois degrés et demi)
			d->pendPress = false;
			startDrag = d->pendTarget != -1;
			in.triggerPressed = false;
		} else {
			in.triggerPressed = false;
			in.triggerDown = false;
		}
	} else if (in0.triggerPressed && in0.aimValid && d->drag == -1 && d->resize == -1 && d->lastHoldable) {
		d->pendPress = true;
		d->pendSince = in0.time;
		d->pendTarget = d->lastHoldTarget;
		d->pendT = d->lastHoldT;
		d->pendOffset = d->lastHoldOffset;
		d->pendDir = in0.dir;
		in.triggerPressed = false;
		in.triggerDown = false;
	}
	if (startDrag) {
		d->drag = d->pendTarget;
		d->grabDist = d->pendT;
		d->grabOffset = d->pendOffset;
	}
	// Mode cinéma réglé à la main : la disposition des scènes prend la place de l'autre le temps de
	// l'image (le déplacement, la taille, le grand bloc s'y appliquent tels quels).
	// (plus de disposition à part pendant les scènes : les fenêtres restent à leur place)
	const bool cineSwap = false;
	auto swapCine = [&]() {
		for (int i = 0; i < kUiPanelCount; i++)
			std::swap(placement[i], cinePlacement[i]);
	};
	if (cineSwap)
		swapCine();
	// (1.27.1) La colonne à côté de la scène : une autre place, le temps qu'elle dure.
	const bool sceneCol = in.columnBeside && placed && d->columnView() && !d->partyReplace && in.dispW > 0.05f;
	if ((sceneCol != d->sceneCol || (in.columnHide && d->columnView())) && (d->drag == Impl::kSheetTarget || d->resize == Impl::kSheetTarget))
		d->drag = d->resize = -1;
	if (sceneCol != d->sceneCol) {
		if ((d->drag >= 0 && d->drag < kUiPanelCount && Impl::isBlock(d->drag)) || (d->resize >= 0 && d->resize < kUiPanelCount && Impl::isBlock(d->resize)))
			d->drag = d->resize = -1;
		d->sceneMoved = false;
	}
	if (in.columnHide && d->columnView() && ((d->drag >= 0 && d->drag < kUiPanelCount && Impl::isBlock(d->drag)) || (d->resize >= 0 && d->resize < kUiPanelCount && Impl::isBlock(d->resize))))
		d->drag = d->resize = -1; // (1.28 : elle disparaît, on ne la tient plus)
	const UiPlacement own[3] = {placement[kPanelParty], placement[kPanelInventory], placement[kPanelSpells]};
	const bool ownBag = d->bagOff, ownBook = d->bookOff;
	if (sceneCol) {
		if (!d->sceneMoved)
			d->sceneColumn(in, own[0]);
		d->sceneCol = true;
		placement[kPanelParty] = d->scenePl;
		d->bagOff = d->bookOff = false;
	}
	d->sceneCol = sceneCol;
	updateFrame(in, out, scene);
	if (sceneCol) {
		if (d->drag == kPanelParty || d->resize == kPanelParty)
			d->sceneMoved = true; // (déplacée pendant la scène : pour cette scène seulement)
		d->scenePl = placement[kPanelParty];
		placement[kPanelParty] = own[0];
		placement[kPanelInventory] = own[1];
		placement[kPanelSpells] = own[2];
		d->bagOff = ownBag;
		d->bookOff = ownBook && !in.scrollGift;
	}
	if (cineSwap)
		swapCine();
	// (la première fenêtre du jeu saisie pendant une scène : la disposition des scènes part de ce
	// qu'on voit)
	if (false && in.cinemaOn && !cineCustom && ((d->drag >= 0 && d->drag < kPanelKeyboard) || (d->resize >= 0 && d->resize < kPanelKeyboard))) {
		// (de là où chacune est montrée : le grand bloc garde des places notées autrement)
		for (int i = 0; i < kUiPanelCount; i++) {
			cinePlacement[i] = placement[i];
			const Vec3 v = d->shownC[i] - in.anchorPos;
			const float len = length(v);
			if (i < kPanelKeyboard && len > 0.2f) {
				cinePlacement[i].c = clampf(len, 0.20f, 6.0f);
				cinePlacement[i].b = clampf(asinf(clampf(v.y / len, -1.0f, 1.0f)), -1.35f, 1.35f);
				cinePlacement[i].a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw - in.cinemaYaw);
			}
		}
		cineCustom = true;
		out.layoutChanged = true;
	}
	if (startDrag)
		out.grabbed = true;
	if (synth)
		out.gameClick = out.pointerValid && out.buttonsToGame;
	out.pressPending = d->pendPress;
}


} // namespace lolvr

// lol-vr — interface détachée : chaque image — la pose des fenêtres, la visée du doigt, les clics, ce que la scène dessine.

#include "ui_impl.h"
#include "model3d.h"
#include "tips.h"

namespace lolvr {

namespace {

// Garde un panneau dans la bibliothèque : au-dessus du plancher, devant les murs.
Vec3 clampToRoom(const UiFrameInput &in, Vec3 c, float hw, float hh) {
	Quat q = quatYaw(in.roomYaw);
	Vec3 p = rotate(conjugate(q), c - in.roomPos);
	float mx = fmaxf(0.0f, kRoomHalfX - 0.40f - hw * 0.8f);
	p.x = clampf(p.x, -mx, mx);
	p.z = clampf(p.z, kRoomFrontZ + 0.12f, kRoomBackZ - 0.25f);
	float lo = hh + 0.04f, hi = kRoomHeight - hh - 0.06f;
	if (hi < lo)
		hi = lo;
	p.y = clampf(p.y, lo, hi);
	return rotate(q, p) + in.roomPos;
}

} // namespace

// (1.5.3) Une image de l'interface, en étapes : Ui::updateFrame en était une seule fonction de 1 900 lignes.
// Ce que les étapes se passent est rangé ici ; le reste est local à chacune.
struct Ui::Frame {
	Ui &ui;
	Impl *d;
	const UiFrameInput &in;
	UiFrameOutput &out;
	SceneState &scene;
	UiPlacement (&placement)[kUiPanelCount];
	bool &placed;
	bool &cineCustom;
	Frame(Ui &u, const UiFrameInput &i, UiFrameOutput &o, SceneState &s)
	    : ui(u), d(u.d), in(i), out(o), scene(s), placement(u.placement), placed(u.placed), cineCustom(u.cineCustom) {}

	static constexpr int kHandleScreen = kUiPanelCount, kHandleCount = kUiPanelCount + 1;
	enum { kHitNone, kHitHandle, kHitPanel, kHitScreen, kHitCorner, kHitWrist, kHitButton, kHitIcon, kHitStem, kHitTip, kHitSheet, kHitControl };
	enum { kBtnExpand = 0, kBtnSort, kBtnUp, kBtnDown, kBtnBag, kBtnBook, kBtnCompass, kBtnPlate, kBtnRowLeft, kBtnRowRight, kBtnBagSize, kBtnBagSort, kBtnCount }; // les boutons de l'inventaire et du livre de sorts

	// 0. préparation
	bool visible[kUiPanelCount];
	bool wristIcons = false, gearLeft = false, gearButtonsValid = false;
	bool menuInScreen = false; // (1.13)
	bool keyboardWrist = false; // (1.15) le clavier au-dessus du menu du jeu, au bras
	bool menuSet = false, noticeSet = false; // (1.27.3) leur place est connue
	bool helpWrist = false, noticeWrist = false, menuWrist = false, atlasWrist = false;
	Vec3 screenR, screenU, screenN;
	Quat screenInv;
	float screenDist = 0.0f;
	// 2. pose des fenêtres
	Quad content[kUiPanelCount], handle[kUiPanelCount + 1];
	float panelDist[kUiPanelCount];
	Quad frameQ, invTabsQ; // (invTabsQ : l'inventaire seul et ses onglets, pour ses coins)
	bool frameVis = false;
	float blockThin = 0.0f;
	Quad bagQ;                     // … le sac et ses boutons, dessus et dessous
	bool bagVis = false;
	Quad dotQ;                     // … et ses huit points, quand il ne montre qu'une colonne
	bool dotVis = false;
	Quad btnQ[kBtnCount];
	bool btnVis[kBtnCount] = {};
	bool gearVisible = false, floppyVisible = false, undoVisible = false;
	Quad gearQ, menuQ, floppyQ, undoQ;
	bool palmVisible = false;
	Quad palmQ;
	int stripFirst = 0;  // (1.25.1) la première icône de la bande du bras : sans la boussole quand la colonne la montre
	int plateHead = 0;   // (1.33) … et celle du livre collé au-dessus
	int plateScroll = 0; // (1.25) la hauteur du livre ouvert sur la plaque, en pixels du jeu
	Quad stripQ;
	bool stripVisible = false;
	Quad tagQ[2];          // (1.28) les étiquettes des vraies manettes
	bool tagVis[2] = {false, false};
	Vec3 helpShift{0, 0, 0};  // (1.34) les boutons de la page, sous son milieu
	Vec3 ctlC[2];          // les manettes, à prendre pour les tourner
	float ctlR = 0.0f;
	Quad sheetQ;           // (1.33) la fiche d'un personnage, à part
	bool sheetVis = false;
	Quad noticeQ;
	Quad tipQ;             // (1.9) l'invitation de l'engrenage, ou une astuce
	bool tipVisible = false, tipHot = false, tipBeside = false; // (beside : posée à côté du sac ou de l'atlas)
	Quad screenQuad;
	Quad stemQ[2];
	bool stemOn[2] = {false, false};
	float cornerMargin[kUiPanelCount + 1];
	bool tabHot = false;  // le doigt est sur le bandeau du livre de sorts
	bool atlasHot = false; // … ou sur celui de l'atlas
	int invHot = -1;       // … ou sur une case de la fenêtre d'inventaire
	int hotButton = -1;    // … ou sur un bouton hors des fenêtres
	// 3. visée
	int hitKind = kHitNone, hitIndex = -1;
	int cornerTarget = -1;
	float cornerSx = 1.0f, cornerSy = 1.0f, cornerK = 1.0f;
	float bestT = 1e9f, hx = 0, hy = 0; // le plus proche touché : distance, point (-1..1)
	bool screenHitOk = false;
	float screenU01 = 0, screenV01 = 0, screenZ = 0;
	float handleGlow[kUiPanelCount + 1];

	void prepare();  // 0. les fenêtres de l'application redessinées, ce qui est visible, les bras
	void dragHeld(); // 1. poignée tenue : l'objet suit le rayon du doigt
	void place();    // 2. pose des panneaux et de leurs poignées
	void setPlace(int id, Vec3 c); // la place retenue d'une fenêtre, d'après son milieu
	bool stickTo(int id, Quad &q); // (1.37) une fenêtre contre un bord de l'écran du jeu
	bool pieceFree(int id, bool &off, Vec3 dock, float reach); // (1.26) sac ou livre : décollé de la colonne ?
	void placeTip(); // (la note d'une astuce)
	void columnFade(); // (1.28) la colonne devant le bouton d'une porte, ou pendant une scène
	float columnAlpha() const { return (1.0f - d->doorFade) * (1.0f - d->hideFade); }
	void fade();     // (1.23) les fenêtres qui s'effacent devant ce que l'on regarde
	void aim();      // 3. que vise le doigt ?
	void click();    // 3 bis. ce que font la gâchette, le doigt sur le clavier, les boutons
	void draw();     // 4. ce que la scène doit dessiner

	static bool isPanel(int target) { return target >= 0 && target < kUiPanelCount; }
	void placeParty(const UiFrameInput &i) { ui.placeParty(i); }
	void addProfile(const std::string &name, const uint8_t *fns) { ui.addProfile(name, fns); }
	void selectProfile(const std::string &name) { ui.selectProfile(name); }
	void onWrist(Quad &q, float hw, float hh, bool map = false);
	void onScreen(Quad &q, float w, float h); // (1.13)
	bool handleShown(int i);
	const Quad &targetQuad(int target);
	float targetMargin(int target);
};

void Ui::updateFrame(const UiFrameInput &in, UiFrameOutput &out, SceneState &scene) {
	Frame f(*this, in, out, scene);
	f.prepare();
	f.dragHeld();
	f.place();
	f.aim();
	f.click();
	f.draw();
}

	// (1.2) Voir wristWindow : sur le milieu du bras, le bord côté main au poignet, à la hauteur de la tige.
void Ui::Frame::onWrist(Quad &q, float hw, float hh, bool map) {
	const WristWindow w = wristWindow(map ? d->mapArmPos : d->gearArmPos, map ? d->mapArmRot : d->gearArmRot, in.headPos, hw, hh,
	                                  map ? d->wristMapLift : d->wristMenuLift, d->wristAdj[map ? 1 : 0]);
	q.hw = hw;
	q.hh = hh;
	q.r = w.r;
	q.u = {0, 1, 0};
	q.c = w.c;
}

// (1.13) Une page (w x h pixels) posée dans l'écran du jeu, aussi grande qu'il le permet, juste devant sa vitre (celle
// du moniteur est bombée).
void Ui::Frame::onScreen(Quad &q, float w, float h) {
	const float k = 0.97f * fminf(in.dispW / w, in.dispH / h) * 0.5f;
	q.hw = w * k;
	q.hh = h * k;
	q.r = screenR;
	q.u = screenU;
	// (1.18 : devant les bords d'un écran courbé, qui viennent vers le joueur)
	const float bow = in.curveRadius > 0.05f && !in.cinemaOn ? q.hw * q.hw / (2.0f * in.curveRadius) : 0.0f;
	q.c = in.screenPos + screenN * (in.crt ? 0.034f * in.dispW : 0.012f + bow);
}

bool Ui::Frame::handleShown(int i) {
	if (in.holdToMove)
		return false;
	if (i == kHandleScreen)
		return !in.screenHidden && !in.screenLocked && !in.screenOnWrist;
	if ((d->grouped() || d->columnView()) && i != kPanelParty && Impl::isBlock(i))
		return false;
	if ((i == kPanelKeyboard && keyboardWrist) || (i == kPanelAtlas && atlasWrist) || (i == kPanelHelp && (helpWrist || menuInScreen))) // (0.94 : au poignet, elle suit la main)
		return false;
	return visible[i];
}

const Quad &Ui::Frame::targetQuad(int target) {
	return target == Impl::kScreenTarget ? screenQuad : target == Impl::kSheetTarget ? sheetQ : target == Impl::kWristMenuTarget ? menuQ : target == Impl::kWristNoticeTarget ? noticeQ : target == kPanelParty && frameVis ? frameQ : target == kPanelInventory && bagVis ? bagQ : target == kPanelInventory && btnVis[kBtnExpand] ? invTabsQ : content[target];
}

float Ui::Frame::targetMargin(int target) {
	if (target == Impl::kScreenTarget)
		return cornerMargin[kUiPanelCount];
	if (target == Impl::kWristMenuTarget || target == Impl::kWristNoticeTarget || target == Impl::kSheetTarget)
		return 0.006f;
	const Quad &q = targetQuad(target);
	return fminf(cornerMargin[target], fmaxf(0.12f * fminf(q.hw, q.hh), 0.002f)); // (petite fenêtre, petit coin)
}

void Ui::Frame::prepare() {
	out = UiFrameOutput();
	// Mode développeur : la liste, la note et l'état du rapport, tels que l'application les tient.
	if (in.freshAsked != d->freshAsked) {
		d->freshAsked = in.freshAsked;
		d->menuDirty = true;
	}
	if (in.devMode != d->devMode) {
		d->devMode = in.devMode;
		d->menuDirty = true;
		if (!in.devMode && d->noticeKind >= 2)
			d->noticeOpen = false;
	}
	if (d->noticeOpen && d->noticeKind >= 2) {
		if (d->noticeKind == 4) {
			d->testTitle = in.testTitle;
			d->testPlace = in.testPlace;
			d->testSave = in.testSave;
			d->testTodo = in.testTodo;
			d->testSee = in.testSee;
			d->testStatus = in.testStatus;
			d->testAnswer = in.testAnswer;
			d->testEnd = in.testEnd;
		}
		std::string sig = in.testTitle + "\x01" + in.testPlace + "\x01" + in.testTodo + "\x01" + in.testStatus + "\x01" + std::to_string(in.testAnswer) + "\x01" + in.devNote + "\x01" + in.devName + "\x01" + std::to_string(d->devFocus) + "\x01" + in.devStatus + "\x01" + std::to_string(d->devTicket);
		if (sig != d->devSig) {
			d->devSig = sig;
			d->noticeDirty = true;
		}
	}
	d->devNote = in.devNote;
	d->devName = in.devName;
	d->devStatus = in.devStatus;
	out.devFocus = d->devFocus;
	out.devTicket = d->devTicket;
	out.devReportOpen = d->noticeOpen && d->noticeKind == 3;
	for (int i = 0; i < SceneState::kMaxPanels; i++)
		scene.panels[i].visible = false;
	for (int i = 0; i < SceneState::kMaxHandles; i++)
		scene.handles[i].visible = false;
	if (d->kbDirty)
		d->renderKeyboard();
	// L'aide fermée : retour à l'aide, nom abandonné, changements non enregistrés oubliés.
	if (d->helpWasOpen && !in.helpOpen) {
		d->helpMode = 0;
		d->helpDirty = d->helpDirty || d->helpPage != 0;
		d->helpPage = 0;
		if (d->naming) {
			d->naming = false;
			out.action = kUiActionCloseKeyboard;
		}
		if (d->draftChanged())
			d->selectProfileIndex(d->activeProfile);
	}
	d->helpWasOpen = in.helpOpen;
	// Le nom en cours : le clavier refermé l'abandonne.
	if (d->naming) {
		if (in.keyboardOpen)
			d->namingKbSeen = true;
		else if (d->namingKbSeen) {
			d->naming = false;
			d->editDirty = true;
		}
	}
	// (1.8) Les lignes des fenêtres (barrette, coin) seulement s'il y a des fenêtres : pas avec tout le jeu sur
	// un écran, ni avec la barre classique
	if ((in.split && !d->classicBar()) != d->helpWindows) {
		d->helpWindows = !d->helpWindows;
		d->helpDirty = true;
	}
	// (1.27.2) Un bouton dont la ligne est sur l'autre page : la page tourne. (Pas la gâchette ni les joysticks : ils
	// servent à lire et à cliquer.)
	if (in.helpOpen && d->helpMode == 0 && !d->helpDirty && d->helpTex && (in.heldButtons & ~d->helpHeldWas & d->helpOther)) {
		d->helpPage ^= 1;
		d->helpDirty = true;
	}
	{ // (1.34) les vraies manettes sont là : la page n'est plus que ses boutons
		const bool bar = in.helpOpen && !in.chooserOpen && d->helpMode == 0 && d->helpPage == 0 && in.controllerKnown[0] && in.controllerKnown[1];
		const bool icons = in.helpOpen && d->helpPage == 1 && in.controllerKnown[0] && in.controllerKnown[1];
		if (icons != d->helpIcons) {
			d->helpIcons = icons;
			d->helpDirty = true;
		}
		if (bar != d->helpBar) {
			d->helpBar = bar;
			d->helpDirty = true;
		}
		if (!in.helpOpen) {
			d->ctlGrab = -1;
			d->ctlTurn[0] = d->ctlTurn[1] = Quat{0, 0, 0, 1};
		}
	}
	// (1.8.1 : seulement ouverte ; fermée, elle se redessinait au début et à la fin de chaque scène)
	if (in.helpOpen && (d->helpDirty || !d->helpTex))
		d->renderHelp();
	// (1.8.3) Le dernier bouton appuyé allume sa ligne, tant qu'il est tenu et un tiers de seconde après (un appui
	// bref se voit). Déjà tenu à l'ouverture (la gâchette qui l'a ouverte) : non.
	if (!in.helpOpen) {
		d->helpLit = 0;
	} else {
		const uint32_t fresh = in.heldButtons & ~d->helpHeldWas;
		for (const Impl::HelpRow &r : d->helpRows)
			if (r.held & fresh)
				d->helpLit = r.held;
		if (d->helpLit & in.heldButtons)
			d->helpLitUntil = in.time + 0.35;
		else if (in.time > d->helpLitUntil)
			d->helpLit = 0;
	}
	d->helpHeldWas = in.heldButtons;
	if (d->helpMode == 1 && (d->editDirty || !d->editTex))
		d->renderEditor();
	if (d->helpMode == 2 && in.helpOpen && (d->tipListDirty || !d->tipListTex))
		d->renderTipList();
	if (!d->gearTex || d->btnBgDirty) {
		d->btnBgDirty = false;
		if (d->colBtnTex)
			d->makeColumnButtons(); // (la terre cuite du jeu vient d'être relevée)
		d->helpDirty = true; // (1.8 : ses icônes)
		d->renderGear();
	}
	if (in.keyboardOpen != d->menuKeyboard) {
		d->menuKeyboard = in.keyboardOpen;
		d->menuDirty = true;
	}
	if (d->calibratedShown && in.time - d->calibratedAt > 1.5) {
		d->calibratedShown = false;
		d->menuDirty = true;
	}
	if (d->menuDirty || !d->menuTex)
		d->renderMenu();
	if (d->noticeOpen && (d->noticeDirty || !d->noticeTex))
		d->renderNotice();
	if (in.gearHint && (d->hintDirty || !d->hintTex || d->hintPending != in.modePending || d->hintOnArm != (d->dungeonMode || d->windowsOn() || in.modePending))) {
		d->hintPending = in.modePending;
		d->renderHint();
	}
	if (in.subtitles != d->subtitles) { // (1.33)
		d->subtitles = in.subtitles;
		d->chooserDirty = true;
	}
	if (in.chooserOpen && (d->chooserDirty || !d->chooserTex))
		d->renderChooser();
	d->pressFlash -= in.dt;

	// Tant que la disposition n'est pas établie (écran pas encore placé), aucun panneau.
	for (int i = 0; i <= kPanelSpells; i++)
		visible[i] = placed && in.split;
	if (d->classicBar()) // (la ligne d'objets est dans la barre du bas)
		visible[kPanelInventory] = false;
	// (0.96) Mode immersif, la carte flottante ou au poignet : la lampe, l'atlas, la boussole et la
	// bourse deviennent des boutons des poignets, et la colonne quitte l'interface.
	d->readStrip(in);
	d->readCompass(in);
	// (0.98) Sur les bras : en mode immersif, et en réalité mixte vue Fenêtres (l'engrenage, la disquette et
	// le ZZZ seulement) ; rien en mode classique ni en réalité mixte PC 486 ou grand écran (tout est à l'écran).
	// (1.13 : la vue Fenêtres aussi en classique, comme en réalité mixte)
	const bool armsOn = d->dungeonMode || d->windowsOn();
	// (1.5) Aussi en mode classique, l'interface séparée du jeu : la colonne (boussole, atlas, lanterne, bourse)
	// sur le bras, comme en immersif.
	// (1.6) Aussi avec la carte classique : l'atlas du bras ouvre alors la carte du jeu (son clic, comme
	// dans la colonne) ; avant, la colonne restait dans l'interface.
	wristIcons = (d->dungeonMode ? armsOn : true) && placed && in.split && !d->classicBar() && d->stripRead;
	// La colonne de la boussole, détachée du livre de sorts
	visible[kPanelColumn] = placed && in.split && !d->classicBar() && !wristIcons;
	// (0.98) La fiche d'un personnage couvre la colonne dans le jeu : sa fenêtre à part, éteinte, faisait une
	// barre noire à côté de l'écran (interface en fenêtres) ; elle s'efface le temps de la fiche.
	// (1.17 : dans l'interface regroupée aussi ; ses icônes restent sur le bras, sans clic, comme sous la fiche du jeu)
	if (in.compassBlank)
		visible[kPanelColumn] = false;
	if (visible[kPanelColumn])
		d->compose(kCompColumn, in);
	if (visible[kPanelParty]) {
		d->compose(kCompParty, in);
		if (d->partyReplace) { // l'interface vient de changer : la fenêtre à sa place par défaut
			d->partyReplace = false;
			placeParty(in);
			out.layoutChanged = true;
		}
	}
	// (1.26) Le livre de sorts apparaît dans l'histoire : ouvert d'office, à sa place, pour qu'on le voie se former.
	if (in.scrollGift && !d->scrollGift && d->columnView()) {
		d->colBook = true;
		d->bookOff = d->bookTop = false;
	}
	d->scrollGift = in.scrollGift;
	if (in.scrollGift)
		d->giftUntil = in.time + 1.0; // (la pierre l'attend un instant : le jeu met un moment à le compter)
	if (d->columnView()) { // (1.24 : fermés, tant qu'un bouton de la colonne ne les ouvre pas)
		visible[kPanelInventory] = visible[kPanelInventory] && d->colBag > 0 && in.invRgb;
		visible[kPanelSpells] = visible[kPanelSpells] && d->colBook;
	}
	out.colBag = d->columnView() ? d->colBag : 0;
	out.colBook = d->columnView() && d->colBook;
	if (visible[kPanelInventory])
		d->compose(kCompInv, in);
	// (1.10.2) Le livre de sorts que le jeu ne montre pas encore : rien à voir, mais sa place arrêtait le pointeur (une feuille au
	// sol, à gauche, ne se prenait plus).
	if (in.spellsNone && !d->classicBar())
		visible[kPanelSpells] = false;
	if (visible[kPanelSpells])
		d->compose(kCompSpells, in);
	// L'atlas : quand le groupe a la carte (et le réglage le montre).
	visible[kPanelAtlas] = placed && in.split && in.atlasOn && !in.cinemaOn && in.map && in.map->available && in.map->rgb;
	// (0.96) La main de l'engrenage (la gauche d'un droitier) porte les fenêtres du poignet : la carte,
	// les menus. Elles montent du poignet, tournées vers les yeux, le haut vers le ciel.
	gearLeft = !d->leftHanded;
	const bool gearHandValid = armsOn && (gearLeft ? in.wristValid : in.palmValid);
	// (1.17) L'engrenage, la disquette et le ZZZ aussi : rien sur les bras quand l'écran entier du jeu est là (grand
	// écran, PC 486), où tout est déjà ; le bouton menu de la manette ouvre le menu, et les réglages VR avec.
	gearButtonsValid = gearHandValid || (in.modePending && (gearLeft ? in.wristValid : in.palmValid)); // (1.21 : le premier choix, dans toutes les vues)
	if (!armsOn)
		d->wristHave = false; // (0.98 : rien sur les bras, les menus devant)
	if (gearHandValid) {
		d->gearArmPos = gearLeft ? in.wristPos : in.palmPos;
		d->gearArmRot = gearLeft ? in.wristRot : in.palmRot;
		d->wristHave = true;
	}
	// (1.0) La carte, au-dessus de l'autre bras (le droit d'un droitier), celui des icônes et de l'atlas.
	const bool mapHandValid = armsOn && (gearLeft ? in.palmValid : in.wristValid);
	if (!armsOn)
		d->mapHave = false;
	if (mapHandValid && d->resize != kPanelAtlas) { // (1.10 : un coin tenu, la carte ne suit plus le bras — c'est souvent lui qui vise)
		d->mapArmPos = gearLeft ? in.palmPos : in.wristPos;
		d->mapArmRot = gearLeft ? in.palmRot : in.wristRot;
		d->mapHave = true;
	}
	// Les menus au poignet : le menu des réglages VR, ses fenêtres (crédits, liste de contrôle), l'aide
	// des manettes, un menu du jeu montré seul. (Le rapport reste devant, avec le clavier.)
	// (1.27.1 : plus la page des contrôles : en grand, devant soi, avec les manettes et leurs étiquettes)
	helpWrist = false;
	noticeWrist = d->wristHave && d->noticeOpen && d->noticeKind == 1;
	menuWrist = d->wristHave && d->menuOpen;
	// (1.13) Sans fenêtres aux bras (le grand écran, le PC 486), ces mêmes menus se posent dans l'écran, à sa taille,
	// comme le menu du jeu ; avant, ils flottaient dans le vide devant le joueur.
	menuInScreen = !armsOn && placed && !in.chooserOpen && !in.screenHidden && in.dispW > 0.05f && in.dispH > 0.05f;
	// (0.94) La carte au-dessus du poignet : quand la manette est suivie, et pas sous un menu (il prend sa place).
	atlasWrist = d->mapWrist != 0 && armsOn;
	if (atlasWrist && !mapHandValid) // (1.0 : sur l'autre bras que les menus, elle reste avec eux)
		visible[kPanelAtlas] = false;
	if (visible[kPanelAtlas]) {
		if (placement[kPanelAtlas].c < 0.19f) // (une disposition d'avant l'atlas)
			d->placeAtlas(placement);
		d->composeAtlas(in);
	}
	// (1.9.2 : ici, quand on sait si l'atlas est sur le bras ; avant, la note disait toujours « sous la boussole »)
	if (in.tipId >= 0 && !in.gearHint)
		d->renderTip(in.tipId, in.spellsMany, wristIcons);
	visible[kPanelKeyboard] = placed && in.keyboardOpen;
	visible[kPanelHelp] = placed && (in.helpOpen || in.chooserOpen);
	if (!in.helpOpen || d->helpMode != 1)
		d->dropSlot = -1;
	if (in.menuHide && !d->columnView()) // (1.31 ; la colonne, elle, s'efface : columnFade)
		for (int i : {(int)kPanelParty, (int)kPanelInventory, (int)kPanelSpells, (int)kPanelColumn})
			visible[i] = false;
	d->chooserHot = -1;
	d->helpHot = d->editHot = -1;

	screenR = rotate(in.screenRot, {1, 0, 0});
	screenU = rotate(in.screenRot, {0, 1, 0});
	screenN = rotate(in.screenRot, {0, 0, 1});
	screenInv = conjugate(in.screenRot);
	screenDist = length(in.screenPos - in.anchorPos);
	if (screenDist < 0.3f)
		screenDist = 0.3f;
}

void Ui::Frame::dragHeld() {
	// --- 1. Poignée tenue : l'objet suit le rayon du doigt ---
	if (d->drag != -1) {
		bool gone = (isPanel(d->drag) && !visible[d->drag]) || (d->drag == Impl::kSheetTarget && !in.sheetRgb);
		if (!in.triggerDown || !in.aimValid || gone) {
			d->drag = -1;
			out.released = true;
			out.layoutChanged = true;
		} else {
			d->grabDist = clampf(d->grabDist * expf(in.stickY * 1.3f * in.dt), 0.20f, 6.0f);
			Vec3 c = in.tip + in.dir * d->grabDist + d->grabOffset;
			out.dragging = true;
			if (d->drag == Impl::kScreenTarget) {
				out.screenDragging = true;
				out.screenCenter = c;
				out.screenZoom = expf(in.stickX * 0.9f * in.dt);
			} else {
				UiPlacement &pl = d->drag == Impl::kSheetTarget ? d->sheetPl : placement[d->drag];
				const UiPlacement before = pl;
				Vec3 v = c - in.anchorPos;
				pl.c = clampf(length(v), 0.20f, 6.0f);
				pl.b = clampf(asinf(clampf(v.y / pl.c, -1.0f, 1.0f)), -1.35f, 1.35f);
				pl.a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw - 0.0f);
				pl.scale = clampf(pl.scale * expf(in.stickX * 0.9f * in.dt), 0.0004f, 0.02f);
				// (1.10) Tournée vers les yeux d'où ils sont maintenant : elle regardait la place du dernier
				// recentrage, et il fallait la monter très haut pour la voir droite.
				if (length(in.headPos - in.anchorPos) < 0.8f)
					pl.eye = in.headPos - in.anchorPos;
				// Le grand bloc (sorts, personnages, inventaire, colonne) bouge d'une pièce : on déplace les
				// personnages d'autant, les autres se reposent autour d'eux.
				// (1.26 : dans la colonne, le sac et le livre se décollent : seuls les personnages la déplacent)
				if (d->grouped() && !d->classicBar() && d->drag != kPanelParty && Impl::isBlock(d->drag)) {
					UiPlacement &pp = placement[kPanelParty];
					pp.a = wrapAngle(pp.a + (pl.a - before.a));
					pp.b = clampf(pp.b + (pl.b - before.b), -1.35f, 1.35f);
					pp.c = clampf(pp.c * pl.c / before.c, 0.20f, 6.0f);
					pp.scale = clampf(pp.scale * pl.scale / before.scale, 0.0004f, 0.02f);
					pp.eye = pl.eye;
				}
			}
		}
	}
	// Coin tenu : relâché ?
	if (d->resize != -1) {
		bool gone = (isPanel(d->resize) && !visible[d->resize]) || (d->resize == Impl::kWristMenuTarget && !menuWrist) || (d->resize == Impl::kWristNoticeTarget && !noticeWrist) || (d->resize == Impl::kSheetTarget && !in.sheetRgb);
		if (!in.triggerDown || !in.aimValid || gone) {
			d->resize = -1;
			out.released = true;
			out.layoutChanged = true;
		}
	}

}

void Ui::Frame::setPlace(int id, Vec3 c) {
	UiPlacement &pl = placement[id];
	const Vec3 v = c - in.anchorPos;
	pl.c = clampf(length(v), 0.20f, 6.0f);
	pl.b = clampf(asinf(clampf(v.y / pl.c, -1.0f, 1.0f)), -1.35f, 1.35f);
	// (disposition des scènes : le lacet est relatif à l'écran courbe)
	pl.a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw - 0.0f);
}

// (1.26) Tenus de la gâchette, le sac et le livre se décollent en s'éloignant de leur place, et s'y recollent en s'en
// approchant : on le voit et on le sent avant de lâcher.
bool Ui::Frame::pieceFree(int id, bool &off, Vec3 dock, float reach) {
	if (d->sceneCol)
		return false; // (1.27.1 : pendant une scène, tout tient ensemble)
	if (d->drag == id) {
		const bool was = off;
		// (vu des yeux : plus près ou plus loin, il compte comme posé là où on le voit)
		// (là où la main le tient : une pièce trop basse est retenue par le sol, sa place ne l'est pas)
		const UiPlacement &pl = id == Impl::kSheetTarget ? d->sheetPl : placement[id];
		const Vec3 v = in.anchorPos + directionFor(in.anchorYaw + pl.a, pl.b) * pl.c - in.headPos;
		off = length(v) < 0.05f || length(v * (length(dock - in.headPos) / length(v)) - (dock - in.headPos)) > reach * (was ? 0.9f : 1.0f);
		if (off != was) {
			out.snapped = true;
			out.layoutChanged = true;
		}
	}
	return off;
}

// (1.37) En classique et en réalité mixte : tenue près d'un bord de l'écran du jeu (vue des yeux), une fenêtre s'y colle, dans son
// plan, le long de sa courbe ; elle le suit ensuite quand il bouge ou change de taille. Tirée plus loin, elle se décolle.
bool Ui::Frame::stickTo(int id, Quad &q) {
	Impl::Stick &st = d->stick[id];
	const bool can = id == kPanelParty || d->pieceOff(id == kPanelInventory ? 1 : id == kPanelSpells ? 2 : -1) || (id == kPanelAtlas && !atlasWrist);
	if (!can || d->dungeonMode || !in.split || in.crt || in.cinemaOn || in.screenHidden || in.screenOnWrist || d->sceneCol || d->classicBar() || in.fullW < 0.05f)
		return false;
	UiPlacement &pl = placement[id];
	const float W = in.dispW * 0.5f, T = in.dispH * 0.5f, rim = in.screenFrameless ? 0.004f : kFrameRim * in.dispW, gap = rim + 0.008f * in.dispW;
	const float under = gap + (id != kPanelParty || d->columnView() ? 0.11f * in.dispW : 0.0f); // (la ligne de messages est sous l'écran ; le bloc des personnages a la sienne)
	float ex[4] = {q.hw, q.hw, q.hh, q.hh};
	if (id == kPanelParty)
		for (int k = 0; k < 4; k++)
			ex[k] = d->partyEx[k] * q.hw;
	if (d->drag == id) {
		const Vec3 v = q.c - in.headPos;
		const float den = dot(v, screenN), t = fabsf(den) > 1e-3f ? dot(in.screenPos - in.headPos, screenN) / den : 0.0f;
		int side = 0;
		if (t > 0.15f && t < 8.0f) {
			const Vec3 h = in.headPos + v * t - in.screenPos;
			const float x = dot(h, screenR), y = dot(h, screenU);
			const bool tall = y - ex[3] * t < T && y + ex[2] * t > -T, wide = x - ex[0] * t < W && x + ex[1] * t > -W;
			const float far[4] = {tall ? fabsf(x + ex[1] * t + W + gap) : 1e9f, tall ? fabsf(x - ex[0] * t - W - gap) : 1e9f, wide ? fabsf(y - ex[3] * t - T - gap) : 1e9f, wide ? fabsf(y + ex[2] * t + T + under) : 1e9f};
			float best = 1.0f;
			for (int k = 0; k < 4; k++) {
				const float near = far[k] / (in.dispW * (st.side == k + 1 ? 0.13f : 0.09f));
				if (near < best) {
					best = near;
					side = k + 1;
				}
			}
			if (side) {
				// (le long du bord, elle s'aligne sur un coin ou au milieu quand elle en est tout près)
				const bool lr = side <= 2;
				const float lo = (lr ? ex[3] : ex[0]) * t, hi = (lr ? ex[2] : ex[1]) * t, edge = (lr ? T : W) + rim, along = lr ? y : x;
				float off = along, pull = 0.03f * in.dispW;
				for (float to : {edge - hi, -edge + lo, (lo - hi) * 0.5f})
					if (fabsf(along - to) < pull) {
						pull = fabsf(along - to);
						off = to;
					}
				st.off = off / in.fullW;
				st.scale = pl.scale * t / in.fullW;
			}
		}
		if (side != st.side) {
			st.side = side;
			out.snapped = true;
			out.layoutChanged = true;
			if (id == kPanelParty && d->columnView() && (side == 1 || side == 2) && d->bagRight != (side == 2)) { // (le sac s'ouvre vers l'extérieur)
				d->bagRight = side == 2;
				d->comp[kCompInv].key = -1;
			}
		}
	} else if (d->resize == id) {
		st.scale = pl.scale / in.fullW;
	}
	if (!st.side || !(st.scale > 0.0f))
		return false;
	const float scale = clampf(st.scale * in.fullW, 0.0004f, 0.02f), k = scale / pl.scale, R = in.curveRadius;
	q.hw *= k;
	q.hh *= k;
	for (float &e : ex)
		e *= k;
	const float off = st.off * in.fullW;
	const bool lr = st.side <= 2;
	const float sgn = st.side == 1 || st.side == 4 ? -1.0f : 1.0f;
	const float at = lr ? sgn * W : off, ang = R > 0.05f ? atanf(at / R) : 0.0f;
	Vec3 p = R > 0.05f ? cinemaPoint(R, ang, 0.0f) : Vec3{at, 0, 0};
	const Vec3 side = {cosf(ang), 0, sinf(ang)};
	if (lr) {
		p = p + side * (sgn * (gap + ex[st.side == 2 ? 0 : 1]));
		p.y = off;
	} else {
		p.y = st.side == 3 ? T + gap + ex[3] : -(T + under + ex[2]);
	}
	q.c = in.screenPos + rotate(in.screenRot, p);
	q.r = rotate(in.screenRot, side);
	q.u = screenU;
	if (d->drag != id) {
		setPlace(id, q.c);
		pl.scale = scale;
		pl.eye = in.headPos - in.anchorPos;
	}
	return true;
}

void Ui::Frame::place() {
	// --- 2. Pose des panneaux et de leurs poignées ---
	// (1.10) Recentré : les fenêtres regardent de nouveau la place du joueur.
	if (length(in.anchorPos - d->eyeAnchor) > 0.02f) {
		d->eyeAnchor = in.anchorPos;
		for (int i = 0; i < kUiPanelCount; i++)
			placement[i].eye = {0, 0, 0};
	}
	// Poignées : une par panneau, puis celle de l'écran.
	for (int i = 0; i < kUiPanelCount; i++) {
		const UiPlacement &pl = placement[i];
		Quad &q = content[i];
		q.c = in.anchorPos + directionFor(in.anchorYaw + pl.a, pl.b) * pl.c;
		float scale = pl.scale;
		const int ci = d->compOf(i);
		float sw = ci >= 0 && d->comp[ci].w ? (float)d->comp[ci].w : kSources[i].w, sh = ci >= 0 && d->comp[ci].h ? (float)d->comp[ci].h : kSources[i].h;
		if (i == kPanelHelp && in.chooserOpen)
			sh = (float)kChooserH;
		else if (i == kPanelHelp && d->helpBar)
			sh = (float)Impl::kBarH;
		q.hw = sw * scale * 0.5f;
		q.hh = sh * pixelAspect(i) * scale * 0.5f;
		if (in.roomClamp)
			q.c = clampToRoom(in, q.c, q.hw, q.hh);
		// Chaque panneau est tourné vers le joueur.
		Vec3 v = q.c - in.anchorPos;
		float dist = length(v);
		if (dist < 0.15f) {
			q.c = in.anchorPos + (dist > 1e-4f ? v * (0.15f / dist) : Vec3{0, 0, -0.15f});
			v = q.c - in.anchorPos;
			dist = 0.15f;
		}
		panelDist[i] = dist;
		Vec3 n = v * (-1.0f / dist);
		const Vec3 toEye = in.anchorPos + pl.eye - q.c;
		if (length(toEye) > 0.15f)
			n = normalize(toEye);
		Vec3 r = cross({0, 1, 0}, n);
		float rl = length(r);
		q.r = rl > 1e-4f ? r * (1.0f / rl) : Vec3{1, 0, 0};
		q.u = cross(n, q.r);
		if (stickTo(i, q)) {
			dist = length(q.c - in.anchorPos);
			panelDist[i] = dist;
		}
		Quad &hq = handle[i];
		float border = clampf(0.012f * dist, 0.004f, 0.012f);
		float thick = clampf(0.017f * dist, 0.008f, 0.06f), longSide = clampf(0.10f * dist, 0.03f, 0.35f);
		hq.r = q.r;
		hq.u = q.u;
		if (i < kPanelKeyboard) {
			// Fenêtres du jeu (inventaire, livre de sorts, personnages) : barrette dessous, toujours.
			hq.hh = thick;
			hq.hw = fminf(q.hw, longSide);
			hq.c = q.c - q.u * (q.hh + border + hq.hh + 0.002f);
		} else {
			// Clavier, aide : barrette au-dessus.
			hq.hh = thick;
			hq.hw = fminf(q.hw, longSide);
			hq.c = q.c + q.u * (q.hh + border + hq.hh + 0.002f);
		}
		if (i == kPanelHelp && d->helpBar) { // (1.34 : les étiquettes au milieu, les boutons dessous)
			d->renderTags(0, in.heldButtons);
			d->renderTags(1, in.heldButtons);
			const float px = 2.0f * q.hw / (float)kHelpW;
			helpShift = q.u * (0.5f * (float)(std::max(d->tagTexH(0), d->tagTexH(1)) + 14) * px);
			q.c = q.c - helpShift;
			hq.c = q.c - q.u * (q.hh + border + hq.hh + 0.002f);
		}
	}
	// (0.94) La minicarte au poignet : environ 20 cm de large, son bord du bas juste au-dessus du poignet,
	// tournée vers les yeux, le haut vers le ciel (elle ne tourne pas avec la main, pour rester lisible).
	if (atlasWrist && visible[kPanelAtlas]) {
		onWrist(content[kPanelAtlas], d->wristMapHalfW, d->wristMapHalfW * (float)kAtlasH * pixelAspect(kPanelAtlas) / (float)kAtlasW, true);
		panelDist[kPanelAtlas] = length(content[kPanelAtlas].c - in.anchorPos);
	}
	// (0.96) L'aide des manettes au poignet, à l'échelle des menus.
	if (helpWrist && visible[kPanelHelp]) {
		onWrist(content[kPanelHelp], (float)kHelpW * d->wristMenuScale * 0.5f, (float)kHelpH * d->wristMenuScale * 0.5f);
		panelDist[kPanelHelp] = length(content[kPanelHelp].c - in.anchorPos);
	}
	if (menuInScreen && in.helpOpen && visible[kPanelHelp]) {
		onScreen(content[kPanelHelp], (float)kHelpW, (float)kHelpH);
		panelDist[kPanelHelp] = length(content[kPanelHelp].c - in.anchorPos);
	}
	// (1.15) Le menu du jeu au bras : le clavier d'un nom de sauvegarde juste au-dessus de lui, dans le même plan.
	keyboardWrist = in.screenOnWrist && visible[kPanelKeyboard] && !in.screenHidden;
	if (keyboardWrist) {
		Quad &q = content[kPanelKeyboard];
		const float tall = q.hh / q.hw;
		q.hw = clampf(in.dispW * 0.65f, 0.15f, 0.30f);
		q.hh = q.hw * tall;
		q.r = screenR;
		q.u = screenU;
		q.c = in.screenPos + screenU * (in.dispH * 0.5f + 0.012f + q.hh);
		panelDist[kPanelKeyboard] = length(q.c - in.anchorPos);
	}
	// Collé : l'inventaire prolonge le bloc des personnages, juste dessous, dans le même plan et à la
	// même échelle (les deux cadres n'en font qu'un).
	// Le grand bloc : ses fenêtres se touchent par leurs fins bords sombres ; son contour (frameQ) sert
	// à l'agrandir par ses quatre coins.
	blockThin = clampf(0.0015f * panelDist[kPanelParty], 0.0008f, 0.002f);
	const float blockGap = 2.0f * blockThin;
	// L'inventaire ouvert passe devant tout (la vue, le cadre de l'écran) : un peu plus près, un peu
	// plus petit d'autant, il paraît à la même place et de la même taille.
	auto popOut = [&](Quad &q, float scale) {
		if (!d->invExpanded)
			return scale;
		// Il grandit sur place, dans le plan des autres fenêtres. Seulement s'il passe derrière l'écran
		// (son image ou son cadre), juste assez en avant pour rester devant lui.
		// (l'écran courbe du mode cinéma passe toujours derrière les fenêtres : rien à faire, sinon
		// l'inventaire ouvert pendant une scène se rapprochait, plus petit et surélevé)
		float k = 1.0f;
		if (!in.screenHidden && !(in.cinemaOn && in.curveRadius > 0.0f)) {
			const float base = dot(in.screenPos - in.anchorPos, screenN);
			for (int cx = -1; cx <= 1; cx += 2)
				for (int cy = -1; cy <= 1; cy += 2) {
					const Vec3 p = q.c + q.r * (cx * q.hw * 1.3f) + q.u * (cy * (q.hh + q.hw * 0.4f)) - in.anchorPos;
					const float along = dot(p, screenN);
					if ((base < 0.0f) == (along < 0.0f) && fabsf(along) > 1e-4f) {
						const float sPlane = base / along; // (le plan de l'écran, en fraction du chemin)
						const Vec3 h = in.anchorPos + p * sPlane - in.screenPos;
						const bool onScreen = fabsf(dot(h, screenR)) < in.dispW * 0.62f && fabsf(dot(h, screenU)) < in.dispH * 0.5f + in.dispW * 0.11f;
						if (onScreen && sPlane < 1.0f + 0.01f)
							k = fminf(k, sPlane - 0.01f);
					}
				}
		}
		k = clampf(k, 0.45f, 1.0f);
		q.c = in.anchorPos + (q.c - in.anchorPos) * k;
		q.hw *= k;
		q.hh *= k;
		return scale * k;
	};
	auto note = [&](int id, float scale) {
		panelDist[id] = length(content[id].c - in.anchorPos);
		setPlace(id, content[id].c);
		placement[id].scale = scale;
	};
	if (d->grouped() && visible[kPanelParty]) {
		// Fenêtres : l'inventaire en haut, les personnages (la ligne de messages, les portraits) en bas ;
		// à gauche le livre de sorts, à droite la colonne de la boussole, de toute la hauteur. Ouvert,
		// l'inventaire grandit vers le haut.
		const Quad &pq = content[kPanelParty];
		Quad &iq = content[kPanelInventory];
		const UiPlacement &pp = placement[kPanelParty];
		const Composite &ci = d->comp[kCompInv];
		const float sw = ci.w ? (float)ci.w : 235.0f, sh = ci.h ? (float)ci.h : 22.0f;
		const float invScale = 2.0f * pq.hw / sw; // (aussi large que les personnages, tels qu'ils sont posés)
		(void)pp;
		iq.r = pq.r;
		iq.u = pq.u;
		iq.hw = sw * invScale * 0.5f;
		iq.hh = sh * pixelAspect(kPanelInventory) * invScale * 0.5f;
		iq.c = pq.c + pq.u * (pq.hh + blockGap + iq.hh);
		const float invShutH = (in.invRgb ? 22.0f : sh) * pixelAspect(kPanelInventory) * invScale; // (1.3 : une rangée)
		note(kPanelInventory, popOut(iq, invScale));
		const Vec3 bottom = pq.c - pq.u * pq.hh;
		const float stackH = 2.0f * pq.hh + blockGap + invShutH;
		float leftW = 0.0f, rightW = 0.0f;
		auto attach = [&](int id, float w, float h, float side) {
			Quad &q = content[id];
			const float scale = stackH / (h * pixelAspect(id));
			q.r = pq.r;
			q.u = pq.u;
			q.hw = w * scale * 0.5f;
			q.hh = stackH * 0.5f;
			q.c = bottom + pq.r * (side * (pq.hw + blockGap + q.hw)) + pq.u * q.hh;
			note(id, scale);
			(side < 0.0f ? leftW : rightW) = blockGap + 2.0f * q.hw;
		};
		if (visible[kPanelSpells]) {
			// (0.99) Le parchemin découpé flotte à gauche du bloc, hors de son cadre.
			const Composite &cs = d->comp[kCompSpells];
			attach(kPanelSpells, cs.w ? (float)cs.w : 236.0f, cs.h ? (float)cs.h : 244.0f, -1.0f);
			leftW = 0.0f;
			content[kPanelSpells].c = content[kPanelSpells].c - pq.r * (blockThin * 2.0f);
			// (1.4) Et à l'écart de l'onglet de l'inventaire (ouvrir), qui sort à gauche de 15 pixels : il le
			// touchait presque.
			if (visible[kPanelInventory] && in.invRgb)
				content[kPanelSpells].c = content[kPanelSpells].c - pq.r * (17.0f * invScale);
		}
		if (visible[kPanelColumn])
			attach(kPanelColumn, 32.0f, 122.0f, 1.0f);
		frameVis = true;
		frameQ.r = pq.r;
		frameQ.u = pq.u;
		frameQ.hw = pq.hw + (leftW + rightW) * 0.5f + blockThin;
		frameQ.hh = stackH * 0.5f + blockThin;
		frameQ.c = bottom + pq.r * ((rightW - leftW) * 0.5f) + pq.u * (stackH * 0.5f);
		// (1.10) Les coins font aussi le tour des onglets de l'inventaire, qui les cachaient. (Ouvert, l'inventaire a ses
		// propres coins du haut : voir aim.)
		if (visible[kPanelInventory] && in.invRgb) {
			frameQ.hw += fmaxf(0.0f, 15.0f * invScale - rightW * 0.5f);
		}
	}
	if (d->columnView() && visible[kPanelParty]) {
		// (1.24) La colonne : les personnages ; dessous, le sac, la boussole et le livre (1.25 : sur une plaque de pierre ; 1.25.1 : le
		// livre ouvert sous les boutons). Le sac ouvert se pose à gauche de la plaque, le bas au même niveau, de la hauteur
		// de trois personnages : il grandit vers la gauche.
		const Quad &pq = content[kPanelParty];
		const float s = 2.0f * pq.hw / 66.0f, sy = s * 1.2f;
		const float rim = (float)Impl::kPlateRim * s;
		const Vec3 bl = pq.c - pq.r * pq.hw - pq.u * pq.hh;
		Quad on = pq; // (le plan des boutons)
		auto button = [&](int b, Vec3 corner, float w, float h, float front) { // (corner : en haut à gauche)
			btnQ[b].r = on.r;
			btnQ[b].u = on.u;
			btnQ[b].hw = w * 0.5f;
			btnQ[b].hh = h * 0.5f;
			btnQ[b].c = corner + on.r * (w * 0.5f) - on.u * (h * 0.5f) + cross(on.r, on.u) * front;
			btnVis[b] = true;
		};
		auto open = [&](int id, Vec3 c, float w, float h) {
			Quad &q = content[id];
			q.r = pq.r;
			q.u = pq.u;
			q.hw = w * 0.5f;
			q.hh = h * 0.5f;
			q.c = c;
			note(id, 2.0f * q.hw / (d->comp[d->compOf(id)].w > 0 ? (float)d->comp[d->compOf(id)].w : 1.0f));
		};
		plateScroll = plateHead = 0;
		// (1.29 : tout ce qui se colle est dans le plan de la pierre, et non devant : vu de côté, le sac flottait d'un cran)
		const Vec3 back = cross(pq.r, pq.u) * -0.004f;
		float under = 0.0f; // (la hauteur de ce qui prolonge la colonne en bas)
		if (visible[kPanelSpells]) {
			const Composite &cs = d->comp[kCompSpells];
			// (1.29) Le bloc de pierre du jeu, sculpté, son parchemin dedans. (1.33 : dans la plaque, dont le bord en fait le tour ;
			// avant, contre elle, hors du cadre.)
			const float w = 2.0f * pq.hw;
			const int rows = (int)(w * 1.2f * (float)cs.h / (float)(cs.w > 0 ? cs.w : 1) / sy + 0.5f);
			const float h = (float)rows * sy;
			// (1.32) Dessous, ou au-dessus des personnages : décollé, il se recolle du côté dont on l'approche, comme le sac.
			auto dockAt = [&](bool high) {
				return high ? pq.c + pq.u * (pq.hh + (float)Impl::kPlateGap * sy + h * 0.5f) : pq.c - pq.u * (pq.hh + (float)(2 * Impl::kPlateGap + Impl::kPlateRow) * sy + h * 0.5f);
			};
			if (d->drag == kPanelSpells && !d->sceneCol && d->bookOff) {
				const UiPlacement &pl = placement[kPanelSpells];
				const Vec3 at = in.anchorPos + directionFor(in.anchorYaw + pl.a, pl.b) * pl.c - in.headPos;
				auto away = [&](bool high) {
					const Vec3 v = dockAt(high) - in.headPos;
					return length(at) < 0.05f ? 1e9f : length(at * (length(v) / length(at)) - v);
				};
				const bool high = away(true) < away(false);
				if (high != d->bookTop && fminf(away(true), away(false)) < pq.hw) {
					d->bookTop = high;
					out.layoutChanged = true;
				}
			}
			const Vec3 dock = dockAt(d->bookTop);
			if (!pieceFree(kPanelSpells, d->bookOff, dock, pq.hw)) {
				open(kPanelSpells, dock, w, h);
				(d->bookTop ? plateHead : plateScroll) = rows;
				under = d->bookTop ? 0.0f : h + (float)Impl::kPlateGap * sy;
			}
		} else if ((in.scrollGift || in.time < d->giftUntil) && d->colBook && !d->bookOff) {
			// (1.26) Le livre qui se forme : la pierre lui fait déjà sa place. L'image du jeu fait 104 sur 64 ; le bloc de
			// pierre la montre à partir de x = 8 (1.29) : le parchemin tombe juste où il sera ensuite.
			const float k = 2.0f * pq.hw / (float)Impl::kStoneBlockW, ky = k * 1.2f;
			plateScroll = (int)(66.0f * k / s + 0.5f);
			under = (float)(plateScroll + Impl::kPlateGap) * sy;
			const Vec3 top = pq.c - pq.u * (pq.hh + (float)(2 * Impl::kPlateGap + Impl::kPlateRow) * sy) - pq.r * pq.hw;
			out.giftValid = in.scrollGift;
			out.giftHalfW = 52.0f * k;
			out.giftHalfH = 32.0f * ky;
			out.giftCenter = top + pq.r * ((52.0f - (float)Impl::kStoneBlockX) * k) - pq.u * (32.0f * ky) - cross(pq.r, pq.u) * 0.002f; // (juste devant la pierre)
			out.giftRight = pq.r;
			out.giftUp = pq.u;
		}
		const Vec3 row = bl - pq.u * ((float)Impl::kPlateGap * sy);
		const float rowH = (float)Impl::kPlateRow * sy, bw = (float)Impl::kPlateBtn * s;
		if (in.invRgb)
			button(kBtnBag, row, bw, rowH, 0.0015f);
		if (!in.spellsNone)
			button(kBtnBook, row + pq.r * (2.0f * pq.hw - bw), bw, rowH, 0.0015f);
		button(kBtnCompass, row + pq.r * bw, 2.0f * pq.hw - 2.0f * bw, rowH, 0.0010f);
		// (la plaque entière : elle arrête le pointeur, un clic entre deux boutons ne va pas au donjon)
		const float top = (float)Impl::kPlateRim * sy;
		const float foot = (float)(2 * Impl::kPlateGap + Impl::kPlateRow) * sy;
		const float over = plateHead ? (float)(plateHead + Impl::kPlateGap) * sy : 0.0f;
		button(kBtnPlate, pq.c - pq.r * (pq.hw + rim) + pq.u * (pq.hh + top + over), 2.0f * (pq.hw + rim), top + over + 2.0f * pq.hh + foot + (plateScroll ? under : 0.0f), -0.004f);
		if (visible[kPanelInventory]) {
			const bool all = d->colBag == 2;
			const float tall = top + 2.0f * pq.hh + foot;
			const Vec3 corner = bl - pq.u * foot - pq.r * rim; // (son coin en bas à droite ; 1.25.3 : contre la plaque)
			// (1.29) La maquette du mainteneur : six cases de haut, juste la hauteur de la colonne sans le livre ; la barre rapide
			// en est une colonne, tout le sac huit. Les boutons sont dehors, sans pierre autour.
			const float cell = tall / (6.0f * 1.2f); // (elles sont 1,2 fois plus hautes que larges)
			const float w = cell * (all ? 8.0f : 1.0f), h = tall;
			// (1.28) À gauche ou à droite de la colonne, au choix du joueur : décollé, il se recolle du côté dont on l'approche.
			auto dockAt = [&](bool right) { return corner + pq.r * (right ? 2.0f * (pq.hw + rim) + w * 0.5f : -w * 0.5f) + pq.u * (tall - h * 0.5f) + back; };
			if (d->drag == kPanelInventory && !d->sceneCol && d->bagOff) {
				const UiPlacement &pl = placement[kPanelInventory];
				const Vec3 at = in.anchorPos + directionFor(in.anchorYaw + pl.a, pl.b) * pl.c - in.headPos;
				auto away = [&](bool right) { // (vu des yeux, comme pieceFree)
					const Vec3 v = dockAt(right) - in.headPos;
					return length(at) < 0.05f ? 1e9f : length(at * (length(v) / length(at)) - v);
				};
				const bool right = away(true) < away(false);
				if (right != d->bagRight && fminf(away(true), away(false)) < pq.hw) {
					d->bagRight = right;
					d->comp[kCompInv].key = -1;
					out.layoutChanged = true;
				}
			}
			const Vec3 dock = dockAt(d->bagRight);
			if (!pieceFree(kPanelInventory, d->bagOff, dock, pq.hw))
				open(kPanelInventory, dock, w, h);
			// (1.26) Les boutons suivent le sac, collé ou non, à sa taille. (1.29) Dessus : tout le sac ; ouvert en entier, le retour
			// à la barre rapide et le tri. Dessous : les deux flèches, côte à côte.
			on = content[kPanelInventory];
			const float px = 2.0f * on.hw / (22.0f * (all ? 8.0f : 1.0f)), py = px * 1.2f; // (22 pixels par case)
			const Vec3 tl = on.c - on.r * on.hw + on.u * on.hh;
			const float tabH = 12.0f, gap = 1.5f, high = 2.0f * on.hh / py;
			auto put = [&](int b, float x, float y, float bw) { button(b, tl + on.r * (x * px) - on.u * (y * py), bw * px, tabH * py, 0.0015f); };
			if (all) {
				put(kBtnBagSize, d->bagRight ? 0.5f : 154.5f, -tabH - gap, 21.0f); // (au-dessus de la barre rapide)
				put(kBtnBagSort, d->bagRight ? 22.5f : 132.5f, -tabH - gap, 21.0f);
			} else {
				put(kBtnBagSize, 0.5f, -tabH - gap, 21.0f);
				put(kBtnRowLeft, 0.0f, high + gap, 10.6f);
				put(kBtnRowRight, 11.4f, high + gap, 10.6f);
				dotQ = on;
				dotQ.hw = 19.0f * px; // (plus large que la colonne, pour se voir ; vers le dehors : dessous, il peut y avoir le livre)
				dotQ.hh = dotQ.hw * (float)Impl::kDotH / (float)Impl::kDotW;
				dotQ.c = tl + on.r * ((d->bagRight ? 19.0f : 3.0f) * px) - on.u * ((high + 2.0f * gap + tabH) * py + dotQ.hh);
				dotVis = true;
			}
			bagQ = on; // (ses coins, décollé : autour de ses boutons)
			const float up = (tabH + gap) * py, down = all ? 0.0f : up + gap * py + 2.0f * dotQ.hh;
			bagQ.hh = on.hh + 0.5f * (up + down);
			bagQ.c = on.c + on.u * (0.5f * (up - down));
			bagVis = true;
		}
		// (1.29) La fiche d'un personnage : contre la colonne, du côté opposé au sac ; à gauche si le sac est décollé.
		{
			bool right = d->sheetSide < 0 ? !d->bagOff && !d->bagRight : d->sheetSide > 0;
			out.sheetValid = true;
			// (1.32 : de la hauteur de la colonne entière, la boussole comprise ; avant, des personnages seuls)
			out.sheetHalfH = 0.5f * (top + 2.0f * pq.hh + foot);
			out.sheetHalfW = out.sheetHalfH * 104.0f / (60.0f * 1.2f);
			// (1.37.1 : d'un côté comme de l'autre, au choix du joueur ; le sac de ce côté-là, elle se colle contre lui)
			auto dockAt = [&](bool r) {
				const float bag = bagVis && (!d->bagOff || d->sceneCol) && d->bagRight == r ? 2.0f * bagQ.hw : 0.0f;
				return pq.c + pq.r * ((r ? 1.0f : -1.0f) * (pq.hw + rim + bag + out.sheetHalfW)) + pq.u * (pq.hh + top - out.sheetHalfH) + back;
			};
			if (d->drag == Impl::kSheetTarget && !d->sceneCol && d->sheetOff) {
				const UiPlacement &sp = d->sheetPl;
				const Vec3 at = in.anchorPos + directionFor(in.anchorYaw + sp.a, sp.b) * sp.c - in.headPos;
				auto away = [&](bool r) {
					const Vec3 v = dockAt(r) - in.headPos;
					return length(at) < 0.05f ? 1e9f : length(at * (length(v) / length(at)) - v);
				};
				const bool near = away(true) < away(false);
				if (near != right && fminf(away(true), away(false)) < pq.hw) {
					right = near;
					d->sheetSide = right ? 1 : 0;
					out.layoutChanged = true;
				}
			}
			out.sheetCenter = dockAt(right);
			sheetVis = in.sheetRgb != nullptr;
			sheetQ.r = pq.r;
			sheetQ.u = pq.u;
			sheetQ.hw = out.sheetHalfW;
			sheetQ.hh = out.sheetHalfH;
			sheetQ.c = out.sheetCenter;
			// (1.35) Elle se décolle comme le sac et le livre, garde alors sa place et sa taille, et se recolle en l'approchant.
			UiPlacement &pl = d->sheetPl;
			if (pieceFree(Impl::kSheetTarget, d->sheetOff, sheetQ.c, pq.hw)) {
				sheetQ.hh = 60.0f * 1.2f * pl.scale;
				sheetQ.hw = 104.0f * pl.scale;
				sheetQ.c = in.anchorPos + directionFor(in.anchorYaw + pl.a, pl.b) * pl.c;
				if (in.roomClamp)
					sheetQ.c = clampToRoom(in, sheetQ.c, sheetQ.hw, sheetQ.hh);
				const Vec3 toEye = in.anchorPos + pl.eye - sheetQ.c, n = length(toEye) > 0.15f ? normalize(toEye) : cross(pq.r, pq.u), r = cross(Vec3{0, 1, 0}, n);
				sheetQ.r = length(r) > 1e-3f ? normalize(r) : pq.r;
				sheetQ.u = cross(n, sheetQ.r);
			} else if (d->drag != Impl::kSheetTarget) {
				const Vec3 v = sheetQ.c - in.anchorPos;
				pl.c = clampf(length(v), 0.20f, 6.0f);
				pl.b = clampf(asinf(clampf(v.y / pl.c, -1.0f, 1.0f)), -1.35f, 1.35f);
				pl.a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw);
				pl.scale = clampf(sheetQ.hw / 104.0f, 0.0004f, 0.02f);
				pl.eye = in.headPos - in.anchorPos;
			}
			out.sheetHalfW = sheetQ.hw;
			out.sheetHalfH = sheetQ.hh;
			out.sheetCenter = sheetQ.c;
			out.sheetRight = sheetQ.r;
			out.sheetUp = sheetQ.u;
		}
		frameVis = true;
		frameQ = btnQ[kBtnPlate];
		{ // (1.29) Les coins font le tour de tout ce qui tient à la colonne : le livre ouvert, le sac et ses boutons.
			float x0 = -frameQ.hw, x1 = frameQ.hw, y0 = -frameQ.hh, y1 = frameQ.hh;
			auto with = [&](const Quad &q) {
				const float x = dot(q.c - frameQ.c, pq.r), y = dot(q.c - frameQ.c, pq.u);
				x0 = fminf(x0, x - q.hw); x1 = fmaxf(x1, x + q.hw);
				y0 = fminf(y0, y - q.hh); y1 = fmaxf(y1, y + q.hh);
			};
			if (visible[kPanelSpells] && !(d->bookOff && !d->sceneCol))
				with(content[kPanelSpells]);
			if (bagVis && !(d->bagOff && !d->sceneCol))
				with(bagQ);
			if (sheetVis && !(d->sheetOff && !d->sceneCol))
				with(sheetQ);
			frameQ.c = frameQ.c + pq.r * ((x0 + x1) * 0.5f) + pq.u * ((y0 + y1) * 0.5f);
			frameQ.hw = (x1 - x0) * 0.5f;
			frameQ.hh = (y1 - y0) * 0.5f;
		}
		handle[kPanelParty].c = handle[kPanelParty].c - pq.u * (foot + under); // (la barrette sous la plaque)
	}
	if (frameVis && content[kPanelParty].hw > 1e-4f) { // (1.37 : voir stickTo)
		const Quad &pq = content[kPanelParty], &wq = d->columnView() && btnVis[kBtnPlate] ? btnQ[kBtnPlate] : frameQ; // (de côté, sans le sac : il s'ouvre vers l'extérieur)
		const float x = dot(wq.c - pq.c, pq.r), y = dot(frameQ.c - pq.c, pq.u), k = 1.0f / pq.hw;
		const float now[4] = {(wq.hw - x) * k, (wq.hw + x) * k, (frameQ.hh + y) * k, (frameQ.hh - y) * k};
		memcpy(d->partyEx, now, sizeof(now));
	}
	if (frameVis)
		frameQ.c = frameQ.c - cross(frameQ.r, frameQ.u) * 0.002f; // (derrière le bloc)
	else if (visible[kPanelInventory] && in.invRgb) // (fenêtre seule, ouverte : devant le reste aussi)
		popOut(content[kPanelInventory], 1.0f);
	// Les onglets au-dessus de l'inventaire, comme dans Lands of Lore 2 : à droite, ouvrir / fermer
	// (deux flèches opposées) ; à gauche, trier (les lignes 3 à 6).
	// (1.3) Les onglets sur les côtés de l'inventaire (la maquette choisie) : à gauche, sur toute la hauteur de
	// la rangée du haut, ouvrir / fermer ; à droite de la rangée (fermé), ▲ et ▼ l'un sur l'autre, pour
	// changer de rangée.
	if (visible[kPanelInventory] && in.invRgb && !d->columnView()) {
		const Quad &iq = content[kPanelInventory];
		const float sc = 2.0f * iq.hw / (float)(d->comp[kCompInv].w > 0 ? d->comp[kCompInv].w : 176);
		const float depth = 15.0f * sc, cell = 22.0f * sc; // (combien l'onglet sort ; une case)
		const Vec3 fwd = cross(iq.r, iq.u) * 0.0015f;
		// side +1 à droite, -1 à gauche ; yTop : du haut de l'inventaire au haut de l'onglet ; len : sa hauteur.
		// (l'image de l'onglet a son haut vers l'extérieur : voir makeButtons)
		auto tab = [&](int b, float side, float yTop, float len) {
			Quad &q = btnQ[b];
			q.u = iq.r * side;
			q.r = iq.u * -side;
			q.hw = len * 0.5f;
			q.hh = depth * 0.5f;
			q.c = iq.c + iq.r * (side * (iq.hw + depth * 0.5f)) + iq.u * (iq.hh - yTop - len * 0.5f) + fwd;
			btnVis[b] = true;
		};
		// (1.10.2 : ouvert, l'onglet reste à la rangée du bas, où il était fermé)
		tab(kBtnExpand, -1.0f, d->invExpanded ? 2.0f * iq.hh - cell : 0.0f, cell);
		invTabsQ = iq;
		invTabsQ.hw += depth;
		// (1.22 : plus de tri, à la demande du mainteneur : il dérangeait les rangées que le joueur avait arrangées)
		if (!d->invExpanded) {
			tab(kBtnUp, 1.0f, 0.0f, cell * 0.5f);
			tab(kBtnDown, 1.0f, cell * 0.5f, cell * 0.5f);
		}
	}
	// (1.27) Les vraies manettes de chaque côté de la page des contrôles : debout, le dessus penché vers les yeux. (1.34 : leurs
	// étiquettes entre elles, tournées vers le joueur ; elles ne bougent que si on les tourne.) (L'axe -Z du modèle va de la
	// paume au pouce, +Y vers les yeux.)
	if (visible[kPanelHelp] && in.helpOpen && !in.chooserOpen && (d->helpBar || !(in.controllerKnown[0] && in.controllerKnown[1]))) {
		const Quad &hq = content[kPanelHelp];
		const Vec3 mid = hq.c + helpShift, n = cross(hq.r, hq.u);
		const float px = 2.0f * hq.hw / (float)kHelpW, size = (d->helpBar ? 270.0f : 208.0f) * px, k = size / 0.13f; // (une manette : environ 13 cm)
		out.controlsShown = true;
		ctlR = d->helpBar ? 0.55f * size : 0.0f;
		for (int h = 0; h < 2; h++) {
			SceneState::Controller &ct = out.controls[h];
			const bool known = d->helpBar;
			const float side = h == 0 ? -1.0f : 1.0f, lean = 0.65f;
			const Vec3 c = known ? mid + hq.r * (side * ((24.0f + (float)Impl::kTagW) * px + 0.62f * size)) + n * (0.12f * size) : mid + hq.r * (side * (hq.hw + 0.62f * size)) + n * (0.10f * size);
			Vec3 r0 = hq.r, f0 = n;
			if (known) { // (de face pour les yeux, pas pour la page)
				const Vec3 to = in.anchorPos - c, flat = to - hq.u * dot(to, hq.u);
				f0 = length(flat) > 0.05f ? normalize(flat) : n;
				r0 = cross(hq.u, f0);
			}
			const float turn = known ? 0.0f : 0.45f * sinf((float)fmod(in.time, 628.0) * 0.8f) * side;
			const Vec3 r = r0 * cosf(turn) + f0 * -sinf(turn), f = cross(r, hq.u);
			const Vec3 up = hq.u * cosf(lean) + f * sinf(lean), y = f * cosf(lean) - hq.u * sinf(lean), z = up * -1.0f;
			Vec3 ax[3] = {r, y, z};
			for (Vec3 &a : ax) {
				const Vec3 v = rotate(d->ctlTurn[h], {dot(a, r0), dot(a, hq.u), dot(a, f0)});
				a = (r0 * v.x + hq.u * v.y + f0 * v.z) * k;
			}
			for (int c3 = 0; c3 < 3; c3++) {
				ct.at.m[c3 * 4 + 0] = ax[c3].x;
				ct.at.m[c3 * 4 + 1] = ax[c3].y;
				ct.at.m[c3 * 4 + 2] = ax[c3].z;
			}
			ct.at.m[12] = c.x;
			ct.at.m[13] = c.y;
			ct.at.m[14] = c.z;
			ctlC[h] = c;
			if (!known)
				continue;
			// (1.34.1) Ce que la main fait, en direct ; et les lettres, peintes sur les boutons par la scène.
			ct.stick[0] = in.stickAt[h][0];
			ct.stick[1] = in.stickAt[h][1];
			ct.press[kPieceTrigger] = clampf(in.pull[h], 0.0f, 1.0f);
			ct.press[kPieceGrip] = clampf(in.squeeze[h], 0.0f, 1.0f);
			auto down = [&](uint32_t bit) { return in.heldButtons & bit ? 1.0f : 0.0f; };
			ct.press[kPieceStick] = down(1u << (h ? kSlotR3 : kSlotL3));
			ct.press[kPieceLower] = down(1u << (h ? kSlotA : kSlotX));
			ct.press[kPieceUpper] = down(1u << (h ? kSlotB : kSlotY));
			if (!d->letterTex)
				d->makeLetters();
			ct.letters = d->letterTex;
			// Ses étiquettes, dans le plan de la page, leur haut au même niveau.
			Quad &tq = tagQ[h];
			tq.r = hq.r;
			tq.u = hq.u;
			tq.hw = 0.5f * (float)Impl::kTagW * px;
			tq.hh = 0.5f * (float)d->tagTexH(h) * px;
			tq.c = mid + hq.r * (side * (8.0f * px + tq.hw)) + hq.u * (((float)Impl::kBarH * 0.5f + 7.0f) * px + 0.5f * (float)std::max(d->tagTexH(0), d->tagTexH(1)) * px - tq.hh);
			tagVis[h] = true;
			ct.wireR = 0.55f * px;
			for (const Impl::Tag &g : d->tags[h]) {
				if (g.held & in.heldButtons)
					ct.lit[g.piece] = 1.0f;
				if (ct.wires + 2 > SceneState::Controller::kMaxWires)
					continue;
				ct.wireLit[ct.wires] = ct.wireLit[ct.wires + 1] = (g.held & in.heldButtons) != 0;
				const float row = tq.hh - 0.5f * (float)(g.y0 + g.y1) * px;
				// (1.34.1 : un bouton à lettre, par son bord : le fil passait sur elle)
				const Vec3 rim = g.piece == kPieceLower || g.piece == kPieceUpper ? Vec3{side * -0.0056f, 0, 0} : Vec3{0, 0, 0};
				const Vec3 way = transformPoint(ct.at, controllerWay(h, g.piece) + rim);
				ct.wire[ct.wires][0] = tq.c + tq.r * (side * tq.hw) + tq.u * row;
				ct.wire[ct.wires++][1] = way;
				ct.wire[ct.wires][0] = way;
				ct.wire[ct.wires++][1] = transformPoint(ct.at, controllerAnchor(h, g.piece) + rim + (rim.x != 0.0f ? kControllerUp * 0.001f : Vec3{0, 0, 0}));
			}
		}
	}
	if (visible[kPanelParty]) {
		const Quad &pq = content[kPanelParty];
		const Composite &cp = d->comp[kCompParty];
		out.partyBlockValid = cp.w > 0 && !d->columnView(); // (1.24 : la colonne n'a pas de place pour les textes : ils ont leur fenêtre)
		out.partyBlockTopLeft = pq.c - pq.r * pq.hw + pq.u * pq.hh;
		out.partyBlockRight = pq.r;
		out.partyBlockUp = pq.u;
		out.partyBlockPixel = cp.w > 0 ? 2.0f * pq.hw / (float)cp.w : 0.0f;
		out.partyBlockGameX = d->classicBar() ? 0.0f : 83.0f;
		out.partyBlockGameY = 121.0f;
		out.partyBlockGameW = d->classicBar() ? 320.0f : 235.0f;
		out.partyBlockGameBottom = d->classicBar() ? 200.0f : 178.0f;
		out.partyBlockLiveLine = !d->classicBar();
	}
	// Poignée de l'écran : au-dessus du cadre (ou du moniteur)
	{
		Quad &hq = handle[kUiPanelCount];
		hq.r = screenR;
		hq.u = screenU;
		hq.hh = clampf(0.020f * screenDist, 0.008f, 0.07f);
		hq.hw = clampf(0.11f * screenDist, 0.03f, 0.40f);
		float top = in.crt ? 0.50f * in.dispW : in.dispH * 0.5f + 0.165f * in.dispW;
		hq.c = in.screenPos + screenU * (top + hq.hh) + screenN * (in.crt ? -0.02f * in.dispW : 0.02f * in.dispW);
	}

	// (le grand bloc n'a qu'une barrette, celle des personnages, posée sous l'inventaire)
	if ((in.screenHidden || in.screenLocked) && (d->drag == Impl::kScreenTarget || d->resize == Impl::kScreenTarget)) {
		d->drag = -1;
		d->resize = -1;
	}

	// Les boutons des poignets, toujours là : à gauche la disquette (le menu du jeu), à droite le repos
	// (ZZZ). Ils sont sur le côté du poignet, côté pouce, comme une montre qu'on regarde de côté ; le
	// haut de l'icône vers -X du repère de la main (la paume à droite, le dos de la main à gauche).
	// L'autre main clique.
	auto watch = [&](const Vec3 &pos, const Quat &rot, float side, Quad &q, float half) {
		q.c = pos + rotate(rot, wristButtonOffset(side > 0.0f));
		const Vec3 n = normalize(rotate(rot, wristButtonNormal()));
		// (0.98) Le haut des boutons, à travers le bras : -X à gauche, +X à droite (les bras en miroir ; à
		// droite, la boussole et la bourse étaient à l'envers — le ZZZ ne le montrait pas)
		q.u = normalize(rotate(rot, {side > 0.0f ? -1.0f : 1.0f, 0.0f, 0.0f}));
		q.r = normalize(cross(q.u, n));
		q.hw = q.hh = half;
	};
	// (0.98) Sur l'avant-bras de la main de l'engrenage (la gauche d'un droitier), de la main vers le
	// coude : le repos (ZZZ), l'engrenage, la disquette. Sur l'autre (la main qui vise), la bande de pierre :
	// la boussole, l'atlas, la lanterne, la bourse (mode immersif, carte flottante ou au poignet). Tous à la
	// même hauteur au-dessus du bras.
	const Vec3 &gHandPos = gearLeft ? in.wristPos : in.palmPos, &oHandPos = gearLeft ? in.palmPos : in.wristPos;
	const Quat &gHandRot = gearLeft ? in.wristRot : in.palmRot, &oHandRot = gearLeft ? in.palmRot : in.wristRot;
	const float gSide = gearLeft ? 1.0f : -1.0f;
	// (1.2) Tous sur la même ligne droite et dans le même plan, penché comme la ligne monte vers le coude :
	// le ZZZ, l'engrenage et la disquette alignés comme les cases de la bande (avant, chacun à plat à sa
	// hauteur, ils faisaient des marches).
	auto slot = [&](const Vec3 &pos, const Quat &rot, float side, Quad &q, float half, float k) {
		watch(pos, rot, side, q, half);
		q.c = pos + rotate(rot, wristSlotOffset(side > 0.0f, k));
		const Vec3 aW = rotate(rot, wristSlotAlong()), nW = normalize(rotate(rot, wristButtonNormal()));
		q.r = normalize(q.r + nW * (kWristRise / 0.054f * (dot(q.r, aW) > 0.0f ? 1.0f : -1.0f)));
	};
	const bool gearHandOk = d->dungeonMode || d->windowsOn();
	if (placed && gearButtonsValid) {
		gearVisible = true;
		// Tant que le joueur ne l'a jamais ouverte, la montre bat doucement pour se faire remarquer.
		const float beat = 0.024f * (1.15f + 0.15f * sinf((float)in.time * 6.0f)); // (1.9 : aussi le bouton dont parle l'astuce)
		slot(gHandPos, gHandRot, gSide, gearQ, in.gearHint && !d->menuOpen ? 0.024f * (1.15f + 0.15f * sinf((float)in.time * 6.0f)) : 0.024f, 1.0f);
		// La plume : une sauvegarde rapide (là où elle sert).
		if ((in.quickSaveOk || in.quickSaveShown) && gearHandOk) {
			floppyVisible = true;
			slot(gHandPos, gHandRot, gSide, floppyQ, in.tipId == kTipFloppy ? beat : 0.024f, 2.0f);
		}
		// (1.6.2) Annuler le dernier chargement. (1.21.1) À la place de la plume pendant 8 s, au lieu d'un bouton de plus.
		if (in.undoButton && gearHandOk) {
			undoVisible = true;
			floppyVisible = false;
			slot(gHandPos, gHandRot, gSide, undoQ, 0.024f, 2.0f);
		}
	}
	d->gearShown = gearVisible;
	// (le ZZZ n'est là que si le jeu montre son bouton de repos : pas dans l'introduction)
	const bool zzzLive = d->readZzz(in);
	if (placed && gearButtonsValid && gearHandOk && d->zzzTex && (zzzLive || in.textBoxActive || in.gameModal)) {
		palmVisible = true;
		slot(gHandPos, gHandRot, gSide, palmQ, in.tipId == kTipRest ? 0.024f * (1.15f + 0.15f * sinf((float)in.time * 6.0f)) : 0.024f, 0.0f);
	}
	// La bande : quatre cases de 4,8 cm, de la main vers le coude (lue de gauche à droite, le bras devant soi).
	stripVisible = placed && (gearLeft ? in.palmValid : in.wristValid) && wristIcons && d->stripTex;
	if (stripVisible) {
		slot(oHandPos, oHandRot, -gSide, stripQ, 0.024f, 1.5f);
		stripFirst = d->columnView() ? 1 : 0;
		stripQ.hw = 0.024f * (float)(Impl::kIconCount - stripFirst);
		stripQ.hh = 0.024f * 1.2f;
	}
	d->palmShown = palmVisible;
	// (1.9) Ce qu'une astuce peut montrer du doigt en ce moment (la main hors de vue un instant ne compte pas)
	out.zzzShown = placed && d->zzzTex && zzzLive;
	out.atlasIconShown = placed && (wristIcons || visible[kPanelColumn]);
	out.windowsShown = placed && in.split && !d->classicBar() && !in.cinemaOn;
	out.quickSlots = d->columnView() ? 6 : 8;
	out.invRow = visible[kPanelInventory] && in.invRgb && !d->invExpanded && !d->columnView() ? d->invRow : -1; // (1.24 : la note du sac parle de ses onglets)
	const float kMenuScale = 0.00078f; // (1.6 : 0,0009 quand il faisait 360 pixels : la même taille devant soi)
	// Ouvert depuis le menu du jeu : devant le joueur, un peu sous le regard, tourné vers lui.
	if (menuWrist)
		d->menuAhead = false; // (0.96 : au poignet)
	if (d->menuOpen && d->menuAhead) {
		Vec3 f{in.headDir.x, 0.0f, in.headDir.z};
		float fl = length(f);
		f = fl > 1e-3f ? f * (1.0f / fl) : Vec3{0, 0, -1};
		d->menuPos = in.headPos + f * 0.55f + Vec3{0, -0.10f, 0};
		d->menuRight = cross({0, 1, 0}, f * -1.0f);
		d->menuUp = {0, 1, 0};
		d->menuAhead = false;
	}
	const float kNoticeScale = 0.0009f;
	if (noticeWrist)
		d->noticeAhead = false;
	if (d->noticeOpen && d->noticeAhead) {
		Vec3 f{in.headDir.x, 0.0f, in.headDir.z};
		float fl = length(f);
		f = fl > 1e-3f ? f * (1.0f / fl) : Vec3{0, 0, -1};
		d->noticePos = in.headPos + f * 0.6f + Vec3{0, -0.05f, 0};
		d->noticeRight = cross({0, 1, 0}, f * -1.0f);
		d->noticeUp = {0, 1, 0};
		d->noticeAhead = false;
	}
	if (d->noticeDrag) {
		if (!in.triggerDown || !d->noticeOpen || !in.aimValid) {
			d->noticeDrag = false;
		} else {
			// au bout du rayon, à la même distance ; tournée vers la tête
			d->noticePos = in.tip + in.dir * d->noticeDragDist - d->noticeDragOff;
			Vec3 f = d->noticePos - in.headPos;
			f.y = 0.0f;
			const float fl = length(f);
			if (fl > 1e-3f) {
				f = f * (1.0f / fl);
				d->noticeRight = cross({0, 1, 0}, f * -1.0f);
			}
			d->noticeUp = {0, 1, 0};
		}
	}
	noticeQ.c = d->noticePos;
	noticeQ.r = d->noticeRight;
	noticeQ.u = d->noticeUp;
	noticeQ.hw = kNoticeW * kNoticeScale * 0.5f;
	noticeQ.hh = d->noticeH() * kNoticeScale * 0.5f;
	if (noticeWrist)
		onWrist(noticeQ, (float)kNoticeW * d->wristMenuScale * 0.5f, (float)d->noticeH() * d->wristMenuScale * 0.5f);
	if (menuWrist) {
		// (1.10) Aussi large que le menu du jeu : l'écran du poignet montre 208 des 266,7 pixels de sa largeur
		// (voir screen_layout.cpp : la vue, 0,54 de haut pour 120 pixels). Avant, 28 % plus large.
		const float k = d->wristMenuScale * 208.0f * kSplitViewHeight / (120.0f * 1.2f);
		onWrist(menuQ, (float)kMenuW * k * 0.5f, (float)d->menuH() * k * 0.5f);
	} else if (d->menuOpen) {
		menuQ.c = d->menuPos;
		menuQ.r = d->menuRight;
		menuQ.u = d->menuUp;
		menuQ.hw = kMenuW * kMenuScale * 0.5f;
		menuQ.hh = d->menuH() * kMenuScale * 0.5f;
	}
	if (menuInScreen && d->menuOpen)
		onScreen(menuQ, (float)kMenuW, (float)d->menuH());
	if (menuInScreen && d->noticeOpen && d->noticeKind == 1)
		onScreen(noticeQ, (float)kNoticeW, (float)d->noticeH());
	d->menuHot = -1;
	menuSet = d->menuOpen;
	noticeSet = d->noticeOpen;

	// Coins : une zone de prise juste à l'extérieur de chaque fenêtre (sur le cadre, pour l'écran).
	screenQuad.c = in.screenPos;
	screenQuad.r = screenR;
	screenQuad.u = screenU;
	screenQuad.hw = in.dispW * 0.5f;
	screenQuad.hh = in.dispH * 0.5f;
	// (1.2) Les tiges : sous la fenêtre du poignet, de la manchette à son bord du bas ; tenue et tirée, elle
	// monte ou descend la fenêtre (la hauteur est gardée). 0 : les menus (bras de l'engrenage), 1 : la carte.
	auto makeStem = [&](int k, const Quad &w) {
		const WristWindow ww = k == 0 ? wristWindow(d->gearArmPos, d->gearArmRot, in.headPos, 0.0f, 0.0f, 0.0f)
		                              : wristWindow(d->mapArmPos, d->mapArmRot, in.headPos, 0.0f, 0.0f, 0.0f);
		const float top = w.c.y - w.hh, bottom = ww.armTop;
		if (top - bottom < 0.01f)
			return;
		// (debout sur la manchette, 4 cm après le poignet : sous le bord de la fenêtre côté main)
		const Vec3 at = ww.foot + ww.toElbow * fminf(0.04f, w.hw);
		stemQ[k].c = {at.x, (top + bottom) * 0.5f, at.z};
		stemQ[k].r = w.r;
		stemQ[k].u = {0, 1, 0};
		stemQ[k].hw = 0.0035f;
		stemQ[k].hh = (top - bottom) * 0.5f;
		stemOn[k] = true;
	};
	if (d->wristHave) {
		if (menuWrist)
			makeStem(0, menuQ);
		else if (noticeWrist)
			makeStem(0, noticeQ);
		else if (helpWrist)
			makeStem(0, content[kPanelHelp]);
		else if (in.screenOnWrist)
			makeStem(0, screenQuad);
	}
	if (d->mapHave && atlasWrist && visible[kPanelAtlas])
		makeStem(1, content[kPanelAtlas]);
	// (1.4) Plus de tige : la gâchette tenue sur la fenêtre même, puis la main levée ou baissée de plus de
	// 2 cm, la fenêtre monte ou descend (seulement de haut en bas ; un simple clic reste un clic).
	if (d->liftCand && !d->stemDrag) {
		if (!in.triggerDown || !stemOn[d->liftCand - 1]) {
			d->liftCand = 0;
		} else {
			const float den = dot(in.dir, d->stemN);
			if (fabsf(den) > 1e-3f) {
				const float t = dot(d->stemP - in.tip, d->stemN) / den;
				if (t > 0.0f && fabsf(in.tip.y + in.dir.y * t - d->stemY0) > 0.02f) {
					d->stemDrag = d->liftCand;
					d->liftCand = 0;
				}
			}
		}
	}
	if (d->stemDrag) {
		if (!in.triggerDown || !stemOn[d->stemDrag - 1]) {
			d->stemDrag = 0;
			out.wristLiftChanged = true;
		} else {
			out.dragging = true;
			const float den = dot(in.dir, d->stemN);
			if (fabsf(den) > 1e-3f) {
				const float t = dot(d->stemP - in.tip, d->stemN) / den;
				if (t > 0.0f) {
					const float lift = clampf(d->stemLift0 + (in.tip.y + in.dir.y * t) - d->stemY0, kWristLiftMin, kWristLiftMax);
					(d->stemDrag == 1 ? d->wristMenuLift : d->wristMapLift) = lift;
				}
			}
		}
	}
	for (int i = 0; i < kUiPanelCount; i++)
		cornerMargin[i] = clampf(0.012f * panelDist[i], 0.004f, 0.012f) + 0.004f;
	// (0.96-0.98 : sans cadre — au poignet, le cinéma, un menu montré seul — l'équerre tout contre le coin)
	cornerMargin[kUiPanelCount] = in.screenOnWrist || in.cinemaOn || in.screenFrameless ? 0.006f : (in.crt ? 0.095f : kFrameRim + 0.003f) * in.dispW;
	// (le grand bloc s'agrandit par les coins de son cadre, autour des personnages)
	if (frameVis)
		cornerMargin[kPanelParty] = clampf(0.012f * panelDist[kPanelParty], 0.004f, 0.012f) + blockThin + 0.004f;

	// Coin tenu : la fenêtre grandit ou rapetisse autour de son centre, le coin suit le doigt.
	if (d->resize != -1) {
		const Quad &q = targetQuad(d->resize);
		float m = targetMargin(d->resize), t, x, y;
		out.dragging = true;
		if (rayQuad(in.tip, in.dir, q, t, x, y)) {
			float dd = sqrtf(x * q.hw * x * q.hw + y * q.hh * y * q.hh);
			float cornerDist = sqrtf((q.hw + m) * (q.hw + m) + (q.hh + m) * (q.hh + m));
			if (dd > 0.01f && cornerDist > 0.01f && d->resizeRef > 0.05f) {
				float ratio = clampf(dd / d->resizeRef / cornerDist, 0.90f, 1.10f);
				if (d->resize == Impl::kScreenTarget) {
					out.screenResizing = true;
					out.screenZoom = ratio;
				} else if (d->resize == Impl::kWristMenuTarget || d->resize == Impl::kWristNoticeTarget || (d->resize == kPanelHelp && helpWrist)) {
					// (0.96) Les menus au poignet : une seule échelle pour tous, ils restent collés au poignet.
					d->wristMenuScale = clampf(d->wristMenuScale * ratio, kWristMenuMinScale, kWristMenuMaxScale);
				} else if (d->resize == kPanelAtlas && atlasWrist) {
					// (0.95) La carte au poignet : seule sa taille change, elle reste collée au poignet.
					d->wristMapHalfW = clampf(d->wristMapHalfW * ratio, kWristMapMinHalfW, kWristMapMaxHalfW);
				} else {
					UiPlacement &pl = d->resize == Impl::kSheetTarget ? d->sheetPl : placement[d->resize];
					pl.scale = clampf(pl.scale * ratio, 0.0004f, 0.02f);
					// (l'inventaire collé : tout le bloc grandit)
					if (d->resize != kPanelParty && Impl::isBlock(d->resize) && (d->grouped() || d->columnView()) && !d->pieceOff(d->resize))
						placement[kPanelParty].scale = clampf(placement[kPanelParty].scale * ratio, 0.0004f, 0.02f);
				}
			}
		}
	}

	for (int i = 0; i < kUiPanelCount; i++)
		d->shownC[i] = content[i].c;
}

// (1.9) L'invitation du premier lancement et les astuces, au même endroit : un peu sous le regard, à portée de
// lecture ; la note suit la tête sans à-coups, et s'efface quand on regarde sa montre (le bouton lui-même prend
// le relais).
void Ui::Frame::placeTip() {
	const bool gearLooked = gearVisible && dot(normalize(gearQ.c - in.headPos), in.headDir) > 0.90f;
	const bool watchTip = in.gearHint || in.tipId == kTipFloppy || in.tipId == kTipRest;
	tipVisible = placed && !d->menuOpen && !(gearLooked && watchTip) && (in.gearHint ? d->hintTex != 0 : in.tipId >= 0 && d->tipTex);
	out.tipShown = tipVisible && !in.gearHint;
	if (!in.gearHint && in.tipId < 0)
		d->hintPlaced = false; // (la prochaine paraît droit devant)
	tipBeside = false;
	if (!tipVisible)
		return;
	Vec3 flat = {in.headDir.x, 0.0f, in.headDir.z};
	float fl = length(flat);
	flat = fl > 1e-3f ? flat * (1.0f / fl) : Vec3{0, 0, -1};
	Vec3 target = in.headPos + flat * 0.80f + Vec3{0, -0.36f, 0};
	const float tall = (float)(in.gearHint ? kHintH : d->tipH) / (float)kHintW;
	// (1.12.2) Une note qui parle d'une fenêtre se pose à côté d'elle, jamais dessus ni derrière : le sac ouvert,
	// près de son onglet du tri ; sa rangée fermée, juste au-dessus ; l'atlas, sur son bord du bas, devant lui.
	if (!in.gearHint && (in.tipId == kTipAtlasUse || in.tipId == kTipInventory)) {
		const int panel = in.tipId == kTipAtlasUse ? kPanelAtlas : kPanelInventory;
		if (visible[panel]) {
			const Quad &q = content[panel];
			tipQ.hw = panel == kPanelAtlas ? fminf(0.21f, q.hw * 0.95f) : 0.21f;
			tipQ.hh = tipQ.hw * tall;
			const Vec3 front = cross(q.r, q.u);
			if (panel == kPanelAtlas)
				tipQ.c = q.c - q.u * q.hh + front * 0.02f;
			else
				tipQ.c = q.c + q.u * (q.hh + 0.02f + tipQ.hh) + front * 0.02f;
			tipQ.r = q.r;
			tipQ.u = q.u;
			d->hintPlaced = false;
			tipBeside = true;
			return;
		}
	}
	if (!d->hintPlaced) {
		d->hintPos = target;
		d->hintPlaced = true;
	}
	d->hintPos = d->hintPos + (target - d->hintPos) * clampf(in.dt * 2.0f, 0.0f, 1.0f);
	Vec3 n = in.headPos - d->hintPos;
	float nl = length(n);
	n = nl > 1e-3f ? n * (1.0f / nl) : Vec3{0, 0, 1};
	Vec3 r = cross({0, 1, 0}, n);
	float rl = length(r);
	r = rl > 1e-4f ? r * (1.0f / rl) : Vec3{1, 0, 0};
	tipQ.c = d->hintPos;
	tipQ.r = r;
	tipQ.u = cross(n, r);
	tipQ.hw = 0.21f;
	tipQ.hh = 0.21f * tall;
}

// (1.23) « Grouped-fade » : le bloc (ou l'atlas) que la tête a devant un objet, ou un mur tout proche, s'efface ; le doigt
// passe alors au travers. Il reste plein tant que le doigt est dessus (on s'en sert) ou qu'un objet est tenu (l'application
// donne alors fadeBehind = 0), et revient dès que la tête regarde ailleurs.
void Ui::Frame::fade() {
	const bool use = d->hudMode == 3 && d->dungeonMode;
	auto on = [&](int g, Vec3 o, Vec3 v, float m) {
		auto in1 = [&](const Quad &q) {
			float t, x, y;
			return rayQuad(o, v, q, t, x, y) && fabsf(x) <= m && fabsf(y) <= m;
		};
		if (g == 0 && frameVis && in1(frameQ))
			return true;
		for (int i = 0; i < kUiPanelCount; i++)
			if (visible[i] && Impl::fadeGroup(i) == g && !(i == kPanelAtlas && atlasWrist) && in1(content[i]))
				return true;
		return false;
	};
	for (int g = 0; g < 2; g++) {
		const bool busy = !use || d->drag != -1 || d->resize != -1 || (in.fadeBehind == 0 && !d->fadeOn[g]);
		if (busy) {
			d->fadeOn[g] = false;
			d->fadeT[g] = 0.0f;
		} else {
			const bool seen = in.fadeBehind != 0 && on(g, in.headPos, in.headDir, d->fadeOn[g] ? 1.25f : 1.05f);
			if (d->fadeOn[g]) {
				d->fadeT[g] = seen ? 0.0f : d->fadeT[g] + in.dt;
				if (d->fadeT[g] > 0.35f) {
					d->fadeOn[g] = false;
					d->fadeT[g] = 0.0f;
				}
			} else {
				const bool used = in.aimValid && on(g, in.tip, in.dir, 1.0f) && !(in.fadeBehind == 2 && in.fadeAim);
				d->fadeT[g] = seen && !used ? d->fadeT[g] + in.dt : 0.0f;
				if (d->fadeT[g] > (in.fadeBehind == 2 ? 0.25f : 0.8f)) {
					d->fadeOn[g] = true;
					d->fadeT[g] = 0.0f;
				}
			}
		}
		const float step = in.dt / 0.2f;
		d->fadeAmt[g] = !use ? 0.0f : clampf(d->fadeAmt[g] + (d->fadeOn[g] ? step : -step), 0.0f, 1.0f);
	}
}

// (1.28) La colonne : pendant une scène ou un dialogue, elle disparaît (le livre reçu, lui, s'y forme : elle reste). Devant le
// bouton d'une porte : regardé à travers elle, elle s'éclaircit ; visé par la main, elle s'efface et le doigt passe.
void Ui::Frame::columnFade() {
	const bool use = d->columnView();
	const bool hide = use && (in.menuHide || (in.columnHide && !in.scrollGift && in.time >= d->giftUntil));
	// (une scène arrive d'un coup : la colonne part d'un coup ; elle revient en douceur)
	d->hideFade = !use ? 0.0f : hide && in.cinemaOn ? 1.0f : clampf(d->hideFade + (hide ? in.dt : -in.dt) / 0.2f, 0.0f, 1.0f);
	auto covers = [&](Vec3 o, Vec3 v) {
		auto on = [&](const Quad &q) {
			float t, x, y;
			return rayQuad(o, v, q, t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f;
		};
		return (btnVis[kBtnPlate] && on(btnQ[kBtnPlate])) || (bagVis && on(bagQ)) || (sheetVis && on(sheetQ)) || (visible[kPanelSpells] && on(content[kPanelSpells]));
	};
	const bool idle = use && !hide && !in.cinemaOn && d->drag == -1 && d->resize == -1;
	auto latch = [&](bool want, bool &on, float &t, float &outT, float after) {
		if (on) {
			outT = want ? 0.0f : outT + in.dt;
			if (outT > 0.35f || !idle) {
				on = false;
				t = outT = 0.0f;
			}
		} else {
			t = want ? t + in.dt : 0.0f;
			if (t > after) {
				on = true;
				outT = 0.0f;
			}
		}
	};
	const bool hand = in.aimValid && covers(in.tip, in.dir);
	latch(idle && in.doorAim && hand, d->doorThrough, d->doorT, d->doorOutT, 0.15f);
	latch(idle && in.doorSeen && covers(in.headPos, in.headDir) && !(hand && !in.doorAim), d->doorLook, d->lookT, d->lookOutT, 0.35f);
	const float want = d->doorThrough ? 0.85f : d->doorLook ? 0.60f : 0.0f, step = in.dt / 0.2f;
	d->doorFade = !use ? 0.0f : d->doorFade < want ? fminf(want, d->doorFade + step) : fmaxf(want, d->doorFade - step);
}

void Ui::Frame::aim() {
	fade();
	columnFade();
	auto gone = [&](int i) { // (effacée : le doigt passe au travers)
		if (i >= 0 && i < kUiPanelCount && Impl::isBlock(i) && d->columnView() && (d->doorThrough || d->hideFade > 0.5f))
			return true;
		const int g = i < 0 || i >= kUiPanelCount ? -1 : Impl::fadeGroup(i);
		return g >= 0 && d->fadeOn[g] && !(i == kPanelAtlas && atlasWrist);
	};
	placeTip();
	// --- 3. Que vise le doigt ? ---
	// Repli : quand le doigt passe juste à côté d'une fenêtre, on prend la plus proche.
	int nearKind = kHitNone, nearIndex = -1;
	float nearExcess = 1e9f, nearT = 0, nearX = 0, nearY = 0;
	d->lastHotKey = d->hotKey;
	d->hotKey = -1;
	bestT = fminf(bestT, in.coverT);
	if (d->ctlGrab >= 0) { // (1.34) une manette tenue
		if (in.triggerDown && in.aimValid && d->helpBar) {
			// (1.37.1 : tenue à la gâchette, de nouveau ; le joystick droit seul la tourne, la main qui la tient ne la fait pas bouger)
			const float a = in.stickX * 2.6f * in.dt, b = -in.stickY * 2.6f * in.dt;
			Quat q = multiply(multiply(quatAxisAngle({0, 1, 0}, a), quatAxisAngle({1, 0, 0}, b)), d->ctlTurn[d->ctlGrab]);
			const float len = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
			d->ctlTurn[d->ctlGrab] = {q.x / len, q.y / len, q.z / len, q.w / len};
			out.dragging = true;
			return;
		}
		d->ctlGrab = -1;
		out.released = true;
	}
	if (in.aimValid && d->drag == -1 && d->resize == -1) {
		for (int k = 0; k < 2; k++) { // (1.2 : les tiges, un peu plus larges à viser qu'à voir)
			if (true || !stemOn[k] || d->stemDrag) // (1.4 : plus de tige à viser)
				continue;
			Quad h = stemQ[k];
			h.hw = 0.012f;
			float t, x, y;
			if (rayQuad(in.tip, in.dir, h, t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && t < bestT) {
				bestT = t;
				hitKind = kHitStem;
				hitIndex = k;
				hx = x;
				hy = y;
			}
		}
		for (int i = 0; i < kHandleCount; i++) {
			if (!handleShown(i) || gone(i))
				continue;
			float t, x, y;
			// Zone de prise un peu plus généreuse que la poignée dessinée
			bool upright = handle[i].hh > handle[i].hw;
			if (rayQuad(in.tip, in.dir, handle[i], t, x, y) && t < bestT && fabsf(x) <= (upright ? 1.35f : 1.15f) && fabsf(y) <= (upright ? 1.15f : 1.35f)) {
				bestT = t; hitKind = kHitHandle; hitIndex = i; hx = x; hy = y;
			}
		}
		for (int i = 0; i < kUiPanelCount; i++) {
			if (!visible[i] || gone(i))
				continue;
			float t, x, y;
			if (!rayQuad(in.tip, in.dir, content[i], t, x, y))
				continue;
			if (fabsf(x) <= 1.0f && fabsf(y) <= 1.0f) {
				if (t < bestT) {
					bestT = t; hitKind = kHitPanel; hitIndex = i; hx = x; hy = y;
				}
			} else {
				float e = fmaxf((fabsf(x) - 1.0f) * content[i].hw, (fabsf(y) - 1.0f) * content[i].hh);
				if (e < 0.05f * t && e < nearExcess) {
					nearExcess = e; nearKind = kHitPanel; nearIndex = i; nearT = t;
					nearX = clampf(x, -1.0f, 1.0f); nearY = clampf(y, -1.0f, 1.0f);
				}
			}
		}
		if (tipVisible && !in.gearHint) { // (1.9) une astuce : visée, un clic la ferme
			float t, x, y;
			if (rayQuad(in.tip, in.dir, tipQ, t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && t < bestT) {
				bestT = t; hitKind = kHitTip; hitIndex = 0; hx = x; hy = y;
			}
		}
		// L'engrenage et le menu du poignet
		for (int w = 0; w < 6; w++) {
			if (w == 0 ? !gearVisible : w == 1 ? !d->menuOpen : w == 2 ? !d->noticeOpen : w == 3 ? !palmVisible : w == 4 ? !floppyVisible : !undoVisible)
				continue;
			float t, x, y;
			if (rayQuad(in.tip, in.dir, w == 0 ? gearQ : w == 1 ? menuQ : w == 2 ? noticeQ : w == 3 ? palmQ : w == 4 ? floppyQ : undoQ, t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && t < bestT) {
				bestT = t; hitKind = kHitWrist; hitIndex = w; hx = x; hy = y;
			}
		}
		// (0.98) La bande de pierre du bras
		if (stripVisible) {
			float t, x, y;
			if (rayQuad(in.tip, in.dir, stripQ, t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && t < bestT) {
				bestT = t; hitKind = kHitIcon; hx = x; hy = y;
				hitIndex = stripFirst + (int)((x + 1.0f) * 0.5f * (float)(Impl::kIconCount - stripFirst));
				hitIndex = hitIndex < stripFirst ? stripFirst : hitIndex >= Impl::kIconCount ? Impl::kIconCount - 1 : hitIndex;
			}
		}
		for (int h = 0; h < 2 && d->helpBar; h++) { // (1.34)
			const float t = dot(ctlC[h] - in.tip, in.dir);
			if (t > 0.0f && t < bestT && length(in.tip + in.dir * t - ctlC[h]) < ctlR) {
				bestT = t; hitKind = kHitControl; hitIndex = h; hx = hy = 0.0f;
			}
		}
		if (sheetVis && !gone(kPanelInventory)) {
			float t, x, y;
			if (rayQuad(in.tip, in.dir, sheetQ, t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && t < bestT) {
				bestT = t; hitKind = kHitSheet; hitIndex = 0; hx = x; hy = y;
			}
		}
		for (int b = 0; b < kBtnCount; b++) {
			float t, x, y;
			if (btnVis[b] && !gone(kPanelInventory) && rayQuad(in.tip, in.dir, btnQ[b], t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && t < bestT) {
				bestT = t; hitKind = kHitButton; hitIndex = b; hx = x; hy = y;
			}
		}
		// (1.10.1 : où le rayon touche l'écran courbe du cinéma, déplié, pour ses coins)
		float curvedA = 0.0f, curvedT = -1.0f, curvedX = 0.0f, curvedY = 0.0f;
		// L'écran principal (la dalle du moniteur cathodique est bombée : on affine le point d'impact)
		if (!in.screenHidden) {
			Vec3 origin = rotate(screenInv, in.tip - in.screenPos);
			Vec3 dir = rotate(screenInv, in.dir);
			const float R = in.curveRadius;
			if (R > 0.05f && !in.crt && dir.z < -1e-4f) {
				// Mode cinéma : l'écran courbe, un cylindre vertical d'axe (0, y, R), le joueur dedans.
				const float A = atanf(in.dispW * 0.5f / R);
				curvedA = A;
				const float ox = origin.x, oz = origin.z - R;
				const float a2 = dir.x * dir.x + dir.z * dir.z, b = 2.0f * (ox * dir.x + oz * dir.z), c = ox * ox + oz * oz - R * R;
				const float disc = b * b - 4.0f * a2 * c;
				if (a2 > 1e-8f && disc >= 0.0f) {
					const float t = (-b + sqrtf(disc)) / (2.0f * a2);
					const Vec3 hit = origin + dir * t;
					if (t > 0.0f) {
						const float ang = atan2f(hit.x, R - hit.z);
						curvedT = t;
						curvedX = ang * R;
						curvedY = hit.y;
						float u = (ang / A + 1.0f) * 0.5f, v = 0.5f - hit.y / in.dispH;
						float e = fmaxf((fabsf(ang) - A) * R, fmaxf(-v, v - 1.0f) * in.dispH);
						screenU01 = clampf(u, 0.0f, 1.0f);
						screenV01 = clampf(v, 0.0f, 1.0f);
						screenZ = 0.0f;
						if (e <= 0.0f) {
							if (t < bestT) {
								bestT = t; hitKind = kHitScreen; hitIndex = 0;
							}
						} else if (e < 0.05f * t && e < nearExcess) {
							nearExcess = e; nearKind = kHitScreen; nearIndex = 0; nearT = t;
						}
						screenHitOk = true;
					}
				}
			} else if (dir.z < -1e-4f && origin.z > 0.0f) {
				float zPlane = 0.0f, t = 0.0f;
				Vec3 hit = origin;
				for (int it = 0; it < (in.crt ? 3 : 1); it++) {
					t = (zPlane - origin.z) / dir.z;
					hit = origin + dir * t;
					if (in.crt)
						zPlane = in.dispW * crtGlassZ(hit.x / in.dispW, hit.y / in.dispW);
				}
				float u = hit.x / in.dispW + 0.5f, v = 0.5f - hit.y / in.dispH;
				float e = fmaxf(fmaxf(-u, u - 1.0f) * in.dispW, fmaxf(-v, v - 1.0f) * in.dispH);
				screenU01 = clampf(u, 0.0f, 1.0f);
				screenV01 = clampf(v, 0.0f, 1.0f);
				screenZ = zPlane;
				if (e <= 0.0f) {
					if (t < bestT) {
						bestT = t; hitKind = kHitScreen; hitIndex = 0;
					}
				} else if (e < 0.05f * t && e < nearExcess) {
					nearExcess = e; nearKind = kHitScreen; nearIndex = 0; nearT = t;
				}
				screenHitOk = true;
			}
		}
		// Les coins
		{
			float cornerT = 1e9f, cornerBest = 1e9f;
			for (int i = 0; i <= kUiPanelCount; i++) {
				if (i < kUiPanelCount ? !visible[i] || gone(i) : (in.screenHidden || in.screenLocked))
					continue;
				const bool openInv = frameVis && d->invExpanded && !d->columnView() && visible[kPanelInventory] && in.invRgb;
				if (frameVis && i != kPanelParty && Impl::isBlock(i) && !(openInv && i == kPanelInventory) && !d->pieceOff(i))
					continue; // (les coins du bloc sont ceux de son cadre)
				const Quad &q = i < kUiPanelCount ? targetQuad(i) : screenQuad;
				float t, x, y;
				if (!rayQuad(in.tip, in.dir, q, t, x, y))
					continue;
				// (1.10.1) L'écran courbe : ses coins sont en avant du plan, vus plus loin du centre ; on vise sur
				// la courbe (l'équerre tombait sur l'image, à côté du vrai coin).
				const bool curved = i == kUiPanelCount && curvedA > 0.0f;
				if (curved && curvedT <= 0.0f)
					continue;
				const float cx = curved ? curvedX / (curvedA * in.curveRadius) : x, cy = curved ? curvedY / q.hh : y;
				if (fabsf(cx) <= 1.0f && fabsf(cy) <= 1.0f)
					continue; // à l'intérieur, les clics sont pour le jeu
				if (openInv && ((i == kPanelInventory && y < 0.0f) || (i == kPanelParty && y > 0.0f)))
					continue; // (1.10 : inventaire ouvert, le haut du bloc est le sien)
				// (la zone de prise et l'équerre suivent la taille de la fenêtre)
				const float small = fminf(q.hw, q.hh);
				float m = targetMargin(i < kUiPanelCount ? i : Impl::kScreenTarget);
				float px = fabsf(x) * q.hw - (q.hw + m), py = fabsf(y) * q.hh - (q.hh + m);
				if (curved) {
					px = fabsf(curvedX) - (curvedA * in.curveRadius + m);
					py = fabsf(curvedY) - (q.hh + m);
					t = curvedT;
				}
				float e = sqrtf(px * px + py * py);
				// (1.10 : la carte au poignet, tout près, avait moins de 1,5 cm à viser)
				// (1.27.1 : le sac et le livre décollés, étroits, avaient à peine 2 cm à viser)
				const float reach = i == kPanelAtlas && atlasWrist ? 0.035f : d->pieceOff(i) ? fminf(0.05f * t, 0.045f) : fminf(0.045f * t, 0.5f * small + 0.012f);
				if (e < reach && e < cornerBest) {
					cornerBest = e; cornerT = t;
					cornerTarget = i < kUiPanelCount ? i : Impl::kScreenTarget;
					cornerSx = x < 0.0f ? -1.0f : 1.0f;
					cornerSy = y < 0.0f ? -1.0f : 1.0f;
					float dd = sqrtf(x * q.hw * x * q.hw + y * q.hh * y * q.hh);
					cornerK = dd / sqrtf((q.hw + m) * (q.hw + m) + (q.hh + m) * (q.hh + m));
				}
			}
			// (0.96) Les coins des menus au poignet.
			for (int k = 0; k < 3; k++) { // (1.35 : et ceux de la fiche décollée)
				if (k == 0 ? !menuWrist : k == 1 ? !noticeWrist : !(sheetVis && d->sheetOff && !d->sceneCol && !gone(kPanelInventory)))
					continue;
				const int target = k == 0 ? Impl::kWristMenuTarget : k == 1 ? Impl::kWristNoticeTarget : Impl::kSheetTarget;
				const Quad &q = k == 0 ? menuQ : k == 1 ? noticeQ : sheetQ;
				float t, x, y;
				if (!rayQuad(in.tip, in.dir, q, t, x, y) || (fabsf(x) <= 1.0f && fabsf(y) <= 1.0f))
					continue;
				const float small = fminf(q.hw, q.hh);
				const float m = targetMargin(target);
				float px = fabsf(x) * q.hw - (q.hw + m), py = fabsf(y) * q.hh - (q.hh + m);
				float e = sqrtf(px * px + py * py);
				if (e < fminf(0.045f * t, 0.5f * small + 0.012f) && e < cornerBest) {
					cornerBest = e; cornerT = t;
					cornerTarget = target;
					cornerSx = x < 0.0f ? -1.0f : 1.0f;
					cornerSy = y < 0.0f ? -1.0f : 1.0f;
					float dd = sqrtf(x * q.hw * x * q.hw + y * q.hh * y * q.hh);
					cornerK = dd / sqrtf((q.hw + m) * (q.hw + m) + (q.hh + m) * (q.hh + m));
				}
			}
			// Une poignée garde la priorité ; une fenêtre placée devant le coin aussi.
			if (cornerTarget != -1 && cornerT < in.coverT && hitKind != kHitHandle && (hitKind == kHitNone || cornerT < bestT - 0.01f)) {
				hitKind = kHitCorner;
				bestT = cornerT;
			} else {
				cornerTarget = -1;
			}
		}
		if (hitKind == kHitNone && nearKind != kHitNone) {
			hitKind = nearKind; hitIndex = nearIndex; bestT = nearT; hx = nearX; hy = nearY;
		}
	}

}

void Ui::Frame::click() {
	for (int i = 0; i < kHandleCount; i++)
		handleGlow[i] = 0.0f;
	if (d->drag != -1 && d->drag != Impl::kSheetTarget)
		handleGlow[d->drag == Impl::kScreenTarget ? kHandleScreen : d->drag] = 1.0f;
	out.pointerLong = hitKind != kHitScreen && hitKind != kHitPanel && hitKind != kHitWrist && hitKind != kHitButton;
	// Une touche du clavier enfoncée (au doigt pointé ou du bout du doigt)
	auto pressKey = [&](int idx) {
		if (idx < 0 || idx >= (int)d->keys.size())
			return;
		const Key &key = d->keys[idx];
		out.clicked = out.keyPressed = true;
		d->pressKey = idx;
		d->pressFlash = 0.15f;
		if (key.action == -1) {
			d->shift = !d->shift;
			d->kbDirty = true;
		} else if (key.action != kUiActionNone) {
			out.action = key.action;
		} else if (d->naming && key.key) {
			// Le nom d'un nouveau profil de manettes
			const unsigned c = key.key;
			if (c == 13 || c == 27) {
				if (c == 13) {
					std::string nm = d->nameText;
					while (!nm.empty() && nm.back() == ' ')
						nm.pop_back();
					if (nm.empty())
						nm = "Profil " + std::to_string(d->profiles.size());
					uint8_t fns[kSlotCount];
					memcpy(fns, d->draft, kSlotCount);
					addProfile(nm, fns);
					selectProfile(nm.substr(0, 18));
					out.layoutChanged = true;
				}
				d->naming = false;
				out.action = kUiActionCloseKeyboard;
			} else if (c == 8) {
				if (!d->nameText.empty())
					d->nameText.pop_back();
			} else if (c >= 32 && c < 127 && d->nameText.size() < 18) {
				const bool letter = c >= 'a' && c <= 'z';
				d->nameText += (char)(letter && d->shift ? c - 32 : c);
				if (d->shift) {
					d->shift = false;
					d->kbDirty = true;
				}
			}
			d->editDirty = true;
		} else if (key.key && out.keyCount < 4) {
			bool letter = key.key >= 'a' && key.key <= 'z';
			out.keys[out.keyCount] = key.key;
			out.keyMods[out.keyCount] = (letter && d->shift) ? kUiModShift : 0;
			out.keyCount++;
			if (d->shift) {
				d->shift = false;
				d->kbDirty = true;
			}
		}
	};
	// Du bout du doigt : l'index qui traverse la surface du clavier enfonce la touche dessous ; il faut
	// le ressortir (2 cm) pour taper la suivante.
	for (int h = 0; h < 2; h++) {
		bool near = false;
		// (1.15 : au bras, l'index de cette main-là est toujours tout près : elle ne tape pas)
		if (in.pokeValid[h] && visible[kPanelKeyboard] && d->drag == -1 && !(keyboardWrist && h == (d->leftHanded ? 1 : 0))) {
			const Quad &q = content[kPanelKeyboard];
			const Vec3 n = cross(q.r, q.u);
			const float side = dot(in.anchorPos - q.c, n) >= 0.0f ? 1.0f : -1.0f;
			const Vec3 rel = in.poke[h] - q.c;
			const float dist = side * dot(rel, n), x = dot(rel, q.r) / q.hw, y = dot(rel, q.u) / q.hh;
			if (fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && dist > -0.06f && dist < 0.10f) {
				near = true;
				if (dist > 0.02f) {
					d->pokeArmed[h] = true;
				} else if (dist < 0.006f && d->pokeArmed[h]) {
					d->pokeArmed[h] = false;
					const float u = (x + 1.0f) * 0.5f, v = (1.0f - y) * 0.5f;
					const int col = (int)(u * (float)kCols), row = (int)(v * (float)kKbH / (float)kCellH);
					for (size_t k = 0; k < d->keys.size(); k++) {
						const Key &key = d->keys[k];
						if (key.row == row && col >= key.col && col < key.col + key.span) {
							pressKey((int)k);
							out.pokeHand = h;
							break;
						}
					}
				}
			}
		}
		if (!near)
			d->pokeArmed[h] = true;
	}
	// Ce qu'une gâchette maintenue déplacerait (voir update).
	d->lastHoldable = false;
	bool onKey = false; // (1.28.1)
	if (hitKind == kHitPanel && hitIndex == kPanelKeyboard) {
		float t, x, y;
		if (rayQuad(in.tip, in.dir, content[kPanelKeyboard], t, x, y)) {
			const int col = (int)((x + 1.0f) * 0.5f * (float)kCols), row = (int)((1.0f - y) * 0.5f * (float)kKbH / (float)kCellH);
			for (const Key &key : d->keys)
				onKey = onKey || (key.row == row && col >= key.col && col < key.col + key.span);
		}
	}
	if (in.aimValid && d->drag == -1 && d->resize == -1 && ((hitKind == kHitPanel && hitIndex >= 0 && hitIndex < kUiPanelCount && !(hitIndex == kPanelKeyboard && (keyboardWrist || onKey)) /* (1.28.1 : une touche part dès l'appui ; avant, au relâcher, la main déjà ailleurs) */ && !(hitIndex == kPanelAtlas && atlasWrist) && !(hitIndex == kPanelHelp && (helpWrist || menuInScreen))) || (hitKind == kHitScreen && !in.screenHidden && !in.screenLocked && !in.screenOnWrist))) {
		const Vec3 p = in.tip + in.dir * bestT;
		d->lastHoldable = true;
		d->lastHoldTarget = hitKind == kHitScreen ? Impl::kScreenTarget : hitIndex;
		d->lastHoldT = bestT;
		d->lastHoldOffset = (hitKind == kHitScreen ? in.screenPos : hitIndex == kPanelHelp ? content[hitIndex].c + helpShift : content[hitIndex].c) - p;
	}

	if (in.aimValid && d->drag == -1 && d->resize == -1 && hitKind == kHitSheet && !d->sceneCol) { // (1.35)
		d->lastHoldable = true;
		d->lastHoldTarget = Impl::kSheetTarget;
		d->lastHoldT = bestT;
		d->lastHoldOffset = sheetQ.c - (in.tip + in.dir * bestT);
	}

	// (1.4) La gâchette appuyée sur une fenêtre du poignet : peut-être pour la monter ou la descendre.
	if (in.triggerPressed && !d->stemDrag) {
		int k = -1;
		const Quad *wq = nullptr;
		if (hitKind == kHitWrist && hitIndex == 1 && stemOn[0]) {
			k = 0;
			wq = &menuQ;
		} else if (hitKind == kHitWrist && hitIndex == 2 && stemOn[0]) {
			k = 0;
			wq = &noticeQ;
		} else if (hitKind == kHitPanel && hitIndex == kPanelHelp && helpWrist && stemOn[0]) {
			k = 0;
			wq = &content[kPanelHelp];
		} else if (hitKind == kHitPanel && hitIndex == kPanelAtlas && stemOn[1]) {
			k = 1;
			wq = &content[kPanelAtlas];
		}
		if (wq) {
			d->liftCand = k + 1;
			d->stemP = wq->c;
			d->stemN = normalize(cross(wq->r, wq->u));
			const float den = dot(in.dir, d->stemN);
			const float t = fabsf(den) > 1e-3f ? dot(d->stemP - in.tip, d->stemN) / den : 0.0f;
			d->stemY0 = in.tip.y + in.dir.y * t;
			d->stemLift0 = k == 0 ? d->wristMenuLift : d->wristMapLift;
		}
	}
	if (hitKind == kHitScreen && screenHitOk) {
		out.pointerValid = true;
		out.buttonsToGame = true;
		out.hitValid = true;
		out.hitRadius = 0.0f;
		float rowY = screenV01 * (in.cropH + in.bandH);
		if (in.bandH > 0.0f && rowY > in.cropH) {
			// La bande collée sous la vue : la ligne de messages, ou la boîte de dialogue agrandie.
			out.gu = (in.bandRect[0] + in.bandRect[2] * screenU01) / 320.0f;
			out.gv = (in.bandRect[1] + (rowY - in.cropH) * in.bandRect[3] / in.bandH) / 200.0f;
		} else {
			out.gu = (in.cropX + in.cropW * screenU01) / 320.0f;
			out.gv = (in.cropY + rowY) / 200.0f;
		}
		Vec3 local{(screenU01 - 0.5f) * in.dispW, (0.5f - screenV01) * in.dispH, screenZ + 0.004f};
		Vec3 right{1, 0, 0};
		if (in.curveRadius > 0.05f && !in.crt) {
			const float R = in.curveRadius, ang = (screenU01 * 2.0f - 1.0f) * atanf(in.dispW * 0.5f / R);
			local = cinemaPoint(R, ang, (0.5f - screenV01) * in.dispH) + Vec3{-sinf(ang), 0, cosf(ang)} * 0.004f;
			right = {cosf(ang), 0, sinf(ang)};
		}
		out.hit = rotate(in.screenRot, local) + in.screenPos;
		out.hitRight = rotate(in.screenRot, right);
		out.hitUp = rotate(in.screenRot, Vec3{0, 1, 0});
		out.hitPixel = in.cropW > 0.0f ? in.dispW / in.cropW : 0.0f;
	} else if (hitKind == kHitHandle) {
		handleGlow[hitIndex] = 0.7f;
		const Quad &hq = handle[hitIndex];
		Vec3 p = in.tip + in.dir * bestT;
		out.hitValid = true;
		out.hit = p;
		out.hitRight = hq.r;
		out.hitUp = hq.u;
		out.hitRadius = 0.016f * bestT;
		if (in.triggerPressed) {
			d->drag = hitIndex == kHandleScreen ? Impl::kScreenTarget : hitIndex;
			d->grabDist = bestT;
			d->grabOffset = (hitIndex == kHandleScreen ? in.screenPos : content[hitIndex].c) - p;
			handleGlow[hitIndex] = 1.0f;
			out.grabbed = true;
			out.dragging = true;
			if (d->drag == Impl::kScreenTarget) {
				out.screenDragging = true;
				out.screenCenter = in.screenPos;
			}
		}
	} else if (hitKind == kHitCorner) {
		const Quad &q = targetQuad(cornerTarget);
		out.hitValid = true;
		out.hit = in.tip + in.dir * bestT;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.012f * bestT;
		if (in.triggerPressed) {
			d->resize = cornerTarget;
			d->resizeSx = cornerSx;
			d->resizeSy = cornerSy;
			d->resizeRef = clampf(cornerK, 0.3f, 3.0f);
			out.grabbed = true;
			out.dragging = true;
		}
	} else if (hitKind == kHitStem) {
		const Quad &q = stemQ[hitIndex];
		out.hitValid = true;
		out.hit = q.c + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.002f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.008f * bestT;
		if (in.triggerPressed) {
			d->stemDrag = hitIndex + 1;
			d->stemP = q.c;
			d->stemN = normalize(cross(q.r, q.u));
			d->stemY0 = out.hit.y;
			d->stemLift0 = hitIndex == 0 ? d->wristMenuLift : d->wristMapLift;
			out.grabbed = true;
			out.dragging = true;
		}
	} else if (hitKind == kHitTip) {
		const Quad &q = tipQ;
		out.hitValid = true;
		out.hit = q.c + q.r * (hx * q.hw) + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.001f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.010f * bestT;
		tipHot = true;
		if (in.triggerPressed) {
			out.clicked = true;
			out.tipClosed = true;
		}
	} else if (hitKind == kHitControl) { // (1.34)
		out.hitValid = true;
		out.hit = in.tip + in.dir * (bestT - 0.5f * ctlR);
		out.hitRight = content[kPanelHelp].r;
		out.hitUp = content[kPanelHelp].u;
		out.hitRadius = 0.010f * bestT;
		if (in.triggerPressed) {
			d->ctlGrab = hitIndex;
			out.grabbed = true;
			out.dragging = true;
		}
	} else if (hitKind == kHitSheet) { // (1.33)
		const Quad &q = sheetQ;
		out.hitValid = true;
		out.hit = q.c + q.r * (hx * q.hw) + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.001f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.010f * bestT;
		if (in.triggerPressed) {
			out.clicked = true;
			out.sheetX = (int)clampf((hx + 1.0f) * 104.0f, 0.0f, 207.0f);
			out.sheetY = (int)clampf((1.0f - hy) * 60.0f, 0.0f, 119.0f);
		}
	} else if (hitKind == kHitButton) {
		const Quad &q = btnQ[hitIndex];
		out.hitValid = true;
		out.hit = q.c + q.r * (hx * q.hw) + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.001f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.010f * bestT;
		hotButton = hitIndex;
		if (hitIndex == kBtnCompass && !in.compassBlank) { // (1.25) la boussole : le clic du jeu, comme dans sa colonne
			out.pointerValid = true;
			out.buttonsToGame = true;
			out.gu = clampf((305.0f + hx * 14.0f) / 320.0f, 0.0f, 0.999f);
			out.gv = clampf((12.5f - hy * 12.0f) / 200.0f, 0.0f, 0.999f);
			out.hitPixel = 0.0f;
		}
		if (in.triggerPressed && hitIndex != kBtnPlate && hitIndex != kBtnCompass) {
			out.clicked = true;
			out.invTabUsed = true;
			if (hitIndex == kBtnBag && in.itemInHand) { // (1.30) déposé sur la bourse : rangé
				out.invStore = true;
			} else if (hitIndex == kBtnBag) { // (1.24) le sac ; (1.25.1) ouvert ou fermé, il se rouvre comme il était, sur la barre rapide
				d->colBag = d->colBag > 0 ? 0 : d->colLast;
				d->invRow = 0;
				d->comp[kCompInv].key = -1;
			} else if (hitIndex == kBtnBagSort) { // (tout, sauf la barre rapide : voir le moteur)
				out.invSort = true;
				out.invSortColumns = !d->columnView() ? 0 : d->bagRight ? 2 : 1;
			} else if (hitIndex == kBtnBagSize) {
				d->colBag = d->colLast = d->colBag == 2 ? 1 : 2;
				if (d->bagOff) { // (1.26 : décollé, il grandit aussi vers la gauche ; la barre rapide ne bouge pas)
					const Quad &iq = content[kPanelInventory];
					const float to = d->bagRight ? -1.0f : 1.0f; // (1.28 : ou vers la droite, s'il se colle de ce côté)
					const Vec3 edge = iq.c + iq.r * (to * iq.hw), eye = in.anchorPos + placement[kPanelInventory].eye;
					const float half = (d->colBag == 2 ? 88.0f : 11.0f) * placement[kPanelInventory].scale;
					Vec3 c = edge - iq.r * (to * half); // (il se tourne vers les yeux : son bord droit, lui, ne doit pas bouger)
					for (int k = 0; k < 6; k++)
						c = edge - normalize(cross({0, 1, 0}, normalize(eye - c))) * (to * half);
					setPlace(kPanelInventory, c);
					out.layoutChanged = true;
				}
				d->invRow = 0;
				d->comp[kCompInv].key = -1;
			} else if (hitIndex == kBtnBook) {
				d->colBook = !d->colBook;
			} else if (hitIndex == kBtnRowLeft || hitIndex == kBtnRowRight) {
				ui.stepBag(hitIndex == kBtnRowRight);
			} else if (hitIndex == kBtnExpand) {
				Composite &cc = d->comp[kCompInv];
				const int oldH = cc.h;
				d->invExpanded = !d->invExpanded;
				cc.key = -1;
				d->composeInv(in);
				UiPlacement &pl = placement[kPanelInventory];
				const float dh = (float)(cc.h - oldH) * pixelAspect(kPanelInventory) * pl.scale * 0.5f;
				if (d->splitWins()) // (fenêtre seule : elle s'ouvre vers le haut, le bas reste en place)
					pl.b = clampf(pl.b + atan2f(dh, pl.c), -1.35f, 1.35f);
				out.layoutChanged = true;
			} else if (hitIndex == kBtnUp || hitIndex == kBtnDown) {
				const int row = d->invRow + (hitIndex == kBtnUp ? -1 : 1);
				if (row >= 0 && row <= 5) {
					d->invRow = row;
					d->comp[kCompInv].key = -1;
				}
			}
		}
	} else if (hitKind == kHitIcon) {
		// (0.96) Une icône du poignet : l'atlas ouvre la carte (flottante ou au poignet) ; la lampe, la
		// boussole et la bourse reçoivent le clic du jeu, comme dans la colonne.
		const Quad &q = stripQ;
		out.hitValid = true;
		out.hit = q.c + q.r * (hx * q.hw) + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.001f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.010f * bestT;
		if (in.atlasBarred && hitIndex == Impl::kIconAtlas) {
			// (1.35 : pendant une scène, comme la disquette)
		} else if (in.compassBlank) {
			// (1.17 : la fiche ouverte : le jeu a caché ces icônes, un clic tomberait sur elle)
		} else if (hitIndex == Impl::kIconAtlas && !d->mapClassic && in.map && in.map->available) {
			if (in.triggerPressed) {
				out.action = kUiActionToggleAtlas;
				out.clicked = true;
			}
		} else {
			// (le point visé dans la case, ramené à la colonne du jeu)
			int h = 0;
			const int y0 = Impl::stripRows(hitIndex, h), top = (Impl::kStripCell - h) / 2;
			const float cx = ((hx + 1.0f) * 0.5f * (float)(Impl::kIconCount - stripFirst) - (float)(hitIndex - stripFirst)) * (float)Impl::kStripCell;
			const float cy = clampf((1.0f - hy) * 0.5f * (float)Impl::kStripCell - (float)top, 0.0f, (float)h - 0.5f);
			out.pointerValid = true;
			out.buttonsToGame = true;
			out.gu = clampf((288.0f + cx) / 320.0f, 0.0f, 0.999f);
			out.gv = clampf(((float)y0 + cy) / 200.0f, 0.0f, 0.999f);
			// (1.0 : pas de flèche du jeu sur les icônes, le pointeur de la manette suffit)
			out.hitPixel = 0.0f;
		}
	} else if (hitKind == kHitWrist) {
		const Quad &q = hitIndex == 0 ? gearQ : hitIndex == 1 ? menuQ : hitIndex == 2 ? noticeQ : hitIndex == 3 ? palmQ : hitIndex == 4 ? floppyQ : undoQ;
		out.hitValid = true;
		out.hit = q.c + q.r * (hx * q.hw) + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.001f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.010f * bestT;
		if (hitIndex == 5) {
			// (1.6.2) Annuler le dernier chargement : un clic
			if (in.triggerPressed) {
				out.action = kUiActionUndoLoad;
				out.clicked = true;
			}
		} else if (hitIndex == 4) {
			// La disquette (0.97) : un clic, une sauvegarde rapide (au relâchement) ; tenue 2 s, le
			// chargement de la plus récente (voir plus bas).
			if (in.triggerPressed) {
				d->floppyHold = true;
				d->floppyFired = false;
				d->floppyHeldT = 0.0f;
				out.clicked = true;
			}
		} else if (hitIndex == 3) {
			// Le repos : le bouton ZZZ du jeu
			if (in.triggerPressed) {
				out.restClick = true;
				out.clicked = true;
			}
		} else if (hitIndex == 2 && d->noticeKind >= 3) {
			// Mode développeur : les boutons de la liste ou du rapport
			if (in.triggerPressed) {
				out.clicked = true;
				const float py = (1.0f - hy) * 0.5f * (float)d->noticeH();
				if (py < 38.0f && !noticeWrist) {
					// le titre : la fenêtre se déplace tant que la gâchette est tenue
					d->noticeDrag = true;
					d->noticeDragDist = bestT;
					d->noticeDragOff = out.hit - d->noticePos;
				} else {
					(d->*(d->noticeKind == 4 ? &Ui::Impl::testClick : &Ui::Impl::devClick))((hx + 1.0f) * 0.5f * (float)kNoticeW, py, out);
				}
			}
		} else if (hitIndex == 2) {
			// Le rappel : un clic n'importe où le ferme
			if (in.triggerPressed) {
				d->noticeOpen = false;
				out.clicked = true;
			}
		} else if (hitIndex == 0) {
			if (in.triggerPressed && in.modePending) {
				out.action = kUiActionOpenChooser;
				out.clicked = true;
			} else if (in.triggerPressed && (in.gearOk || d->menuOpen)) {
				// L'engrenage : le menu du jeu (sauvegarder, charger, et les réglages VR).
				out.action = kUiActionGameMenu;
				out.gearMenuOpened = true;
				out.clicked = true;
			} else if (in.triggerPressed) {
				// (0.98) Sans menu du jeu (l'introduction, une scène) : les réglages VR directement.
				d->menuOpen = true;
				d->menuPage = 0;
				d->menuAhead = true;
				d->menuDirty = true;
				out.gearMenuOpened = true;
				out.clicked = true;
			}
		} else {
			const int rows = d->menuRows();
			int hotRow = (int)((1.0f - hy) * 0.5f * (float)d->menuH()) / kMenuRowH;
			hotRow = hotRow < 0 ? 0 : hotRow >= rows ? -1 : hotRow; // (les remerciements : rien)
			d->menuHot = hotRow;
			const int row = hotRow < 0 ? -1 : d->menuItem(hotRow);
			if (in.triggerPressed && row >= 1) {
				out.clicked = true;
				UiComfort &c = d->comfort;
				if (row == 11 || row == 29 || row == 30 || row == 39) {
					// Le sous-menu du confort, et le retour aux réglages ; (1.5) la page « Poignet », et le retour au confort
					d->menuPage = row == 11 || row == 39 ? 1 : row == 30 ? 2 : 0;
					d->menuHot = -1;
					d->menuDirty = true;
				} else if (row >= 31 && row <= 38) {
					// (1.5) moins sur la moitié gauche du bouton, plus sur la droite : 1 cm, 5°
					const float px = (hx + 1.0f) * 0.5f * (float)kMenuW;
					const float dir = px < ((float)kWristSplit + (float)(kMenuW - 12)) * 0.5f ? -1.0f : 1.0f;
					const int k = row >= 35 ? 1 : 0, a = (row - 31) % 4;
					WristAdjust w = d->wristAdj[k];
					if (a == 0)
						w.x += 0.01f * dir;
					else if (a == 2)
						w.z += 0.01f * dir;
					else if (a == 3)
						w.yawDeg += 5.0f * dir;
					if (a == 1) {
						float &lift = k ? d->wristMapLift : d->wristMenuLift;
						lift = clampf(lift + 0.01f * dir, kWristLiftMin, kWristLiftMax);
					} else {
						w.x = clampf(w.x, -0.30f, 0.30f);
						w.z = clampf(w.z, -0.30f, 0.30f);
						w.yawDeg = clampf(w.yawDeg, -90.0f, 90.0f);
						d->wristAdj[k] = w;
					}
					out.wristLiftChanged = true; // (gardés)
					d->menuDirty = true;
				} else if (row == 14) {
					c.tips = !c.tips;
					out.action = kUiActionComfortChanged;
					d->menuDirty = true;
				} else if (row == 40) { // (1.38) la vraie pièce : plus sombre à gauche, plus claire à droite
					const float px = (hx + 1.0f) * 0.5f * (float)kMenuW;
					const int to = c.roomDim + (px < ((float)kMenuSplit + (float)(kMenuW - 12)) * 0.5f ? 1 : -1);
					c.roomDim = to < 0 ? 0 : to > kRoomDimMax ? kRoomDimMax : to;
					out.action = kUiActionComfortChanged;
					d->menuDirty = true;
				} else if (row >= 21 && row <= 28) {
					if (row == 21)
						c.vignette = (c.vignette + 1) % 3;
					else if (row == 22)
						c.step = (c.step + 1) % 3;
					else if (row == 23)
						c.haptics = (c.haptics + 1) % 4;
					else if (row == 24) {
						// (moins sur la moitié gauche du bouton, plus sur la droite)
						const float px = (hx + 1.0f) * 0.5f * (float)kMenuW;
						const int dir = px < ((float)kMenuSplit + (float)(kMenuW - 12)) * 0.5f ? -1 : 1;
						c.brightness = c.brightness + dir < 0 ? 0 : c.brightness + dir >= kBrightnessSteps ? kBrightnessSteps - 1 : c.brightness + dir;
					} else if (row == 26)
						c.presencePause = !c.presencePause;
					else if (row == 27)
						c.spatialAudio = !c.spatialAudio;
					if (row == 28) {
						out.action = kUiActionToggleHanded; // (0.96 : droitier ou gaucher)
					} else if (row == 25) {
						out.action = kUiActionCalibrateHeight;
						d->calibratedAt = in.time;
						d->calibratedShown = true;
					} else {
						out.action = kUiActionComfortChanged;
					}
					d->menuDirty = true;
				} else if (row == 1) {
					out.action = kUiActionToggleDungeon; // le mode VR suivant
				} else if (row == 2) {
					out.action = d->dungeonMode ? kUiActionToggleHud : kUiActionCycleView; // (1.28 : en immersif, l'interface)
				} else if (row == 3) {
					out.action = kUiActionCycleCinema;
				} else if (row == 4) {
					out.action = kUiActionToggleCinemaIntro;
				} else if (row == 10) {
					out.action = kUiActionToggleMapClassic;
				} else if (row == 5 || row == 12) { // (1.38 : les astuces aussi, dans la même fenêtre)
					if (!in.helpOpen || (d->helpMode == 2) == (row == 12))
						out.action = kUiActionToggleHelp;
					d->helpMode = row == 12 ? 2 : 0;
					d->tipPage = 0;
					d->tipListDirty = d->helpDirty = true;
					d->menuOpen = false;
				} else if (row == 13) {
					out.action = kUiActionFirstTime;
				} else if (row == 9) {
					// Mode développeur : un rapport, devant le joueur.
					d->noticeKind = 3;
					d->noticeDirty = true;
					d->noticeOpen = true;
					d->noticeAhead = true;
					d->menuOpen = false;
				} else if (row == 6) {
					// Crédits et prérequis : un petit mot devant le joueur, un clic le ferme.
					d->noticeKind = 1;
					d->noticeDirty = true;
					d->noticeOpen = true;
					d->noticeAhead = true;
					d->menuOpen = false;
				} else {
					d->menuOpen = false;
				}
			}
		}
	} else if (hitKind == kHitPanel) {
		const Quad &q = content[hitIndex];
		out.hitValid = true;
		out.hit = q.c + q.r * (hx * q.hw) + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.001f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.010f * bestT;
		float u = (hx + 1.0f) * 0.5f, v = (1.0f - hy) * 0.5f;
		if (hitIndex == kPanelHelp && in.chooserOpen) {
			// Choix de la vue : un des deux grands boutons.
			int px = (int)(u * (float)kHelpW), py = (int)(v * (float)kChooserH);
			for (int b = 0; b < 3; b++)
				if (px >= kChooseX[b][0] && px < kChooseX[b][1] && py >= kChooseY0 && py < kChooseY1)
					d->chooserHot = b;
			// La langue : 10, 11, 12 (anglais, français, allemand) ; la fenêtre reste ouverte.
			for (int b = 0; b < 3; b++)
				if (px >= kLangX[b][0] && px < kLangX[b][1] && py >= kLangY0 && py < kLangY1)
					d->chooserHot = 10 + b;
			// (1.13) Les notes d'aide : 20 oui, 21 non
			for (int b = 0; b < 2; b++)
				if (px >= kNotesX[b][0] && px < kNotesX[b][1] && py >= kNotesY0 && py < kNotesY1)
					d->chooserHot = 20 + b;
			for (int b = 0; b < 2; b++) // (1.33) les sous-titres : 22 oui, 23 non
				if (px >= kNotesX[b][0] && px < kNotesX[b][1] && py >= kSubsY0 && py < kSubsY1)
					d->chooserHot = 22 + b;
			if (px >= kConfirmX0 && px < kConfirmX1 && py >= kConfirmY0 && py < kConfirmY1)
				d->chooserHot = 30;
			// (1.21) Le mode se choisit sans rien fermer ; « Confirmer » l'applique.
			if (in.triggerPressed && d->chooserHot == 30) {
				out.action = d->chooserView == 0 ? kUiActionChooseClassic : d->chooserView == 1 ? kUiActionChooseMixed : kUiActionChooseImmersive;
				out.clicked = true;
			} else if (in.triggerPressed && d->chooserHot >= 22) {
				out.action = kUiActionChooseSubtitles;
				out.subtitlesOn = d->chooserHot == 22;
				out.clicked = true;
			} else if (in.triggerPressed && d->chooserHot >= 20) {
				out.action = kUiActionChooseTips;
				out.tipsOn = d->chooserHot == 20;
				out.clicked = true;
			} else if (in.triggerPressed && d->chooserHot >= 10) {
				out.action = kUiActionChooseLanguage;
				out.language = d->chooserHot - 10;
				out.clicked = true;
			} else if (in.triggerPressed && d->chooserHot >= 0) {
				d->chooserView = d->chooserHot;
				d->chooserDirty = true;
				out.clicked = true;
			}
		} else if (hitIndex == kPanelHelp && d->helpMode == 0) {
			// L'aide : Modifier (la fenêtre des boutons), l'autre page, Fermer.
			const int px = (int)(u * (float)kHelpW), py = (int)(v * (float)(d->helpBar ? Impl::kBarH : kHelpH));
			for (int k = 0; k < 3; k++)
				if (px >= (d->helpBar ? kBarBtnX : kHelpBtnX)[k][0] && px < (d->helpBar ? kBarBtnX : kHelpBtnX)[k][1] && py >= (d->helpBar ? Impl::kBarBtnY0 : kHelpBtnY0) && py < (d->helpBar ? Impl::kBarBtnY1 : kHelpBtnY1))
					d->helpHot = k;
			if (in.triggerPressed && d->helpHot >= 0) {
				out.clicked = true;
				if (d->helpHot == 0) {
					d->helpMode = 1;
					d->editDirty = true;
				} else if (d->helpHot == 1) { // (1.27.2)
					d->helpPage ^= 1;
					d->helpDirty = true;
				} else {
					out.action = kUiActionCloseHelp;
				}
			}
		} else if (hitIndex == kPanelHelp && d->helpMode == 2) {
			const int px = (int)(u * (float)kHelpW), py = (int)(v * (float)kHelpH);
			for (int k = 0; k < 3; k++)
				if (px >= kHelpBtnX[k][0] && px < kHelpBtnX[k][1] && py >= kHelpBtnY0 && py < kHelpBtnY1)
					d->helpHot = k;
			if (in.triggerPressed && d->helpHot >= 0) {
				out.clicked = true;
				if (d->helpHot == 2) {
					out.action = kUiActionCloseHelp;
				} else {
					d->tipPage += d->helpHot == 0 ? -1 : 1;
					d->tipListDirty = true;
				}
			}
		} else if (hitIndex == kPanelHelp) {
			const int zone = editorZone((int)(u * (float)kHelpW), (int)(v * (float)kHelpH), d->dropSlot);
			d->editHot = zone;
			if (in.triggerPressed && zone >= 0) {
				out.clicked = true;
				const int n = (int)d->profiles.size();
				auto endNaming = [&]() {
					if (d->naming) {
						d->naming = false;
						out.action = kUiActionCloseKeyboard;
					}
				};
				if (zone >= 99) { // (1.31) dans la liste : l'action choisie ; ailleurs, elle se referme
					if (zone >= 100)
						d->draft[d->dropSlot] = (uint8_t)(zone - 100);
					d->dropSlot = -1;
					d->editHot = -1;
					d->helpDirty = d->editDirty = true;
				} else if (zone <= 1) {
					endNaming();
					d->selectProfileIndex((d->activeProfile + (zone ? 1 : n - 1)) % n);
					out.layoutChanged = true; // (le profil choisi est retenu)
				} else if (zone >= 10 && zone < 30) {
					endNaming();
					d->dropSlot = zone - 10;
					d->editHot = -1;
					d->editDirty = true;
				} else if (zone == 30) {
					if (d->activeProfile > 0 && d->draftChanged()) {
						memcpy(d->profiles[d->activeProfile].fn, d->draft, kSlotCount);
						d->helpDirty = d->editDirty = true;
						out.layoutChanged = true;
					}
				} else if (zone == 31) {
					d->naming = true;
					d->namingKbSeen = false;
					d->nameText.clear();
					d->editDirty = true;
					out.action = kUiActionOpenKeyboard;
				} else if (zone == 32) {
					if (d->activeProfile > 0) {
						endNaming();
						d->profiles.erase(d->profiles.begin() + d->activeProfile);
						d->selectProfileIndex(0);
						out.layoutChanged = true;
					}
				} else {
					endNaming();
					d->helpMode = 0;
					d->helpDirty = true;
				}
			}
		} else if (hitIndex == kPanelKeyboard) {
			int col = (int)(u * (float)kCols), row = (int)(v * (float)kKbH / (float)kCellH);
			for (size_t k = 0; k < d->keys.size(); k++) {
				const Key &key = d->keys[k];
				if (key.row == row && col >= key.col && col < key.col + key.span)
					d->hotKey = (int)k;
			}
			// (0.91) Un léger tic dans la main qui vise, quand la touche visée change
			if (d->hotKey >= 0 && d->hotKey != d->lastHotKey)
				out.keyTick = true;
			// (1.28.1) La touche voulue est celle qu'on visait en appuyant : enfoncer la gâchette fait bouger la main. La plus visée du
			// dernier dixième de seconde.
			if (d->keyAim[(d->keyAimPos + 15) & 15].first < in.time)
				d->keyAimPos = (d->keyAimPos + 1) & 15;
			d->keyAim[(d->keyAimPos + 15) & 15].first = in.time;
			d->keyAim[(d->keyAimPos + 15) & 15].second = d->hotKey;
			if (in.triggerPressed) {
				int best = d->hotKey, most = 0;
				for (int a = 0; a < 16; a++) {
					int n = 0;
					for (int b = 0; b < 16; b++)
						n += d->keyAim[a].second >= 0 && d->keyAim[b].second == d->keyAim[a].second && in.time - d->keyAim[b].first < 0.11 ? 1 : 0;
					if (n > most) {
						most = n;
						best = d->keyAim[a].second;
					}
				}
				if (best >= 0)
					pressKey(best);
			}
		} else {
			if (false) {
				// Le bandeau : ouvrir ou replier le livre de sorts. Le bas de la fenêtre (les messages)
				// ne bouge pas.
				tabHot = true;
				if (in.triggerPressed) {
					Composite &c = d->comp[kCompSpells];
					const int oldH = c.h;
					d->spellsCollapsed = !d->spellsCollapsed;
					c.key = -1;
					d->compose(kCompSpells, in);
					UiPlacement &pl = placement[kPanelSpells];
					float dh = (float)(c.h - oldH) * pixelAspect(kPanelSpells) * pl.scale * 0.5f;
					pl.b += atan2f(dh, pl.c);
					out.clicked = true;
					out.layoutChanged = true;
				}
			} else if (hitIndex == kPanelAtlas) {
				// La case « Fermer » de la page de l'atlas.
				const float ax = u * (float)kAtlasW, ay = v * (float)kAtlasH;
				if (in.atlasLive) {
					// L'atlas du jeu dans la fenêtre : ses flèches et EXIT, cliqués comme dans le jeu.
					out.pointerValid = true;
					out.buttonsToGame = true;
					out.gu = clampf(ax / (float)kAtlasW, 0.0f, 0.999f);
					out.gv = clampf(ay / (float)kAtlasH, 0.0f, 0.999f);
					out.hitPixel = 2.0f * q.hw / 320.0f;
				} else if (ax >= kAtlasCloseX0 && ax < kAtlasCloseX1 && ay >= kAtlasCloseY0 && ay < kAtlasCloseY1) {
					atlasHot = true;
					if (in.triggerPressed) {
						out.action = kUiActionToggleAtlas;
						out.clicked = true;
					}
				} else if (ax >= 462.0f && ax < 546.0f && ay >= 350.0f && ay < 400.0f && in.triggerPressed) {
					// Les flèches : les cartes des autres niveaux, dans l'atlas du jeu lui-même (il les
					// recharge) ; il s'ouvre sur l'écran, déjà tourné d'une page.
					out.action = ax < 504.0f ? kUiActionAtlasPrev : kUiActionAtlasNext;
					out.clicked = true;
				}
			} else if (hitIndex == kPanelInventory && in.invRgb) {
				// La fenêtre d'inventaire de l'application : une case, le bouton qui déplie, le tri.
				const Composite &c = d->comp[kCompInv];
				const float cx = u * (float)c.w, cy = v * (float)c.h;
				// Le curseur du jeu (l'objet tenu) se dessine ici aussi ; le pointeur du jeu attend sur sa
				// propre bande d'objets, sans clic.
				out.pointerValid = true;
				out.buttonsToGame = false;
				out.gu = 160.0f / 320.0f;
				out.gv = 189.0f / 200.0f;
				out.hitPixel = c.w > 0 ? 2.0f * q.hw / (float)c.w : 0.0f;
				if (d->columnView()) { // (1.24 : debout)
					const int col = (int)clampf(cx, 0.0f, (float)c.w - 1.0f) / 22, row = (int)clampf(cy, 0.0f, 131.0f) / 22;
					invHot = (d->colBag == 2 ? (d->bagRight ? col : 7 - col) : d->invRow) * 6 + row;
				} else if (cx < 176.0f && cy >= 0.0f && cy < (float)c.h)
					invHot = ((int)cy / 22 + (d->invExpanded ? 0 : d->invRow)) * 8 + (int)cx / 22;
				if (invHot >= 0 && in.triggerPressed) {
					out.invSlot = invHot;
					out.clicked = true;
				}
			} else if (d->compOf(hitIndex) >= 0) {
				// Fenêtre recomposée : retrouver le morceau visé, et l'endroit du jeu qu'il montre.
				const Composite &c = d->comp[d->compOf(hitIndex)];
				// (au bord exact d'une fenêtre : dans son dernier pixel)
				float cx = clampf(u * (float)c.w, 0.0f, (float)c.w - 0.001f), cy = clampf(v * (float)c.h, 0.0f, (float)c.h - 0.001f);
				for (const Piece &pc : c.pieces) {
					if (!pc.contains(cx, cy))
						continue;
					if (pc.sx == 288 && in.compassBlank) // fenêtre éteinte : aucun clic
						break;
					out.pointerValid = true;
					out.buttonsToGame = true;
					out.gu = ((float)pc.sx + (cx - (float)pc.dx) * (float)pc.sw / (float)pc.dw) / 320.0f;
					out.gv = ((float)pc.sy + (cy - (float)pc.dy) * (float)pc.sh / (float)pc.dh) / 200.0f;
					out.hitPixel = 2.0f * q.hw / (float)c.w * (float)pc.dw / (float)(pc.sw > 0 ? pc.sw : 1);
					// L'icône de l'atlas (le livre ouvert, sous la boussole) ouvre la fenêtre de l'atlas,
					// à la place de la page plein écran du jeu.
					if (pc.sx == 288 && in.map && in.map->available && !d->mapClassic) {
						const float gx = out.gu * 320.0f, gy = out.gv * 200.0f;
						if (gx >= 289.0f && gx < 319.0f && gy >= 31.0f && gy < 52.0f) {
							out.buttonsToGame = false;
							if (in.triggerPressed) {
								out.action = kUiActionToggleAtlas;
								out.clicked = true;
							}
						}
					}
					break;
				}
			} else {
				const Source &src = kSources[hitIndex];
				out.pointerValid = true;
				out.buttonsToGame = true;
				out.gu = (src.x + u * src.w) / 320.0f;
				out.gv = (src.y + v * src.h) / 200.0f;
				out.hitPixel = src.w > 0 ? 2.0f * q.hw / (float)src.w : 0.0f;
			}
		}
	}

	// (0.98) Où le curseur du jeu va (la bande ne se relève pas quand il est dans la colonne)
	if (out.pointerValid) {
		d->cursorU = out.gu;
		d->cursorV = out.gv;
	}
	// (0.97) La disquette tenue : relâchée avant 2 s, une sauvegarde rapide ; à 2 s, le chargement rapide
	// (une fois ; le relâchement ensuite ne fait rien).
	if (d->floppyHold) {
		if (!in.triggerDown || !floppyVisible) {
			if (!d->floppyFired && floppyVisible)
				out.action = kUiActionQuickSave;
			d->floppyHold = false;
		} else if (!d->floppyFired) {
			d->floppyHeldT += in.dt;
			out.floppyHold = clampf(d->floppyHeldT / kQuillHold, 0.0f, 1.0f);
			if (d->floppyHeldT >= kQuillHold) {
				d->floppyFired = true;
				out.action = kUiActionQuickLoad;
			}
		}
	}
	if (invHot != d->invHot) {
		d->invHot = invHot;
		d->comp[kCompInv].key = -1;
	}
	if (atlasHot != d->atlasTabHot) {
		d->atlasTabHot = atlasHot;
		d->atlasKey = -1;
	}
	if (tabHot != d->spellTabHot) {
		d->spellTabHot = tabHot;
		d->comp[kCompSpells].key = -1;
	}

}

void Ui::Frame::draw() {
	out.bagAim = d->columnView() && d->colBag == 1 && bagVis && !out.dragging && columnAlpha() > 0.5f &&
	             ((hitKind == kHitPanel && hitIndex == kPanelInventory) ||
	              (hitKind == kHitButton && (hitIndex == kBtnBagSize || hitIndex == kBtnRowLeft || hitIndex == kBtnRowRight)));
	// --- 4. Ce que la scène doit dessiner ---
	int np = 0, nh = 0;
	for (int i = 0; i < kUiPanelCount; i++) {
		if (!visible[i])
			continue;
		const Quad &q = content[i];
		const Source &src = kSources[i];
		if (np < SceneState::kMaxPanels - 3) {
			SceneState::Panel &p = scene.panels[np++];
			p = SceneState::Panel();
			p.visible = true;
			p.center = q.c;
			p.right = q.r;
			p.up = q.u;
			p.halfW = q.hw;
			p.halfH = q.hh;
			if (Impl::fadeGroup(i) >= 0 && !(i == kPanelAtlas && atlasWrist))
				p.alpha = 1.0f - 0.88f * d->fadeAmt[Impl::fadeGroup(i)]; // (1.23)
			if (d->columnView() && Impl::isBlock(i))
				p.alpha = columnAlpha();
			p.border = clampf(0.0035f * panelDist[i], 0.0015f, 0.004f); // (une ligne sombre, comme le jeu)
			// (dans le grand bloc, un filet : le cadre est celui du bloc ; l'inventaire ouvert a le sien)
			if (frameVis && Impl::isBlock(i) && !(i == kPanelInventory && d->invExpanded && !d->columnView()) && !d->pieceOff(i))
				p.border = blockThin;
			if (i == kPanelSpells && d->columnView())
				p.border = 0.0f; // (1.29 : un bloc de pierre, entier)
			else if (i == kPanelSpells && !d->classicBar()) {
				p.border = 0.0f; // (0.99 : le parchemin découpé, sans cadre)
				p.cutout = true;
			}
			if (i == kPanelParty && d->partyCut) {
				p.border = 0.0f; // (1.3 : les cases des personnages découpées, sans cadre)
				p.cutout = true;
			}
			if (i == kPanelInventory && d->invExpanded)
				p.layer = 1; // (ouvert, il passe par-dessus les fenêtres voisines)
			if (i == kPanelHelp)
				p.sharp = 0; // (1.30.2 : voir le menu VR, plus bas)
			if (i == kPanelHelp && in.chooserOpen) {
				p.texture = d->chooserTex;
				p.texW = kHelpW;
				p.texH = kChooserH;
				if (d->chooserHot >= 0) {
					p.hotOutline = true;
					const bool ok = d->chooserHot == 30, notes = !ok && d->chooserHot >= 20, lg = !ok && !notes && d->chooserHot >= 10;
					static const int kOkX[2] = {kConfirmX0, kConfirmX1};
					const int *xs = ok ? kOkX : notes ? kNotesX[(d->chooserHot - 20) & 1] : lg ? kLangX[d->chooserHot - 10] : kChooseX[d->chooserHot];
					p.hot[0] = (float)xs[0] / (float)kHelpW;
					p.hot[1] = (float)(ok ? kConfirmY0 : notes ? (d->chooserHot >= 22 ? kSubsY0 : kNotesY0) : lg ? kLangY0 : kChooseY0) / (float)kChooserH;
					p.hot[2] = (float)xs[1] / (float)kHelpW;
					p.hot[3] = (float)(ok ? kConfirmY1 : notes ? (d->chooserHot >= 22 ? kSubsY1 : kNotesY1) : lg ? kLangY1 : kChooseY1) / (float)kChooserH;
				}
			} else if (i == kPanelHelp) {
				p.texture = d->helpMode == 1 && d->editTex ? d->editTex : d->helpMode == 2 && d->tipListTex ? d->tipListTex : d->helpTex;
				const int high = d->helpBar ? Impl::kBarH : kHelpH;
				p.texW = kHelpW;
				p.texH = high;
				// Le bouton visé, encadré
				int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
				if (d->helpMode != 1 && d->helpHot >= 0) {
					const int *bx = d->helpBar ? kBarBtnX[d->helpHot] : kHelpBtnX[std::min(d->helpHot, 2)];
					x0 = bx[0]; x1 = bx[1]; y0 = d->helpBar ? Impl::kBarBtnY0 : kHelpBtnY0; y1 = d->helpBar ? Impl::kBarBtnY1 : kHelpBtnY1;
				} else if (d->helpMode == 1 && d->editHot >= 0) {
					const int z = d->editHot;
					if (z >= 100) {
						x0 = kEditValX0 + 4; x1 = kEditValX1 - 4; y0 = dropY0(std::max(0, d->dropSlot)) + 4 + (z - 100) * kDropRowH; y1 = y0 + kDropRowH;
					} else if (z == 99) {
					} else if (z <= 1) {
						x0 = kEditArrowX[z][0]; x1 = kEditArrowX[z][1]; y0 = kEditProfY0; y1 = kEditProfY1;
					} else if (z < 30) {
						x0 = kEditValX0; x1 = kEditValX1;
						y0 = kEditRowY0 + (z % 10) * kEditRowH + 3; y1 = y0 + kEditRowH - 6;
					} else {
						x0 = kEditBtnX[z - 30][0]; x1 = kEditBtnX[z - 30][1]; y0 = kEditBtnY0; y1 = kEditBtnY1;
					}
				}
				if (x1 > x0) {
					p.hotOutline = true;
					p.hot[0] = (float)x0 / kHelpW;
					p.hot[1] = (float)y0 / (float)high;
					p.hot[2] = (float)x1 / kHelpW;
					p.hot[3] = (float)y1 / (float)high;
				} else if (d->helpMode == 0 && d->helpLit) { // (la ligne du bouton appuyé, éclairée en entier)
					for (const Impl::HelpRow &r : d->helpRows)
						if (r.held == d->helpLit) {
							p.hot[0] = 10.0f / kHelpW;
							p.hot[1] = (float)r.y0 / kHelpH;
							p.hot[2] = (float)(kHelpW - 10) / kHelpW;
							p.hot[3] = (float)r.y1 / kHelpH;
						}
				}
			} else if (i == kPanelKeyboard) {
				p.texture = d->kbTex;
				p.texW = kKbW;
				p.texH = kKbH;
				int k = d->pressFlash > 0.0f ? d->pressKey : d->hotKey;
				if (k >= 0) {
					const Key &key = d->keys[k];
					p.hotKey = true;
					p.hot[0] = (float)(key.col * kCellW) / (float)kKbW;
					p.hot[1] = (float)(key.row * kCellH) / (float)kKbH;
					p.hot[2] = (float)((key.col + key.span) * kCellW) / (float)kKbW;
					p.hot[3] = (float)((key.row + 1) * kCellH) / (float)kKbH;
				}
			} else if (d->compOf(i) >= 0) {
				const Composite &c = d->comp[d->compOf(i)];
				p.texture = c.tex;
				p.texW = c.texW;
				p.texH = c.texH;
				p.u0 = 0.0f;
				p.v0 = 0.0f;
				p.u1 = (float)c.w / (float)c.texW;
				p.v1 = (float)c.h / (float)c.texH;
				// Le personnage choisi pour les boutons d'attaque et de magie : son portrait encadré.
				// (pas pendant que la zone de texte du jeu s'agrandit sur les portraits)
				if (i == kPanelParty && in.partyMark[2] > 0.0f && !in.partyMarkOff) {
					for (const Piece &pc : c.pieces) {
						const float mx = in.partyMark[0], my = in.partyMark[1];
						if (mx < pc.sx || mx >= pc.sx + pc.sw || my < pc.sy || my >= pc.sy + pc.sh)
							continue;
						const float kx = (float)pc.dw / (float)pc.sw, ky = (float)pc.dh / (float)pc.sh;
						p.hotOutline = true;
						p.hot[0] = (pc.dx + (mx - pc.sx) * kx) / (float)c.texW;
						p.hot[1] = (pc.dy + (my - pc.sy) * ky) / (float)c.texH;
						p.hot[2] = (pc.dx + (mx + in.partyMark[2] - pc.sx) * kx) / (float)c.texW;
						p.hot[3] = (pc.dy + (my + in.partyMark[3] - pc.sy) * ky) / (float)c.texH;
					}
				}
				// Le menu de magie ouvert : le niveau qui partira au prochain B, encadré.
				if (i == kPanelParty && in.magicMark[2] > 0.0f) {
					for (const Piece &pc : c.pieces) {
						const float mx = in.magicMark[0], my = in.magicMark[1];
						if (mx < pc.sx || mx >= pc.sx + pc.sw || my < pc.sy || my >= pc.sy + pc.sh)
							continue;
						const float kx = (float)pc.dw / (float)pc.sw, ky = (float)pc.dh / (float)pc.sh;
						p.hotOutline = true;
						p.hot[0] = (pc.dx + (mx - pc.sx) * kx) / (float)c.texW;
						p.hot[1] = (pc.dy + (my - pc.sy) * ky) / (float)c.texH;
						p.hot[2] = (pc.dx + (mx + in.magicMark[2] - pc.sx) * kx) / (float)c.texW;
						p.hot[3] = (pc.dy + (my + in.magicMark[3] - pc.sy) * ky) / (float)c.texH;
					}
				}
			} else {
				p.u0 = src.x / 320.0f;
				p.u1 = (src.x + src.w) / 320.0f;
				p.v0 = src.y / 200.0f;
				p.v1 = (src.y + src.h) / 200.0f;
			}
		}
	}
	// L'invitation du premier lancement, ou une astuce (posées par placeTip)
	if (tipVisible && np < SceneState::kMaxPanels - 3) {
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = tipQ.c;
		p.right = tipQ.r;
		p.up = tipQ.u;
		p.halfW = tipQ.hw;
		p.halfH = tipQ.hh;
		p.border = 0.003f;
		p.texture = in.gearHint ? d->hintTex : d->tipTex;
		p.texW = kHintW;
		p.texH = in.gearHint ? kHintH : d->tipH;
		p.layer = tipBeside ? 6 : 0; // (après l'atlas ou le sac)
		if (tipHot) { // (visée : un clic la ferme)
			p.hotOutline = true;
			p.hot[2] = p.hot[3] = 1.0f;
		}
	}
	if (in.invRgb && in.invSerial != d->tabPatchSerial) {
		d->tabPatchSerial = in.invSerial;
		if (d->readTabPatch(in.invRgb))
			d->makeButtons();
	}
	if (!d->buttonTex)
		d->makeButtons();
	if (d->columnView() && !d->colBtnTex)
		d->makeColumnButtons();
	if (btnVis[kBtnPlate] && np < SceneState::kMaxPanels - 3) { // (1.25) la pierre derrière les personnages
		d->makePlate((int)(content[kPanelParty].hh / content[kPanelParty].hw * 66.0f / 1.2f + 0.5f), plateHead, plateScroll, btnVis[kBtnBag], btnVis[kBtnBook], hotButton == kBtnBag ? 0 : hotButton == kBtnBook ? 1 : -1);
		const Quad &q = btnQ[kBtnPlate];
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = q.c;
		p.right = q.r;
		p.up = q.u;
		p.halfW = q.hw;
		p.halfH = q.hh;
		p.border = 0.0f;
		// (dessinée avant les personnages et le livre, même quand son milieu est plus près des yeux ; un cran : 4 cm)
		float far = length(content[kPanelParty].c - in.headPos);
		if (visible[kPanelSpells] && !d->bookOff)
			far = fmaxf(far, length(content[kPanelSpells].c - in.headPos));
		p.layer = -1 - (int)ceilf(fmaxf(0.0f, far - length(q.c - in.headPos)) / 0.04f);
		p.alpha = columnAlpha();
		p.texture = d->plateTex;
		p.texW = Impl::kPlateW * 2; // (1.25.2 : en demi-pixels du jeu)
		p.texH = d->plateH * 2;
	}
	for (int b = 0; b < kBtnCount; b++) {
		if (!btnVis[b] || (b >= kBtnBag && b < kBtnRowLeft) || np >= SceneState::kMaxPanels - 3) // (1.25 : ceux de la colonne sont dessinés sur la pierre)
			continue;
		const bool hot = hotButton == b;
		const int img = (b == kBtnSort ? 0 : b == kBtnExpand ? 2 : b == kBtnUp ? 4 : 6) + (hot ? 1 : 0); // (voir makeButtons)
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = btnQ[b].c;
		p.right = btnQ[b].r;
		p.up = btnQ[b].u;
		p.halfW = btnQ[b].hw;
		p.halfH = btnQ[b].hh;
		p.alpha = d->columnView() ? columnAlpha() : 1.0f - 0.88f * d->fadeAmt[0]; // (1.23 : les onglets de l'inventaire, avec le bloc)
		p.border = 0.0f;
		p.cutout = true;
		p.layer = 2; // (par-dessus le cadre de l'inventaire : l'onglet en sort)
		p.texture = d->buttonTex;
		p.texW = 64 * 8;
		p.texH = 32;
		p.u0 = img / 8.0f;
		p.u1 = (img + 1) / 8.0f;
		p.v0 = 0.0f;
		p.v1 = 1.0f;
		if (b >= kBtnRowLeft) { // (1.24) les flèches de la rangée debout
			// (sa place dans l'image, et sa largeur : voir makeColumnButtons)
			const int k = b == kBtnRowLeft ? 0 : b == kBtnRowRight ? 1 : b == kBtnBagSort ? 4 : d->colBag == 2 ? 3 : 2;
			p.texture = d->colBtnTex;
			p.texW = Impl::kColBtnCell * 10;
			p.texH = Impl::kColBtnH;
			p.u0 = (float)(k * 2 + (hot ? 1 : 0)) / 10.0f;
			p.u1 = p.u0 + (float)(k < 2 ? Impl::kColBtnThin : Impl::kColBtnCell) / (float)p.texW;
		}
	}
	if (dotVis && np < SceneState::kMaxPanels - 3) {
		d->makeBagDots();
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = dotQ.c;
		p.right = dotQ.r;
		p.up = dotQ.u;
		p.halfW = dotQ.hw;
		p.halfH = dotQ.hh;
		p.alpha = columnAlpha();
		p.border = 0.0f;
		p.cutout = true;
		p.layer = 2;
		p.texture = d->colDotTex;
		p.texW = Impl::kDotW;
		p.texH = Impl::kDotH;
		p.u1 = p.v1 = 1.0f;
	}
	if (sheetVis && np < SceneState::kMaxPanels - 3) { // (1.33) la fiche à part
		if (!d->sheetTex || d->sheetSeen != in.sheetSerial) {
			d->sheetSeen = in.sheetSerial;
			std::vector<uint8_t> px((size_t)208 * 120 * 4, 255);
			for (size_t i = 0; i < (size_t)208 * 120; i++)
				memcpy(&px[i * 4], in.sheetRgb + i * 3, 3);
			d->upload(d->sheetTex, px, 208, 120, "fiche");
		}
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = sheetQ.c;
		p.right = sheetQ.r;
		p.up = sheetQ.u;
		p.halfW = sheetQ.hw;
		p.halfH = sheetQ.hh;
		p.border = blockThin;
		p.alpha = columnAlpha();
		p.texture = d->sheetTex;
		p.texW = 208;
		p.texH = 120;
	}
	for (int h = 0; h < 2; h++) { // (1.28)
		if (!tagVis[h] || np >= SceneState::kMaxPanels - 3)
			continue;
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = tagQ[h].c;
		p.right = tagQ[h].r;
		p.up = tagQ[h].u;
		p.halfW = tagQ[h].hw;
		p.halfH = tagQ[h].hh;
		p.border = 0.0f;
		p.likeGame = true;
		p.sharp = 1 + h;
		p.texture = d->tagTex[h];
		p.texW = Impl::kTagW;
		p.texH = d->tagTexH(h);
	}
	if (palmVisible && np < SceneState::kMaxPanels - 3) {
		// (le ZZZ du bouton du jeu)
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = palmQ.c;
		p.right = palmQ.r;
		p.up = palmQ.u;
		p.halfW = palmQ.hw;
		p.halfH = palmQ.hh;
		p.border = 0.0f; // (le bouton du jeu, sans cadre autour)
		p.texture = d->zzzTex;
		p.texW = 20;
		p.texH = 20;
	}
	// (0.98) La bande de pierre, telle que la colonne du jeu, sans cadre (comme le ZZZ).
	if (stripVisible && np < SceneState::kMaxPanels - 3) {
		const Quad &q = stripQ;
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = q.c;
		p.right = q.r;
		p.up = q.u;
		p.halfW = q.hw;
		p.halfH = q.hh;
		p.border = 0.0f;
		p.texture = in.atlasBarred ? d->barredStrip() : d->stripTex;
		p.u0 = (float)stripFirst / (float)Impl::kIconCount;
		p.texW = Impl::kStripW;
		p.texH = Impl::kStripCell;
	}
	// (1.30.2) Le menu VR, sa fenêtre et la page des contrôles : leur propre couche dans le casque, à pleine résolution, comme
	// le menu du jeu. Dessinés dans l'image 3D, plus grossière, ils restaient flous à côté de lui.
	int sharp = tagVis[0] ? 3 : visible[kPanelHelp] ? 1 : 0;
	for (int w = 0; w < 5; w++) {
		// (1.27.3) Un menu ouvert par ce clic-ci n'a pas encore sa place : il attend l'image suivante. Avant, il paraissait une
		// image à l'origine du monde, contre les yeux.
		if ((w == 0 ? !gearVisible : w == 1 ? !(d->menuOpen && menuSet) : w == 2 ? !(d->noticeOpen && noticeSet) : w == 3 ? !floppyVisible : !undoVisible) || np >= SceneState::kMaxPanels - 3)
			continue;
		const Quad &q = w == 0 ? gearQ : w == 1 ? menuQ : w == 2 ? noticeQ : w == 3 ? floppyQ : undoQ;
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = q.c;
		p.right = q.r;
		p.up = q.u;
		p.halfW = q.hw;
		p.halfH = q.hh;
		p.border = 0.0f; // (1.5 : aucune fenêtre VR avec une bande noire — menus, liste de contrôle, avis —, comme le menu du jeu)
		p.texture = w == 0 ? d->gearTex : w == 1 ? d->menuTex : w == 2 ? d->noticeTex : w == 4 ? d->undoTex : in.quickSaveOk ? d->floppyTex : d->floppyOffTex;
		p.texW = w == 0 || w >= 3 ? kGearSize : w == 1 ? kMenuW : kNoticeW;
		p.texH = w == 0 || w >= 3 ? kGearSize : w == 1 ? d->menuH() : d->noticeH();
		p.likeGame = true;
		if ((w == 1 || w == 2) && sharp < 2)
			p.sharp = sharp++;
		if (w == 1) { // (1.28.2 : aussi net que le menu du jeu ; le pied, plus fin)
			p.fine = (float)(d->menuH() - kMenuFootH) / (float)d->menuH();
			p.texW /= 2;
			p.texH /= 2;
		}
		if (w == 1 && d->menuHot >= 1) {
			p.hot[0] = 0.0f;
			p.hot[1] = (float)(d->menuHot * kMenuRowH) / (float)d->menuH();
			p.hot[2] = 1.0f;
			p.hot[3] = (float)((d->menuHot + 1) * kMenuRowH) / (float)d->menuH();
		}
	}
	for (int i = 0; i < kHandleCount; i++) {
		if (!handleShown(i) || nh >= SceneState::kMaxHandles)
			continue;
		SceneState::Handle &h = scene.handles[nh++];
		const Quad &hq = handle[i];
		h.visible = true;
		h.center = hq.c;
		h.right = hq.r;
		h.up = hq.u;
		h.halfW = hq.hw;
		h.halfH = hq.hh;
		h.glow = handleGlow[i];
		h.alpha = 0.8f + 0.2f * handleGlow[i];
	}
	// (1.2) Les tiges des fenêtres du poignet : une barrette de laiton debout, plus vive visée ou tenue.
	for (int k = 0; k < 2; k++) {
		if (true || !stemOn[k] || nh >= SceneState::kMaxHandles) // (1.4 : plus de tige dessinée)
			continue;
		SceneState::Handle &h = scene.handles[nh++];
		h.visible = true;
		h.center = stemQ[k].c;
		h.right = stemQ[k].r;
		h.up = stemQ[k].u;
		h.halfW = stemQ[k].hw;
		h.halfH = stemQ[k].hh;
		h.glow = d->stemDrag == k + 1 || (hitKind == kHitStem && hitIndex == k) ? 1.0f : 0.0f;
		h.alpha = 0.85f + 0.15f * h.glow;
	}
	// Le coin visé ou tenu : une équerre de laiton.
	int shown = d->resize != -1 ? d->resize : cornerTarget;
	if (shown != -1) {
		const Quad &q = targetQuad(shown);
		const float m = targetMargin(shown);
		float sx = d->resize != -1 ? d->resizeSx : cornerSx, sy = d->resize != -1 ? d->resizeSy : cornerSy;
		float dist = length(q.c - in.anchorPos);
		// (1.34.1 : fines partout, comme autour de la boîte de texte des scènes : 7 cm sur 1, à deux mètres et demi ; à la mesure
		// de la fenêtre quand elle est petite)
		const float small = fminf(q.hw, q.hh);
		const float len = shown == Impl::kSheetTarget || (shown < kUiPanelCount && shown >= 0 && d->pieceOff(shown)) ? 0.028f : fminf(clampf(0.028f * dist, 0.015f, 0.09f), fmaxf(0.35f * small, 0.008f));
		const float th = fmaxf(len * 0.0714f, 0.0008f);
		// Devant le cadre en relief de l'écran ; à fleur des autres fenêtres.
		float lift = shown == Impl::kScreenTarget && !(in.screenOnWrist || in.cinemaOn || in.screenFrameless) ? (in.crt ? 0.07f : kFrameRim) * in.dispW : 0.003f;
		Vec3 corner = q.c + q.r * (sx * (q.hw + m)) + q.u * (sy * (q.hh + m)) + cross(q.r, q.u) * lift;
		Vec3 armR = q.r;
		if (shown == Impl::kScreenTarget && in.curveRadius > 0.05f && !in.crt) {
			// (1.10.1) Au vrai coin de l'écran courbe, couchée sur sa courbe.
			const float R = in.curveRadius, a = sx * (atanf(in.dispW * 0.5f / R) + m / R);
			corner = rotate(in.screenRot, cinemaPoint(R, a, sy * (q.hh + m)) + Vec3{-sinf(a), 0, cosf(a)} * lift) + in.screenPos;
			armR = rotate(in.screenRot, Vec3{cosf(a), 0, sinf(a)});
		}
		for (int k = 0; k < 2 && nh < SceneState::kMaxHandles; k++) {
			SceneState::Handle &h = scene.handles[nh++];
			h.visible = true;
			h.right = armR;
			h.up = q.u;
			h.center = k == 0 ? corner - armR * (sx * (len * 0.5f - th)) : corner - q.u * (sy * (len * 0.5f - th));
			h.halfW = k == 0 ? len * 0.5f : th;
			h.halfH = k == 0 ? th : len * 0.5f;
			h.glow = d->resize != -1 ? 1.0f : 0.7f;
			h.alpha = 1.0f;
		}
	}
}



} // namespace lolvr

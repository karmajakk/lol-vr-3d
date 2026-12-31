// lol-vr-3d — game_events.cpp (voir app.h)
#include "app.h"

namespace lolvrapp {

void pulse(App &app, int hand, float amplitude, float seconds) {
	if (app.sessionState != XR_SESSION_STATE_FOCUSED || app.hapticAction == XR_NULL_HANDLE)
		return;
	// (le réglage du confort : coupées, faibles, normales, fortes)
	static const float kHapticGain[4] = {0.0f, 0.5f, 1.0f, 1.5f};
	const int hg = app.comfort.haptics < 0 || app.comfort.haptics > 3 ? 2 : app.comfort.haptics;
	if (hg == 0)
		return;
	XrHapticVibration vibration{XR_TYPE_HAPTIC_VIBRATION};
	vibration.amplitude = clampf(amplitude * kHapticGain[hg], 0.0f, 1.0f);
	vibration.duration = (XrDuration)(seconds * (hg == 3 ? 1.25f : 1.0f) * 1e9f);
	vibration.frequency = XR_FREQUENCY_UNSPECIFIED;
	XrHapticActionInfo info{XR_TYPE_HAPTIC_ACTION_INFO};
	info.action = app.hapticAction;
	info.subactionPath = app.handPaths[hand];
	xrApplyHapticFeedback(app.session, &info, (const XrHapticBaseHeader *)&vibration);
}

// Classe un effet sonore du jeu d'après le nom de son fichier (version CD).
int classifySfx(const char *name) {
	struct Rule {
		const char *prefix;
		int kind;
	};
	static const Rule rules[] = {
		{"DOOR", kSfxDoor}, {"DOR", kSfxDoor}, {"MTLDR", kSfxDoor}, {"PORTCUL", kSfxDoor},
		{"LEVER", kSfxMechanism}, {"PRESS", kSfxMechanism}, {"PLATE", kSfxMechanism}, {"KEYOPEN", kSfxMechanism},
		{"KEYLOCK", kSfxMechanism}, {"LOKPICK", kSfxMechanism}, {"CHEST", kSfxMechanism}, {"OPENBOX", kSfxMechanism},
		{"SWING", kSfxSwing}, {"SHWING", kSfxSwing}, {"NUNCHUK", kSfxSwing}, {"THROW", kSfxSwing},
		{"CROSSBOW", kSfxSwing}, {"BOW", kSfxSwing},
		{"FIRESPL", kSfxSpell}, {"LITENIN", kSfxSpell}, {"ICESPEL", kSfxSpell}, {"SPELL", kSfxSpell},
		{"3BOLTC", kSfxSpell}, {"2BOLTC", kSfxSpell}, {"1BOLTC", kSfxSpell}, {"DAWNSPL", kSfxSpell},
		{"HEAL", kSfxSpell}, {"SHIELD", kSfxSpell}, {"MORPH", kSfxSpell},
		{"EXPLODE", kSfxExplosion},
	};
	if (!name || !name[0])
		return kSfxNone;
	for (const Rule &r : rules)
		if (!strncasecmp(name, r.prefix, strlen(r.prefix)))
			return r.kind;
	return kSfxNone;
}

// D'où vient le coup : l'angle (radians, 0 devant, + à droite, ±π derrière) du monstre `from` (sa place
// fine dans le niveau) — vu de la tête du joueur dans le donjon 3D, sinon du groupe et de sa direction.
bool hurtAngle(const App &app, int from, float &theta) {
	const float S = lolvr::kBlockSize;
	const float sx = (float)(from & 0x1FFF) / 256.0f * S, sz = (float)((from >> 13) & 0x1FFF) / 256.0f * S;
	if (app.dungeonVisible && app.headValid) {
		const Mat4 model = lolvr::dungeonModel(app.roomPos, app.dunYaw, app.partyX, app.partyZ, app.partyYaw);
		const Vec3 w = transformPoint(model, {sx, 1.2f, sz});
		Vec3 f = rotate(app.headRot, {0, 0, -1}), r = rotate(app.headRot, {1, 0, 0});
		f.y = 0.0f;
		r.y = 0.0f;
		f = normalize(f);
		r = normalize(r);
		const Vec3 d = w - app.headPos;
		if (fabsf(d.x) + fabsf(d.z) < 0.05f)
			return false;
		theta = atan2f(dot(d, r), dot(d, f));
		return true;
	}
	float px, pz;
	lolvr::blockCenter(app.level.block, px, pz);
	const int dir = app.level.direction & 3;
	const float fx = dir == 1 ? 1.0f : dir == 3 ? -1.0f : 0.0f, fz = dir == 0 ? -1.0f : dir == 2 ? 1.0f : 0.0f;
	const float dx = sx - px, dz = sz - pz;
	if (fabsf(dx) + fabsf(dz) < 0.05f)
		return false;
	theta = atan2f(dx * -fz + dz * fx, dx * fx + dz * fz);
	return true;
}

// Une vibration un peu plus tard (le second coup d'un choc dans le dos).
void delayedPulse(App &app, double at, int hand, float amplitude, float seconds) {
	for (App::DelayedPulse &d : app.delayed)
		if (d.at <= 0.0) {
			d = {at, hand, amplitude, seconds};
			return;
		}
}

void updateGameEvents(App &app, double now) {
	for (App::DelayedPulse &d : app.delayed)
		if (d.at > 0.0 && now >= d.at) {
			pulse(app, d.hand, d.amp, d.dur);
			d.at = 0.0;
		}
	lolvr::GameState gs;
	if (!app.coreStarted || !CoreHost::get().gameState(gs)) {
		app.splitWanted = false;
		app.gameStarted = false;
		app.automapOpen = false;
		return;
	}

	// L'interface se détache quand la partie est en cours et que l'écran a sa disposition
	// habituelle : pas de scène sur toute la largeur, pas de carte ni de menu ouverts.
	app.gameStarted = gs.level > 0;
	app.titleMenu = gs.titleMenu;
	memcpy(app.tileset, gs.tileset, sizeof(app.tileset));
	app.tileset[sizeof(app.tileset) - 1] = 0;
	if (gs.automapOpen && !app.automapOpen)
		app.automapSince = now;
	app.automapOpen = gs.automapOpen;
	app.noteShown = gs.noteShown;
	app.sleeping = gs.sleeping;
	if (gs.doorAnim && !app.doorAnim)
		app.doorLive = !((app.level.sceneBusy && app.level.sceneCinema) || app.level.scenePicture || app.cutscene || app.cinemaWanted || app.cinema > 0.0f || app.exitHold);
	if (gs.doorAnim)
		app.doorIsExit = gs.exitGate;
	app.doorAnim = gs.doorAnim;
	app.barrierAnim = gs.barrierAnim;
	// L'atlas du jeu, ouvert par une flèche de la fenêtre d'atlas : revenu à la page du niveau du groupe,
	// il se referme de lui-même, et la fenêtre montre de nouveau sa propre carte (sans EXIT à cliquer).
	if (app.atlasLive && gs.atlasOther) {
		app.atlasWentOther = true;
		app.atlasPageSentAt = 0.0;
	}
	if (!gs.automapOpen)
		app.atlasWentOther = false;
	else if (app.atlasLive && app.atlasWentOther && !gs.atlasOther && app.atlasBrowse == 0) {
		app.atlasWentOther = false;
		typeKey(app, RETROK_ESCAPE, 0, now);
	} else if (app.atlasLive && !app.atlasWentOther && app.atlasBrowse == 0 && app.atlasPageSentAt > 0.0 && now - app.atlasPageSentAt > 0.8) {
		// (pas d'autre niveau dans l'atlas — on n'a encore vu que le château — : la page ne tourne pas ;
		// l'atlas du jeu se referme, la fenêtre garde sa propre carte, sans EXIT par-dessus)
		app.atlasPageSentAt = 0.0;
		typeKey(app, RETROK_ESCAPE, 0, now);
	}
	if (!gs.automapOpen)
		app.atlasPageSentAt = 0.0;
	app.atlasLive = app.dungeonMode && gs.automapOpen && (app.atlasLive || app.atlasBrowse != 0);
	if (gs.menuOpen && !app.gameMenuOpen && app.previewOn) {
		app.menuOverPlace = true; // (1.10.1 : l'image du lieu s'efface avec, pas une image plus tard)
		app.previewOn = false;
	}
	app.gameMenuOpen = gs.menuOpen;
	// (1.6.2) Un chargement qui peut s'annuler : le bouton du poignet, 15 s à partir de maintenant
	app.undoAvailable = gs.undoAvailable;
	if (gs.undoSerial != app.undoSerialSeen) {
		if (app.undoSerialSeen >= 0 && gs.undoAvailable)
			app.undoShownAt = nowSeconds();
		app.undoSerialSeen = gs.undoSerial;
	}
	// (1.6.1) Le jeu se ferme : plus rien d'affiché jusqu'à la fermeture (on voyait un instant le cadre doré
	// de l'écran, le donjon déjà quitté)
	// (1.25.1) En fondu : le moteur attend 0,7 s, son menu à l'écran, avant de fermer le jeu ; rien d'autre ne change
	if (gs.quitting && !app.gameQuitting) {
		app.gameQuitting = true;
		app.quitAt = now;
	}
	// La langue de l'application suit celle du jeu (son menu des options).
	if (gs.gameLang >= 0) {
		const int lang = gs.gameLang == 1 ? lolvr::kLangFrench : gs.gameLang == 2 ? lolvr::kLangGerman : lolvr::kLangEnglish;
		// (une langue tout juste choisie dans le casque : le temps que le jeu la prenne)
		const bool pending = app.langRequested >= 0 && lang != app.langRequested && now - app.langRequestAt < 3.0;
		if (!pending)
			app.langRequested = -1;
		if (!pending && lang != app.language) {
			app.language = lang;
			app.settingsDirty = true;
		}
	}
	// Le groupe marche contre un mur (le jeu refuse le pas) : une secousse dans les deux mains.
	if (gs.bumpSerial != app.bumpSeen) {
		if (app.bumpSeen >= 0) {
			pulse(app, kLeft, 0.6f, 0.08f);
			pulse(app, kRight, 0.6f, 0.08f);
		}
		app.bumpSeen = gs.bumpSerial;
	}
	// La sauvegarde rapide : faite, trois petites vibrations de la main gauche.
	if (gs.quickSaveSerial != app.quickSaveSeen) {
		if (app.quickSaveSeen >= 0 && app.quickSaveAsked >= 0 && now - app.quickSaveAsked < 5.0) {
			pulse(app, app.leftHanded ? kRight : kLeft, 0.5f, 0.05f); // (0.96 : la main de la disquette)
			app.quickSavePulses = 2;
			app.quickSavePulseAt = now + 0.15;
		}
		app.quickSaveSeen = gs.quickSaveSerial;
	}
	if (app.quickSavePulses > 0 && now >= app.quickSavePulseAt) {
		pulse(app, app.leftHanded ? kRight : kLeft, 0.5f, 0.05f);
		app.quickSavePulses--;
		app.quickSavePulseAt = now + 0.15;
	}
	// « Réglages VR » choisi dans le menu du jeu : la fenêtre des réglages s'ouvre devant le joueur.
	if (gs.vrMenuSerial != app.vrMenuSerial) {
		if (app.vrMenuSerial >= 0)
			app.ui.openMenu();
		app.vrMenuSerial = gs.vrMenuSerial;
	}
	// (0.90) Tant que les réglages VR sont ouverts — et toutes leurs fenêtres : confort, manettes, liste,
	// rapport, crédits —, le menu du jeu attend (le moteur : le jeu en pause, sa musique continue). Ils se
	// ferment : il cesse d'attendre et le jeu reprend. (0.89 figeait le jeu entier : le son se coupait, et
	// la fenêtre du rapport le relançait.)
	{
		const bool vrUi = app.ui.settingsOpen() || app.helpOpen || app.devReportOpen;
		if (vrUi)
			app.vrUiSeenAt = now;
		if (gs.vrWait && !vrUi && now - app.vrUiSeenAt > 0.3)
			CoreHost::get().vrSettingsClosed();
	}
	// Écrire le nom d'une sauvegarde : le clavier vient tout seul, et repart quand c'est fini (s'il
	// n'était pas déjà ouvert, et si le joueur ne l'a pas fermé entre-temps).
	const bool naming = gs.nameEntry && gs.menuOpen; // (1.37.1 : le menu fermé, il n'y a plus de nom à écrire)
	if (naming != app.nameEntry) {
		app.nameEntry = naming;
		if (naming && !app.keyboardOpen) {
			app.keyboardOpen = true;
			app.keyboardAuto = true;
		} else if (!naming) {
			if (app.keyboardAuto && app.keyboardOpen)
				app.keyboardOpen = false;
			app.keyboardAuto = false;
		}
	}
	// (1.5) Le menu du jeu s'ouvre un instant avant que sa fenêtre soit connue : pendant ce temps, l'écran
	// entier apparaissait devant le joueur, une image, avant que le menu passe au poignet. Jusqu'à
	// 0,3 s, on attend sa fenêtre sans rien montrer.
	if (!gs.menuOpen)
		app.menuOpenSince = -1.0;
	else if (app.menuOpenSince < 0.0)
		app.menuOpenSince = now;
	// (1.9.3) La fenêtre du menu est annoncée, mais l'image du jeu ne la montre pas (de la liste des parties au
	// nom de la sauvegarde, le jeu redessine son écran entre les deux) : on attend, au lieu de découper un
	// morceau du donjon dans le cadre du menu.
	// (1.13) En immersif et dans la vue Fenêtres (classique ou réalité mixte), le menu du jeu se montre seul, au bras.
	const bool alone = app.dungeonMode || windowsView(app);
	// (1.16.3 : la défaite aussi ; à « Charger une partie », la vue noire passait dans le cadre de la liste)
	if (alone && gs.menuOpen && app.level.menuRect != 0 && !lolvr::menuDrawn(app.frame.rgba, app.frame.width, app.frame.height, app.level.menuRect)) {
		if (app.menuUndrawnSince < 0.0)
			app.menuUndrawnSince = now;
		if (now - app.menuUndrawnSince < 0.3)
			app.level.menuRect = 0;
	} else {
		app.menuUndrawnSince = -1.0;
	}
	const bool menuPending = alone && gs.menuOpen && app.level.menuRect == 0 && !gs.automapOpen && !gs.deathMenu &&
	                         now - app.menuOpenSince < 0.3;
	bool wanted = app.gameStarted && gs.controlMode == 0 && !gs.automapOpen && (!gs.menuOpen || menuPending);
	app.charSheet = gs.charSheet;
	app.inDungeon = wanted && !gs.charSheet;
	// Mode immersif : le menu du jeu (la disquette) se montre seul, sans le reste de l'image ni le cadre.
	app.menuAlone = (app.dungeonMode || (alone && app.gameStarted)) && gs.menuOpen && app.level.menuRect != 0 && !gs.automapOpen;
	// (1.4) D'une fenêtre du menu à la suivante (Charger : le menu se ferme, la liste s'ouvre), le jeu montre
	// une image de son écran entre les deux : la fenêtre gardait la sienne un instant. Jusqu'à 0,25 s, la
	// dernière image du menu reste, à sa place, jusqu'à la suivante.
	if (app.menuAlone) {
		app.menuBridgeRect = app.level.menuRect;
		app.menuBridgeUntil = now + 0.25;
		if (app.menuBridging)
			app.frameDirty = true; // (1.9.3 : l'image de cette fenêtre-ci ; celle d'avant restait, découpée autrement)
		app.menuBridging = false;
	} else if (app.menuBridgeRect != 0 && now < app.menuBridgeUntil && alone && !gs.automapOpen && !app.menuOverPlace &&
	           // (1.10.1 : pas devant un lieu : son image prenait la place du menu, au poignet, un quart de seconde)
	           !(app.ui.settingsOpen() || app.helpOpen || app.devReportOpen)) {
		// (1.5 : pas vers les réglages VR — « Contrôles VR » — : le menu du jeu restait un quart de seconde
		// par-dessus, les deux fenêtres se mêlaient)
		app.menuAlone = true;
		app.level.menuRect = app.menuBridgeRect;
		app.frameDirty = false; // (l'écran garde l'image du menu)
		app.menuBridging = true;
	} else {
		app.menuBridgeRect = 0;
		if (app.menuBridging)
			app.frameDirty = true; // (la dernière image du jeu, enfin montrée)
		app.menuBridging = false;
	}
	// (1.30.2) … et si l'attente dure plus longtemps, ou devant un lieu : rien du tout. L'écran entier du jeu, dans son cadre
	// doré, ou la fenêtre du lieu, paraissait un instant à « Charger » et à « Annuler ».
	if (app.menuAlone)
		app.menuAloneAt = now;
	app.menuGap = alone && app.gameStarted && gs.menuOpen && !app.menuAlone && !gs.automapOpen && !gs.deathMenu && !app.afterDeath && now - app.menuAloneAt < 1.0;
	// (0.96) … au-dessus du poignet de l'engrenage, sauf la défaite (devant, comme dans le jeu). (0.98 :
	// seulement quand l'écran montre le menu découpé, pas pendant une scène où l'écran entier — l'image
	// de l'auberge — serait venu au poignet ; et pas sans boutons sur les bras.)
	// (1.1) Après la défaite, la liste des parties à charger reste devant aussi, jusqu'au retour en jeu ;
	// avant, elle passait au poignet dès qu'elle remplaçait la fenêtre de la défaite.
	if (gs.deathMenu)
		app.afterDeath = true;
	else if (!app.gameMenuOpen && !app.menuAlone)
		app.afterDeath = false;
	// (1.15.1) Les petites fenêtres du menu (quitter, effacer, écraser, le nom d'une sauvegarde) aussi : devant les
	// yeux avant, et la dernière image de « Save » y sautait un quart de seconde en se fermant.
	// (1.27.3) Un menu montré seul est découpé et à sa place dès sa première image. Le tiers de seconde d'attente d'une
	// disposition stable (updateLayout) le montrait en grand devant les yeux : d'une fenêtre du menu à la suivante, devant un lieu.
	if (app.menuAlone && !app.split && (app.detached || app.dungeonMode) && !lolvr::isCrtEnv(app.environment)) {
		app.split = app.splitWanted = true;
		app.splitWantedSince = now;
		if (app.screenPlaced)
			placeScreen(app, false);
	}
	app.menuOnWrist = app.menuAlone && app.split && app.splitWanted && !gs.deathMenu && !app.afterDeath && app.aimValid[app.leftHanded ? kRight : kLeft];
	wanted = wanted || app.menuAlone || app.menuGap || app.atlasLive;
	// Une scène qui prend la main (rencontre, cinématique) : en mode immersif, elle reste dans le
	// cadre de la vue, avec sa zone de texte dessous et la fenêtre des personnages à côté (leurs
	// portraits d'avant la scène : le jeu les cache sous sa grande zone de texte).
	app.cutscene = app.dungeonMode && app.gameStarted && gs.controlMode != 0 && !gs.automapOpen && !gs.menuOpen && !gs.charSheet;
	wanted = wanted || app.cutscene;
	app.characters = gs.characters >= 1 && gs.characters <= 4 ? gs.characters : 0;
	if (app.selectedChar >= app.characters)
		app.selectedChar = 0;
	if (wanted != app.splitWanted) {
		app.splitWanted = wanted;
		app.splitWantedSince = now;
	}

	// Le décor change une fois la nouvelle zone bien installée (pas pendant un chargement).
	int theme = lolvr::themeFromGame(gs.tileset, gs.level);
	if (theme != app.wantedTheme) {
		app.wantedTheme = theme;
		app.wantedThemeSince = now;
	}
	if (app.shownTheme != app.wantedTheme && now - app.wantedThemeSince > 0.75) {
		app.shownTheme = app.wantedTheme;
		LOGI("zone du jeu : %s (niveau %d) -> décor « %s »", gs.tileset, gs.level, lolvr::themeInfo(app.shownTheme).name);
	}

	// (1.9.2) La boussole, l'atlas ou la lanterne vient d'arriver au poignet : deux coups dans la main qui le
	// porte (l'autre que l'engrenage). Pas au chargement d'une partie, qui les a déjà.
	if (!app.gameStarted || app.gameMenuOpen || now - app.undoShownAt < 3.0)
		app.hasQuietUntil = now + 3.0;
	// (1.15.1) Dès que le jeu l'ajoute, pendant son animation ; elle attendait la fin de la conversation (Timothy).
	if (!app.gameStarted || now - app.undoShownAt < 3.0)
		app.hasNew = false;
	else if (app.hasSeen >= 0 && (app.level.partyHas & ~app.hasSeen & (app.compassPulsed ? 6 : 7)))
		app.hasNew = true;
	if (app.hasNew && !app.gameMenuOpen && now > app.hasQuietUntil) {
		if (app.hasNewAt < 0.0)
			app.hasNewAt = now;
		if (now - app.hasNewAt > 0.05) {
			const int h = app.leftHanded ? kLeft : kRight;
			for (int k = 0; k < 3; k++)
				delayedPulse(app, now + 0.02 + 0.35 * k, h, 1.0f, 0.22f);
			app.hasNew = false;
		}
	} else {
		app.hasNewAt = -1.0;
	}
	if (!app.gameStarted || (app.hasSeen >= 0 && (app.hasSeen & 1)))
		app.compassPulsed = false;
	app.hasSeen = app.gameStarted ? app.level.partyHas : -1;
	if (!app.eventsPrimed) {
		app.eventsPrimed = true;
		app.sfxSerial = gs.sfxSerial;
		app.hurtSerial = gs.hurtSerial;
		app.hitSerial = gs.hitSerial;
		return;
	}
	int hand = app.activeHand, other = 1 - hand;
	if (gs.hurtSerial != app.hurtSerial) {
		// Un compagnon est blessé : une secousse d'où vient le coup (le monstre, par rapport à la tête du
		// joueur en mode immersif, au groupe ailleurs). De face : les deux mains d'un coup sec ; de côté :
		// réparti entre les deux ; de dos : deux coups rapprochés (gauche puis droite) et un éclair rouge
		// discret au bord de la vue. Sans monstre (poison, piège) : les deux mains, comme avant.
		app.hurtSerial = gs.hurtSerial;
		if (gs.hurtFrom >= 0)
			app.foughtAt = now; // (1.9, les astuces du combat)
		const float a = clampf(0.55f + (float)gs.hurtDamage / 60.0f, 0.55f, 1.0f);
		float theta = 0.0f;
		const bool directed = gs.hurtFrom >= 0 && hurtAngle(app, gs.hurtFrom, theta);
		if (!directed) {
			pulse(app, kLeft, a, 0.22f);
			pulse(app, kRight, a, 0.22f);
		} else if (fabsf(theta) >= 2.36f) {
			// (0.89 : trois coups rapides dans les deux mains, bien distincts du coup sec de face ; avant,
			// gauche puis droite à 70 ms : on ne sentait pas la différence)
			for (int k = 0; k < 3; k++)
				for (int h = 0; h < 2; h++) {
					if (k == 0)
						pulse(app, h, a, 0.05f);
					else
						delayedPulse(app, now + 0.1 * k, h, a, 0.05f);
				}
			app.hurtFlash = 1.0f;
			app.hitBehind = true; // (1.11, sa première note)
		} else if (fabsf(theta) <= 0.61f) {
			pulse(app, kLeft, a, 0.12f);
			pulse(app, kRight, a, 0.12f);
		} else {
			const float p = sinf(theta); // -1 à gauche .. +1 à droite
			const float wl = clampf(1.0f - p, 0.0f, 1.0f), wr = clampf(1.0f + p, 0.0f, 1.0f);
			if (wl > 0.05f)
				pulse(app, kLeft, a * wl, 0.22f);
			if (wr > 0.05f)
				pulse(app, kRight, a * wr, 0.22f);
		}
		LOGI("blessé (%d) : %s %.0f°", gs.hurtDamage, directed ? "monstre à" : "sans direction", theta * 57.3f);
	}
	if (gs.hitSerial != app.hitSerial) {
		// Le groupe touche un monstre : coup sec dans la main qui a frappé.
		app.hitSerial = gs.hitSerial;
		app.foughtAt = now;
		pulse(app, hand, 0.75f, 0.07f);
		pulse(app, other, 0.25f, 0.05f);
	}
	if (gs.sfxSerial != app.sfxSerial) {
		app.sfxSerial = gs.sfxSerial;
		// (1.16.1) La boussole arrive : la vibration avec son bruit, au début de l'animation. Le jeu ne dit que le groupe
		// l'a qu'à la fin, deux secondes plus tard.
		if (!strncasecmp(gs.sfxName, "COMPASS", 7) && app.gameStarted && !(app.level.partyHas & 1)) {
			for (int k = 0; k < 3; k++)
				delayedPulse(app, now + 0.02 + 0.35 * k, app.leftHanded ? kLeft : kRight, 1.0f, 0.22f);
			app.compassPulsed = true;
		}
		float v = 0.4f + 0.6f * clampf((float)gs.sfxVolume / 255.0f, 0.0f, 1.0f);
		switch (classifySfx(gs.sfxName)) {
		case kSfxDoor:
			pulse(app, kLeft, 0.40f * v, 0.28f);
			pulse(app, kRight, 0.40f * v, 0.28f);
			break;
		case kSfxMechanism:
			pulse(app, hand, 0.40f * v, 0.05f);
			break;
		case kSfxSwing:
			pulse(app, hand, 0.35f * v, 0.06f);
			break;
		case kSfxSpell:
			pulse(app, kLeft, 0.50f * v, 0.18f);
			pulse(app, kRight, 0.50f * v, 0.18f);
			break;
		case kSfxExplosion:
			pulse(app, kLeft, 1.0f * v, 0.30f);
			pulse(app, kRight, 1.0f * v, 0.30f);
			break;
		default:
			break;
		}
	}
}

} // namespace lolvrapp

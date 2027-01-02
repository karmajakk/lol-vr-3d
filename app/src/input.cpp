// lol-vr-3d — input.cpp (voir app.h)
#include "app.h"
#include "frame_checks.h"

namespace lolvrapp {

float getFloat(App &app, XrAction action, int hand) {
	XrActionStateGetInfo info{XR_TYPE_ACTION_STATE_GET_INFO};
	info.action = action;
	info.subactionPath = app.handPaths[hand];
	XrActionStateFloat state{XR_TYPE_ACTION_STATE_FLOAT};
	if (XR_FAILED(xrGetActionStateFloat(app.session, &info, &state)) || !state.isActive)
		return 0.0f;
	return state.currentState;
}

bool getBool(App &app, XrAction action, int hand) {
	XrActionStateGetInfo info{XR_TYPE_ACTION_STATE_GET_INFO};
	info.action = action;
	if (hand >= 0)
		info.subactionPath = app.handPaths[hand];
	XrActionStateBoolean state{XR_TYPE_ACTION_STATE_BOOLEAN};
	if (XR_FAILED(xrGetActionStateBoolean(app.session, &info, &state)) || !state.isActive)
		return false;
	return state.currentState == XR_TRUE;
}

XrVector2f getStick(App &app, int hand) {
	XrActionStateGetInfo info{XR_TYPE_ACTION_STATE_GET_INFO};
	info.action = app.stickAction;
	info.subactionPath = app.handPaths[hand];
	XrActionStateVector2f state{XR_TYPE_ACTION_STATE_VECTOR2F};
	if (XR_FAILED(xrGetActionStateVector2f(app.session, &info, &state)) || !state.isActive)
		return {0, 0};
	return state.currentState;
}

// Seuil avec hystérésis : évite les rebonds autour de la valeur limite.
bool threshold(bool wasDown, float value) {
	return wasDown ? value > 0.35f : value > 0.6f;
}

void setKey(Button &b, bool down, unsigned key, unsigned mods) {
	if (down == b.down)
		return;
	b.down = down;
	CoreHost::get().key(key, down, mods);
}

// Envoie au jeu une touche du clavier virtuel (appui bref).
void typeKey(App &app, unsigned key, unsigned mods, double now) {
	unsigned retroMods = (mods & lolvr::kUiModShift) ? (unsigned)RETROKMOD_SHIFT : 0u;
	CoreHost::get().key(key, true, retroMods);
	app.pendingKeys.push_back({key, retroMods, now + 0.07});
}

void releaseTypedKeys(App &app, double now, bool all) {
	for (size_t i = 0; i < app.pendingKeys.size();) {
		if (all || now >= app.pendingKeys[i].releaseAt) {
			CoreHost::get().key(app.pendingKeys[i].key, false, app.pendingKeys[i].mods);
			app.pendingKeys.erase(app.pendingKeys.begin() + (long)i);
		} else {
			i++;
		}
	}
}

void storeItem(App &app, int hand) {
	bool full = true;
	for (uint8_t u : app.level.invUsed)
		full = full && u != 0;
	CoreHost::get().storeHandItem(app.quickSlots); // (plein : le jeu le dit, et l'objet reste en main)
	pulse(app, hand, full ? 0.80f : 0.35f, full ? 0.12f : 0.025f);
}

void updateInput(App &app, XrTime time, float dt, double now) {
	XrActiveActionSet active{app.actionSet, XR_NULL_PATH};
	XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
	sync.countActiveActionSets = 1;
	sync.activeActionSets = &active;
	xrSyncActions(app.session, &sync);

	// (1.31) Les réglages VR, une de leurs fenêtres ou la page des contrôles : rien de la manette ne va au jeu. Il attendait derrière,
	// gardait chaque pas et chaque touche, et les jouait tous à la fermeture.
	const bool vrMenu = app.ui.settingsOpen() || app.helpOpen || app.devReportOpen;
	// Les boutons changeables : ce que fait chacun selon le profil de manettes (Réglages VR,
	// Manettes et boutons). fnDown[f] : un bouton qui fait f est enfoncé.
	bool fnDown[lolvr::kFnCount] = {false};
	{
		const uint8_t *map = app.ui.buttonMap();
		// (les poignées, des deux mains ; « personnage suivant » : voir plus bas, gauche et droite)
		const bool slot[lolvr::kSlotCount] = {getBool(app, app.aAction, -1), getBool(app, app.bAction, -1), getBool(app, app.xAction, -1),
		                                      getBool(app, app.yAction, -1), app.squeezeDown[kLeft] || app.squeezeDown[kRight],
		                                      getBool(app, app.stickClickAction, kLeft), getBool(app, app.stickClickAction, kRight)};
		// (1.8.3) La page des contrôles ouverte : ses boutons s'essaient sans rien faire dans le jeu, leur ligne
		// s'allume (ui.h, heldButtons) ; pas avant d'être relâchés, si la page se ferme entre-temps. Recentrer, lui,
		// marche toujours.
		app.heldButtons = 0;
		for (int i = 0; i < lolvr::kSlotCount; i++) {
			const uint32_t bit = 1u << i;
			app.heldButtons |= slot[i] ? bit : 0;
			if (!slot[i])
				app.helpSwallow &= ~bit;
			else if (vrMenu && map[i] != lolvr::kFnRecenter)
				app.helpSwallow |= bit;
		}
		for (int i = 0; i < lolvr::kSlotCount; i++)
			if (slot[i] && !(app.helpSwallow & (1u << i)) && map[i] < lolvr::kFnCount && !(i == lolvr::kSlotGrip && map[i] == lolvr::kFnNextChar))
				fnDown[map[i]] = true;
	}
	bool fnPressed[lolvr::kFnCount];
	for (int i = 0; i < lolvr::kFnCount; i++) {
		fnPressed[i] = fnDown[i] && !app.fnWasDown[i];
		app.fnWasDown[i] = fnDown[i];
	}
	// Recentrer : l'écran (et la pièce) devant soi.
	bool r3Raw = fnDown[lolvr::kFnRecenter];
	// (1.10) R3 tenu une seconde recentre toujours, même si le profil lui donne autre chose.
	if (!getBool(app, app.stickClickAction, kRight))
		app.r3Since = -1.0;
	else if (app.r3Since < 0.0)
		app.r3Since = now;
	r3Raw = r3Raw || (app.r3Since >= 0.0 && now - app.r3Since > 1.0 && app.ui.buttonMap()[lolvr::kSlotR3] != lolvr::kFnRecenter);
	bool recenter = r3Raw;
	if (app.headValid && recenter && !app.recenterDown) {
		updateFloor(app, time);
		placeScreen(app, true);
		app.dunYaw = app.anchorYaw; // le groupe regarde de nouveau droit devant
		pulse(app, kRight, 0.3f, 0.03f);
	}
	app.recenterDown = r3Raw;

	// Position des manettes (les gants les suivent)
	for (int h = 0; h < 2; h++) {
		XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
		app.aimValid[h] = XR_SUCCEEDED(xrLocateSpace(app.aimSpaces[h], app.localSpace, time, &loc)) &&
		                  (loc.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT) &&
		                  (loc.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT);
		if (app.aimValid[h])
			app.aimPose[h] = loc.pose;
	}

	// Gâchette = clic gauche ; la main qui clique devient le pointeur. Les poignées : ce que dit le
	// profil (« Classique » : le personnage d'avant à gauche, le suivant à droite).
	bool clicked[2] = {false, false};
	bool gripPressed[2] = {false, false};
	for (int h = 0; h < 2; h++) {
		app.triggerValue[h] = getFloat(app, app.triggerAction, h);
		app.squeezeValue[h] = getFloat(app, app.squeezeAction, h);
		bool trigger = threshold(app.triggerDown[h], app.triggerValue[h]);
		bool squeeze = threshold(app.squeezeDown[h], app.squeezeValue[h]);
		gripPressed[h] = squeeze && !app.squeezeDown[h] && !vrMenu; // (1.8.3 : page des contrôles ouverte, sans effet)
		bool pressedNow = trigger && !app.triggerDown[h];
		int other = 1 - h;
		if (pressedNow && app.aimValid[h] && !app.triggerDown[other] && !app.squeezeDown[other])
			app.activeHand = h;
		clicked[h] = pressedNow;
		app.triggerDown[h] = trigger;
		app.squeezeDown[h] = squeeze;
	}
	if (!app.aimValid[app.activeHand] && app.aimValid[1 - app.activeHand])
		app.activeHand = 1 - app.activeHand;

	// Le pointeur part du bout de l'index du gant : panneaux, poignées, clavier ou écran.
	int hand = app.activeHand;
	XrVector2f left = getStick(app, kLeft);
	XrVector2f right = getStick(app, kRight);
	const bool menuButton = getBool(app, app.menuAction, -1);
#if LOLVR_ESSAI
	markUpdate(app, now, app.squeezeDown[kLeft] && app.squeezeDown[kRight],
	           !app.triggerDown[kLeft] && !app.triggerDown[kRight] && hypotf(left.x, left.y) < 0.35f && hypotf(right.x, right.y) < 0.35f);
#endif
	{ // (1.8.3) le reste de ce que la page des contrôles allume
		app.heldButtons |= fabsf(left.x) > 0.5f || fabsf(left.y) > 0.5f ? lolvr::kHeldLeftStick : 0;
		app.heldButtons |= fabsf(right.x) > 0.5f ? lolvr::kHeldRightStick : 0;
		app.heldButtons |= app.triggerDown[kLeft] || app.triggerDown[kRight] ? lolvr::kHeldTrigger : 0;
		app.heldButtons |= menuButton ? lolvr::kHeldMenu : 0;
		if (!menuButton)
			app.helpSwallow &= ~(uint32_t)lolvr::kHeldMenu;
		else if (app.helpOpen)
			app.helpSwallow |= lolvr::kHeldMenu;
	}
	lolvr::UiFrameOutput ui;
	updateUi(app, time, dt, now, true, clicked[hand] && app.triggerDown[hand], right, ui);
	if (vrMenu)
		app.stickWait = true;
	else if (sqrtf(left.x * left.x + left.y * left.y) < 0.25f && sqrtf(right.x * right.x + right.y * right.y) < 0.25f)
		app.stickWait = false;
	if (app.stickWait) // (et ensuite, seulement une fois relâchés)
		left = right = XrVector2f{0.0f, 0.0f};
	// Le sac ouvert sur une seule colonne, visé : ce joystick, à gauche ou à droite, montre la voisine au lieu de tourner.
	if (ui.dragging || fnDown[lolvr::kFnView])
		app.bagStick.drop();
	else if (const int step = app.bagStick.update(right.x, right.y, ui.bagAim && app.inDungeon && app.level.magicMenu < 0 && !app.gameMenuOpen)) {
		app.ui.stepBag(step > 0);
		pulse(app, kRight, 0.25f, 0.02f);
	}
	// (1.27.1) La boîte de texte de la colonne : gâchette tenue, elle suit le doigt (par un coin, elle grandit) ; un clic bref
	// va où il serait allé sans elle, au relâcher.
	bool bandClick = false;
	if (app.bandHold == 0) {
		if (clicked[hand] && app.triggerDown[hand] && app.bandAim && !ui.dragging) {
			app.bandHold = app.bandCorner ? 3 : 1;
			app.bandHoldAt = now;
			app.bandOff = app.bandAnchor - (app.rayTip + app.rayDir * app.bandAimT);
			clicked[hand] = false;
			app.holdTrigger = true;
			if (app.bandHold == 3)
				pulse(app, hand, 0.45f, 0.03f);
		}
	} else if (!app.triggerDown[hand] || !app.aimValid[hand] || !(app.inDungeon || app.bandShown)) {
		if (app.bandHold == 1 && app.triggerDown[hand] == false) {
			if (app.level.textRect == 0 && !app.level.sceneBusy && !app.cutscene) {
				app.lineClosed = app.lineHash; // (1.28.1 : un simple message se ferme d'un clic)
				pulse(app, hand, 0.25f, 0.02f);
			} else {
				bandClick = clicked[hand] = true;
				app.holdTrigger = false;
			}
		} else {
			app.lineTextAt = now; // (posée : elle s'efface quatre secondes plus tard)
			app.settingsDirty = true;
			pulse(app, hand, 0.25f, 0.02f);
		}
		app.bandHold = 0;
	} else if (app.bandHold == 1 && now - app.bandHoldAt > 0.35) {
		app.bandHold = 2;
		pulse(app, hand, 0.45f, 0.03f);
	}
	bool toGame = ui.buttonsToGame && !ui.dragging && !vrMenu;
	if (ui.keyPressed) // (1.10 : chaque touche tapée, au doigt ou à la gâchette, et plus nettement)
		pulse(app, ui.pokeHand >= 0 ? ui.pokeHand : hand, 0.85f, 0.045f);
	if (ui.tipClosed)
		app.holdTrigger = true; // (1.9 : la note fermée ; la gâchette encore tenue ne clique pas ce qu'elle cachait)
	if (ui.restClick) {
		// Le repos (ZZZ) de la paume droite : un clic bref sur le bouton du jeu.
		app.synthU = 44.0f / 320.0f;
		app.synthV = 189.0f / 200.0f;
		app.synthClickUntil = now + 0.16;
		app.clickPulse = 1.0f;
		pulse(app, hand, 0.30f, 0.02f); // (1.8.1 : la main qui clique ; avant, toujours la droite)
	}
	// (1.30) Un objet utilisable en main : la gâchette gardée sur un personnage le lui fait utiliser (boire, manger, lire,
	// lancer) ; un clic bref ouvre sa fiche, comme avant. Pas dans une fiche, une scène ou un menu, où le jeu ne le fait pas.
	const bool canUse = app.inDungeon && app.characters > 0 && app.level.itemInHand && app.level.handUsable && app.level.magicMenu < 0 && !app.level.sceneBusy &&
	                    !app.cutscene && !app.gameMenuOpen && !app.automapOpen && !app.sleeping && !app.charSheet && !app.helpOpen && !app.ui.settingsOpen();
	int aimedChar = -1;
	if (ui.pointerValid && ui.buttonsToGame && ui.gv * 200.0f >= 143.0f && ui.gv * 200.0f < 177.0f)
		for (int i = 0; i < app.characters && i < 4; i++) {
			const float x = ui.gu * 320.0f - (float)portraitX(app.characters, i); // (son portrait et ses barres, pas ses deux boutons)
			if (x >= 0.0f && x < 44.0f)
				aimedChar = i;
		}
	auto useItem = [&](int c) {
		CoreHost::get().useHandItem(c);
		app.tipGestures |= 1u << lolvr::kTipPotion;
		app.clickPulse = 1.0f;
	};
	if (app.itemHold.active()) {
		const lolvr::ItemHold::Result res = app.itemHold.update(now, app.triggerDown[hand], aimedChar, canUse);
		if (res == lolvr::ItemHold::kUse) {
			useItem(app.itemHold.target());
			pulse(app, hand, 0.55f, 0.05f);
		} else if (res == lolvr::ItemHold::kClick) {
			app.synthU = ui.gu;
			app.synthV = ui.gv;
			app.synthClickUntil = now + 0.16;
			app.clickPulse = 1.0f;
			pulse(app, hand, 0.28f, 0.018f);
		}
		ui.gameClick = false;
		clicked[hand] = false;
		toGame = false;
	} else if (clicked[hand] && app.triggerDown[hand] && !ui.dragging && canUse && aimedChar >= 0) {
		app.itemHold.start(aimedChar, now);
		clicked[hand] = false;
		toGame = false;
	}
	if (ui.gameClick && ui.pointerValid) {
		// Un appui bref sur une fenêtre (la gâchette maintenue la déplace) : le clic, au relâcher.
		app.synthU = ui.gu;
		app.synthV = ui.gv;
		app.synthClickUntil = now + 0.16;
		app.clickPulse = 1.0f;
		pulse(app, hand, 0.28f, 0.018f);
	}
	// Le curseur du jeu : l'app le dessine elle-même sur l'écran ou la fenêtre visée, et nulle part
	// ailleurs (dans l'image du jeu, il débordait sur deux fenêtres voisines).
	{
		const bool own = app.level.cursorW > 0 && app.level.cursorRgba.size() >= (size_t)app.level.cursorW * app.level.cursorH * 4;
		// (1.4) Plus de flèche du jeu nulle part (le pointeur suffit) : le jeu ne la dessine jamais dans son
		// image ; l'app ne montre que l'objet tenu.
		CoreHost::get().setOwnCursor(true);
		if (own && ui.pointerValid && ui.hitPixel > 0.0f && CoreHost::get().cursorShown() && app.level.itemInHand)
			drawGameCursor(app, ui.hit, ui.hitRight, ui.hitUp, ui.hitPixel, app.itemHold.progress(now));
		else if (own && app.aimOnUi && !ui.dragging && ui.hitValid && (!ui.pointerValid || ui.hitPixel <= 0.0f) && app.level.itemInHand && CoreHost::get().cursorShown() && app.inDungeon) // (1.30.2 : devant la bourse, le compas, le livre, l'objet reste dans la main)
			drawGameCursor(app, ui.hit, ui.hitRight, ui.hitUp, ui.partyBlockPixel > 0.0f ? ui.partyBlockPixel : 0.0026f);
		else if (own && !app.dungeonMode && app.aimValid[hand] && !app.aimOnUi && !ui.dragging && app.level.itemInHand && app.inDungeon) // (1.36 : en classique et en réalité mixte, hors de l'écran et des fenêtres : au bout du doigt)
			showHeldItem(app, app.rayTip + app.rayDir * 3.5f); // (1.37.1 : au bout du faisceau, voir scene.cpp)
	}
	// Un objet posé visé (sur la case du groupe ou celle devant), la main vide : le jeu le met dans la
	// main directement (sans chercher ses pixels dans la vue, de près comme de loin).
	if (clicked[hand] && toGame && app.dungeonVisible && !app.aimOnUi && app.pickItem > 0 && !app.level.itemInHand && app.inDungeon) {
		CoreHost::get().pickupItem(app.pickItem);
		app.holdTrigger = true; // (pas de clic dans le jeu pour cette pression)
	}
	// Un mur de côté visé en 3D : se tourner vers lui, puis cliquer (voir pendingFace).
	// (1.3 : pas dans un lieu — sur sa case, son image montrée — : le clic y va tout de suite, sans quart de tour
	// ni attente d'une seconde et demie ; on entre d'un clic sur la porte)
	if (clicked[hand] && toGame && app.dungeonVisible && !app.aimOnUi && app.pickFace >= 0 && app.inDungeon &&
	    app.pickFace != (app.level.direction & 3) && app.alignTurn == 0 && !(app.atHold && app.holdPlaceShown)) {
		const int pd = app.level.direction & 3, diff = (app.pickFace - pd) & 3;
		if (diff == 1 || diff == 3) {
			const bool leftTurn = diff == 3;
			typeKey(app, leftTurn ? RETROK_HOME : RETROK_PAGEUP, 0, now);
			app.alignTurn = leftTurn ? 1 : -1;
			app.alignExpect = app.pickFace;
			app.alignUntil = now + 1.0;
			app.moveBlockUntil = now + 0.30;
			app.pendingFace = app.pickFace;
			app.pendingFrom = pd;
			app.pendingU = ui.gu;
			app.pendingV = ui.gv;
			app.pendingUntil = now + 1.5;
			app.holdTrigger = true;
		}
	}
	// (0.92) La fenêtre d'un lieu, face à son image depuis la case d'avant (l'auberge, la hutte de Buck…) :
	// un clic sur l'image fait avancer le groupe dans le lieu, puis le même clic est rejoué dans le jeu dès
	// qu'il montre le lieu à son tour — sur la porte, on entre d'un seul clic.
	// (1.10.1) Ce pas-là part maintenant de lui-même, dès que la fenêtre s'ouvre : dans le jeu, c'est sur la case
	// du lieu que la voix part (« Uh oh! », devant le manoir) ; avant, elle attendait un clic, puis le pas.
	if (!app.facePlace) {
		app.placeFacedAt = -1.0;
		if (!app.atHold && !app.gameMenuOpen && !app.menuOverPlace && app.inDungeon && !app.level.sceneBusy && now - app.placeStepAt > 1.5)
			app.placeStepKey = -1;
	} else if (app.previewOn && app.inDungeon && !app.gameMenuOpen) {
		const int key = (int)app.level.block * 4 + (app.level.direction & 3);
		if (app.placeFacedAt < 0.0)
			app.placeFacedAt = now;
		// (1.30.1) L'engrenage cliqué devant le lieu : on y reste, menu ouvert puis refermé ; le pas automatique partait en même
		// temps que le menu.
		if (app.menuAfterStep > 0.0 || now - app.menuAskedAt < 2.5)
			app.placeStepKey = key;
		// (niveaux 2 et 3 : l'auberge, Buck, le manoir, les marinas. À Yvel, le pas entre tout de suite dans le
		// lieu, ou dans sa scène : il reste au joueur.)
		if ((app.level.level == 2 || app.level.level == 3) && key != app.placeStepKey && now - app.placeFacedAt > 0.2 && !app.level.sceneBusy && app.alignTurn == 0) {
			typeKey(app, RETROK_UP, 0, now);
			app.placeStepKey = key;
			app.placeStepAt = now;
			app.placeStickWait = true;
		}
	}
	if (clicked[hand] && toGame && app.facePlace && app.previewOn && ui.pointerValid && app.inDungeon) {
		if (now - app.placeStepAt > 1.0) // (le pas déjà parti : seulement le clic, à rejouer)
			typeKey(app, RETROK_UP, 0, now);
		app.placeStepAt = now;
		app.placeStepKey = (int)app.level.block * 4 + (app.level.direction & 3);
		app.placeStickWait = true;
		app.placeClickPending = true;
		app.placeClickAtHold = false;
		app.placeClickU = ui.gu;
		app.placeClickV = ui.gv;
		app.placeClickUntil = now + 4.0;
		app.holdTrigger = true;
	}
	// (0.98) Sur la case du lieu, avant que le jeu montre le sien (sa fenêtre montre déjà notre image du
	// lieu) : le clic attend le jeu, puis y est rejoué — on entre dès la première image, sans attendre.
	if (clicked[hand] && toGame && app.atHold && app.previewOn && !app.facePlace && !app.holdPlaceShown &&
	    ui.pointerValid && app.inDungeon && !app.placeClickPending) {
		app.placeClickPending = true;
		app.placeClickAtHold = true;
		app.placeClickU = ui.gu;
		app.placeClickV = ui.gv;
		app.placeClickUntil = now + 4.0;
		app.holdTrigger = true;
	}
	if (app.placeClickPending) {
		if (now > app.placeClickUntil) {
			app.placeClickPending = false;
		} else if (!app.placeAutoEnter && app.atHold && app.holdPlaceShown && (app.level.sceneBusy || app.placeClickAtHold) && now >= app.synthClickUntil) {
			// (1.7.2 : pas pendant le pas automatique ci-dessous, celui d'un pas en avant)
			app.synthU = app.placeClickU;
			app.synthV = app.placeClickV;
			app.synthClickUntil = now + 0.16;
			app.placeClickPending = false;
		}
	}
	// (1.4) Sur la case d'un lieu, en y marchant : dès que le jeu montre le lieu, le pas qui y entre.
	// (1.7.2) Le jeu lève son drapeau de scène en même temps qu'il montre le lieu : ce drapeau n'annule plus le
	// pas quand la vue montre bien l'image du lieu. Avant, il était annulé à chaque fois, dans tous les lieux,
	// et il fallait un clic de plus. (Banc : e2e_test, « entre » : on entre à l'auberge, la marina, chez Buck.)
	if (app.placeAutoEnter) {
		if (now > app.placeAutoEnterUntil || !app.atHold || (app.level.sceneBusy && !app.holdPlaceShown)) {
			app.placeAutoEnter = false;
		} else if (app.holdPlaceShown && app.alignTurn == 0 && now >= app.synthClickUntil) {
			typeKey(app, RETROK_UP, 0, now);
			app.placeAutoEnter = false;
			app.placeClickPending = false; // (le clic qui y menait n'a plus à être rejoué)
		}
	}
	// (1.10.1) L'engrenage devant un lieu : le jeu n'y ouvre pas son menu ; un pas en arrière, puis le menu.
	if (app.menuAfterStep > 0.0) {
		if (now - app.menuAfterStep > 2.0 || app.gameMenuOpen) {
			app.menuAfterStep = -1.0;
		} else if (!app.atHold && !app.level.sceneBusy && now - app.menuAfterStep > 0.3) {
			app.menuAfterStep = -1.0;
			gameMenuButton(app, now);
		}
	}
	// (1.10.1) L'auberge, avant d'avoir trouvé Timothy : dans le jeu, sa réplique (« Ah hah! This is the Grey
	// Eagle. ») ne part qu'à un clic sur l'image ; ce clic se fait seul en y arrivant, hors de la porte.
	if (app.placeHail) {
		if (!app.atHold || app.placeClickPending || clicked[hand]) {
			app.placeHail = false;
		} else if (app.holdPlaceShown && app.level.sceneBusy && now - app.holdEnteredAt > 0.2 && now >= app.synthClickUntil) {
			app.synthU = 0.80f;
			app.synthV = 0.15f;
			app.synthClickUntil = now + 0.16;
			app.placeHail = false;
		}
	}
	if (bandClick && toGame && ui.pointerValid && !app.holdTrigger) {
		app.synthU = ui.gu;
		app.synthV = ui.gv;
		app.synthClickUntil = now + 0.16;
		app.clickPulse = 1.0f;
	}
	if (app.holdTrigger) {
		if (!app.triggerDown[hand])
			app.holdTrigger = false;
		toGame = false;
	}
	if (app.pendingFace >= 0) {
		if (now > app.pendingUntil) {
			app.pendingFace = -1;
		} else if ((app.level.direction & 3) == app.pendingFace && app.alignTurn == 0 && now >= app.synthClickUntil) {
			app.synthU = app.pendingU;
			app.synthV = app.pendingV;
			app.synthClickUntil = now + 0.16;
			app.pendingFace = -1;
			// Puis se retourner : sans ça, le groupe restait tourné vers ce mur, le monde immobile,
			// et « devant » n'était plus devant le joueur (marcher menait au mur ; après un repos
			// réveillé par un tel clic, par exemple) jusqu'au recentrage.
			app.returnAt = now + 0.45;
		}
	}
	// (1.12.1) Le retour se vérifie au lieu de se demander une seule fois : la touche perdue (un menu ouvert, un clic au
	// même instant) ou le clic abandonné laissait le groupe tourné vers le mur, la boussole d'un quart de tour à côté
	// de ce qu'on voyait, jusqu'au recentrage. Tant qu'il n'est pas droit devant le joueur, au calme, il y revient.
	const int back = app.dungeonVisible ? lolvr::quartersToFront(app.dunYaw, app.anchorYaw) : 0;
	if (back != 0 && app.gameStarted && app.inDungeon && !app.sleeping && !app.cutscene && now >= app.returnAt && app.pendingFace < 0 && app.alignTurn == 0 && !app.level.sceneBusy && !app.gameMenuOpen &&
	    !app.automapOpen && !app.charSheet && app.turnFade <= 0.0f && now >= app.synthClickUntil && (int)(app.level.direction & 3) == app.shownDir) {
		const bool leftTurn = back < 0;
		typeKey(app, leftTurn ? RETROK_HOME : RETROK_PAGEUP, 0, now);
		app.alignTurn = leftTurn ? 1 : -1;
		app.alignExpect = (app.shownDir + (leftTurn ? 3 : 1)) & 3;
		app.alignUntil = now + 1.0;
		app.moveBlockUntil = now + 0.30;
		app.returnAt = now + 1.3; // (perdue : une autre)
	}
	if (now < app.synthClickUntil) {
		// Bouton de magie : un clic bref sur le bouton du personnage, à la place du pointeur.
		CoreHost::get().setPointer(app.synthU, app.synthV);
		CoreHost::get().setMouseButtons(app.synthClickUntil - now > 0.06, false);
	} else {
		if (ui.pointerValid)
			CoreHost::get().setPointer(ui.gu, ui.gv);
		// Clic droit (boire une potion, utiliser un objet) : les boutons du profil qui le font
		// (dans « Classique », X).
		bool xRight = fnDown[lolvr::kFnRightClick] && ui.pointerValid && !ui.dragging && !(app.inDungeon && app.characters > 0 && app.level.magicMenu >= 0);
		CoreHost::get().setMouseButtons(app.triggerDown[hand] && toGame && !ui.pressPending, xRight);
		if (xRight && !app.keyboardButtonDown) {
			if (app.level.itemInHand && app.level.handUsable)
				app.tipGestures |= 1u << lolvr::kTipPotion;
			app.clickPulse = 1.0f;
			pulse(app, hand, 0.28f, 0.018f);
		}
		app.keyboardButtonDown = xRight;
	}
	if (clicked[hand] && toGame && ui.pointerValid && app.inDungeon) {
		// (1.9.2, pour les astuces) La lanterne cliquée (la colonne du jeu, ou son icône au poignet : le même
		// point).
		if (ui.gu >= 288.0f / 320.0f && ui.gv * 200.0f >= 55.0f && ui.gv * 200.0f < 84.0f)
			app.tipGestures |= 1u << lolvr::kTipLantern;
	}
	if (clicked[hand] && toGame) {
		app.clickPulse = 1.0f;
		pulse(app, hand, 0.28f, 0.018f);
	}

	// (1.32) Une fiche ouverte dans le donjon en 3D : les monstres continuent ; un pas ou un virage la referme, puis se fait.
	// (1.33) La Colonne : la fiche est une fenêtre à part, le jeu continue dessous (attaquer, lancer un sort, prendre, tourner) ;
	// un pas la ferme, et c'est le moteur qui le fait.
	const int live = !app.dungeonMode ? 0 : app.hudMode == 4 ? 2 : 1;
	const int view = app.dungeonMode ? 0 : windowsView(app) ? 1 : 2;
	if (view != app.viewSent) {
		CoreHost::get().setView(view);
		app.viewSent = view;
	}
	if (app.gameStarted && live != app.sheetLiveSent) {
		CoreHost::get().sheetLive(live);
		app.sheetLiveSent = live;
	}
	const bool sheetFirst = app.dungeonMode && app.charSheet;
	if (sheetFirst && (sqrtf(left.x * left.x + left.y * left.y) > 0.6f || (fabsf(right.x) > 0.6f && !app.bagStick.owns())) && !app.gameMenuOpen && !ui.dragging)
		CoreHost::get().closeSheet();
	// (1.34.1) La fiche à part : un pas la ferme même s'il est bloqué (un monstre devant) ; un virage aussi, c'est le moteur qui le voit.
	const bool stepAsked = app.dungeonMode && app.level.sheetChar >= 0 && sqrtf(left.x * left.x + left.y * left.y) > 0.6f && !app.gameMenuOpen && !ui.dragging;
	if (stepAsked && !app.sheetStep)
		CoreHost::get().closeSheet();
	app.sheetStep = stepAsked;

	// Joysticks : gauche = avancer/reculer/pas de côté, droit = tourner.
	bool zoomMode = fnDown[lolvr::kFnView];
	bool viewMap = false;
	bool stickBusy = zoomMode || ui.dragging; // le joystick droit règle l'écran ou un panneau
	// Une seule direction à la fois : celle où le joystick penche le plus. La direction tenue garde
	// l'avantage, pour qu'un pas un peu en biais ne change pas de direction en route.
	{
		float ax = fabsf(left.x), ay = fabsf(left.y);
		float m = ax > ay ? ax : ay;
		bool pushed = m > (app.moveDir ? 0.35f : 0.55f);
		int dir = 0; // 1 avant, 2 arrière, 3 gauche, 4 droite (par rapport au groupe)
		// Donjon 3D : on marche vers là où l'on regarde. Le joystick indique une direction par rapport
		// au regard ; on prend la direction du donjon (nord, est, sud, ouest) la plus proche, et on
		// envoie au jeu le pas correspondant (avant, arrière ou de côté) selon l'orientation du groupe.
		const bool gaze3d = app.dungeonVisible && app.headValid;
		const int pdir = app.level.direction & 3;
		float gaze = 0.0f;
		// (le joystick suit la direction du groupe, pas la tête ; le groupe ne se tourne plus de
		// lui-même vers le regard)
		if (gaze3d)
			gaze = app.dunYaw;
		if (!pushed) {
			app.moveAbs = -1;
		} else if (gaze3d) {
			float want = gaze + atan2f(-left.x, left.y); // angle positif : vers la gauche
			auto roomYawOf = [&](int d) { return app.dunYaw - (float)((d - pdir) & 3) * 1.5707963f; };
			if (app.moveAbs < 0 || fabsf(wrapAngle(want - roomYawOf(app.moveAbs))) > 1.05f) {
				int r = (int)lroundf(wrapAngle(want - app.dunYaw) / 1.5707963f); // +1 : à gauche du groupe
				app.moveAbs = (pdir - r) & 3;
			}
			int rel = (app.moveAbs - pdir) & 3; // 0 devant, 1 à droite, 2 derrière, 3 à gauche
			dir = rel == 0 ? 1 : rel == 1 ? 4 : rel == 2 ? 2 : 3;
		} else {
			bool horizontal = ax > ay;
			if (app.moveDir == 1 || app.moveDir == 2)
				horizontal = ax > ay * 1.5f;
			else if (app.moveDir == 3 || app.moveDir == 4)
				horizontal = ax * 1.5f > ay;
			dir = horizontal ? (left.x < 0 ? 3 : 4) : (left.y > 0 ? 1 : 2);
		}
		// À l'arrêt, le groupe se tourne de lui-même vers l'endroit que le joueur regarde (sans que la
		// pièce bouge) : les clics, les attaques et le mur « devant » sont ainsi ceux qu'il voit. Pas
		// quand il vise une fenêtre ou l'écran (il consulte l'inventaire, il ne se détourne pas).
		bool canAlign = gaze3d && !pushed && !app.aimOnUi && app.alignTurn == 0 && !app.level.sceneBusy && !app.charSheet && !app.automapOpen &&
		                app.turnFade <= 0.0f && !stickBusy && fabsf(right.x) < 0.3f;
		float off = gaze3d ? wrapAngle(gaze - app.dunYaw) : 0.0f;
		if (canAlign && fabsf(off) > 0.87f) {
			if (app.gazeOffSince <= 0.0)
				app.gazeOffSince = now;
			if (now - app.gazeOffSince > 0.35) {
				bool leftTurn = off > 0.0f;
				typeKey(app, leftTurn ? RETROK_HOME : RETROK_PAGEUP, 0, now);
				app.alignTurn = leftTurn ? 1 : -1;
				app.alignExpect = (pdir + (leftTurn ? 3 : 1)) & 3;
				app.alignUntil = now + 1.0;
				app.moveBlockUntil = now + 0.30;
				app.gazeOffSince = 0.0;
			}
		} else {
			app.gazeOffSince = 0.0;
		}
		app.moveDir = dir;
		bool moveOk = now >= app.moveBlockUntil && app.alignTurn == 0 && !sheetFirst;
		if (!pushed)
			app.placeStickWait = false;
		setKey(app.kUp, dir == 1 && moveOk && !app.placeStickWait, RETROK_UP);
		setKey(app.kDown, dir == 2 && moveOk, RETROK_DOWN);
		setKey(app.kSlideL, dir == 3 && moveOk, RETROK_LEFT);
		setKey(app.kSlideR, dir == 4 && moveOk, RETROK_RIGHT);
		// (1.0) À la sortie d'un lieu (l'auberge) : un pas demandé pendant que le jeu finissait sa scène s'y
		// perdait, et le joystick tenu n'en redemandait pas — une à deux secondes sans avancer. Tenu sans
		// que le groupe bouge, le pas est redemandé (relâché, puis enfoncé) tant que le lieu est tout proche.
		Button *const mv[4] = {&app.kUp, &app.kDown, &app.kSlideL, &app.kSlideR};
		static const unsigned mvKey[4] = {RETROK_UP, RETROK_DOWN, RETROK_LEFT, RETROK_RIGHT};
		int held = -1;
		for (int i = 0; i < 4; i++)
			if (mv[i]->down)
				held = i;
		if (held < 0 || now - app.placeExitAt > 3.0) {
			app.moveRetryBlock = -1;
		} else if (app.moveRetryBlock != (int)app.level.block) {
			app.moveRetryBlock = (int)app.level.block;
			app.moveRetryAt = now + 0.30;
		} else if (now >= app.moveRetryAt && !app.level.sceneBusy) {
			CoreHost::get().key(mvKey[held], false, 0);
			CoreHost::get().key(mvKey[held], true, 0);
			app.moveRetryAt = now + 0.30;
		}
	}
	// (1.18) Le demi-tour : le joystick droit tiré franchement vers le bas. Jamais pendant un virage : il faut être reparti
	// du centre, sans virage commencé en route. (1.19) Tout le quart du bas compte (avant : presque au fond, bien droit), et le bas n'y
	// fait plus jamais un virage : il faut repasser par le centre.
	{
		const float rl = sqrtf(right.x * right.x + right.y * right.y);
		if (rl < 0.25f) {
			app.turnBackArmed = true;
			app.turnBackLock = false;
			app.turnBackSince = -1.0;
		} else if (app.kTurnL.down || app.kTurnR.down || right.y > 0.25f || stickBusy || app.bagStick.stepped()) {
			app.turnBackArmed = false;
			app.turnBackSince = -1.0;
		} else if (app.turnBackArmed && right.y < -0.60f && -right.y > fabsf(right.x)) {
			if (app.turnBackSince < 0.0)
				app.turnBackSince = now;
			if (now - app.turnBackSince >= 0.05) {
				app.turnBackArmed = false;
				app.turnBackSince = -1.0;
				app.turnBackLock = true;
				if (app.gameStarted && app.inDungeon && !app.level.sceneBusy && !app.gameMenuOpen && !app.cutscene && !app.automapOpen && !app.sleeping &&
				    app.cinema <= 0.0f && app.turnFade <= 0.0f && app.alignTurn == 0 && !app.exitStep && !app.level.spellBusy) {
					CoreHost::get().turnAround();
					app.moveBlockUntil = now + 0.30;
				}
			}
		} else {
			app.turnBackSince = -1.0;
		}
	}
	// (1.28.2) Les niveaux d'un sort ouverts : ce joystick vers le haut ou le bas choisit la ligne ; ni virage ni demi-tour
	// tant qu'ils le sont, ni ensuite avant d'être repassé par le centre.
	{
		const float rl = sqrtf(right.x * right.x + right.y * right.y);
		if (app.inDungeon && app.characters > 0 && app.level.magicMenu >= 0 && !stickBusy) {
			app.turnBackArmed = false;
			app.turnBackSince = -1.0;
			app.turnBackLock = true;
			if (app.spellMenuChar == app.level.magicMenu) { // (sa première ligne est choisie : voir plus bas)
				const int step = app.spellStick.update(now, right.x, right.y), n = std::max(1, (int)app.level.magicLevels);
				const int to = std::max(0, std::min(n - 1, app.spellLevel + step));
				if (step && to != app.spellLevel) {
					app.spellLevel = to;
					pulse(app, kRight, 0.20f + 0.10f * (float)to, 0.03f);
				}
			}
		} else {
			app.spellStick.reset(rl >= 0.25f);
		}
	}
	// (1.30) Un objet utilisable en main : ce joystick poussé franchement vers le haut le fait utiliser tout de suite, par le
	// personnage visé, sinon par celui qui est choisi.
	if (app.useStick.update(now, right.x, right.y, canUse && !stickBusy && !zoomMode && !app.kTurnL.down && !app.kTurnR.down && !app.itemHold.active())) {
		useItem(aimedChar >= 0 ? aimedChar : std::max(0, std::min(app.characters - 1, app.selectedChar)));
		pulse(app, kRight, 0.55f, 0.05f);
	}
	const bool down = app.inDungeon && !app.kTurnL.down && !app.kTurnR.down && -right.y > fabsf(right.x);
	const bool noTurn = stickBusy || app.turnBackLock || down || sheetFirst || app.bagStick.owns();
	setKey(app.kTurnL, !noTurn && threshold(app.kTurnL.down, -right.x), RETROK_HOME);
	setKey(app.kTurnR, !noTurn && threshold(app.kTurnR.down, right.x), RETROK_PAGEUP);

	// Clic du joystick gauche :
	//   - maintenu + joystick droit haut/bas : taille de l'écran ; gauche/droite : distance ;
	//   - simple clic bref : décor suivant (bibliothèque, réalité mixte, moniteur cathodique).
	if (zoomMode && !app.zoomDown) {
		app.zoomSince = now;
		app.zoomUsed = false;
	}
	if (zoomMode && cinemaPlaced(app)) {
		// Mode cinéma : haut/bas la taille, gauche/droite la distance (gardées).
		if (fabsf(right.y) > 0.3f && fabsf(right.y) >= fabsf(right.x)) {
			app.cinemaZoom = clampf(app.cinemaZoom * (1.0f + right.y * 0.8f * dt), 0.4f, 2.5f);
			app.zoomUsed = true;
			app.settingsDirty = true;
		} else if (fabsf(right.x) > 0.3f) {
			app.cinemaR = clampf(app.cinemaR * (1.0f + right.x * 0.6f * dt), 0.6f, 4.0f);
			app.zoomUsed = true;
			app.settingsDirty = true;
		}
	} else if (zoomMode) {
		const Limits &lim = kLimits[app.environment];
		if (fabsf(right.y) > 0.3f && fabsf(right.y) >= fabsf(right.x)) {
			shownWidth(app) = clampf(shownWidth(app) * (1.0f + right.y * 0.8f * dt), lim.wMin, lim.wMax); // (un menu seul : sa taille à lui)
			app.zoomUsed = true;
		} else if (fabsf(right.x) > 0.3f) {
			screenDistance(app) = clampf(screenDistance(app) * (1.0f + right.x * 0.6f * dt), lim.dMin, lim.dMax);
			app.zoomUsed = true;
		}
		if (app.zoomUsed)
			placeScreen(app, false);
	} else if (app.zoomDown) {
		if (!app.zoomUsed && now - app.zoomSince < 0.6 && !app.dungeonMode) { // le mode immersif n'a qu'une vue
			setClassic(app, vrModeOf(app), nextClassicView(app), time); // la vue suivante
			pulse(app, kLeft, 0.3f, 0.03f);
		} else if (!app.zoomUsed && now - app.zoomSince < 0.6 && app.dungeonMode && app.inDungeon) {
			viewMap = true; // (1.10) en immersif, L3 : la carte (avant, le sort suivant, comme X)
			pulse(app, kLeft, 0.25f, 0.02f);
		}
		app.settingsDirty = true;
	}
	app.zoomDown = zoomMode;

	// Boutons
	// A et B : dans le donjon, attaque et magie du personnage choisi (joystick droit haut/bas pour
	// en changer) ; partout ailleurs (menus, cinématiques, carte, fiche), Entrée et Échap.
	bool aDown = fnDown[lolvr::kFnAttack], bDown = fnDown[lolvr::kFnMagic];
	bool combat = app.inDungeon && app.characters > 0;
	// (Essai) Les gestes, en immersif : ils déclenchent ce que A et B font déjà. Le bouton du sort (B) ou du sort suivant
	// (X), tenu, fait grandir une lumière dans sa main ; un appui court garde son rôle, à son relâchement.
	// Ailleurs (menu des niveaux ouvert, scène, menu, carte), les boutons agissent à l'appui, comme sans gestes.
	const bool gestures = app.comfort.gestures > 0 && app.dungeonMode && combat && app.level.magicMenu < 0 && !app.level.sceneBusy && !app.cutscene &&
	                      app.cinema <= 0.0f && !app.gameMenuOpen && !app.automapOpen && !app.sleeping && !app.ui.settingsOpen() && !app.helpOpen && !app.chooserOpen;
	app.gestureBlocked = gestures ? app.gestureBlocked & app.heldButtons : app.heldButtons;
	bool magicTap = false, nextTap = false;
	{
		lolvr::GestureInput g;
		g.now = now;
		g.mode = app.dungeonMode ? app.comfort.gestures : 0;
		for (int h = 0; h < 2; h++) {
			g.pos[h] = toVec3(app.aimPose[h].position);
			g.rot[h] = toQuat(app.aimPose[h].orientation);
			g.valid[h] = app.aimValid[h];
		}
		g.head = app.headPos;
		g.headRot = app.headRot;
		g.attackHand = app.leftHanded ? kLeft : kRight;
		g.calm = gestures && !ui.dragging && !app.level.spellBusy;
		g.enemyAhead = (app.level.charReady & 16) != 0;
		g.enemyFar = (app.level.charReady & 512) != 0;
		g.shooters = (uint32_t)app.level.charReady >> 5 & 15u;
		g.attackBusy = app.triggerDown[g.attackHand];
		g.characters = app.characters;
		g.selected = app.selectedChar;
		g.ready = (uint32_t)app.level.charReady & 15u;
		for (int c = 0; c < 4; c++) {
			g.levels[c] = app.level.charLevels[c];
			g.lastLevel[c] = app.spellLast[c];
		}
		if (gestures) {
			const uint8_t *map = app.ui.buttonMap();
			for (int s = lolvr::kSlotA; s <= lolvr::kSlotY; s++) {
				const int fn = map[s], h = s <= lolvr::kSlotB ? kRight : kLeft;
				if ((fn == lolvr::kFnMagic || fn == lolvr::kFnNextSpell) && (app.heldButtons & (1u << s)) && !((app.helpSwallow | app.gestureBlocked) & (1u << s))) {
					g.hold[h] = true;
					app.gestureFn[h] = fn;
				}
			}
		}
		app.gestureOut = app.gestures.update(g);
		const lolvr::GestureOutput &o = app.gestureOut;
		if (gestures) {
			for (int h = 0; h < 2; h++) {
				magicTap = magicTap || (o.tapped[h] && app.gestureFn[h] == lolvr::kFnMagic);
				nextTap = nextTap || (o.tapped[h] && app.gestureFn[h] == lolvr::kFnNextSpell);
			}
			if (o.attack >= 0) {
				typeKey(app, (unsigned)RETROK_F1 + (unsigned)o.attack, 0, now);
				app.tipGestures |= 1u << lolvr::kTipAttack;
				pulse(app, g.attackHand, 0.45f, 0.04f);
			}
			if (o.cast >= 0) {
				CoreHost::get().castSpell(o.cast, o.castLevel);
				app.spellLast[o.cast & 3] = o.castLevel;
				app.tipGestures |= 1u << lolvr::kTipSpell;
				pulse(app, kLeft, 0.5f, 0.08f);
				pulse(app, kRight, 0.5f, 0.08f);
			}
			if (o.notch && o.orbHand >= 0)
				pulse(app, o.orbHand, 0.35f, 0.03f);
		}
	}
	if (combat) {
		if (aDown && !app.attackDown) {
			typeKey(app, (unsigned)RETROK_F1 + (unsigned)app.selectedChar, 0, now);
			app.tipGestures |= 1u << lolvr::kTipAttack;
			pulse(app, kRight, 0.35f, 0.03f);
		}
		const int menu = app.level.magicMenu;
		if (menu != app.spellMenuChar) {
			// Le menu vient de s'ouvrir (ou de se fermer) : le dernier niveau lancé par ce personnage en
			// surbrillance (1.10 ; avant, toujours le 1), au plus celui qu'il peut lancer maintenant
			app.spellMenuChar = menu;
			app.spellLevel = menu >= 0 && menu < 4 ? std::max(0, std::min(app.spellLast[menu], (int)app.level.magicLevels - 1)) : 0;
		}
		if (gestures ? magicTap : bDown && !app.magicDown) {
			if (menu >= 0 && menu < app.characters) {
				// 2e appui : lancer le niveau en surbrillance
				app.tipGestures |= 1u << lolvr::kTipSpell;
				app.spellLast[menu & 3] = app.spellLevel;
				app.magicCastAt = now;
				app.synthU = ((float)portraitX(app.characters, menu) + 44.0f + 11.0f) / 320.0f;
				app.synthV = (144.0f + 8.0f * (float)app.spellLevel + 4.0f) / 200.0f;
			} else {
				// 1er appui : ouvrir le menu des niveaux du sort choisi
				app.synthU = ((float)portraitX(app.characters, app.selectedChar) + 44.0f + 11.0f) / 320.0f;
				app.synthV = (160.0f + 8.5f) / 200.0f;
			}
			app.synthClickUntil = now + 0.16;
			pulse(app, kRight, 0.25f, 0.03f);
		}
		// (1.10) Le bouton du clic droit, menu des niveaux ouvert : le refermer sans rien lancer (avant, le
		// niveau suivant, comme X). N'importe quelle touche le referme ; Espace ne fait rien d'autre.
		const bool lv = fnDown[lolvr::kFnRightClick] || fnDown[lolvr::kFnStore];
		if (lv && !app.r3Down && menu >= 0) {
			typeKey(app, RETROK_SPACE, 0, now);
			pulse(app, kRight, 0.20f, 0.02f);
		}
		app.r3Down = lv;
		// Changer de personnage : poignée gauche, celui d'avant (vers le haut) ; poignée droite, le
		// suivant (vers le bas) ; ou un bouton qui le fait dans le profil. Le joystick droit vers le
		// haut ou le bas ne le fait plus (il partait en plein combat).
		const bool gripsChar = app.ui.buttonMap()[lolvr::kSlotGrip] == lolvr::kFnNextChar;
		const bool prev = gripsChar && gripPressed[kLeft], next = (gripsChar && gripPressed[kRight]) || fnPressed[lolvr::kFnNextChar];
		if (prev != next) {
			app.tipGestures |= 1u << lolvr::kTipGrips;
			app.selectedChar = (app.selectedChar + (next ? 1 : app.characters - 1)) % app.characters;
			pulse(app, prev ? kLeft : kRight, 0.30f, 0.02f);
		}
		app.charFlick = false;
	} else {
		app.charFlick = false;
	}
	app.attackDown = aDown;
	app.magicDown = bDown;
	setKey(app.kEnter, (aDown && !combat) || fnDown[lolvr::kFnEnter], RETROK_RETURN);
	setKey(app.kEsc, (bDown && !combat) || fnDown[lolvr::kFnEscape], RETROK_ESCAPE);
	// La carte (bouton « Carte » ou « Fenêtre de l'atlas ») : la fenêtre de l'atlas, pas la page plein écran.
	// (1.8.1 : carte classique, c'est la carte du jeu qui s'ouvre ou se ferme ; avant, le bouton ne faisait rien)
	const bool mapAsked = !app.atlasBarred && (viewMap || fnPressed[lolvr::kFnMap] || fnPressed[lolvr::kFnAtlas]);
	if (mapAsked && app.mapClassic) {
		if (app.automapOpen)
			typeKey(app, RETROK_ESCAPE, 0, now);
		else if (app.inDungeon && app.atlasMap.available && !app.level.sceneBusy)
			typeKey(app, RETROK_m, 0, now);
	} else if (mapAsked) {
		if (app.atlasMap.available)
			app.atlasOn = !app.atlasOn;
		else
			app.atlasOn = false;
	if (!app.atlasOn && app.atlasLive)
			typeKey(app, RETROK_ESCAPE, 0, now);
	}
	setKey(app.kMap, false, RETROK_m);
	// X (« Classique ») : le sort suivant, en tout temps ; menu des niveaux ouvert, le niveau suivant
	// (B lance celui en surbrillance).
	if (gestures ? nextTap : fnPressed[lolvr::kFnNextSpell]) {
		if (app.inDungeon && app.characters > 0 && app.level.magicMenu >= 0) {
			const int n = app.level.magicLevels > 0 ? app.level.magicLevels : 1;
			app.spellLevel = (app.spellLevel + 1) % n;
		} else {
			CoreHost::get().nextSpell();
		}
		pulse(app, kLeft, 0.25f, 0.02f);
	}
	// (1.30) Ranger : l'objet en main, dans le sac ; les mains vides, celui qu'on vise au sol y va d'un coup.
	if (fnPressed[lolvr::kFnStore] && !(app.inDungeon && app.characters > 0 && app.level.magicMenu >= 0) && !app.gameMenuOpen && !app.automapOpen) {
		const int h = app.ui.buttonMap()[lolvr::kSlotY] == lolvr::kFnStore || app.ui.buttonMap()[lolvr::kSlotX] == lolvr::kFnStore ? kLeft : kRight;
		if (app.level.itemInHand) {
			storeItem(app, h);
		} else if (app.inDungeon && !app.level.sceneBusy && ui.pointerValid && ui.buttonsToGame && !ui.dragging) {
			const bool flat = !app.dungeonVisible && ui.gu * 320.0f >= 112.0f && ui.gu * 320.0f < 288.0f && ui.gv * 200.0f < 120.0f;
			if (app.dungeonVisible && !app.aimOnUi && app.pickItem > 0) {
				CoreHost::get().pickupItem(app.pickItem);
				storeItem(app, h);
			} else if (flat) {
				CoreHost::get().pickAtPointer();
				CoreHost::get().storeHandItem(app.quickSlots);
				pulse(app, h, 0.25f, 0.02f);
			}
		}
	}
	if (fnPressed[lolvr::kFnKeyboard]) {
		app.keyboardOpen = !app.keyboardOpen;
		app.keyboardAuto = false;
	}
	// (1.10) Le bouton menu : court, le menu du jeu, comme l'engrenage ; tenu 2 s, celui de ScummVM, en secours
	// (une scène bloquée). Avant, toujours celui de ScummVM.
	if (!menuButton || (app.helpSwallow & lolvr::kHeldMenu)) {
#if LOLVR_ESSAI
		// (application d'essai) Tenu entre une demi-seconde et deux : la fiche « Mon test ». Court, la fiche ouverte : il la ferme.
		if (app.menuHeldSince >= 0.0 && !menuButton && (now - app.menuHeldSince >= 0.5 || app.ui.testOpen())) {
			if (app.ui.testOpen())
				app.ui.closeMenu();
			else
				testOpen(app, now);
			app.menuHeldSince = -1.0;
		}
#endif
		if (app.menuHeldSince >= 0.0 && !menuButton)
			gameMenuButton(app, now);
		app.menuHeldSince = -1.0;
		app.menuServed = false;
	} else if (!app.menuServed) {
		if (app.menuHeldSince < 0.0)
			app.menuHeldSince = now;
#if LOLVR_ESSAI
		if (now - app.menuHeldSince >= 0.5 && now - dt - app.menuHeldSince < 0.5 && !app.ui.testOpen())
			pulse(app, kLeft, 0.4f, 0.04f); // (on peut relâcher : la fiche)
#endif
		if (now - app.menuHeldSince > 2.0) {
			app.menuHeldSince = -1.0;
			app.menuServed = true;
			app.scummMenuUntil = now + 0.15;
			pulse(app, kLeft, 0.6f, 0.08f);
		}
	}
	CoreHost::get().setSpecialButtons(false, now < app.scummMenuUntil);
	releaseTypedKeys(app, now, false);
}

void releaseAllKeys(App &app) {
	Button *all[] = {&app.kUp, &app.kDown, &app.kSlideL, &app.kSlideR, &app.kTurnL, &app.kTurnR,
	                 &app.kEsc, &app.kMap, &app.kEnter};
	const unsigned keys[] = {RETROK_UP, RETROK_DOWN, RETROK_LEFT, RETROK_RIGHT, RETROK_HOME, RETROK_PAGEUP,
	                         RETROK_ESCAPE, RETROK_m, RETROK_RETURN};
	for (int i = 0; i < 9; i++)
		setKey(*all[i], false, keys[i]);
	CoreHost::get().setSpecialButtons(false, false);
	app.triggerDown[0] = app.triggerDown[1] = false;
	app.squeezeDown[0] = app.squeezeDown[1] = false;
	app.triggerValue[0] = app.triggerValue[1] = 0.0f;
	app.squeezeValue[0] = app.squeezeValue[1] = 0.0f;
	app.zoomDown = false;
	app.recenterDown = false;
	app.keyboardButtonDown = false;
	releaseTypedKeys(app, 0.0, true);
	CoreHost::get().setMouseButtons(false, false);
}

} // namespace lolvrapp

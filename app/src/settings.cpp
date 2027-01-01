// lol-vr-3d — settings.cpp (voir app.h)
#include "app.h"
#include "atomic_file.h"

namespace lolvrapp {

// Fichier de réglages : une ligne par réglage, « nom valeurs… ». Les lignes inconnues sont ignorées.
void loadSettings(App &app, int &environment) {
	FILE *f = fopen(app.settingsPath.c_str(), "r");
	if (!f)
		return;
	char line[256];
	int screenIndex = 0, aimIndex = 0, loadedPanels = 0, cineLoaded = 0;
	bool hudGone = false; // (l'interface enregistrée n'existe plus)
	bool colSized = false, sticks = false;
	std::string activeProfile;
	// La disposition (écran, fenêtres) n'est reprise que si elle a été enregistrée avec la disposition
	// d'origine actuelle (« disposition 2 » : écran plus petit et plus proche, pour le donjon en 3D).
	bool layoutCurrent = false, panelsCurrent = false, colGrouped = true;
	while (fgets(line, sizeof(line), f)) {
		if (!strncmp(line, "disposition 2", 13))
			layoutCurrent = true;
		// (« fenetres 4 » : le grand bloc sorts / personnages + inventaire / colonne ; avant, les
		// fenêtres d'alors ne sont pas reprises)
		if (!strncmp(line, "fenetres 4", 10))
			panelsCurrent = true;
	}
	rewind(f);
	while (fgets(line, sizeof(line), f)) {
		char name[32] = {0};
		int used = 0;
		if (sscanf(line, " %31s %n", name, &used) < 1)
			continue;
		const char *rest = line + used;
		int iv = 0;
		if (!strcmp(name, "decor")) {
			if (sscanf(rest, "%d", &iv) == 1 && iv >= 0 && iv < kEnvCount)
				environment = iv;
		} else if (!layoutCurrent && (!strcmp(name, "ecran") || !strcmp(name, "visee") || !strcmp(name, "panneau"))) {
			continue;
		} else if (!strcmp(name, "taille_menu")) {
			int e = -1;
			float w = 0;
			if (sscanf(rest, "%d %f", &e, &w) == 2 && e >= 0 && e < kEnvCount && w >= kLimits[e].wMin && w <= kLimits[e].wMax)
				app.menuWidths[e] = w;
		} else if (!strcmp(name, "ecran")) {
			float w = 0, d = 0;
			if (screenIndex < kEnvCount && sscanf(rest, "%f %f", &w, &d) == 2) {
				if (w >= kLimits[screenIndex].wMin && w <= kLimits[screenIndex].wMax)
					app.widths[screenIndex] = w;
				if (d >= kLimits[screenIndex].dMin && d <= kLimits[screenIndex].dMax)
					app.distances[screenIndex] = d;
			}
			screenIndex++;
		} else if (!strcmp(name, "feu")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.fireOn = false; // (plus de bouton pour le feu : il reste éteint)
		} else if (!strcmp(name, "langue")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.language = iv == 1 ? lolvr::kLangFrench : iv == 2 ? lolvr::kLangGerman : lolvr::kLangEnglish;
		} else if (!strcmp(name, "donjon3d")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.dungeonMode = iv == 0 ? 0 : 1; // l'ancien « écran toujours » (2) n'existe plus
		} else if (!strcmp(name, "livresorts")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.ui.setSpellsCollapsed(iv != 0);
		} else if (!strcmp(name, "profil")) {
			// profil a b x y poignée L3 R3 nom : un profil de manettes du joueur
			int v[lolvr::kSlotCount] = {0};
			int used2 = 0;
			if (sscanf(rest, "%d %d %d %d %d %d %d %n", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &used2) == 7) {
				std::string nm(rest + used2);
				while (!nm.empty() && (nm.back() == '\n' || nm.back() == '\r' || nm.back() == ' '))
					nm.pop_back();
				uint8_t fns[lolvr::kSlotCount];
				for (int i = 0; i < lolvr::kSlotCount; i++)
					fns[i] = (uint8_t)(v[i] >= 0 && v[i] < lolvr::kFnCount ? v[i] : 0);
				app.ui.addProfile(nm, fns);
			}
		} else if (!strcmp(name, "profilactif")) {
			activeProfile = rest;
			while (!activeProfile.empty() && (activeProfile.back() == '\n' || activeProfile.back() == '\r' || activeProfile.back() == ' '))
				activeProfile.pop_back();
		} else if (!strcmp(name, "atlas") || !strcmp(name, "atlasreplie")) {
			// (anciens réglages : la fenêtre de l'atlas s'ouvre désormais avec son icône)
		} else if (!strcmp(name, "rappelvue")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.viewNotices = iv & 3;
		} else if (!strcmp(name, "choixvue")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.viewChosen = iv != 0;
		} else if (!strcmp(name, "engrenage")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.gearKnown = iv != 0;
		} else if (!strcmp(name, "astuces_montrees")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.comfort.tips = iv != 0;
		} else if (!strcmp(name, "astuces")) { // (1.9) les astuces déjà vues, un bit par TipId
			if (sscanf(rest, "%d", &iv) == 1 && iv >= 0)
				app.tips.setSeenMask((uint32_t)iv);
		} else if (!strcmp(name, "colonne_collee")) {
			if (sscanf(rest, "%d", &iv) == 1 && panelsCurrent)
				colGrouped = iv != 0;
		} else if (!strcmp(name, "inventaire_colle")) {
			if (sscanf(rest, "%d", &iv) == 1 && panelsCurrent)
				app.ui.setInventoryGrouped(iv != 0);
		} else if (!strcmp(name, "cinema")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.cinemaSize = iv >= 0 && iv <= 3 ? iv : 0;
		} else if (!strcmp(name, "cinema_avant")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.cinemaIntro = iv != 0;
		} else if (!strcmp(name, "cinema_ecran")) {
			float z = 1.0f, r = 1.5f, l = 0.0f;
			if (sscanf(rest, "%f %f %f", &z, &r, &l) == 3) {
				app.cinemaZoom = clampf(z, 0.4f, 2.5f);
				// (1.13 : 1,5 m était la distance d'origine, trop proche : qui ne l'avait pas changée a la nouvelle)
				app.cinemaR = fabsf(r - 1.5f) < 0.0005f || fabsf(r - 2.5f) < 0.0005f ? cinemaPresetR(app.cinemaSize) : clampf(r, 0.6f, 4.0f);
				app.cinemaLift = clampf(l, -1.5f, 1.5f);
			}
		} else if (!strcmp(name, "cinema_cote")) { // (1.21 ; « cinema_place », avant, gardait aussi une hauteur mal calculée : oubliée)
			float yo = 0.0f;
			if (sscanf(rest, "%f", &yo) == 1)
				app.cinemaYawOff = wrapAngle(yo);
		} else if (!strcmp(name, "interface")) {
			if (sscanf(rest, "%d", &iv) == 1) {
				// (1.28) En immersif, la colonne ou le grand bloc (0). Une place enregistrée pour une autre interface ne sert plus.
				app.hudMode = iv == 0 ? 0 : 4;
				hudGone = iv != 0 && iv != 4;
			}
		} else if (!strcmp(name, "boite_texte")) { // (1.27.1) où le joueur a mis la boîte de texte, et sa taille
			lolvr::UiPlacement t;
			if (sscanf(rest, "%f %f %f %f", &t.a, &t.b, &t.c, &t.scale) == 4 && fabsf(t.a) <= 3.2f && fabsf(t.b) <= 1.31f && t.c >= 0.5f && t.c <= 5.0f && t.scale >= 0.0017f && t.scale <= 0.013f)
				app.textPl = {t.a, t.b, t.c, t.scale};
		} else if (!strcmp(name, "boite_scene2")) { // (1.32) … et pendant les scènes, par rapport à leur image
			lolvr::UiPlacement t;
			if (sscanf(rest, "%f %f %f %f", &t.a, &t.b, &t.c, &t.scale) == 4 && fabsf(t.a) <= 3.2f && fabsf(t.b) <= 1.31f && t.c >= 0.5f && t.c <= 6.0f && t.scale >= 0.0017f && t.scale <= 0.030f) {
				app.sceneTextPl = {t.a, t.b, t.c, t.scale};
				app.sceneTextMoved = true;
			}
		} else if (!strcmp(name, "livre_haut")) { // (1.32) le livre de sorts collé au-dessus
			if (sscanf(rest, "%d", &iv) == 1)
				app.ui.setBookTop(iv != 0);
		} else if (!strcmp(name, "colonne_taille")) { // (1.27.3) la colonne a déjà pris sa nouvelle taille
			colSized = true;
		} else if (!strcmp(name, "colonne_decollee")) { // (1.26) le sac, le livre ; comment le sac se rouvre
			int bk = 0, last = 1, right = 0; // (1.28 : et le côté du sac)
			if (sscanf(rest, "%d %d %d %d", &iv, &bk, &last, &right) >= 3) {
				app.ui.setColumnOff(iv != 0, bk != 0, last);
				app.ui.setBagRight(right != 0);
			}
		} else if (!strcmp(name, "colles")) { // (1.37) les fenêtres se collent aux bords de l'écran
			sticks = true;
		} else if (!strcmp(name, "colle")) {
			char key[32] = "";
			int side = 0;
			float off = 0, scale = 0;
			if (sscanf(rest, "%31s %d %f %f", key, &side, &off, &scale) == 4 && fabsf(off) < 3.0f && scale > 0.0f && scale < 0.1f)
				for (int i = 0; i < lolvr::kUiPanelCount; i++)
					if (!strcmp(key, lolvr::Ui::panelKey(i)))
						app.ui.setStick(i, side, off, scale);
		} else if (!strcmp(name, "fiche_cote")) { // (1.37.1)
			if (sscanf(rest, "%d", &iv) == 1)
				app.ui.setSheetSide(iv);
		} else if (!strcmp(name, "fiche_decollee")) { // (1.35)
			lolvr::UiPlacement p;
			if (sscanf(rest, "%d %f %f %f %f", &iv, &p.a, &p.b, &p.c, &p.scale) == 5 && p.scale >= 0.0004f && p.scale <= 0.02f && fabsf(p.a) <= 3.2f && fabsf(p.b) <= 1.4f && p.c >= 0.2f && p.c <= 6.0f)
				app.ui.setSheetOff(iv != 0, p);
		} else if (!strcmp(name, "carte_classique")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.mapClassic = iv != 0;
		} else if (!strcmp(name, "gaucher")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.leftHanded = iv != 0;
		} else if (!strcmp(name, "menus_poignet_echelle")) {
			float v = 0.0f;
			if (sscanf(rest, "%f", &v) == 1 && v > 0.0f)
				app.ui.setWristMenuScale(v);
		} else if (!strcmp(name, "poignet_menus_reglage") || !strcmp(name, "poignet_carte_reglage")) { // (1.5)
			lolvr::WristAdjust a;
			if (sscanf(rest, "%f %f %f", &a.x, &a.z, &a.yawDeg) == 3)
				app.ui.setWristAdjust(name[8] == 'm' ? 0 : 1, a);
		} else if (!strcmp(name, "poignet_menus_hauteur") || !strcmp(name, "poignet_carte_hauteur")) { // (1.2)
			float v = 0.0f;
			if (sscanf(rest, "%f", &v) == 1)
			{
				if (name[8] == 'm')
					app.ui.setWristMenuLift(v);
				else
					app.ui.setWristMapLift(v);
			}
		} else if (!strcmp(name, "menu_jeu_poignet_largeur")) { // (1.2 : nouveau nom, la largeur d'avant (0,35) oubliée)
			float v = 0.0f;
			if (sscanf(rest, "%f", &v) == 1 && v >= 0.12f && v <= 1.0f)
				app.wristGameMenuW = v;
		} else if (!strcmp(name, "carte_poignet_largeur")) {
			float w = 0.0f;
			if (sscanf(rest, "%f", &w) == 1 && w > 0.0f)
				app.ui.setWristMapWidth(w);
		} else if (!strcmp(name, "carte_poignet")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.mapWrist = iv >= 1 && iv <= 2 ? 1 : 0; // (0.96 : 2, l'ancien poignet droit, devient le poignet)
		} else if (!strcmp(name, "gestes")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.comfort.gestures = 0; // (1.22 : l'option est retirée ; on y reviendra après la première version annoncée)
		} else if (!strcmp(name, "confort")) {
			int v = 0, st = 0, h = 2, b = 0, pp = 1, sp = 0, rl = 0;
			if (sscanf(rest, "%d %d %d %d %d %d %d", &v, &st, &h, &b, &pp, &sp, &rl) >= 5) {
				app.comfort.spatialAudio = sp != 0;
				app.comfort.spriteRelief = rl != 0;
				app.comfort.vignette = v >= 0 && v <= 2 ? v : 0;
				app.comfort.step = st >= 0 && st <= 2 ? st : 0;
				app.comfort.haptics = h >= 0 && h <= 3 ? h : 2;
				app.comfort.brightness = b >= 0 && b < lolvr::kBrightnessSteps ? b : 0;
				app.comfort.presencePause = pp != 0;
			}
		} else if (!strcmp(name, "piece_sombre")) { // (1.38)
			if (sscanf(rest, "%d", &iv) == 1)
				app.comfort.roomDim = iv >= 0 && iv <= lolvr::kRoomDimMax ? iv : 0;
		} else if (!strcmp(name, "panneaux")) {
			if (sscanf(rest, "%d", &iv) == 1)
				app.detached = iv != 0;
		} else if (!strcmp(name, "panneaux_colonne")) { // (1.35)
			if (sscanf(rest, "%d", &iv) == 1)
				app.classicColumn = iv != 0;
		} else if (!strcmp(name, "visee")) {
			float yaw = 0, pitch = 0;
			if (aimIndex < kEnvCount && sscanf(rest, "%d %f %f", &iv, &yaw, &pitch) == 3 && iv != 0 && fabsf(yaw) <= 3.2f && fabsf(pitch) <= 1.4f) {
				app.aimYaw[aimIndex] = yaw;
				app.aimPitch[aimIndex] = pitch;
				app.aimSaved[aimIndex] = true;
			}
			aimIndex++;
		} else if (!strcmp(name, "panneau")) {
			// panneau <nom> lacet tangage distance échelle (par rapport à la place du joueur)
			char key[32] = "";
			float a = 0, b = 0, c = 0, scale = 0;
			bool ok = sscanf(rest, "%31s %f %f %f %f", key, &a, &b, &c, &scale) == 5;
			if (ok && panelsCurrent && scale >= 0.0004f && scale <= 0.02f && fabsf(a) <= 3.2f && fabsf(b) <= 1.4f && c >= 0.2f && c <= 6.0f)
				for (int i = 0; i < lolvr::kUiPanelCount; i++)
					if (!strcmp(key, lolvr::Ui::panelKey(i))) {
						app.ui.placement[i] = {a, b, c, scale};
						loadedPanels |= 1 << i;
					}
		} else if (!strcmp(name, "panneau_cinema")) {
			// (la disposition des fenêtres pendant les scènes, réglée à la main)
			char key[32] = "";
			float a = 0, b = 0, c = 0, scale = 0;
			bool ok = sscanf(rest, "%31s %f %f %f %f", key, &a, &b, &c, &scale) == 5;
			if (ok && scale >= 0.0004f && scale <= 0.02f && fabsf(a) <= 3.2f && fabsf(b) <= 1.4f && c >= 0.2f && c <= 6.0f)
				for (int i = 0; i < lolvr::kUiPanelCount; i++)
					if (!strcmp(key, lolvr::Ui::panelKey(i))) {
						app.ui.cinePlacement[i] = {a, b, c, scale};
						cineLoaded |= 1 << i;
					}
		}
	}
	fclose(f);
	app.ui.cineCustom = (cineLoaded & ((1 << lolvr::kPanelKeyboard) - 1)) == ((1 << lolvr::kPanelKeyboard) - 1);
	app.ui.selectProfile(activeProfile);
	// La disposition n'est reprise que si elle est complète (sinon : disposition d'origine).
	// (l'atlas, venu plus tard, se place à côté des personnages s'il manque)
	const int needed = (1 << lolvr::kUiPanelCount) - 1 - (1 << lolvr::kPanelHelp) - (1 << lolvr::kPanelAtlas) - (1 << lolvr::kPanelColumn);
	if (!(loadedPanels & (1 << lolvr::kPanelHelp)))
		app.ui.placement[lolvr::kPanelHelp] = lolvr::Ui::defaultHelpPlacement(0.0f);
	app.layoutLoaded = (loadedPanels & needed) == needed;
	if (app.layoutLoaded) {
		// (1.26) L'interface d'abord, la disposition ensuite : les places lues sont les siennes. Avant, la colonne et la
		// barre classique revenaient à leur place d'origine à chaque démarrage.
		if (app.dungeonMode && !hudGone) {
			app.ui.setDungeonOption(app.dungeonMode);
			app.ui.setHudMode(app.hudMode);
		} else if (!app.dungeonMode) { // (1.35 : et celles des vues classiques, sans les prendre pour celles de l'immersif)
			app.ui.setDungeonOption(0);
			app.ui.setHudMode(app.hudMode);
			app.ui.setClassicColumn(app.detached && app.classicColumn);
			if (!sticks) // (1.37 : des réglages d'avant : les personnages contre l'écran, une fois)
				app.ui.replaceParty();
		}
		// (1.27.3) Une fois : la colonne un peu plus petite, sa taille choisie comprise ; le sac, lui, est plus grand.
		if (app.dungeonMode && !hudGone && !colSized && app.hudMode == 4)
			app.ui.placement[lolvr::kPanelParty].scale *= 0.0026f / 0.0030f;
		app.ui.setHasLayout(true);
		app.ui.setColumnGrouped(colGrouped || !(loadedPanels & (1 << lolvr::kPanelColumn)));
	}
}

// Le texte du fichier des réglages, tels qu'ils sont (vide si la mémoire manque).
static std::string settingsText(App &app) {
	// (1.8.1) Écrits en mémoire, puis d'un coup sur le disque, dans un fil à part (atomic_file.h) : une
	// coupure pendant l'écriture ne vide plus le fichier (profils de boutons, place des fenêtres)
	char *text = nullptr;
	size_t size = 0;
	FILE *f = open_memstream(&text, &size);
	if (!f)
		return std::string();
	fprintf(f, "disposition 2\n");
	fprintf(f, "fenetres 4\n");
	fprintf(f, "decor %d\n", app.dungeonMode ? app.classicEnv : app.environment);
	for (int i = 0; i < kEnvCount; i++)
		fprintf(f, "ecran %.3f %.3f\n", app.widths[i], app.distances[i]);
	for (int i = 0; i < kEnvCount; i++)
		if (app.menuWidths[i] > 0.0f)
			fprintf(f, "taille_menu %d %.3f\n", i, app.menuWidths[i]);
	fprintf(f, "feu %d\n", app.fireOn ? 1 : 0);
	fprintf(f, "panneaux %d\n", app.detached ? 1 : 0);
	fprintf(f, "panneaux_colonne %d\n", app.classicColumn ? 1 : 0);
	fprintf(f, "interface %d\n", app.hudMode);
	fprintf(f, "boite_texte %.4f %.4f %.4f %.5f\n", app.textPl.a, app.textPl.b, app.textPl.c, app.textPl.scale);
	if (app.sceneTextMoved)
		fprintf(f, "boite_scene2 %.4f %.4f %.4f %.5f\n", app.sceneTextPl.a, app.sceneTextPl.b, app.sceneTextPl.c, app.sceneTextPl.scale);
	fprintf(f, "livre_haut %d\n", app.ui.bookTop() ? 1 : 0);
	{
		bool bag = false, book = false;
		int last = 1;
		app.ui.columnOff(bag, book, last);
		fprintf(f, "colonne_decollee %d %d %d %d\n", bag ? 1 : 0, book ? 1 : 0, last, app.ui.bagRight() ? 1 : 0);
	}
	fprintf(f, "colonne_taille 2\n");
	fprintf(f, "colles 1\n");
	fprintf(f, "fiche_cote %d\n", app.ui.sheetSide());
	for (int i = 0; i < lolvr::kUiPanelCount; i++) {
		float off, scale;
		if (const int side = app.ui.stickSide(i, off, scale))
			fprintf(f, "colle %s %d %.4f %.6f\n", lolvr::Ui::panelKey(i), side, off, scale);
	}
	{
		lolvr::UiPlacement p;
		if (app.ui.sheetOff(p))
			fprintf(f, "fiche_decollee 1 %.4f %.4f %.4f %.5f\n", p.a, p.b, p.c, p.scale);
	}
	fprintf(f, "carte_classique %d\n", app.mapClassic ? 1 : 0);
	fprintf(f, "carte_poignet %d\n", app.mapWrist);
	fprintf(f, "carte_poignet_largeur %.3f\n", app.ui.wristMapWidth());
	fprintf(f, "gaucher %d\n", app.leftHanded ? 1 : 0);
	fprintf(f, "menus_poignet_echelle %.5f\n", app.ui.wristMenuScale());
	fprintf(f, "menu_jeu_poignet_largeur %.3f\n", app.wristGameMenuW);
	fprintf(f, "poignet_menus_hauteur %.3f\n", app.ui.wristMenuLift());
	fprintf(f, "poignet_carte_hauteur %.3f\n", app.ui.wristMapLift());
	for (int k = 0; k < 2; k++) {
		const lolvr::WristAdjust a = app.ui.wristAdjust(k);
		fprintf(f, "%s %.3f %.3f %.1f\n", k ? "poignet_carte_reglage" : "poignet_menus_reglage", a.x, a.z, a.yawDeg);
	}
	fprintf(f, "confort %d %d %d %d %d %d %d\n", app.comfort.vignette, app.comfort.step, app.comfort.haptics, app.comfort.brightness, app.comfort.presencePause ? 1 : 0,
	        app.comfort.spatialAudio ? 1 : 0, app.comfort.spriteRelief ? 1 : 0);
	fprintf(f, "gestes %d\n", app.comfort.gestures);
	fprintf(f, "piece_sombre %d\n", app.comfort.roomDim);
	fprintf(f, "cinema %d\n", app.cinemaSize);
	fprintf(f, "cinema_avant %d\n", app.cinemaIntro ? 1 : 0);
	fprintf(f, "cinema_ecran %.3f %.3f %.3f\n", app.cinemaZoom, app.cinemaR, app.cinemaLift);
	fprintf(f, "cinema_cote %.4f\n", app.cinemaYawOff);
	fprintf(f, "inventaire_colle %d\n", app.ui.inventoryGrouped() ? 1 : 0);
	fprintf(f, "colonne_collee %d\n", app.ui.columnGrouped() ? 1 : 0);
	fprintf(f, "langue %d\n", app.language);
	fprintf(f, "engrenage %d\n", app.gearKnown ? 1 : 0);
	fprintf(f, "astuces %u\n", app.tips.seenMask());
	fprintf(f, "astuces_montrees %d\n", app.comfort.tips ? 1 : 0);
	fprintf(f, "donjon3d %d\n", app.dungeonMode);
	fprintf(f, "choixvue %d\n", app.viewChosen ? 1 : 0);
	fprintf(f, "rappelvue %d\n", app.viewNotices);
	fprintf(f, "livresorts %d\n", app.ui.spellsCollapsed() ? 1 : 0);
	fputs(app.ui.profilesText().c_str(), f);
	for (int i = 0; i < kEnvCount; i++)
		fprintf(f, "visee %d %.4f %.4f\n", app.aimSaved[i] ? 1 : 0, app.aimYaw[i], app.aimPitch[i]);
	if (app.ui.hasLayout())
		for (int i = 0; i < lolvr::kUiPanelCount; i++) {
			const lolvr::UiPlacement &pl = app.ui.placement[i];
			fprintf(f, "panneau %s %.4f %.4f %.4f %.5f\n", lolvr::Ui::panelKey(i), pl.a, pl.b, pl.c, pl.scale);
		}
	if (app.ui.hasLayout() && app.ui.cineCustom)
		for (int i = 0; i < lolvr::kUiPanelCount; i++) {
			const lolvr::UiPlacement &pl = app.ui.cinePlacement[i];
			fprintf(f, "panneau_cinema %s %.4f %.4f %.4f %.5f\n", lolvr::Ui::panelKey(i), pl.a, pl.b, pl.c, pl.scale);
		}
	std::string out;
	if (fclose(f) == 0 && size > 0)
		out.assign(text, size);
	free(text);
	return out;
}

void saveSettings(App &app) {
	app.settingsDirty = false;
	const std::string text = settingsText(app);
	if (!text.empty())
		lolvr::atomicWriteLater(app.settingsPath, text);
}

// (1.10.2) Les réglages d'origine, retenus avant de lire ceux du joueur (voir resetSettings).
void rememberDefaultSettings(App &app) { app.defaultSettings = settingsText(app); }

// (1.10.2) Comme après une installation : les réglages d'origine, le choix de la vue et les astuces au début.
// La langue, la main et les profils de boutons du joueur restent.
void resetSettings(App &app) {
	const int language = app.language;
	const bool left = app.leftHanded;
	int environment = lolvr::kEnvLibrary;
	for (int i = 0; i < kEnvCount; i++) {
		app.menuWidths[i] = 0.0f;
		app.aimSaved[i] = false;
	}
	app.cinemaHeld = false;
	const std::string path = app.settingsPath, tmp = app.settingsPath + ".origine";
	if (FILE *f = fopen(tmp.c_str(), "w")) {
		fwrite(app.defaultSettings.data(), 1, app.defaultSettings.size(), f);
		fclose(f);
		app.settingsPath = tmp;
		loadSettings(app, environment);
		app.settingsPath = path;
		remove(tmp.c_str());
	}
	app.language = language;
	app.leftHanded = left;
	app.classicEnv = environment;
	app.ui.setHasLayout(false);
	app.layoutLoaded = false;
	app.tips.reset();
	app.gearKnown = false;
	app.gearNudgeAt = 0;
	app.viewChosen = false;
	app.chooserOpen = true;
	app.chooserPlaced = false;
	app.environmentReset = true;
	app.helpOpen = false;
	app.screenPlaced = false; // (l'écran et les fenêtres à leur place d'origine)
	app.settingsDirty = true;
}

} // namespace lolvrapp

// lol-vr-3d — devreport.cpp (voir app.h)
#include "app.h"
#include "crashlog.h"

namespace lolvrapp {

// Mode développeur : un rapport de bug (devtools.h).
//
// (1.9.1) Le rapport montre le moment du bug, pas celui où l'on finit d'écrire la note : l'image, celle du
// jeu, la place du groupe et le journal sont pris quand on clique l'engrenage (avant que les menus couvrent
// la vue), et la sauvegarde quand la fenêtre du rapport s'ouvre. Avant, tout l'était à « Enregistrer », et une
// note longue poussait le bug hors du journal.
void devMark(App &app, double now) {
	if (!app.devMode)
		return;
	DevMoment &m = app.devMoment;
	m = DevMoment();
	m.ok = m.viewWanted = true;
	m.at = now;
	m.level = app.level.level;
	m.block = app.level.block;
	m.direction = app.level.direction & 3;
	m.journal = app.devJournal.text(now, 30.0);
	if (app.frame.width > 0 && app.frame.height > 0 && app.frame.rgba.size() >= (size_t)app.frame.width * app.frame.height * 4)
		m.game = lolvr::devPpm(app.frame.rgba.data(), app.frame.width, app.frame.height, 1, false);
}

static void askSave(App &app, double now) {
	app.devSaveAsked = true;
	app.devAskedAt = now;
	app.devAskedWall = time(nullptr);
	app.devSaveSerial = app.quickSaveSeen;
	if (app.gameStarted) {
		// (1.6) L'ancienne sauvegarde du rapport d'abord effacée : un fichier recopié d'une sauvegarde du
		// dossier (SideQuest, après une réinstallation) n'était peut-être pas remplacé par le jeu.
		if (DIR *dir = opendir(app.saveDir.c_str())) {
			while (dirent *e = readdir(dir)) {
				const size_t len = strlen(e->d_name);
				if (len > 4 && !strcmp(e->d_name + len - 4, ".998"))
					unlink((app.saveDir + "/" + e->d_name).c_str());
			}
			closedir(dir);
		}
		CoreHost::get().quickSave(998);
	}
}

// La fenêtre du rapport s'ouvre : le moment de l'engrenage, s'il vient d'être pris (sinon, maintenant).
void devReportOpened(App &app, double now) {
	if (!app.devMoment.ok || now - app.devMoment.at > kDevMomentFor)
		devMark(app, now);
	askSave(app, now);
}

void devStartReport(App &app, double now) {
	if (!app.devMoment.ok) // (un second rapport sans refermer la fenêtre)
		devMark(app, now);
	if (!app.devSaveAsked)
		askSave(app, now);
	app.devPending = true;
	app.devSubmitAt = now;
	app.devPendingItem = app.devItemSel;
	app.devPendingNote = app.devNote;
	app.devPendingName = app.devName;
	app.devStatus = "Enregistrement…";
}

void devFinishReport(App &app, double now) {
	makeDirs(app.devDir);
	// Le prochain numéro libre.
	int n = 1;
	char name[96];
	for (; n < 1000; n++) {
		if (!app.devPendingName.empty())
			snprintf(name, sizeof(name), "rapport_%03d_%s.zip", n, app.devPendingName.c_str());
		else
			snprintf(name, sizeof(name), "rapport_%03d.zip", n);
		struct stat st;
		if (stat((app.devDir + "/" + name).c_str(), &st) != 0)
			break;
	}
	std::string note;
	{
		char head[512];
		time_t t = time(nullptr);
		struct tm tmv;
		localtime_r(&t, &tmv);
		char when[64];
		strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", &tmv);
		snprintf(head, sizeof(head), "Lands of Lore VR 3D %s\nRapport : %s\nDate : %s\nNiveau %d, case %d (x %d, y %d), direction %d\n",
		         LOLVR_VERSION_NAME, name, when, app.devMoment.level, app.devMoment.block, app.devMoment.block & 31, app.devMoment.block >> 5, app.devMoment.direction);
		note = head;
		snprintf(head, sizeof(head), "Images et journal pris %.0f s avant l'enregistrement (à l'ouverture du menu)\n", app.devSubmitAt - app.devMoment.at);
		note += head;
	}
	if (!app.devPendingName.empty())
		note += "Nom : " + app.devPendingName + "\n";
	if (app.devPendingItem >= 0 && app.devPendingItem < (int)app.devItems.size()) {
		const lolvr::DevItem &it = app.devItems[(size_t)app.devPendingItem];
		note += "Point : " + it.id + " (" + it.region + " : " + it.point + ")\nAttendu : " + it.expect + "\n";
	} else {
		note += "Point : autre\n";
	}
	note += "\nNote :\n" + app.devPendingNote + "\n";
	lolvr::ZipWriter zip;
	// La sauvegarde : le fichier *.998 du dossier des sauvegardes, s'il vient d'être écrit.
	bool saved = false;
	if (app.quickSaveSeen != app.devSaveSerial) {
		if (DIR *dir = opendir(app.saveDir.c_str())) {
			while (dirent *e = readdir(dir)) {
				const size_t len = strlen(e->d_name);
				if (len > 4 && !strcmp(e->d_name + len - 4, ".998")) {
					// (1.6) Seulement si le jeu vient de l'écrire : en décembre 2026, cinq rapports faits à cinq
					// endroits joignaient la même vieille sauvegarde (le fichier n'avait pas été remplacé).
					struct stat st;
					const std::string path = app.saveDir + "/" + e->d_name;
					if (stat(path.c_str(), &st) != 0 || st.st_mtime + 2 < app.devAskedWall)
						continue;
					std::vector<uint8_t> data;
					if (lolvr::devReadFile(path, data)) {
						zip.add(e->d_name, data);
						saved = true;
					}
				}
			}
			closedir(dir);
		}
	}
	if (!saved)
		note += "\n(sauvegarde : le jeu n'a pas pu sauvegarder à ce moment, ou le fichier n'a pas été remplacé)\n";
	// (1.1) Le dernier plantage, s'il y en a eu un depuis le rapport d'avant : joint, puis mis de côté.
	{
		std::vector<uint8_t> crash;
		const std::string crashPath = app.devDir + "/plantage.txt";
		if (lolvr::devReadFile(crashPath, crash) && !crash.empty()) {
			zip.add("plantage.txt", crash);
			note += "\n(un plantage d'une session précédente est joint : plantage.txt)\n";
			rename(crashPath.c_str(), (app.devDir + "/plantage-envoye.txt").c_str());
		}
	}
	zip.add("note.txt", note);
	zip.add("journal.txt", app.devMoment.journal);
	if (!app.controllerNotes.empty()) // (1.27 : ce que le casque a donné de ses manettes : noms et tailles)
		zip.add("manettes.txt", app.controllerNotes);
	zip.add("liste.txt", lolvr::devChecksText(app.devItems));
	if (!app.devMoment.game.empty())
		zip.add("jeu.ppm", app.devMoment.game);
	if (!app.devMoment.view.empty())
		zip.add("vue.ppm", lolvr::devPpm(app.devMoment.view.data(), app.devMoment.viewW, app.devMoment.viewH, 2, true));
	const bool ok = zip.write(app.devDir + "/" + name);
	app.devStatus = ok ? std::string("Rapport enregistré : ") + name : std::string("Rapport impossible à écrire");
	if (ok) {
		app.devNote.clear();
		app.devName.clear();
		LOGI("rapport : %s", name);
	}
	app.devPending = false;
	app.devSaveAsked = false;
	app.devMoment = DevMoment();
}

// Chaque image : une ligne du journal (gardée seulement si quelque chose a changé), et la fin d'un
// rapport en cours (la sauvegarde confirmée, ou 3 s sans réponse).
void devFrame(App &app, double now) {
	if (!app.devMode)
		return;
	const auto &l = app.level;
	char line[512];
	snprintf(line, sizeof(line),
	         "niv %d case %d dir %d | scene %d%d%d texte %u rect %u anim %d | lum %d porte %d note %d atlas %d menu %d fiche %d seq %d | "
	         "cinema %.1f force %d lieu %d apercu %d sortie %d tenue %d lumiere %.1f | vue-lieu %d montre %d face %d entre %d clic %d",
	         l.level, l.block, l.direction & 3, l.sceneBusy, l.scenePicture, l.sceneCinema, (unsigned)l.textRect, (unsigned)l.sceneRect, l.animBusy,
	         (int)l.light, app.doorAnim, app.noteShown, app.automapOpen, app.gameMenuOpen, app.charSheet, app.cutscene,
	         app.cinema, app.forceCinema, app.atHold, app.previewOn, app.exitStep, app.doorHold, app.lightLevel,
	         // (1.6.1) l'entrée dans un lieu : le lieu que la vue du jeu montre, reconnu ou non, la fenêtre du
	         // lieu en face, le pas automatique attendu, un clic à rejouer
	         l.viewPlace, app.holdPlaceShown ? 1 : 0, app.facePlace ? 1 : 0, app.placeAutoEnter ? 1 : 0, app.placeClickPending ? 1 : 0);
	app.devJournal.add(now, line);
	{
		char ctx[600];
		snprintf(ctx, sizeof(ctx), "%s | %s", LOLVR_VERSION_NAME, line);
		lolvr::crashLogContext(ctx);
	}
	DevMoment &m = app.devMoment;
	if (m.ok && !app.devReportOpen && !app.devPending && now - m.at > kDevMomentFor)
		m = DevMoment(); // (le menu ouvert sans rapport : l'image rend sa place)
	if (app.devPending && m.viewWanted && now - app.devSubmitAt > 5.0)
		m.viewWanted = false; // (la vue n'a pas été dessinée : le rapport part sans elle)
	if (app.devPending && !m.viewWanted && (app.quickSaveSeen != app.devSaveSerial || now - app.devSubmitAt > 3.0 || !app.gameStarted))
		devFinishReport(app, now);
}

} // namespace lolvrapp

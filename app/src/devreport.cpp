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
	if (app.frame.width > 0 && app.frame.height > 0 && app.frame.rgba.size() >= (size_t)app.frame.width * app.frame.height * 4) {
		m.game = lolvr::devPpm(app.frame.rgba.data(), app.frame.width, app.frame.height, 1, false);
		m.gameW = app.frame.width;
		m.gameH = app.frame.height;
	}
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
	app.devPendingTicket = app.devTicket;
	app.devPendingNote = app.devNote;
	app.devPendingName = app.devName;
	app.devStatus = "Enregistrement…";
}

// (application d'essai) Une vibration du geste « bug », dans les deux mains (muette si le joueur a coupé les vibrations).
static void markPulse(App &app, double at, float seconds) {
	for (int h = 0; h < 2; h++)
		delayedPulse(app, at, h, 1.0f, seconds);
}

// Le paquet du geste : les images réduites et l'écriture dans un fil à part, pour ne pas faire sauter la vue. Écrit à
// côté puis renommé : un paquet coupé par la fermeture ne se confond pas avec un vrai. Écrit une première fois sans la voix,
// tout de suite (le casque enlevé ou l'application fermée n'y perdent que la voix), puis une seconde avec elle.
static void markWrite(App &app, lolvr::ZipWriter &&zip, std::string &&note, const std::string &path) {
	if (app.markWriter.joinable())
		app.markWriter.join();
	app.markState = 1;
	std::atomic<int> *state = &app.markState;
	app.markWriter = std::thread([state, path, zip = std::move(zip), note = std::move(note), mic = app.mic, m = std::move(app.devMoment)]() mutable {
		if (!m.game.empty()) {
			const uint8_t *game = m.game.data() + (m.game.size() - (size_t)m.gameW * m.gameH * 3);
			lolvr::devDrawScreen(m.view, m.viewW, m.viewH, m.eyes[0], m.screen, game, m.gameW, m.gameH);
			lolvr::devDrawScreen(m.viewRight, m.viewW, m.viewH, m.eyes[1], m.screen, game, m.gameW, m.gameH);
			zip.add("jeu.ppm", m.game);
		}
		if (!m.view.empty())
			zip.add("vue-gauche.ppm", lolvr::devPpm(m.view.data(), m.viewW, m.viewH, 2, true));
		if (!m.viewRight.empty())
			zip.add("vue-droite.ppm", lolvr::devPpm(m.viewRight.data(), m.viewW, m.viewH, 2, true));
		auto write = [&](const std::string &voice, const std::vector<uint8_t> *wav) {
			lolvr::ZipWriter all = zip;
			all.add("note.txt", note + voice);
			if (wav)
				all.add("voix.wav", *wav);
			const std::string part = path + ".en-cours";
			const bool ok = all.write(part) && rename(part.c_str(), path.c_str()) == 0;
			if (!ok)
				unlink(part.c_str());
			LOGI("paquet %s : %s", ok ? "écrit" : "RATÉ", path.c_str());
			return ok;
		};
		bool ok = write(mic ? "\nVoix : pas encore enregistrée (application fermée avant la fin ?)\n" : "", nullptr);
		if (mic) {
			bool stopping = false;
			double until = nowSeconds() + 30.0; // (un micro qui ne répond jamais ne retient ni les paquets suivants, ni la fermeture)
			while (mic->state < MicClip::kDone && nowSeconds() < until) {
				if (mic->stop && !stopping) {
					stopping = true;
					until = std::min(until, nowSeconds() + 3.0);
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(20));
			}
			char line[200];
			if (mic->state == MicClip::kDone) {
				int peak = 0;
				for (int16_t s : mic->samples)
					peak = std::max(peak, abs((int)s));
				snprintf(line, sizeof(line), "\nVoix : voix.wav, %.1f s, niveau le plus fort %d sur 32768%s%s\n", (double)mic->samples.size() / mic->rate, peak,
				         mic->error.empty() ? "" : ", coupée : ", mic->error.c_str());
				const std::vector<uint8_t> wav = lolvr::devWav(mic->samples, mic->rate);
				ok = write(line, &wav) || ok; // (raté : le premier, sans la voix, reste)
			} else {
				snprintf(line, sizeof(line), "\nVoix : pas enregistrée (%s)\n", mic->state == MicClip::kFailed ? mic->error.c_str() : "le micro n'a pas répondu");
				ok = write(line, nullptr) || ok;
			}
		}
		*state = ok ? 2 : 3;
	});
}

// À la fermeture : la voix s'arrête là, et le paquet s'écrit avec ce qu'elle a donné.
void markFlush(App &app) {
	if (app.mic)
		app.mic->stop = true;
	if (app.markWriter.joinable())
		app.markWriter.join();
}

static void startMark(App &app, double now, int ticket, const std::string &note);

void markUpdate(App &app, double now, bool both, bool quiet) {
	if (!app.devMode)
		return;
	const int state = app.markState;
	if (state >= 2) {
		if (app.markWriter.joinable())
			app.markWriter.join();
		app.markState = 0;
		if (state == 3) // (raté : trois longues)
			for (int k = 0; k < 3; k++)
				markPulse(app, now + 0.02 + 0.55 * k, 0.40f);
	}
	// Le coup dans les mains : le micro écoute, on peut parler. Deux longs : pris, mais sans la voix (micro refusé).
	if (app.micPulseBy > 0.0 && app.mic) {
		const int mic = app.mic->state;
		if (mic == MicClip::kListening || mic == MicClip::kDone) {
			markPulse(app, now, 0.15f);
			app.micPulseBy = 0.0;
		} else if (mic == MicClip::kFailed || now > app.micPulseBy) {
			for (int k = 0; k < 2; k++)
				markPulse(app, now + 0.02 + 0.55 * k, 0.40f);
			app.micPulseBy = 0.0;
		}
	}
	// (un nouveau geste pendant les vingt secondes : la voix d'avant s'arrête là, et le nouveau paquet suit)
	const bool free = !app.devPending && !app.devReportOpen && !app.devSaveAsked;
	switch (app.bugMarker.update(now, both, quiet, free)) {
	case lolvr::BugMarker::kStart:
		devMark(app, now);
		app.devMoment.bothEyes = true;
		break;
	case lolvr::BugMarker::kCancel:
		if (!app.devPending && !app.devReportOpen)
			app.devMoment = DevMoment();
		break;
	case lolvr::BugMarker::kFire:
		if (!free)
			break;
		startMark(app, now, 0, "(aucune : signalé par le geste)");
		break;
	default:
		break;
	}
}

// Le paquet demandé sans passer par la fenêtre du rapport, puis vingt secondes de voix.
static void startMark(App &app, double now, int ticket, const std::string &note) {
	if (!app.devMoment.ok) {
		devMark(app, now);
		app.devMoment.bothEyes = true;
	}
	askSave(app, now);
	app.devPending = app.devPendingMark = true;
	app.devSubmitAt = now;
	app.devPendingTicket = ticket;
	app.devPendingNote = note;
	app.devPendingName.clear();
#if LOLVR_ESSAI
	app.mic = micStart(app.mic);
	app.micPulseBy = now + 1.5;
#endif
}

#if LOLVR_ESSAI
// La fiche « Mon test » (test_cards.h) : la séance se relit à chaque ouverture, avec les réponses déjà données.
void testOpen(App &app, double now) {
	std::vector<uint8_t> session, answers;
	lolvr::devReadFile(app.devDir + "/seance.txt", session);
	lolvr::devReadFile(app.devDir + "/reponses.txt", answers);
	const std::string before = app.tests.cards.empty() ? "" : app.tests.cards[app.tests.at].id;
	app.tests.load(std::string(session.begin(), session.end()));
	app.tests.replay(std::string(answers.begin(), answers.end()));
	for (size_t i = 0; i < app.tests.cards.size(); i++) // (la fiche qu'on regardait, si elle attend encore sa réponse)
		if (app.tests.cards[i].id == before && app.tests.cards[i].answer == lolvr::kTestNone)
			app.tests.at = (int)i;
	app.testEnd = !app.tests.cards.empty() && app.tests.left() == 0;
	app.testStatus.clear();
	// Le moment d'abord, sans la fiche dans la vue : une réponse « Presque » ou « Ne marche pas » l'emporte
	if (!app.devPending && !app.devReportOpen) {
		devMark(app, now);
		app.devMoment.bothEyes = true;
	}
	app.testOpenAt = now;
}

static bool testLog(App &app, const std::string &line) {
	FILE *f = fopen((app.devDir + "/reponses.txt").c_str(), "ab");
	if (!f)
		return false;
	const bool ok = fwrite(line.data(), 1, line.size(), f) == line.size();
	return fclose(f) == 0 && ok;
}

void testFill(App &app, double now, lolvr::UiFrameInput &in) {
	if (app.testOpenAt >= 0.0 && (!app.devMoment.viewWanted || now - app.testOpenAt > 0.3)) {
		app.testOpenAt = -1.0;
		app.ui.closeMenu();
		app.ui.openDevPanel(4);
	}
	const lolvr::TestSession &t = app.tests;
	in.testStatus = app.testStatus;
	if (t.cards.empty()) {
		in.testTitle = "Mon test";
		in.testPlace = "Aucune séance préparée pour l'instant.";
		return;
	}
	if (app.testEnd) {
		int n[4] = {0, 0, 0, 0};
		for (const lolvr::TestCard &c : t.cards)
			n[c.answer]++;
		in.testEnd = true;
		in.testTitle = "Bilan de la séance";
		in.testPlace = "Marche : " + std::to_string(n[1]) + "|Presque : " + std::to_string(n[2]) + "|Ne marche pas : " + std::to_string(n[3]) + "|Pas faits : " + std::to_string(n[0]);
		in.testTodo = "Tes réponses sont enregistrées. Branche le casque au Mac et écris « terminé » à Claude.";
		return;
	}
	const lolvr::TestCard &c = t.cards[t.at];
	in.testTitle = "Test " + std::to_string(t.at + 1) + " sur " + std::to_string(t.cards.size()) + (atoi(c.id.c_str()) > 0 ? "  -  billet " : "  -  ") + c.id;
	in.testPlace = c.place;
	in.testSave = c.save;
	in.testTodo = c.todo.empty() ? "(rien d'écrit pour ce billet)" : c.todo;
	in.testSee = c.see;
	in.testAnswer = c.answer;
}

void testOutput(App &app, double now, const lolvr::UiFrameOutput &out) {
	lolvr::TestSession &t = app.tests;
	if (t.cards.empty() || !(out.testAnswer || out.testBrowse || out.testDone) || now - app.testAnsweredAt < 0.8)
		return;
	const time_t wall = time(nullptr);
	struct tm tmv;
	localtime_r(&wall, &tmv);
	char when[32];
	strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", &tmv);
	const std::string rest = std::string(when) + "\t" + LOLVR_VERSION_NAME + "\t" + LOLVR_COMMIT + "\tniveau " + std::to_string(app.level.level) + " case " + std::to_string(app.level.block);
	app.testStatus.clear();
	if (out.testDone) {
		app.testEnd = true;
		if (!testLog(app, t.name + "\t-\tterminé\t" + rest + "\n"))
			app.testStatus = "La fin n'a pas pu s'écrire";
	} else if (out.testBrowse) {
		if (!app.testEnd)
			t.browse(out.testBrowse);
		app.testEnd = false;
	} else if (!app.testEnd) {
		const bool packet = out.testAnswer != lolvr::kTestWorks;
		if (packet && (app.devPending || app.devSaveAsked)) {
			app.testStatus = "Un instant, le paquet d'avant s'écrit";
			return;
		}
		if (!testLog(app, t.line(out.testAnswer, rest))) {
			app.testStatus = "Réponse PAS enregistrée";
			return;
		}
		const std::string id = t.cards[t.at].id, word = lolvr::testAnswerText(out.testAnswer);
		if (packet)
			startMark(app, now, atoi(id.c_str()), "Fiche « Mon test », billet " + id + " : " + word);
		app.testStatus = "Billet " + id + " : " + word + (packet ? ". Dis pourquoi, 20 s" : "");
		t.answer(out.testAnswer);
		app.testAnsweredAt = now;
		app.testEnd = t.left() == 0;
	}
}
#endif

void devFinishReport(App &app, double now) {
	makeDirs(app.devDir);
	// Le prochain numéro libre.
	int n = 1;
	char name[96];
	if (app.devPendingMark) {
		const time_t t = time(nullptr);
		struct tm tmv;
		localtime_r(&t, &tmv);
		strftime(name, sizeof(name), "paquet_%Y%m%d_%H%M%S.zip", &tmv);
	}
	for (; n < 1000 && !app.devPendingMark; n++) {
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
		char head[640];
		time_t t = time(nullptr);
		struct tm tmv;
		localtime_r(&t, &tmv);
		char when[64];
		strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", &tmv);
		snprintf(head, sizeof(head), "Lands of Lore VR 3D %s%s\nCommit : %s\nRapport : %s\nDate : %s\nNiveau %d, case %d (x %d, y %d), direction %d\n",
		         LOLVR_VERSION_NAME, LOLVR_ESSAI ? " (application d'essai)" : "", LOLVR_COMMIT, name, when, app.devMoment.level, app.devMoment.block, app.devMoment.block & 31, app.devMoment.block >> 5, app.devMoment.direction);
		note = head;
		if (app.devPendingMark)
			snprintf(head, sizeof(head), "Geste « bug » ou fiche « Mon test » : images et journal du début du geste (ou de l'ouverture de la fiche), sauvegarde demandée %.1f s après\n", app.devSubmitAt - app.devMoment.at);
		else
			snprintf(head, sizeof(head), "Images et journal pris %.0f s avant l'enregistrement (à l'ouverture du menu)\n", app.devSubmitAt - app.devMoment.at);
		note += head;
	}
	if (!app.devPendingName.empty())
		note += "Nom : " + app.devPendingName + "\n";
	note += "Billet : " + (app.devPendingTicket > 0 ? std::to_string(app.devPendingTicket) : std::string("aucun")) + "\n";
	if (app.devPendingMark && app.devPendingTicket == 0 && !app.tests.cards.empty())
		note += "Fiche en cours : billet " + app.tests.cards[app.tests.at].id + " (pas forcément lié)\n";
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
	if (app.devPendingMark) {
		if (app.level.sceneBusy || app.cutscene)
			note += "\n(une scène jouait : la sauvegarde ne la contient pas)\n";
		if (app.devMoment.view.empty() || app.devMoment.viewRight.empty())
			note += "\n(vue du casque : pas prise)\n";
	}
	if (!app.devPendingMark) // (celle du geste attend la voix : markWrite)
		zip.add("note.txt", note);
	zip.add("journal.txt", app.devMoment.journal);
	if (!app.controllerNotes.empty()) // (1.27 : ce que le casque a donné de ses manettes : noms et tailles)
		zip.add("manettes.txt", app.controllerNotes);
	if (app.devPendingMark) {
		markWrite(app, std::move(zip), std::move(note), app.devDir + "/" + name);
		app.devPending = app.devPendingMark = false;
		app.devSaveAsked = false;
		app.devMoment = DevMoment();
		return;
	}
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
	if (app.devPendingMark && app.markState != 0) // (le paquet d'avant finit de s'écrire)
		return;
	if (app.devPending && !m.viewWanted && (app.quickSaveSeen != app.devSaveSerial || now - app.devSubmitAt > 3.0 || !app.gameStarted))
		devFinishReport(app, now);
}

} // namespace lolvrapp

// lol-vr-3d — game.cpp (voir app.h)
#include "app.h"

namespace lolvrapp {

void showMissingFilesMessage(App &app) {
	std::string shortPath = app.gameRoot;
	size_t pos = shortPath.find("/Android/");
	if (pos != std::string::npos)
		shortPath = shortPath.substr(pos + 1);
	std::string body;
	if (app.language == lolvr::kLangFrench)
		body = "Les fichiers du jeu sont introuvables.\n"
		       "\n"
		       "1. Branchez le casque à votre ordinateur.\n"
		       "2. Copiez GAME.DAT (version GOG) tel quel, ou tout\n"
		       "   le contenu du CD (les fichiers .PAK, dont\n"
		       "   GENERAL.PAK), dans ce dossier du casque :\n"
		       "\n"
		       "   " + shortPath + "\n"
		       "\n"
		       "Le jeu démarrera tout seul dès que les fichiers\n"
		       "seront en place.";
	else if (app.language == lolvr::kLangGerman)
		body = "Die Spieldateien wurden nicht gefunden.\n"
		       "\n"
		       "1. Verbinde das Headset mit deinem Computer.\n"
		       "2. Kopiere GAME.DAT (GOG-Version) so wie sie ist,\n"
		       "   oder den ganzen Inhalt der CD (die .PAK-Dateien,\n"
		       "   auch GENERAL.PAK) in diesen Ordner des Headsets:\n"
		       "\n"
		       "   " + shortPath + "\n"
		       "\n"
		       "Das Spiel startet von selbst, sobald die Dateien\n"
		       "da sind.";
	else
		body = "The game files were not found.\n"
		       "\n"
		       "1. Connect the headset to your computer.\n"
		       "2. Copy GAME.DAT (GOG version) as it is, or the\n"
		       "   whole content of the CD (the .PAK files,\n"
		       "   including GENERAL.PAK) into this folder of the\n"
		       "   headset:\n"
		       "\n"
		       "   " + shortPath + "\n"
		       "\n"
		       "The game starts by itself as soon as the files\n"
		       "are in place.";
	lolvr::renderMessage(app.frame, "Lands of Lore VR", body.c_str());
	app.frameDirty = true;
}

// (1.5.4) Les fichiers sont là, mais le jeu ne se charge pas.
static void showLoadFailedMessage(App &app) {
	std::string shortPath = app.gameRoot;
	size_t pos = shortPath.find("/Android/");
	if (pos != std::string::npos)
		shortPath = shortPath.substr(pos + 1);
	std::string body;
	if (app.language == lolvr::kLangFrench)
		body = "Le jeu n'a pas pu se charger.\n"
		       "\n"
		       "Des fichiers du jeu sont peut-être abîmés ou\n"
		       "incomplets. Copiez-les à nouveau (les fichiers\n"
		       ".PAK, dont GENERAL.PAK) dans ce dossier :\n"
		       "\n"
		       "   " + shortPath + "\n"
		       "\n"
		       "puis relancez l'application.";
	else if (app.language == lolvr::kLangGerman)
		body = "Das Spiel konnte nicht geladen werden.\n"
		       "\n"
		       "Vielleicht sind Spieldateien beschädigt oder\n"
		       "unvollständig. Kopiere sie noch einmal (die\n"
		       ".PAK-Dateien, auch GENERAL.PAK) in diesen Ordner:\n"
		       "\n"
		       "   " + shortPath + "\n"
		       "\n"
		       "und starte die App dann neu.";
	else
		body = "The game could not be loaded.\n"
		       "\n"
		       "Some game files may be damaged or incomplete.\n"
		       "Copy them again (the .PAK files, including\n"
		       "GENERAL.PAK) into this folder:\n"
		       "\n"
		       "   " + shortPath + "\n"
		       "\n"
		       "then start the app again.";
	lolvr::renderMessage(app.frame, "Lands of Lore VR", body.c_str());
	app.frameDirty = true;
}

void updateGame(App &app) {
	CoreHost &host = CoreHost::get();
	if (!app.coreStarted) {
		double now = nowSeconds();
		if (now < app.nextScan)
			return;
		app.nextScan = now + 1.5;
		std::string found;
		if (findGameDir(app.gameRoot, 2, found)) {
			app.gameDir = found;
			LOGI("jeu trouvé dans %s", found.c_str());
			// Les fenêtres de l'application prennent l'écriture des menus du jeu.
			LOGI("police du jeu : %s", app.ui.loadGameFont(found) ? "chargée" : "introuvable");
			lolvr::HostConfig cfg;
			cfg.systemDir = app.systemDir;
			cfg.saveDir = app.saveDir;
			cfg.gameDir = app.gameDir;
			int v[3] = {0, 0, 0};
			if (sscanf(LOLVR_VERSION_NAME, "%d.%d.%d", &v[0], &v[1], &v[2]) == 3)
				cfg.modVersion = v[0] * 10000 + v[1] * 100 + v[2];
			cfg.language = app.language; // le jeu démarre dans la langue de l'application
			cfg.log = coreLog;
			lolvr::renderMessage(app.frame, "Lands of Lore VR", app.language == lolvr::kLangFrench ? "Démarrage du jeu…" : app.language == lolvr::kLangGerman ? "Das Spiel startet…" : "Starting the game…");
			app.frameDirty = true;
			if (host.start(cfg))
				app.coreStarted = true;
		} else if (updateCdImage(app, now)) {
			// (1.7.0) l'image du CD (GAME.DAT) : attente de la copie, extraction, ou son erreur
			app.cdMessageShown = true;
		} else if (app.frame.serial == 0 || app.cdMessageShown) {
			app.cdMessageShown = false;
			showMissingFilesMessage(app);
		}
		return;
	}
	if (host.fetchFrame(app.frame)) {
		app.frameDirty = true;
		app.frameSerial++;
		frameLuma(app);
	}
	// Le son est ouvert dès le lancement (ambiance) ; on le rouvre si le jeu utilise une autre fréquence.
	if (host.sampleRate() != app.audioRate) {
		stopAudio(app.audio);
		app.audioRate = host.sampleRate();
		app.audio = startAudio(app.audioRate);
	}
	// (1.8.1) Des écouteurs branchés ou débranchés coupaient le son jusqu'au prochain lancement
	if (nowSeconds() >= app.audioCheckAt) {
		app.audioCheckAt = nowSeconds() + 1.0;
		if (audioLost(app.audio)) {
			LOGI("la sortie du son a changé : on la rouvre");
			stopAudio(app.audio);
			app.audio = startAudio(app.audioRate);
			app.audioCheckAt = nowSeconds() + (app.audio ? 1.0 : 5.0);
		}
	}
	// (1.5.4) Les fichiers trouvés mais le jeu ne se charge pas (fichiers abîmés ou incomplets) : un
	// message, au lieu de fermer l'application sans rien dire.
	if (host.finished() && host.loadFailed()) {
		if (!app.loadFailShown) {
			app.loadFailShown = true;
			LOGI("le jeu n'a pas pu se charger : message");
			showLoadFailedMessage(app);
		}
		return;
	}
	if (host.finished() && !app.exitRequested) {
		LOGI("ScummVM s'est terminé : fermeture de l'application");
		app.exitRequested = true;
		app.gameQuitting = true; // (1.25.1 : noir tout de suite si le fondu n'a pas eu lieu — quitté par le menu de ScummVM)
		ANativeActivity_finish(app.androidApp->activity);
	}
}

} // namespace lolvrapp

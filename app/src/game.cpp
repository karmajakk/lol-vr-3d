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
		       "2. Copiez tout le contenu du CD de Lands of Lore\n"
		       "   (les fichiers .PAK, dont GENERAL.PAK) dans ce\n"
		       "   dossier du casque :\n"
		       "\n"
		       "   " + shortPath + "\n"
		       "\n"
		       "Le jeu démarrera tout seul dès que les fichiers\n"
		       "seront en place.";
	else if (app.language == lolvr::kLangGerman)
		body = "Die Spieldateien wurden nicht gefunden.\n"
		       "\n"
		       "1. Verbinde das Headset mit deinem Computer.\n"
		       "2. Kopiere den ganzen Inhalt der Lands-of-Lore-CD\n"
		       "   (die .PAK-Dateien, auch GENERAL.PAK) in diesen\n"
		       "   Ordner des Headsets:\n"
		       "\n"
		       "   " + shortPath + "\n"
		       "\n"
		       "Das Spiel startet von selbst, sobald die Dateien\n"
		       "da sind.";
	else
		body = "The game files were not found.\n"
		       "\n"
		       "1. Connect the headset to your computer.\n"
		       "2. Copy the whole content of the Lands of Lore CD\n"
		       "   (the .PAK files, including GENERAL.PAK) into\n"
		       "   this folder of the headset:\n"
		       "\n"
		       "   " + shortPath + "\n"
		       "\n"
		       "The game starts by itself as soon as the files\n"
		       "are in place.";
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
			cfg.language = app.language; // le jeu démarre dans la langue de l'application
			cfg.log = coreLog;
			lolvr::renderMessage(app.frame, "Lands of Lore VR", app.language == lolvr::kLangFrench ? "Démarrage du jeu…" : app.language == lolvr::kLangGerman ? "Das Spiel startet…" : "Starting the game…");
			app.frameDirty = true;
			if (host.start(cfg))
				app.coreStarted = true;
		} else if (app.frame.serial == 0) {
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
	if (host.finished() && !app.exitRequested) {
		LOGI("ScummVM s'est terminé : fermeture de l'application");
		app.exitRequested = true;
		ANativeActivity_finish(app.androidApp->activity);
	}
}

} // namespace lolvrapp

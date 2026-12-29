// lol-vr — application Meta Quest : Lands of Lore en VR.
//
// Application Android 100 % native (NativeActivity) :
//   - OpenXR pour le casque et les manettes ;
//   - l'image du jeu est affichée sur un calque « quad » (netteté maximale) ;
//   - un calque de projection dessine le décor autour de l'écran (bibliothèque médiévale,
//     cadre, moniteur cathodique), les gants et le pointeur (voir scene.cpp) ;
//   - la réalité mixte (passthrough) remplace la bibliothèque par la vraie pièce du joueur ;
//   - AAudio pour le son, avec une ambiance sonore spatialisée (voir ambience.cpp) ;
//   - le cœur ScummVM tourne dans son propre fil (voir core_host.cpp).

#include "app.h"
#include "atomic_file.h"
#include "crashlog.h"

using namespace lolvrapp;

void android_main(android_app *androidApp) {
	App app;
	app.androidApp = androidApp;
	androidApp->userData = &app;
	androidApp->onAppCmd = onAppCmd;

	JNIEnv *env = nullptr;
	androidApp->activity->vm->AttachCurrentThread(&env, nullptr);

	ANativeActivity *activity = androidApp->activity;
	std::string internal = activity->internalDataPath ? activity->internalDataPath : "/data/local/tmp";
	std::string external = activity->externalDataPath ? activity->externalDataPath : internal;
	app.decorDir = external + "/decor";
	app.systemDir = internal + "/system";
	app.saveDir = external + "/sauvegardes";
	app.gameRoot = external + "/lol";
	app.settingsPath = internal + "/reglages.txt";
	makeDirs(app.systemDir);
	makeDirs(app.saveDir);
	makeDirs(app.gameRoot);
	makeDirs(app.decorDir);
	app.devDir = external + "/rapports";
	// (1.1) Un plantage écrit ce qui se passait dans rapports/plantage.txt ; le rapport suivant l'emporte.
	makeDirs(app.devDir);
	lolvr::crashLogInstall(app.devDir + "/plantage.txt");
	if (app.devMode) {
		makeDirs(app.devDir);
		app.devItems = lolvr::devChecklist();
		lolvr::devLoadChecks(app.devItems, app.devDir + "/liste.txt");
		lolvr::devSaveChecks(app.devItems, app.devDir + "/liste.txt");
	}
	extractAssetDir(activity->assetManager, "scummvm/theme", app.systemDir + "/scummvm/theme");
	extractAssetDir(activity->assetManager, "scummvm/extra", app.systemDir + "/scummvm/extra");
	LOGI("dossier du jeu : %s", app.gameRoot.c_str());
	// Au tout premier lancement, la langue du casque ; ensuite celle enregistrée, puis celle du jeu.
	if (androidApp->config) {
		char lang[2] = {0, 0};
		AConfiguration_getLanguage(androidApp->config, lang);
		app.language = lang[0] == 'f' && lang[1] == 'r' ? lolvr::kLangFrench : lang[0] == 'd' && lang[1] == 'e' ? lolvr::kLangGerman : lolvr::kLangEnglish;
	}
	int savedEnvironment = lolvr::kEnvLibrary;
	rememberDefaultSettings(app);
	loadSettings(app, savedEnvironment);
	app.startTime = nowSeconds();

	// Tant que la session VR n'est pas active, le jeu reste en pause.
	CoreHost::get().setPaused(true);

	bool ready = initEgl(app.egl) && initXr(app) && initGl(app);
	if (!ready) {
		LOGE("initialisation impossible : fermeture");
		ANativeActivity_finish(activity);
	} else {
		// Le son démarre tout de suite : l'ambiance de la pièce accompagne même l'écran d'accueil.
		app.audio = startAudio(app.audioRate);
	}

	double lastTime = nowSeconds();
	while (!androidApp->destroyRequested) {
		// Événements Android : on attend seulement quand il n'y a rien à afficher.
		for (;;) {
			int events = 0;
			android_poll_source *source = nullptr;
			int timeout = (ready && app.sessionRunning) || androidApp->destroyRequested ? 0 : 100;
			if (ALooper_pollOnce(timeout, nullptr, &events, (void **)&source) < 0)
				break;
			if (source)
				source->process(androidApp, source);
			if (androidApp->destroyRequested)
				break;
		}
		if (androidApp->destroyRequested || !ready)
			continue;

		pollXrEvents(app);
		updateGame(app);
		updatePresence(app, nowSeconds());

		double now = nowSeconds();
		float dt = (float)fmin(now - lastTime, 0.1);
		lastTime = now;
		if (app.sessionRunning)
			renderFrame(app, dt, savedEnvironment);
		// (1.8.1) Le casque ne montre plus l'application (bouton Meta, casque posé) : Android peut la fermer
		if (app.settingsDirty && !(app.sessionRunning && sessionActive(app)))
			saveSettings(app);
	}

	// Fermeture : on arrête le son et le jeu, puis on quitte le processus pour repartir
	// d'un état propre au prochain lancement.
	stopAudio(app.audio);
	CoreHost::get().stop();
	if (app.session != XR_NULL_HANDLE)
		lolvrapp::stopControllerModels(app);
		xrDestroySession(app.session);
	if (app.instance != XR_NULL_HANDLE)
		xrDestroyInstance(app.instance);
	androidApp->activity->vm->DetachCurrentThread();
	if (app.settingsDirty)
		saveSettings(app);
	lolvr::atomicWriteFlush(); // (1.8.1) les réglages en attente
	LOGI("fin de l'application");
	_exit(0);
}

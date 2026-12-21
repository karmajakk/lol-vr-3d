// lol-vr-3d — game_cd.cpp (1.7.0) : le jeu à partir de l'image de son CD (voir iso_extract.h)
//
// Avant de chercher GENERAL.PAK, l'application regarde si une image de CD est dans le dossier du jeu
// (GAME.DAT de GOG, ou une image .iso / .bin du CD). Si oui :
//   1. elle attend que le fichier ne grossisse plus (la copie depuis l'ordinateur peut être en cours) ;
//   2. elle l'ouvre et vérifie qu'il est complet et que c'est bien le CD de Lands of Lore ;
//   3. elle vérifie la place libre dans le casque ;
//   4. elle extrait le dossier des données (toutes les langues) dans un dossier caché (.extraction-cd :
//      la recherche du jeu ne regarde pas les dossiers cachés, une extraction coupée ne démarre jamais un
//      jeu à moitié copié), puis le renomme DATA d'un coup ;
//   5. elle efface l'image (293 Mo de libérés), et le jeu démarre comme d'habitude.
// Les fichiers déjà en place (GENERAL.PAK trouvé) passent avant : l'extraction ne se refait jamais.
#include "app.h"
#include "iso_extract.h"

#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#include <memory>
#include <thread>

namespace lolvrapp {

namespace {

enum CdState { kCdWaiting, kCdRunning, kCdDone, kCdFailed };

struct CdJob {
	std::string image;
	uint64_t size = 0;
	time_t mtime = 0;
	double stableSince = 0.0;
	std::atomic<int> state{kCdWaiting};
	std::atomic<float> progress{0.0f};
	std::atomic<bool> cancel{false};
	lolvr::IsoResult result = lolvr::kIsoOk; // (lus après state, écrits avant)
	std::string detail;
	uint64_t needMb = 0, freeMb = 0;
};

std::shared_ptr<CdJob> g_job;

const char *const kTempDir = ".extraction-cd";

// L'image du CD dans le dossier du jeu : GAME.DAT, ou un fichier .iso ou .bin de plus de 100 Mo
bool findImage(const std::string &root, std::string &path, struct stat &st) {
	DIR *d = opendir(root.c_str());
	if (!d)
		return false;
	bool ok = false;
	while (dirent *e = readdir(d)) {
		const char *n = e->d_name;
		if (n[0] == '.')
			continue;
		const size_t len = strlen(n);
		const bool named = !strcasecmp(n, "GAME.DAT") || (len > 4 && (!strcasecmp(n + len - 4, ".iso") || !strcasecmp(n + len - 4, ".bin")));
		if (!named)
			continue;
		const std::string full = root + "/" + n;
		if (stat(full.c_str(), &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 100ll * 1024 * 1024) {
			path = full;
			ok = true;
			break;
		}
	}
	closedir(d);
	return ok;
}

std::string shortPath(const App &app) {
	std::string s = app.gameRoot;
	const size_t pos = s.find("/Android/");
	return pos == std::string::npos ? s : s.substr(pos + 1);
}

std::string baseName(const std::string &p) {
	const size_t s = p.rfind('/');
	return s == std::string::npos ? p : p.substr(s + 1);
}

void show(App &app, const std::string &body) {
	lolvr::renderMessage(app.frame, "Lands of Lore VR", body.c_str());
	app.frameDirty = true;
}

void showProgress(App &app, const CdJob &j) {
	const int pc = (int)(j.progress.load() * 100.0f + 0.5f);
	const std::string name = baseName(j.image), n = std::to_string(pc);
	if (app.language == lolvr::kLangFrench)
		show(app, "Préparation du jeu, une seule fois :\n\nextraction de " + name + "…  " + n + " %\n\n"
		          "Gardez le casque allumé. Le jeu démarrera\ntout seul à la fin.");
	else if (app.language == lolvr::kLangGerman)
		show(app, "Das Spiel wird vorbereitet, nur einmal:\n\n" + name + " wird entpackt…  " + n + " %\n\n"
		          "Lass das Headset an. Das Spiel startet\nam Ende von selbst.");
	else
		show(app, "Preparing the game, only once:\n\nextracting " + name + "…  " + n + " %\n\n"
		          "Keep the headset on. The game starts\nby itself at the end.");
}

void showWaiting(App &app, const CdJob &j) {
	const std::string name = baseName(j.image);
	if (app.language == lolvr::kLangFrench)
		show(app, name + " trouvé.\n\nAttente de la fin de la copie…");
	else if (app.language == lolvr::kLangGerman)
		show(app, name + " gefunden.\n\nWarte, bis das Kopieren fertig ist…");
	else
		show(app, name + " found.\n\nWaiting for the copy to finish…");
}

void showFailed(App &app, const CdJob &j) {
	const std::string name = baseName(j.image), dir = shortPath(app);
	const int lg = app.language == lolvr::kLangFrench ? 1 : app.language == lolvr::kLangGerman ? 2 : 0;
	std::string why;
	switch (j.result) {
	case lolvr::kIsoTruncated:
		why = lg == 1 ? name + " est incomplet (la copie a été coupée).\nCopiez-le à nouveau dans :"
		    : lg == 2 ? name + " ist unvollständig (das Kopieren wurde\nunterbrochen). Kopiere es noch einmal nach:"
		              : name + " is incomplete (the copy was cut short).\nCopy it again into:";
		break;
	case lolvr::kIsoNoGame:
		why = lg == 1 ? name + " n'est pas le CD de Lands of Lore\n(GENERAL.PAK n'y est pas). Copiez le bon\nfichier, ou les fichiers du jeu, dans :"
		    : lg == 2 ? name + " ist nicht die Lands-of-Lore-CD\n(GENERAL.PAK fehlt). Kopiere die richtige\nDatei oder die Spieldateien nach:"
		              : name + " is not the Lands of Lore CD\n(GENERAL.PAK is missing). Copy the right\nfile, or the game files, into:";
		break;
	case lolvr::kIsoNoSpace: {
		const std::string need = std::to_string(j.needMb), got = std::to_string(j.freeMb);
		why = lg == 1 ? "Pas assez de place dans le casque :\n" + need + " Mo nécessaires, " + got + " Mo libres.\nLibérez de la place, puis relancez. Dossier :"
		    : lg == 2 ? "Nicht genug Platz im Headset:\n" + need + " MB nötig, " + got + " MB frei.\nMach Platz und starte neu. Ordner:"
		              : "Not enough room in the headset:\n" + need + " MB needed, " + got + " MB free.\nFree some room, then start again. Folder:";
		break;
	}
	case lolvr::kIsoWriteError:
		why = lg == 1 ? "Les fichiers du jeu n'ont pas pu être écrits\n(" + j.detail + ").\nRelancez l'application. Dossier :"
		    : lg == 2 ? "Die Spieldateien konnten nicht geschrieben\nwerden (" + j.detail + ").\nStarte die App neu. Ordner:"
		              : "The game files could not be written\n(" + j.detail + ").\nStart the app again. Folder:";
		break;
	default:
		why = lg == 1 ? name + " n'est pas une image de CD lisible.\nCopiez le bon fichier, ou les fichiers du jeu,\ndans :"
		    : lg == 2 ? name + " ist kein lesbares CD-Abbild.\nKopiere die richtige Datei oder die\nSpieldateien nach:"
		              : name + " is not a readable CD image.\nCopy the right file, or the game files,\ninto:";
		break;
	}
	show(app, why + "\n\n   " + dir);
}

} // namespace

// Vrai : l'image du CD occupe l'écran (attente, extraction, ou erreur) ; la recherche du jeu attend.
bool updateCdImage(App &app, double now) {
	if (g_job && g_job->state.load() == kCdRunning) {
		showProgress(app, *g_job);
		app.nextScan = now + 0.5;
		return true;
	}
	if (g_job && g_job->state.load() == kCdDone) {
		LOGI("image du CD extraite, image effacée : le jeu va démarrer");
		g_job.reset();
		return false; // (la recherche du jeu trouve GENERAL.PAK tout de suite)
	}
	std::string path;
	struct stat st;
	if (!findImage(app.gameRoot, path, st)) {
		g_job.reset();
		return false;
	}
	// Une autre image, ou la même qui a changé (copie en cours, ou recopiée) : on attend 3 s de calme
	if (!g_job || g_job->image != path || g_job->size != (uint64_t)st.st_size || g_job->mtime != st.st_mtime) {
		g_job = std::make_shared<CdJob>();
		g_job->image = path;
		g_job->size = (uint64_t)st.st_size;
		g_job->mtime = st.st_mtime;
		g_job->stableSince = now;
		showWaiting(app, *g_job);
		app.nextScan = now + 1.0;
		return true;
	}
	if (g_job->state.load() == kCdFailed) { // (pas de nouvel essai tant que le fichier ne change pas)
		showFailed(app, *g_job);
		return true;
	}
	if (now - g_job->stableSince < 3.0) {
		showWaiting(app, *g_job);
		app.nextScan = now + 1.0;
		return true;
	}
	// Ouvrir et vérifier l'image
	auto job = g_job;
	auto img = std::make_shared<lolvr::IsoImage>();
	job->result = lolvr::isoOpen(path, *img, job->detail);
	if (job->result != lolvr::kIsoOk) {
		LOGI("image du CD %s refusée : %d (%s)", path.c_str(), (int)job->result, job->detail.c_str());
		job->state = kCdFailed;
		showFailed(app, *job);
		return true;
	}
	// La place : les données, plus 50 Mo de marge (l'image reste jusqu'à la fin)
	struct statvfs vs;
	if (statvfs(app.gameRoot.c_str(), &vs) == 0) {
		job->needMb = img->dataBytes / 1048576 + 50;
		job->freeMb = (uint64_t)vs.f_bavail * (uint64_t)vs.f_frsize / 1048576;
		if (job->freeMb < job->needMb) {
			job->result = lolvr::kIsoNoSpace;
			job->state = kCdFailed;
			showFailed(app, *job);
			return true;
		}
	}
	LOGI("image du CD %s (%s) : %zu fichiers, %llu Mo, extraction", path.c_str(), img->volumeName.c_str(), img->files.size(),
	     (unsigned long long)(img->dataBytes / 1048576));
	job->state = kCdRunning;
	const std::string root = app.gameRoot;
	std::thread([job, img, root]() {
		const std::string tmp = root + "/" + kTempDir;
		lolvr::removeTree(tmp); // (une extraction coupée, la fois d'avant)
		std::string detail;
		lolvr::IsoResult r = lolvr::isoExtract(*img, tmp, &job->progress, &job->cancel, detail);
		if (r == lolvr::kIsoOk) {
			// Le dossier caché devient DATA (ou DATA-CD si un DATA existe déjà, sans GENERAL.PAK)
			std::string dest = root + "/DATA";
			struct stat ds;
			for (int k = 1; stat(dest.c_str(), &ds) == 0 && k < 100; k++)
				dest = root + "/DATA-CD" + (k > 1 ? std::to_string(k) : std::string());
			if (rename(tmp.c_str(), dest.c_str()) != 0) {
				detail = "renommage impossible";
				r = lolvr::kIsoWriteError;
				lolvr::removeTree(tmp);
			} else if (unlink(job->image.c_str()) != 0) {
				LOGI("image du CD extraite, mais pas effacée : %s", job->image.c_str());
			}
		}
		job->detail = detail;
		job->result = r;
		job->state = r == lolvr::kIsoOk ? kCdDone : kCdFailed;
	}).detach();
	showProgress(app, *job);
	app.nextScan = now + 0.5;
	return true;
}

} // namespace lolvrapp

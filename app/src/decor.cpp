// lol-vr-3d — decor.cpp (voir app.h)
#include "app.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wunused-parameter"
#pragma clang diagnostic ignored "-Wsign-compare"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "third_party/stb_image.h"
#pragma clang diagnostic pop

namespace lolvrapp {

// Images du joueur pour le décor, dans le dossier « decor » (et, par tolérance, dans le dossier du
// jeu et à la racine). Le nom indique l'emplacement (fenetre, portrait, tableau1, tableau2, et
// quelques mots voisins) ; les images du dossier « decor » qui ne portent aucun de ces noms
// remplissent les emplacements restés libres, dans l'ordre alphabétique.
bool loadImageFile(App &app, int slot, const std::string &path) {
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	std::vector<unsigned char> data;
	unsigned char buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0 && data.size() < (64u << 20))
		data.insert(data.end(), buf, buf + n);
	fclose(f);
	int w = 0, h = 0, comp = 0;
	// (1.5.4) Ses dimensions d'abord : au-delà de 64 millions de pixels (256 Mo une fois décodée), on ne
	// la décode pas — l'application se ferait tuer au démarrage, et encore au suivant.
	if (!data.empty() && stbi_info_from_memory(data.data(), (int)data.size(), &w, &h, &comp) && (int64_t)w * h > 64000000) {
		LOGW("image trop grande : %s (%d x %d)", path.c_str(), w, h);
		return false;
	}
	unsigned char *px = data.empty() ? nullptr : stbi_load_from_memory(data.data(), (int)data.size(), &w, &h, &comp, 4);
	if (!px) {
		LOGW("image illisible : %s (%s)", path.c_str(), stbi_failure_reason() ? stbi_failure_reason() : "?");
		return false;
	}
	app.scene.setImage(slot, px, w, h);
	stbi_image_free(px);
	LOGI("image du décor : %s (%d x %d)", path.c_str(), w, h);
	return true;
}

// Texte affichable avec la police du clavier (ASCII seulement).
std::string plainName(const std::string &name) {
	std::string out;
	for (unsigned char ch : name)
		if (ch >= 32 && ch < 127)
			out += (char)ch;
		else if (out.empty() || out.back() != '?')
			out += '?';
	return out;
}

void scanDecorImages(App &app) {
	static const char *const words[kImageSlots][8] = {
		{"fen", "window", "chateau", "castle", "gladstone", "paysage", "vue", nullptr},
		{"portrait", "roi", "king", "richard", nullptr},
		{"tableau1", "tableau 1", "tableau_1", "tableau-1", nullptr},
		{"tableau2", "tableau 2", "tableau_2", "tableau-2", nullptr},
		{"tableau3", "tableau 3", "tableau_3", "tableau-3", nullptr},
		{"tableau4", "tableau 4", "tableau_4", "tableau-4", nullptr},
	};
	static const char *const exts[] = {".png", ".jpg", ".jpeg", ".jfif", ".bmp", ".gif", ".tga", ".webp", ".heic", ".avif"};
	const std::string dirs[3] = {app.decorDir, app.gameRoot, app.decorDir + "/.."};
	std::vector<std::string> seen, unreadable; // noms du dossier decor, pour l'information à l'écran
	bool decorExists = false;

	auto tryLoad = [&](int slot, const std::string &path) {
		struct stat st;
		long size = stat(path.c_str(), &st) == 0 ? (long)st.st_size : -1;
		auto it = app.imageRejected.find(path);
		if (it != app.imageRejected.end() && it->second == size)
			return false; // déjà essayé, le fichier n'a pas changé
		if (loadImageFile(app, slot, path)) {
			app.imageLoaded[slot] = true;
			app.imageFile[slot] = path;
			app.imageRejected.erase(path);
			return true;
		}
		app.imageRejected[path] = size;
		return false;
	};
	auto inUse = [&](const std::string &path) {
		for (int k = 0; k < kImageSlots; k++)
			if (app.imageLoaded[k] && app.imageFile[k] == path)
				return true;
		return false;
	};

	for (int di = 0; di < 3; di++) {
		const std::string &dir = dirs[di];
		DIR *dp = opendir(dir.c_str());
		if (!dp)
			continue;
		if (di == 0)
			decorExists = true;
		std::vector<std::string> names;
		while (struct dirent *e = readdir(dp))
			if (e->d_name[0] != '.')
				names.push_back(e->d_name);
		closedir(dp);
		std::sort(names.begin(), names.end());
		std::vector<std::string> unnamed;
		for (const std::string &name : names) {
			std::string lower;
			for (char ch : name)
				lower += (char)tolower((unsigned char)ch);
			bool image = false;
			for (const char *ext : exts)
				if (lower.size() > strlen(ext) && lower.find(ext) != std::string::npos)
					image = true;
			if (!image)
				continue;
			std::string path = dir + "/" + name;
			if (di == 0)
				seen.push_back(name);
			int slot = -1;
			for (int k = 0; k < kImageSlots && slot < 0; k++)
				for (int w = 0; words[k][w]; w++)
					if (lower.find(words[k][w]) != std::string::npos) {
						slot = k;
						break;
					}
			if (slot < 0) {
				if (di == 0)
					unnamed.push_back(path);
				continue;
			}
			if (!app.imageLoaded[slot] && !inUse(path))
				tryLoad(slot, path);
		}
		// Dossier decor : les images sans nom reconnu prennent les places libres.
		for (const std::string &path : unnamed) {
			if (inUse(path))
				continue;
			for (int k = 0; k < kImageSlots; k++)
				if (!app.imageLoaded[k]) {
					tryLoad(k, path);
					break;
				}
		}
	}
	for (const auto &r : app.imageRejected) {
		size_t slash = r.first.rfind('/');
		unreadable.push_back(slash == std::string::npos ? r.first : r.first.substr(slash + 1));
	}

	// Ce que le joueur lit sous le clavier (bouton X).
	static const char *const labels[kImageSlots] = {"fenetre", "portrait", "tableau1", "tableau2", "tableau3", "tableau4"};
	int shownCount = 0;
	std::string shownNames;
	for (int k = 0; k < kImageSlots; k++)
		if (app.imageLoaded[k]) {
			shownCount++;
			shownNames += std::string(" ") + labels[k];
		}
	const bool fr = app.language == lolvr::kLangFrench;
	std::string l1 = std::string(fr ? "Images affichees (" : "Images shown (") + std::to_string(shownCount) + "/" + std::to_string(kImageSlots) + (fr ? ") :" : "):") +
	                 (shownCount ? shownNames : std::string(fr ? " aucune" : " none"));
	std::string l2;
	if (!decorExists)
		l2 = fr ? "Dossier decor introuvable." : "Folder 'decor' not found.";
	else if (!unreadable.empty()) {
		l2 = fr ? "Illisible :" : "Unreadable:";
		for (const std::string &u : unreadable)
			l2 += " " + plainName(u);
		l2 += fr ? " (PNG ou JPEG)" : " (use PNG or JPEG)";
	} else if (seen.empty())
		l2 = fr ? "Dossier decor vide : aucune image vue." : "Folder 'decor' is empty: no image seen.";
	else {
		l2 = fr ? "Dossier decor :" : "Folder 'decor':";
		for (const std::string &u : seen)
			l2 += " " + plainName(u);
	}
	app.imageInfo[0] = l1;
	app.imageInfo[1] = l2;
}

} // namespace lolvrapp

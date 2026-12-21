// Banc d'essai de l'extraction de l'image du CD (1.7.0) : sans le jeu, sur de petites images fabriquées
// ici (secteurs de 2048 et bruts de 2352, image tronquée, pas un CD, pas le bon CD, nom dangereux).
// Usage : iso_test                      les essais fabriqués (la CI)
//         iso_test <image> <dossier>     en plus : extrait une vraie image et compare chaque fichier à ce
//                                        dossier (les données du jeu du mainteneur, jamais dans le dépôt)
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "../src/iso_extract.h"

using namespace lolvr;

static int failures = 0;
static void check(bool ok, const char *what) {
	printf("  %s : %s\n", ok ? "ok" : "ÉCHEC", what);
	if (!ok)
		failures++;
}

static void put32(uint8_t *p, uint32_t v) {
	for (int i = 0; i < 4; i++) {
		p[i] = (uint8_t)(v >> (8 * i));
		p[4 + i] = (uint8_t)(v >> (8 * (3 - i))); // (les champs ISO sont écrits dans les deux ordres)
	}
}

// Une entrée de dossier
static void dirRec(std::vector<uint8_t> &dir, const std::string &name, uint32_t lba, uint32_t size, bool isDir) {
	const int nl = (int)name.size(), len = 33 + nl + ((33 + nl) & 1);
	std::vector<uint8_t> r((size_t)len, 0);
	r[0] = (uint8_t)len;
	put32(&r[2], lba);
	put32(&r[10], size);
	r[25] = isDir ? 2 : 0;
	r[32] = (uint8_t)nl;
	memcpy(&r[33], name.data(), (size_t)nl);
	dir.insert(dir.end(), r.begin(), r.end());
}

struct Built {
	std::vector<uint8_t> bytes;
	std::string general, lands;
};

// Racine : DATA/, README.TXT ; DATA : GENERAL.PAK (3000 octets, deux secteurs), ENG/ ; ENG : LANDS.ENG.
static Built build(const char *generalName, bool raw, const char *badName = nullptr) {
	const uint32_t kRoot = 18, kData = 19, kEng = 20, kGen = 21, kLands = 23, kReadme = 24, kTotal = 25;
	std::vector<uint8_t> iso((size_t)kTotal * 2048, 0);
	Built b;
	for (int i = 0; i < 3000; i++)
		b.general.push_back((char)('A' + i % 26));
	b.lands = "bonjour!!\n";
	uint8_t *pvd = &iso[16 * 2048];
	pvd[0] = 1;
	memcpy(pvd + 1, "CD001", 5);
	pvd[6] = 1;
	memcpy(pvd + 40, "LOL_TEST                        ", 32);
	put32(pvd + 80, kTotal);
	pvd[128] = 0x00;
	pvd[129] = 0x08; // 2048
	pvd[130] = 0x08;
	pvd[131] = 0x00;
	std::vector<uint8_t> root, data, eng;
	dirRec(root, std::string(1, '\0'), kRoot, 2048, true);
	dirRec(root, std::string(1, '\1'), kRoot, 2048, true);
	dirRec(root, "DATA", kData, 2048, true);
	dirRec(root, "README.TXT;1", kReadme, 5, false);
	dirRec(data, std::string(1, '\0'), kData, 2048, true);
	dirRec(data, std::string(1, '\1'), kRoot, 2048, true);
	dirRec(data, "ENG", kEng, 2048, true);
	dirRec(data, std::string(generalName) + ";1", kGen, 3000, false);
	if (badName)
		dirRec(data, badName, kLands, 10, false);
	dirRec(eng, std::string(1, '\0'), kEng, 2048, true);
	dirRec(eng, std::string(1, '\1'), kData, 2048, true);
	dirRec(eng, "LANDS.ENG;1", kLands, 10, false);
	memcpy(pvd + 156, root.data(), 34);
	iso[17 * 2048] = 255;
	memcpy(&iso[17 * 2048 + 1], "CD001", 5);
	memcpy(&iso[kRoot * 2048], root.data(), root.size());
	memcpy(&iso[kData * 2048], data.data(), data.size());
	memcpy(&iso[kEng * 2048], eng.data(), eng.size());
	memcpy(&iso[kGen * 2048], b.general.data(), b.general.size());
	memcpy(&iso[kLands * 2048], b.lands.data(), b.lands.size());
	memcpy(&iso[kReadme * 2048], "lisez", 5);
	if (!raw) {
		b.bytes = iso;
		return b;
	}
	// Secteurs bruts (MODE1/2352) : 12 octets de synchro, 4 d'en-tête, 2048 de données, 288 de correction
	for (uint32_t s = 0; s < kTotal; s++) {
		std::vector<uint8_t> sec(2352, 0);
		sec[0] = 0;
		for (int i = 1; i < 11; i++)
			sec[i] = 0xFF;
		sec[15] = 1;
		memcpy(&sec[16], &iso[s * 2048], 2048);
		b.bytes.insert(b.bytes.end(), sec.begin(), sec.end());
	}
	return b;
}

static std::string writeTmp(const std::string &name, const std::vector<uint8_t> &bytes) {
	const std::string p = "/tmp/iso_test_" + std::to_string(getpid()) + "_" + name;
	FILE *f = fopen(p.c_str(), "wb");
	fwrite(bytes.data(), 1, bytes.size(), f);
	fclose(f);
	return p;
}

static bool readAll(const std::string &p, std::string &out) {
	FILE *f = fopen(p.c_str(), "rb");
	if (!f)
		return false;
	out.clear();
	char buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, f)) > 0)
		out.append(buf, n);
	fclose(f);
	return true;
}

static void essai(const char *titre, bool raw) {
	printf("%s\n", titre);
	Built b = build("GENERAL.PAK", raw);
	const std::string img = writeTmp(raw ? "raw.bin" : "cd.iso", b.bytes);
	IsoImage im;
	std::string why;
	const IsoResult r = isoOpen(img, im, why);
	check(r == kIsoOk, "l'image s'ouvre");
	check(im.files.size() == 2, "deux fichiers dans le dossier des données (README hors du dossier)");
	check(im.dataBytes == 3010, "leur taille totale");
	const std::string dest = "/tmp/iso_test_" + std::to_string(getpid()) + (raw ? "_raw" : "_cd");
	removeTree(dest);
	std::atomic<float> prog(0.0f);
	std::string got;
	check(isoExtract(im, dest, &prog, nullptr, why) == kIsoOk, "l'extraction réussit");
	check(prog.load() == 1.0f, "l'avancement va à 100 %");
	check(readAll(dest + "/GENERAL.PAK", got) && got == b.general, "GENERAL.PAK identique (sur deux secteurs)");
	check(readAll(dest + "/ENG/LANDS.ENG", got) && got == b.lands, "ENG/LANDS.ENG identique (sous-dossier)");
	check(isoExtract(im, dest, &prog, nullptr, why) != kIsoOk, "jamais par-dessus un dossier existant");
	removeTree(dest);
	unlink(img.c_str());
}

// Compare récursivement les fichiers extraits à un dossier de référence
static void compareTree(const std::string &a, const std::string &ref, const std::string &rel, int &files, int &bad) {
	DIR *d = opendir((ref + rel).c_str());
	if (!d)
		return;
	while (dirent *e = readdir(d)) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		const std::string r = rel + "/" + e->d_name;
		struct stat st;
		stat((ref + r).c_str(), &st);
		if (S_ISDIR(st.st_mode)) {
			compareTree(a, ref, r, files, bad);
			continue;
		}
		std::string x, y;
		files++;
		if (!readAll(a + r, x) || !readAll(ref + r, y) || x != y) {
			bad++;
			printf("  différent : %s\n", r.c_str());
		}
	}
	closedir(d);
}

int main(int argc, char **argv) {
	essai("Image en secteurs de 2048 (GAME.DAT, .iso)", false);
	essai("Image en secteurs bruts de 2352 (.bin)", true);

	printf("Images refusées\n");
	{
		Built b = build("GENERAL.PAK", false);
		b.bytes.resize(b.bytes.size() - 2048);
		const std::string img = writeTmp("court.iso", b.bytes);
		IsoImage im;
		std::string why;
		check(isoOpen(img, im, why) == kIsoTruncated, "une image tronquée (copie incomplète)");
		unlink(img.c_str());
	}
	{
		std::vector<uint8_t> junk(100000);
		for (size_t i = 0; i < junk.size(); i++)
			junk[i] = (uint8_t)(i * 37 + 11);
		const std::string img = writeTmp("rien.iso", junk);
		IsoImage im;
		std::string why;
		check(isoOpen(img, im, why) == kIsoNotIso, "un fichier qui n'est pas un CD");
		unlink(img.c_str());
	}
	{
		Built b = build("OTHER.PAK", false);
		const std::string img = writeTmp("autre.iso", b.bytes);
		IsoImage im;
		std::string why;
		check(isoOpen(img, im, why) == kIsoNoGame, "un CD sans GENERAL.PAK (pas Lands of Lore)");
		unlink(img.c_str());
	}
	{
		Built b = build("GENERAL.PAK", false, "..;1");
		const std::string img = writeTmp("piege.iso", b.bytes);
		IsoImage im;
		std::string why;
		check(isoOpen(img, im, why) == kIsoNotIso, "un nom qui sortirait du dossier (« .. »)");
		unlink(img.c_str());
	}

	printf("Quelle image choisir (1.7.2)\n");
	{
		const std::string dir = "/tmp/iso_test_" + std::to_string(getpid()) + "_choix";
		mkdir(dir.c_str(), 0700);
		auto put = [&](const char *n, const std::vector<uint8_t> &b) {
			FILE *f = fopen((dir + "/" + n).c_str(), "wb");
			fwrite(b.data(), 1, b.size(), f);
			fclose(f);
		};
		bool dat = true;
		check(isoPickImage(dir, 1000, dat).empty() && !dat, "aucune image : rien");
		put("a.bin", std::vector<uint8_t>(60000, 7));
		check(isoPickImage(dir, 1000, dat) == dir + "/a.bin" && !dat, "un seul .bin, même mauvais : lui (pour son message)");
		put("b.iso", build("GENERAL.PAK", false).bytes);
		check(isoPickImage(dir, 1000, dat) == dir + "/b.iso" && !dat, "un mauvais .bin ne cache pas la bonne image ; pas à effacer");
		put("game.dat", build("GENERAL.PAK", false).bytes);
		check(isoPickImage(dir, 1000, dat) == dir + "/game.dat" && dat, "GAME.DAT d'abord, et c'est lui qu'on efface");
		check(isoPickImage(dir, 1000000, dat).empty(), "trop petits : rien");
		removeTree(dir);
	}

	if (argc >= 3) {
		printf("Vraie image : %s\n", argv[1]);
		IsoImage im;
		std::string why;
		const IsoResult r = isoOpen(argv[1], im, why);
		check(r == kIsoOk, "l'image s'ouvre");
		printf("  volume %s, %zu fichiers, %.1f Mo de données\n", im.volumeName.c_str(), im.files.size(), im.dataBytes / 1048576.0);
		const std::string dest = "/tmp/iso_test_" + std::to_string(getpid()) + "_vrai";
		removeTree(dest);
		std::atomic<float> prog(0.0f);
		check(isoExtract(im, dest, &prog, nullptr, why) == kIsoOk, "l'extraction réussit");
		int files = 0, bad = 0;
		compareTree(dest, argv[2], "", files, bad);
		printf("  %d fichiers de référence comparés\n", files);
		check(files > 0 && bad == 0, "chaque fichier identique à la référence, octet pour octet");
		removeTree(dest);
	}
	printf(failures ? "%d ÉCHEC(S)\n" : "TOUT EST BON\n", failures);
	return failures ? 1 : 0;
}

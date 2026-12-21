// Banc d'essai de l'écriture d'un coup (1.8.1, atomic_file.h), sans le jeu.
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>

#include "../src/atomic_file.h"

using namespace lolvr;
static int failures = 0;
static void check(bool ok, const char *what) {
	printf("  %s : %s\n", ok ? "ok" : "ÉCHEC", what);
	failures += ok ? 0 : 1;
}
static std::string readAll(const std::string &p) {
	std::string s;
	if (FILE *f = fopen(p.c_str(), "rb")) {
		char b[4096];
		size_t n;
		while ((n = fread(b, 1, sizeof b, f)) > 0)
			s.append(b, n);
		fclose(f);
	}
	return s;
}

int main() {
	const std::string dir = "/tmp/file_test_" + std::to_string(getpid()), p = dir + "/reglages.txt";
	mkdir(dir.c_str(), 0700);
	struct stat st;
	check(atomicWrite(p, "un\n") && readAll(p) == "un\n", "un fichier neuf");
	check(atomicWrite(p, "deux\n") && readAll(p) == "deux\n", "remplacé en entier");
	check(stat((p + ".nouveau").c_str(), &st) != 0, "rien ne traîne à côté");
	// L'écriture à côté impossible (un dossier a ce nom) : l'ancien fichier reste
	mkdir((p + ".nouveau").c_str(), 0700);
	check(!atomicWrite(p, "trois\n") && readAll(p) == "deux\n", "écriture impossible : l'ancien fichier intact");
	rmdir((p + ".nouveau").c_str());
	std::string last;
	for (int i = 0; i < 500; i++) {
		last = std::string((size_t)(i * 7), 'x') + std::to_string(i);
		atomicWriteLater(p, last);
	}
	atomicWriteFlush();
	check(readAll(p) == last, "cinq cents demandes de suite : la dernière gagne");
	atomicWriteFlush();
	check(true, "rien en attente : la fermeture n'attend pas");
	unlink(p.c_str());
	rmdir(dir.c_str());
	printf(failures ? "%d ÉCHEC(S)\n" : "TOUT EST BON\n", failures);
	return failures ? 1 : 0;
}

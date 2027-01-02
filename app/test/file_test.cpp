// Banc d'essai de l'écriture d'un coup (1.8.1, atomic_file.h), sans le jeu.
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>

#include "../src/atomic_file.h"
#include "../src/bug_marker.h"
#include "../src/wrist_arrival.h"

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

// L'objet arrivé au poignet (billet 49) : rien au chargement, une fois quand il arrive pour de bon.
static void arrivals() {
	const double dt = 1.0 / 72.0;
	{
		WristArrival a;
		int felt = 0;
		// Le titre, puis la partie « commencée » avant que le moteur dise ce que le groupe possède
		for (int i = 0; i < 72 * 30; i++) {
			const double t = i * dt;
			const bool started = t > 2.0, known = t > 2.5;
			if (a.update(t, started, started && known, false, known ? 7 : 0, 7)) {
				felt++;
				a.fresh = false;
			}
		}
		check(felt == 0, "chargement : aucune vibration pour ce que le groupe a déjà");
		felt = 0;
		for (int i = 0; i < 72 * 5; i++)
			if (a.update(40.0 + i * dt, true, true, false, i > 72 ? 15 : 7, 15)) {
				felt++;
				a.fresh = false;
			}
		check(felt == 1, "un objet reçu pendant la partie : annoncé une fois");
		felt = 0;
		// Un autre chargement pendant la partie, qui rend un objet de plus
		for (int i = 0; i < 72 * 8; i++) {
			const double t = 60.0 + i * dt;
			if (a.update(t, true, true, t >= 60.5 && t < 63.5, t > 60.5 ? 31 : 15, 31)) {
				felt++;
				a.fresh = false;
			}
		}
		check(felt == 0, "chargement pendant la partie : aucune vibration");
	}
	{
		WristArrival a; // une partie neuve : rien, puis l'atlas
		int felt = 0;
		for (int i = 0; i < 72 * 30; i++) {
			const double t = i * dt;
			if (a.update(t, t > 1.0, t > 1.5, false, t > 20.0 ? 2 : 0, 7)) {
				felt++;
				a.fresh = false;
			}
		}
		check(felt == 1, "partie neuve : l'atlas reçu est annoncé une fois");
	}
}

// Le geste « bug » : joué image par image (72 par seconde) ; compte les paquets demandés.
template <class F> static int marks(double seconds, F hands) {
	BugMarker m;
	int fired = 0;
	for (int i = 0; i < (int)(seconds * 72.0); i++) {
		bool both = false, quiet = true, free = true;
		hands(i / 72.0, both, quiet, free);
		fired += m.update(i / 72.0, both, quiet, free) == BugMarker::kFire ? 1 : 0;
	}
	return fired;
}

static void marker() {
	check(marks(5, [](double t, bool &b, bool &, bool &) { b = t > 1 && t < 2.2; }) == 1, "geste : deux poignées une seconde, un paquet");
	check(marks(9, [](double t, bool &b, bool &, bool &) { b = t > 1; }) == 1, "geste : tenues longtemps, un seul paquet");
	check(marks(5, [](double t, bool &b, bool &, bool &) { b = t > 1 && t < 1.8; }) == 0, "geste : trop court, rien");
	check(marks(5, [](double t, bool &b, bool &q, bool &) { b = t > 1; q = t < 1.5; }) == 0, "geste : une attaque ou un pas pendant, rien");
	check(marks(9, [](double t, bool &b, bool &q, bool &) { b = t > 1; q = t > 3; }) == 0, "geste : poignées déjà serrées en marchant, rien");
	check(marks(9, [](double t, bool &b, bool &, bool &f) { b = t > 1; f = t > 3; }) == 0, "geste : un paquet encore en cours, rien");
	check(marks(10, [](double t, bool &b, bool &, bool &) { b = (t > 1 && t < 3) || (t > 4 && t < 6); }) == 2, "geste : refait, un second paquet");
}

int main() {
	arrivals();
	marker();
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

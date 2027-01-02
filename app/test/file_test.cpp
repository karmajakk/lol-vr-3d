// Banc d'essai de l'écriture d'un coup (1.8.1, atomic_file.h), sans le jeu.
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>

#include <cstring>
#include "../src/atomic_file.h"
#include "../src/bug_marker.h"
#include "../src/devtools.h"
#include "../src/test_cards.h"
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

// L'écran du jeu redessiné dans la photo d'un œil : face à lui, à 2 m, un écran de 2 m sur 1 (le quart du champ en hauteur).
static void photo() {
	const int n = 100;
	std::vector<uint8_t> game = {255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255}; // (rouge, vert / bleu, blanc)
	DevEye eye;
	eye.left = eye.down = -1;
	eye.right = eye.up = 1;
	DevScreen screen;
	screen.center = {0, 0, -2};
	screen.w = 2;
	screen.h = 1;
	for (int curved = 0; curved < 2; curved++) {
		screen.curve = curved ? 2.5f : 0;
		std::vector<uint8_t> rgba((size_t)n * n * 4, 0);
		rgba[(size_t)(60 * n + 40) * 4 + 3] = 255; // (un point du décor devant l'écran)
		devDrawScreen(rgba, n, n, eye, screen, game.data(), 2, 2);
		auto is = [&](int x, int y, int r, int g, int b) { // (y vers le haut, comme glReadPixels)
			const uint8_t *p = &rgba[(size_t)(y * n + x) * 4];
			return p[0] == r && p[1] == g && p[2] == b;
		};
		check(is(35, 55, 255, 0, 0) && is(65, 55, 0, 255, 0) && is(35, 45, 0, 0, 255) && is(65, 45, 255, 255, 255), curved ? "photo : écran courbé à l'endroit" : "photo : écran plat à l'endroit");
		check(is(10, 55, 0, 0, 0) && is(50, 80, 0, 0, 0) && is(40, 60, 0, 0, 0), "photo : rien autour, ni devant le décor");
	}
	const std::vector<uint8_t> wav = devWav({1, -2}, 16000);
	check(wav.size() == 48 && !memcmp(wav.data(), "RIFF", 4) && wav[24] == 0x80 && wav[25] == 0x3e && wav[44] == 1 && wav[46] == 0xfe && wav[47] == 0xff, "voix : un WAV correct");
}

// La fiche « Mon test » : la séance lue, les réponses écrites puis relues, l'ordre, le retour.
static void cards() {
	const std::string text = "# une séance\r\nseance: S1\r\n\r\nbillet: 23\r\nlieu: Tour\r\npartie: 139\r\nquoi: Descendre : lentement\r\nvoir: Des marches\r\nbillet: 50\nquoi: Trier\nbillet: C\nquoi: Joystick";
	TestSession s;
	s.load(text);
	check(s.name == "S1" && s.cards.size() == 3 && s.cards[0].todo == "Descendre : lentement" && s.cards[0].save == "139" && s.cards[2].id == "C", "fiche : la séance lue");
	std::string log = s.line(kTestAlmost, "date\tv");
	s.answer(kTestAlmost);
	check(s.at == 1 && s.left() == 2, "fiche : après une réponse, le test suivant");
	s.browse(1); // (le 50 passé)
	log += s.line(kTestWorks, "date\tv");
	s.answer(kTestWorks);
	check(s.at == 1 && s.left() == 1, "fiche : un test passé revient à la fin");
	s.browse(-1);
	log += s.line(kTestFails, "date\tv") + "S1\t-\tterminé\tdate\n" + "AUTRE\t50\tMarche\tdate\nligne coupée";
	TestSession r;
	r.load(text);
	r.replay(log);
	check(r.cards[0].answer == kTestFails && r.cards[1].answer == kTestNone && r.cards[2].answer == kTestWorks && r.at == 1, "fiche : relancée, la dernière réponse de chaque billet, à cette séance");
	r.answer(kTestWorks);
	check(r.left() == 0, "fiche : tout est répondu");
	r.load("");
	r.replay(log);
	r.browse(1);
	check(r.cards.empty() && r.left() == 0, "fiche : pas de séance");
}

int main() {
	cards();
	arrivals();
	marker();
	photo();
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

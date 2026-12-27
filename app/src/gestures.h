// (Essai) L'attaque et les sorts par gestes de manette, en mode immersif. Le geste ne fait que déclencher ce que les
// boutons font déjà : le jeu décide de tout le reste. Sans dépendance au casque : les essais du banc lui donnent des
// positions inventées (app/test/scene_test.cpp, « gestes »).
#pragma once

#include "vecmath.h"
#include <cmath>
#include <cstdint>

namespace lolvr {

struct GestureInput {
	double now = 0.0;
	int mode = 0;                 // 0 désactivés, 1 petit geste du poignet, 2 geste ample
	Vec3 pos[2];                  // les manettes (0 gauche, 1 droite), leur orientation, la tête
	Quat rot[2] = {{0, 0, 0, 1}, {0, 0, 0, 1}};
	bool valid[2] = {false, false};
	Vec3 head;
	Quat headRot = {0, 0, 0, 1};
	int attackHand = 1;
	bool calm = false;            // en plein donjon, sans scène, menu ni fenêtre tenue
	bool enemyAhead = false;      // un monstre hostile dans la case devant
	bool enemyFar = false;        // ... ou plus loin, en ligne droite, à portée de tir seulement
	uint32_t shooters = 0;        // bit par personnage : il tient un arc, une arbalète...
	bool attackBusy = false;      // la gâchette de cette main sert à autre chose
	int characters = 0, selected = 0;
	uint32_t ready = 0;           // bit par personnage : ni en recharge, ni à terre
	int levels[4] = {0, 0, 0, 0}; // les niveaux du sort choisi que chacun peut lancer
	int lastLevel[4] = {0, 0, 0, 0};
	bool hold[2] = {false, false}; // le bouton du sort de cette main est tenu
};

struct GestureOutput {
	int attack = -1;              // ce personnage frappe
	int cast = -1, castLevel = 0; // celui-ci lance ce niveau
	bool notch = false;           // le niveau vient de changer (une petite vibration)
	bool cancelled = false;       // lumière éteinte sans rien lancer
	bool tapped[2] = {false, false}; // un appui court : le bouton fait ce qu'il fait d'habitude
	int orbHand = -1, orbLevel = 0;  // la lumière du sort : sa main, son niveau (0 : le premier)
	float orbAge = 0.0f;
	int weapon = 0;               // quelqu'un est prêt à frapper le monstre devant : 1 la lame ; 2 plus loin : la flèche
};

class Gestures {
public:
	static constexpr double kTap = 0.22;     // relâché avant : un appui court
	static constexpr double kNotch = 0.55;   // un niveau de plus à chaque cran
	static constexpr double kRest = 0.35;    // au moins cela entre deux coups

	// Le prochain personnage prêt : celui qui est encadré d'abord, puis les suivants, de gauche à droite.
	// Monstre au loin : seulement ceux qui ont une arme qui tire (les autres frapperaient dans le vide).
	static int nextReady(const GestureInput &in, bool magic) {
		const uint32_t able = magic || in.enemyAhead ? in.ready : in.ready & in.shooters;
		for (int k = 0; k < in.characters && k < 4; k++) {
			const int c = (in.selected + k) % in.characters;
			if ((able >> c & 1u) && (!magic || in.levels[c] > 0))
				return c;
		}
		return -1;
	}

	GestureOutput update(const GestureInput &in) {
		GestureOutput out;
		if (in.mode == 0) {
			*this = Gestures();
			return out;
		}
		// Les mains par rapport à la tête (marcher ou se pencher n'est pas un geste). Petit geste : le bout d'une lame de
		// 35 cm, qu'un coup de poignet suffit à lancer ; ample : la manette elle-même.
		Vec3 vel[2] = {{0, 0, 0}, {0, 0, 0}}, moved[2] = {{0, 0, 0}, {0, 0, 0}};
		for (int h = 0; h < 2; h++) {
			if (!in.valid[h]) {
				count[h] = 0;
				continue;
			}
			const Vec3 p = in.pos[h] - in.head + (in.mode == 1 ? rotate(in.rot[h], Vec3{0, 0, -0.35f}) : Vec3{0, 0, 0});
			if (count[h] && (in.now - hist[h][0].t > 0.25 || in.now < hist[h][0].t))
				count[h] = 0; // (le suivi revenu : pas de bond)
			for (int i = kHist - 1; i > 0; i--)
				hist[h][i] = hist[h][i - 1];
			hist[h][0] = {in.now, p};
			count[h] = count[h] < kHist ? count[h] + 1 : kHist;
			vel[h] = since(h, 0.05, true);
			moved[h] = since(h, 0.30, false);
		}
		// Devant : là où l'on regarde, à plat.
		Vec3 f = rotate(in.headRot, Vec3{0, 0, -1});
		f.y = 0.0f;
		const float fl = length(f);
		f = fl > 0.05f ? f * (1.0f / fl) : Vec3{0, 0, -1};

		attack(in, vel[in.attackHand & 1], moved[in.attackHand & 1], f, out);
		spell(in, vel, moved, f, out);
		return out;
	}

private:
	static const int kHist = 40;
	struct Sample {
		double t = 0.0;
		Vec3 p = {0, 0, 0};
	};
	Sample hist[2][kHist];
	int count[2] = {0, 0};
	bool armed = false;
	double slowSince = -1.0, struckAt = -10.0;
	int holdHand = -1, chargeChar = -1, startLevel = 0, shownLevel = -1;
	bool wasHeld[2] = {false, false}, spent[2] = {false, false}, charging = false;
	double heldAt[2] = {0.0, 0.0};

	// Le chemin fait depuis « sec » secondes, ou la vitesse moyenne sur ce temps.
	Vec3 since(int h, double sec, bool speed) const {
		int k = 0;
		while (k + 1 < count[h] && hist[h][0].t - hist[h][k].t < sec)
			k++;
		const double dt = hist[h][0].t - hist[h][k].t;
		if (k == 0 || dt < 1e-3)
			return {0, 0, 0};
		const Vec3 d = hist[h][0].p - hist[h][k].p;
		return speed ? d * (float)(1.0 / dt) : d;
	}

	void attack(const GestureInput &in, Vec3 v, Vec3 d, Vec3 f, GestureOutput &out) {
		const int who = nextReady(in, false);
		out.weapon = !in.calm || who < 0 ? 0 : in.enemyAhead ? 1 : in.enemyFar ? 2 : 0;
		const float speed = length(v), fast = in.mode == 1 ? 2.2f : 1.9f, far = in.mode == 1 ? 0.22f : 0.28f;
		// Réarmé seulement une fois la main ralentie : ramener la main dans le même élan ne frappe pas.
		if (speed < fast * 0.35f) {
			if (slowSince < 0.0)
				slowSince = in.now;
			if (in.now - slowSince > 0.06 && in.now - struckAt > kRest)
				armed = true;
		} else {
			slowSince = -1.0;
		}
		if (!armed || speed < fast || length(d) < far || !in.valid[in.attackHand & 1])
			return;
		// Une tranche de côté, un coup vers le bas, un estoc devant ; ni lever la main, ni la ramener vers soi.
		const float ahead = dot(v, f) / speed, up = v.y / speed;
		if (up > 0.55f || ahead < -0.55f)
			return;
		armed = false; // (dépensé, même si personne n'est prêt : rien n'attend son tour)
		slowSince = -1.0;
		struckAt = in.now;
		if (out.weapon && !in.attackBusy && !in.hold[in.attackHand & 1])
			out.attack = who;
	}

	void spell(const GestureInput &in, const Vec3 *vel, const Vec3 *moved, Vec3 f, GestureOutput &out) {
		for (int h = 0; h < 2; h++) {
			const bool pressed = in.hold[h] && !wasHeld[h], released = !in.hold[h] && wasHeld[h];
			wasHeld[h] = in.hold[h];
			if (pressed) {
				heldAt[h] = in.now;
				spent[h] = false;
				if (in.calm && holdHand < 0) {
					holdHand = h;
					chargeChar = nextReady(in, true);
					const int n = chargeChar >= 0 ? in.levels[chargeChar] : 0;
					startLevel = chargeChar >= 0 ? (in.lastLevel[chargeChar] < n ? in.lastLevel[chargeChar] : n - 1) : 0;
					shownLevel = startLevel;
				}
			}
			if (holdHand != h) {
				if (released && in.now - heldAt[h] < kTap)
					out.tapped[h] = !spent[h];
				continue;
			}
			const double age = in.now - heldAt[h];
			const bool able = chargeChar >= 0 && in.calm && in.levels[chargeChar] > 0 && (in.ready >> chargeChar & 1u);
			const float push = dot(vel[h], f), reach = dot(moved[h], f), fast = in.mode == 1 ? 1.3f : 1.5f;
			const bool thrown = able && age > 0.12 && push > fast && reach > (in.mode == 1 ? 0.10f : 0.16f) && push > 0.6f * length(vel[h]);
			int level = shownLevel;
			if (able) {
				const int n = in.levels[chargeChar], steps = age > kTap ? (int)((age - kTap) / kNotch) : 0;
				level = (startLevel + steps) % n; // (après le plus haut, on repart du premier)
			}
			charging = able && age > kTap;
			if (thrown) {
				out.cast = chargeChar;
				out.castLevel = level;
				spent[h] = true; // (le relâcher ensuite n'est pas un appui court)
				armed = false;   // (ni son élan, un coup)
				struckAt = in.now;
				end();
			} else if (released) {
				if (age < kTap)
					out.tapped[h] = true;
				else
					out.cancelled = able;
				end();
			} else if (charging) {
				out.notch = level != shownLevel || out.notch;
				out.orbHand = h;
				out.orbLevel = level;
				out.orbAge = (float)(age - kTap);
				shownLevel = level;
			}
		}
	}

	void end() {
		holdHand = -1;
		chargeChar = -1;
		charging = false;
	}
};

} // namespace lolvr

// (1.28) Le bouton de la magie tenu : les niveaux du sort s'ouvrent à l'appui, montent un à un tant qu'on le tient, et
// lâcher lance celui qui est en surbrillance. Un appui court les laisse ouverts, comme avant. Sans dépendance au casque :
// essayé sur PC (app/test/scene_test.cpp, « B tenu »).
#pragma once

#include <algorithm>

namespace lolvr {

struct SpellHoldOutput {
	int level = -1;    // le niveau à mettre en surbrillance (0 : le premier), -1 : rien à changer
	bool step = false; // il vient de changer (une petite vibration)
	bool cast = false; // lâché : le lancer
};

class SpellHold {
public:
	static constexpr double kStart = 0.30; // tenu depuis ce temps : ce n'est plus un appui court ; niveau 1
	static constexpr double kStep = 0.40;  // un niveau de plus : le 4e est là après 1,5 s (1.33 ; avant 0,28 : un peu trop vite)

	// opened : cet appui vient d'ouvrir les niveaux. menu : à qui ils sont (-1 : fermés). levels : ceux qu'il peut lancer.
	SpellHoldOutput update(double now, bool down, bool opened, int menu, int levels) {
		SpellHoldOutput o;
		if (opened) {
			from_ = now;
			level_ = -1;
			seen_ = false;
		}
		if (from_ < 0.0)
			return o;
		if (menu >= 0)
			seen_ = true;
		else if (seen_ || !down) { // (refermés par Y ou par le jeu, ou jamais ouverts : rien à lancer)
			from_ = -1.0;
			return o;
		}
		if (!down) {
			o.cast = level_ >= 0;
			o.level = level_;
			from_ = -1.0;
			return o;
		}
		if (menu >= 0 && levels > 0 && now - from_ >= kStart) {
			if (level_ < 0)
				since_ = now;
			const int l = std::min(levels - 1, (int)((now - since_) / kStep + 1e-6)); // (au plus haut, il y reste)
			o.step = l != level_;
			o.level = level_ = l;
		}
		return o;
	}
	void cancel() { from_ = -1.0; }

private:
	double from_ = -1.0, since_ = 0.0;
	int level_ = -1;
	bool seen_ = false;
};

} // namespace lolvr

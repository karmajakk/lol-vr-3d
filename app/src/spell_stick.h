// (1.28.2) Les niveaux d'un sort ouverts : le joystick droit, vers le haut ou le bas, change de ligne. Sans dépendance au
// casque : essayé sur PC (app/test/scene_test.cpp, « niveau du sort »).
#pragma once

#include <cmath>

namespace lolvr {

class SpellStick {
public:
	// Les niveaux fermés. held : le joystick est poussé (il devra repasser par le centre avant de compter).
	void reset(bool held) {
		wait_ = held;
		dir_ = 0;
	}
	// 1 : la ligne d'en dessous, -1 : celle d'au-dessus, 0 : rien. Gardé poussé, il recommence.
	int update(double now, float x, float y) {
		if (sqrtf(x * x + y * y) < 0.25f)
			wait_ = false;
		const float a = fabsf(y);
		if (a < (dir_ ? 0.35f : 0.55f) || (!dir_ && a <= fabsf(x))) {
			dir_ = 0;
			return 0;
		}
		if (wait_)
			return 0;
		const int d = y < 0.0f ? 1 : -1;
		if (d != dir_) {
			dir_ = d;
			next_ = now + 0.45;
			return d;
		}
		if (now < next_)
			return 0;
		next_ = now + 0.30;
		return d;
	}

private:
	bool wait_ = false;
	int dir_ = 0;
	double next_ = 0.0;
};

} // namespace lolvr

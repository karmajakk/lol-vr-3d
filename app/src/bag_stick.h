// Le sac ouvert sur une seule colonne : le joystick droit, à gauche ou à droite, montre la voisine tant qu'on vise le sac. Sans
// dépendance au casque : essayé sur PC (app/test/scene_test.cpp, « colonne au joystick »).
#pragma once

#include <cmath>

namespace lolvr {

// Une poussée partie du centre pendant qu'on vise le sac est au sac jusqu'au retour au centre, même si le doigt le quitte entre-temps :
// elle ne fait jamais tourner le groupe. Partie d'ailleurs (un virage tenu qui passe sur le sac), elle reste au groupe.
class BagStick {
public:
	// 1 : vers la droite, -1 : vers la gauche, 0 : rien. Une seule colonne par poussée.
	int update(float x, float y, bool aimed) {
		const float r = sqrtf(x * x + y * y);
		if (r < 0.25f) {
			centred_ = true;
			owns_ = spent_ = stepped_ = false;
			return 0;
		}
		if (centred_) {
			centred_ = false;
			owns_ = aimed;
		}
		if (!owns_ || spent_)
			return 0;
		if (fabsf(y) > 0.6f && fabsf(y) >= fabsf(x)) { // (demi-tour, ou utiliser l'objet : ils gardent leur geste)
			spent_ = true;
			return 0;
		}
		if (fabsf(x) < 0.6f || fabsf(x) <= fabsf(y))
			return 0;
		spent_ = stepped_ = true;
		return x > 0.0f ? 1 : -1;
	}
	bool owns() const { return owns_; }                // ni virage
	bool stepped() const { return owns_ && stepped_; } // … ni demi-tour : la colonne a changé
	void drop() { // (le joystick règle autre chose : il devra repasser par le centre)
		centred_ = owns_ = false;
	}

private:
	bool centred_ = false, owns_ = false, spent_ = false, stepped_ = false;
};

} // namespace lolvr

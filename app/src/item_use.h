// (1.30) Se servir de l'objet en main : la gâchette gardée sur un personnage, ou le joystick droit poussé vers le haut. Sans
// dépendance au casque : essayé sur PC (app/test/scene_test.cpp, « objet en main »).
#pragma once

#include <cmath>

namespace lolvr {

// La gâchette sur un personnage, un objet utilisable en main. Un clic bref garde son rôle (la fiche) ; gardée, un cercle se
// remplit, puis l'objet sert. Relâchée entre les deux, ou le personnage quitté du doigt : rien.
class ItemHold {
public:
	enum Result { kNone = 0, kClick, kUse, kCancel };
	static constexpr double kClickMax = 0.20, kFull = 0.35, kShow = 0.12;

	bool active() const { return state_ != kIdle; } // (jusqu'à ce que la gâchette soit relâchée)
	int target() const { return target_; }
	void start(int character, double now) {
		state_ = kHolding;
		target_ = character;
		since_ = now;
	}
	void reset() { state_ = kIdle; }
	// character : celui que vise le doigt en ce moment (-1 : aucun) ; usable : l'objet est encore là
	Result update(double now, bool down, int character, bool usable) {
		if (state_ == kIdle)
			return kNone;
		if (!down) {
			const bool click = state_ == kHolding && now - since_ < kClickMax && character == target_;
			state_ = kIdle;
			return click ? kClick : kCancel;
		}
		if (state_ != kHolding)
			return kNone;
		if (character != target_ || !usable) {
			state_ = kDone;
			return kCancel;
		}
		if (now - since_ < kFull)
			return kNone;
		state_ = kDone;
		return kUse;
	}
	// Le cercle : 0 rien, 1 plein
	float progress(double now) const {
		if (state_ != kHolding || now - since_ < kShow)
			return 0.0f;
		const float t = (float)((now - since_) / kFull);
		return t > 1.0f ? 1.0f : t;
	}

private:
	enum State { kIdle, kHolding, kDone } state_ = kIdle;
	int target_ = -1;
	double since_ = 0.0;
};

// Le joystick vers le haut : une poussée franche, bien droite, partie du centre ; une seule fois par poussée. Passé de côté
// (un virage) ou resté à mi-course, il doit revenir au centre.
class StickUp {
public:
	bool update(double now, float x, float y, bool allowed) {
		const float r = sqrtf(x * x + y * y);
		if (r < 0.25f) {
			armed_ = true;
			left_ = -1.0;
			return false;
		}
		if (left_ < 0.0)
			left_ = now;
		if (!allowed || fabsf(x) > 0.45f || y < -0.25f || now - left_ > 0.30)
			armed_ = false;
		if (!armed_ || y < 0.80f || fabsf(x) > 0.40f * y)
			return false;
		armed_ = false;
		return true;
	}

private:
	bool armed_ = false;
	double left_ = -1.0;
};

} // namespace lolvr

// lol-vr-3d — bug_marker.h
// Le geste « bug » de l'application d'essai : les deux poignées serrées une seconde, sans toucher aux gâchettes ni aux
// joysticks. Rien ici ne dépend d'Android : app/test/file_test.cpp l'essaie sur PC.
#pragma once

namespace lolvr {

const double kMarkHold = 1.0;

class BugMarker {
public:
	enum Event { kNone, kStart, kCancel, kFire };
	// both : les deux poignées enfoncées ; quiet : gâchettes et joysticks au repos ; free : un paquet peut commencer.
	Event update(double now, bool both, bool quiet, bool free) {
		if (!both) {
			// (une main peut lâcher un instant avant l'autre : il faut avoir desserré pour recommencer)
			const bool was = since_ >= 0.0;
			since_ = -1.0;
			spent_ = false;
			return was ? kCancel : kNone;
		}
		if (spent_)
			return kNone;
		if (since_ < 0.0) {
			if (!quiet || !free) { // (serrées en se battant ou en marchant : ce n'est pas le geste)
				spent_ = true;
				return kNone;
			}
			since_ = now;
			return kStart;
		}
		if (!quiet) {
			since_ = -1.0;
			spent_ = true;
			return kCancel;
		}
		if (now - since_ >= kMarkHold) {
			since_ = -1.0;
			spent_ = true;
			return kFire;
		}
		return kNone;
	}

private:
	double since_ = -1.0;
	bool spent_ = false;
};

} // namespace lolvr

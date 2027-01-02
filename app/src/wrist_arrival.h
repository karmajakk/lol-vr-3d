// lol-vr-3d — wrist_arrival.h
// Une petite règle sans rien d'Android ni du jeu : app/test/file_test.cpp l'essaie sur PC.
#pragma once

namespace lolvr {

// La boussole, l'atlas ou la lanterne vient d'arriver au poignet : à faire sentir, sauf au chargement d'une partie, qui
// les a déjà. (Billet 49 : trois vibrations à chaque chargement. La partie est « commencée » une image avant que le
// moteur dise ce que le groupe possède ; l'atlas semblait alors tout juste reçu, et la vibration partait 3 s plus tard.
// Cause déduite du code et rejouée hors du jeu, pas encore confirmée dans le casque.)
struct WristArrival {
	int seen = -1;           // ce que le groupe avait à l'image d'avant
	bool live = false;       // la partie chargée a montré son donjon
	bool fresh = false;      // un objet arrivé, pas encore annoncé
	double quietUntil = 0.0; // pendant et juste après un chargement : rien de neuf
	// Vrai tant qu'une arrivée attend d'être annoncée. mask : les objets à annoncer.
	bool update(double now, bool started, bool inDungeon, bool justLoaded, int has, int mask) {
		if (!started)
			live = false;
		else if (inDungeon)
			live = true;
		if (!live || justLoaded)
			quietUntil = now + 3.0;
		if (now < quietUntil)
			fresh = false;
		else if (seen >= 0 && (has & ~seen & mask))
			fresh = true;
		seen = started ? has : -1;
		return fresh;
	}
};

} // namespace lolvr

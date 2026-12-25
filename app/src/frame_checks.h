// lol-vr — de petites questions posées à l'image du jeu et aux murs, sans dessin ni casque : elles se
// testent sur PC (scene_test).
#pragma once

#include <stdint.h>
#include <string.h>
#include <vector>

namespace lolvr {

// (1.9.3) La fenêtre du menu du jeu annoncée par le moteur (sa place : x sur 9 bits, y sur 7, largeur sur 9,
// demi-hauteur sur 7) est-elle vraiment dessinée dans son image ? Son bord du haut et celui de gauche sont d'une
// seule couleur : 98 % des pixels au moins, contre 24 % au plus quand on y voit le donjon.
inline bool menuDrawn(const std::vector<uint8_t> &rgba, int fw, int fh, uint32_t rect) {
	const int x0 = rect & 511, y0 = (rect >> 9) & 127, w = (rect >> 16) & 511, h = (int)((rect >> 25) & 127) * 2;
	if (fw < 320 || fh < 200 || rgba.size() < (size_t)fw * fh * 4 || w < 16 || h < 16 || x0 + w > 320 || y0 + h > 200)
		return true; // (rien à vérifier)
	auto edge = [&](int n, bool row) {
		// la couleur la plus fréquente du bord (celle qui l'emporte, puis son compte)
		uint32_t best = 0;
		int votes = 0, count = 0;
		auto at = [&](int i) {
			const int x = row ? x0 + i : x0, y = row ? y0 : y0 + i;
			uint32_t c = 0;
			memcpy(&c, &rgba[((size_t)(y * fh / 200) * fw + (size_t)(x * fw / 320)) * 4], 3);
			return c;
		};
		for (int i = 0; i < n; i++) {
			const uint32_t c = at(i);
			if (votes == 0)
				best = c;
			votes += c == best ? 1 : -1;
		}
		for (int i = 0; i < n; i++)
			count += at(i) == best ? 1 : 0;
		return count * 10 >= n * 7;
	};
	return edge(w, true) && edge(h, false);
}

// (1.12.1) De combien de quarts de tour (vers la droite : +) le groupe doit tourner pour regarder de nouveau droit
// devant le joueur. Un mur de côté cliqué le tourne sans bouger le monde : partyYaw suit, frontYaw reste.
inline int quartersToFront(float partyFacing, float front) {
	float a = partyFacing - front;
	while (a > 3.14159265f) a -= 6.2831853f;
	while (a < -3.14159265f) a += 6.2831853f;
	const float q = a / 1.5707963f;
	return (int)(q < 0.0f ? q - 0.5f : q + 0.5f);
}

} // namespace lolvr

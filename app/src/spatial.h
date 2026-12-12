// lol-vr-3d — son 3D : les bruitages que le jeu joue depuis une case du donjon (un monstre, une porte,
// un levier) sont placés autour du joueur, là où se trouve cette case, avec un rendu binaural (HRTF)
// et un son étouffé derrière un mur. Le jeu les mélange à part (patches/0003, audio/mixer.cpp) quand
// le réglage est actif ; OpenAL Soft (chargé à la demande, libopenal.so) les rend en stéréo, que l'on
// ajoute au son du jeu. Le volume reste celui que le jeu a choisi (la distance, les murs) : seule la
// direction (et l'étouffement) vient d'ici.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "vecmath.h"

namespace lolvr {

const int kSpatialSlots = 6; // (comme le cœur : six bruitages à la fois)

class Spatial {
public:
	static Spatial &get();

	// --- Fil d'affichage ---
	// Active ou coupe le rendu ; la première fois, charge OpenAL Soft (faux s'il n'est pas là).
	bool setEnabled(bool on, int sampleRate);
	bool enabled() const;
	void setListener(Vec3 pos, Quat rot);
	// Une source : sa place (monde, mètres) et son étouffement (0 dégagée .. 1 derrière un mur).
	void setSource(int slot, bool active, Vec3 pos, float occlusion);

	// --- Fil audio ---
	// Ajoute à `out` (stéréo 16 bits) le rendu des bruitages `slots` (kSpatialSlots échantillons
	// mono par trame), avec un petit retard fixe (quelques millisecondes).
	void process(int16_t *out, const int16_t *slots, size_t frames);

private:
	Spatial() = default;
};

} // namespace lolvr

// lol-vr-3d — le donjon en 3D : ce que partagent dungeon_textures.cpp et dungeon_mesh.cpp.
// (1.6 : dungeon_data.cpp découpé — dungeon_textures.cpp : les dessins du jeu changés en textures ;
// dungeon_mesh.cpp : la géométrie, les cases pleines, la visée dans le donjon. Voir dungeon_data.h.)
#pragma once

#include "dungeon_data.h"

namespace lolvr {
namespace dungeonimpl {

inline float clampDepth(float r) {
	return r < 1.0f ? 1.0f : r > 3.0f ? 3.0f : r;
}

// Un type fait d'un seul dessin, sans mur : un objet au milieu de la case (fontaine, statue,
// buisson...), qu'on contourne ou qu'on voit à travers, ou une image qui couvre tout le côté
// (l'entrée d'une autre région, une maison au bout du chemin) et ferme la case.
inline bool isPictureType(const DungeonGfx &g, uint8_t t) {
	return !(g.wallFlags[t] & 0x89);
}

// Un mur invisible : ni dessin ni image pour le moteur. Le jeu n'en dessine rien (des cases de
// forêt qu'on traverse, comme le passage au sud du niveau 3).
inline bool invisibleWall(const DungeonGfx &g, uint8_t t) {
	// Plus généralement, tout type sans page de murs ni dessin du moteur : le jeu n'en dessine rien
	// (le type 255 au bord du niveau 14, une barrière invisible devant une salle au niveau 12).
	if (!t || g.vmpMap[t] || !g.wallSlot)
		return false;
	const int slot = g.wallSlot[t];
	if (slot < 0)
		return true;
	// un dessin capturé, mais vide
	if (!g.wallAlpha || slot >= g.wallSlots)
		return false;
	const uint8_t *al = g.wallAlpha + (size_t)slot * kDunTexSize * kDunWallRows;
	for (int i = 0; i < kDunTexSize * kDunWallRows; i++)
		if (al[i])
			return false;
	return true;
}

inline bool hasSolidWall(const DungeonGfx &g, uint8_t t) {
	if (t == 0 || (g.wallFlags[t] & 8) || invisibleWall(g, t))
		return false;
	if (g.wallSlot && g.wallSlot[t] >= 0 && !g.vmpMap[t]) {
		if (!isPictureType(g, t))
			return false;
		// Un dessin posé sur le sol (le wagonnet d'une mine) : un objet au milieu de la case, pas un mur.
		if (g.wallAlpha && g.wallSlot[t] < g.wallSlots) {
			const uint8_t *al = g.wallAlpha + (size_t)g.wallSlot[t] * kDunTexSize * kDunWallRows;
			for (int i = 88 * kDunTexSize; i < kDunWallRows * kDunTexSize; i++)
				if (al[i])
					return false;
		}
		// Un dessin seulement sous l'horizon (rails d'une mine, dalle) : quelque chose au sol, pas un
		// mur ; la case reste un passage (sinon ni sol ni plafond : un trou dans la vue).
		const int slot = g.wallSlot[t];
		if (g.wallAlpha && slot < g.wallSlots) {
			const uint8_t *al = g.wallAlpha + (size_t)slot * kDunTexSize * kDunWallRows;
			for (int i = 0; i < 62 * kDunTexSize; i++)
				if (al[i])
					return true;
			for (int i = 62 * kDunTexSize; i < kDunWallRows * kDunTexSize; i++)
				if (al[i])
					return false;
		}
		return true;
	}
	return true;
}


// (1.36, dungeon_stairs.cpp) Un escalier dont on connaît l'étage au bout : dessiné, ou un mur (ses autres côtés), ou rien de fait.
enum { kStairsNone = 0, kStairsWall, kStairsDrawn };

} // namespace dungeonimpl
int drawStairway(const uint8_t *walls, const DungeonGfx &g, const DungeonTextures &tex, std::vector<DungeonVertex> &out, int b, int k, float fx, float fz, float shade0);

} // namespace lolvr

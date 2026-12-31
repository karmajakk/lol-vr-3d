// lol-vr-3d — le donjon en 3D : la géométrie (murs, sols, plafonds, escaliers), les cases pleines et la
// visée dans le donjon. Les textures : dungeon_textures.cpp. Voir dungeon_data.h.
#include "dungeon_internal.h"
#include "vecmath.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <algorithm>

namespace lolvr {

using namespace dungeonimpl;

std::vector<FootBand> footBands(const DungeonTextures &tex, int type, int c0, int c1) {
	const bool plane = tex.planeDepth[type] > 0.0f;
	const float whole = plane ? tex.planeFoot[type] : (float)kDunWallRows / kDunTexSize;
	auto foot = [&](int c) {
		if (c < 0 || c >= kDunTexSize || !tex.planeColFoot[type][c])
			return whole;
		const float f = (float)tex.planeColFoot[type][c] / kDunTexSize;
		return !plane || (f > tex.planeTop[type] + 0.2f && f < whole) ? f : whole;
	};
	std::vector<FootBand> out;
	for (int x = c0; x < c1;) {
		const float vf = foot(x);
		int e = x + 1;
		while (e < c1 && fabsf(foot(e) - vf) * kDunTexSize <= 1.5f)
			e++;
		out.push_back({x, e, vf});
		x = e;
	}
	return out;
}

bool isSolidBlock(const uint8_t *walls, int block, const DungeonGfx &gfx) {
	const uint8_t *w = walls + (block & 1023) * 4;
	for (int k = 0; k < 4; k++)
		if (!hasSolidWall(gfx, w[k]))
			return false;
	return true;
}

bool isHoldBlock(const uint8_t *walls, int block, const DungeonGfx &gfx) {
	// Une case où l'on peut se tenir n'a pas de mur à elle (les murs qui la bordent appartiennent aux
	// cases voisines). Si l'un de ses côtés porte un mur dessiné, c'est que le groupe vient de le
	// franchir : porte d'une boutique, image d'une autre région. Un faux mur qu'on traverse (le jeu y
	// montre les objets : drapeau 0x80) reste un passage.
	const uint8_t *w = walls + (block & 1023) * 4;
	for (int k = 0; k < 4; k++)
		if (hasSolidWall(gfx, w[k]) && !(gfx.wallFlags[w[k]] & 0x80))
			return true;
	return false;
}

int stairsMainBlock(const LolvrStairs *stairs, int count, int party) {
	static const int dx[4] = {0, 1, 0, -1}, dz[4] = {-1, 0, 1, 0};
	int best = -1, bestD = 1 << 30;
	for (int i = 0; i < count; i++) {
		// (de la case devant ses marches ; sur les marches mêmes, tout près aussi)
		const int x = (stairs[i].block & 31) - dx[stairs[i].toDir & 3] - (party & 31), y = (stairs[i].block >> 5) - dz[stairs[i].toDir & 3] - (party >> 5);
		if (x * x + y * y < bestD) {
			bestD = x * x + y * y;
			best = stairs[i].block;
		}
	}
	return best;
}

int stairsSideBlock(const uint8_t *walls, const DungeonTextures &tex, int block) {
	static const int off[4] = {-32, 1, 32, -1};
	if (block < 0 || tex.baseWallLayer < 0 || tex.floorLayer < 0)
		return -1;
	for (int k = 0; k < 4; k++) {
		const int nb = block + off[k];
		if (nb < 0 || nb >= 1024 || (k == 1 && (block & 31) == 31) || (k == 3 && (block & 31) == 0))
			continue;
		const uint8_t t = walls[nb * 4 + ((k + 2) & 3)];
		if (t && tex.stairsHole[t][2] >= 1.0f)
			return block;
	}
	return -1;
}

void buildDungeonMesh(const uint8_t *walls, const DungeonGfx &g, const DungeonTextures &tex, std::vector<DungeonVertex> &out, int viewDir, int viewBlock) {
	out.clear();
	if (!walls || !g.vmpMap || !g.wallFlags)
		return;
	const float S = kBlockSize, H = kWallHeight, vBottom = (float)kDunWallRows / kDunTexSize;
	auto put = [&](float x, float y, float z, float u, float v, float layer, float shade) {
		DungeonVertex dv;
		dv.pos[0] = x; dv.pos[1] = y; dv.pos[2] = z;
		dv.uvl[0] = u; dv.uvl[1] = v; dv.uvl[2] = layer;
		dv.shade = shade;
		out.push_back(dv);
	};
	// Quad a-b-c-d, sens trigonométrique vu de face (twoSided : visible des deux côtés).
	auto quad = [&](const float *a, const float *b, const float *c, const float *d, float layer, float shade, bool twoSided = false) {
		put(a[0], a[1], a[2], a[3], a[4], layer, shade);
		put(b[0], b[1], b[2], b[3], b[4], layer, shade);
		put(c[0], c[1], c[2], c[3], c[4], layer, shade);
		put(a[0], a[1], a[2], a[3], a[4], layer, shade);
		put(c[0], c[1], c[2], c[3], c[4], layer, shade);
		put(d[0], d[1], d[2], d[3], d[4], layer, shade);
		if (twoSided) {
			put(a[0], a[1], a[2], a[3], a[4], layer, shade);
			put(c[0], c[1], c[2], c[3], c[4], layer, shade);
			put(b[0], b[1], b[2], b[3], b[4], layer, shade);
			put(a[0], a[1], a[2], a[3], a[4], layer, shade);
			put(d[0], d[1], d[2], d[3], d[4], layer, shade);
			put(c[0], c[1], c[2], c[3], c[4], layer, shade);
		}
	};
	// Une image de mur (128 x 96, horizon au milieu) dressée verticalement : centre au sol (cx, cz),
	// tournée vers n, agrandie de `scale` autour de la hauteur des yeux du jeu (mi-hauteur).
	auto upright = [&](float cx, float cz, float nx, float nz, float layer, float shade, float scale, bool twoSided) {
		float rx = nz, rz = -nx;
		float hw = S * 0.5f * scale, y0 = H * 0.5f - H * 0.5f * scale, y1 = H * 0.5f + H * 0.5f * scale;
		float bl[5] = {cx - rx * hw, y0, cz - rz * hw, 0.0f, vBottom};
		float br[5] = {cx + rx * hw, y0, cz + rz * hw, 1.0f, vBottom};
		float tr[5] = {cx + rx * hw, y1, cz + rz * hw, 1.0f, 0.0f};
		float tl[5] = {cx - rx * hw, y1, cz - rz * hw, 0.0f, 0.0f};
		quad(bl, br, tr, tl, layer, shade, twoSided);
	};
	static const int dx[4] = {0, 1, 0, -1}, dz[4] = {-1, 0, 1, 0};
	// Comme dans les jeux de l'époque, les murs est-ouest sont un peu plus sombres.
	static const float faceShade[4] = {1.0f, 0.82f, 1.0f, 0.82f};
	// Dehors aussi, un plafond tiré de l'image de fond du jeu (les cimes des arbres) : le ciel d'une
	// grande boîte autour du niveau ne rendait pas bien.
	const bool sky = false;

	// Le plan du jeu est une suite de 1024 cases : à l'est de la dernière colonne vient la première
	// de la rangée suivante, au nord de la première rangée la dernière (une forêt qui boucle sur
	// elle-même). Autour du plan, une bordure de cases recopiées là où le jeu les montre.
	const int G = 6;
	for (int vz = -G; vz < 32 + G; vz++)
	for (int vx = -G; vx < 32 + G; vx++) {
		const int b = (vz * 32 + vx) & 1023;
		const float cx = ((float)vx + 0.5f) * S, cz = ((float)vz + 0.5f) * S;
		const bool solid = isSolidBlock(walls, b, g);
		if (solid && (vx < 0 || vx > 31 || vz < 0 || vz > 31)) {
			// Une case pleine recopiée ne sert qu'à poser ses murs devant une case de passage voisine.
			bool any = false;
			for (int k = 0; k < 4 && !any; k++) {
				const int ux = vx + (k == 1) - (k == 3), uz = vz + (k == 2) - (k == 0);
				any = !isSolidBlock(walls, (uz * 32 + ux) & 1023, g);
			}
			if (!any)
				continue;
		}
		const uint8_t *w = walls + b * 4;
		bool objectDone = false, decalDone = false;
		float holeH = 0.0f; // un trou au sol : demi-côté du puits
		bool stairsCut = false; // (0.91) un escalier qui descend : le sol de la case n'est que son palier
		uint8_t plateT = 0; // une dalle à presser : son type
		for (int k = 0; k < 4; k++) {
			uint8_t t = w[k];
			if (!t)
				continue;
			// L'image d'un lieu sur le côté d'une case de passage (la pompe de la mine : le jeu la dessine
			// quand on regarde vers elle depuis la case voisine) : un mur, sur ce côté.
			if (!solid && tex.place[t] && tex.typeLayer[t] >= 0) {
				const int nb = (b + dx[k] + dz[k] * 32) & 1023;
				if (!isSolidBlock(walls, nb, g))
					upright(cx + dx[k] * (S * 0.5f - 0.01f), cz + dz[k] * (S * 0.5f - 0.01f), (float)dx[k], (float)dz[k], (float)tex.typeLayer[t], faceShade[k], 1.0f, false);
				continue;
			}
			// (1.5) Une case en cul-de-sac fermée par une image sur son seul côté ouvert (la sortie du manoir de
			// Roland : la forêt dans l'encadrement) : on y entre un instant avant que le jeu change de niveau, et
			// l'on voyait ses murs de brique ; la même image, au fond, tournée vers l'entrée.
			if (!solid && tex.kind[t] == kWallFace && tex.typeLayer[t] >= 0 && tex.doorLayer[t] < 0) {
				int nOpenHere = 0, openHere = -1;
				for (int k2 = 0; k2 < 4; k2++)
					if (!isSolidBlock(walls, (b + dx[k2] + dz[k2] * 32) & 1023, g)) {
						nOpenHere++;
						openHere = k2;
					}
				if (nOpenHere == 1 && openHere == k)
					upright(cx - dx[k] * (S * 0.5f - 0.02f), cz - dz[k] * (S * 0.5f - 0.02f), (float)dx[k], (float)dz[k], (float)tex.typeLayer[t], faceShade[k], 1.0f, false);
			}
			// Un objet au milieu de la case : deux images croisées, visibles des deux côtés.
			if (tex.kind[t] == kWallObject) {
				if (!objectDone && tex.typeLayer[t] >= 0 && tex.scenery[t]) {
					// Un décor entier : au fond de la case, face à l'unique ouverture (sinon, comme un objet).
					// (une case voisine en cul-de-sac, qui ne mène qu'ici, ne compte pas : l'entrée de la mine
					// d'Upper Opinwood est au bout d'un couloir, avec une case derrière elle)
					auto deadEnd = [&](int nb) {
						int n = 0;
						for (int k3 = 0; k3 < 4; k3++)
							n += !isSolidBlock(walls, (nb + dx[k3] + dz[k3] * 32) & 1023, g) ? 1 : 0;
						return n <= 1;
					};
					int open = -1, nOpen = 0, openMask = 0, nLive = 0, live = -1;
					for (int k2 = 0; k2 < 4; k2++) {
						const int nb = (b + dx[k2] + dz[k2] * 32) & 1023; // (le plan boucle, comme le jeu)
						if (!isSolidBlock(walls, nb, g)) {
							open = k2;
							nOpen++;
							openMask |= 1 << k2;
							if (!deadEnd(nb)) {
								nLive++;
								live = k2;
							}
						}
					}
					bool backdrop = false;
					if (nOpen == 2 && nLive == 1) {
						nOpen = 1;
						open = live;
						openMask = 1 << live;
						backdrop = true;
					}
					if (nOpen == 1 && tex.sceneryNear[t]) {
						// (1.3) Sur la face tournée vers la case ouverte : vu de là, exactement comme le jeu.
						objectDone = true;
						upright(cx + dx[open] * (S * 0.5f - 0.01f), cz + dz[open] * (S * 0.5f - 0.01f), (float)dx[open], (float)dz[open], (float)tex.typeLayer[t], faceShade[open], 1.0f, false);
						continue;
					}
					if (nOpen == 1) {
						objectDone = true;
						// (derrière l'image, un mur de la région cache la case en cul-de-sac)
						if (backdrop && tex.baseWallLayer >= 0)
							upright(cx - dx[open] * (S * 0.5f + 0.002f), cz - dz[open] * (S * 0.5f + 0.002f), (float)dx[open], (float)dz[open], (float)tex.baseWallLayer, faceShade[open], 1.0f, false);
						upright(cx - dx[open] * (S * 0.5f - 0.01f), cz - dz[open] * (S * 0.5f - 0.01f), (float)dx[open], (float)dz[open], (float)tex.typeLayer[t], faceShade[open], 1.0f, false);
						continue;
					}
					if (openMask == 5 || openMask == 10) {
						// Dans un couloir (une barrière, celle de Scotia) : une seule image en travers,
						// visible des deux côtés, et non deux images croisées.
						// Le jeu la dessine sur la face de la case tournée vers le groupe (de la case voisine :
						// exactement la face, 128 x 96) : posée là, et non au milieu de la case, plus loin.
						objectDone = true;
						const int k2 = openMask == 5 ? 0 : 1;
						const int toward = (viewDir + 2) & 3;
						const float off = (openMask >> toward) & 1 ? S * 0.5f - 0.01f : 0.0f;
						upright(cx + dx[toward] * off, cz + dz[toward] * off, (float)dx[k2], (float)dz[k2], (float)tex.typeLayer[t], faceShade[k2], 1.0f, true);
						continue;
					}
				}
				if (!objectDone && tex.typeLayer[t] >= 0) {
					// Comme dans le jeu, une seule image, tournée vers le groupe (celle du côté qu'il
					// regarde) : deux images croisées se voyaient de biais, de côté (le voleur).
					objectDone = true;
					const int toward = (viewDir + 2) & 3; // (le côté de la case tourné vers le groupe)
					const uint8_t tv = w[toward] && tex.kind[w[toward]] == kWallObject && tex.typeLayer[w[toward]] >= 0 ? w[toward] : t;
					// (un objet sur certains côtés seulement — la barrière de Scotia, sur deux côtés — : le jeu le
					// dessine sur la face de la case tournée vers le groupe, à la taille de la face ; un objet
					// des quatre côtés — une fontaine — reste au milieu)
					const bool allSides = w[0] == w[1] && w[1] == w[2] && w[2] == w[3];
					const float off = !allSides && w[toward] == tv ? S * 0.5f - 0.01f : 0.0f;
					upright(cx + dx[toward] * off, cz + dz[toward] * off, (float)dx[toward], (float)dz[toward], (float)tex.typeLayer[tv], 1.0f, 1.0f, true);
				}
				continue;
			}
			// Un dessin au sol, posé juste au-dessus des dalles. Le jeu montre celui du côté qu'on regarde
			// (rails d'une mine le long du couloir) ; sinon celui d'un autre côté, tourné comme vu de là.
			if (tex.kind[t] == kWallDecal) {
				int r = viewDir & 3, kk = (r + 2) & 3;
				if (!(w[kk] && tex.kind[w[kk]] == kWallDecal && tex.decalLayer[w[kk]] >= 0)) {
					kk = k;
					r = (k + 2) & 3;
				}
				// (le même dessin des quatre côtés — une flaque d'eau — : posé une fois pour toutes, sans
				// tourner avec le regard du groupe)
				if (w[0] == w[1] && w[1] == w[2] && w[2] == w[3]) {
					kk = 2;
					r = 0;
				}
				t = w[kk];
				if (!decalDone && tex.decalLayer[t] >= 0) {
					decalDone = true;
					holeH = tex.holeHalf[t] * S;
					if (holeH > 0.0f)
						continue; // (un trou : le puits, pas le dessin)
					if (tex.plateR[t] > 0.0f && tex.plateLayer[t] >= 0) {
						plateT = t;
						continue; // (une dalle : en relief, plus bas)
					}
					float x0 = cx - S * 0.5f, x1 = cx + S * 0.5f, z0 = cz - S * 0.5f, z1 = cz + S * 0.5f, y = 0.015f;
					// Coins nord-ouest, nord-est, sud-est, sud-ouest ; le haut de l'image (le bord lointain)
					// est du côté où regarde le groupe.
					const float cxs[4] = {x0, x1, x1, x0}, czs[4] = {z0, z0, z1, z1};
					float a[5] = {cxs[r], y, czs[r], 0, 0}, d[5] = {cxs[(r + 1) & 3], y, czs[(r + 1) & 3], 1, 0};
					float c[5] = {cxs[(r + 2) & 3], y, czs[(r + 2) & 3], 1, 1}, bb[5] = {cxs[(r + 3) & 3], y, czs[(r + 3) & 3], 0, 1};
					quad(a, bb, c, d, (float)tex.decalLayer[t], 0.95f);
				}
				continue;
			}
			if (invisibleWall(g, t))
				continue;
			int page = g.vmpMap[t];
			float typeLayer = (float)tex.typeLayer[t];
			if (tex.typeLayer[t] < 0 && (page <= 0 || page >= 64 || tex.pageLayer[page] < 0)) {
				// Mur que le jeu dessine seulement avec un décor (porte, grille...), sans dessin du
				// moteur : un mur plein prend la pierre ordinaire du niveau ; un mur ajouré n'est pas dessiné.
				if (g.wallFlags[t] & 8)
					continue;
				page = g.vmpMap[1];
				if (page <= 0 || page >= 64 || tex.pageLayer[page] < 0)
					continue;
			}
			// Un mur n'est visible que depuis la case voisine, si l'on peut s'y tenir (au bord du plan,
			// celle d'après dans la suite des cases : la bordure recopiée l'y montre).
			const int nb = (b + dx[k] + dz[k] * 32) & 1023;
			if (isSolidBlock(walls, nb, g))
				continue;
			const float wcx = cx, wcz = cz;
			// Normale sortante n ; vu de la case voisine, la droite du spectateur est (n.z, 0, -n.x).
			float nx = (float)dx[k], nz = (float)dz[k];
			float fx = wcx + nx * S * 0.5f, fz = wcz + nz * S * 0.5f;
			float layer = tex.typeLayer[t] >= 0 ? typeLayer : (float)tex.pageLayer[page];
			if (tex.planeDepth[t] > 0.0f && tex.typeLayer[t] >= 0) {
				// La porte dans son renfoncement : le cadre (les piliers) et la porte, au fond, sur toute
				// la largeur et toute la hauteur de la case ; les côtés du renfoncement sont les vrais
				// murs des cases voisines (la case de la porte est un passage).
				const float r = tex.planeDepth[t], rx = nz, rz = -nx;
				// Le haut du plan : là où le jeu le dessine, vu de ses yeux (à mi-hauteur du mur) — juste sous
				// le linteau. Plus haut que le mur quand le plan est loin : la porte touche le dessous du
				// linteau comme dans le jeu (avant : un bout de plafond entre les deux, la porte trop basse).
				const float fRows = (float)kDunWallRows * (S * 0.5f) / H;
				const float yPlane = fmaxf(H, H * 0.5f + (56.0f - (8.0f + tex.planeTop[t] * kDunTexSize)) / fRows * (S * 0.5f * r));
				// Par bandes de colonnes de même pied : le pied dessiné de chaque colonne (un pilier, le bas
				// de la porte, le bas d'un chemin peint) est posé au sol. Le jeu dessine le sol dessous ; ici,
				// sans cela, la porte flotte et l'on voit le sol de l'autre côté sous elle.
				const int c0 = (int)lroundf(tex.planeU0[t] * kDunTexSize), c1 = (int)lroundf(tex.planeU1[t] * kDunTexSize);
				const std::vector<FootBand> bands = footBands(tex, t, c0, c1);
				for (int pass = 0; pass < 2; pass++) {
					const float lyr = pass ? (float)tex.doorLayer[t] : layer;
					const float off = pass ? 0.004f : 0.0f; // la porte un rien devant le cadre
					const float px = fx - nx * ((r - 1.0f) * S * 0.5f - off), pz = fz - nz * ((r - 1.0f) * S * 0.5f - off);
					// Une porte qui s'ouvre glisse vers le haut, son haut caché sous le linteau : on en
					// montre le bas, plus haut d'autant.
					const float vt = tex.planeTop[t];
					for (const FootBand &band : bands) {
						const int x = band.x0, e = band.x1;
						const float vf = band.foot;
						// Le plan va de vt (en haut, à H) à vf (au sol) ; la porte occupe [dt, df] de son image.
						auto yOf = [&](float v) { return yPlane * (vf - v) / (vf - vt); };
						float dt = vt, df = vf, lift = 0.0f;
						if (pass) {
							dt = tex.doorTopV[t] > vt ? tex.doorTopV[t] : vt;
							df = tex.doorFootV[t] < vf ? tex.doorFootV[t] : vf;
							lift = tex.doorLift[t] * (df - dt);
						}
						const float ua = (float)x / kDunTexSize, ub = (float)e / kDunTexSize;
						const float sa = (ua - tex.planeU0[t]) / (tex.planeU1[t] - tex.planeU0[t]) - 0.5f;
						const float sb = (ub - tex.planeU0[t]) / (tex.planeU1[t] - tex.planeU0[t]) - 0.5f;
						if (lift >= (df - dt) - 0.002f || df <= dt)
							continue;
						const float y0 = yOf(df - lift), y1 = yOf(dt);
						float bl[5] = {px + rx * S * sa, y0, pz + rz * S * sa, ua, df};
						float br[5] = {px + rx * S * sb, y0, pz + rz * S * sb, ub, df};
						float tr[5] = {px + rx * S * sb, y1, pz + rz * S * sb, ub, dt + lift};
						float tl[5] = {px + rx * S * sa, y1, pz + rz * S * sa, ua, dt + lift};
						quad(bl, br, tr, tl, lyr, faceShade[k]);
					}
				}
				// Les côtés du renfoncement, de la face au plan : le jeu les dessine en biais dans le cadre,
				// à gauche et à droite des piliers (montants, rocher, boutons d'ouverture). Le dessin étant
				// une perspective, ses coordonnées varient comme 1 / profondeur : en bandes.
				if (tex.planeFront[t]) {
					// Les montants, à gauche et à droite du plan, sur la face (vus de face comme dans le jeu).
					for (int side = 0; side < 2; side++) {
						const float u0 = side ? tex.planeU1[t] : 0.0f, u1 = side ? 1.0f : tex.planeU0[t];
						if (u1 - u0 < 0.01f)
							continue;
						const float a = u0 - 0.5f, b = u1 - 0.5f;
						float bl[5] = {fx + rx * S * a, 0.0f, fz + rz * S * a, u0, vBottom};
						float br[5] = {fx + rx * S * b, 0.0f, fz + rz * S * b, u1, vBottom};
						float tr[5] = {fx + rx * S * b, H, fz + rz * S * b, u1, 0.0f};
						float tl[5] = {fx + rx * S * a, H, fz + rz * S * a, u0, 0.0f};
						quad(bl, br, tr, tl, layer, faceShade[k]);
					}
				} else if (tex.planeU0[t] > 0.02f && tex.planeU1[t] < 0.98f) {
					const float rx = nz, rz = -nx, inset = 0.012f * S, vb = vBottom;
					const int N = 12;
					for (int side = 0; side < 2; side++) {
						const float lat = (side ? 1.0f : -1.0f) * (S * 0.5f - inset);
						const float uFace = side ? 1.0f : 0.0f, uPlane = side ? tex.planeU1[t] : tex.planeU0[t];
						for (int i = 0; i < N; i++) {
							float pt[2][4][5];
							for (int e = 0; e < 2; e++) {
								const float s = (float)(i + e) / N, d = 1.0f + s * (r - 1.0f);
								const float w = (1.0f / d - 1.0f / r) / (1.0f - 1.0f / r); // 1 à la face, 0 au plan
								const float u = w * uFace + (1.0f - w) * uPlane;
								const float vTop = (1.0f - w) * tex.planeTop[t];
								float vFoot = w * vb + (1.0f - w) * tex.planeFoot[t];
								// Le pied de la colonne dessinée, au sol : le dessin n'est pas une perspective exacte,
								// et un montant qui s'arrête avant le sol laisse voir le sol dessous.
								const int cx = (int)fminf(fmaxf(u * kDunTexSize - (side ? 0.5f : 0.0f), 0.0f), kDunTexSize - 1.0f);
								if (tex.planeColFoot[t][cx])
									vFoot = (float)tex.planeColFoot[t][cx] / kDunTexSize;
								const float cxp = fx - nx * ((d - 1.0f) * S * 0.5f) + rx * lat, czp = fz - nz * ((d - 1.0f) * S * 0.5f) + rz * lat;
								const float hy = H + (yPlane - H) * (d - 1.0f) / (r - 1.0f);
								const float lo[5] = {cxp, 0.0f, czp, u, vFoot}, hi[5] = {cxp, hy, czp, u, vTop};
								memcpy(pt[e][0], lo, sizeof lo);
								memcpy(pt[e][1], hi, sizeof hi);
							}
							quad(pt[0][0], pt[1][0], pt[1][1], pt[0][1], layer, faceShade[(k + 1) & 3], true);
						}
					}
				}
				// Le linteau : au-dessus de l'ouverture, le haut du mur reste sur la face (sinon on voit
				// le plafond de la case de la porte par-dessus, surtout porte ouverte).
				const float topRows = tex.planeTop[t] * (float)kDunTexSize;
				if (topRows > 1.0f) {
					const float yb = H * (1.0f - topRows / (float)kDunWallRows);
					float bl[5] = {fx - rx * S * 0.5f, yb, fz - rz * S * 0.5f, 0.0f, tex.planeTop[t]};
					float br[5] = {fx + rx * S * 0.5f, yb, fz + rz * S * 0.5f, 1.0f, tex.planeTop[t]};
					float tr[5] = {fx + rx * S * 0.5f, H, fz + rz * S * 0.5f, 1.0f, 0.0f};
					float tl[5] = {fx - rx * S * 0.5f, H, fz - rz * S * 0.5f, 0.0f, 0.0f};
					quad(bl, br, tr, tl, layer, faceShade[k]);
					// et son dessous, du linteau au plan de la porte
					const float px2 = fx - nx * ((r - 1.0f) * S * 0.5f), pz2 = fz - nz * ((r - 1.0f) * S * 0.5f);
					const float yp = yPlane; // le haut du plan
					float a0[5] = {fx - rx * S * 0.5f, yb, fz - rz * S * 0.5f, 0.0f, tex.planeTop[t]};
					float a1[5] = {px2 - rx * S * 0.5f, yp, pz2 - rz * S * 0.5f, 0.0f, tex.planeTop[t] * 0.5f};
					float a2[5] = {px2 + rx * S * 0.5f, yp, pz2 + rz * S * 0.5f, 1.0f, tex.planeTop[t] * 0.5f};
					float a3[5] = {fx + rx * S * 0.5f, yb, fz + rz * S * 0.5f, 1.0f, tex.planeTop[t]};
					quad(a0, a3, a2, a1, layer, faceShade[k] * 0.7f, true);
				}
				continue;
			}
			float fr = tex.faceDepth[t];
			if (tex.footFit[t] && fr == 1.0f && tex.doorLayer[t] < 0) {
				// Une ouverture jusqu'au sol (une sortie, une porte de boutique) : chaque colonne du dessin
				// descend jusqu'au sol, son pied posé dessus, par bandes de même pied.
				const float rx = nz, rz = -nx;
				for (const FootBand &band : footBands(tex, t, 0, kDunTexSize)) {
					const int x = band.x0, e = band.x1;
					const float vf = band.foot;
					const float ua = (float)x / kDunTexSize, ub = (float)e / kDunTexSize;
					const float sa = ua - 0.5f, sb = ub - 0.5f;
					float bl[5] = {fx + rx * S * sa, 0.0f, fz + rz * S * sa, ua, vf};
					float br[5] = {fx + rx * S * sb, 0.0f, fz + rz * S * sb, ub, vf};
					float tr[5] = {fx + rx * S * sb, H, fz + rz * S * sb, ub, 0.0f};
					float tl[5] = {fx + rx * S * sa, H, fz + rz * S * sa, ua, 0.0f};
					quad(bl, br, tr, tl, layer, faceShade[k]);
				}
				continue;
			}
			upright(fx - nx * (fr - 1.0f) * S * 0.5f, fz - nz * (fr - 1.0f) * S * 0.5f, nx, nz, layer, faceShade[k], fr, false);
			if (tex.stairsUp[t][1] > tex.stairsUp[t][0] && tex.stairsArtLayer[t] >= 0 && fr == 1.0f) {
				// L'escalier qui monte : de vraies marches derrière la cage découpée, qui montent d'une case
				// jusqu'en haut du mur. Chaque point prend la couleur du dessin du jeu là où le jeu le dessine,
				// vu de son œil (5/3 de case devant le mur) : les marches sont de vraies marches, en
				// perspective. (Vu du milieu de la case devant, l'escalier refaisait l'image du jeu, à plat.)
				const float rx = nz, rz = -nx, D = S, L = (float)tex.stairsArtLayer[t];
				const float W0 = (tex.stairsUp[t][0] - 0.5f) * S, W1 = (tex.stairsUp[t][1] - 0.5f) * S;
				auto P = [&](float lat, float y, float d, float *o) {
					const float k = (S * 5.0f / 3.0f) / (S * 5.0f / 3.0f + d);
					o[0] = fx + rx * lat - nx * d;
					o[1] = y;
					o[2] = fz + rz * lat - nz * d;
					o[3] = 0.5f + lat * k / S;
					o[4] = (1.0f - (H * 0.5f + (y - H * 0.5f) * k) / H) * vBottom;
				};
				auto Q = [&](float la0, float y0, float d0, float la1, float y1, float d1, float la2, float y2, float d2, float la3, float y3, float d3, float shade) {
					float a0[5], a1[5], a2[5], a3[5];
					P(la0, y0, d0, a0); P(la1, y1, d1, a1); P(la2, y2, d2, a2); P(la3, y3, d3, a3);
					quad(a0, a1, a2, a3, L, shade, true);
				};
				const int N = 8, B = 4;
				for (int i = 0; i < N; i++) {
					const float d0 = D * (float)i / N, d1 = D * (float)(i + 1) / N;
					const float y0 = H * (float)i / N, y1 = H * (float)(i + 1) / N;
					const float sh = faceShade[k] * (1.0f - 0.45f * (float)i / N);
					for (int b = 0; b < B; b++) {
						const float la = W0 + (W1 - W0) * (float)b / B, lb = W0 + (W1 - W0) * (float)(b + 1) / B;
						Q(la, y0, d0, lb, y0, d0, lb, y1, d0, la, y1, d0, sh);      // la contremarche
						Q(la, y1, d0, lb, y1, d0, lb, y1, d1, la, y1, d1, sh * 1.1f); // la marche
					}
					// les parois de la cage et son plafond, par tranches de profondeur : la pierre (ou le bois) des
					// murs du niveau, comme un vrai couloir qui monte, et non le dessin du jeu (sombre, il
					// faisait paraître l'escalier plat dans les mines de pierre)
					if (tex.baseWallLayer >= 0) {
						const float WL = (float)tex.baseWallLayer;
						auto side = [&](float lat, float da, float db, float shade) {
							float a0[5] = {fx + rx * lat - nx * da, 0.0f, fz + rz * lat - nz * da, da / S, vBottom};
							float a1[5] = {fx + rx * lat - nx * db, 0.0f, fz + rz * lat - nz * db, db / S, vBottom};
							float a2[5] = {fx + rx * lat - nx * db, H * (1.0f + db / D), fz + rz * lat - nz * db, db / S, 0.0f};
							float a3[5] = {fx + rx * lat - nx * da, H * (1.0f + da / D), fz + rz * lat - nz * da, da / S, 0.0f};
							quad(a0, a1, a2, a3, WL, shade, true);
						};
						const float ws = faceShade[k] * (1.0f - 0.35f * (float)i / N);
						side(W0, d0, d1, ws * 0.9f);
						side(W1, d1, d0, ws * 0.9f);
						const float cw = (W1 - W0) / S;
						// (le plafond monte avec les marches)
						float c0[5] = {fx + rx * W0 - nx * d0, H * (1.0f + d0 / D), fz + rz * W0 - nz * d0, 0.5f - cw * 0.5f, d0 / S * vBottom};
						float c1[5] = {fx + rx * W1 - nx * d0, H * (1.0f + d0 / D), fz + rz * W1 - nz * d0, 0.5f + cw * 0.5f, d0 / S * vBottom};
						float c2[5] = {fx + rx * W1 - nx * d1, H * (1.0f + d1 / D), fz + rz * W1 - nz * d1, 0.5f + cw * 0.5f, d1 / S * vBottom};
						float c3[5] = {fx + rx * W0 - nx * d1, H * (1.0f + d1 / D), fz + rz * W0 - nz * d1, 0.5f - cw * 0.5f, d1 / S * vBottom};
						quad(c0, c1, c2, c3, WL, ws * 0.6f, true);
						if (i == N - 1) {
							// (au bout, en haut des marches : le noir d'un palier)
							float e0[5] = {fx + rx * W0 - nx * D, H, fz + rz * W0 - nz * D, 0.0f, 0.0f};
							float e1[5] = {fx + rx * W1 - nx * D, H, fz + rz * W1 - nz * D, 1.0f, 0.0f};
							float e2[5] = {fx + rx * W1 - nx * D, H * 2.0f, fz + rz * W1 - nz * D, 1.0f, vBottom};
							float e3[5] = {fx + rx * W0 - nx * D, H * 2.0f, fz + rz * W0 - nz * D, 0.0f, vBottom};
							quad(e0, e1, e2, e3, WL, 0.0f, true);
						}
					} else {
						Q(W0, 0.0f, d0, W0, 0.0f, d1, W0, H, d1, W0, H, d0, sh * 0.85f);
						Q(W1, 0.0f, d1, W1, 0.0f, d0, W1, H, d0, W1, H, d1, sh * 0.85f);
						Q(W0, H, d0, W1, H, d0, W1, H, d1, W0, H, d1, sh * 0.6f);
					}
				}
			}
			if (tex.stairsHole[t][2] > tex.stairsHole[t][0] && fr == 1.0f) {
				// L'escalier qui descend : derrière le trou découpé dans le mur, un passage qui s'enfonce (ses
				// parois de plus en plus sombres, le fond noir).
				const float rx = nz, rz = -nx, D = 0.8f * S;
				const float *hb = tex.stairsHole[t];
				auto pt = [&](float u, float v, float d, float tu, float tv, float *o) {
					const float lat = (u - 0.5f) * S, y = H * (1.0f - v / vBottom);
					o[0] = fx + rx * lat - nx * d;
					o[1] = y;
					o[2] = fz + rz * lat - nz * d;
					o[3] = tu;
					o[4] = tv;
				};
				const float L = tex.floorLayer >= 0 ? (float)tex.floorLayer : layer;
				// (0.99) Une case d'escalier qui borde celle du groupe : son côté tourné vers lui s'ouvre, de face
				// comme de côté ; les autres, comme avant, selon le regard du groupe.
				// (une seule case ouverte autour — l'escalier de la Tour blanche — : toujours de ce côté, même
				// vu de biais depuis la case d'à côté)
				int openFace = (viewDir + 2) & 3;
				{
					static const int off4[4] = {-32, 1, 32, -1};
					int nOpen = 0, only = -1, toParty = -1;
					for (int kk = 0; kk < 4; kk++) {
						if ((kk == 1 && (b & 31) == 31) || (kk == 3 && (b & 31) == 0))
							continue;
						const int nb = b + off4[kk];
						if (nb < 0 || nb >= 1024)
							continue;
						if (!isSolidBlock(walls, nb, g)) {
							nOpen++;
							only = kk;
						}
						if (viewBlock >= 0 && nb == viewBlock)
							toParty = kk;
					}
					if (nOpen == 1)
						openFace = only;
					else if (toParty >= 0)
						openFace = toParty;
				}
				// (1.35 : au niveau 20, deux escaliers s'enfoncent l'un vers l'autre ; celui qu'on ne peut pas voir reste un mur, sinon
				// ses marches dépassent sous le plafond de l'étage du bas de l'autre)
				if (g.stairsMain >= 0 && b != g.stairsMain && ((b >> 5) == (g.stairsMain >> 5) ? abs(b - g.stairsMain) <= 8 : (b & 31) == (g.stairsMain & 31) && abs(b - g.stairsMain) <= 8 * 32))
					openFace = -1;
				if (tex.baseWallLayer >= 0 && tex.floorLayer >= 0 && tex.stairsHole[t][2] >= 1.0f && k != openFace) {
					// (une case d'escalier se dessine de plusieurs côtés : seul celui tourné vers le groupe
					// s'ouvre sur ses marches ; les autres, un mur du niveau — deux cages s'y croisaient)
					upright(fx, fz, nx, nz, (float)tex.baseWallLayer, faceShade[k], 1.0f, false);
				} else if (tex.baseWallLayer >= 0 && tex.floorLayer >= 0) {
					// (0.81) De vraies marches qui descendent, le miroir de l'escalier qui monte : derrière le trou,
					// une cage d'escalier qui s'enfonce d'une case — les marches (le sol du niveau), ses parois et
					// son plafond (les murs du niveau) qui descendent avec elles, de plus en plus sombres, jusqu'au
					// noir d'un palier en bas.
					const float W0 = (hb[0] - 0.5f) * S + 0.02f, W1 = (hb[2] - 0.5f) * S - 0.02f, Dd = S;
					const float yTop = H * (1.0f - hb[1] / vBottom), yBot = std::min(0.0f, H * (1.0f - hb[3] / vBottom));
					const float WL = (float)tex.baseWallLayer, FL = (float)tex.floorLayer;
					auto at = [&](float lat, float y, float d, float tu, float tv, float *o) {
						o[0] = fx + rx * lat - nx * d;
						o[1] = y;
						o[2] = fz + rz * lat - nz * d;
						o[3] = tu;
						o[4] = tv;
					};
					// (0.91) Comme le dessin du jeu : un court passage de plain-pied, son plafond à niveau, et au
					// fond, en bas, l'ouverture noire où les marches s'enfoncent. Avant : tout le passage
					// descendait, plafond compris, et ce plafond en pente, vu de face, faisait un mur de roche
					// étiré au bout ; de près, les marches à plat sous le regard faisaient des rayures.
					// (0.92 : une pente douce — avant, l'ouverture semblait un saut dans le vide — : des marches
					// qu'on devine en approchant, de plus en plus sombres, jusqu'au noir du fond)
					// (la pente doit rester plus douce que le regard qui y plonge depuis la case d'avant — un
					// tiers de hauteur sur la case — : sinon les marches, presque dans l'axe du regard, ne se
					// voient pas ; au fond, le passage continue de descendre dans le noir)
					// (1.7.1) Comme un tunnel qui descend (l'option choisie par le mainteneur sur trois rendus) : des
					// marches raides — environ 35°, dix marches, 0,68 de la hauteur au bout de la case — et un
					// plafond en pente dès l'entrée. Avant, 0,30 : une pente douce, mais le passage, qui continue
					// sous la case d'après, n'avait que 80 cm sous son plafond, et un linteau bas pendait au-dessus
					// des marches (« fait pour des lutins »). Au bout, 1,8 m sous le plafond. Les mines aussi.
					// (1.28.2, l'option choisie par le mainteneur sur image) Dans les mines, une pente plus douce, six marches au
					// nez clair : elles se voient depuis la case d'avant (avant, un trou).
					// (1.33, demandé par le mainteneur) … et partout pareil : la Tour blanche aussi. Avant, 35°, dix marches sombres, et un
					// plafond qui touchait presque le bas.
					const int N = 6;
					const float d0s = 0.10f * S;            // (le palier de plain-pied, devant)
					const float Hd = H * 0.45f; // (la profondeur des marches, au fond)
					// (le haut de l'ouverture au fond : la hauteur du passage. 1.3 : hors des mines, à taille d'homme —
					// 2,1 m au-dessus des marches du fond, sous le haut du trou du mur ; avant, 1,7 m, un passage de nain)
					// (1.7.1 : le haut du trou du mur, sans linteau : le plafond en pente part de là)
					const float yOpen = yTop - 0.04f;
					const float WLs = WL, FLs = FL;
					const float cw = (W1 - W0) / S;
					auto rect = [&](float la, float lb, float ya, float yb, float da, float db, float layerQ, float tu0, float tu1, float tv0, float tv1, float shade) {
						float q0[5], q1[5], q2[5], q3[5];
						at(la, ya, da, tu0, tv1, q0);
						at(lb, ya, db, tu1, tv1, q1);
						at(lb, yb, db, tu1, tv0, q2);
						at(la, yb, da, tu0, tv0, q3);
						quad(q0, q1, q2, q3, layerQ, shade, true);
					};
					auto vOf = [&](float y) { return vBottom * (1.0f - (y - yBot) / H); }; // (la hauteur dans l'image du mur)
					const float sh0 = faceShade[k] * 0.85f;
					// le palier : le sol, puis les parois et le plafond du passage, à niveau, jusqu'au fond
					{
						float f0[5], f1[5], f2[5], f3[5];
						at(-0.5f * S, yBot, 0.0f, 0.0f, 0.0f, f0);
						at(0.5f * S, yBot, 0.0f, 1.0f, 0.0f, f1);
						at(0.5f * S, yBot, d0s, 1.0f, d0s / S, f2);
						at(-0.5f * S, yBot, d0s, 0.0f, d0s / S, f3);
						quad(f0, f1, f2, f3, FLs, sh0, true);
					}
					// (les parois et le plafond au-dessus du sol sont ceux des cases voisines et de cette case :
					// rien par-dessus — deux surfaces au même endroit se disputaient l'image, des rayures. Seules
					// les parois sous le sol, le long des marches, de plus en plus sombres.)
					stairsCut = true;
					const float Dk = Dd - 0.04f; // (le fond, juste devant le mur de la case d'après)
					// (une case voisine ouverte sur le côté — pas de mur pour fermer le passage — : sa paroi ici)
					// (une case d'escalier pleine — la Tour blanche — : ni plafond ni murs voisins autour ; les siens)
					for (int sgn = -1; sgn <= 1; sgn += 2) {
						const int nb = (b + (int)lroundf(rx) * sgn + (int)lroundf(rz) * sgn * 32) & 1023;
						if (solid || !isSolidBlock(walls, nb, g)) {
							const float lat = (0.5f * S - (solid ? 0.01f : 0.0f)) * sgn;
							rect(lat, lat, yBot, yTop, sgn < 0 ? 0.0f : Dk, sgn < 0 ? Dk : 0.0f, WLs, 0.0f, 1.0f, 0.0f, vBottom, sh0 * 0.7f);
						}
					}
					if (solid) {
						float c0[5], c1[5], c2[5], c3[5];
						const float yc = yTop - 0.005f;
						at(-0.5f * S, yc, 0.0f, 0.0f, 0.0f, c0);
						at(0.5f * S, yc, 0.0f, 1.0f, 0.0f, c1);
						at(0.5f * S, yc, Dk, 1.0f, vBottom, c2);
						at(-0.5f * S, yc, Dk, 0.0f, vBottom, c3);
						quad(c0, c1, c2, c3, tex.ceilingLayer >= 0 ? (float)tex.ceilingLayer : WLs, sh0 * 0.6f, true);
					}
					const int M = 4;
					for (int m = 0; m < M; m++) {
						const float da = d0s + (Dk - d0s) * (float)m / M, db = d0s + (Dk - d0s) * (float)(m + 1) / M;
						const float shA = sh0 * (0.80f - 0.60f * (float)(m + 1) / M);
						// (au ras des murs des cases voisines, sans fente entre eux et le sol)
						rect(-0.5f * S, -0.5f * S, yBot - Hd - H * 0.05f, yBot, da, db, WLs, da / S, db / S, vOf(yBot + Hd), vBottom, shA);
						rect(0.5f * S, 0.5f * S, yBot - Hd - H * 0.05f, yBot, db, da, WLs, db / S, da / S, vOf(yBot + Hd), vBottom, shA);
					}
					// les marches, du bord du palier jusqu'au fond, qui s'enfoncent dans le noir
					for (int i = 0; i < N; i++) {
						const float da = d0s + (Dk - d0s) * (float)i / N, db = d0s + (Dk - d0s) * (float)(i + 1) / N;
						const float ya = yBot - Hd * (float)i / N, yb = yBot - Hd * (float)(i + 1) / N;
						const float sh = sh0 * (1.35f - 0.85f * (float)(i + 1) / N);
						// la contremarche (la roche du mur, à sa vraie échelle : plus de rayures)
						rect(-0.5f * S, 0.5f * S, yb, ya, da, da, WLs, 0.5f - cw * 0.5f, 0.5f + cw * 0.5f, vOf(ya + H * 0.5f), vOf(yb + H * 0.5f), sh * 0.55f);
						// la marche
						float m0[5], m1[5], m2[5], m3[5];
						at(-0.5f * S, yb, da, 0.5f - cw * 0.5f, da / S, m0);
						at(0.5f * S, yb, da, 0.5f + cw * 0.5f, da / S, m1);
						at(0.5f * S, yb, db, 0.5f + cw * 0.5f, db / S, m2);
						at(-0.5f * S, yb, db, 0.5f - cw * 0.5f, db / S, m3);
						quad(m0, m1, m2, m3, FLs, sh, true);
						{ // (le nez de la marche)
							const float e = 0.10f, ye = ya + 0.004f;
							float n0[5], n1[5], n2[5], n3[5];
							at(-0.5f * S, ye, da - e, 0.0f, 0.60f, n0);
							at(0.5f * S, ye, da - e, 1.0f, 0.60f, n1);
							at(0.5f * S, ye, da, 1.0f, 0.64f, n2);
							at(-0.5f * S, ye, da, 0.0f, 0.64f, n3);
							quad(n0, n1, n2, n3, FLs, std::min(1.45f, sh0 * (2.3f - 1.3f * (float)(i + 1) / N)), true); // (au-delà de 1,5, la teinte veut dire autre chose : noir)
						}
					}
					// au fond : en haut, la roche du passage ; en bas, l'ouverture.
					{
						// (1.0) Dans les mines, comme avant la 0.99 : en haut, la roche du passage ; en bas,
						// l'ouverture, toute noire.
						// (1.7.1 : comme la Tour blanche, un plafond en pente depuis l'entrée ; sous son bout, l'ouverture
						// noire, de 1,8 m — avant, 80 cm sous un linteau)
						// (1.30.2, l'option B choisie par le mainteneur sur image : une pente plus douce, le noir plus haut)
						const float yRoofT = std::min(0.3f * H, yOpen);
						float q0[5], q1[5], q2[5], q3[5];
						// (1.35) Derrière, l'escalier continue jusqu'au vrai étage du bas : quinze marches en tout, un plafond qui s'ouvre
						// vers lui, et ses murs tels que le jeu les a (voir le moteur : lolvrFindStairs). Assez court pour qu'on en voie
						// le bas à plusieurs cases (1.34.2 : trente marches, et le bas seulement tout près, l'étage inventé). Sans
						// l'étage du bas, ou pour un escalier dont l'étage croiserait celui d'un plus proche : le noir, comme avant.
						const LolvrStairs *lead = nullptr;
						for (int i = 0; i < g.stairsCount; i++)
							if (g.stairs[i].block == b && g.stairs[i].below >= 0 && g.stairs[i].below < g.lowerCount)
								lead = &g.stairs[i];
						for (int i = 0; lead && g.stairsMain >= 0 && b != g.stairsMain && i < g.stairsCount; i++) {
							const int o = g.stairs[i].block;
							if (o == g.stairsMain && abs((o & 31) - (b & 31)) <= 14 && abs((o >> 5) - (b >> 5)) <= 14)
								lead = nullptr;
						}
						static const int step4[4] = {-32, 1, 32, -1};
						const int after = b - step4[k];
						if (!lead || after < 0 || after > 1023 || !isSolidBlock(walls, after, g)) {
							at(W0, yOpen, d0s, 0.5f - cw * 0.5f, vBottom * 0.62f, q0);
							at(W1, yOpen, d0s, 0.5f + cw * 0.5f, vBottom * 0.62f, q1);
							at(W1, yRoofT, Dk, 0.5f + cw * 0.5f, vBottom, q2);
							at(W0, yRoofT, Dk, 0.5f - cw * 0.5f, vBottom, q3);
							quad(q0, q1, q2, q3, WLs, sh0 * 0.16f, true);
							rect(-0.5f * S, 0.5f * S, yBot - Hd - H * 0.05f, yRoofT, Dk, Dk, WLs, 0.0f, 1.0f, 0.0f, vBottom, 0.0f);
						} else {
							const LolvrLowerLevel &low = g.lower[lead->below];
							const float pitch = Hd / (Dk - d0s), step = (Dk - d0s) / N;
							const int more = getenv("LOLVR_MARCHES") ? atoi(getenv("LOLVR_MARCHES")) : 24;
							// (le haut du puits : le plafond de la région tant que la roche au-dessus le permet, puis juste sous le sol)
							int rock = 1;
							for (int o = after - step4[k]; rock < 4 && o >= 0 && o < 1024 && isSolidBlock(walls, o, g); o -= step4[k])
								rock++;
							const float dHigh = S * (float)(1 + rock);
							const float len = step * more, end = Dk + len, yLow = yBot - Hd - pitch * len, yRoofE = yLow + H;
							auto flat = [&](float la, float lb, float da, float db, float ya, float yb, float lay, float shade) {
								at(la, ya, da, 0.0f, 0.0f, q0);
								at(lb, ya, da, 1.0f, 0.0f, q1);
								at(lb, yb, db, 1.0f, std::min(1.0f, (db - da) / S), q2);
								at(la, yb, db, 0.0f, std::min(1.0f, (db - da) / S), q3);
								quad(q0, q1, q2, q3, lay, shade, true);
							};
							// (au-delà de 2, la teinte ne connaît pas la pénombre de la distance : l'étage du bas a sa propre lumière)
							for (int i = 0; i < more; i++) {
								const float da = Dk + step * i, db = da + step, ya = yBot - Hd - pitch * step * i, yb = ya - pitch * step;
								const float f = ((float)i + 0.5f) / more, v = 0.12f * (float)(i % 5), lit = 0.17f + 0.26f * f;
								rect(-0.5f * S, 0.5f * S, yb, ya, da, da, WLs, 0.0f, 1.0f, v, v + 0.10f, 2.0f + lit * 0.5f);
								flat(-0.5f * S, 0.5f * S, da, db, yb, yb, FLs, 2.0f + lit * 1.2f);
								flat(-0.5f * S, 0.5f * S, da - 0.10f, da, ya + 0.004f, ya + 0.004f, FLs, 2.0f + lit * 2.0f); // (le nez clair, comme les premières marches)
								for (int sgn = -1; sgn <= 1; sgn += 2) {
									// (la paroi, de la marche au haut du puits, par rangées de la hauteur d'un étage : ses pierres à leur taille)
									const float la = 0.5f * S * sgn, top = da < dHigh ? yOpen + 0.03f : -0.12f;
									const float u0 = fmodf(step * i / S, 1.0f), u1 = std::min(1.0f, u0 + step / S);
									for (float y0 = yBot - H * 4.0f; y0 < top; y0 += H) {
										const float a0 = std::max(y0, yb), a1 = std::min(y0 + H, top);
										if (a1 <= a0)
											continue;
										const float high = clampf((a0 - yb) / 6.0f, 0.0f, 1.0f), sh = 2.0f + (lit * (1.0f - high) + 0.20f * high) * 0.85f;
										at(la, a0, da, u0, vBottom * (1.0f - (a0 - y0) / H), q0);
										at(la, a0, db, u1, vBottom * (1.0f - (a0 - y0) / H), q1);
										at(la, a1, db, u1, vBottom * (1.0f - (a1 - y0) / H), q2);
										at(la, a1, da, u0, vBottom * (1.0f - (a1 - y0) / H), q3);
										quad(q0, q1, q2, q3, WLs, sh, true);
									}
								}
							}
							// le haut du puits, sa retombée, et le mur du fond au-dessus de l'ouverture du bas
							const float CL = tex.ceilingLayer >= 0 ? (float)tex.ceilingLayer : WLs, dTop = std::min(dHigh, end);
							for (float d = Dk; d < dTop - 0.01f; d += S)
								flat(-0.5f * S, 0.5f * S, d, std::min(d + S, dTop), yOpen + 0.03f, yOpen + 0.03f, CL, 2.0f + 0.22f);
							if (dTop < end) {
								rect(-0.5f * S, 0.5f * S, -0.12f, yOpen + 0.03f, dTop, dTop, WLs, 0.0f, 1.0f, 0.1f * vBottom, vBottom, 2.0f + 0.26f);
								for (float d = dTop; d < end - 0.01f; d += S)
									flat(-0.5f * S, 0.5f * S, d, std::min(d + S, end), -0.12f, -0.12f, CL, 2.0f + 0.16f);
							}
							for (float y0 = yRoofE; y0 < (dTop < end ? -0.12f : yOpen); y0 += H) {
								const float a1 = std::min(y0 + H, dTop < end ? -0.12f : yOpen + 0.03f);
								rect(-0.5f * S, 0.5f * S, y0, a1, end, end, WLs, 0.0f, 1.0f, vBottom * (1.0f - (a1 - y0) / H), vBottom, 2.0f + 0.30f);
							}
							// L'étage du bas, autour de l'arrivée, tourné pour que l'on y arrive droit devant : f devant, q à droite.
							auto closes = [&](uint8_t t) { return t && low.vmpMap[t] && (!(low.wallFlags[t] & 8) || low.vmpMap[t] == 3); }; // (3 : une porte, montrée comme un mur)
							auto blockAt = [&](int f, int q) {
								const int F = lead->toDir & 3, R = (F + 1) & 3;
								const int x = (lead->toBlock & 31) + dx[F] * f + dx[R] * q, y = (lead->toBlock >> 5) + dz[F] * f + dz[R] * q;
								return x < 0 || x > 31 || y < 0 || y > 31 ? -1 : y * 32 + x;
							};
							auto shut = [&](int f, int q) {
								const int c = blockAt(f, q);
								if (c < 0)
									return true;
								int n = 0;
								for (int w = 0; w < 4; w++)
									n += closes(low.walls[c * 4 + w]) ? 1 : 0;
								return n == 4 || (n >= 2 && [&]() { for (int w = 0; w < 4; w++) if (low.vmpMap[low.walls[c * 4 + w]] == 3) return true; return false; }());
							};
							float qt[5];
							const int R = 4;
							int away[R + 1][2 * R + 1]; // (à combien de cases de l'arrivée ; -1 : hors de portée)
							for (auto &row : away)
								for (int &v : row)
									v = -1;
							std::vector<int> todo = {0 * 100 + R};
							away[0][R] = 0;
							static const int gf[4] = {1, 0, -1, 0}, gq[4] = {0, 1, 0, -1};
							for (size_t i = 0; i < todo.size(); i++) {
								const int f = todo[i] / 100, q = todo[i] % 100 - R;
								for (int w = 0; w < 4; w++) {
									const int f2 = f + gf[w], q2 = q + gq[w];
									if (f2 < 0 || f2 > R || q2 < -R || q2 > R || away[f2][q2 + R] >= 0 || shut(f2, q2))
										continue;
									away[f2][q2 + R] = away[f][q + R] + 1;
									todo.push_back(f2 * 100 + q2 + R);
								}
							}
							for (int c : todo) {
								const int f = c / 100, q = c % 100 - R, far = away[f][q + R];
								const float d0 = end + S * f, l0 = S * ((float)q - 0.5f), l1 = l0 + S;
								// (les branches d'un carrefour sont éclairées : d'en haut, on devine par où l'étage continue)
								const float lit = q != 0 ? std::max(0.10f, 0.95f - 0.12f * (float)far) : std::max(0.06f, 0.52f - 0.05f * (float)far);
								flat(l0, l1, d0, d0 + S, yLow, yLow, FLs, 2.0f + lit * 1.05f);
								flat(l0, l1, d0, d0 + S, yLow + H, yLow + H, tex.ceilingLayer >= 0 ? (float)tex.ceilingLayer : WLs, 2.0f + std::min(1.0f, lit * 1.3f));
								for (int w = 0; w < 4; w++) {
									const int f2 = f + gf[w], q2 = q + gq[w];
									if (f == 0 && q == 0 && w == 2)
										continue; // (par où l'on arrive)
									const bool in = f2 >= 0 && f2 <= R && q2 >= -R && q2 <= R;
									if (in && away[f2][q2 + R] >= 0)
										continue;
									const int o = blockAt(f2, q2);
									const uint8_t ot = o >= 0 ? low.walls[o * 4 + ((lead->toDir + w + 2) & 3)] : 0;
									const bool wall = shut(f2, q2);
									float lay = WLs;
									if (ot && low.same[ot] && tex.typeLayer[ot] >= 0 && tex.kind[ot] == kWallFace && tex.doorLayer[ot] < 0 && !tex.place[ot] && !tex.hidden[ot] && tex.stairsHole[ot][2] <= tex.stairsHole[ot][0] && tex.stairsUp[ot][1] <= tex.stairsUp[ot][0] && low.vmpMap[ot] != 3)
										lay = (float)tex.typeLayer[ot];
									// (vu de dedans, de gauche à droite)
									const float da = w == 0 ? d0 + S : w == 1 ? d0 + S : w == 2 ? d0 : d0, db = w == 0 ? d0 + S : w == 1 ? d0 : w == 2 ? d0 : d0 + S;
									const float la = w == 0 ? l0 : w == 1 ? l1 : w == 2 ? l1 : l0, lb = w == 0 ? l1 : w == 1 ? l1 : w == 2 ? l0 : l0;
									const float shade = wall ? 2.0f + lit * (w & 1 ? 0.82f : 1.0f) : 2.0f; // (plus loin que ce qu'on montre : le noir)
									at(la, yLow, da, 0.0f, vBottom, q0);
									at(lb, yLow, db, 1.0f, vBottom, q1);
									at(lb, yLow + H, db, 1.0f, 0.0f, qt);
									at(la, yLow + H, da, 0.0f, 0.0f, q3);
									quad(q0, q1, qt, q3, lay, shade, true);
								}
							}
						}
					}
				} else {
					static const float bandShade[4] = {0.30f, 0.16f, 0.07f, 0.02f};
					const float cu[4] = {hb[0], hb[2], hb[2], hb[0]}, cv[4] = {hb[3], hb[3], hb[1], hb[1]};
					for (int side = 0; side < 4; side++) {
						const int a2 = side, b2 = (side + 1) & 3;
						for (int band = 0; band < 4; band++) {
							const float d0 = D * (float)band / 4.0f, d1 = D * (float)(band + 1) / 4.0f;
							float qa[5], qb[5], qc[5], qd[5];
							pt(cu[a2], cv[a2], d0, 0, 0, qa);
							pt(cu[b2], cv[b2], d0, 1, 0, qb);
							pt(cu[b2], cv[b2], d1, 1, 1, qc);
							pt(cu[a2], cv[a2], d1, 0, 1, qd);
							quad(qa, qb, qc, qd, L, bandShade[band], true);
						}
					}
					float qa[5], qb[5], qc[5], qd[5];
					pt(cu[0], cv[0], D, 0, 0, qa);
					pt(cu[1], cv[1], D, 1, 0, qb);
					pt(cu[2], cv[2], D, 1, 1, qc);
					pt(cu[3], cv[3], D, 0, 1, qd);
					quad(qa, qb, qc, qd, L, 0.0f, true);
				}
			}
			// La porte se dresse plus loin dans la case, à la profondeur où le jeu la dessine.
			if (tex.doorLayer[t] >= 0) {
				float r = tex.doorDepth[t];
				float ddx = fx - nx * (r - 1.0f) * S * 0.5f, ddz = fz - nz * (r - 1.0f) * S * 0.5f;
				if (tex.doorLift[t] <= 0.0f) {
					upright(ddx, ddz, nx, nz, (float)tex.doorLayer[t], faceShade[k], r, false);
				} else {
					// Levée en partie : seule la part restée sous le haut de l'ouverture, plus haut d'autant.
					const float vt = tex.doorTopV[t], vf = tex.doorFootV[t], lift = tex.doorLift[t] * (vf - vt);
					if (lift < (vf - vt) - 0.002f) {
						const float rx = nz, rz = -nx, hw = S * 0.5f * r;
						const float y0 = H * 0.5f - H * 0.5f * r, y1 = H * 0.5f + H * 0.5f * r;
						auto yOf = [&](float v) { return y1 - (v / vBottom) * (y1 - y0); };
						float bl[5] = {ddx - rx * hw, yOf(vf - lift), ddz - rz * hw, 0.0f, vf};
						float br[5] = {ddx + rx * hw, yOf(vf - lift), ddz + rz * hw, 1.0f, vf};
						float tr[5] = {ddx + rx * hw, yOf(vt), ddz + rz * hw, 1.0f, vt + lift};
						float tl[5] = {ddx - rx * hw, yOf(vt), ddz - rz * hw, 0.0f, vt + lift};
						quad(bl, br, tr, tl, (float)tex.doorLayer[t], faceShade[k]);
					}
				}
			}
		}
		if (!solid) {
			float x0 = cx - S * 0.5f, x1 = cx + S * 0.5f, z0 = cz - S * 0.5f, z1 = cz + S * 0.5f;
			if (stairsCut) {
				// (le sol de la case : le palier de l'escalier, dessiné avec lui ; les marches s'enfoncent derrière)
			} else if (tex.floorLayer >= 0 && holeH <= 0.0f) {
				float a[5] = {x0, 0, z0, 0, 0}, bb[5] = {x0, 0, z1, 0, 1}, c[5] = {x1, 0, z1, 1, 1}, d[5] = {x1, 0, z0, 1, 0};
				quad(a, bb, c, d, (float)tex.floorLayer, 0.9f);
			} else if (tex.floorLayer >= 0) {
				// Un trou : le sol autour, et un puits qui s'enfonce dans le noir.
				const float L = (float)tex.floorLayer;
				auto floorRect = [&](float xa, float xb, float za, float zb) {
					const float ua = (xa - x0) / S, ub = (xb - x0) / S, va = (za - z0) / S, vb = (zb - z0) / S;
					float a[5] = {xa, 0, za, ua, va}, bb[5] = {xa, 0, zb, ua, vb}, c[5] = {xb, 0, zb, ub, vb}, d[5] = {xb, 0, za, ub, va};
					quad(a, bb, c, d, L, 0.9f);
				};
				const float hx0 = cx - holeH, hx1 = cx + holeH, hz0 = cz - holeH, hz1 = cz + holeH;
				floorRect(x0, x1, z0, hz0);
				floorRect(x0, x1, hz1, z1);
				floorRect(x0, hx0, hz0, hz1);
				floorRect(hx1, x1, hz0, hz1);
				const float depth = 2.0f * S;
				static const float bandShade[3] = {0.2f, 0.07f, 0.02f};
				const float px[4] = {hx0, hx1, hx1, hx0}, pz[4] = {hz0, hz0, hz1, hz1};
				for (int side = 0; side < 4; side++) {
					const float ax = px[side], az = pz[side], bx = px[(side + 1) & 3], bz = pz[(side + 1) & 3];
					for (int band = 0; band < 3; band++) {
						const float yt = -depth * (float)band / 3.0f, yb = -depth * (float)(band + 1) / 3.0f;
						float a[5] = {ax, yb, az, 0, 1}, bb[5] = {bx, yb, bz, 1, 1}, c[5] = {bx, yt, bz, 1, 0}, d[5] = {ax, yt, az, 0, 0};
						quad(a, bb, c, d, L, bandShade[band], true);
					}
				}
				float a[5] = {hx0, -depth, hz0, 0, 0}, bb[5] = {hx0, -depth, hz1, 0, 1}, c[5] = {hx1, -depth, hz1, 1, 1}, d[5] = {hx1, -depth, hz0, 1, 0};
				quad(a, bb, c, d, L, 0.0f, true);
			}
			if (plateT && tex.plateGrate[plateT] && tex.plateLayer[plateT] >= 0) {
				// La grille d'une trappe à feu éteinte : à plat au milieu de la case, là où brûle le feu.
				const float hw = tex.plateR[plateT] * S * 0.62f, hd = tex.plateDepthR[plateT] * S * 0.62f, y = 0.012f; // (à la taille de celle sous le feu, comme les dalles)
				// (posée une fois pour toutes, sans tourner avec le regard du groupe : les flaques d'eau des
				// forêts, que le jeu dessine ainsi, tournaient avec nous)
				const int r = 0;
				const float fx2 = (float)dx[r], fz2 = (float)dz[r], rx2 = -fz2, rz2 = fx2;
				float a[5] = {cx + fx2 * hd - rx2 * hw, y, cz + fz2 * hd - rz2 * hw, 0, 0};
				float d[5] = {cx + fx2 * hd + rx2 * hw, y, cz + fz2 * hd + rz2 * hw, 1, 0};
				float c[5] = {cx - fx2 * hd + rx2 * hw, y, cz - fz2 * hd + rz2 * hw, 1, 1};
				float bb[5] = {cx - fx2 * hd - rx2 * hw, y, cz - fz2 * hd - rz2 * hw, 0, 1};
				quad(a, bb, c, d, (float)tex.plateLayer[plateT], 0.95f);
			} else if (plateT && tex.floorLayer >= 0) {
				// La dalle à presser : ronde, en relief (enfoncée : presque au ras du sol), cernée d'une rainure
				// sombre ; son dessus est le dessin du jeu.
				const float rr = tex.plateR[plateT] * S * 0.62f, top = tex.platePressed[plateT] ? 0.005f : 0.022f;
				const float L = (float)tex.floorLayer, P = (float)tex.plateLayer[plateT];
				const int N = 32;
				for (int i = 0; i < N; i++) {
					const float a0 = 6.2831853f * (float)i / N, a1 = 6.2831853f * (float)(i + 1) / N;
					const float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
					// la rainure, un anneau sombre au ras du sol
					const float g = rr + 0.022f, yg = 0.003f;
					float ga[5] = {cx + c0 * rr, yg, cz + s0 * rr, 0.5f, 0.5f}, gb[5] = {cx + c0 * g, yg, cz + s0 * g, 0.5f, 0.5f};
					float gc[5] = {cx + c1 * g, yg, cz + s1 * g, 0.5f, 0.5f}, gd[5] = {cx + c1 * rr, yg, cz + s1 * rr, 0.5f, 0.5f};
					quad(ga, gb, gc, gd, L, 0.12f, true);
					// le flanc
					float fa[5] = {cx + c0 * rr, 0.0f, cz + s0 * rr, (float)i / N, 1.0f}, fb[5] = {cx + c1 * rr, 0.0f, cz + s1 * rr, (float)(i + 1) / N, 1.0f};
					float fc[5] = {cx + c1 * rr, top - 0.008f, cz + s1 * rr, (float)(i + 1) / N, 0.9f}, fd[5] = {cx + c0 * rr, top - 0.008f, cz + s0 * rr, (float)i / N, 0.9f};
					quad(fa, fb, fc, fd, L, 0.5f, true);
					// le dessus : anneaux de la part de disque ; un cercle gravé, un bord biseauté plus clair
					// (une dalle que l'on comprend faite pour être pressée)
					static const float ring[6] = {0.0f, 0.52f, 0.60f, 0.86f, 1.0f, 1.0f};
					const float dim = tex.platePressed[plateT] ? 0.8f : 1.0f;
					const float shadeOf[4] = {0.72f * dim, 0.72f * dim, 0.72f * dim, 1.05f * dim}; // (plus sombre que le sol, comme dans le jeu)
					for (int k = 0; k < 4; k++) {
						const float ra = ring[k] * rr, rb = ring[k + 1] * rr;
						const float ya = k == 3 ? top : top, yb = k == 3 ? top - 0.008f : top;
						float qa[5] = {cx + c0 * ra, ya, cz + s0 * ra, 0.5f + 0.49f * ring[k] * c0, 0.5f + 0.49f * ring[k] * s0};
						float qb[5] = {cx + c0 * rb, yb, cz + s0 * rb, 0.5f + 0.49f * ring[k + 1] * c0, 0.5f + 0.49f * ring[k + 1] * s0};
						float qc[5] = {cx + c1 * rb, yb, cz + s1 * rb, 0.5f + 0.49f * ring[k + 1] * c1, 0.5f + 0.49f * ring[k + 1] * s1};
						float qd[5] = {cx + c1 * ra, ya, cz + s1 * ra, 0.5f + 0.49f * ring[k] * c1, 0.5f + 0.49f * ring[k] * s1};
						quad(qa, qb, qc, qd, P, shadeOf[k], true);
					}
				}
			}
			if (tex.ceilingLayer >= 0 && !sky) {
				float a[5] = {x0, H, z0, 0, 0}, d[5] = {x1, H, z0, 1, 0}, c[5] = {x1, H, z1, 1, 1}, bb[5] = {x0, H, z1, 0, 1};
				quad(a, d, c, bb, (float)tex.ceilingLayer, 0.9f);
			}
		}
	}

	// Dehors : une grande boîte de ciel autour du niveau, qui échappe à la pénombre (ombre >= 2).
	if (sky) {
		const float L = -40.0f, R = 32.0f * S + 40.0f, top = 45.0f, bot = -2.0f, layer = (float)tex.skyLayer, e = 2.0f + 1.0f;
		// Faces tournées vers l'intérieur. Côtés : haut de la texture (zénith) en haut.
		float n0[5] = {L, bot, L, 0, 1}, n1[5] = {R, bot, L, 1, 1}, n2[5] = {R, top, L, 1, 0}, n3[5] = {L, top, L, 0, 0};
		quad(n0, n1, n2, n3, layer, e);
		float s0[5] = {R, bot, R, 0, 1}, s1[5] = {L, bot, R, 1, 1}, s2[5] = {L, top, R, 1, 0}, s3[5] = {R, top, R, 0, 0};
		quad(s0, s1, s2, s3, layer, e);
		float w0[5] = {L, bot, R, 0, 1}, w1[5] = {L, bot, L, 1, 1}, w2[5] = {L, top, L, 1, 0}, w3[5] = {L, top, R, 0, 0};
		quad(w0, w1, w2, w3, layer, e);
		float e0[5] = {R, bot, L, 0, 1}, e1[5] = {R, bot, R, 1, 1}, e2[5] = {R, top, R, 1, 0}, e3[5] = {R, top, L, 0, 0};
		quad(e0, e1, e2, e3, layer, e);
		float t0[5] = {L, top, L, 0, 0}, t1[5] = {R, top, L, 1, 0}, t2[5] = {R, top, R, 1, 0.02f}, t3[5] = {L, top, R, 0, 0.02f};
		quad(t0, t1, t2, t3, layer, e);
	}
}

bool floorGamePoint(int block, int direction, float x, float z, float &px, float &py) {
	static const int dx[4] = {0, 1, 0, -1}, dz[4] = {-1, 0, 1, 0};
	const int d = direction & 3;
	Vec3 fAhead{(float)dx[d], 0.0f, (float)dz[d]}, rAhead{-fAhead.z, 0.0f, fAhead.x};
	float cx, cz;
	blockCenter(block, cx, cz);
	const Vec3 rel{x - cx, 0.0f, z - cz};
	const float fw = dot(rel, fAhead) / kBlockSize, lat = dot(rel, rAhead) / kBlockSize;
	if (fw < 0.0f || fw > 1.5f || fabsf(lat) > 0.6f)
		return false;
	float y, w;
	if (fw >= 0.5f) {
		const float k = fw - 0.5f;
		y = 104.0f - 24.0f * k;
		w = 128.0f - 48.0f * k;
	} else {
		// (la case du groupe : le jeu dessine ses objets tout en bas de sa vue)
		y = 128.0f - 48.0f * fw;
		w = 176.0f - 96.0f * fw;
	}
	px = 112.0f + 88.0f + clampf(lat, -0.5f, 0.5f) * w;
	py = clampf(y, 1.0f, 119.0f);
	return true;
}

// Le rayon d'un doigt dans le donjon (coordonnées du niveau) : le mur touché autour de la case où se
// tient le groupe, le sol devant, ou au loin ; et le point correspondant dans la vue du jeu (pixels
// de l'écran 320 x 200), là où le jeu attend le clic. Partagé par l'appli et le banc d'essai.
bool pickDungeon(const uint8_t *walls, int block, int direction, const DungeonTextures &tex, Vec3 o, Vec3 v, DungeonPick &out) {
	const float S = kBlockSize, H = kWallHeight;
	int face = -1;
	static const int dx[4] = {0, 1, 0, -1}, dz[4] = {-1, 0, 1, 0};
	const int d = direction & 3;
	Vec3 fAhead{(float)dx[d], 0.0f, (float)dz[d]}, rAhead{-fAhead.z, 0.0f, fAhead.x};
	float cx, cz;
	blockCenter(block, cx, cz);
	Vec3 center{cx, 0.0f, cz};
	// (1.8.1 : le plan boucle, comme dans le maillage ; avant, au bord nord ou sud d'une forêt, le mur dessiné
	// n'était pas visé)
	const int ahead = (block + dz[d] * 32 + dx[d]) & 1023;
	const uint8_t faceType = walls[ahead * 4 + ((d + 2) & 3)];
	bool faceWall = faceType != 0 && !tex.hidden[faceType] && tex.kind[faceType] == kWallFace;
	// Le mur (ou le cadre de porte) se tient à cette profondeur dans la case devant : 1 = sur sa face.
	const float fr = faceWall ? tex.faceDepth[faceType] : 1.0f;
	Vec3 hit{0.0f, 0.0f, 0.0f}, finalF = fAhead, finalR = rAhead;
	float px = -1, py = -1, bestT = 1e30f;
	// 1. Les murs autour de la case où se tient le groupe : la face devant (le passage bloqué) comme
	// les côtés (buissons, nids, trous dans les arbres) qu'on ne voit qu'en tournant la tête vers eux.
	for (int k = 0; k < 4; k++) {
		const int nb = (block + dz[k] * 32 + dx[k]) & 1023;
		uint8_t backT = walls[nb * 4 + ((k + 2) & 3)];
		if (!backT || tex.hidden[backT])
			continue;
		Vec3 f{(float)dx[k], 0.0f, (float)dz[k]}, r{-f.z, 0.0f, f.x};
		if (tex.kind[backT] == kWallFace && tex.planeDepth[backT] > 0.0f) {
			// Une porte dans son renfoncement : le plan du fond (porte et piliers) sur toute la case.
			const DungeonTextures &dt = tex;
			if (dt.planeFront[backT]) {
				// (mines) les montants sur la face, comme le maillage les pose : le bouton de la porte
				const float den = dot(v, f);
				if (den > 1e-4f) {
					const Vec3 facePt = center + f * (S * 0.5f);
					const float tt = dot(facePt - o, f) / den;
					if (tt > 0.0f && tt < bestT) {
						const Vec3 hh = o + v * tt;
						const float u = 0.5f + dot(hh - facePt, r) / S;
						if (hh.y >= 0.0f && hh.y <= H && ((u >= 0.0f && u < dt.planeU0[backT]) || (u > dt.planeU1[backT] && u <= 1.0f))) {
							bestT = tt;
							hit = hh;
							px = 136.0f + u * 128.0f;
							py = 8.0f + (1.0f - hh.y / H) * 96.0f;
							finalF = f;
							finalR = r;
							face = k;
							continue;
						}
					}
				}
			} else if (dt.planeU0[backT] > 0.02f && dt.planeU1[backT] < 0.98f) {
				// Les côtés du renfoncement (montants, bouton d'ouverture), comme le maillage les pose.
				const float rd = dt.planeDepth[backT];
				for (int side = 0; side < 2; side++) {
					const float sg = side ? 1.0f : -1.0f;
					float den = dot(v, r);
					if (fabsf(den) < 1e-4f)
						continue;
					Vec3 sidePt = center + f * (S * 0.5f) + r * (sg * S * 0.5f);
					float tt = dot(sidePt - o, r) / den;
					if (tt <= 0.0f || tt >= bestT)
						continue;
					Vec3 hh = o + v * tt;
					const float dd = dot(hh - center, f) / (S * 0.5f);
					if (dd < 1.0f || dd > rd || hh.y < 0.0f || hh.y > H)
						continue;
					const float w = (1.0f / dd - 1.0f / rd) / (1.0f - 1.0f / rd);
					const float uu = w * (side ? 1.0f : 0.0f) + (1.0f - w) * (side ? dt.planeU1[backT] : dt.planeU0[backT]);
					const float vTop = (1.0f - w) * dt.planeTop[backT];
					float vFoot = w * (96.0f / 128.0f) + (1.0f - w) * dt.planeFoot[backT];
					const int cx = (int)fminf(fmaxf(uu * 128.0f - (side ? 0.5f : 0.0f), 0.0f), 127.0f);
					if (dt.planeColFoot[backT][cx]) // comme le maillage : le pied dessiné de la colonne au sol
						vFoot = (float)dt.planeColFoot[backT][cx] / 128.0f;
					bestT = tt;
					hit = hh;
					px = 136.0f + uu * 128.0f;
					py = 8.0f + (vTop + (1.0f - hh.y / H) * (vFoot - vTop)) * 128.0f;
					finalF = r * sg;
					finalR = f * (side ? -1.0f : 1.0f);
					face = k;
				}
			}
			float den = dot(v, f);
			if (den <= 1e-4f)
				continue;
			Vec3 facePt = center + f * (S * 0.5f * dt.planeDepth[backT]);
			float tt = dot(facePt - o, f) / den;
			if (tt <= 0.0f || tt >= bestT)
				continue;
			Vec3 hh = o + v * tt;
			float u = 0.5f + dot(hh - facePt, r) / S;
			if (u < 0.0f || u > 1.0f || hh.y < 0.0f || hh.y > H)
				continue;
			bestT = tt;
			hit = hh;
			const float uu = dt.planeU0[backT] + u * (dt.planeU1[backT] - dt.planeU0[backT]);
			// comme le maillage : le pied dessiné de chaque colonne est au sol
			float vf = dt.planeFoot[backT];
			const int col = (int)fminf(fmaxf(uu * 128.0f, 0.0f), 127.0f);
			if (dt.planeColFoot[backT][col]) {
				const float f = (float)dt.planeColFoot[backT][col] / 128.0f;
				if (f > dt.planeTop[backT] + 0.2f && f < vf)
					vf = f;
			}
			px = 136.0f + uu * 128.0f;
			py = 8.0f + (dt.planeTop[backT] + (1.0f - hh.y / H) * (vf - dt.planeTop[backT])) * 128.0f;
			finalF = f;
			face = k;
			finalR = r;
		} else if (tex.kind[backT] == kWallFace) {
			float wfr = tex.faceDepth[backT];
			float den = dot(v, f);
			if (den <= 1e-4f)
				continue;
			Vec3 facePt = center + f * (S * 0.5f * wfr);
			float tt = dot(facePt - o, f) / den;
			if (tt <= 0.0f || tt >= bestT)
				continue;
			Vec3 hh = o + v * tt;
			// L'image du mur (128 x 96, horizon au milieu) est agrandie de wfr autour de mi-hauteur.
			float u = 0.5f + dot(hh - facePt, r) / (S * wfr);
			float row = 48.0f - (hh.y - H * 0.5f) / (H * 0.5f * wfr) * 48.0f;
			if (tex.footFit[backT] && wfr == 1.0f && tex.doorLayer[backT] < 0) {
				// comme le maillage : la colonne descend jusqu'à son pied dessiné
				const uint8_t f = tex.planeColFoot[backT][(int)fminf(fmaxf(u * 128.0f, 0.0f), 127.0f)];
				row = (1.0f - hh.y / H) * (f ? (float)f : 96.0f);
			}
			if (u < 0.0f || u > 1.0f || row < 0.0f || row > 96.0f || hh.y < 0.0f || hh.y > H)
				continue;
			bestT = tt;
			hit = hh;
			px = 136.0f + u * 128.0f;
			py = 8.0f + row;
			// Une image agrandie à tout le mur (un buisson, un lieu) : le clic va là où le jeu la dessine.
			if (const int16_t *pb = tex.picBox[backT]; pb[2] > 0) {
				px = 136.0f + (float)pb[0] + u * (float)pb[2];
				py = 8.0f + (float)pb[1] + row / 96.0f * (float)pb[3];
			}
			finalF = f;
			face = k;
			finalR = r;
		} else if (tex.kind[backT] == kWallObject) {
			// Un objet au milieu de la case voisine (buisson, nid...) : deux images croisées.
			const Vec3 ocenter = center + f * S; // (1.8.1 : à côté, même quand le plan boucle)
			const Vec3 planes[2] = {Vec3{0.0f, 0.0f, 1.0f}, Vec3{1.0f, 0.0f, 0.0f}};
			for (int pi = 0; pi < 2; pi++) {
				Vec3 pf = planes[pi], pr{-pf.z, 0.0f, pf.x};
				float den = dot(v, pf);
				if (fabsf(den) < 1e-4f)
					continue;
				float tt = dot(ocenter - o, pf) / den;
				if (tt <= 0.0f || tt >= bestT)
					continue;
				Vec3 hh = o + v * tt;
				float u = 0.5f + dot(hh - ocenter, pr) / S;
				float row = 48.0f - (hh.y - H * 0.5f) / (H * 0.5f) * 48.0f;
				if (u < 0.0f || u > 1.0f || row < 0.0f || row > 96.0f || hh.y < 0.0f || hh.y > H)
					continue;
				bestT = tt;
				hit = hh;
				px = 136.0f + u * 128.0f;
				py = 8.0f + row;
				finalF = pf;
				finalR = pr;
				face = k;
			}
		}
	}
	// 2. Le sol, de sous le joueur jusqu'au bout de la case devant (ou jusqu'au mur)
	if (px < 0.0f && v.y < -1e-4f) {
		float tt = -o.y / v.y;
		Vec3 hh = o + v * tt;
		float fw = dot(hh - center, fAhead) / S, lat = dot(hh - center, rAhead) / S;
		float maxF = faceWall ? 0.5f * fr : 1.5f;
		if (fw >= 0.0f && fw <= maxF && fabsf(lat) <= 0.6f) {
			float y, w;
			if (fw >= 0.5f) {
				float k = fw - 0.5f;
				y = 104.0f - 24.0f * k;
				w = 128.0f - 48.0f * k;
			} else {
				y = 120.0f - 32.0f * fw;
				w = 176.0f - 96.0f * fw;
			}
			px = 112.0f + 88.0f + clampf(lat, -0.5f, 0.5f) * w;
			py = clampf(y, 1.0f, 119.0f);
			hit = hh;
			// Le point du sol est montré à plat
			finalF = Vec3{0, 1, 0};
			finalR = rAhead;
		}
	}
	// 3. Ailleurs devant le groupe (au loin, en l'air) : la vue du jeu, selon l'angle. C'est là qu'on
	// lance un objet tenu (on peut ainsi sortir un objet de l'inventaire vers le donjon).
	if (px < 0.0f) {
		Vec3 flat{v.x, 0.0f, v.z};
		float fl = length(flat);
		if (fl > 1e-3f && dot(flat, fAhead) / fl > 0.5f) {
			float side = dot(v, rAhead) / dot(v, fAhead), up = v.y / dot(v, fAhead);
			// Le mur à une case montre 128 x 96 pixels pour S x H mètres, à S/2 du groupe.
			px = clampf(200.0f + side * 64.0f, 113.0f, 287.0f);
			py = clampf(56.0f - up * 48.0f * S / H, 2.0f, 100.0f);
			hit = o + v * 3.0f;
			finalF = fAhead;
			finalR = rAhead;
		}
	}
	out.px = px;
	out.py = py;
	out.face = face;
	out.hit = hit;
	out.forward = finalF;
	out.right = finalR;
	return px >= 0.0f;
}

} // namespace lolvr

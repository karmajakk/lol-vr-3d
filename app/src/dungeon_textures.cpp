// lol-vr-3d — le donjon en 3D : textures et géométrie. Voir dungeon_data.h.
//
// Comment le jeu dessine sa vue (ScummVM, engines/kyra/engine/scene_rpg.cpp) : la vue de 176 x 120
// pixels est une grille de 22 x 15 blocs de 8 x 8 pixels. La table VMP donne, pour chaque bloc, le
// numéro d'un bloc graphique du fichier VCN (4 bits par pixel). Ses 330 premières entrées forment le
// fond (plafond et sol jusqu'à l'horizon) ; viennent ensuite des « pages » de 431 entrées, une par
// famille de murs, qui contiennent le mur vu sous chaque angle et à chaque distance. Le mur vu de
// face, à un pas, occupe les 192 dernières entrées d'une page (16 x 12 blocs, soit 128 x 96 pixels) :
// c'est lui qui habille les murs en 3D.
//
// (dungeon_textures.cpp : les dessins du jeu changés en textures ; la géométrie est dans dungeon_mesh.cpp.)
#include "dungeon_internal.h"
#include "vecmath.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <algorithm>

namespace lolvr {

using namespace dungeonimpl;

namespace {

const int kBgW = 176, kBgH = 120;
const int kPageLen = 431;
const int kFrontWallOffset = 239; // _vmpOffsetsDefault[7]

struct Rgba {
	uint8_t r, g, b, a;
};

// Un escalier qui descend (la mine) : le jeu le dessine comme un cadre de bois qui finit sur un trou
// noir. On garde son dessin ; le trou est découpé dans le mur, et le maillage le creuse en profondeur
// (des parois de plus en plus sombres jusqu'au noir).
// L'escalier qui monte (la mine) : le jeu le dessine comme des marches qui montent entre deux parois,
// vers un trou noir en haut, au milieu. Les colonnes de la cage (ses marches) : kStairsUpX0..X1.
const int kStairsUpX0 = 24, kStairsUpX1 = 104;
bool isStairsUp(const Rgba *img) {
	int top = 0, topN = 0, low = 0, lowN = 0, opaque = 0;
	for (int y = 0; y < kDunWallRows; y++)
		for (int x = 0; x < kDunTexSize; x++) {
			const Rgba &c = img[y * kDunTexSize + x];
			opaque += c.a ? 1 : 0;
			const bool dark = c.a && c.r + c.g + c.b < 40;
			if (y >= 8 && y < 36 && x >= 44 && x < 84) {
				topN++;
				top += dark ? 1 : 0;
			}
			if (y >= 50 && y < 90 && x >= 30 && x < 98) {
				lowN++;
				low += dark ? 1 : 0;
			}
		}
	return opaque > kDunTexSize * kDunWallRows * 9 / 10 && top * 10 > topN * 5 && low * 10 < lowN * 3; // (l'escalier de bois des mines : 59 % de noir en haut)
}

bool cutStairsHole(Rgba *img, const uint8_t *al, float hole[4]) {
	const int N = kDunTexSize, R = kDunWallRows;
	auto dark = [&](int x, int y) {
		const Rgba &c = img[y * N + x];
		return al[y * N + x] && c.r + c.g + c.b < 30;
	};
	// le trou : une colonne noire au milieu, dans le bas du mur — la plus longue, à deux pixels clairs
	// près (0.82 : l'escalier de pierre du niveau 14 a un liseré clair au bas de son trou, et un trait
	// sombre dessous : seul ce trait était trouvé)
	int yb1 = -1, yb0 = -1;
	{
		int cur1 = -1, cur0 = -1, gap = 0;
		for (int y = R - 4; y > R / 3; y--) {
			if (dark(N / 2, y)) {
				if (cur1 < 0)
					cur1 = y;
				cur0 = y;
				gap = 0;
			} else if (cur1 >= 0 && ++gap > 2) {
				if (cur1 - cur0 > yb1 - yb0)
					yb1 = cur1, yb0 = cur0;
				cur1 = cur0 = -1;
				gap = 0;
			}
		}
		if (cur1 >= 0 && cur1 - cur0 > yb1 - yb0)
			yb1 = cur1, yb0 = cur0;
	}
	if (yb1 < 0 || yb1 - yb0 < 12 || yb1 < R / 2)
		return false;
	const int ym = (yb0 + yb1) / 2;
	int xb0 = N / 2, xb1 = N / 2;
	while (xb0 > 0 && dark(xb0 - 1, ym))
		xb0--;
	while (xb1 < N - 1 && dark(xb1 + 1, ym))
		xb1++;
	const int W = xb1 - xb0 + 1, H = yb1 - yb0 + 1;
	if (W < 16 || W > N * 6 / 10)
		return false;
	int blackCount = 0;
	for (int y = yb0; y <= yb1; y++)
		for (int x = xb0; x <= xb1; x++)
			blackCount += dark(x, y) ? 1 : 0;
	if (blackCount * 10 < W * H * 8) // (80 % : le trou de pierre du niveau 14 touche la roche sombre au-dessus)
		return false;
	// Le haut du passage, noir dans le dessin du jeu (son plafond, vu en perspective) : sur un mur plat,
	// des planches sombres, de la couleur du bois du cadre.
	{
		float acc[3] = {0, 0, 0};
		int cnt = 0;
		for (int y = R / 4; y < yb0; y++)
			for (int x = 0; x < N; x++)
				if (al[y * N + x] && !dark(x, y)) {
					const Rgba &c = img[y * N + x];
					acc[0] += c.r; acc[1] += c.g; acc[2] += c.b;
					cnt++;
				}
		if (cnt >= 50)
			for (int y2 = 0; y2 < yb0 && y2 < R / 2; y2++)
				for (int x = 0; x < N; x++)
					if (dark(x, y2) || !al[y2 * N + x]) {
						const float k = (y2 % 6 == 0 ? 0.22f : 0.40f) * (0.8f + 0.2f * (float)y2 / (float)(R / 2));
						auto ch = [&](float v) { v *= k; return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); };
						img[y2 * N + x] = Rgba{ch(acc[0] / cnt), ch(acc[1] / cnt), ch(acc[2] / cnt), 255};
					}
	}
	// Le trou, découpé : derrière, le maillage le creuse en profondeur.
	for (int y = yb0; y <= yb1; y++)
		for (int x = xb0; x <= xb1; x++)
			img[y * N + x].a = 0;
	hole[0] = (float)xb0 / N;
	hole[1] = (float)yb0 / N;
	hole[2] = (float)(xb1 + 1) / N;
	hole[3] = (float)(yb1 + 1) / N;
	return true;
}

uint8_t vga(uint8_t v) {
	v &= 63;
	return (uint8_t)((v << 2) | (v >> 4));
}

Rgba color(const DungeonGfx &g, int block, int nibble) {
	int shift = (g.vcnShift && block < g.vcnCount) ? g.vcnShift[block] : 0;
	int idx = g.colTable[(nibble | shift) & 127] & 127;
	return {vga(g.palette[idx * 3]), vga(g.palette[idx * 3 + 1]), vga(g.palette[idx * 3 + 2]), 255};
}

// Dessine un bloc 8x8 dans une image RGBA de largeur w.
void drawBlock(const DungeonGfx &g, Rgba *img, int w, int x0, int y0, int block, bool flip, bool transparent) {
	if (block < 0 || block >= g.vcnCount)
		return;
	const uint8_t *src = g.vcn + block * 32;
	for (int y = 0; y < 8; y++)
		for (int x = 0; x < 8; x++) {
			int bx = flip ? 7 - x : x;
			uint8_t byte = src[y * 4 + bx / 2];
			int nib = (bx & 1) ? (byte & 15) : (byte >> 4);
			if (transparent && nib == 0)
				continue;
			img[(y0 + y) * w + x0 + x] = color(g, block, nib);
		}
}

// Dessine bw x bh blocs à partir des entrées VMP données.
void drawEntries(const DungeonGfx &g, Rgba *img, int w, const uint16_t *entries, int bw, int bh) {
	for (int by = 0; by < bh; by++)
		for (int bx = 0; bx < bw; bx++) {
			uint16_t v = entries[by * bw + bx];
			if (v & 0x8000) {
				// Bloc de mur posé sur le fond : ses pixels de couleur 0 laissent voir ce qu'il y a derrière.
				uint16_t e = v - 0x8000;
				drawBlock(g, img, w, bx * 8, by * 8, e & 0x3FFF, (e & 0x4000) != 0, true);
			} else if (v) {
				drawBlock(g, img, w, bx * 8, by * 8, v & 0x3FFF, (v & 0x4000) != 0, false);
			}
		}
}

// Échantillonne un trapèze de l'image de fond (une case de sol ou de plafond vue en perspective)
// pour en faire une texture carrée. yFar/yNear : lignes du bord lointain et du bord proche ;
// wFar/wNear : leurs largeurs, centrées sur la vue.
void sampleTrapezoid(const Rgba *bg, Rgba *dst, float yFar, float yNear, float wFar, float wNear) {
	for (int j = 0; j < kDunTexSize; j++) {
		float v = ((float)j + 0.5f) / kDunTexSize;
		float y = yFar + (yNear - yFar) * v;
		float w = wFar + (wNear - wFar) * v;
		int sy = (int)y;
		sy = sy < 0 ? 0 : sy >= kBgH ? kBgH - 1 : sy;
		for (int i = 0; i < kDunTexSize; i++) {
			float x = 88.0f + (((float)i + 0.5f) / kDunTexSize - 0.5f) * w;
			int sx = (int)x;
			sx = sx < 0 ? 0 : sx >= kBgW ? kBgW - 1 : sx;
			dst[j * kDunTexSize + i] = bg[sy * kBgW + sx];
		}
	}
}

// Un bruit de valeurs qui se répète tous les `period` pixels (le plafond d'une case touche celui de
// la suivante sans couture).
static float ceilNoise(float x, float y, int period, uint32_t seed) {
	auto h = [&](int ix, int iy) {
		ix = ((ix % period) + period) % period;
		iy = ((iy % period) + period) % period;
		uint32_t v = (uint32_t)ix * 374761393u + (uint32_t)iy * 668265263u + seed * 2246822519u;
		v = (v ^ (v >> 13)) * 1274126177u;
		return (float)((v ^ (v >> 16)) & 0xFFFF) / 65535.0f;
	};
	const int x0 = (int)floorf(x), y0 = (int)floorf(y);
	float fx = x - (float)x0, fy = y - (float)y0;
	fx = fx * fx * (3.0f - 2.0f * fx);
	fy = fy * fy * (3.0f - 2.0f * fy);
	const float a = h(x0, y0), b = h(x0 + 1, y0), c = h(x0, y0 + 1), d = h(x0 + 1, y0 + 1);
	return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

// Plusieurs octaves, de `cells` cellules par case à leur double, leur quadruple.
static float ceilFbm(int i, int j, int cells, uint32_t seed) {
	float sum = 0.0f, amp = 0.5f, norm = 0.0f;
	for (int o = 0; o < 4; o++) {
		const int period = cells << o;
		const float k = (float)period / (float)kDunTexSize;
		sum += amp * ceilNoise((float)i * k, (float)j * k, period, seed + (uint32_t)o * 17u);
		norm += amp;
		amp *= 0.5f;
	}
	return sum / norm;
}

// Les plafonds dessinés : leurs couleurs viennent du plafond que le jeu dessine dans son image de
// fond (une rampe du plus sombre au plus clair), le motif est le nôtre (le jeu, vu de face, n'en
// montre qu'une bande en perspective, trop floue pour un plafond qu'on regarde en VR).
static void makeCeiling(int style, const Rgba *bg, const Rgba *wall, Rgba sky, Rgba *ceil) {
	const int N = kDunTexSize;
	// Les cavernes : le plafond est la paroi elle-même (étirée sur la case).
	if (style == 6 && wall) {
		for (int j = 0; j < N; j++)
			for (int i = 0; i < N; i++)
				ceil[j * N + i] = wall[(j * kDunWallRows / N) * N + i];
		return;
	}
	std::vector<Rgba> px;
	if (style == 5 && wall) {
		// (le château : les couleurs de ses murs, pâles, et non celles du plafond du jeu, plus sombre)
		for (int y = 0; y < kDunWallRows; y++)
			for (int x = 0; x < N; x++)
				px.push_back(wall[y * N + x]);
	} else {
		for (int y = 0; y < 40; y++)
			for (int x = 24; x < 152; x++)
				px.push_back(bg[y * kBgW + x]);
	}
	const bool pale = style == 5 && wall;
	if (style == 5)
		style = 1;
	if (style == 6)
		style = 3; // (sans dessin de paroi : de la roche)
	auto lum = [](const Rgba &c) { return 0.30f * c.r + 0.59f * c.g + 0.11f * c.b; };
	std::sort(px.begin(), px.end(), [&](const Rgba &a, const Rgba &b) { return lum(a) < lum(b); });
	// (sans le noir du fond lointain : la rampe commence au premier pixel qui n'est pas noir)
	size_t first = 0;
	while (first + 16 < px.size() && lum(px[first]) < 6.0f)
		first++;
	Rgba ramp[8];
	for (int k = 0; k < 8; k++)
		ramp[k] = px[first + (size_t)(((float)k + 0.5f) / 8.0f * (float)(px.size() - first - 1))];
	if (pale && px.size() > 16) {
		// (château : la teinte claire des murs, en nuances assez écartées pour lire les caissons)
		const Rgba mid = px[first + (px.size() - first) * 6 / 10];
		for (int k = 0; k < 8; k++) {
			const float f = 0.58f + 0.08f * (float)k;
			auto ch = [&](int v) { v = (int)((float)v * f); return (uint8_t)(v > 255 ? 255 : v); };
			ramp[k] = Rgba{ch(mid.r), ch(mid.g), ch(mid.b), 255};
		}
	}
	auto mix = [](Rgba a, Rgba b, float t) {
		t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
		return Rgba{(uint8_t)(a.r + (b.r - a.r) * t), (uint8_t)(a.g + (b.g - a.g) * t), (uint8_t)(a.b + (b.b - a.b) * t), 255};
	};
	auto rampAt = [&](float v) { // v de 0 (sombre) à 1 (clair)
		v = v < 0.0f ? 0.0f : v > 0.999f ? 0.999f : v;
		const float f = v * 7.0f;
		const int k = (int)f;
		return mix(ramp[k], ramp[k + 1 > 7 ? 7 : k + 1], f - (float)k);
	};
	// Dehors : le vert du feuillage des murs (forêt du nord, forêt du sud, marais), du plus sombre
	// au plus clair, pour que les cimes du plafond soient celles des arbres qu'on longe.
	Rgba leaves[8];
	bool haveLeaves = false;
	if (style == 4 && wall) {
		std::vector<Rgba> green;
		for (int y = 0; y < kDunWallRows; y++)
			for (int x = 0; x < N; x++) {
				const Rgba c = wall[y * N + x];
				if (c.a && (int)c.g >= (int)c.r + 12 && (int)c.g + (int)c.b > 60)
					green.push_back(c);
			}
		if (green.size() > 200) {
			std::sort(green.begin(), green.end(), [&](const Rgba &a, const Rgba &b) { return lum(a) < lum(b); });
			for (int k = 0; k < 8; k++)
				leaves[k] = green[(size_t)(((float)k + 0.5f) / 8.0f * (float)(green.size() - 1))];
			haveLeaves = true;
		}
	}
	auto scale = [](Rgba c, float k) {
		auto ch = [&](int v) { v = (int)((float)v * k); return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); };
		return Rgba{ch(c.r), ch(c.g), ch(c.b), 255};
	};
	for (int j = 0; j < N; j++)
		for (int i = 0; i < N; i++) {
			const float grain = ceilFbm(i, j, 16, 7u);
			Rgba c;
			if (style == 1) {
				// Caissons : une poutre sur le bord de la case (la moitié, l'autre moitié est chez la
				// voisine), une moulure en deux marches, le creux sombre, un fleuron au milieu.
				const int d = std::min(std::min(i, N - 1 - i), std::min(j, N - 1 - j));
				const bool litSide = (i < j) == (i < N - 1 - j) ? i < N / 2 : j < N / 2; // (haut et gauche éclairés)
				if (d < 9)
					c = rampAt(0.80f + 0.18f * grain);
				else if (d < 10)
					c = rampAt(0.35f);
				else if (d < 15)
					c = rampAt((litSide ? 0.70f : 0.42f) + 0.12f * grain);
				else if (d < 16)
					c = rampAt(0.25f);
				else if (d < 21)
					c = rampAt((litSide ? 0.55f : 0.30f) + 0.10f * grain);
				else {
					c = rampAt(0.12f + 0.16f * grain);
					const int cx = abs(i - N / 2), cy = abs(j - N / 2);
					if (d == 28 || d == 29)
						c = rampAt(0.38f + 0.1f * grain); // (un filet dans le creux)
					if (cx + cy < 11)
						c = rampAt(cx + cy < 4 ? 0.95f : (cx + cy) % 4 == 0 ? 0.30f : 0.72f); // le fleuron
				}
			} else if (style == 2) {
				// Mines : des planches dans un sens, une grosse poutre en travers au bord de la case.
				const int plank = j % 16;
				const float wood = ceilFbm(i / 4, j, 8, 11u); // (fibres allongées)
				if (i < 8 || i >= N - 8) {
					c = rampAt(0.62f + 0.25f * ceilFbm(i, j / 4, 8, 13u));
					if (i == 7 || i == N - 8)
						c = rampAt(0.08f);
				} else if (plank == 0) {
					c = rampAt(0.04f);
				} else {
					c = rampAt(0.30f + 0.45f * wood + (plank == 1 ? 0.12f : 0.0f) - (plank == 15 ? 0.10f : 0.0f));
				}
			} else if (style == 3) {
				// Roche : des bosses et des creux, à la couleur des parois du jeu.
				// (en paliers, comme les pixels du jeu, avec un grain fin)
				const float n = ceilFbm(i, j, 4, 23u), fine = ceilFbm(i, j, 32, 41u);
				const float ridge = 1.0f - fabsf(ceilFbm(i, j, 8, 29u) - 0.5f) * 2.0f;
				float v = 0.10f + 0.95f * (0.50f * n + 0.20f * grain + 0.30f * fine) - (ridge > 0.94f ? 0.30f : 0.0f);
				v = floorf(v * 7.0f + 0.5f) / 7.0f;
				c = rampAt(v);
			} else {
				// Dehors : les cimes, et le ciel entre elles.
				const float n = ceilFbm(i, j, 4, 31u), leaf = ceilFbm(i, j, 32, 43u);
				const float branch = fabsf(ceilFbm(i, j, 8, 37u) - 0.5f);
				const float open = n + 0.18f * (leaf - 0.5f); // (des trouées aux bords feuillus)
				if (open > 0.60f) {
					const float t = (open - 0.60f) / 0.40f;
					c = scale(sky, 1.05f + 0.55f * t);
				} else {
					float v = 0.18f + 0.95f * (0.65f * leaf + 0.35f * grain) * (0.7f + 0.5f * (0.60f - open));
					v = floorf(v * 6.0f + 0.5f) / 6.0f;
					// les feuilles, en paliers : la rampe du jeu (trop sombre là-haut) mêlée de vert
					if (haveLeaves) {
						const float lv = v * 0.62f; // (le feuillage des murs est sombre : les cimes aussi)
						const float f = (lv < 0.0f ? 0.0f : lv > 0.999f ? 0.999f : lv) * 7.0f;
						const int k = (int)f;
						c = scale(mix(leaves[k], leaves[k + 1 > 7 ? 7 : k + 1], f - (float)k), 0.80f);
					} else {
						const Rgba gr = {(uint8_t)(24 + 70 * v), (uint8_t)(48 + 110 * v), (uint8_t)(18 + 45 * v), 255};
						c = mix(scale(rampAt(v), 1.3f), gr, 0.55f);
					}
				}
				if (branch < 0.018f && open < 0.66f)
					c = rampAt(0.04f); // une branche
			}
			ceil[j * N + i] = c;
		}
	// Aussi pixelisé que les murs (dont un pixel du jeu fait deux texels) : un pixel du plafond fait
	// deux texels sur deux, sinon il paraissait bien plus fin que les murs.
	// Et le grain des murs du jeu : chaque gros pixel un peu plus clair ou plus sombre que son voisin
	// (le bois des mines, un grain étiré le long des planches).
	const float amp = style == 2 ? 0.12f : style == 4 ? 0.0f : style == 1 ? 0.05f : 0.08f;
	for (int j = 0; j < N; j += 2)
		for (int i = 0; i < N; i += 2) {
			uint32_t h = (uint32_t)(i / 2) * 2654435761u ^ (uint32_t)(style == 2 ? j / 6 : j / 2) * 2246822519u ^ 0x9E3779B9u;
			h = (h ^ (h >> 15)) * 2246822519u;
			const float k = 1.0f + amp * ((float)((h >> 8) & 255) / 127.5f - 1.0f);
			ceil[j * N + i] = scale(ceil[j * N + i], k);
		}
	for (int j = 0; j < N; j++)
		for (int i = 0; i < N; i++)
			ceil[j * N + i] = ceil[(j & ~1) * N + (i & ~1)];
}

} // namespace


int ceilingStyleOf(const char *t) {
	if (!t || !t[0])
		return 0;
	struct Entry {
		const char *prefix;
		int style;
	};
	static const Entry table[] = {{"KEEP", 5}, {"MANOR", 1}, {"TOWER", 1}, {"URBISH", 2}, {"MINE", 2}, {"CAVE", 6},
	                              {"RUIN", 3}, {"CIMMERIA", 3}, {"CATWALK", 3}, {"FOREST", 4}, {"SWAMP", 6}, {"YVEL", 4}};
	for (const Entry &e : table)
		if (!strncmp(t, e.prefix, strlen(e.prefix)))
			return e.style;
	return 0;
}


void spriteToRgba(const uint8_t *px, const uint8_t *al, const uint8_t *pal, uint8_t *out) {
	const int W = 176, H = 120, OH = 128;
	memset(out, 0, (size_t)W * OH * 4);
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) {
			int i = y * W + x;
			if (!al[i])
				continue;
			uint8_t *o = out + (size_t)i * 4;
			int c = px[i];
			o[0] = vga(pal[c * 3]);
			o[1] = vga(pal[c * 3 + 1]);
			o[2] = vga(pal[c * 3 + 2]);
			o[3] = al[i] >= 200 ? 255 : 128; // (0.93 : 128, vu à travers — un fantôme)
		}
}

void tintBloodSprite(uint8_t *out) {
	const int n = 176 * 128;
	for (int i = 0; i < n; i++) {
		uint8_t *o = out + (size_t)i * 4;
		if (!o[3])
			continue;
		const int l = (o[0] * 3 + o[1] * 6 + o[2]) / 10;
		// (1.5 : à mi-chemin entre la 1.0 — à demi transparente et sombre, elle ne se voyait pas — et la 1.1,
		// opaque et rouge vif, trop marquée)
		// (1.6.1 : plus clair, d'un rouge brun comme dans le jeu d'origine — relevé sur sa capture : environ
		// 110, 51, 47 sur des dalles de 115, 109, 132 — ; avant, rouge presque pur, plus foncé)
		o[0] = (uint8_t)(100 + l * 60 / 255);
		o[1] = (uint8_t)(32 + l * 35 / 255);
		o[2] = (uint8_t)(30 + l * 30 / 255);
		o[3] = 192;
	}
}

void effectToRgba(const uint8_t *px, const uint8_t *al, const uint8_t *pal, uint8_t *out) {
	const int n = kEffectW * kEffectH;
	memset(out, 0, (size_t)n * 4);
	for (int i = 0; i < n; i++) {
		if (!al[i])
			continue;
		uint8_t *o = out + (size_t)i * 4;
		const int c = px[i];
		o[0] = vga(pal[c * 3]);
		o[1] = vga(pal[c * 3 + 1]);
		o[2] = vga(pal[c * 3 + 2]);
		o[3] = 255;
	}
}

void decodeDungeonTextures(const DungeonGfx &g, DungeonTextures &out) {
	out = DungeonTextures();
	for (int i = 0; i < 64; i++)
		out.pageLayer[i] = -1;
	out.baseWallLayer = -1;
	for (int i = 0; i < 256; i++) {
		out.typeLayer[i] = out.doorLayer[i] = out.decalLayer[i] = -1;
		out.doorDepth[i] = 1.0f;
		out.planeDepth[i] = 0.0f;
		out.planeFront[i] = false;
		memset(out.planeColFoot[i], 0, kDunTexSize);
		out.picBox[i][0] = out.picBox[i][1] = out.picBox[i][2] = out.picBox[i][3] = 0;
		out.footFit[i] = false;
		out.holeHalf[i] = 0.0f;
		out.stairsHole[i][0] = out.stairsHole[i][1] = out.stairsHole[i][2] = out.stairsHole[i][3] = 0.0f;
		out.stairsUp[i][0] = out.stairsUp[i][1] = 0.0f;
		out.stairsArtLayer[i] = -1;
		out.plateR[i] = 0.0f;
		out.plateLayer[i] = -1;
		out.platePressed[i] = false;
		out.plateFoot[i] = 0;
		out.scenery[i] = false;
		out.sceneryNear[i] = false;
		out.hidden[i] = invisibleWall(g, (uint8_t)i);
		out.doorTopV[i] = out.doorFootV[i] = out.doorLift[i] = 0.0f;
		out.faceDepth[i] = 1.0f;
		out.kind[i] = kWallFace;
	}
	if (!g.vmp || !g.vcn || !g.colTable || !g.palette || !g.vmpMap || g.vmpLen < 330)
		return;
	const int pages = (g.vmpLen - 330) / kPageLen;
	const size_t layerBytes = (size_t)kDunTexSize * kDunTexSize * 4;

	// Le fond (sol et plafond à perte de vue), comme le jeu le dessine quand aucun mur ne cache la vue :
	// ce qu'il montre par une ouverture au bas d'un mur (le seuil d'une sortie).
	std::vector<Rgba> wallBg;
	{
		const int page = g.vmpMap[1] ? g.vmpMap[1] : 1;
		if ((page - 1) * kPageLen + 330 <= g.vmpLen) {
			wallBg.assign((size_t)kBgW * kBgH, Rgba{0, 0, 0, 255});
			drawEntries(g, wallBg.data(), kBgW, g.vmp + (page - 1) * kPageLen, 22, 15);
		}
	}

	// Les murs : une couche par page utilisée par au moins un type de mur.
	for (int p = 1; p <= pages && p < 64; p++) {
		bool used = false;
		for (int t = 1; t < 256 && !used; t++)
			used = g.vmpMap[t] == p;
		if (!used)
			continue;
		out.pageLayer[p] = out.layers++;
		out.rgba.resize(out.layers * layerBytes, 0);
		Rgba *img = (Rgba *)&out.rgba[(out.layers - 1) * layerBytes];
		drawEntries(g, img, kDunTexSize, g.vmp + (p - 1) * kPageLen + 330 + kFrontWallOffset, 16, 12);
		// Un mur plein ne doit laisser passer aucun jour (le jeu y dessinait le sol, en bas) : chaque
		// pixel transparent prend la couleur du pixel opaque au-dessus de lui. Les murs ajourés
		// (grilles, passages : drapeau 8) gardent leur transparence.
		bool seeThrough = false;
		for (int t = 1; t < 256; t++)
			if (g.vmpMap[t] == p && (g.wallFlags[t] & 8))
				seeThrough = true;
		if (!seeThrough) {
			for (int x = 0; x < kDunTexSize; x++) {
				Rgba last = {0, 0, 0, 255};
				for (int y = 0; y < kDunWallRows; y++) {
					Rgba &c = img[y * kDunTexSize + x];
					if (c.a)
						last = c;
					else
						c = last;
				}
			}
		}
	}

	// Les murs dessinés par le moteur : une couche par type, décors compris ; la porte à part.
	if (g.wallSlot && g.wallPixels && g.wallAlpha && g.screenPalette && g.wallSlots > 0) {
		const int n = kDunTexSize * kDunWallRows;
		auto rgb = [&](int c) {
			return Rgba{vga(g.screenPalette[c * 3]), vga(g.screenPalette[c * 3 + 1]), vga(g.screenPalette[c * 3 + 2]), 255};
		};
		auto newLayer = [&]() {
			out.layers++;
			out.rgba.resize(out.layers * layerBytes, 0);
			return (Rgba *)&out.rgba[(out.layers - 1) * layerBytes];
		};
		// Le mur ordinaire du niveau (le premier mur de pierre ou d'arbres plein) : il habille le tour
		// des images (une maison au bout d'un chemin) et les côtés où le jeu n'en dessine pas.
		int baseLayer = -1;
		// Types à rattacher au mur ordinaire une fois celui-ci trouvé : son type peut être décodé
		// après eux (l'ordre des types n'a aucun rapport avec leur usage dans le niveau), auquel cas
		// on ne peut pas encore les poser dessus lors de leur propre tour de boucle.
		std::vector<uint8_t> pendingBase;
		for (int t = 1; t < 256; t++) {
			int slot = g.wallSlot[t];
			if (slot < 0 || slot >= g.wallSlots)
				continue;
			const uint8_t *px = g.wallPixels + (size_t)slot * n, *al = g.wallAlpha + (size_t)slot * n;
			const bool seeThrough = (g.wallFlags[t] & 8) != 0;
			int top = kDunWallRows, bottom = -1;
			for (int i = 0; i < n; i++)
				if (al[i]) {
					top = top < i / kDunTexSize ? top : i / kDunTexSize;
					bottom = i / kDunTexSize;
				}
			const bool picture = !g.vmpMap[t] && isPictureType(g, t);
			if (bottom < 0 && !(g.doorAlpha && seeThrough)) {
				// Une image que le jeu ne montre que de loin : de près, c'est le mur ordinaire.
				if (picture) {
					if (baseLayer >= 0)
						out.typeLayer[t] = baseLayer;
					else
						pendingBase.push_back((uint8_t)t);
				}
				continue;
			}
			// Un type sans mur, fait d'un seul dessin : un objet au milieu de la case, ou, s'il ne
			// dessine que bas sous l'horizon (au-delà de la ligne 62, dans la case devant), quelque
			// chose au sol (flaque, dalle, trappe).
			if (!g.vmpMap[t] && bottom >= 0) {
				if (top >= 62) {
					out.kind[t] = kWallDecal;
					// Le sol de la case vue de face occupe les lignes 64 (bord lointain) à 96 (bord
					// proche) ; on le remet à plat, vu de dessus.
					Rgba *img = newLayer();
					out.decalLayer[t] = out.layers - 1;
					for (int j = 0; j < kDunTexSize; j++) {
						float k = 3.0f - 2.0f * ((float)j + 0.5f) / kDunTexSize; // 3 au loin, 1 tout près
						int row = (int)(48.0f + 48.0f / k);
						if (row >= kDunWallRows)
							row = kDunWallRows - 1;
						for (int i = 0; i < kDunTexSize; i++) {
							int col = (int)(64.0f + (((float)i + 0.5f) / kDunTexSize - 0.5f) * 128.0f / k);
							int si = row * kDunTexSize + (col < 0 ? 0 : col > 127 ? 127 : col);
							if (al[si])
								img[j * kDunTexSize + i] = rgb(px[si]);
						}
					}
					int nDark = 0;
					for (int j = 0; j < kDunTexSize; j++)
						for (int i = 0; i < kDunTexSize; i++) {
							const Rgba &q = img[j * kDunTexSize + i];
							if (q.a && (q.r * 3 + q.g * 6 + q.b) < 450) {
								nDark++;
							}
						}
					// Un trou (une fosse) : surtout une grande tache sombre. Le maillage creuse un puits au
					// milieu de la case (le dessin du jeu, une ellipse vue en perspective, n'est pas tracé).
					int nOp = 0;
					for (int q = 0; q < kDunTexSize * kDunTexSize; q++)
						nOp += img[q].a ? 1 : 0;
					// (seulement si le jeu en fait un trou : drapeaux 0x84 ; les dalles des mines, les grilles et
					// les rails sont sombres aussi, mais on marche dessus)
					const bool pitFlags = !g.wallFlags || (g.wallFlags[t] & 0x84) == 0x84;
					if (pitFlags && nDark > kDunTexSize * kDunTexSize / 16 && nDark * 10 > nOp * 3) {
						// (partout, mines comprises : le puits carré se lit mieux que le dessin du jeu à plat)
						out.holeHalf[t] = 0.36f;
					} else {
						// Une dalle à presser : une ellipse plate, large, posée au sol dans la case devant.
						// Le maillage en fait une dalle ronde en relief ; son dessus reprend le dessin du jeu.
						int c0 = kDunTexSize, c1 = -1, cnt = 0;
						for (int y = top; y <= bottom; y++)
							for (int x = 0; x < kDunTexSize; x++)
								if (al[y * kDunTexSize + x]) {
									c0 = x < c0 ? x : c0;
									c1 = x > c1 ? x : c1;
									cnt++;
								}
						const int w = c1 - c0 + 1, h = bottom - top + 1;
						// (une dalle a le drapeau 0x80 ; les rails des mines, 0x06, restent un dessin à plat)
						const bool plateFlag = !g.wallFlags || (g.wallFlags[t] & 0x80) != 0;
						if (plateFlag && c1 >= c0 && w >= 24 && h >= 6 && w * 2 >= h * 5 && bottom >= 84 && cnt > 150 && cnt * 10 > w * h * 5) {
							const float rowC = (float)(top + bottom) * 0.5f, depth = 48.0f / (rowC + 0.5f - 48.0f);
							float r = 0.5f * (float)w * depth / (float)kDunTexSize;
							out.plateR[t] = r < 0.15f ? 0.15f : r > 0.42f ? 0.42f : r;
							out.plateFoot[t] = bottom;
							// (une ellipse : ses coins du bas sont vides ; une grille, un trapèze, les remplit)
							{
								const int yb = bottom - 1, dx = w / 10 > 1 ? w / 10 : 1;
								out.plateRound[t] = !al[yb * kDunTexSize + c0 + dx] && !al[yb * kDunTexSize + c1 - dx];
							}
							Rgba *pimg = newLayer();
							out.plateLayer[t] = out.layers - 1;
							const float cxp = (float)(c0 + c1 + 1) * 0.5f;
							for (int j = 0; j < kDunTexSize; j++)
								for (int i = 0; i < kDunTexSize; i++) {
									const float u = ((float)i + 0.5f) / 64.0f - 1.0f, v = ((float)j + 0.5f) / 64.0f - 1.0f;
									if (u * u + v * v > 1.0f)
										continue;
									// le bord lointain (haut du dessin) en haut de la couche
									int col = (int)(cxp + u * 0.92f * (float)w * 0.5f), row = (int)(rowC + v * 0.92f * (float)h * 0.5f);
									col = col < 0 ? 0 : col > 127 ? 127 : col;
									row = row < 0 ? 0 : row >= kDunWallRows ? kDunWallRows - 1 : row;
									int si = row * kDunTexSize + col;
									if (!al[si]) // (un trou dans le dessin : le pixel le plus proche vers le centre)
										si = (int)rowC * kDunTexSize + (int)cxp;
									if (al[si])
										pimg[j * kDunTexSize + i] = rgb(px[si]);
								}
							if (!out.plateRound[t]) {
								// Une grille (un trapèze vu en perspective) : remise à plat, un rectangle ; sa
								// profondeur vraie, d'après les lignes de son bord lointain et de son bord proche.
								auto dist = [](float row) { return 48.0f / (row + 0.5f - 48.0f); };
								const float dFar = dist((float)top), dNear = dist((float)bottom + 1.0f);
								out.plateDepthR[t] = std::min(0.45f, std::max(0.05f, 0.5f * (dFar - dNear)));
								for (int j = 0; j < kDunTexSize; j++) {
									// (de loin, en haut de la couche, à près : à intervalles égaux sur le sol)
									const float dd = dFar + (dNear - dFar) * ((float)j + 0.5f) / kDunTexSize;
									int row = (int)(48.0f / dd + 47.5f);
									row = row < top ? top : row > bottom ? bottom : row;
									int a = -1, b2 = -1;
									for (int x = 0; x < kDunTexSize; x++)
										if (al[row * kDunTexSize + x]) {
											a = a < 0 ? x : a;
											b2 = x;
										}
									for (int i = 0; i < kDunTexSize; i++) {
										pimg[j * kDunTexSize + i] = Rgba{0, 0, 0, 0};
										if (a < 0)
											continue;
										const int col = a + (int)(((float)i + 0.5f) / kDunTexSize * (float)(b2 - a + 1));
										const int si = row * kDunTexSize + (col > b2 ? b2 : col);
										if (al[si])
											pimg[j * kDunTexSize + i] = rgb(px[si]);
									}
								}
							}
						}
						// Les rails des mines (drapeaux 0x06) : le jeu ne les dessine que sur une partie de la
						// profondeur de la case ; étirés sur toute la case, ceux d'une case rejoignent ceux de
						// la suivante, comme les voies continues du jeu.
						if (out.plateR[t] <= 0.0f && g.wallFlags && (g.wallFlags[t] & 0x06) == 0x06) {
							int j0 = -1, j1 = -1;
							for (int j = 0; j < kDunTexSize; j++)
								for (int i = 0; i < kDunTexSize; i++)
									if (img[j * kDunTexSize + i].a) {
										j0 = j0 < 0 ? j : j0;
										j1 = j;
										break;
									}
							if (j0 >= 0 && j1 - j0 >= 4 && (j0 > 0 || j1 < kDunTexSize - 1)) {
								// (et remis à plat : le jeu les dessine en perspective, plus serrés au loin ; posés tels
								// quels sur la case, ceux de chaque case se rétrécissaient comme un cône tronqué, sans
								// rejoindre ceux de la suivante. Chaque ligne du dessin, d'un bout à l'autre de la voie,
								// prend la même largeur que la ligne la plus proche, remise à sa vraie taille : les rails
								// restent droits et parallèles, d'une case à l'autre.)
								std::vector<Rgba> src(img, img + (size_t)kDunTexSize * kDunTexSize);
								auto extent = [&](int row, int &a, int &b) {
									a = b = -1;
									for (int x = 0; x < kDunTexSize; x++)
										if (src[(size_t)row * kDunTexSize + x].a) {
											a = a < 0 ? x : a;
											b = x;
										}
								};
								int na, nb;
								extent(j1, na, nb);
								// (seulement une voie droite, dans le sens de la marche ; un virage, un croisement — qui
								// couvrent toute la largeur — restent le dessin tel quel)
								const bool straight = na >= 0 && nb - na + 1 < 100;
								const float nearDepth = j1 > 49 ? 48.0f / ((float)j1 + 0.5f - 48.0f) : 1.0f;
								const float half = na >= 0 ? std::min(63.0f, 0.5f * (float)(nb - na + 1) * nearDepth) : 32.0f;
								const int A = (int)(64.0f - half), B = (int)(64.0f + half) - 1;
								for (int j = 0; j < kDunTexSize; j++) {
									const int sj = j0 + j * (j1 - j0 + 1) / kDunTexSize;
									int ra, rb;
									extent(sj, ra, rb);
									for (int i = 0; i < kDunTexSize; i++) {
										if (!straight) {
											img[j * kDunTexSize + i] = src[(size_t)sj * kDunTexSize + i];
											continue;
										}
										Rgba c{0, 0, 0, 0};
										if (ra >= 0 && i >= A && i <= B) {
											const int si = ra + (int)(((float)(i - A) + 0.5f) * (float)(rb - ra + 1) / (float)(B - A + 1));
											c = src[(size_t)sj * kDunTexSize + (si > rb ? rb : si)];
										}
										img[j * kDunTexSize + i] = c;
									}
								}
							}
						}
					}
					continue;
				}
				if (!isPictureType(g, t) || bottom >= 88) // (posé sur le sol : un objet, comme le wagonnet)
					out.kind[t] = kWallObject;
			}
			out.typeLayer[t] = out.layers;
			// Un cadre de porte (mur ajouré) est dessiné par le jeu à la profondeur de sa porte : son
			// pied dit où, comme pour la porte.
			if (seeThrough && bottom >= 50 && bottom < kDunWallRows - 2)
				out.faceDepth[t] = clampDepth(48.0f / ((float)bottom + 1.0f - 48.0f));
			Rgba *img = newLayer();
			for (int i = 0; i < n; i++)
				if (al[i])
					img[i] = rgb(px[i]);
			// (0.91) Les escaliers ont partout la même forme dans les graphismes du jeu — la forme 4 monte, la
			// 5 descend, drapeau 04 — : la Tour blanche, aux murs clairs, échappait aux deux reconnaissances
			// d'après l'image, faites pour les mines (leur noir).
			const bool shapeUp = g.vmpMap[t] == 4 && g.wallFlags[t] == 0x04 && out.kind[t] != kWallObject;
			const bool shapeDown = g.vmpMap[t] == 5 && g.wallFlags[t] == 0x04 && out.kind[t] != kWallObject;
			if (g.vmpMap[t] && out.kind[t] != kWallObject && (g.ceilingStyle == 2 || shapeUp || shapeDown)) { // (les mines : l'entrée d'une grotte a aussi son trou noir)
				if ((g.ceilingStyle == 2 && !shapeUp && cutStairsHole(img, al, out.stairsHole[t])) || shapeDown) {
					// (0.81) L'escalier qui descend : le dessin du jeu (un court passage, son trou noir au fond)
					// s'efface ; toute la face s'ouvre sur de vraies marches qui descendent (voir le maillage).
					// (la face est effacée plus bas, une fois le mur bouché)
					out.stairsHole[t][0] = 0.0f;
					out.stairsHole[t][1] = 0.0f;
					out.stairsHole[t][2] = 1.0f;
					out.stairsHole[t][3] = (float)kDunWallRows / kDunTexSize;
				} else if ((g.ceilingStyle == 2 && !shapeDown && isStairsUp(img)) || shapeUp) {
					// L'escalier qui monte : le dessin du jeu entier, à part, pour habiller de vraies marches
					// (voir le maillage) ; sur le mur, la cage de l'escalier est découpée.
					const size_t imgIndex = (size_t)out.layers - 1;
					Rgba *art = newLayer();
					img = (Rgba *)&out.rgba[imgIndex * layerBytes];
					memcpy(art, img, layerBytes);
					out.stairsArtLayer[t] = out.layers - 1;
					out.stairsUp[t][0] = (float)kStairsUpX0 / kDunTexSize;
					out.stairsUp[t][1] = (float)kStairsUpX1 / kDunTexSize;
					// (la cage est découpée plus bas, une fois le mur bouché)
				}
			}
			// Un « objet » qui est un grand décor (la sortie d'une grotte, vue de l'intérieur) : une seule
			// image, agrandie à tout le mur, dressée au fond de la case (voir le maillage) ; deux images
			// croisées au milieu de la case la coupaient en deux.
			if (out.kind[t] == kWallObject && !g.vmpMap[t]) {
				int x0 = kDunTexSize, y0 = kDunWallRows, x1 = -1, y1 = -1;
				for (int y = 0; y < kDunWallRows; y++)
					for (int x = 0; x < kDunTexSize; x++)
						if (al[y * kDunTexSize + x]) {
							x0 = x < x0 ? x : x0; x1 = x > x1 ? x : x1;
							y0 = y < y0 ? y : y0; y1 = y > y1 ? y : y1;
						}
				const int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
				int filled = 0;
				for (int y = y0; y <= y1 && x1 >= 0; y++)
					for (int x = x0; x <= x1; x++)
						filled += al[y * kDunTexSize + x] ? 1 : 0;
				// (et une image rectangulaire avec son fond — le mendiant d'Opinwood — : comme un lieu à
				// visiter, au fond de la case ; on avance vers elle et le jeu fait la suite)
				const bool framedPicture = x1 >= 0 && bw >= 24 && bh >= 16 && filled == bw * bh;
				// (un grand décor bloque le passage : drapeau 0x04 ; le feu des mines, animé, ne l'a pas, et ses
				// images hautes passaient au fond de la case quand les basses restaient au milieu)
				const bool blocks = !g.wallFlags || (g.wallFlags[t] & 0x04) != 0;
				if (x1 >= 0 && ((bw >= 56 && bh >= 44 && y0 < 28 && blocks) || framedPicture)) { // (la fontaine du château : y0 36)
					out.scenery[t] = true;
					// (1.3) Un paysage au loin dessiné petit (la Tour blanche, au bout de la forêt) : tel que le jeu
					// le dessine sur la face de la case devant, à sa taille et à sa place — agrandi à tout le mur, la
					// tour paraissait énorme et proche.
					const bool near = g.outdoor && g.wallFlags && (g.wallFlags[t] & 0x84) == 0x84 && (bw < 100 || bh < 70);
					out.sceneryNear[t] = near;
					for (int y = 0; y < kDunWallRows; y++)
						for (int x = 0; x < kDunTexSize; x++) {
							const int si = near ? y * kDunTexSize + x : (y0 + y * bh / kDunWallRows) * kDunTexSize + x0 + x * bw / kDunTexSize;
							img[y * kDunTexSize + x] = al[si] ? rgb(px[si]) : Rgba{0, 0, 0, 0};
						}
					// (un paysage au loin — le gouffre d'Yvel Wood, drapeaux 0x84 — : une image pleine ; ses bords
					// effilochés laissaient voir la forêt au travers. Chaque trou prend la couleur du pixel
					// dessiné le plus proche.)
					if (g.wallFlags && (g.wallFlags[t] & 0x84) == 0x84) {
						std::vector<int> q, next;
						for (int i = 0; i < kDunTexSize * kDunWallRows; i++)
							if (img[i].a)
								q.push_back(i);
						while (!q.empty()) {
							next.clear();
							for (int i : q) {
								const int x = i % kDunTexSize, y = i / kDunTexSize;
								const int nb[4] = {x > 0 ? i - 1 : -1, x < kDunTexSize - 1 ? i + 1 : -1, y > 0 ? i - kDunTexSize : -1, y < kDunWallRows - 1 ? i + kDunTexSize : -1};
								for (int j : nb)
									if (j >= 0 && !img[j].a && (!near || (j % kDunTexSize >= x0 && j % kDunTexSize <= x1 && j / kDunTexSize >= y0 && j / kDunTexSize <= y1))) {
										img[j] = img[i];
										next.push_back(j);
									}
							}
							q.swap(next);
						}
					}
				}
			}
			// Un « objet » qui est une image rectangulaire avec son fond (le mendiant couché dans la forêt) :
			// le jeu la pose dans le décor sombre ; ici, ses bords s'effilochent (un tramage, le très
			// sombre qui touche le bord disparaît), et l'image descend jusqu'au sol (elle flottait).
			if (out.kind[t] == kWallObject && !g.vmpMap[t] && !out.scenery[t]) {
				int x0 = kDunTexSize, y0 = kDunWallRows, x1 = -1, y1 = -1, cnt = 0;
				for (int y = 0; y < kDunWallRows; y++)
					for (int x = 0; x < kDunTexSize; x++)
						if (al[y * kDunTexSize + x]) {
							cnt++;
							x0 = x < x0 ? x : x0; x1 = x > x1 ? x : x1;
							y0 = y < y0 ? y : y0; y1 = y > y1 ? y : y1;
						}
				const int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
				if (x1 >= 0 && bw >= 24 && bh >= 16 && cnt == bw * bh) {
					auto dark = [&](int x, int y) {
						const Rgba &q = img[y * kDunTexSize + x];
						return q.a && q.r * 3 + q.g * 6 + q.b < 10 * 14;
					};
					std::vector<int> stack;
					auto push = [&](int x, int y) {
						if (x < x0 || x > x1 || y < y0 || y > y1 || !dark(x, y))
							return;
						img[y * kDunTexSize + x].a = 0;
						stack.push_back(y * kDunTexSize + x);
					};
					for (int x = x0; x <= x1; x++) { push(x, y0); push(x, y1); }
					for (int y = y0; y <= y1; y++) { push(x0, y); push(x1, y); }
					while (!stack.empty()) {
						const int q = stack.back();
						stack.pop_back();
						const int x = q % kDunTexSize, y = q / kDunTexSize;
						push(x - 1, y); push(x + 1, y); push(x, y - 1); push(x, y + 1);
					}
					// Le tramage des bords : de moins en moins de pixels vers l'extérieur (8 pixels de marge ;
					// le bas, posé au sol, garde un bord plus net).
					static const int bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
					for (int y = y0; y <= y1; y++)
						for (int x = x0; x <= x1; x++) {
							const int e = std::min(std::min(x - x0, x1 - x), std::min((y - y0), (y1 - y) * 3));
							if (e < 8 && bayer[y & 3][x & 3] >= e * 2)
								img[y * kDunTexSize + x].a = 0;
						}
					const int drop = kDunWallRows - 1 - y1;
					if (drop > 0)
						for (int y = kDunWallRows - 1; y >= 0; y--)
							for (int x = 0; x < kDunTexSize; x++)
								img[y * kDunTexSize + x] = y - drop >= 0 ? img[(y - drop) * kDunTexSize + x] : Rgba{0, 0, 0, 0};
				} else if (x1 >= 0 && y1 >= 80 && y1 < kDunWallRows - 1) {
					// Un objet posé sur le sol (la fontaine du château) : dressé au milieu de la case, son pied
					// (dessiné par le jeu un peu devant) flottait ; il descend jusqu'au sol.
					const int drop = kDunWallRows - 1 - y1;
					for (int y = kDunWallRows - 1; y >= 0; y--)
						for (int x = 0; x < kDunTexSize; x++)
							img[y * kDunTexSize + x] = y - drop >= 0 ? img[(y - drop) * kDunTexSize + x] : Rgba{0, 0, 0, 0};
				}
			}
			// Une image (une maison au bout d'un chemin, l'entrée d'une autre région) : le jeu la montre
			// au loin, petite au milieu du mur ; ici, de près, elle couvre tout le mur.
			if (picture && out.kind[t] == kWallFace) {
				int x0 = kDunTexSize, y0 = kDunWallRows, x1 = -1, y1 = -1;
				for (int y = 0; y < kDunWallRows; y++)
					for (int x = 0; x < kDunTexSize; x++)
						if (al[y * kDunTexSize + x]) {
							x0 = x < x0 ? x : x0; x1 = x > x1 ? x : x1;
							y0 = y < y0 ? y : y0; y1 = y > y1 ? y : y1;
						}
				const int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
				if (x1 >= 0 && bw > 16 && bh > 12 && (bw < kDunTexSize - 8 || bh < kDunWallRows - 8)) {
					out.picBox[t][0] = (int16_t)x0;
					out.picBox[t][1] = (int16_t)y0;
					out.picBox[t][2] = (int16_t)bw;
					out.picBox[t][3] = (int16_t)bh;
					for (int y = 0; y < kDunWallRows; y++)
						for (int x = 0; x < kDunTexSize; x++) {
							const int sx = x0 + x * bw / kDunTexSize, sy = y0 + y * bh / kDunWallRows;
							const int si = sy * kDunTexSize + sx;
							img[y * kDunTexSize + x] = al[si] ? rgb(px[si]) : Rgba{0, 0, 0, 0};
						}
				}
			}
			// … posée sur le mur ordinaire du niveau (ce qui reste transparent).
			if (picture && out.kind[t] == kWallFace && baseLayer >= 0) {
				const Rgba *base = (const Rgba *)&out.rgba[(size_t)baseLayer * layerBytes];
				for (int i = 0; i < n; i++)
					if (!img[i].a)
						img[i] = base[i];
			}
			// Un mur plein ne doit laisser passer aucun jour (le jeu y dessinait le sol, en bas) : chaque
			// pixel transparent prend la couleur du pixel opaque au-dessus de lui. Sauf une ouverture
			// jusqu'en bas d'un mur qui, lui, descend jusqu'au sol (une sortie, son chemin peint au fond) :
			// le jeu y montre le sol qui continue, on y met donc son fond.
			if (!seeThrough && out.kind[t] == kWallFace) {
				int faceFoot = -1, lastRow[kDunTexSize];
				for (int x = 0; x < kDunTexSize; x++) {
					lastRow[x] = -1;
					for (int y = 0; y < kDunWallRows; y++)
						if (img[y * kDunTexSize + x].a)
							lastRow[x] = y;
					faceFoot = lastRow[x] > faceFoot ? lastRow[x] : faceFoot;
				}
				for (int x = 0; x < kDunTexSize; x++) {
					const bool opening = !wallBg.empty() && faceFoot >= kDunWallRows - 4 && lastRow[x] >= 0 && lastRow[x] < kDunWallRows - 8;
					// Le bas de l'ouverture (un chemin peint, une porte de boutique) sera posé au sol.
					out.planeColFoot[t][x] = lastRow[x] >= 0 ? (uint8_t)(lastRow[x] + 1) : 0;
					if (opening)
						out.footFit[t] = true;
					Rgba last = {0, 0, 0, 255};
					bool seen = false;
					for (int y = 0; y < kDunWallRows; y++) {
						Rgba &cc = img[y * kDunTexSize + x];
						if (cc.a) {
							last = cc;
							seen = true;
						} else if (opening && y > lastRow[x]) {
							cc = wallBg[(size_t)(8 + y) * kBgW + 24 + x];
						} else if (!seen && !wallBg.empty()) {
							// (au-dessus du dessin — la sortie du manoir, ses portes ouvertes — : le plafond du
							// passage, tel que le jeu le dessine dans son fond, et non du noir)
							cc = wallBg[(size_t)(8 + y) * kBgW + 24 + x];
						} else {
							cc = last;
						}
					}
				}
			}
			if (out.stairsUp[t][1] > out.stairsUp[t][0])
				for (int y = 0; y < kDunWallRows; y++)
					for (int x = kStairsUpX0; x < kStairsUpX1; x++)
						img[y * kDunTexSize + x].a = 0;
			if (out.stairsHole[t][2] > out.stairsHole[t][0] && out.stairsHole[t][1] <= 0.0f && out.stairsHole[t][2] >= 1.0f)
				for (int i = 0; i < kDunTexSize * kDunTexSize; i++)
					img[i].a = 0; // (l'escalier qui descend : la face ouverte en entier)
			if (baseLayer < 0 && g.vmpMap[t] && !seeThrough && out.kind[t] == kWallFace && top == 0 && out.stairsUp[t][1] <= out.stairsUp[t][0])
				baseLayer = out.typeLayer[t];
			// La porte, à part : dans le jeu, elle se dresse au milieu de sa case. Son pied (le bas
			// du dessin) dit à quelle profondeur : sur la face, il serait à la ligne 96.
			if (g.doorPixels && g.doorAlpha) {
				const uint8_t *dpx = g.doorPixels + (size_t)slot * n, *dal = g.doorAlpha + (size_t)slot * n;
				int foot = -1;
				for (int i = 0; i < n; i++)
					if (dal[i])
						foot = i / kDunTexSize;
				if (foot > 50) {
					out.doorLayer[t] = out.layers;
					out.doorDepth[t] = clampDepth(48.0f / ((float)foot + 1.0f - 48.0f));
					Rgba *dimg = newLayer();
					for (int i = 0; i < n; i++)
						if (dal[i])
							dimg[i] = rgb(dpx[i]);
					// Le plan du fond : les colonnes de la porte, plus, de chaque côté, celles du cadre
					// qui ont la même hauteur qu'elle (les piliers). Sa largeur dit sa profondeur : la
					// largeur entière d'une case y prend 128 / profondeur pixels.
					int dtop = kDunWallRows, dc0 = kDunTexSize, dc1 = -1;
					for (int y = 0; y < kDunWallRows; y++)
						for (int x = 0; x < kDunTexSize; x++)
							if (dal[y * kDunTexSize + x]) {
								dtop = y < dtop ? y : dtop;
								dc0 = x < dc0 ? x : dc0;
								dc1 = x > dc1 ? x : dc1;
							}
					out.doorTopV[t] = (float)dtop / kDunTexSize;
					out.doorFootV[t] = (float)(foot + 1) / kDunTexSize;
					if (g.doorRaise && g.doorRaise[t]) {
						const float lift = (float)g.doorRaise[t] / (float)(foot - dtop + 1);
						out.doorLift[t] = lift > 1.0f ? 1.0f : lift;
					}
					auto sameHeight = [&](int x) {
						int t0 = -1, t1 = -1;
						for (int y = 0; y < kDunWallRows; y++)
							if (al[y * kDunTexSize + x] || dal[y * kDunTexSize + x]) {
								if (t0 < 0)
									t0 = y;
								t1 = y;
							}
						return t0 >= 0 && abs(t0 - dtop) <= 1 && abs(t1 - foot) <= 1;
					};
					int c0 = dc0, c1 = dc1;
					while (c0 > 0 && sameHeight(c0 - 1))
						c0--;
					while (c1 < kDunTexSize - 1 && sameHeight(c1 + 1))
						c1++;
					int pTop = dtop, pFoot = foot;
					// Piliers un peu plus hauts que la porte, posés plus bas qu'elle, un seuil entre eux
					// (manoir de Roland) : on les prend aussi, le plan va du haut des piliers à leur pied.
					if (!(c0 < dc0 - 2 && c1 > dc1 + 2)) {
						auto column = [&](int x, int &t0, int &t1) {
							t0 = -1;
							t1 = -1;
							for (int y = 0; y < kDunWallRows; y++)
								if (al[y * kDunTexSize + x] || dal[y * kDunTexSize + x]) {
									if (t0 < 0)
										t0 = y;
									t1 = y;
								}
						};
						auto pillar = [&](int x) {
							int t0, t1;
							column(x, t0, t1);
							return t0 >= 0 && abs(t0 - dtop) <= 3 && t1 >= foot - 1 && t1 <= foot + 12;
						};
						int a0 = dc0, a1 = dc1;
						while (a0 > 0 && pillar(a0 - 1))
							a0--;
						while (a1 < kDunTexSize - 1 && pillar(a1 + 1))
							a1++;
						if (a0 < dc0 - 2 && a1 > dc1 + 2) {
							c0 = a0;
							c1 = a1;
							for (int x = c0; x <= c1; x++) {
								int t0, t1;
								column(x, t0, t1);
								if (t0 >= 0) {
									pTop = t0 < pTop ? t0 : pTop;
									pFoot = t1 > pFoot ? t1 : pFoot;
								}
							}
						} else {
							// Piliers qui montent jusqu'à un linteau d'une seule pièce au-dessus de la porte,
							// les côtés du renfoncement en biais au-delà (dernier niveau) : les piliers sont
							// les colonnes droites, au même pied, de part et d'autre de la porte ; le plan va
							// du haut de la porte au pied des piliers, le linteau reste sur la face.
							int l0, l1, r0, r1;
							column(dc0 - 1 >= 0 ? dc0 - 1 : 0, l0, l1);
							column(dc1 + 1 < kDunTexSize ? dc1 + 1 : kDunTexSize - 1, r0, r1);
							auto straight = [&](int x, int f) {
								int t0, t1;
								column(x, t0, t1);
								return t0 >= 0 && t0 <= dtop + 3 && abs(t1 - f) <= 1;
							};
							if (dc0 > 0 && dc1 < kDunTexSize - 1 && l0 >= 0 && r0 >= 0 &&
							    l1 >= foot - 1 && l1 <= foot + 12 && r1 >= foot - 1 && r1 <= foot + 12) {
								int b0 = dc0 - 1, b1 = dc1 + 1;
								while (b0 > 0 && straight(b0 - 1, l1))
									b0--;
								while (b1 < kDunTexSize - 1 && straight(b1 + 1, r1))
									b1++;
								if (b0 < dc0 - 2 && b1 > dc1 + 2 && b0 > 0 && b1 < kDunTexSize - 1) {
									c0 = b0;
									c1 = b1;
									pTop = dtop;
									pFoot = l1 > r1 ? l1 : r1;
									pFoot = pFoot > foot ? pFoot : foot;
								}
							}
						}
					}
					const float r = (float)kDunTexSize / (float)(c1 - c0 + 1);
					// Seulement si le cadre a, des deux côtés de la porte, des piliers : sinon la porte reste
					// debout derrière la face.
					const bool pillars = c0 < dc0 - 2 && c1 > dc1 + 2;
					if (dc1 >= dc0 && seeThrough && pillars && r > 1.0f && r < 3.5f && pFoot - pTop > 20) {
						out.planeDepth[t] = r;
						out.planeFront[t] = false; // (voir plus bas)
						out.planeU0[t] = (float)c0 / kDunTexSize;
						out.planeU1[t] = (float)(c1 + 1) / kDunTexSize;
						out.planeTop[t] = (float)pTop / kDunTexSize;
						out.planeFoot[t] = (float)(pFoot + 1) / kDunTexSize;
						for (int x = 0; x < kDunTexSize; x++) {
							int t1 = -1;
							for (int y = 0; y < kDunWallRows; y++)
								if (al[y * kDunTexSize + x] || dal[y * kDunTexSize + x])
									t1 = y;
							out.planeColFoot[t][x] = t1 >= 0 ? (uint8_t)(t1 + 1) : 0;
						}
					} else if (dc1 >= dc0 && seeThrough && out.doorDepth[t] > 1.08f && out.doorDepth[t] < 3.5f) {
						// Les autres portes au fond d'une ouverture (le cadre dessiné sur la face, des piliers
						// jusqu'en haut, sans pied commun avec la porte : grottes...) : le même renfoncement.
						// Le plan est à la profondeur de la porte ; la case entière y prend 128 / profondeur
						// colonnes, au milieu ; ce qui est dessiné de part et d'autre devient les côtés du
						// renfoncement, et chaque colonne du plan est posée au sol.
						const float rd = out.doorDepth[t];
						const int half = (int)lroundf(64.0f / rd);
						const int p0 = 64 - half, p1 = 64 + half - 1;
						int top = dtop;
						for (int x = p0; x <= p1; x++)
							for (int y = 0; y < top; y++)
								if (al[y * kDunTexSize + x] || dal[y * kDunTexSize + x]) {
									top = y;
									break;
								}
						if (p0 > 2 && p1 < kDunTexSize - 3 && dc0 >= p0 - 2 && dc1 <= p1 + 2 && foot - top > 20) {
							out.planeDepth[t] = rd;
							// (dans les mines, les montants de bois sont droits, de face, et le bouton qui ouvre
							// la porte est sur l'un d'eux : ils restent sur la face, pas en côtés de renfoncement)
							out.planeFront[t] = false;
							out.planeU0[t] = (float)p0 / kDunTexSize;
							out.planeU1[t] = (float)(p1 + 1) / kDunTexSize;
							out.planeTop[t] = (float)top / kDunTexSize;
							out.planeFoot[t] = (float)(foot + 1) / kDunTexSize;
							for (int x = 0; x < kDunTexSize; x++) {
								int t1 = -1;
								for (int y = 0; y < kDunWallRows; y++)
									if (al[y * kDunTexSize + x] || dal[y * kDunTexSize + x])
										t1 = y;
								out.planeColFoot[t][x] = t1 >= 0 ? (uint8_t)(t1 + 1) : 0;
							}
						}
					}
				}
			}
		}
		if (baseLayer >= 0)
			for (uint8_t pt : pendingBase)
				out.typeLayer[pt] = baseLayer;
		out.baseWallLayer = baseLayer;
		// Deux dalles qui se suivent, la seconde dessinée plus bas : c'est la même, enfoncée.
		// (les dalles vont par deux : levée et enfoncée ; un dessin seul, une flaque d'eau, reste à plat)
		bool pairOk[256] = {false};
		for (int t = 2; t < 256; t++)
			if (out.plateR[t] > 0.0f && out.plateR[t - 1] > 0.0f && out.plateFoot[t] == out.plateFoot[t - 1] + 1) {
				out.platePressed[t] = true;
				pairOk[t] = pairOk[t - 1] = true;
			}
		// (une grille seule — celle d'une trappe à feu éteinte, rectangulaire — est posée à plat au milieu
		// de la case, sous le feu, à sa vraie taille ; une dalle seule, ronde, reste une dalle, comme les
		// dalles à presser des mines)
		for (int t = 1; t < 256; t++)
			if (out.plateR[t] > 0.0f && !pairOk[t] && !out.plateRound[t])
				out.plateGrate[t] = true;
	}

	// Le fond (plafond et sol), comme le jeu le dessine quand aucun mur ne cache la vue.
	int bgPage = g.vmpMap[1] ? g.vmpMap[1] : 1;
	if ((bgPage - 1) * kPageLen + 330 <= g.vmpLen) {
		std::vector<Rgba> bg((size_t)kBgW * kBgH, Rgba{0, 0, 0, 255});
		drawEntries(g, bg.data(), kBgW, g.vmp + (bgPage - 1) * kPageLen, 22, 15);
		out.floorLayer = out.layers++;
		out.ceilingLayer = out.layers++;
		out.rgba.resize(out.layers * layerBytes, 0);
		Rgba *floor = (Rgba *)&out.rgba[out.floorLayer * layerBytes];
		Rgba *ceil = (Rgba *)&out.rgba[out.ceilingLayer * layerBytes];
		// Le sol : la bande la plus proche du joueur (lignes 104 à 119, sous le mur à un pas) est vue
		// presque de dessus ; étirée en hauteur et répétée deux fois, elle redonne le dallage.
		// (1.4) La Tour blanche : le sol d'une case entière, celle devant le joueur — entre le bas du mur à un pas (ligne
		// 104, 128 pixels de large) et celui du mur à deux pas (ligne 76, 80 pixels) —, redressé avec la
		// perspective (l'horizon vers la ligne 29). La bande étirée faisait des dalles de travers, qui ne
		// s'emboîtaient pas d'une case à l'autre (la Tour blanche).
		for (int j = 0; j < kDunTexSize && !g.floorWholeBlock && !g.floorNearPale; j++) {
			int sy = 104 + (j * 16 * 2 / kDunTexSize) % 16;
			for (int i = 0; i < kDunTexSize; i++)
				floor[j * kDunTexSize + i] = bg[sy * kBgW + 24 + i];
		}
		for (int j = 0; j < kDunTexSize && g.floorWholeBlock; j++) {
			const float v = ((float)j + 0.5f) / kDunTexSize; // (0 : le fond de la case, 1 : son bord proche)
			const float z = 1.6f - 0.6f * v;                    // (la distance, en distances du mur à un pas)
			int sy = (int)(29.3f + 74.7f / z);
			sy = sy < 0 ? 0 : sy >= kBgH ? kBgH - 1 : sy;
			const float w = 128.0f / z;
			for (int i = 0; i < kDunTexSize; i++) {
				int sx = (int)(88.0f + (((float)i + 0.5f) / kDunTexSize - 0.5f) * w);
				sx = sx < 0 ? 0 : sx >= kBgW ? kBgW - 1 : sx;
				floor[j * kDunTexSize + i] = bg[sy * kBgW + sx];
			}
		}
		// (1.6.1) La Tour blanche aussi : chaque ligne ramenée à la teinte et à la clarté des plus proches. Le
		// jeu assombrit le sol avec la distance : redressé, le fond de la case était plus sombre que son bord,
		// des dalles inégales d'une case à l'autre ; dans le jeu, elles sont toutes d'un ton pâle égal.
		if (g.floorWholeBlock) {
			const int N = kDunTexSize;
			float ref[3] = {0, 0, 0};
			for (int j = N - N / 8; j < N; j++)
				for (int i = 0; i < N; i++) {
					const Rgba &c = floor[j * N + i];
					ref[0] += c.r;
					ref[1] += c.g;
					ref[2] += c.b;
				}
			for (float &r : ref)
				r /= (float)((N / 8) * N);
			// (la clarté des lignes lissée — une droite ajustée sur toute la case — : seul l'assombrissement de la
			// distance est retiré ; les joints entre les dalles, des lignes plus sombres, restent)
			double sj = 0, sjj = 0, sl = 0, sjl = 0;
			for (int j = 0; j < N; j++) {
				float acc = 0.0f;
				for (int i = 0; i < N; i++) {
					const Rgba &c = floor[j * N + i];
					acc += 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
				}
				sj += j;
				sjj += (double)j * j;
				sl += acc / N;
				sjl += (double)j * acc / N;
			}
			const double den = N * sjj - sj * sj;
			const double slope = den != 0.0 ? (N * sjl - sj * sl) / den : 0.0, icpt = (sl - slope * sj) / N;
			const float refL = 0.3f * ref[0] + 0.59f * ref[1] + 0.11f * ref[2];
			for (int j = 0; j < N; j++) {
				const float rowL = (float)(icpt + slope * j);
				for (int i = 0; i < N; i++) {
					Rgba &c = floor[j * N + i];
					const float l = 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
					// (la teinte des lignes proches, à la clarté de ce pixel ramenée à celle du bord proche)
					const float k = rowL > 1.0f && refL > 1.0f ? std::min(1.8f, l / rowL) : 1.0f;
					c.r = (uint8_t)std::min(255.0f, ref[0] * k);
					c.g = (uint8_t)std::min(255.0f, ref[1] * k);
					c.b = (uint8_t)std::min(255.0f, ref[2] * k);
				}
			}
		}
		// (1.19) La Tour blanche : un dallage neuf, dessiné ici, à la teinte pâle du sol du jeu — la texture redressée restait
		// brouillée. Du marbre poli : quatre grandes dalles par case, leurs joints fins, un losange d'ardoise à chaque
		// rencontre, de légères veines. Il se raccorde d'une case à l'autre.
		if (g.floorWholeBlock) {
			const int N = kDunTexSize, T = N / 2;
			float ref[3] = {0, 0, 0};
			for (int i = 0; i < N * N; i++) {
				ref[0] += floor[i].r;
				ref[1] += floor[i].g;
				ref[2] += floor[i].b;
			}
			const float lum = (0.3f * ref[0] + 0.59f * ref[1] + 0.11f * ref[2]) / (float)(N * N);
			for (float &r : ref)
				r = 1.10f * (0.45f * r / (float)(N * N) + 0.55f * lum); // (la teinte du jeu, adoucie, un peu plus claire)
			ref[1] *= 0.975f;
			ref[2] *= 1.05f;
			const float w = 6.2831853f / (float)N;
			for (int j = 0; j < N; j++)
				for (int i = 0; i < N; i++) {
					const int ti = i / T, tj = j / T, u = i % T, v = j % T;
					const float x = (float)i * w, y = (float)j * w, turn = (ti ^ tj) ? 1.0f : -1.0f;
					// (les veines : des lignes sinueuses, en diagonale, dans l'autre sens d'une dalle à l'autre)
					const float bend = 1.1f * sinf(2.0f * y + 1.3f + 2.0f * (float)ti) + 0.6f * sinf(3.0f * x - 2.0f * y + 1.7f * (float)tj) + 0.35f * sinf(7.0f * x + 5.0f * y);
					const float vein = powf(1.0f - fabsf(sinf(x * 1.0f + turn * y * 1.0f + bend)), 9.0f);
					const float cloud = sinf(2.0f * x + turn * 1.0f * y + bend) * sinf(3.0f * y - x);
					float k = 1.05f + 0.018f * turn + 0.022f * cloud - 0.10f * vein;
					const int e = std::min(std::min(u, v), std::min(T - 1 - u, T - 1 - v));
					if (e == 0)
						k = 0.66f; // le joint
					else if (e == 1)
						k *= u == 1 || v == 1 ? 1.07f : 0.93f; // son biseau : clair d'un côté, sombre de l'autre
					float c[3] = {ref[0] * k, ref[1] * k, ref[2] * k};
					// le losange, aux coins des dalles
					const int du = std::min(u, T - 1 - u), dv = std::min(v, T - 1 - v), m = du + dv;
					if (m <= 9) {
						const float s2 = m == 9 ? 0.60f : m == 8 ? 0.78f : 0.52f + 0.05f * cloud;
						c[0] = lum * s2 * 0.96f;
						c[1] = lum * s2 * 0.94f;
						c[2] = lum * s2 * 1.18f;
					}
					Rgba &o = floor[j * N + i];
					o.r = (uint8_t)std::max(0.0f, std::min(255.0f, c[0]));
					o.g = (uint8_t)std::max(0.0f, std::min(255.0f, c[1]));
					o.b = (uint8_t)std::max(0.0f, std::min(255.0f, c[2]));
				}
		}
		// (1.5) Le manoir de Roland : des dalles irrégulières, pâles près du joueur, assombries au loin. Le sol
		// proche — des lignes 88 à 119, redressé avec la perspective — sur une demi-case, puis en miroir sur
		// l'autre, sans couture ; chaque ligne ramenée à la clarté des plus proches : d'un ton pâle uni. (La
		// bande étirée faisait des dalles en cône tronqué qui se répétaient.)
		if (g.floorNearPale) {
			const int N = kDunTexSize, H2 = N / 2;
			std::vector<Rgba> half((size_t)N * H2);
			for (int j = 0; j < H2; j++) {
				const float v = ((float)j + 0.5f) / H2;      // (0 : le plus loin, 1 : le plus proche)
				const float z = 1.27f - (1.27f - 0.84f) * v; // (en distances du mur à un pas)
				int sy = (int)(29.3f + 74.7f / z);
				sy = sy < 0 ? 0 : sy >= kBgH ? kBgH - 1 : sy;
				const float w = 128.0f / z;
				for (int i = 0; i < N; i++) {
					int sx = (int)(88.0f + (((float)i + 0.5f) / N - 0.5f) * w);
					sx = sx < 0 ? 0 : sx >= kBgW ? kBgW - 1 : sx;
					half[(size_t)j * N + i] = bg[sy * kBgW + sx];
				}
			}
			std::vector<float> rowL(H2, 0.0f);
			for (int j = 0; j < H2; j++) {
				float acc = 0.0f;
				for (int i = 0; i < N; i++) {
					const Rgba &c = half[(size_t)j * N + i];
					acc += 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
				}
				rowL[j] = acc / N;
			}
			// (la teinte et la clarté des lignes les plus proches ; chaque pixel garde seulement son écart à la
			// clarté de sa ligne : les joints, les reliefs)
			float ref[3] = {0, 0, 0};
			for (int j = H2 - H2 / 8; j < H2; j++)
				for (int i = 0; i < N; i++) {
					const Rgba &c = half[(size_t)j * N + i];
					ref[0] += c.r;
					ref[1] += c.g;
					ref[2] += c.b;
				}
			for (float &r : ref)
				r /= (float)((H2 / 8) * N);
			for (int j = 0; j < H2; j++) {
				for (int i = 0; i < N; i++) {
					Rgba &c = half[(size_t)j * N + i];
					const float l = 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
					const float k = rowL[j] > 1.0f ? std::min(1.8f, l / rowL[j]) : 1.0f;
					c.r = (uint8_t)std::min(255.0f, ref[0] * k);
					c.g = (uint8_t)std::min(255.0f, ref[1] * k);
					c.b = (uint8_t)std::min(255.0f, ref[2] * k);
				}
			}
			for (int j = 0; j < N; j++) {
				const int hj = j < H2 ? j : N - 1 - j;
				for (int i = 0; i < N; i++)
					floor[j * N + i] = half[(size_t)hj * N + i];
			}
		}
		// Le plafond : la case devant le joueur, entre le haut du mur à un pas (ligne 8, 128 pixels
		// de large) et le haut du mur à deux pas (ligne 16, 80 pixels).
		sampleTrapezoid(bg.data(), ceil, 16.0f, 8.0f, 80.0f, 128.0f);
		// (un vrai plafond quand on connaît la région : caissons, poutres, roche, cimes)
		// (la pierre : parmi les murs pleins de la région, celui dont le milieu est le plus gris, et assez
		// clair ; Urbish, tout en bois, a un plafond de planches dessiné, comme les autres régions)
		const Rgba *stoneWall = nullptr;
		if (g.stoneCeiling) {
			const int N = kDunTexSize, R = kDunWallRows;
			float bestSat = 1e9f;
			// (d'abord les murs ordinaires du niveau, les types 1 et 2 : une paroi ornée — une serrure, une
			// plaque de métal grise — passait pour la pierre la plus grise)
			for (int pass = 0; pass < 2 && !stoneWall; pass++)
			for (int t = 1; t < 256; t++) {
				if (pass == 0 && t > 2)
					break;
				if (out.typeLayer[t] < 0 || out.kind[t] != kWallFace || out.doorLayer[t] >= 0 || out.stairsHole[t][2] > 0.0f || out.stairsArtLayer[t] >= 0)
					continue;
				if (pass == 1 && g.wallFlags && (g.wallFlags[t] & 0x80))
					continue;
				const Rgba *w = (const Rgba *)&out.rgba[(size_t)out.typeLayer[t] * layerBytes];
				float sat = 0.0f, lum = 0.0f;
				int n = 0;
				bool full = true;
				for (int y = R * 12 / 100; y < R * 88 / 100 && full; y += 2)
					for (int x = N * 22 / 100; x < N * 78 / 100; x += 2) {
						const Rgba &c = w[y * N + x];
						if (!c.a) {
							full = false;
							break;
						}
						const int mx = std::max(c.r, std::max(c.g, c.b)), mn = std::min(c.r, std::min(c.g, c.b));
						sat += (float)(mx - mn);
						lum += (float)(c.r + c.g + c.b) / 3.0f;
						n++;
					}
				// (assez clair : une paroi noire est grise aussi)
				const float score = n ? (sat / n) / std::max(1.0f, lum / n) : 1e9f;
				if (full && n && lum / n > 50.0f && score < bestSat) {
					bestSat = score;
					stoneWall = w;
				}
			}
		}
		if (g.stoneCeiling && stoneWall) {
			// Les mines : la pierre du milieu de leur paroi (sans les poteaux de bois des bords), étirée
			// sur la case, un peu plus sombre.
			const int N = kDunTexSize, R = kDunWallRows;
			const int sx0 = N * 22 / 100, sx1 = N * 78 / 100, sy0 = R * 12 / 100, sy1 = R * 88 / 100;
			for (int j = 0; j < N; j++)
				for (int i = 0; i < N; i++) {
					const Rgba c = stoneWall[(sy0 + j * (sy1 - sy0) / N) * N + sx0 + i * (sx1 - sx0) / N];
					ceil[j * N + i] = Rgba{(uint8_t)(c.r * 4 / 5), (uint8_t)(c.g * 4 / 5), (uint8_t)(c.b * 4 / 5), 255};
				}
		} else if (g.ceilingStyle > 0) {
			Rgba skyCol = {70, 90, 140, 255};
			float best = -1.0f;
			for (int y = 0; y < 20; y++)
				for (int x = 60; x < 116; x++) {
					const Rgba &c = bg[y * kBgW + x];
					const float bl = (float)c.b - 0.5f * ((float)c.r + (float)c.g);
					if (bl > best && bl >= 8.0f) {
						best = bl;
						skyCol = c;
					}
				}
			const Rgba *wall = out.baseWallLayer >= 0 ? (const Rgba *)&out.rgba[(size_t)out.baseWallLayer * layerBytes] : nullptr;
			makeCeiling(g.ceilingStyle, bg.data(), wall, skyCol, ceil);
		}
		// (1.22) Les grottes (les bandits du Northwood, le Draracle) : la bande de sol étirée donnait de longues traînées
		// grises et vertes. La roche du plafond, sans trou ni trappe, tournée d'un demi-tour pour ne pas s'y refléter.
		if (g.floorAsCeiling)
			for (int i = 0; i < kDunTexSize * kDunTexSize; i++)
				floor[i] = ceil[kDunTexSize * kDunTexSize - 1 - i];
		// Dehors : le ciel, de la couleur du haut de l'image de fond (au centre, entre les arbres),
		// plus clair au zénith, plus sombre vers l'horizon.
		if (g.outdoor) {
			float sum[3] = {0, 0, 0}, best = -1.0f;
			Rgba sky = {40, 50, 90, 255};
			for (int y = 0; y < 20; y++)
				for (int x = 60; x < 116; x++) {
					const Rgba &c = bg[y * kBgW + x];
					float bl = (float)c.b - 0.5f * ((float)c.r + (float)c.g);
					if (bl > best) {
						best = bl;
						sky = c;
					}
					sum[0] += c.r; sum[1] += c.g; sum[2] += c.b;
				}
			if (best < 8.0f)
				sky = Rgba{70, 90, 140, 255};
			out.skyLayer = out.layers++;
			out.rgba.resize(out.layers * layerBytes, 0);
			Rgba *img = (Rgba *)&out.rgba[out.skyLayer * layerBytes];
			for (int j = 0; j < kDunTexSize; j++) {
				float t = (float)j / (kDunTexSize - 1); // 0 zénith, 1 horizon
				float k = 1.25f - 0.75f * t;
				for (int i = 0; i < kDunTexSize; i++) {
					int r = (int)(sky.r * k), gg = (int)(sky.g * k), b = (int)(sky.b * k);
					img[j * kDunTexSize + i] = Rgba{(uint8_t)(r > 255 ? 255 : r), (uint8_t)(gg > 255 ? 255 : gg), (uint8_t)(b > 255 ? 255 : b), 255};
				}
			}
		}
	}
}

void applyLandscapeView(DungeonTextures &tex, int type, const uint8_t *rgb) {
	if (type <= 0 || type > 255 || !rgb || !tex.sceneryNear[type] || tex.typeLayer[type] < 0)
		return;
	const size_t layerBytes = (size_t)kDunTexSize * kDunTexSize * 4;
	if ((size_t)(tex.typeLayer[type] + 1) * layerBytes > tex.rgba.size())
		return;
	uint8_t *img = &tex.rgba[(size_t)tex.typeLayer[type] * layerBytes];
	for (int y = 0; y < kDunTexSize; y++)
		for (int x = 0; x < kDunTexSize; x++) {
			const int sy = 8 + (y < kDunWallRows ? y : kDunWallRows - 1), sx = 24 + x;
			const uint8_t *q = rgb + ((size_t)sy * 176 + sx) * 3;
			uint8_t *d = img + ((size_t)y * kDunTexSize + x) * 4;
			d[0] = q[0];
			d[1] = q[1];
			d[2] = q[2];
			d[3] = 255;
		}
}

void applyPlacePicture(DungeonTextures &tex, int type, const uint8_t *rgb, bool flat) {
	if (type <= 0 || type > 255 || !rgb || tex.kind[type] != kWallFace || tex.planeDepth[type] > 0.0f)
		return;
	const size_t layerBytes = (size_t)kDunTexSize * kDunTexSize * 4;
	tex.rgba.resize((size_t)(tex.layers + 1) * layerBytes, 0);
	uint8_t *img = &tex.rgba[(size_t)tex.layers * layerBytes];
	// 176 x 120 ramenés à 128 x 96 : chaque pixel du mur, la moyenne des pixels de l'image qu'il couvre
	for (int y = 0; y < kDunTexSize; y++)
		for (int x = 0; x < kDunTexSize; x++) {
			uint8_t *d = img + ((size_t)y * kDunTexSize + x) * 4;
			const int yy = y < kDunWallRows ? y : kDunWallRows - 1;
			const int sx0 = x * 176 / kDunTexSize, sx1 = (x + 1) * 176 / kDunTexSize;
			const int sy0 = yy * 120 / kDunWallRows, sy1 = (yy + 1) * 120 / kDunWallRows;
			int sum[3] = {0, 0, 0}, n = 0;
			for (int sy = sy0; sy < sy1; sy++)
				for (int sx = sx0; sx < sx1; sx++, n++)
					for (int k = 0; k < 3; k++)
						sum[k] += rgb[((size_t)sy * 176 + sx) * 3 + k];
			for (int k = 0; k < 3; k++)
				d[k] = (uint8_t)(n ? sum[k] / n : 0);
			d[3] = 255;
		}
	tex.typeLayer[type] = tex.layers++;
	tex.place[type] = true;
	// (0.98) Lyle dans sa cellule : l'image à plat sur le mur, comme un tableau ; de côté, on voyait le vide
	// de la case et l'image de profil, au fond)
	if (flat)
		tex.scenery[type] = false;
	// (le jeu la dessine sur toute sa vue : un clic sur le mur va là où il la dessine)
	tex.picBox[type][0] = -24; tex.picBox[type][1] = -8; tex.picBox[type][2] = 176; tex.picBox[type][3] = 120;
}


// Où le jeu dessine un point du sol (x, z en coordonnées du niveau) dans sa vue 320 x 200 : même calcul
// que le sol de pickDungeon. Faux si le point est hors de la vue (derrière, trop loin, de côté).
} // namespace lolvr

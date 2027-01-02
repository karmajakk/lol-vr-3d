// lol-vr — interface détachée : ce que partagent les fichiers ui*.cpp (types, constantes, Ui::Impl).
// (1.6 : ui.cpp découpé — ui.cpp : l'interface publique ; ui_compose.cpp : les fenêtres recomposées
// de l'image du jeu ; ui_pages.cpp : les fenêtres dessinées par l'application (menu VR, aide, clavier,
// notes) ; ui_frame.cpp : chaque image, la pose des fenêtres, la visée, les clics, la scène.)
#pragma once

#include "ui.h"

#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <GLES3/gl3.h>

#include "font8x16.h"
#include "room.h"

#ifndef GL_SRGB8_ALPHA8
#define GL_SRGB8_ALPHA8 0x8C43
#endif

namespace lolvr {
namespace uiimpl {


// --- Zones de l'écran du jeu (pixels, image 320x200) ------------------------------------------

struct Source {
	float x, y, w, h;
};

// Clavier : grille de 11 colonnes sur 5 rangées (1.10 : plus de rangée du haut).
const int kCellW = 46, kCellH = 40, kCols = 11, kRows = 5;
// Menu du poignet : engrenage et petit menu
const int kMenuSplit = 196, kWristSplit = 244; // réglages VR : où s'arrête le nom et commence sa valeur (« Fenêtres du poignet » : noms plus longs)
const int kGearSize = 64, kHintW = 440, kHintH = 84, kTipMaxH = 236, kMenuMaxRows = 7; // (kMenuW, kMenuRowH, kMenuFootH : ui.h)
// Panneau d'aide
const int kHelpW = 640, kHelpH = 520, kChooserH = 772; // (le choix du premier lancement : un peu plus haut, pour les crédits et « Confirmer »)
const int kInfoH = 0; // (plus de lignes d'information sous les touches)
const int kKbW = kCellW * kCols, kKbH = kCellH * kRows + kInfoH;

// L'atlas : le bandeau, le nom du niveau, la carte (carrée), la légende.
// (la page du jeu, 320 x 200, en pixels doublés, sous le bandeau)
const int kAtlasW = 640, kAtlasH = 400;
const float kWristMapMinHalfW = 0.05f, kWristMapMaxHalfW = 0.20f; // (0.95) la carte au poignet : 10 à 40 cm
const float kWristMenuMinScale = 0.00025f, kWristMenuMaxScale = 0.0012f; // (0.96) les menus au poignet (le menu : 9 à 43 cm)
// La case vide en bas à droite de la page du jeu : on y écrit « Fermer » (pixels de la fenêtre).
const int kAtlasCloseX0 = 553, kAtlasCloseX1 = 630, kAtlasCloseY0 = 352, kAtlasCloseY1 = 390;

const Source kSources[kUiPanelCount] = {
	{0, 0, 100, 150},    // à droite : recomposé (voir compose), taille variable
	{83, 178, 237, 22},  // inventaire
	{0, 0, 236, 40},     // à gauche : recomposé, bandeau, (parchemin des sorts,) messages
	{0, 0, (float)kAtlasW, (float)kAtlasH}, // l'atlas, dessiné par l'application
	{288, 0, 32, 122},   // la colonne de la boussole, détachée (recomposée)
	{0, 0, (float)kKbW, (float)kKbH},
	{0, 0, (float)kHelpW, (float)kHelpH},
};

// Fenêtres recomposées : des morceaux de l'image du jeu recopiés dans une petite image, chacun à
// sa place et à sa taille (d* : dans la petite image, s* : dans l'image du jeu 320 x 200).
struct Piece {
	int dx, dy, dw, dh, sx, sy, sw, sh;
	bool contains(float x, float y) const { return x >= dx && y >= dy && x < dx + dw && y < dy + dh; }
};
struct Composite {
	int texW = 0, texH = 0;
	GLuint tex = 0;
	std::vector<uint8_t> px;
	std::vector<Piece> pieces;
	int w = 0, h = 0;      // partie utilisée
	uint32_t serial = 0;
	int key = -1;          // nombre de personnages, fenêtre éteinte... : refaire si cela change
};
const int kCompParty = 0, kCompSpells = 1, kCompAtlas = 2, kCompInv = 3, kCompColumn = 4;
const int kCompTexW[5] = {240, 300, kAtlasW, 240, 32}, kCompTexH[5] = {64, 288, kAtlasH, 132, 124};
const int kSpellTabH = 0; // (plus de bandeau au-dessus du livre de sorts) // bandeau du haut de la fenêtre de gauche : ouvrir ou replier le livre de sorts

// Les pixels du jeu sont 1,2 fois plus hauts que larges ; ceux du clavier sont carrés.
inline float pixelAspect(int id) {
	return id >= kPanelKeyboard ? 1.0f : 1.2f;
}

struct Key {
	int col, row, span;
	std::string label, shiftLabel;
	unsigned key; // code ASCII envoyé au jeu, 0 pour une touche spéciale
	int action;   // UiAction, ou -1 pour la touche Maj
};

struct Quad {
	Vec3 c = {0, 0, 0}, r = {1, 0, 0}, u = {0, 1, 0};
	float hw = 0.1f, hh = 0.1f;
};

// Intersection d'un rayon avec un rectangle. x, y : position en demi-dimensions (-1..1 à l'intérieur).
inline bool rayQuad(Vec3 origin, Vec3 dir, const Quad &q, float &t, float &x, float &y) {
	Vec3 n = cross(q.r, q.u);
	float denom = dot(dir, n);
	if (fabsf(denom) < 1e-5f)
		return false;
	t = dot(q.c - origin, n) / denom;
	if (t <= 0.0f)
		return false;
	Vec3 dlt = origin + dir * t - q.c;
	x = dot(dlt, q.r) / q.hw;
	y = dot(dlt, q.u) / q.hh;
	return true;
}

inline Vec3 directionFor(float yaw, float pitch) {
	return {-sinf(yaw) * cosf(pitch), sinf(pitch), -cosf(yaw) * cosf(pitch)};
}

// --- La police et les couleurs du jeu -----------------------------------------------------------

// La police des menus du jeu (FONT9P.FNT, format DOSFont de Westwood) : chaque caractère a sa
// largeur (l'espace qui le suit comprise), 9 pixels de haut, un bit de couleur par pixel.
struct GameFont {
	std::vector<uint8_t> data;
	int glyphs = 0, height = 0, bitmaps = 0, widths = 0, heights = 0;
	bool ok() const { return glyphs > 0; }
	int u16(size_t o) const { return o + 1 < data.size() ? (int)(data[o] | (data[o + 1] << 8)) : -1; }
	bool parse(std::vector<uint8_t> &&d) {
		data = std::move(d);
		glyphs = 0;
		if (data.size() < 16 || u16(2) != 0x0500)
			return false;
		const int desc = u16(4);
		if (desc < 0 || desc + 5 >= (int)data.size())
			return false;
		const int n = data[desc + 3] + 1;
		height = data[desc + 4];
		bitmaps = u16(6);
		widths = u16(8);
		heights = u16(12);
		const int size = (int)data.size();
		if (height < 4 || height > 16 || bitmaps < 0 || widths < 0 || heights < 0 || bitmaps + 2 * n > size || widths + n > size || heights + 2 * n > size)
			return false;
		glyphs = n;
		return true;
	}
	int width(unsigned c) const { return c < (unsigned)glyphs ? data[widths + c] : 0; }
};
extern GameFont g_font; // (défini dans ui.cpp)

const unsigned char kDegree = 0xB0;
// Latin-1 -> code du jeu (page de code 437 des PC de l'époque) pour les lettres accentuées.
inline unsigned gameCode(unsigned char c) {
	static const unsigned char from[] = {0xE9, 0xE8, 0xEA, 0xEB, 0xE0, 0xE2, 0xE4, 0xE7, 0xC7, 0xC9 /* É : E, plus lisible */, 0xEE, 0xEF, 0xF4, 0xF6, 0xFB, 0xF9, 0xFC, 0xC4, 0xD6, 0xDC, 0xE1, 0xED, 0xF3, 0xFA, 0xF1, 0xD1, 0xDF,
	                                     0xC0, 0xC2, 0xC8, 0xCA, 0xCB, 0xCE, 0xCF, 0xD4, 0xD9, 0xDB}; // (1.27.2) les majuscules que ce code n'a pas : sans accent, plutôt que « ? »
	static const unsigned char to[] = {130, 138, 136, 137, 133, 131, 132, 135, 128, 'E', 140, 139, 147, 148, 150, 151, 129, 142, 153, 154, 160, 161, 162, 163, 164, 165, 225, 'A', 'A', 'E', 'E', 'E', 'I', 'I', 'O', 'U', 'U'};
	if (c < 128)
		return c;
	for (size_t i = 0; i < sizeof(from); i++)
		if (from[i] == c)
			return to[i];
	return '?';
}

// Le texte dans la langue de l'application : anglais, français ou allemand.
inline const char *tr(int lang, const char *en, const char *fr, const char *de) { return lang == kLangFrench ? fr : lang == kLangGerman ? de : en; }

// Les couleurs du menu des options du jeu : terre cuite, reliefs clair et sombre, texte or,
// titre blanc ; le bleu du choix en cours du menu principal.
struct Rgb {
	uint8_t r, g, b;
};
const Rgb kFace = {164, 89, 77}, kLight = {206, 124, 100}, kDark = {119, 52, 48};
const Rgb kGold = {246, 207, 121}, kWhite = {255, 255, 255}, kBlue = {79, 192, 255}, kPale = {240, 228, 204};

// --- Dessin des fenêtres ------------------------------------------------------------------------

struct Canvas {
	int w, h;
	std::vector<uint8_t> px;
	// (1.28.2) Dessiner par carrés de 2 pixels, comme le menu du jeu dont chaque pixel en fait deux ici : l'image se lit alors
	// à sa vraie taille, aussi nette que lui. Le petit texte (échelle 1) garde ses pixels.
	bool grid = false;
	void rect(int x0, int y0, int x1, int y1, uint8_t r, uint8_t g, uint8_t b) {
		if (grid && (x1 - x0 > 1 || y1 - y0 > 1)) {
			x0 &= ~1; y0 &= ~1;
			x1 = std::max(x0 + 2, x1 & ~1);
			y1 = std::max(y0 + 2, y1 & ~1);
		}
		for (int y = y0 < 0 ? 0 : y0; y < y1 && y < h; y++)
			for (int x = x0 < 0 ? 0 : x0; x < x1 && x < w; x++) {
				uint8_t *p = &px[((size_t)y * w + x) * 4];
				p[0] = r; p[1] = g; p[2] = b; p[3] = 255;
			}
	}
	void rect(int x0, int y0, int x1, int y1, Rgb c) { rect(x0, y0, x1, y1, c.r, c.g, c.b); }
	void text(const std::string &s, int x, int y, int scale, uint8_t r, uint8_t g, uint8_t b) {
		for (size_t i = 0; i < s.size(); i++) {
			unsigned ch = (unsigned char)s[i];
			if (ch < 32)
				continue;
			const uint8_t *glyph = kFont8x16[ch - 32];
			for (int gy = 0; gy < 16; gy++)
				for (int gx = 0; gx < 8; gx++)
					if (glyph[gy] & (0x80 >> gx))
						rect(x + ((int)i * 8 + gx) * scale, y + gy * scale, x + ((int)i * 8 + gx + 1) * scale, y + (gy + 1) * scale, r, g, b);
		}
	}

	// L'écriture du jeu (Latin-1), à `scale` pixels par pixel de la police. Sans la police du jeu, la
	// police 8 x 16 (à peu près la même taille à l'échelle 2).
	static int fallbackScale(int scale) { return scale >= 3 ? 2 : 1; }
	static int textW(const std::string &s, int scale) {
		if (!g_font.ok())
			return (int)s.size() * 8 * fallbackScale(scale);
		int w = 0;
		for (unsigned char ch : s)
			w += ch == kDegree ? 5 : g_font.width(gameCode(ch));
		return w * scale;
	}
	static int textH(int scale) { return g_font.ok() ? g_font.height * scale : 16 * fallbackScale(scale); }
	void glyph(unsigned c, int x, int y, int s, Rgb col) {
		if (c >= (unsigned)g_font.glyphs)
			return;
		const std::vector<uint8_t> &d = g_font.data;
		int src = g_font.u16((size_t)g_font.bitmaps + 2 * c);
		const int w = d[(size_t)g_font.widths + c], h1 = d[(size_t)g_font.heights + 2 * c], h2 = d[(size_t)g_font.heights + 2 * c + 1];
		if (src <= 0 || !w)
			return;
		for (int row = 0; row < h2; row++) {
			uint8_t b = 0;
			for (int i = 0; i < w; i++) {
				int v;
				if (i & 1) {
					v = b >> 4;
				} else {
					if (src >= (int)d.size())
						return;
					b = d[(size_t)src++];
					v = b & 15;
				}
				if (v)
					rect(x + i * s, y + (h1 + row) * s, x + (i + 1) * s, y + (h1 + row + 1) * s, col);
			}
		}
	}
	void gameLine(const std::string &s, int x, int y, int scale, Rgb col) {
		for (unsigned char ch : s) {
			if (ch == kDegree) { // (le jeu n'a pas ce signe : un petit rond, en haut)
				for (int k = 0; k < 2; k++) {
					rect(x + scale * (1 + k), y + scale, x + scale * (2 + k), y + 2 * scale, col);
					rect(x + scale * (1 + k), y + 4 * scale, x + scale * (2 + k), y + 5 * scale, col);
					rect(x + 3 * k * scale, y + scale * 2, x + (3 * k + 1) * scale, y + 4 * scale, col);
				}
				x += 5 * scale;
				continue;
			}
			unsigned c = gameCode(ch);
			glyph(c, x, y, scale, col);
			x += g_font.width(c) * scale;
		}
	}
	// Comme dans le jeu : une ombre à gauche et dessous.
	void gtext(const std::string &s, int x, int y, int scale, Rgb col, Rgb shadow = kDark) {
		if (!g_font.ok()) {
			const int fs = fallbackScale(scale);
			text(s, x - fs, y + fs, fs, shadow.r, shadow.g, shadow.b);
			text(s, x, y, fs, col.r, col.g, col.b);
			return;
		}
		gameLine(s, x, y + scale, scale, shadow);
		gameLine(s, x - scale, y, scale, shadow);
		gameLine(s, x - scale, y + scale, scale, shadow);
		gameLine(s, x, y, scale, col);
	}
	void gcenter(const std::string &s, int x0, int x1, int y, int scale, Rgb col) { gtext(s, x0 + (x1 - x0 - textW(s, scale)) / 2, y, scale, col); }
	// La plus grande échelle (jusqu'à maxScale) où le texte tient dans maxW.
	// (1.8) Une image RVBA réduite à n x n (la moyenne des pixels couverts), posée en x, y
	void icon(const std::vector<uint8_t> &src, int sw, int sh, int x, int y, int n) {
		for (int j = 0; j < n; j++)
			for (int i = 0; i < n; i++) {
				const int X0 = i * sw / n, X1 = std::max(X0 + 1, (i + 1) * sw / n), Y0 = j * sh / n, Y1 = std::max(Y0 + 1, (j + 1) * sh / n);
				int c[3] = {0, 0, 0}, k = 0;
				for (int v = Y0; v < Y1; v++)
					for (int u = X0; u < X1; u++, k++)
						for (int q = 0; q < 3; q++)
							c[q] += src[((size_t)v * sw + u) * 4 + q];
				rect(x + i, y + j, x + i + 1, y + j + 1, Rgb{(uint8_t)(c[0] / k), (uint8_t)(c[1] / k), (uint8_t)(c[2] / k)});
			}
	}
	static int fit(const std::string &s, int maxW, int maxScale) {
		int sc = maxScale;
		while (sc > 1 && textW(s, sc) > maxW)
			sc--;
		return sc;
	}
	// Un texte trop long garde sa hauteur : il est resserré en largeur. (Avant, il passait d'un coup à la moitié de sa
	// taille : billet 51.) L'échelle ne baisse que s'il faudrait le resserrer de plus de la moitié.
	void gtextFit(const std::string &s, int x, int y, int maxW, int maxScale, Rgb col) {
		int sc = maxScale;
		while (sc > 1 && textW(s, sc) > maxW * 2)
			sc--;
		y += (textH(maxScale) - textH(sc)) / 2;
		const int tw = textW(s, sc);
		if (tw <= maxW || maxW < 1) {
			gtext(s, x, y, sc, col);
			return;
		}
		const int m = 4, sw = tw + 2 * m, sh = textH(sc) + 2 * m;
		Canvas src{sw, sh, std::vector<uint8_t>((size_t)sw * sh * 4)};
		src.gtext(s, m, m, sc, col);
		const float k = (float)tw / (float)maxW;
		const int dw = (int)((float)sw / k);
		for (int j = 0; j < sh; j++)
			for (int i = 0; i < dw; i++) {
				const int X = x - (int)((float)m / k) + i, Y = y - m + j;
				if (X < 0 || Y < 0 || X >= w || Y >= h)
					continue;
				float c[3] = {0, 0, 0}, a = 0.0f;
				const float u0 = (float)i * k, u1 = std::min((float)(i + 1) * k, (float)sw);
				for (int u = (int)u0; u < sw && (float)u < u1; u++) {
					const uint8_t *q = &src.px[((size_t)j * sw + u) * 4];
					if (!q[3])
						continue;
					const float part = std::min(u1, (float)(u + 1)) - std::max(u0, (float)u);
					a += part;
					for (int n = 0; n < 3; n++)
						c[n] += part * (float)q[n];
				}
				if (a <= 0.0f)
					continue;
				uint8_t *p = &px[((size_t)Y * w + X) * 4];
				const float rest = 1.0f - std::min(a / k, 1.0f);
				for (int n = 0; n < 3; n++)
					p[n] = (uint8_t)std::min(255.0f, c[n] / k + rest * (float)p[n] + 0.5f);
				p[3] = 255;
			}
	}
	static int fitW(const std::string &s, int maxW, int maxScale) {
		int sc = maxScale;
		while (sc > 1 && textW(s, sc) > maxW * 2)
			sc--;
		return std::min(textW(s, sc), maxW);
	}
	void gcenterFit(const std::string &s, int x0, int x1, int y, int maxW, int maxScale, Rgb col) { gtextFit(s, x0 + (x1 - x0 - fitW(s, maxW, maxScale)) / 2, y, maxW, maxScale, col); }
	void grightFit(const std::string &s, int x1, int y, int maxW, int maxScale, Rgb col) { gtextFit(s, x1 - fitW(s, maxW, maxScale), y, maxW, maxScale, col); }
	// Coupe un paragraphe en lignes de largeur maxW au plus.
	static std::vector<std::string> wrap(const std::string &s, int maxW, int scale) {
		std::vector<std::string> lines;
		std::string line, word;
		auto flush = [&]() {
			if (word.empty())
				return;
			std::string t = line.empty() ? word : line + " " + word;
			const bool mark = word.size() == 1 && strchr(":!?;", word[0]); // (jamais seul en début de ligne)
			if (!line.empty() && !mark && textW(t, scale) > maxW) {
				lines.push_back(line);
				line = word;
			} else {
				line = t;
			}
			word.clear();
		};
		for (char ch : s) {
			if (ch == ' ')
				flush();
			else
				word += ch;
		}
		flush();
		if (!line.empty())
			lines.push_back(line);
		return lines;
	}
	// Un bouton ou un cadre du jeu : face terre cuite, bord clair en haut et à gauche, sombre en bas et
	// à droite (l'inverse s'il est enfoncé).
	void bevel(int x0, int y0, int x1, int y1, int t, bool raised, Rgb face = kFace) {
		if (grid && t < 4)
			t = 4; // (1.30.2 : le relief du menu du jeu, deux de ses pixels)
		rect(x0, y0, x1, y1, face);
		const Rgb hi = raised ? kLight : kDark, lo = raised ? kDark : kLight;
		rect(x0, y1 - t, x1, y1, lo);
		rect(x1 - t, y0, x1, y1, lo);
		rect(x0, y0, x1 - 1, y0 + t, hi);
		rect(x0, y0, x0 + t, y1 - 1, hi);
	}
	void window() { bevel(0, 0, w, h, 3, true); }
};


// Texte UTF-8 -> Latin-1 (la police du clavier).
inline std::string latin1(const char *utf8) {
	std::string out;
	for (const unsigned char *p = (const unsigned char *)utf8; *p; p++) {
		if (*p < 0x80)
			out += (char)*p;
		else if ((*p == 0xC2 || *p == 0xC3) && p[1]) {
			out += (char)(*p == 0xC3 ? p[1] + 0x40 : p[1]);
			p++;
		} else {
			out += '?';
			while ((p[1] & 0xC0) == 0x80)
				p++;
		}
	}
	return out;
}

// Boutons du bas de l'aide, et de la fenêtre de modification (pixels de leur image).
const int kHelpBtnY0 = 466, kHelpBtnY1 = 506;
const float kQuillHold = 1.0f; // (1.27.1 : 2 s avant) la plume tenue : la sauvegarde rapide se recharge
const int kHelpBtnX[3][2] = {{12, 210}, {221, 419}, {430, 628}}; // les contrôles : Modifier, l'autre page, Fermer ; les astuces : avant, après, Fermer
const int kBarBtnX[3][2] = {{12, 178}, {186, 454}, {462, 628}}; // la page des manettes : Modifier, Icônes au poignet, Fermer
const int kEditProfY0 = 50, kEditProfY1 = 88, kEditRowY0 = 100, kEditRowH = 40, kEditValX0 = 300, kEditValX1 = 618;
const int kEditArrowX[2][2] = {{232, 272}, {578, 618}};
const int kEditBtnY0 = 438, kEditBtnY1 = 478;
const int kEditBtnX[4][2] = {{12, 158}, {168, 314}, {324, 470}, {480, 628}};

// (1.31) La liste déroulante d'un bouton : toutes les actions, à la hauteur de sa ligne, sans sortir de la page.
const int kDropRowH = 30;
inline int dropY0(int slot) { return std::max(42, std::min(kEditRowY0 + slot * kEditRowH - 40, kHelpH - 8 - (kFnCount * kDropRowH + 8))); }

// La zone visée dans la fenêtre de modification : 0 et 1 profil précédent ou suivant, 10 + bouton, 30 + n les boutons du bas ;
// -1 rien.
inline int editorZone(int px, int py, int drop) {
	if (drop >= 0) { // (1.31) la liste ouverte : 100 + l'action, 99 ailleurs (elle se referme)
		const int y0 = dropY0(drop);
		return px >= kEditValX0 && px < kEditValX1 && py >= y0 + 4 && py < y0 + 4 + kFnCount * kDropRowH ? 100 + (py - y0 - 4) / kDropRowH : 99;
	}
	if (py >= kEditProfY0 && py < kEditProfY1)
		for (int k = 0; k < 2; k++)
			if (px >= kEditArrowX[k][0] && px < kEditArrowX[k][1])
				return k;
	for (int s = 0; s < kSlotCount; s++) {
		const int y0 = kEditRowY0 + s * kEditRowH;
		if (py >= y0 + 3 && py < y0 + kEditRowH - 3 && px >= kEditValX0 && px < kEditValX1)
			return 10 + s;
	}
	if (py >= kEditBtnY0 && py < kEditBtnY1)
		for (int k = 0; k < 4; k++)
			if (px >= kEditBtnX[k][0] && px < kEditBtnX[k][1])
				return 30 + k;
	return -1;
}

// Boutons de la fenêtre du choix de la vue, en pixels de son image (même taille que l'aide).
const int kChooseY0 = 70, kChooseY1 = 292;
const int kChooseX[3][2] = {{16, 212}, {222, 418}, {428, 624}}; // classique, réalité mixte, immersif
// Dessous, la langue : trois boutons, le nom et le drapeau.
const int kLangY0 = 304, kLangY1 = 412;
const int kLangX[3][2] = {{24, 212}, {226, 414}, {428, 616}};
// (1.13) ... et les notes d'aide : oui, non
const int kNotesY0 = 420, kNotesY1 = 450;
const int kSubsY0 = 456, kSubsY1 = 486; // (1.33) les sous-titres, mêmes colonnes
const int kNotesX[2][2] = {{428, 516}, {528, 616}};
// (1.21) ... et tout en bas, « Confirmer » : rien ne se ferme avant
const int kConfirmY0 = 710, kConfirmY1 = 756, kConfirmX0 = 170, kConfirmX1 = 470;

// (0.81 : X, le sort suivant ou le niveau suivant ; Y, le clic droit — boire, utiliser ; la carte n'a plus de bouton)
const uint8_t kClassicMap[kSlotCount] = {kFnAttack, kFnMagic, kFnNextSpell, kFnStore, kFnNextChar, kFnView, kFnRecenter}; // (1.30 : Y range l'objet en main ; avant, le clic droit)

// Le rappel de la vue classique : L3 passe du grand écran aux fenêtres et au PC 486.
const int kNoticeW = 480, kNoticeH = 200, kCreditsH = 350; // (crédits et prérequis : plus haut)
// Mode développeur : la liste de contrôle (4 points par page) et le rapport, plus hauts.
const int kDevH = 540, kDevPerPage = 4, kDevRowH = 96, kDevTop = 44, kDevFootY = kDevH - 54;

} // namespace uiimpl
using namespace uiimpl;

struct Ui::Impl {
	std::vector<Key> keys;
	bool shift = false;
	bool fireOn = false, detached = true;
	int language = kLangEnglish;
	std::string info[2];
	GLuint kbTex = 0;
	bool kbDirty = true;
	bool srgb = true;
	int hotKey = -1, lastHotKey = -1;
	float pressFlash = 0.0f;
	int pressKey = -1;

	// Poignée tenue : -1 aucune, 0..kUiPanelCount-1 un panneau, kScreenTarget l'écran.
	static const int kScreenTarget = 100;
	GLuint gearOffTex = 0; // l'engrenage inactif (tramé) : le menu du jeu ne s'ouvre pas là
	GLuint floppyOffTex = 0; // (1.1) la disquette inactive (tramée) : le menu du jeu ouvert
	GLuint helpTex = 0, gearTex = 0, floppyTex = 0, menuTex = 0, hintTex = 0, chooserTex = 0, noticeTex = 0;
	GLuint undoTex = 0; // (1.6.2) le bouton « annuler le chargement » du poignet
	// Les boutons hors des fenêtres (déplier l'inventaire, trier, détacher) : une petite image de
	// leurs icônes (22 x 22 chacune : vers le bas, vers le haut, le tri, la chaîne ; dessous, survolées).
	GLuint buttonTex = 0;
	GLuint zzzTex = 0; // le ZZZ du bouton de repos du jeu, sans son bouton (relevé dans l'image du jeu)
	std::vector<uint8_t> zzzPx;
	std::vector<uint8_t> btnBg; // (1.2) le fond du bouton ZZZ sans le ZZZ (20 x 20, RGB) : celui de l'engrenage et de la disquette
	bool btnBgDirty = false;
	// (0.98) La colonne de la boussole couchée le long de l'avant-bras de la main qui vise : une bande de
	// pierre comme dans le jeu, la boussole, l'atlas, la lanterne et la bourse côte à côte (relevées dans
	// l'image du jeu : la boussole tourne, l'or se compte, un objet absent laisse la pierre nue).
	enum { kIconCompass = 0, kIconAtlas, kIconLamp, kIconGold, kIconCount };
	static const int kStripCell = 32, kStripW = kStripCell * kIconCount;
	static int stripRows(int k, int &h) { // (les lignes de chaque icône dans la colonne du jeu, x 288-320)
		static const int y0[kIconCount] = {0, 28, 55, 92}, hh[kIconCount] = {28, 28, 29, 30};
		h = hh[k];
		return y0[k];
	}
	GLuint stripTex = 0, stripOffTex = 0;
	int stripOffSeen = -1;
	// (1.35) La bande, l'atlas tramé de noir comme la disquette qui ne sert pas.
	GLuint barredStrip() {
		if (stripOffSeen != stripStamp && !stripPx.empty()) {
			stripOffSeen = stripStamp;
			std::vector<uint8_t> off = stripPx;
			for (int y = 0; y < kStripCell; y++)
				for (int x = 0; x < kStripCell; x++)
					if (((x / 2) + (y / 2)) & 1)
						memset(&off[((size_t)y * kStripW + kIconAtlas * kStripCell + x) * 4], 0, 3);
			upload(stripOffTex, off, kStripW, kStripCell, "bande barrée");
		}
		return stripOffTex ? stripOffTex : stripTex;
	}
	std::vector<uint8_t> stripPx;
	int stripStamp = 0; // (1.9.2) change avec elle
	std::vector<uint8_t> columnPx; // (1.6) la colonne du jeu, la dernière fois vue (32 x 122, RGB)
	bool stripRead = false;
	uint8_t stripStone[32 * 8 * 3] = {0}; // (1.16.1) voir readStrip
	int stripHad = -1;                    // les icônes que le groupe avait, relevées au calme (-1 : pas encore)
	float cursorU = 0.5f, cursorV = 0.5f; // (où le curseur du jeu a été mis la dernière fois)
	std::vector<uint8_t> compassPx;       // (1.25.3) la boussole donnée par le moteur (RGBA, 32 x 28)
	uint32_t compassSeen = 0;
	bool compassOn = false;               // le groupe l'a
	std::vector<uint8_t> compassBare;     // sa case, à l'image du jeu, avant qu'il ne l'ait (RVB, 32 x 28)
	std::vector<uint8_t> giftPx;          // … et pendant qu'elle apparaît : ce qui a changé (RGBA)
	// La boussole : le dessin du jeu lui-même, et non plus sa place à l'écran. Elle se figeait dès que cette place ne
	// pouvait plus être relevée (le curseur du jeu resté dessus, une image ou une animation dans la vue).
	void readCompass(const UiFrameInput &in) {
		const size_t N = 32 * 28;
		compassOn = (in.partyHas & 1) && !compassPx.empty();
		if (in.compassRgb && in.compassSerial != compassSeen) {
			compassSeen = in.compassSerial;
			compassPx.assign(N * 4, 255);
			for (size_t i = 0; i < N; i++)
				memcpy(&compassPx[i * 4], in.compassRgb + i * 3, 3);
			compassOn = (in.partyHas & 1) != 0;
			stripStamp++;
		}
		if (compassOn && stripPx.size() == (size_t)kStripW * kStripCell * 4) {
			int h = 0;
			(void)stripRows(kIconCompass, h);
			const int top = (kStripCell - h) / 2;
			bool changed = false;
			for (int y = 0; y < h && y < 28; y++) {
				uint8_t *d = &stripPx[((size_t)(top + y) * kStripW + kIconCompass * kStripCell) * 4];
				if (memcmp(d, &compassPx[(size_t)y * 32 * 4], 32 * 4) != 0) {
					memcpy(d, &compassPx[(size_t)y * 32 * 4], 32 * 4);
					changed = true;
				}
			}
			if (changed) {
				stripStamp++;
				upload(stripTex, stripPx, kStripW, kStripCell, "bande");
			}
		}
		// Son apparition : dans la colonne, à sa place (sur le bras, readStrip la suit déjà)
		if (!in.gameRgba || in.gameW < 320 || in.gameH < 200)
			return;
		auto at = [&](size_t i) { return in.gameRgba + ((i / 32) * in.gameH / 200 * in.gameW + (288 + i % 32) * in.gameW / 320) * 4; };
		if (in.compassGift && compassBare.size() == N * 3) {
			std::vector<uint8_t> px(N * 4, 0);
			for (size_t i = 0; i < N; i++) {
				const uint8_t *q = at(i), *o = &compassBare[i * 3];
				if (abs(q[0] - o[0]) + abs(q[1] - o[1]) + abs(q[2] - o[2]) > 6) {
					memcpy(&px[i * 4], q, 3);
					px[i * 4 + 3] = 255;
				}
			}
			if (px != giftPx) {
				giftPx = px;
				stripStamp++;
			}
		} else {
			if (!giftPx.empty()) {
				giftPx.clear();
				stripStamp++;
			}
			if (!in.compassGift && !in.stripUnsafe && !in.gameModal && !in.mapOver && !in.compassBlank && !(in.partyHas & 1)) {
				compassBare.resize(N * 3);
				for (size_t i = 0; i < N; i++)
					memcpy(&compassBare[i * 3], at(i), 3);
			}
		}
	}
	void readStrip(const UiFrameInput &in) {
		// (comme la colonne : pas sous un menu du jeu, l'atlas plein écran ou une grande boîte de texte ;
		// 0.98 : ni quand le curseur du jeu est dans la colonne, pour ne pas le relever avec)
		if (!in.gameRgba || in.gameW < 320 || in.gameH < 200 || in.gameModal || in.mapOver || in.spellsCovered || in.compassBlank)
			return;
		if (cursorU * 320.0f >= 284.0f && cursorV * 200.0f < 126.0f)
			return;
		auto at = [&](int x, int y) { return in.gameRgba + ((size_t)(y * in.gameH / 200) * in.gameW + (size_t)(x * in.gameW / 320)) * 4; };
		// (1.1) Une scène sur toute la largeur (l'auberge) : la colonne n'est pas dessinée (du noir, ou
		// l'image de la scène). La bande garde ses dernières icônes.
		if (in.sceneOverColumn)
			return;
		// (1.16.1) La pierre nue de la colonne (lignes 84 à 91), relevée au calme : c'est elle qui dit si la colonne est
		// vraiment à l'écran. Pendant une scène, si elle y est, seules les icônes que le groupe n'avait pas encore
		// suivent l'image : la boussole qui arrive, avec son animation. Les autres gardent leur dessin.
		uint8_t stone[32 * 8 * 3];
		for (int y = 0; y < 8; y++)
			for (int x = 0; x < 32; x++)
				memcpy(&stone[(y * 32 + x) * 3], at(288 + x, 84 + y), 3);
		const bool arriving = in.stripUnsafe;
		if (arriving) {
			if (!stripRead || stripHad < 0 || (stripHad & 7) == 7 || memcmp(stone, stripStone, sizeof(stone)) != 0)
				return;
		} else {
			memcpy(stripStone, stone, sizeof(stone));
			stripHad = in.partyHas;
		}
		// (1.6) La colonne telle quelle (x 288-320, y 0-122), pour la barre du mode classique pendant une
		// scène sur toute la largeur : sinon l'image de la scène la recouvrait, la bourse coupée (Scotia).
		columnPx.resize((size_t)32 * 122 * 3);
		for (int y = 0; y < 122 && !arriving; y++)
			for (int x = 0; x < 32; x++)
				memcpy(&columnPx[((size_t)y * 32 + x) * 3], at(288 + x, y), 3);
		if (!arriving && stonePx.empty())
			readStone(in);
		std::vector<uint8_t> px((size_t)kStripW * kStripCell * 4, 255);
		if (arriving)
			px = stripPx;
		for (int k = 0; k < kIconCount; k++) {
			if (arriving && (k > kIconLamp || (stripHad & (1 << k))))
				continue;
			int h = 0;
			const int y0 = stripRows(k, h), top = (kStripCell - h) / 2;
			for (int y = 0; y < kStripCell; y++) {
				// (au-dessus et au-dessous de l'icône : la pierre nue de la colonne, entre la lanterne et la bourse)
				const int gy = y >= top && y < top + h ? y0 + (y - top) : 84 + (y % 8);
				for (int x = 0; x < kStripCell; x++)
					memcpy(&px[((size_t)y * kStripW + k * kStripCell + x) * 4], at(288 + x, gy), 3);
			}
		}
		if (px != stripPx) {
			stripPx = px;
			stripStamp++;
			upload(stripTex, stripPx, kStripW, kStripCell, "bande");
		}
		stripRead = true;
	}
	// Relève le ZZZ dans l'image du jeu ; vrai si le bouton y est (le donjon, sa barre du bas).
	bool readZzz(const UiFrameInput &in) {
		if (!in.gameRgba || in.gameW < 320 || in.gameH < 200)
			return false;
		const int W = 20, H = 20; // (l'intérieur du bouton, x 33-52, y 180-199 : sans ses lignes noires)
		std::vector<uint8_t> rgb((size_t)W * H * 3);
		std::vector<uint8_t> yellow((size_t)W * H, 0);
		int n = 0;
		for (int y = 0; y < H; y++)
			for (int x = 0; x < W; x++) {
				const uint8_t *q = in.gameRgba + ((size_t)((180 + y) * in.gameH / 200) * in.gameW + (size_t)((33 + x) * in.gameW / 320)) * 4;
				memcpy(&rgb[((size_t)y * W + x) * 3], q, 3);
				if (q[0] > 170 && q[1] > 95 && q[2] < 120 && q[0] > q[1]) {
					yellow[(size_t)y * W + x] = 1;
					n++;
				}
			}
		// (et le fond rose du bouton tout autour : à l'écran du choix des personnages, le même
		// endroit a quelques pixels jaunes sur du noir, et le ZZZ relevé était tout noir)
		int pink = 0;
		for (int i = 0; i < W * H; i++) {
			const uint8_t *c = &rgb[(size_t)i * 3];
			if (c[0] >= 110 && c[0] <= 190 && c[1] >= 45 && c[1] <= 105 && c[2] >= 40 && c[2] <= 100 && c[0] > c[1] + 35)
				pink++;
		}
		if (n < 15 || n > 220 || pink < 120)
			return false;
		// (le bouton entier, son fond compris)
		std::vector<uint8_t> px((size_t)W * H * 4, 255);
		for (int i = 0; i < W * H; i++)
			memcpy(&px[(size_t)i * 4], &rgb[(size_t)i * 3], 3);
		if (px != zzzPx) {
			zzzPx = px;
			helpDirty = true; // (1.8 : la page des contrôles montre ce bouton)
			upload(zzzTex, zzzPx, W, H, "zzz");
			// (1.2) Le fond du bouton, sans le ZZZ : celui de l'engrenage et de la disquette (le même grain de
			// terre cuite, côte à côte). Chaque pixel du ZZZ (jaune, ou son contour sombre) prend celui du fond
			// le plus proche sur sa ligne (puis sa colonne).
			auto isPink = [&](int i) {
				const uint8_t *c = &rgb[(size_t)i * 3];
				return c[0] >= 110 && c[0] <= 190 && c[1] >= 45 && c[1] <= 105 && c[2] >= 40 && c[2] <= 100 && c[0] > c[1] + 35;
			};
			std::vector<uint8_t> bg = rgb;
			for (int y = 0; y < H; y++)
				for (int x = 0; x < W; x++) {
					if (isPink(y * W + x))
						continue;
					int from = -1;
					for (int dd = 1; dd < W && from < 0; dd++) {
						if (x - dd >= 0 && isPink(y * W + x - dd))
							from = y * W + x - dd;
						else if (x + dd < W && isPink(y * W + x + dd))
							from = y * W + x + dd;
						else if (y - dd >= 0 && isPink((y - dd) * W + x))
							from = (y - dd) * W + x;
						else if (y + dd < H && isPink((y + dd) * W + x))
							from = (y + dd) * W + x;
					}
					if (from >= 0)
						memcpy(&bg[((size_t)y * W + x) * 3], &rgb[(size_t)from * 3], 3);
				}
			if (bg != btnBg) {
				btnBg = bg;
				btnBgDirty = true;
			}
		}
		return true;
	}
	void makeButtons();
	// Le fond des onglets : le grain d'une case vide de l'inventaire du jeu (18 x 18, RGB), relevé
	// dans l'image de l'inventaire (la case la plus répétée : les cases vides sont identiques).
	std::vector<uint8_t> tabPatch;
	uint32_t tabPatchSerial = 0;
	bool readTabPatch(const uint8_t *invRgb) {
		std::map<uint64_t, int> count;
		uint64_t hashes[48];
		for (int sl = 0; sl < 48; sl++) {
			uint64_t h = 1469598103934665603ull;
			for (int y = 2; y < 20; y++)
				for (int x = 2; x < 20; x++) {
					const uint8_t *q = invRgb + ((size_t)((sl / 8) * 22 + y) * 176 + (sl % 8) * 22 + x) * 3;
					for (int k = 0; k < 3; k++)
						h = (h ^ q[k]) * 1099511628211ull;
				}
			hashes[sl] = h;
			count[h]++;
		}
		// Une case vide : rien que le grain rouge brun du fond (un objet a d'autres couleurs). La plus
		// répétée de celles-là ; trouvée une fois, on la garde (le fond ne change pas).
		if (!tabPatch.empty())
			return false;
		auto plain = [&](int sl) {
			for (int y = 2; y < 20; y++)
				for (int x = 2; x < 20; x++) {
					const uint8_t *q = invRgb + ((size_t)((sl / 8) * 22 + y) * 176 + (sl % 8) * 22 + x) * 3;
					const int r = q[0], g = q[1], b = q[2];
					if (r < 60 || r > 210 || g * 100 > r * 62 || b * 100 > r * 62 || abs(g - b) > 30)
						return false;
				}
			return true;
		};
		int best = -1, bestN = 0;
		for (int sl = 0; sl < 48; sl++)
			if (count[hashes[sl]] > bestN && plain(sl)) {
				bestN = count[hashes[sl]];
				best = sl;
			}
		if (best < 0)
			return false;
		std::vector<uint8_t> patch((size_t)18 * 18 * 3);
		for (int y = 0; y < 18; y++)
			for (int x = 0; x < 18; x++)
				memcpy(&patch[((size_t)y * 18 + x) * 3], invRgb + ((size_t)((best / 8) * 22 + y + 2) * 176 + (best % 8) * 22 + x + 2) * 3, 3);
		if (patch == tabPatch)
			return false;
		tabPatch = patch;
		return true;
	}
	bool helpDirty = true, menuDirty = true, hintDirty = true, chooserDirty = true;
	bool menuKeyboard = false; // état montré dans le menu
	struct KeyAim {
		double first = -1e9;
		int second = -1;
	} keyAim[16]; // (1.28.1) les touches visées dernièrement, et quand
	int keyAimPos = 0;
	int dungeonMode = 1;
	void renderHint();
	// (1.9) Les astuces : la note, redessinée quand ce qu'elle dit change (le bouton, la langue, la main)
	GLuint tipTex = 0;
	int tipH = 84;
	std::string tipKey;
	GLuint tipListTex = 0; // (1.27.1) la liste des astuces (helpMode 2)
	int tipPage = 0, tipPages = 1;
	bool tipListDirty = true;
	void renderTipList();
	void renderTip(int tip, bool many, bool onArm);
	// Invitation du premier lancement : elle suit doucement le regard.
	bool hintPlaced = false;
	Vec3 hintPos = {0, 0, 0};
	void renderHelp();
	// Profils de manettes
	struct Profile {
		std::string name; // vide : « Classique »
		uint8_t fn[kSlotCount];
	};
	std::vector<Profile> profiles;
	int activeProfile = 0;
	uint8_t draft[kSlotCount] = {0};
	bool draftChanged() const { return memcmp(draft, profiles[activeProfile].fn, kSlotCount) != 0; }
	void selectProfileIndex(int i) {
		activeProfile = i;
		memcpy(draft, profiles[i].fn, kSlotCount);
		helpDirty = editDirty = true;
	}
	int helpMode = 0; // 0 l'aide, 1 la fenêtre de modification, 2 les astuces
	int helpPage = 0, helpScale = 2; // (1.27.2) la page des contrôles (0 ou 1), et la taille de son texte
	uint32_t helpOther = 0;           // … les boutons dont la ligne est sur l'autre page
	bool helpWasOpen = false, naming = false, namingKbSeen = false;
	std::string nameText;
	int dropSlot = -1; // (1.31) le bouton dont la liste est ouverte
	int helpHot = -1, editHot = -1;
	GLuint editTex = 0;
	bool editDirty = true;
	void renderEditor();
	void renderChooser();
	void renderGear();
	Canvas wristButton(int which) const;
	struct HelpRow {
		uint32_t held;
		int y0, y1;
	};
	std::vector<HelpRow> helpRows; // (1.8.3) les lignes de la page qu'un bouton allume
	// (1.28) Les étiquettes des vraies manettes, à côté de la page des contrôles : une ligne par bouton
	struct Tag {
		int piece;     // la pièce de la manette (ControllerPiece)
		uint32_t held; // le bouton qui l'allume
		std::vector<std::string> lines;
		int y0, y1;
	};
	// (1.34) La page des manettes : une colonne d'étiquettes par main, qui disent tout, et dessous les boutons de la page. Plus de
	// fenêtre de texte. Les manettes se tournent, prises à la gâchette.
	static const int kTagW = 372, kBarH = 132, kBarBtnY0 = 84, kBarBtnY1 = 122;
	bool helpBar = false;
	bool helpIcons = false; // (1.34.1) … et son autre page, les icônes du poignet, sans numéro
	int ctlGrab = -1;                    // la manette tenue
	Quat ctlTurn[2] = {{0, 0, 0, 1}, {0, 0, 0, 1}};
	GLuint letterTex = 0;                // A, B, X, Y et les trois traits du menu
	void makeLetters();
	void renderBar();
	std::vector<Tag> tags[2];
	GLuint tagTex[2] = {0, 0};
	GLuint sheetTex = 0; // (1.33) la fiche à part
	uint32_t sheetSeen = 0;
	std::string tagKey[2];
	int tagTexH(int h) const { return tags[h].empty() ? 1 : tags[h].back().y1; }
	void renderTags(int hand, uint32_t held);
	uint32_t helpLit = 0, helpHeldWas = 0; // … le dernier appuyé, encore allumé
	double helpLitUntil = 0.0;
	bool helpWindows = true; // (1.8) la page des contrôles parle des fenêtres : il y en a à l'écran
	void renderMenu();
	void upload(GLuint &tex, const std::vector<uint8_t> &px, int w, int h, const char *name = "fenetre");
	// Menu du poignet : ouvert, il reste où il est apparu.
	bool menuOpen = false;
	bool menuAhead = false; // à placer devant le joueur à la prochaine image
	int vrMode = 1, classicView = 0;
	int hudMode = 0; // mode immersif : 0 tout regroupé, 1 classique (la barre du bas du jeu), 2 fenêtres séparées, 3 regroupé qui s'efface, 4 colonne
	// (1.23) Le bloc regroupé [0] et l'atlas posé dans l'air [1] : effacés ou non, depuis combien de temps la tête
	// regarde (ou ne regarde plus) derrière, et de combien ils le sont à l'image (0..1).
	bool fadeOn[2] = {false, false};
	float fadeT[2] = {0.0f, 0.0f}, fadeAmt[2] = {0.0f, 0.0f};
	static int fadeGroup(int id) { return isBlock(id) ? 0 : id == kPanelAtlas ? 1 : -1; }
	bool partyReplace = false;
	// (0.89) la disposition des fenêtres de chaque mode (0 classique, 1 immersif), gardée en passant de
	// l'un à l'autre : en revenant à l'immersif, ses fenêtres reviennent où elles étaient, à leur taille
	// (1.35 : 2, la Colonne classique, avec le côté du sac et ce qui y est décollé)
	UiPlacement modePlacement[3][kUiPanelCount];
	bool modeSaved[3] = {false, false, false};
	struct ColumnParts {
		bool bagOff, bookOff, bookTop, bagRight;
	} modeParts[3] = {{false, false, false, false}, {false, false, false, false}, {false, false, false, true}}; // (à droite de l'écran : le sac s'ouvre vers l'extérieur)
	// (1.37) En classique et en réalité mixte, une fenêtre approchée d'un bord de l'écran du jeu s'y colle, et le suit : de quel
	// côté, où le long du bord (de son milieu), sa taille ; les longueurs, en fractions de la largeur de l'écran entier.
	struct Stick {
		int side = 0; // 0 libre, 1 gauche, 2 droite, 3 dessus, 4 dessous
		float off = 0.0f, scale = 0.0f;
	};
	Stick stick[kUiPanelCount], modeStick[3][kUiPanelCount];
	float partyEx[4] = {1, 1, 1, 1}; // jusqu'où vont les personnages et ce qui y tient : gauche, droite, haut, bas, en demi-largeurs
	bool classicCol = false;
	int modeSlot() const { return dungeonMode ? 1 : classicCol ? 2 : 0; }
	bool windowsOn() const { return classicView == 1 || classicView == 3; } // (des fenêtres autour de la vue)
	bool classicBar() const { return hudMode == 1 && dungeonMode; } // la barre du bas, comme dans le jeu
	// Le grand bloc (tout regroupé dans un cadre) : en mode immersif s'il est choisi, et toujours dans
	// la vue « Fenêtres » des modes classique et réalité mixte. Sinon (2), des fenêtres séparées.
	bool grouped() const { return dungeonMode ? hudMode == 0 || hudMode == 3 : !classicCol; }
	bool splitWins() const { return dungeonMode && hudMode == 2; }
	// (1.24) « Colonne », d'après Lands of Lore 2 : les personnages l'un sous l'autre, sur le côté ; dessous, deux boutons :
	// le sac (0 fermé, 1 une rangée debout, 2 toutes les cases) et le livre de sorts. L'un ferme l'autre.
	bool columnView() const { return dungeonMode ? hudMode == 4 : classicCol; }
	int colBag = 0;
	int colLast = 1; // (1.25.1) comment le sac se rouvre : la barre rapide seule, ou tout
	bool colBook = false;
	bool bookTop = false; // (1.32) le livre collé au-dessus des personnages, au lieu de dessous
	bool bagRight = false; // (1.28) le côté de la colonne où le sac se colle et s'ouvre
	// (1.28) La colonne s'efface devant le bouton d'une porte, et se cache pendant une scène
	float doorFade = 0.0f, hideFade = 0.0f, doorT = 0.0f, doorOutT = 0.0f, lookT = 0.0f, lookOutT = 0.0f;
	bool doorThrough = false, doorLook = false;
	bool bagOff = false, bookOff = false; // (1.26) décollés de la colonne : chacun à sa place, jusqu'à ce qu'on les y rapporte
	double giftUntil = -1.0;
	// (1.27.1) Pendant une scène, la colonne se pose à côté de son image, du côté où le joueur l'avait ; le sac et le livre
	// contre elle, le sac vers l'extérieur. Sa place à lui revient après, telle quelle (Ui::update).
	bool sceneCol = false, sceneRight = true, sceneMoved = false;
	UiPlacement scenePl;
	void sceneColumn(const UiFrameInput &in, const UiPlacement &own);
	bool scrollGift = false;              // (1.26) le livre de sorts est en train d'apparaître dans le jeu
	int sheetSide = -1;    // (1.37.1) de quel côté elle se colle : 1 droite, 0 gauche, -1 à l'opposé du sac
	bool sheetOff = false; // (1.35) la fiche aussi, avec sa place et sa taille
	UiPlacement sheetPl;
	bool pieceOff(int id) const { return columnView() && ((id == 1 && bagOff) || (id == 2 && bookOff)); }
	GLuint colBtnTex = 0;
	GLuint colDotTex = 0;  // les huit points sous le sac : la colonne montrée
	int colDotKey = -1;
	static const int kDotW = 88, kDotH = 20;
	void makeBagDots();
	// (1.25) La plaque de pierre du jeu derrière les personnages : dessus, le livre de sorts ouvert ; dessous, le sac, la
	// boussole et le livre, posés à même la pierre comme dans la colonne du jeu. En pixels du jeu (1,2 fois plus hauts que larges).
	static const int kPlateW = 74, kPlateRim = 4, kPlateGap = 3, kPlateRow = 26, kPlateBtn = 19;
	static const int kPartyH = 106; // (1.25.1) la place de trois personnages, toujours : la colonne garde sa hauteur
	static const int kStoneW = 80, kStoneH = 26;
	// (1.29) Le bloc de pierre sculpté du jeu autour du parchemin, tel quel : sa place dans l'image du jeu
	static const int kStoneBlockX = 11, kStoneBlockW = 89, kStoneBlockH = 106;
	// (1.33) Le bloc de pierre s'arrête juste sous le parchemin : il grandit avec chaque sort appris (le jeu dessine 9 lignes
	// par sort, trois sorts de place pour deux ; ses rouleaux et sa marge en font 32).
	static int stoneBlockH(int spells) {
		const int n = spells < 1 ? 1 : spells == 2 ? 3 : spells > 7 ? 7 : spells;
		return 9 * n + 32;
	}
	static const int kColBtnCell = 42, kColBtnThin = 21, kColBtnH = 29; // (les images des boutons du sac)
	std::vector<uint8_t> stonePx; // la pierre nue, relevée dans l'image du jeu (RGB) : à gauche, au-dessus des flèches
	void readStone(const UiFrameInput &in);
	GLuint plateTex = 0;
	int plateH = 0, plateStamp = -1;
	uint32_t plateKey = 0xFFFFFFFFu;
	bool plateStone = false;
	void makePlate(int partyH, int headH, int scrollH, bool bag, bool book, int hot);
	void makeColumnButtons();
	void composePartyColumn(const UiFrameInput &in, const uint8_t *game);
	// La disposition de chaque interface, gardée en passant de l'une à l'autre (jusqu'à la fermeture du jeu)
	UiPlacement hudPlacement[5][kUiPanelCount];
	bool hudSaved[5] = {false, false, false, false, false};
	bool hintOnArm = true;  // (1.17) l'invitation parle de l'engrenage du bras, ou du bouton menu (grand écran)
	bool gearShown = false; // la disquette du poignet (un peu de marge pour qu'elle ne clignote pas)
	bool palmShown = false; // le repos sur la paume droite
	// L'inventaire collé sous les personnages (un seul bloc, comme dans le jeu) ; un bouton (au
	// survol) le détache, et le reposer contre le bloc l'y recolle.
	// Le grand bloc (fenêtres) : sorts, personnages, inventaire, colonne de la boussole.
	static bool isBlock(int id) { return id == kPanelParty || id == kPanelInventory || id == kPanelSpells || id == kPanelColumn; }

	// Le rappel « L3 change la vue », devant le joueur
	bool noticeOpen = false, noticeAhead = false, noticeDirty = true;
	// (le mode développeur : sa fenêtre se déplace, tenue par son titre)
	bool noticeDrag = false;
	float noticeDragDist = 0.0f;
	Vec3 noticeDragOff{0, 0, 0};
	int noticeKind = 0; // 0 : « L3 change la vue », 1 : crédits et prérequis, 2 : la liste de contrôle, 3 : un rapport, 4 : la fiche « Mon test »
	// Mode développeur : la liste de contrôle (par pages) et la fenêtre du rapport
	bool devMode = false;
	bool freshAsked = false; // (1.9.1) demandé : le bouton le dit
	std::string devNote, devName, devStatus, devSig;
	int devFocus = 0; // où écrit le clavier : 0 la note, 1 le nom du rapport
	int devTicket = 0; // (1.31) le billet de la feuille du mainteneur (0 : aucun)
	int noticeH() const;
	Vec3 noticePos{0, 0, 0}, noticeRight{1, 0, 0}, noticeUp{0, 1, 0};
	void renderNotice();
	void renderDev(Canvas &cv);
	// (application d'essai) La fiche « Mon test » : ce que l'application en dit, et ses boutons
	std::string testTitle, testPlace, testSave, testTodo, testSee, testStatus;
	int testAnswer = 0;
	bool testEnd = false;
	void renderTest(Canvas &cv);
	void testClick(float x, float y, UiFrameOutput &out);
	void devClick(float x, float y, UiFrameOutput &out);
	Vec3 menuPos = {0, 0, 0}, menuRight = {1, 0, 0}, menuUp = {0, 1, 0};
	int menuHot = -1;
	// Lignes : le titre, le mode VR, la vue (en mode immersif : l'interface), les manettes, crédits
	// et prérequis, fermer.
	// Mode immersif : deux lignes de plus, le mode cinéma (taille de l'écran) et l'avant-partie.
	// Le confort : une ligne de plus (le sous-menu), avant les manettes.
	// La page « Confort » (menuPage 1) : le titre, huit réglages, « Retour ».
	// (1.5) La page « Poignet » (menuPage 2) : le titre, huit réglages (les menus, puis la carte), « Retour » ; le
	// confort y mène (une ligne de plus).
	// (1.38) Les astuces ont leur ligne (12), après les manettes ; en réalité mixte, le confort a « Pièce » (40), sous la luminosité.
	bool mixedRoom() const { return !dungeonMode && vrMode == 2; }
	int menuRowsBase() const { return menuPage == 1 ? (mixedRoom() ? 13 : 12) : menuPage == 2 ? 10 : (dungeonMode ? 11 : 8) + (devMode ? 2 : 0); }
	int menuRows() const { return menuRowsBase(); } // (0.90 : sans le relief des monstres)
	int menuPage = 0;
	UiComfort comfort;
	double calibratedAt = -10.0, menuTime = 0.0; // (« Hauteur calibrée » un instant sur son bouton)
	bool calibratedShown = false;
	bool mapClassic = false; // la carte comme dans le jeu (mode immersif)
	int mapWrist = 0;        // (0.94) la minicarte au-dessus d'un poignet : 1 gauche, 2 droit
	float wristMapHalfW = 0.10f; // (0.95) sa demi-largeur (m), réglée par un coin
	bool leftHanded = false;     // (0.96) gaucher : l'engrenage et les fenêtres du poignet à droite
	bool floppyHold = false, floppyFired = false; // (0.97) la disquette tenue ; le chargement déjà lancé
	float floppyHeldT = 0.0f;
	Vec3 eyeAnchor = {0, 0, 0}; // (1.10) la place du joueur pour laquelle les « eye » des fenêtres valent
	float wristMenuScale = 0.0005f; // (0.96) les menus au poignet : mètres par pixel (réglés par un coin)
	// (le bras de l'engrenage, et l'autre — celui de la carte (1.0) —, la dernière fois vus)
	Vec3 gearArmPos = {0, 0, 0}, mapArmPos = {0, 0, 0};
	Quat gearArmRot = {0, 0, 0, 1}, mapArmRot = {0, 0, 0, 1};
	bool wristHave = false, mapHave = false;
	// (1.2) La hauteur des fenêtres du poignet, réglée par leur tige : 1 les menus, 2 la carte, tenue
	float wristMenuLift = kWristLiftDefault, wristMapLift = kWristLiftDefault;
	WristAdjust wristAdj[2]; // (1.5) le réglage à la main (menu VR « Poignet ») : 0 les menus, 1 la carte
	int stemDrag = 0;
	float stemY0 = 0.0f, stemLift0 = 0.0f;
	int liftCand = 0; // (1.4) la gâchette appuyée sur une fenêtre du poignet : la monter ou la descendre si on lève la main
	Vec3 stemP = {0, 0, 0}, stemN = {0, 0, 1};
	// (0.96) Les coins des menus au poignet : des cibles comme l'écran
	static const int kWristMenuTarget = 101, kWristNoticeTarget = 102, kSheetTarget = 103;
	int cinemaSize = 0;     // 0 moyen, 1 grand, 2 petit, 3 sans
	Vec3 shownC[kUiPanelCount]; // (où chaque fenêtre est montrée, la dernière image)
	bool cinemaIntro = false; // l'intro et les menus d'avant la partie dans le noir aussi
	// (dessous, sans bouton, les remerciements)
	int menuH() const { return kMenuRowH * menuRows() + kMenuFootH; }
	// 1 mode, 2 vue, 3 cinéma, 4 avant-partie, 10 la carte (immersif), 11 le confort, 5 manettes, 6 crédits, 7 fermer ; mode
	// développeur : 9 signaler un bug, juste avant « Fermer ». La page du confort : 21 la vignette, 22 les
	// pas, 23 les vibrations, 24 la luminosité, 25 calibrer la hauteur, 26 la pause au retrait du casque, 27 le son 3D,
	// 28 le relief des monstres, 29 retour.
	int menuItem(int row) const {
		return menuItemBase(row);
	}
	int menuItemBase(int row) const {
		if (menuPage == 1 && mixedRoom() && row >= 5) {
			if (row == 5)
				return 40;
			row--;
		}
		if (menuPage == 1)
			return row == 9 ? 14 : row == 10 ? 30 : row == 11 ? 29 : 20 + row; // (1.9.2 : 14, les astuces)
			// // (0.90 : le relief des monstres retiré ; 0.96 : 28, la main — droitier ou gaucher ; 1.5 : 30, la page « Poignet »)
		if (menuPage == 2)
			return row == 9 ? 39 : 30 + row; // (1.5 : 31 à 34 les menus — gauche-droite, haut-bas, avant-arrière, rotation —, 35 à 38 la carte, 39 retour)
		const int rows = menuRowsBase();
		if (devMode && row == rows - 3)
			return 9;
		if (devMode && row == rows - 2)
			return 13; // (1.9.1) le prochain lancement comme une première fois
		if (devMode && row == rows - 1)
			return 7;
		// (mode immersif : 10, la carte, après l'avant-partie)
		if (dungeonMode)
			return row <= 4 ? row : row == 5 ? 10 : row == 6 ? 11 : row == 8 ? 12 : row == 7 ? 5 : row - 3; // (1.28 : 2, l'interface de nouveau : colonne ou regroupée)
		return row < 3 ? row : row == 3 ? 11 : row == 4 ? 5 : row == 5 ? 12 : row;
	}
	// Colonne du groupe recomposée
	bool subtitles = true; // (1.33)
	int chooserView = 2; // (1.21) le mode choisi, pas encore confirmé : classique, réalité mixte, immersif
	bool hintPending = false; // (l'invitation dessinée : celle du choix du mode)
	int chooserHot = -1; // bouton visé dans la fenêtre du choix de la vue
	Composite comp[5];
	bool atlasCollapsed = false, atlasTabHot = false, atlasOn = true;
	bool invExpanded = false;
	int invHot = -1; // case visée : 0..47, 100 le bouton qui déplie, 101 le tri
	bool partyCut = false; // (1.3) les cases des personnages découpées (la pierre autour transparente)
	int invRow = 0;  // (1.3) la rangée montrée, l'inventaire fermé (0..5) ; ouvert, elle a un cadre doré
	void composeInv(const UiFrameInput &in);
	uint32_t atlasSerial = 0;
	int atlasKey = -1;
	void composeAtlas(const UiFrameInput &in);
	std::vector<uint8_t> heldFrame; // l'image du jeu d'avant la boîte de texte (voir textBoxActive)
	int heldW = 0, heldH = 0;
	bool spellsCollapsed = false; // (le livre de sorts ne se replie plus)
	bool spellTabHot = false;
	void compose(int which, const UiFrameInput &in);
	int compOf(int panel) const { return panel == kPanelParty ? kCompParty : panel == kPanelSpells ? kCompSpells : panel == kPanelAtlas ? kCompAtlas : panel == kPanelInventory ? kCompInv : panel == kPanelColumn ? kCompColumn : -1; }
	// L'atlas à droite de la fenêtre des personnages, haut contre haut.
	void placeAtlas(UiPlacement *placement);
	// Gâchette maintenue pour déplacer : l'appui en attente, et ce que vise le doigt.
	bool pendPress = false;
	bool pokeArmed[2] = {true, true}; // le doigt s'est écarté du clavier depuis la dernière touche
	double pendSince = 0.0;
	bool lastHoldable = false;
	int pendTarget = -1;             // (1.36) ce qu'on a pris : décidé à l'appui, pas une demi-seconde plus tard, où le doigt est peut-être ailleurs
	float pendT = 1.0f;
	Vec3 pendOffset = {0, 0, 0}, pendDir = {0, 0, -1};
	int lastHoldTarget = -1;
	float lastHoldT = 1.0f;
	Vec3 lastHoldOffset = {0, 0, 0};
	int drag = -1;
	float grabDist = 1.0f;
	Vec3 grabOffset = {0, 0, 0};
	// Coin tenu (agrandir ou réduire) : même codage que « drag ».
	int resize = -1;
	float resizeSx = 1.0f, resizeSy = 1.0f; // quel coin
	float resizeRef = 0.0f;                 // distance du doigt au centre, à l'image précédente

	void buildKeys();
	void renderKeyboard();
};

} // namespace lolvr

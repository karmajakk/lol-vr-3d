// lol-vr — interface détachée : panneaux, poignées, clavier et pointeur.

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

namespace {

// --- Zones de l'écran du jeu (pixels, image 320x200) ------------------------------------------

struct Source {
	float x, y, w, h;
};

// Clavier : grille de 11 colonnes sur 6 rangées.
const int kCellW = 46, kCellH = 40, kCols = 11, kRows = 6;
// Menu du poignet : engrenage et petit menu
const int kGearSize = 64, kHintW = 440, kHintH = 84, kMenuW = 360, kMenuRowH = 44, kMenuMaxRows = 7, kMenuFootH = 38;
// Panneau d'aide
const int kHelpW = 640, kHelpH = 520, kChooserH = 624; // (le choix du premier lancement : un peu plus haut, pour les crédits)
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
float pixelAspect(int id) {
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
bool rayQuad(Vec3 origin, Vec3 dir, const Quad &q, float &t, float &x, float &y) {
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

float wrapAngle(float a) {
	const float pi = 3.14159265f;
	while (a > pi)
		a -= 2.0f * pi;
	while (a < -pi)
		a += 2.0f * pi;
	return a;
}

Vec3 directionFor(float yaw, float pitch) {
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
GameFont g_font;

// Latin-1 -> code du jeu (page de code 437 des PC de l'époque) pour les lettres accentuées.
unsigned gameCode(unsigned char c) {
	static const unsigned char from[] = {0xE9, 0xE8, 0xEA, 0xEB, 0xE0, 0xE2, 0xE4, 0xE7, 0xC7, 0xC9 /* É : E, plus lisible */, 0xEE, 0xEF, 0xF4, 0xF6, 0xFB, 0xF9, 0xFC, 0xC4, 0xD6, 0xDC, 0xE1, 0xED, 0xF3, 0xFA, 0xF1, 0xD1, 0xDF};
	static const unsigned char to[] = {130, 138, 136, 137, 133, 131, 132, 135, 128, 'E', 140, 139, 147, 148, 150, 151, 129, 142, 153, 154, 160, 161, 162, 163, 164, 165, 225};
	if (c < 128)
		return c;
	for (size_t i = 0; i < sizeof(from); i++)
		if (from[i] == c)
			return to[i];
	return '?';
}

// Le texte dans la langue de l'application : anglais, français ou allemand.
const char *tr(int lang, const char *en, const char *fr, const char *de) { return lang == kLangFrench ? fr : lang == kLangGerman ? de : en; }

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
	void rect(int x0, int y0, int x1, int y1, uint8_t r, uint8_t g, uint8_t b) {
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
			w += g_font.width(gameCode(ch));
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
	static int fit(const std::string &s, int maxW, int maxScale) {
		int sc = maxScale;
		while (sc > 1 && textW(s, sc) > maxW)
			sc--;
		return sc;
	}
	// Coupe un paragraphe en lignes de largeur maxW au plus.
	static std::vector<std::string> wrap(const std::string &s, int maxW, int scale) {
		std::vector<std::string> lines;
		std::string line, word;
		auto flush = [&]() {
			if (word.empty())
				return;
			std::string t = line.empty() ? word : line + " " + word;
			if (!line.empty() && textW(t, scale) > maxW) {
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
		rect(x0, y0, x1, y1, face);
		const Rgb hi = raised ? kLight : kDark, lo = raised ? kDark : kLight;
		rect(x0, y1 - t, x1, y1, lo);
		rect(x1 - t, y0, x1, y1, lo);
		rect(x0, y0, x1 - 1, y0 + t, hi);
		rect(x0, y0, x0 + t, y1 - 1, hi);
	}
	void window() { bevel(0, 0, w, h, 3, true); }
};

} // namespace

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
	GLuint stripTex = 0;
	std::vector<uint8_t> stripPx;
	bool stripRead = false;
	float cursorU = 0.5f, cursorV = 0.5f; // (où le curseur du jeu a été mis la dernière fois)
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
		std::vector<uint8_t> px((size_t)kStripW * kStripCell * 4, 255);
		for (int k = 0; k < kIconCount; k++) {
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
	int dungeonMode = 1;
	void renderHint();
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
	int helpMode = 0; // 0 l'aide, 1 la fenêtre de modification
	bool helpWasOpen = false, naming = false, namingKbSeen = false;
	std::string nameText;
	int helpHot = -1, editHot = -1;
	GLuint editTex = 0;
	bool editDirty = true;
	void renderEditor();
	void renderChooser();
	void renderGear();
	void renderMenu();
	void upload(GLuint &tex, const std::vector<uint8_t> &px, int w, int h, const char *name = "fenetre");
	// Menu du poignet : ouvert, il reste où il est apparu.
	bool menuOpen = false;
	bool menuAhead = false; // à placer devant le joueur à la prochaine image
	int vrMode = 1, classicView = 0;
	int hudMode = 0; // mode immersif : 0 tout regroupé, 1 classique (la barre du bas du jeu), 2 fenêtres séparées
	bool partyReplace = false;
	// (0.89) la disposition des fenêtres de chaque mode (0 classique, 1 immersif), gardée en passant de
	// l'un à l'autre : en revenant à l'immersif, ses fenêtres reviennent où elles étaient, à leur taille
	UiPlacement modePlacement[2][kUiPanelCount];
	bool modeSaved[2] = {false, false};
	bool classicBar() const { return hudMode == 1 && dungeonMode; } // la barre du bas, comme dans le jeu
	// Le grand bloc (tout regroupé dans un cadre) : en mode immersif s'il est choisi, et toujours dans
	// la vue « Fenêtres » des modes classique et réalité mixte. Sinon (2), des fenêtres séparées.
	bool grouped() const { return !dungeonMode || hudMode == 0; }
	bool splitWins() const { return dungeonMode && hudMode == 2; }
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
	int noticeKind = 0; // 0 : « L3 change la vue », 1 : crédits et prérequis, 2 : la liste de contrôle, 3 : un rapport
	// Mode développeur : la liste de contrôle (par pages) et la fenêtre du rapport
	bool devMode = false;
	std::vector<DevItem> devItems;
	std::string devNote, devName, devStatus, devSig;
	int devFocus = 0; // où écrit le clavier : 0 la note, 1 le nom du rapport
	int devPage = 0, devItem = -1;
	int noticeH() const;
	Vec3 noticePos{0, 0, 0}, noticeRight{1, 0, 0}, noticeUp{0, 1, 0};
	void renderNotice();
	void renderDev(Canvas &cv);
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
	int menuRows() const { return menuPage == 1 ? 11 : menuPage == 2 ? 10 : (dungeonMode ? 10 : 7) + (devMode ? 2 : 0); } // (0.90 : sans le relief des monstres)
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
	static const int kWristMenuTarget = 101, kWristNoticeTarget = 102;
	int cinemaSize = 0;     // 0 moyen, 1 grand, 2 petit, 3 sans
	float cinePitch = 0.0f;  // mode cinéma : la descente des fenêtres du jeu (radians)
	float cineOffA[kUiPanelCount] = {0}, cineOffB[kUiPanelCount] = {0}; // (ce qui a été ajouté à chacune)
	Vec3 shownC[kUiPanelCount]; // (où chaque fenêtre est montrée, la dernière image)
	bool cinemaIntro = false; // l'intro et les menus d'avant la partie dans le noir aussi
	// (dessous, sans bouton, les remerciements)
	int menuH() const { return kMenuRowH * menuRows() + kMenuFootH; }
	// 1 mode, 2 vue, 3 cinéma, 4 avant-partie, 10 la carte (immersif), 11 le confort, 5 manettes, 6 crédits, 7 fermer ; mode
	// développeur : 8 la liste de contrôle, 9 signaler un bug, juste avant « Fermer ». La page du confort : 21 la vignette, 22 les
	// pas, 23 les vibrations, 24 la luminosité, 25 calibrer la hauteur, 26 la pause au retrait du casque, 27 le son 3D,
	// 28 le relief des monstres, 29 retour.
	int menuItem(int row) const {
		if (menuPage == 1)
			return row == 9 ? 30 : row == 10 ? 29 : 20 + row; // (0.90 : le relief des monstres retiré ; 0.96 : 28, la main — droitier ou gaucher ; 1.5 : 30, la page « Poignet »)
		if (menuPage == 2)
			return row == 9 ? 39 : 30 + row; // (1.5 : 31 à 34 les menus — gauche-droite, haut-bas, avant-arrière, rotation —, 35 à 38 la carte, 39 retour)
		const int rows = menuRows();
		if (devMode && row == rows - 3)
			return 8;
		if (devMode && row == rows - 2)
			return 9;
		if (devMode && row == rows - 1)
			return 7;
		// (mode immersif : 10, la carte, après l'avant-partie)
		if (dungeonMode)
			return row <= 4 ? row : row == 5 ? 10 : row == 6 ? 11 : row - 2;
		return row < 3 ? row : row == 3 ? 11 : row + 1;
	}
	// Colonne du groupe recomposée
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

void Ui::Impl::buildKeys() {
	keys.clear();
	keys.push_back({0, 0, 4, "", "", 0, kUiActionToggleDetach});
	keys.push_back({4, 0, 4, "", "", 0, kUiActionResetLayout});
	keys.push_back({8, 0, 3, "", "", 0, kUiActionCloseKeyboard});
	const char *digits = "1234567890";
	for (int i = 0; i < 10; i++)
		keys.push_back({i, 1, 1, std::string(1, digits[i]), "", (unsigned)digits[i], kUiActionNone});
	keys.push_back({10, 1, 1, "<-", "", 8, kUiActionNone});
	const char *rows[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
	for (int i = 0; i < 10; i++)
		keys.push_back({i, 2, 1, std::string(1, rows[0][i]), std::string(1, (char)(rows[0][i] - 32)), (unsigned)rows[0][i], kUiActionNone});
	keys.push_back({10, 2, 1, "-", "", '-', kUiActionNone});
	for (int i = 0; i < 9; i++)
		keys.push_back({i, 3, 1, std::string(1, rows[1][i]), std::string(1, (char)(rows[1][i] - 32)), (unsigned)rows[1][i], kUiActionNone});
	keys.push_back({9, 3, 1, "'", "", '\'', kUiActionNone});
	keys.push_back({10, 3, 1, "!", "", '!', kUiActionNone});
	keys.push_back({0, 4, 1, "Maj", "MAJ", 0, -1});
	for (int i = 0; i < 7; i++)
		keys.push_back({1 + i, 4, 1, std::string(1, rows[2][i]), std::string(1, (char)(rows[2][i] - 32)), (unsigned)rows[2][i], kUiActionNone});
	keys.push_back({8, 4, 1, ",", "", ',', kUiActionNone});
	keys.push_back({9, 4, 1, ".", "", '.', kUiActionNone});
	keys.push_back({10, 4, 1, "?", "", '?', kUiActionNone});
	keys.push_back({0, 5, 2, "\xC9" "chap", "", 27, kUiActionNone});
	keys.push_back({2, 5, 6, "Espace", "", ' ', kUiActionNone});
	keys.push_back({8, 5, 3, "Entr\xE9" "e", "", 13, kUiActionNone});
}

void Ui::Impl::renderKeyboard() {
	Canvas cv{kKbW, kKbH, std::vector<uint8_t>((size_t)kKbW * kKbH * 4)};
	cv.window();
	const int lg = language;
	// (en Latin-1, comme les touches)
	for (Key &k : keys) {
		if (k.action == kUiActionToggleFire)
			k.label = tr(lg, "Fire", "Feu", "Feuer"); // allumé : la touche est enfoncée, son nom en bleu
		else if (k.action == kUiActionToggleDetach)
			k.label = tr(lg, "Panels", "Panneaux", "Fenster");
		else if (k.action == kUiActionResetLayout)
			k.label = tr(lg, "Reset layout", "Tout ranger", "Ordnen");
		else if (k.action == kUiActionCloseKeyboard)
			k.label = tr(lg, "Close", "Fermer", "Schlie\xDF" "en");
		else if (k.action == -1) {
			k.label = tr(lg, "Shift", "Maj", "Umschalt");
			k.shiftLabel = tr(lg, "SHIFT", "MAJ", "UMSCHALT");
		} else if (k.key == 27)
			k.label = tr(lg, "Esc", "\xC9" "chap", "Esc");
		else if (k.key == ' ')
			k.label = tr(lg, "Space", "Espace", "Leertaste");
		else if (k.key == 13)
			k.label = tr(lg, "Enter", "Entr\xE9" "e", "Eingabe");
	}
	for (size_t i = 0; i < keys.size(); i++) {
		const Key &k = keys[i];
		int x0 = k.col * kCellW + 2, y0 = k.row * kCellH + 2, x1 = (k.col + k.span) * kCellW - 2, y1 = (k.row + 1) * kCellH - 2;
		bool option = k.row == 0;
		bool lit = (k.action == -1 && shift) || (k.action == kUiActionToggleFire && fireOn) || (k.action == kUiActionToggleDetach && detached);
		// Une touche est un bouton du jeu ; une option active est enfoncée, son nom en bleu.
		cv.bevel(x0, y0, x1, y1, 2, !lit);
		const Rgb col = lit ? kBlue : option ? kWhite : kGold;
		if (k.action == -1) {
			// Majuscules : une flèche vers le haut (le mot ne tient pas sur la touche)
			const int cx = (x0 + x1) / 2 + (lit ? 1 : 0), cy = (y0 + y1) / 2 + (lit ? 1 : 0);
			for (int pass = 0; pass < 12; pass++) {
				const int o = pass ? 0 : 2;
				const Rgb c = pass ? col : kDark;
				for (int r = 0; r < 9; r++)
					cv.rect(cx - r - o, cy - 11 + r + o, cx + r + 1 - o, cy - 10 + r + o, c);
				cv.rect(cx - 4 - o, cy - 2 + o, cx + 5 - o, cy + 10 + o, c);
			}
			continue;
		}
		const std::string &label = (shift && !k.shiftLabel.empty()) ? k.shiftLabel : k.label; // déjà en Latin-1
		int scale = Canvas::fit(label, x1 - x0 - 6, label.size() == 1 ? 3 : 2);
		int tw = Canvas::textW(label, scale), th = Canvas::textH(scale);
		cv.gtext(label, (x0 + x1 - tw) / 2 + (lit ? 1 : 0), (y0 + y1 - th) / 2 + (lit ? 1 : 0), scale, col);
	}
	upload(kbTex, cv.px, kKbW, kKbH, "clavier");
	kbDirty = false;
}

// Texte UTF-8 -> Latin-1 (la police du clavier).
static std::string latin1(const char *utf8) {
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

void Ui::Impl::upload(GLuint &tex, const std::vector<uint8_t> &px, int w, int h, const char *name) {
	// Banc d'essai : chaque fenêtre dessinée est aussi écrite en image (LOLVR_UI_DUMP = dossier).
	if (const char *dir = getenv("LOLVR_UI_DUMP")) {
		// (LOLVR_UI_DUMP_SEQ : chaque version gardée, numérotée)
		static int seq = 0;
		std::string path = std::string(dir) + "/" + name + (getenv("LOLVR_UI_DUMP_SEQ") ? "_" + std::to_string(seq++) : std::string()) + ".ppm";
		if (FILE *f = fopen(path.c_str(), "wb")) {
			fprintf(f, "P6\n%d %d\n255\n", w, h);
			for (int i = 0; i < w * h; i++)
				fwrite(&px[(size_t)i * 4], 1, 3, f);
			fclose(f);
		}
	}
	if (!tex)
		glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
}

// Les deux fenêtres recomposées :
//  - à droite, les personnages l'un sous l'autre, à leur droite la colonne de l'atlas (lampe,
//    bourse), et sous la bourse le bouton du repos ;
//  - à gauche, le parchemin des sorts (pixels doublés), et dessous la ligne de messages, à sa largeur.
// La fenêtre d'inventaire : la barre rapide (les 8 premières cases) toujours, et dépliée les 5
// autres rangées (40 cases, triables). Les cases sont celles que dessine le jeu.
void Ui::Impl::makeButtons() {
	// Les onglets, comme dans Lands of Lore 2 : des onglets de livre de la couleur des cases de
	// l'inventaire, cerclés de laiton, le bas ouvert (ils sortent de l'inventaire), le haut arrondi.
	// Six images de 64 x 32 côte à côte (le haut de l'image vers l'extérieur) : le tri (normal,
	// visé), ouvrir (inventaire fermé : la flèche vers l'extérieur allumée ; normal, visé), fermer
	// (ouvert : la flèche vers l'intérieur allumée ; normal, visé). Le fond est transparent.
	// (1.3 : huit images, pour des onglets sur les côtés — l'image couchée, son haut vers l'extérieur — : le
	// tri ⇅ (à droite), ouvrir ≡ (à gauche), ▲ et ▼ (à droite) ; chacune normale, puis visée. Les icônes sont
	// dessinées tournées, pour être droites une fois l'onglet couché : à droite, le haut du monde est vers la
	// gauche de l'image ; à gauche, vers sa droite.)
	const int TW = 64, TH = 32, W = TW * 8, H = TH;
	std::vector<uint8_t> px((size_t)W * H * 4, 0);
	auto put = [&](int x, int y, int r, int g, int b) {
		if (x < 0 || y < 0 || x >= W || y >= H)
			return;
		uint8_t *p = &px[((size_t)y * W + x) * 4];
		p[0] = (uint8_t)(r < 0 ? 0 : r > 255 ? 255 : r);
		p[1] = (uint8_t)(g < 0 ? 0 : g > 255 ? 255 : g);
		p[2] = (uint8_t)(b < 0 ? 0 : b > 255 ? 255 : b);
		p[3] = 255;
	};
	// Distance au bord de la forme (négative dehors) : côtés droits, coins du haut arrondis.
	const float R = 9.0f, top = 2.0f, side = 2.0f;
	auto inside = [&](float x, float y) {
		const float l = side, r = TW - side;
		if (y >= TH || x < l || x >= r || y < top)
			return -1.0f;
		float d = std::min(std::min(x - l, r - x), y - top);
		if (y < top + R) {
			const float cx = x < l + R ? l + R : x > r - R ? r - R : x;
			if (cx != x) {
				const float dx = x - cx, dy = y - (top + R);
				d = R - sqrtf(dx * dx + dy * dy);
			}
		}
		return d;
	};
	for (int img = 0; img < 8; img++) {
		const int ox = img * TW;
		const bool hot = img % 2 == 1;
		for (int y = 0; y < TH; y++)
			for (int x = 0; x < TW; x++) {
				const float d = inside(x + 0.5f, y + 0.5f);
				if (d < 0.0f)
					continue;
				// (le grain des cases de l'inventaire : celui du jeu dès qu'on l'a, sinon une imitation)
				int r, g, b;
				if (!tabPatch.empty()) {
					const uint8_t *t = &tabPatch[((size_t)(y % 18) * 18 + (x % 18)) * 3];
					r = t[0]; g = t[1]; b = t[2];
				} else {
					const unsigned h = (unsigned)(x * 73856093u ^ y * 19349663u ^ 0x5bd1e995u) % 23u;
					const int n = (int)h - 11;
					r = 124 + n; g = 40 + n / 2; b = 31 + n / 3;
				}
				if (hot) { r += 26; g += 12; b += 8; }
				if (d < 2.0f) { // le laiton
					r = hot ? 255 : 214; g = hot ? 226 : 160; b = hot ? 130 : 64;
					if (d < 0.9f) { r = r * 3 / 5; g = g * 3 / 5; b = b * 3 / 5; }
				} else if (d < 3.0f) { // l'ombre sous le laiton
					r = r * 2 / 3; g = g * 2 / 3; b = b * 2 / 3;
				}
				put(ox + x, y, r, g, b);
			}
		const int gr = hot ? 255 : 236, gg = hot ? 240 : 196, gb = hot ? 170 : 96; // l'icône allumée
		// L'icône : une ombre portée d'abord, puis l'icône par-dessus.
		struct Dot { int x, y, r, g, b; };
		std::vector<Dot> icon;
		auto px2 = [&](int x, int y, int r, int g, int b) { icon.push_back({x, y, r, g, b}); };
		// Une flèche couchée : pointe vers la gauche (dir -1) ou la droite (+1) de l'image, centrée en (cx, cy).
		auto arrowX = [&](int cx, int cy, int dir, int len) {
			for (int i = 0; i < 6; i++)
				for (int y = -i; y <= i; y++)
					px2(cx + dir * (len / 2 - i), cy + y, gr, gg, gb);
			for (int x = -len / 2 + 5; x <= len / 2 - 5; x++)
				for (int y = -1; y <= 1; y++)
					px2(cx - dir * x, cy + y, gr, gg, gb);
		};
		if (img < 2) {
			// Le tri ⇅ : une flèche vers le haut du monde (la gauche de l'image), une vers le bas, l'une sur l'autre
			arrowX(32, 12, -1, 22);
			arrowX(32, 23, 1, 22);
		} else if (img < 4) {
			// Ouvrir ≡ : trois barres horizontales dans le monde, debout dans l'image
			for (int i = 0; i < 3; i++)
				for (int y = 8; y < 28; y++)
					for (int t = 0; t < 2; t++)
						px2(23 + i * 7 + t, y, gr, gg, gb);
		} else {
			// ▲ (4, 5) ou ▼ (6, 7) : un triangle plein, pointe vers la gauche de l'image (le haut) ou sa droite
			const int dir = img < 6 ? -1 : 1;
			for (int i = 0; i <= 16; i++)
				for (int y = -i / 2; y <= i / 2; y++)
					px2(32 + dir * (8 - i), 18 + y, gr, gg, gb);
		}
		for (const Dot &o : icon)
			put(ox + o.x + 1, o.y + 1, 50, 14, 10);
		for (const Dot &o : icon)
			put(ox + o.x, o.y, o.r, o.g, o.b);
	}
	upload(buttonTex, px, W, H, "onglets");
}

void Ui::Impl::composeInv(const UiFrameInput &in) {
	Composite &c = comp[kCompInv];
	const int key = 1000 + (invExpanded ? 1 : 0) + invRow * 2;
	if (c.tex && c.serial == in.invSerial && c.key == key)
		return;
	c.serial = in.invSerial;
	c.key = key;
	c.texW = kCompTexW[kCompInv];
	c.texH = kCompTexH[kCompInv];
	c.pieces.clear();
	c.w = 176; // (les cases seules : les boutons sont à côté, hors de la fenêtre)
	c.h = invExpanded ? 132 : 22; // (1.3 : fermé, une seule rangée — celle choisie par ▲ ▼)
	c.px.assign((size_t)c.texW * c.texH * 4, 0);
	auto put = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b) {
		if (x < 0 || y < 0 || x >= c.texW || y >= c.texH)
			return;
		uint8_t *p = &c.px[((size_t)y * c.texW + x) * 4];
		p[0] = r; p[1] = g; p[2] = b; p[3] = 255;
	};
	for (int y = 0; y < c.h; y++)
		for (int x = 0; x < c.w; x++)
			put(x, y, 42, 28, 20);
	const int rows = invExpanded ? 6 : 1, first = invExpanded ? 0 : invRow;
	for (int y = 0; y < rows * 22; y++)
		for (int x = 0; x < 176; x++) {
			const uint8_t *s = in.invRgb + ((size_t)(y + first * 22) * 176 + x) * 3;
			put(x, y, s[0], s[1], s[2]);
		}
	// (1.3) Ouvert : la rangée choisie, celle qui reste quand on le referme, dans un fin cadre doré.
	if (invExpanded) {
		const int y0 = invRow * 22, y1 = y0 + 21;
		for (int x = 0; x < 176; x++) {
			put(x, y0, 230, 186, 90);
			put(x, y1, 230, 186, 90);
		}
		for (int y = y0; y <= y1; y++) {
			put(0, y, 230, 186, 90);
			put(175, y, 230, 186, 90);
		}
	}
	// (1.1 : plus de cadre jaune sur la case visée — le curseur et l'objet tenu suffisent)
	upload(c.tex, c.px, c.texW, c.texH, "inventaire");
}

void Ui::Impl::compose(int which, const UiFrameInput &in) {
	if (which == kCompInv && in.invRgb) {
		composeInv(in);
		return;
	}
	Composite &c = comp[which];
	const int n = in.characters < 0 ? 0 : in.characters > 4 ? 4 : in.characters;
	const bool blank = in.compassBlank;
	const int key = (which == kCompInv ? 1 : which == kCompParty ? n * 2 + (blank ? 1 : 0) : (spellsCollapsed ? 1 : 0) + language * 2 + (spellTabHot ? 4 : 0) + (blank ? 8 : 0)) + (in.textBoxActive ? 64 : 0) + (in.spellsCovered ? 128 : 0) + (classicBar() ? 256 : 0) + (in.gameModal ? 512 : 0) + (in.sceneOverLine ? 8192 : 0) +
	                (which == kCompColumn ? (blank ? 4096 : 0) : 0);
	if (c.tex && in.gameSerial == c.serial && key == c.key && !in.mapOver)
		return;
	if (c.tex && in.mapOver && c.key == key && c.serial != 0)
		return; // (l'atlas ouvert : les fenêtres restent telles quelles)
	// Pendant une boîte de texte, les morceaux viennent de l'image d'avant ; sinon on la garde à jour.
	const uint8_t *game = in.gameRgba;
	if (in.gameRgba && in.gameW > 0 && in.gameH > 0) {
		if ((in.textBoxActive || in.gameModal || in.mapOver) && heldW == in.gameW && heldH == in.gameH) {
			game = heldFrame.data();
		} else if (!in.textBoxActive && !in.gameModal && !in.mapOver && which == kCompParty) {
			// Pas une image assombrie (le fondu au noir qui ouvre une scène) : sinon les fenêtres
			// resteraient noires toute la conversation.
			uint64_t sum = 0;
			int n = 0;
			for (int y = 140; y < 200; y += 4)
				for (int x = 0; x < 320; x += 4, n++) {
					const uint8_t *q = in.gameRgba + ((size_t)(y * in.gameH / 200) * in.gameW + (size_t)(x * in.gameW / 320)) * 4;
					sum += q[0] + q[1] + q[2];
				}
			if (sum > (uint64_t)n * 3 * 24) {
				heldFrame.assign(in.gameRgba, in.gameRgba + (size_t)in.gameW * in.gameH * 4);
				heldW = in.gameW;
				heldH = in.gameH;
			}
		}
	}
	c.serial = in.gameSerial;
	c.key = key;
	c.texW = kCompTexW[which];
	c.texH = kCompTexH[which];
	c.pieces.clear();
	int band = -1; // début du bandeau des boutons (colonne de droite)
	if (which == kCompInv) {
		// La ligne d'objets du bas : pendant une grande boîte de texte, le jeu la recouvre ; on garde celle d'avant.
		c.pieces.push_back({0, 0, 237, 22, 83, 178, 237, 22});
		c.w = 237;
		c.h = 22;
	} else if (which == kCompParty && classicBar()) {
		// La barre du bas du jeu telle quelle (la ligne de messages, les flèches, la disquette et le
		// repos, les personnages, la ligne d'objets avec ses flèches) ; à sa droite, la colonne de la
		// boussole.
		c.texW = 384;
		c.texH = 80;
		c.pieces.push_back({0, 0, 320, 79, 0, 121, 320, 79});
		// (1.5 : une seule colonne, à la hauteur de la barre, ses icônes un peu plus petites — coupée en deux,
		// elle faisait deux colonnes côte à côte)
		c.pieces.push_back({321, 0, 21, 79, 288, 0, 32, 122});
		c.w = 342;
		c.h = 79;
	} else if (which == kCompParty) {
		// Comme dans le jeu : la ligne de messages, et dessous les personnages côte à côte (le jeu les
		// place lui-même, au milieu, symétriques). La fenêtre se pose sur l'inventaire. Le repos (ZZZ)
		// est sur la paume droite, la disquette sur la main gauche.
		(void)n;
		c.pieces.push_back({0, 0, 235, 22, 83, 121, 235, 22});
		c.pieces.push_back({0, 22, 235, 35, 83, 143, 235, 35});
		c.w = 235;
		c.h = 57;
	} else if (which == kCompColumn) {
		// La colonne de la boussole détachée, telle quelle.
		c.pieces.push_back({0, 0, 32, 122, 288, 0, 32, 122});
		c.w = 32;
		c.h = 122;
	} else {
		// Le parchemin (pixels doublés) ; à sa droite, la colonne de la boussole (l'atlas, la lampe,
		// la bourse), à la même échelle. Les messages sont au-dessus des personnages (ou, interface
		// classique, dans la barre du bas avec la colonne).
		int y = kSpellTabH;
		c.pieces.push_back({6, y, 224, 242, 0, 0, 112, 121});
		c.w = 236;
		if (false) { // (la colonne est sa propre fenêtre, collée à droite des personnages)
			c.pieces.push_back({232, y, 64, 244, 288, 0, 32, 122});
			c.w = 296;
		}
		y += 244;
		c.h = y;
	}
	c.px.assign((size_t)c.texW * c.texH * 4, 0);
	for (int i = 0; i < c.texW * c.texH; i++) {
		uint8_t *p = &c.px[(size_t)i * 4];
		p[0] = 42; p[1] = 28; p[2] = 20; p[3] = 255; // bois sombre entre les morceaux
	}
	// Le bandeau des boutons : un peu plus clair, séparé du reste par un filet.
	if (band >= 0)
		for (int y = band; y < c.h && y < c.texH; y++)
			for (int x = 0; x < c.w; x++) {
				uint8_t *p = &c.px[((size_t)y * c.texW + x) * 4];
				bool line = y < band + 1;
				p[0] = line ? 140 : 62; p[1] = line ? 108 : 44; p[2] = line ? 72 : 30;
			}
	if (in.gameRgba && in.gameW >= 320 && in.gameH >= 200) {
		for (const Piece &pc : c.pieces) {
			const bool off = pc.sx == 288 && blank;
			for (int y = 0; y < pc.dh; y++)
				for (int x = 0; x < pc.dw; x++) {
					int dx = pc.dx + x, dy = pc.dy + y;
					if (dx >= c.texW || dy >= c.texH)
						continue;
					uint8_t *p = &c.px[((size_t)dy * c.texW + dx) * 4];
					if (off) {
						p[0] = p[1] = p[2] = 0;
						continue;
					}
					int gx = pc.sx + x * pc.sw / pc.dw, gy = pc.sy + y * pc.sh / pc.dh;
					int sx = gx * in.gameW / 320, sy = gy * in.gameH / 200;
					// Le parchemin des sorts (au-dessus de la boîte de texte) reste à jour : un sort
					// appris pendant une conversation s'y écrit.
					// (la ligne de messages du bloc des personnages : toujours celle du moment ; la bande de
					// texte du jeu la recouvre quand elle s'agrandit)
					const bool liveLine = which == kCompParty && !classicBar() && pc.sy == 121 && pc.sh == 22 && !in.sceneOverLine; // (0.98 : pas sous l'image d'une scène)
					// (un menu du jeu par-dessus : tout vient de l'image d'avant)
					const uint8_t *from = !in.gameModal && !in.mapOver && (((which == kCompSpells || which == kCompColumn) && pc.sy + pc.sh <= 122 && !in.spellsCovered) || liveLine) ? in.gameRgba : game;
					const uint8_t *src = from + ((size_t)sy * in.gameW + sx) * 4;
					p[0] = src[0]; p[1] = src[1]; p[2] = src[2];
				}
		}
	}
	// (0.99) Le parchemin seul : la pierre autour devient transparente (interfaces regroupée et en fenêtres).
	// Ligne par ligne, du premier au dernier pixel du parchemin ou de ses rouleaux (jaunes, dorés) ; le texte
	// entre eux reste. Sans sort, il n'y a rien à montrer.
	if (which == kCompSpells && !classicBar()) {
		std::vector<int> x0(c.h, -1), x1(c.h, -1);
		int first = -1, last = -1;
		for (int y = 0; y < c.h && y < c.texH; y++) {
			int n = 0, a = c.w, b = -1;
			for (int x = 0; x < c.w && x < c.texW; x++) {
				const uint8_t *p = &c.px[((size_t)y * c.texW + x) * 4];
				if (p[0] > 140 && p[0] - p[2] > 70 && p[1] > 80) {
					n++;
					a = x < a ? x : a;
					b = x > b ? x : b;
				}
			}
			if (n >= 6) {
				x0[y] = a;
				x1[y] = b;
				first = first < 0 ? y : first;
				last = y;
			}
		}
		for (int y = first + 1; y < last && first >= 0; y++)
			if (x0[y] < 0) { // (une ligne sans jaune au milieu : celle d'avant)
				x0[y] = x0[y - 1];
				x1[y] = x1[y - 1];
			}
		for (int y = 0; y < c.h && y < c.texH; y++)
			for (int x = 0; x < c.w && x < c.texW; x++)
				if (x0[y] < 0 || x < x0[y] || x > x1[y])
					c.px[((size_t)y * c.texW + x) * 4 + 3] = 0;
		// (1.0) Le liseré gris : les pixels de pierre restés au bord du parchemin (gris ou sombres : au-dessus
		// du rouleau du haut, entre ses deux bouts) s'effacent aussi, de proche en proche, puis chaque pixel
		// effacé prend la couleur du parchemin le plus proche — l'image adoucie mêlait leur gris au bord.
		const int W = std::min(c.w, c.texW), H = std::min(c.h, c.texH);
		auto px = [&](int x, int y) { return &c.px[((size_t)y * c.texW + x) * 4]; };
		auto clear = [&](int x, int y) { return x < 0 || y < 0 || x >= W || y >= H || px(x, y)[3] == 0; };
		for (int pass = 0; pass < 12; pass++) {
			std::vector<size_t> drop;
			for (int y = 0; y < H; y++)
				for (int x = 0; x < W; x++) {
					const uint8_t *p = px(x, y);
					if (p[3] == 0 || !(clear(x - 1, y) || clear(x + 1, y) || clear(x, y - 1) || clear(x, y + 1)))
						continue;
					const int mx = std::max({(int)p[0], (int)p[1], (int)p[2]}), mn = std::min({(int)p[0], (int)p[1], (int)p[2]});
					if (mx - mn < 40 || mx < 110) // (gris, noir, blanc ou sombre : pas le parchemin, jaune ou doré)
						drop.push_back((size_t)y * c.texW + x);
				}
			if (drop.empty())
				break;
			for (size_t i : drop)
				c.px[i * 4 + 3] = 0;
		}
		for (int y = 0; y < H; y++) {
			int near = -1; // (sur la ligne, le pixel gardé le plus proche à gauche, puis à droite)
			for (int x = 0; x < W; x++)
				if (px(x, y)[3]) { near = x; break; }
			for (int x = 0; x < W && near >= 0; x++) {
				if (px(x, y)[3])
					near = x;
				else
					memcpy(px(x, y), px(near, y), 3);
			}
		}
		for (int y = 0; y < H; y++) { // (les lignes sans parchemin : celle d'à côté)
			bool any = false;
			for (int x = 0; x < W && !any; x++)
				any = px(x, y)[3] != 0;
			if (any || first < 0)
				continue;
			const int from = y < first ? first : last;
			for (int x = 0; x < W; x++)
				memcpy(px(x, y), px(x, from), 3);
		}
	}
	// (1.3) Les cases des personnages découpées comme le parchemin (interfaces regroupée et en fenêtres) :
	// la ligne de messages et chaque case entière (portrait, nom, barres, mains) ; la pierre autour et entre
	// elles devient transparente. Les cases : le bord noir du haut (ligne 143 du jeu), sinon leur place
	// calculée comme le jeu (calcCharPortraitXpos : 66 de large, réparties sur 235).
	if (which == kCompParty)
		partyCut = false;
	if (which == kCompParty && !classicBar() && n > 0 && c.h == 57) {
		const int W = std::min(c.w, c.texW), H = std::min(c.h, c.texH);
		auto px = [&](int x, int y) { return &c.px[((size_t)y * c.texW + x) * 4]; };
		int bx[4], nb = 0;
		for (int x = 0; x < W && nb <= 4;) {
			int e = x;
			while (e < W && px(e, 22)[0] + px(e, 22)[1] + px(e, 22)[2] < 30)
				e++;
			if (e - x >= 60 && e - x <= 70) {
				if (nb < 4)
					bx[nb] = x;
				nb++;
			}
			x = e > x ? e : x + 1;
		}
		// (1.4 : les cases que le jeu montre vraiment, même si leur nombre n'est pas encore le bon — quand
		// Timothy se joint au groupe, le jeu dessine encore une seule case un instant ; à leurs places
		// calculées, on voyait deux cases de pierre vides)
		if (nb > 4)
			nb = 4;
		if (nb == 0) {
			const int t = (235 - n * 66) / (n + 1);
			for (int i = 0; i < n; i++)
				bx[i] = i * 66 + t * (i + 1);
			nb = n;
		}
		auto keep = [&](int x, int y) {
			if (y <= 20)
				return true; // (la ligne de messages, avec son liseré)
			if (y < 22 || y > 55)
				return false;
			for (int i = 0; i < nb; i++)
				if (x >= bx[i] && x < bx[i] + 66)
					return true;
			return false;
		};
		for (int y = 0; y < H; y++)
			for (int x = 0; x < W; x++)
				if (!keep(x, y))
					px(x, y)[3] = 0;
		// (l'image adoucie : chaque pixel effacé prend la couleur du pixel gardé le plus proche)
		for (int y = 0; y < H; y++) {
			int near = -1;
			for (int x = 0; x < W; x++)
				if (px(x, y)[3]) { near = x; break; }
			for (int x = 0; x < W && near >= 0; x++) {
				if (px(x, y)[3])
					near = x;
				else
					memcpy(px(x, y), px(near, y), 3);
			}
		}
		for (int y = 21; y < H; y++) // (les lignes sans case : celle d'à côté)
			if (y == 21 || y > 55)
				for (int x = 0; x < W; x++)
					memcpy(px(x, y), px(x, y == 21 ? 22 : 55), 3);
		partyCut = true;
	}
	// Le bandeau du livre de sorts : un clic l'ouvre ou le replie.
	if (which == kCompSpells && kSpellTabH > 0) {
		// Un bouton du jeu, à la taille de ses pixels (doublés ici comme le parchemin).
		Canvas cv{c.w, kSpellTabH, std::vector<uint8_t>((size_t)c.w * kSpellTabH * 4)};
		cv.bevel(0, 0, c.w, kSpellTabH, 2, true, spellTabHot ? kLight : kFace);
		std::string label = latin1(tr(language, "Spellbook", "Livre de sorts", "Zauberbuch"));
		const int sc = 1;
		cv.gcenter(label, 0, c.w, (kSpellTabH - Canvas::textH(sc)) / 2 > 0 ? (kSpellTabH - Canvas::textH(sc)) / 2 : 0, sc, spellTabHot ? kWhite : kGold);
		for (int y = 0; y < kSpellTabH; y++)
			memcpy(&c.px[(size_t)y * c.texW * 4], &cv.px[(size_t)y * c.w * 4], (size_t)c.w * 4);
	}
	upload(c.tex, c.px, c.texW, c.texH, which == kCompParty ? "groupe" : which == kCompInv ? "inventaire" : which == kCompColumn ? "colonne" : "sorts");
}

// L'atlas : la page de l'atlas telle que le jeu la dessine (le moteur la refait à chaque pas),
// pixels doublés comme le livre de sorts, sous un bandeau qui la replie.
void Ui::Impl::composeAtlas(const UiFrameInput &in) {
	const UiMap &m = *in.map;
	Composite &c = comp[kCompAtlas];
	const bool live = in.atlasLive && in.gameRgba && in.gameW == 320 && in.gameH == 200;
	const int key = (atlasTabHot ? 2 : 0) + language * 4 + (live ? 1 : 0);
	const uint32_t serial = live ? in.gameSerial : m.serial;
	if (c.tex && atlasSerial == serial && atlasKey == key)
		return;
	atlasSerial = serial;
	atlasKey = key;
	c.texW = kAtlasW;
	c.texH = kAtlasH;
	c.pieces.clear();
	c.w = kAtlasW;
	c.h = kAtlasH;
	Canvas cv{kAtlasW, kAtlasH, std::vector<uint8_t>((size_t)kAtlasW * kAtlasH * 4)};
	if (live) {
		for (int y = 0; y < 400; y++)
			for (int x = 0; x < 640; x++) {
				const uint8_t *src = in.gameRgba + ((size_t)(y >> 1) * 320 + (x >> 1)) * 4;
				uint8_t *p = &cv.px[((size_t)y * kAtlasW + x) * 4];
				p[0] = src[0];
				p[1] = src[1];
				p[2] = src[2];
				p[3] = 255;
			}
		upload(c.tex, cv.px, kAtlasW, kAtlasH, "atlas");
		return;
	}
	if (m.rgb)
		for (int y = 0; y < 400; y++)
			for (int x = 0; x < 640; x++) {
				const uint8_t *src = m.rgb + ((size_t)(y >> 1) * 320 + (x >> 1)) * 3;
				uint8_t *p = &cv.px[((size_t)y * kAtlasW + x) * 4];
				p[0] = src[0];
				p[1] = src[1];
				p[2] = src[2];
				p[3] = 255;
			}
	// « Fermer » dans la case vide de la page : un clic ferme la fenêtre.
	{
		const std::string t = latin1(tr(language, "Close", "Fermer", "Schließen"));
		const int sc = Canvas::fit(t, kAtlasCloseX1 - kAtlasCloseX0 - 8, 2);
		cv.gcenter(t, kAtlasCloseX0, kAtlasCloseX1, (kAtlasCloseY0 + kAtlasCloseY1 - Canvas::textH(sc)) / 2, sc, atlasTabHot ? kWhite : kGold);
	}
	upload(c.tex, cv.px, kAtlasW, kAtlasH, "atlas");
}

void Ui::Impl::placeAtlas(UiPlacement *placement) {
	if (grouped()) {
		// À droite du grand bloc (à droite de la colonne de la boussole), le haut au même niveau.
		const UiPlacement &p = placement[kPanelParty];
		UiPlacement &a = placement[kPanelAtlas];
		const float dist = p.c >= 0.2f ? p.c : 1.0f;
		const float pw = 235.0f * p.scale * 0.5f, ph = 57.0f * 1.2f * p.scale * 0.5f, colW = 32.0f * p.scale;
		a.scale = clampf(p.scale * (0.0008f / 0.0034f), 0.0004f, 0.02f);
		const float aw = kAtlasW * a.scale * 0.5f, ah = kAtlasH * 1.2f * a.scale * 0.5f;
		a.c = dist;
		a.a = wrapAngle(p.a - (pw + 0.012f + colW + 0.04f + aw) / dist);
		a.b = clampf(p.b + (ph - ah) / dist, -1.35f, 1.35f);
		return;
	}
	const UiPlacement &p = placement[kPanelParty];
	const float pw = (comp[kCompParty].w ? (float)comp[kCompParty].w : kSources[kPanelParty].w) * p.scale * 0.5f;
	const float ph = (comp[kCompParty].h ? (float)comp[kCompParty].h : kSources[kPanelParty].h) * 1.2f * p.scale * 0.5f;
	UiPlacement &a = placement[kPanelAtlas];
	a.scale = clampf(p.scale * (0.0008f / 0.0034f), 0.0004f, 0.02f);
	const float aw = kAtlasW * a.scale * 0.5f, ah = kAtlasH * 1.2f * a.scale * 0.5f;
	const float dist = p.c >= 0.2f ? p.c : 1.0f;
	a.c = dist;
	a.a = wrapAngle(p.a - (pw + 0.03f + aw) / dist);
	a.b = clampf(p.b + (ph - ah) / dist, -1.35f, 1.35f);
}

// Boutons de la fenêtre du choix de la vue, en pixels de son image (même taille que l'aide).
const int kChooseY0 = 70, kChooseY1 = 292;
const int kChooseX[3][2] = {{16, 212}, {222, 418}, {428, 624}}; // classique, réalité mixte, immersif
// Dessous, la langue : trois boutons, le nom et le drapeau.
const int kLangY0 = 304, kLangY1 = 412;
const int kLangX[3][2] = {{24, 212}, {226, 414}, {428, 616}};

// Un drapeau de w x h pixels : anglais (Union Jack), français (le Québec), allemand.
static void drawFlag(Canvas &cv, int lang, int x0, int y0, int w, int h) {
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			Rgb c;
			if (lang == kLangFrench) {
				// Le fleurdelisé du Québec (3:2) : croix blanche (1/6 de la largeur, 1/4 de la hauteur),
				// une fleur de lys au milieu de chaque quart bleu. La fleur : la couverture en blanc de
				// chaque pixel d'un quart de 40 x 24, mesurée sur le drapeau officiel.
				static const uint8_t kLys[24][40] = {
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 82, 108, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 244, 251, 50, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 143, 255, 255, 168, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 214, 255, 255, 238, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 233, 255, 255, 254, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 192, 255, 255, 216, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 61, 85, 8, 108, 255, 255, 133, 4, 80, 67, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 94, 255, 255, 203, 31, 252, 255, 47, 184, 255, 255, 121, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 199, 255, 255, 255, 106, 197, 221, 84, 255, 255, 255, 225, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 181, 254, 116, 150, 182, 140, 164, 161, 168, 113, 254, 205, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 33, 182, 1, 3, 200, 117, 140, 193, 13, 1, 187, 45, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 13, 255, 255, 255, 255, 255, 255, 37, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 57, 57, 206, 227, 57, 57, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 83, 253, 255, 105, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 50, 213, 225, 63, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 86, 112, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
				};
				const int qw = w * 5 / 12, qh = h * 3 / 8; // un quart bleu
				const Rgb blue = {0, 61, 165};
				const bool inX = x < qw || x >= w - qw, inY = y < qh || y >= h - qh;
				if (!inX || !inY) {
					c = {255, 255, 255};
				} else {
					const int lx = (x < qw ? x : x - (w - qw)) * 40 / qw, ly = (y < qh ? y : y - (h - qh)) * 24 / qh;
					const int a = kLys[ly < 24 ? ly : 23][lx < 40 ? lx : 39];
					c = {(uint8_t)(blue.r + (255 - blue.r) * a / 255), (uint8_t)(blue.g + (255 - blue.g) * a / 255), (uint8_t)(blue.b + (255 - blue.b) * a / 255)};
				}
			} else if (lang == kLangGerman) {
				c = y * 3 < h ? Rgb{0, 0, 0} : y * 3 < 2 * h ? Rgb{221, 0, 0} : Rgb{255, 206, 0};
			} else {
				// Fond bleu, sautoirs blancs et rouges, croix blanche et rouge
				const float fx = (float)x + 0.5f, fy = (float)y + 0.5f, k = (float)h / (float)w;
				const float n = sqrtf(1.0f + k * k);
				const float d1 = fabsf(fy - fx * k) / n, d2 = fabsf(fy - ((float)h - fx * k)) / n;
				const float dd = d1 < d2 ? d1 : d2;
				const float cx = fabsf(fx - w * 0.5f), cy = fabsf(fy - h * 0.5f);
				c = {1, 33, 105};
				if (dd < h * 0.10f)
					c = {255, 255, 255};
				if (dd < h * 0.04f)
					c = {200, 16, 46};
				if (cx < h * 0.17f || cy < h * 0.17f)
					c = {255, 255, 255};
				if (cx < h * 0.10f || cy < h * 0.10f)
					c = {200, 16, 46};
			}
			cv.rect(x0 + x, y0 + y, x0 + x + 1, y0 + y + 1, c);
		}
	// Un liseré sombre, comme les boutons du jeu
	cv.rect(x0 - 1, y0 - 1, x0 + w + 1, y0, kDark);
	cv.rect(x0 - 1, y0 + h, x0 + w + 1, y0 + h + 1, kDark);
	cv.rect(x0 - 1, y0, x0, y0 + h, kDark);
	cv.rect(x0 + w, y0, x0 + w + 1, y0 + h, kDark);
}

// Crédits et prérequis : sur quoi le mod repose, et merci.
static const char *creditsTitle(int lang) { return tr(lang, "Credits & Requirements", "Crédits et prérequis", "Credits & Voraussetzungen"); }
// Mentions légales : projet de fan, sans lien avec les ayants droit, fichiers du jeu à fournir.
static const char *legalTitle(int lang) { return tr(lang, "Legal Notice", "Mentions légales", "Rechtlicher Hinweis"); }
static const char *requirementsText(int lang) {
	return tr(lang, "Unofficial, non-commercial fan project. Not affiliated with or endorsed by Electronic Arts, Westwood Studios, or Virgin Interactive. Requires legally obtained original game files (e.g., GOG release) to play.",
	          "Projet de fan non officiel et non commercial. Non affilié à ou approuvé par Electronic Arts, Westwood Studios ou Virgin Interactive. Nécessite les fichiers originaux du jeu obtenus légalement (ex. version GOG).",
	          "Inoffizielles, nicht kommerzielles Fanprojekt. Nicht mit Electronic Arts, Westwood Studios oder Virgin Interactive verbunden oder von ihnen unterstützt. Erfordert legal erworbene Originalspieldateien (z. B. die GOG-Version).");
}
static const char *creditsText(int lang) {
	return tr(lang, "This VR mod runs on ScummVM, thanks to the hard work of its team.",
	          "Ce mod VR fonctionne avec ScummVM, grâce au travail acharné de son équipe.",
	          "Diese VR-Mod läuft mit ScummVM, dank der harten Arbeit seines Teams.");
}

// Premier lancement : vue classique ou mode immersif.
void Ui::Impl::renderChooser() {
	Canvas cv{kHelpW, kChooserH, std::vector<uint8_t>((size_t)kHelpW * kChooserH * 4)};
	cv.window();
	cv.gcenter(latin1(tr(language, "Choose your view and language", "Choisis ta vue et ta langue", "Wähle Ansicht und Sprache")), 0, kHelpW, 20, 3, kWhite);
	static const char *const labels[3][3] = {{"Classic", "Mixed reality", "Immersive"}, {"Classique", "Réalité mixte", "Immersif"}, {"Klassisch", "Mixed Reality", "Immersiv"}};
	static const char *const texts[3][3] = {
		{"The game screen in a medieval library, or on an old 486 PC.",
		 "The game screen in your own room, seen through the headset's cameras.",
		 "Walk inside the dungeon rebuilt in 3D around you. The game screen appears when needed."},
		{"L'écran du jeu dans une bibliothèque médiévale, ou sur un vieux PC 486.",
		 "L'écran du jeu dans ta propre pièce, vue par les caméras du casque.",
		 "Marche dans le donjon reconstruit en 3D autour de toi. L'écran du jeu vient au besoin."},
		{"Der Spielbildschirm in einer mittelalterlichen Bibliothek oder auf einem alten 486er-PC.",
		 "Der Spielbildschirm in deinem eigenen Zimmer, durch die Kameras des Headsets.",
		 "Geh durch den Dungeon, in 3D um dich herum nachgebaut. Der Spielbildschirm erscheint bei Bedarf."}};
	const int lang = language == kLangFrench ? 1 : language == kLangGerman ? 2 : 0;
	for (int b = 0; b < 3; b++) {
		int x0 = kChooseX[b][0], x1 = kChooseX[b][1];
		cv.bevel(x0, kChooseY0, x1, kChooseY1, 3, true);
		const std::string lb = latin1(labels[lang][b]);
		cv.gcenter(lb, x0, x1, kChooseY0 + 22, Canvas::fit(lb, x1 - x0 - 16, 3), kGold);
		int y = kChooseY0 + 78;
		for (const std::string &l : Canvas::wrap(latin1(texts[lang][b]), x1 - x0 - 20, 2)) {
			cv.gcenter(l, x0, x1, y, 2, kPale);
			y += 22;
		}
	}
	// La langue (celle de l'application et du jeu) : le nom dans sa langue, le drapeau dessous.
	static const char *const names[3] = {"English", "Français", "Deutsch"};
	for (int b = 0; b < 3; b++) {
		const int x0 = kLangX[b][0], x1 = kLangX[b][1];
		const bool on = language == b;
		cv.bevel(x0, kLangY0, x1, kLangY1, 3, !on);
		cv.gcenter(latin1(names[b]), x0 + (on ? 1 : 0), x1 + (on ? 1 : 0), kLangY0 + 9 + (on ? 1 : 0), 2, on ? kBlue : kGold);
		drawFlag(cv, b, (x0 + x1) / 2 - 48 + (on ? 1 : 0), kLangY0 + 33 + (on ? 1 : 0), 96, 64);
	}
	int y = 426;
	for (const std::string &l : Canvas::wrap(latin1(tr(language, "You can change this later: the gear on your left wrist opens the game menu, then \"VR controls\".",
	                                                   "Tu pourras changer plus tard : l'engrenage sur ton poignet gauche ouvre le menu du jeu, puis \"Réglages VR\".",
	                                                   "Du kannst das später ändern: Das Zahnrad an deinem linken Handgelenk öffnet das Spielmenü, dann \"VR-Optionen\".")),
	                                         kHelpW - 48, 2)) {
		cv.gcenter(l, 0, kHelpW, y, 2, kGold);
		y += 22;
	}
	// Crédits et prérequis, sous un filet
	y += 6;
	cv.rect(24, y, kHelpW - 24, y + 1, kDark);
	cv.rect(24, y + 1, kHelpW - 24, y + 2, kLight);
	y += 8;
	cv.gcenter(latin1(creditsTitle(language)), 0, kHelpW, y, 2, kWhite);
	y += 24;
	for (const std::string &l : Canvas::wrap(latin1(creditsText(language)), kHelpW - 48, 2)) {
		cv.gcenter(l, 0, kHelpW, y, 2, kPale);
		y += 20;
	}
	y += 4;
	const std::string legal = latin1(legalTitle(language)) + " : " + latin1(requirementsText(language));
	for (const std::string &l : Canvas::wrap(legal, kHelpW - 48, 1)) {
		cv.gcenter(l, 0, kHelpW, y, 1, kGold);
		y += 12;
	}
	upload(chooserTex, cv.px, kHelpW, kChooserH, "choix");
	chooserDirty = false;
}

// --- Profils de manettes --------------------------------------------------------------------------

// (0.81 : X, le sort suivant ou le niveau suivant ; Y, le clic droit — boire, utiliser ; la carte n'a plus de bouton)
const uint8_t kClassicMap[kSlotCount] = {kFnAttack, kFnMagic, kFnNextSpell, kFnRightClick, kFnNextChar, kFnView, kFnRecenter};

static const char *slotName(int lang, int s) {
	switch (s) {
	case kSlotA: return "A";
	case kSlotB: return "B";
	case kSlotX: return "X";
	case kSlotY: return "Y";
	case kSlotGrip: return tr(lang, "Grips (left, right)", "Poignées (gauche, droite)", "Griffe (links, rechts)");
	case kSlotL3: return tr(lang, "Left stick click", "Clic joystick gauche", "Linker Stick-Klick");
	default: return tr(lang, "Right stick click", "Clic joystick droit", "Rechter Stick-Klick");
	}
}

static const char *fnName(int lang, int f) {
	switch (f) {
	case kFnAttack: return tr(lang, "Attack (menus: Enter)", "Attaquer (menus : Entrée)", "Angriff (Menüs: Eingabe)");
	case kFnMagic: return tr(lang, "Magic (menus: Escape)", "Magie (menus : Échap)", "Magie (Menüs: Esc)");
	case kFnRightClick: return tr(lang, "Right click (drink, use)", "Clic droit (boire, utiliser)", "Rechtsklick (trinken, benutzen)");
	case kFnMap: return tr(lang, "Map", "Carte", "Karte");
	case kFnRecenter: return tr(lang, "Recenter", "Recentrer", "Zentrieren");
	case kFnView: return tr(lang, "View; hold: screen size", "Vue ; maintenu : taille écran", "Ansicht; halten: Bildgröße");
	case kFnEnter: return tr(lang, "Enter", "Entrée", "Eingabe");
	case kFnEscape: return tr(lang, "Escape (skip)", "Échap (passer)", "Esc (überspringen)");
	case kFnAtlas: return tr(lang, "Atlas window", "Fenêtre de l'atlas", "Atlas-Fenster");
	case kFnNextChar: return tr(lang, "Change character", "Changer de personnage", "Figur wechseln");
	case kFnKeyboard: return tr(lang, "Keyboard", "Clavier", "Tastatur");
	case kFnNextSpell: return tr(lang, "Next spell; levels: next level", "Sort suivant ; niveaux : suivant", "Nächster Zauber; Stufen: nächste");
	default: return tr(lang, "Nothing", "Rien", "Nichts");
	}
}

// Le nom d'un profil, en Latin-1 (« Classique » dans la langue de l'application).
static std::string profileLabel(int lang, const std::string &name) {
	return name.empty() ? latin1(tr(lang, "Classic", "Classique", "Klassisch")) : name;
}

// Boutons du bas de l'aide, et de la fenêtre de modification (pixels de leur image).
const int kHelpBtnY0 = 466, kHelpBtnY1 = 506;
const int kHelpBtnX[2][2] = {{110, 310}, {330, 530}};
const int kEditProfY0 = 50, kEditProfY1 = 88, kEditRowY0 = 100, kEditRowH = 40, kEditValX0 = 300, kEditValX1 = 618;
const int kEditArrowX[2][2] = {{232, 272}, {578, 618}};
const int kEditBtnY0 = 438, kEditBtnY1 = 478;
const int kEditBtnX[4][2] = {{12, 158}, {168, 314}, {324, 470}, {480, 628}};

// La zone visée dans la fenêtre de modification : 0 et 1 profil précédent ou suivant, 10 + bouton
// (20 + bouton : à gauche, la fonction précédente), 30 + n les boutons du bas ; -1 rien.
static int editorZone(int px, int py) {
	if (py >= kEditProfY0 && py < kEditProfY1)
		for (int k = 0; k < 2; k++)
			if (px >= kEditArrowX[k][0] && px < kEditArrowX[k][1])
				return k;
	for (int s = 0; s < kSlotCount; s++) {
		const int y0 = kEditRowY0 + s * kEditRowH;
		if (py >= y0 + 3 && py < y0 + kEditRowH - 3 && px >= kEditValX0 && px < kEditValX1)
			return (px < kEditValX0 + 44 ? 20 : 10) + s;
	}
	if (py >= kEditBtnY0 && py < kEditBtnY1)
		for (int k = 0; k < 4; k++)
			if (px >= kEditBtnX[k][0] && px < kEditBtnX[k][1])
				return 30 + k;
	return -1;
}

void Ui::Impl::renderHelp() {
	const int L = language;
	auto line = [](const char *a, const char *b) { return std::string(a) + " .. " + b; };
	std::vector<std::string> lines = {
		std::string("#") + tr(L, "CONTROLLER MAPPING", "LES MANETTES ET LES BOUTONS", "STEUERUNG UND TASTEN"),
		"",
		std::string("#") + tr(L, "Always", "Toujours", "Immer"),
		line(tr(L, "Aim + trigger", "Viser + gâchette", "Zielen + Abzug"), tr(L, "left click", "clic gauche", "Linksklick")),
		line(tr(L, "Left stick", "Joystick gauche", "Linker Stick"), tr(L, "walk where you look", "marcher là où l'on regarde", "dorthin gehen, wohin du schaust")),
		line(tr(L, "Right stick (sideways)", "Joystick droit (côtés)", "Rechter Stick (seitlich)"), tr(L, "turn", "tourner", "drehen")),
		line(tr(L, "Menu button (left)", "Bouton menu (gauche)", "Menütaste (links)"), tr(L, "save, load, quit", "sauver, charger, quitter", "speichern, laden, beenden")),
		// (0.96 : gaucher, les poignets échangés)
		line(leftHanded ? tr(L, "Right wrist (gear)", "Poignet droit (engrenage)", "Rechtes Handgelenk (Zahnrad)") : tr(L, "Left wrist (gear)", "Poignet gauche (engrenage)", "Linkes Handgelenk (Zahnrad)"), tr(L, "game menu, VR controls", "menu du jeu, réglages VR", "Spielmenü, VR-Optionen")),
		line(leftHanded ? tr(L, "Right wrist (floppy)", "Poignet droit (disquette)", "Rechtes Handgelenk (Diskette)") : tr(L, "Left wrist (floppy)", "Poignet gauche (disquette)", "Linkes Handgelenk (Diskette)"), tr(L, "quick save; held 2 s: quick load", "sauvegarde rapide ; tenue 2 s : la recharger", "Schnellspeichern; 2 s halten: laden")),
		line(leftHanded ? tr(L, "Right wrist (ZZZ)", "Poignet droit (ZZZ)", "Rechtes Handgelenk (ZZZ)") : tr(L, "Left wrist (ZZZ)", "Poignet gauche (ZZZ)", "Linkes Handgelenk (ZZZ)"), tr(L, "rest", "se reposer", "rasten")), // (0.98 : avec l'engrenage)
		line(tr(L, "Brass bar + hold trigger", "Barrette + gâchette tenue", "Messingleiste + Abzug halten"), tr(L, "move a window", "déplacer une fenêtre", "Fenster verschieben")),
		line(tr(L, "Corner + hold trigger", "Coin + gâchette tenue", "Ecke + Abzug halten"), tr(L, "resize", "agrandir, réduire", "Größe ändern")),
		"",
		std::string("#") + tr(L, "Buttons", "Boutons", "Tasten") + " : " + "\x01",
	};
	for (int sl = 0; sl < kSlotCount; sl++)
		lines.push_back(line(slotName(L, sl), fnName(L, draft[sl])));
	Canvas cv{kHelpW, kHelpH, std::vector<uint8_t>((size_t)kHelpW * kHelpH * 4)};
	cv.window();
	// « bouton .. action » : deux colonnes, l'écriture du jeu n'ayant pas des lettres de même
	// largeur pour aligner les points.
	auto split = [](const std::string &s, std::string &l, std::string &r) {
		size_t p = s.find(" ..");
		if (p == std::string::npos)
			return false;
		l = s.substr(0, p);
		r = s.substr(p + 4);
		return true;
	};
	const int x0 = 22, xMax = kHelpW - 12;
	int col = x0, y = 20;
	for (size_t i = 0; i < lines.size(); i++) {
		const bool title = !lines[i].empty() && lines[i][0] == '#';
		std::string text = latin1((title ? lines[i].substr(1) : lines[i]).c_str()), l, r;
		const size_t mark = text.find('\x01');
		if (mark != std::string::npos)
			text = text.substr(0, mark) + profileLabel(L, profiles[activeProfile].name) + (draftChanged() ? " *" : "");
		if (text.empty()) {
			y += 6;
			continue;
		}
		if (title) {
			cv.gtext(text, 14, y, 2, kWhite);
			cv.rect(10, y + 18, kHelpW - 10, y + 19, kDark);
			cv.rect(10, y + 19, kHelpW - 10, y + 20, kLight);
			y += 23;
			col = x0;
			for (size_t j = i + 1; j < lines.size() && (lines[j].empty() || lines[j][0] != '#'); j++) {
				std::string t = latin1(lines[j].c_str()), a, b;
				if (split(t, a, b) && x0 + Canvas::textW(a, 2) + 24 > col)
					col = x0 + Canvas::textW(a, 2) + 24;
			}
		} else if (split(text, l, r)) {
			cv.gtext(l, x0, y, 2, kGold);
			const int sc = Canvas::fit(r, xMax - col, 2);
			cv.gtext(r, col, y, sc, kPale);
			y += 18;
		} else {
			cv.gtext(text, x0, y, Canvas::fit(text, xMax - x0, 2), kGold);
			y += 18;
		}
	}
	// En bas : modifier les boutons, fermer.
	const char *labels[2] = {tr(L, "Customize", "Modifier", "Anpassen"), tr(L, "Close", "Fermer", "Schließen")};
	for (int k = 0; k < 2; k++) {
		cv.bevel(kHelpBtnX[k][0], kHelpBtnY0, kHelpBtnX[k][1], kHelpBtnY1, 2, true);
		cv.gcenter(latin1(labels[k]), kHelpBtnX[k][0], kHelpBtnX[k][1], (kHelpBtnY0 + kHelpBtnY1 - Canvas::textH(2)) / 2, 2, kGold);
	}
	upload(helpTex, cv.px, kHelpW, kHelpH, "aide");
	helpDirty = false;
}

// La fenêtre de modification : le profil (flèches pour en changer), chaque bouton et ce qu'il fait
// (un clic : la fonction suivante ; sur la flèche de gauche : la précédente), puis Enregistrer,
// Nouveau profil, Supprimer, Retour. « Classique » ne s'enregistre ni ne se supprime.
void Ui::Impl::renderEditor() {
	const int L = language;
	Canvas cv{kHelpW, kHelpH, std::vector<uint8_t>((size_t)kHelpW * kHelpH * 4)};
	cv.window();
	cv.gcenter(latin1(tr(L, "Customize the buttons", "Modifier les boutons", "Tasten anpassen")), 0, kHelpW, 12, 2, kWhite);
	cv.rect(10, 36, kHelpW - 10, 37, kDark);
	cv.rect(10, 37, kHelpW - 10, 38, kLight);
	const int th = Canvas::textH(2);
	// Le profil
	cv.gtext(latin1(tr(L, "Profile", "Profil", "Profil")), 22, (kEditProfY0 + kEditProfY1 - th) / 2, 2, kGold);
	for (int k = 0; k < 2; k++) {
		cv.bevel(kEditArrowX[k][0], kEditProfY0, kEditArrowX[k][1], kEditProfY1, 2, true);
		cv.gcenter(k ? ">" : "<", kEditArrowX[k][0], kEditArrowX[k][1], (kEditProfY0 + kEditProfY1 - th) / 2, 2, kGold);
	}
	cv.bevel(kEditArrowX[0][1] + 6, kEditProfY0, kEditArrowX[1][0] - 6, kEditProfY1, 2, false);
	const std::string pname = profileLabel(L, profiles[activeProfile].name) + (draftChanged() ? " *" : "");
	cv.gcenter(pname, kEditArrowX[0][1] + 6, kEditArrowX[1][0] - 6, (kEditProfY0 + kEditProfY1 - th) / 2, Canvas::fit(pname, kEditArrowX[1][0] - kEditArrowX[0][1] - 24, 2), kBlue);
	// Les boutons
	for (int sl = 0; sl < kSlotCount; sl++) {
		const int y0 = kEditRowY0 + sl * kEditRowH, by0 = y0 + 3, by1 = y0 + kEditRowH - 3, ty = (by0 + by1 - th) / 2;
		const std::string n = latin1(slotName(L, sl)), v = latin1(fnName(L, draft[sl]));
		cv.gtext(n, 22, ty, Canvas::fit(n, kEditValX0 - 34, 2), kGold);
		cv.bevel(kEditValX0, by0, kEditValX1, by1, 2, true);
		cv.gtext("<", kEditValX0 + 14, ty, 2, kLight);
		cv.gtext(">", kEditValX1 - 26, ty, 2, kLight);
		cv.gcenter(v, kEditValX0 + 40, kEditValX1 - 30, ty, Canvas::fit(v, kEditValX1 - kEditValX0 - 76, 2), kPale);
	}
	// Le nom du nouveau profil, tapé au clavier
	const int ny = kEditRowY0 + kSlotCount * kEditRowH + 4;
	if (naming) {
		const std::string t = latin1(tr(L, "Name: ", "Nom : ", "Name: ")) + nameText + "_";
		cv.gtext(t, 22, ny, 2, kWhite);
	} else if (draftChanged()) {
		cv.gtext(latin1(tr(L, "* not saved: the buttons already work this way.", "* pas enregistré : les boutons marchent déjà ainsi.", "* nicht gespeichert: die Tasten gehen schon so.")), 22, ny, 1, kPale);
	}
	// Les boutons du bas
	const char *labels[4] = {tr(L, "Save", "Enregistrer", "Speichern"), tr(L, "Save as new", "Nouveau profil", "Neues Profil"),
	                         tr(L, "Delete", "Supprimer", "Löschen"), tr(L, "Back", "Retour", "Zurück")};
	for (int k = 0; k < 4; k++) {
		const bool off = (k == 0 && (activeProfile == 0 || !draftChanged())) || (k == 2 && activeProfile == 0);
		cv.bevel(kEditBtnX[k][0], kEditBtnY0, kEditBtnX[k][1], kEditBtnY1, 2, true);
		const std::string l = latin1(labels[k]);
		cv.gcenter(l, kEditBtnX[k][0], kEditBtnX[k][1], (kEditBtnY0 + kEditBtnY1 - th) / 2, Canvas::fit(l, kEditBtnX[k][1] - kEditBtnX[k][0] - 12, 2), off ? kDark : kGold);
	}
	const char *hint = naming ? tr(L, "Type the name on the keyboard: Enter saves, Esc cancels.", "Tape le nom au clavier : Entrée enregistre, Échap annule.", "Tippe den Namen: Eingabe speichert, Esc bricht ab.")
	                          : tr(L, "Click a button's action to change it. Classic stays as it is.", "Clique sur l'action d'un bouton pour la changer. Classique ne change pas.", "Klicke auf eine Aktion, um sie zu ändern. Klassisch bleibt, wie es ist.");
	cv.gcenter(latin1(hint), 0, kHelpW, kEditBtnY1 + 14, 1, kPale);
	upload(editTex, cv.px, kHelpW, kHelpH, "boutons");
	editDirty = false;
}

// Un engrenage d'acier, large et trapu comme une icône de réglages (26 x 26, deux pixels du casque
// par point) : six grosses dents, un moyeu percé (le bouton se voit au travers), un liseré clair en haut
// à gauche et sombre en bas à droite. '.' vide, 'G' acier, 'H' reflet, 'S' ombre.
const int kGearGrid = 26;
static bool gearSolid(int x, int y) {
	if (x < 0 || y < 0 || x >= kGearGrid || y >= kGearGrid)
		return false;
	const float C = kGearGrid * 0.5f, R0 = 8.84f, R1 = 12.31f, hole = 3.29f, duty = 0.44f, ramp = 0.07f;
	int cov = 0;
	for (int sy = 0; sy < 4; sy++)
		for (int sx = 0; sx < 4; sx++) {
			const float cx = (float)x + ((float)sx + 0.5f) / 4.0f - C, cy = (float)y + ((float)sy + 0.5f) / 4.0f - C;
			const float r = sqrtf(cx * cx + cy * cy), a = atan2f(cy, cx) + 1.5707963f;
			float ph = a * 6.0f / 6.2831853f;
			ph -= floorf(ph);
			const float d = fabsf(ph - 0.5f);
			// (des dents en trapèze : le flanc en pente douce)
			const float R = d < duty * 0.5f ? R1 : d > duty * 0.5f + ramp ? R0 : R0 + (R1 - R0) * (duty * 0.5f + ramp - d) / ramp;
			if (r >= hole && r <= R)
				cov++;
		}
	return cov >= 8;
}
static char gearCell(int x, int y) {
	if (!gearSolid(x, y))
		return '.';
	if (!gearSolid(x - 1, y) || !gearSolid(x, y - 1))
		return 'H';
	if (!gearSolid(x + 1, y) || !gearSolid(x, y + 1))
		return 'S';
	return 'G';
}
static Rgb gearColor(char c) { return c == 'H' ? Rgb{222, 224, 228} : c == 'S' ? Rgb{88, 90, 98} : Rgb{160, 163, 170}; }

// Une disquette, comme le bouton des options du jeu : un bouton de terre cuite, la disquette bleu
// nuit à étiquette lavande, ombre à gauche et dessous.
static const char *const kFloppy[16] = {
	"................",
	".BBBBBBBBBBBBB..",
	".BLLLLLLLLLLLBB.",
	".BLWWWWWWWWWLBBB",
	".BLLLLLLLLLLLBBB",
	".BLWWWWWWWWWLBBB",
	".BLLLLLLLLLLLBBB",
	".BBBBBBBBBBBBBBB",
	".BBBBBBBBBBBBBBB",
	".BBBSSSSSSSSBBBB",
	".BBBSSSSDDSSBBBB",
	".BBBSSSSDDSSBBBB",
	".BBBSSSSDDSSBBBB",
	".BBBSSSSSSSSBBBB",
	".BBBBBBBBBBBBBBB",
	"................",
};

void Ui::Impl::renderGear() {
	// Deux boutons de terre cuite, sans cadre : l'engrenage (le menu du jeu) et la disquette (une
	// sauvegarde rapide).
	const int N = kGearSize, S = 3, ox = (N - 16 * S) / 2 + 1, oy = (N - 16 * S) / 2;
	for (int which = 0; which < 2; which++) {
		Canvas cv{N, N, std::vector<uint8_t>((size_t)N * N * 4)};
		if (btnBg.size() == (size_t)20 * 20 * 3) {
			// (1.2) Le fond du bouton ZZZ du jeu, ses pixels agrandis : la même texture que lui.
			for (int y = 0; y < N; y++)
				for (int x = 0; x < N; x++) {
					const uint8_t *c = &btnBg[((size_t)(y * 20 / N) * 20 + (size_t)(x * 20 / N)) * 3];
					uint8_t *q = &cv.px[((size_t)y * N + x) * 4];
					q[0] = c[0];
					q[1] = c[1];
					q[2] = c[2];
					q[3] = 255;
				}
		} else {
			cv.bevel(0, 0, N, N, 3, true);
		}
		const int n = which == 0 ? kGearGrid : 16, sc = which == 0 ? 2 : S, gx = which == 0 ? (N - n * sc) / 2 + 1 : ox, gy = which == 0 ? (N - n * sc) / 2 : oy;
		for (int pass = 0; pass < 2; pass++)
			for (int y = 0; y < n; y++)
				for (int x = 0; x < n; x++) {
					const char c = which == 0 ? gearCell(x, y) : kFloppy[y][x];
					if (c == '.' || (which == 0 && !pass && c == 'D'))
						continue;
					Rgb col = kDark; // ombre
					if (pass && which == 0)
						col = gearColor(c);
					else if (pass)
						col = c == 'L' ? Rgb{184, 176, 216} : c == 'W' ? Rgb{150, 142, 190} : c == 'S' ? Rgb{168, 168, 184} : c == 'D' ? Rgb{48, 48, 64} : Rgb{56, 60, 104};
					const int px = gx + x * sc - (pass ? 0 : 2), py = gy + y * sc + (pass ? 0 : 2);
					cv.rect(px, py, px + sc, py + sc, col);
				}
		upload(which == 0 ? gearTex : floppyTex, cv.px, N, N, which == 0 ? "engrenage" : "disquette");
		{ // (1.1 : la disquette aussi, grisée pendant le menu du jeu)
			// (inactif : tramé d'un damier noir, comme le jeu le fait de son bouton ZZZ quand on ne peut
			// pas se reposer — un point sur deux, à la taille des points du bouton du jeu)
			std::vector<uint8_t> off = cv.px;
			const int cell = 3;
			for (int y = 0; y < N; y++)
				for (int x = 0; x < N; x++)
					if (((x / cell) + (y / cell)) & 1) {
						uint8_t *q = &off[((size_t)y * N + x) * 4];
						q[0] = q[1] = q[2] = 0;
					}
			upload(which == 0 ? gearOffTex : floppyOffTex, off, N, N, which == 0 ? "engrenage inactif" : "disquette inactive");
		}
	}
}

void Ui::Impl::renderMenu() {
	// Comme le menu des options du jeu : le nom du réglage à gauche, sa valeur sur un bouton à droite ;
	// dessous, deux grands boutons.
	const int kMenuH = menuH(), kMenuRows = menuRows();
	Canvas cv{kMenuW, kMenuH, std::vector<uint8_t>((size_t)kMenuW * kMenuH * 4)};
	cv.window();
	static const char *const modes[3][3] = {{"Immersive", "Classic", "Mixed reality"}, {"Immersif", "Classique", "Réalité mixte"}, {"Immersiv", "Klassisch", "Mixed Reality"}};
	static const char *const views[3][3] = {{"Big screen", "Windows", "486 PC"}, {"Grand écran", "Fenêtres", "PC 486"}, {"Großbild", "Fenster", "486er-PC"}};
	const int L = language, lg = L == kLangFrench ? 1 : L == kLangGerman ? 2 : 0, mode = dungeonMode ? 0 : vrMode, view = classicView < 0 || classicView > 2 ? 0 : classicView;
	static const char *const huds[3][3] = {{"Grouped", "Classic", "Windows"}, {"Regroupée", "Classique", "Fenêtres"}, {"Gruppiert", "Klassisch", "Fenster"}};
	// Mode immersif : à la place de la vue, l'interface (les fenêtres ou la barre du bas du jeu).
	const char *names[2] = {tr(L, "VR mode", "Mode VR", "VR-Modus"), dungeonMode ? tr(L, "Interface", "Interface", "Oberfläche") : tr(L, "View (L3)", "Vue (L3)", "Ansicht (L3)")};
	const char *values[2] = {modes[lg][mode < 0 || mode > 2 ? 1 : mode], dungeonMode ? huds[lg][hudMode < 0 || hudMode > 2 ? 0 : hudMode] : views[lg][view]};
	const int split = 196, th = Canvas::textH(2);
	auto setting = [&](const std::string &n, const std::string &v, int ty, int by0, int by1) {
		cv.gtext(n, split - 10 - Canvas::textW(n, Canvas::fit(n, split - 24, 2)), ty, Canvas::fit(n, split - 24, 2), kGold);
		cv.bevel(split, by0, kMenuW - 12, by1, 2, true);
		cv.gcenter(v, split, kMenuW - 12, ty, Canvas::fit(v, kMenuW - 24 - split, 2), kGold);
	};
	if (menuPage == 1) {
		// Le confort : le nom du réglage à gauche, sa valeur à droite (un clic : la suivante) ; la
		// luminosité : moins à gauche du bouton, plus à droite.
		cv.gcenter(latin1(tr(L, "Comfort", "Confort", "Komfort")), 0, kMenuW, (kMenuRowH - th) / 2 + 2, 2, kWhite);
		static const char *const vigs[3][3] = {{"None", "Light", "Strong"}, {"Aucune", "Légère", "Forte"}, {"Keine", "Leicht", "Stark"}};
		static const char *const steps[3][3] = {{"Glide", "Fade", "Instant"}, {"Glissés", "Fondu", "Instantanés"}, {"Gleiten", "Blende", "Sofort"}};
		static const char *const haps[3][4] = {{"Off", "Weak", "Normal", "Strong"}, {"Coupées", "Faibles", "Normales", "Fortes"}, {"Aus", "Schwach", "Normal", "Stark"}};
		static const char *const yesNo[3][2] = {{"No", "Yes"}, {"Non", "Oui"}, {"Nein", "Ja"}};
		const UiComfort &c = comfort;
		for (int r = 1; r < kMenuRows; r++) {
			const int i = menuItem(r), y0 = r * kMenuRowH, by0 = y0 + 5, by1 = y0 + kMenuRowH - 5, ty = (by0 + by1 - th) / 2;
			if (i == 21)
				setting(latin1(tr(L, "Vignette", "Vignette", "Vignette")), latin1(vigs[lg][c.vignette < 0 || c.vignette > 2 ? 0 : c.vignette]), ty, by0, by1);
			else if (i == 22)
				setting(latin1(tr(L, "Steps", "Pas", "Schritte")), latin1(steps[lg][c.step < 0 || c.step > 2 ? 0 : c.step]), ty, by0, by1);
			else if (i == 23)
				setting(latin1(tr(L, "Vibrations", "Vibrations", "Vibration")), latin1(haps[lg][c.haptics < 0 || c.haptics > 3 ? 2 : c.haptics]), ty, by0, by1);
			else if (i == 24) {
				char v[24];
				if (c.brightness <= 0)
					snprintf(v, sizeof v, "<   %s   >", tr(L, "Normal", "Normale", "Normal"));
				else
					snprintf(v, sizeof v, "<   +%d   >", c.brightness);
				setting(latin1(tr(L, "Brightness", "Luminosité", "Helligkeit")), latin1(v), ty, by0, by1);
			} else if (i == 26)
				setting(latin1(tr(L, "Pause when removed", "Pause casque retiré", "Pause abgenommen")), latin1(yesNo[lg][c.presencePause ? 1 : 0]), ty, by0, by1);
			else if (i == 27)
				setting(latin1(tr(L, "3D sound", "Son 3D", "3D-Klang")), latin1(yesNo[lg][c.spatialAudio ? 1 : 0]), ty, by0, by1);
			else if (i == 28) {
				static const char *const hands[3][2] = {{"Right-handed", "Left-handed"}, {"Droitier", "Gaucher"}, {"Rechtshänder", "Linkshänder"}};
				setting(latin1(tr(L, "Hand", "Main", "Hand")), latin1(hands[lg][leftHanded ? 1 : 0]), ty, by0, by1);
			}
			else {
				const std::string l = latin1(i == 25 ? (calibratedShown ? tr(L, "Height calibrated", "Hauteur calibrée", "Höhe kalibriert") : tr(L, "Calibrate my height", "Calibrer ma hauteur", "Meine Höhe kalibrieren")) :
				                             i == 30 ? tr(L, "Wrist windows", "Fenêtres du poignet", "Handgelenk-Fenster") :
				                             tr(L, "Back", "Retour", "Zurück"));
				cv.bevel(12, by0, kMenuW - 12, by1, 2, true);
				cv.gcenter(l, 12, kMenuW - 12, ty, 2, i == 25 && calibratedShown ? kWhite : kGold);
			}
		}
	} else if (menuPage == 2) {
		// (1.5) Les fenêtres du poignet réglées à la main : moins à gauche du bouton, plus à droite.
		cv.gcenter(latin1(tr(L, "Wrist windows", "Fenêtres du poignet", "Handgelenk-Fenster")), 0, kMenuW, (kMenuRowH - th) / 2 + 2, 2, kWhite);
		for (int r = 1; r < kMenuRows; r++) {
			const int i = menuItem(r), y0 = r * kMenuRowH, by0 = y0 + 5, by1 = y0 + kMenuRowH - 5, ty = (by0 + by1 - th) / 2;
			if (i >= 31 && i <= 38) {
				const int k = i >= 35 ? 1 : 0, a = (i - 31) % 4;
				static const char *const axes[3][4] = {{"left-right", "up-down", "near-far", "turn"}, {"gauche-droite", "haut-bas", "avant-arrière", "rotation"}, {"links-rechts", "oben-unten", "vor-zurück", "Drehung"}};
				const std::string n = latin1((std::string(k ? tr(L, "Map", "Carte", "Karte") : tr(L, "Menus", "Menus", "Menüs")) + " : " + axes[lg][a]).c_str());
				const WristAdjust &w = wristAdj[k];
				char v[32];
				if (a == 0)
					snprintf(v, sizeof v, "<   %+d cm   >", (int)lroundf(w.x * 100.0f));
				else if (a == 1)
					snprintf(v, sizeof v, "<   %d cm   >", (int)lroundf((k ? wristMapLift : wristMenuLift) * 100.0f));
				else if (a == 2)
					snprintf(v, sizeof v, "<   %+d cm   >", (int)lroundf(w.z * 100.0f));
				else
					snprintf(v, sizeof v, "<   %+d°   >", (int)lroundf(w.yawDeg));
				setting(n, latin1(v), ty, by0, by1);
			} else {
				cv.bevel(12, by0, kMenuW - 12, by1, 2, true);
				cv.gcenter(latin1(tr(L, "Back", "Retour", "Zurück")), 12, kMenuW - 12, ty, 2, kGold);
			}
		}
	} else {
	cv.gcenter(latin1(tr(L, "VR controls", "Réglages VR", "VR-Optionen")), 0, kMenuW, (kMenuRowH - th) / 2 + 2, 2, kWhite);
	for (int r = 1; r < kMenuRows; r++) {
		const int i = menuItem(r), y0 = r * kMenuRowH, by0 = y0 + 5, by1 = y0 + kMenuRowH - 5, ty = (by0 + by1 - th) / 2;
		if (i == 10) {
			// (0.94 : la minicarte flottante, ou au-dessus d'un poignet)
			// (0.96 : le poignet de l'engrenage, selon la main)
			static const char *const maps[3][3] = {{"Floating", "Wrist", "Classic"}, {"Flottante", "Poignet", "Classique"}, {"Schwebend", "Handgelenk", "Klassisch"}};
			const std::string n = latin1(tr(L, "Map", "Carte", "Karte")), v = latin1(maps[lg][mapClassic ? 2 : mapWrist ? 1 : 0]);
			cv.gtext(n, split - 10 - Canvas::textW(n, Canvas::fit(n, split - 24, 2)), ty, Canvas::fit(n, split - 24, 2), kGold);
			cv.bevel(split, by0, kMenuW - 12, by1, 2, true);
			cv.gcenter(v, split, kMenuW - 12, ty, Canvas::fit(v, kMenuW - 24 - split, 2), kGold);
		} else if (i <= 4) {
			static const char *const cines[3][4] = {{"Medium", "Large", "Small", "Off"}, {"Moyen", "Grand", "Petit", "Sans"}, {"Mittel", "Groß", "Klein", "Aus"}};
			static const char *const intros[3][2] = {{"Scenery", "Dark"}, {"Décor", "Noir"}, {"Kulisse", "Dunkel"}};
			const std::string n = latin1(i <= 2 ? names[i - 1] : i == 3 ? tr(L, "Cinema", "Cinéma", "Kino") : tr(L, "Intro, menus", "Intro, menus", "Intro, Menüs"));
			const std::string v = latin1(i <= 2 ? values[i - 1] : i == 3 ? cines[lg][cinemaSize < 0 || cinemaSize > 3 ? 0 : cinemaSize] : intros[lg][cinemaIntro ? 1 : 0]);
			cv.gtext(n, split - 10 - Canvas::textW(n, Canvas::fit(n, split - 24, 2)), ty, Canvas::fit(n, split - 24, 2), kGold);
			cv.bevel(split, by0, kMenuW - 12, by1, 2, true);
			cv.gcenter(v, split, kMenuW - 12, ty, Canvas::fit(v, kMenuW - 24 - split, 2), kGold);
		} else {
			const std::string l = latin1(i == 5 ? tr(L, "Controller mapping", "Manettes et boutons", "Steuerung und Tasten") : i == 6 ? creditsTitle(L) :
			                             i == 11 ? tr(L, "Comfort", "Confort", "Komfort") :
			                             i == 8 ? "Liste de contrôle" : i == 9 ? "Signaler un bug" : tr(L, "Close", "Fermer", "Schließen"));
			cv.bevel(12, by0, kMenuW - 12, by1, 2, true);
			cv.gcenter(l, 12, kMenuW - 12, ty, 2, kGold);
		}
	}
	}
	// Les remerciements
	{
		cv.rect(12, kMenuH - kMenuFootH + 2, kMenuW - 12, kMenuH - kMenuFootH + 3, kDark);
		cv.rect(12, kMenuH - kMenuFootH + 3, kMenuW - 12, kMenuH - kMenuFootH + 4, kLight);
		const std::string t = latin1(tr(L, "Runs on ScummVM - thanks to its team", "Fonctionne avec ScummVM - merci à son équipe", "Läuft mit ScummVM - danke an sein Team"));
		cv.gcenter(t, 0, kMenuW, kMenuH - kMenuFootH + 9, 1, kPale);
		const std::string u = latin1(tr(L, "Unofficial fan project, not affiliated with EA, Westwood or Virgin", "Projet de fan non officiel, non affilié à EA, Westwood ou Virgin", "Inoffizielles Fanprojekt, nicht mit EA, Westwood oder Virgin verbunden"));
		cv.gcenter(u, 0, kMenuW, kMenuH - kMenuFootH + 22, 1, kPale);
	}
	upload(menuTex, cv.px, kMenuW, kMenuH, "menu");
	menuDirty = false;
}

// Invitation du premier lancement : un engrenage et deux lignes.
// Le rappel de la vue classique : L3 passe du grand écran aux fenêtres et au PC 486.
const int kNoticeW = 480, kNoticeH = 200, kCreditsH = 350; // (crédits et prérequis : plus haut)
// Mode développeur : la liste de contrôle (4 points par page) et le rapport, plus hauts.
const int kDevH = 540, kDevPerPage = 4, kDevRowH = 96, kDevTop = 44, kDevFootY = kDevH - 54;

int Ui::Impl::noticeH() const { return noticeKind == 1 ? kCreditsH : noticeKind >= 2 ? kDevH : kNoticeH; }

void Ui::Impl::renderDev(Canvas &cv) {
	const int W = kNoticeW, th = Canvas::textH(2);
	auto button = [&](int x0, int x1, const std::string &l) {
		cv.bevel(x0, kDevFootY, x1, kDevFootY + 40, 2, true);
		cv.gcenter(l, x0, x1, kDevFootY + (40 - th) / 2, Canvas::fit(l, x1 - x0 - 8, 2), kGold);
	};
	const int n = (int)devItems.size();
	if (noticeKind == 2) {
		int left = 0;
		for (const DevItem &it : devItems)
			left += it.checked ? 0 : 1;
		const std::string title = latin1("Liste de contrôle : ") + std::to_string(left) + latin1(left > 1 ? " à vérifier" : " à vérifier");
		cv.gcenter(title, 0, W, 12, Canvas::fit(title, W - 24, 2), kWhite);
		const int pages = n > 0 ? (n + kDevPerPage - 1) / kDevPerPage : 1;
		devPage = devPage < 0 ? 0 : devPage >= pages ? pages - 1 : devPage;
		for (int r = 0; r < kDevPerPage; r++) {
			const int i = devPage * kDevPerPage + r;
			if (i >= n)
				break;
			const DevItem &it = devItems[(size_t)i];
			const int y = kDevTop + r * kDevRowH;
			cv.rect(12, y - 2, W - 12, y - 1, kDark);
			cv.bevel(16, y + 6, 46, y + 36, 2, !it.checked, it.checked ? kDark : kFace);
			if (it.checked)
				cv.gcenter("X", 16, 46, y + 6 + (30 - th) / 2, 2, kGold);
			const std::string head = latin1(it.point.c_str());
			cv.gtext(head, 56, y + 4, Canvas::fit(head, W - 70, 2), it.checked ? kPale : kGold);
			int ly = y + 4 + th + 2;
			int lines = 0;
			for (const std::string &l : Canvas::wrap(latin1(it.expect.c_str()), W - 70, 2)) {
				if (++lines > 3)
					break;
				cv.gtext(l, 56, ly, 2, kPale);
				ly += th;
			}
		}
		button(12, 92, "<");
		cv.gcenter(std::to_string(devPage + 1) + " / " + std::to_string(pages), 96, 226, kDevFootY + (40 - th) / 2, 2, kWhite);
		button(230, 310, ">");
		button(318, W - 12, latin1("Fermer"));
		return;
	}
	// Le rapport
	cv.gcenter(latin1("Signaler un bug"), 0, W, 12, 2, kWhite);
	cv.gtext(latin1("Point concerné :"), 16, 48, 2, kPale);
	cv.bevel(12, 72, 60, 112, 2, true);
	cv.gcenter("<", 12, 60, 72 + (40 - th) / 2, 2, kGold);
	cv.bevel(420, 72, W - 12, 112, 2, true);
	cv.gcenter(">", 420, W - 12, 72 + (40 - th) / 2, 2, kGold);
	cv.bevel(66, 72, 414, 112, 2, false, kDark);
	const std::string item = devItem >= 0 && devItem < n ? latin1(devItems[(size_t)devItem].point.c_str()) : latin1("Autre (aucun point de la liste)");
	cv.gcenter(item, 70, 410, 72 + (40 - Canvas::textH(Canvas::fit(item, 332, 2))) / 2, Canvas::fit(item, 332, 2), kGold);
	// Le nom du rapport (le nom du fichier) et la note : un clic choisit où écrit le clavier.
	cv.gtext(latin1("Nom du rapport :"), 16, 120, 2, devFocus == 1 ? kGold : kPale);
	cv.bevel(12, 142, W - 12, 180, 2, false, kDark);
	{
		const std::string nm = latin1((devName + (devFocus == 1 ? "_" : "")).c_str());
		cv.gtext(nm, 22, 150, Canvas::fit(nm, W - 44, 2), kWhite);
	}
	cv.gtext(latin1("Note :"), 16, 188, 2, devFocus == 0 ? kGold : kPale);
	cv.bevel(12, 210, W - 12, 420, 2, false, kDark);
	int ly = 218;
	const std::vector<std::string> lines = Canvas::wrap(latin1((devNote + (devFocus == 0 ? "_" : "")).c_str()), W - 44, 2);
	const size_t first = lines.size() > 9 ? lines.size() - 9 : 0; // (les dernières lignes)
	for (size_t i = first; i < lines.size(); i++) {
		cv.gtext(lines[i], 22, ly, 2, kWhite);
		ly += th;
	}
	if (!devStatus.empty())
		cv.gcenter(latin1(devStatus.c_str()), 0, W, 432, Canvas::fit(latin1(devStatus.c_str()), W - 24, 2), kBlue);
	button(12, 300, latin1("Enregistrer le rapport"));
	button(318, W - 12, latin1("Fermer"));
}

void Ui::Impl::devClick(float x, float y, UiFrameOutput &out) {
	const int n = (int)devItems.size();
	const bool foot = y >= kDevFootY && y <= kDevFootY + 40;
	if (noticeKind == 2) {
		const int pages = n > 0 ? (n + kDevPerPage - 1) / kDevPerPage : 1;
		if (foot) {
			if (x < 92)
				devPage = devPage > 0 ? devPage - 1 : pages - 1;
			else if (x >= 230 && x < 310)
				devPage = devPage + 1 < pages ? devPage + 1 : 0;
			else if (x >= 318)
				noticeOpen = false;
			noticeDirty = true;
			return;
		}
		const int r = (int)((y - kDevTop) / kDevRowH);
		const int i = devPage * kDevPerPage + r;
		if (y >= kDevTop && r >= 0 && r < kDevPerPage && i < n)
			out.devToggle = i; // (l'application coche, enregistre, et renvoie la liste)
		return;
	}
	if (y >= 142 && y <= 180) {
		devFocus = 1;
		noticeDirty = true;
		return;
	}
	if (y >= 210 && y <= 420) {
		devFocus = 0;
		noticeDirty = true;
		return;
	}
	if (y >= 72 && y <= 112) {
		if (x < 60)
			devItem = devItem <= -1 ? n - 1 : devItem - 1;
		else if (x >= 420)
			devItem = devItem + 1 >= n ? -1 : devItem + 1;
		noticeDirty = true;
		return;
	}
	if (foot) {
		if (x < 300)
			out.devSubmit = true;
		else if (x >= 318)
			noticeOpen = false;
		noticeDirty = true;
	}
}

void Ui::Impl::renderNotice() {
	const int nh = noticeH();
	Canvas cv{kNoticeW, nh, std::vector<uint8_t>((size_t)kNoticeW * nh * 4)};
	cv.window();
	if (noticeKind == 2 || noticeKind == 3) {
		renderDev(cv);
		upload(noticeTex, cv.px, kNoticeW, nh, "dev");
		noticeDirty = false;
		return;
	}
	if (noticeKind == 1) {
		// Crédits et prérequis
		cv.gcenter(latin1(creditsTitle(language)), 0, kNoticeW, 14, 2, kWhite);
		cv.rect(12, 34, kNoticeW - 12, 35, kDark);
		cv.rect(12, 35, kNoticeW - 12, 36, kLight);
		int y = 50;
		for (const std::string &l : Canvas::wrap(latin1(creditsText(language)), kNoticeW - 40, 2)) {
			cv.gcenter(l, 0, kNoticeW, y, 2, kGold);
			y += 20;
		}
		y += 8;
		cv.gcenter(latin1(legalTitle(language)), 0, kNoticeW, y, 2, kWhite);
		y += 22;
		for (const std::string &l : Canvas::wrap(latin1(requirementsText(language)), kNoticeW - 40, 2)) {
			cv.gcenter(l, 0, kNoticeW, y, 2, kPale);
			y += 20;
		}
		cv.bevel(kNoticeW / 2 - 50, nh - 42, kNoticeW / 2 + 50, nh - 12, 2, true);
		cv.gcenter("OK", kNoticeW / 2 - 50, kNoticeW / 2 + 50, nh - 36, 2, kGold);
		upload(noticeTex, cv.px, kNoticeW, nh, "credits");
		noticeDirty = false;
		return;
	}
	cv.gcenter(latin1(tr(language, "Change the view", "Changer de vue", "Ansicht wechseln")), 0, kNoticeW, 14, 2, kWhite);
	cv.rect(12, 34, kNoticeW - 12, 35, kDark);
	cv.rect(12, 35, kNoticeW - 12, 36, kLight);
	int y = 48;
	for (const std::string &l : Canvas::wrap(latin1(tr(language, "Click the left stick (L3) to go from the big screen to the windows, then to the 486 PC.",
	                                                   "Clique sur le joystick gauche (L3) pour passer du grand écran aux fenêtres, puis au PC 486.",
	                                                   "Klicke auf den linken Stick (L3), um vom Großbild zu den Fenstern und dann zum 486er-PC zu wechseln.")),
	                                         kNoticeW - 40, 2)) {
		cv.gcenter(l, 0, kNoticeW, y, 2, kGold);
		y += 20;
	}
	cv.gcenter(latin1(tr(language, "Also in the game menu, VR controls.", "Aussi dans le menu du jeu, Réglages VR.", "Auch im Spielmenü, VR-Optionen.")), 0, kNoticeW, y + 6, 2, kPale);
	cv.bevel(kNoticeW / 2 - 50, nh - 42, kNoticeW / 2 + 50, nh - 12, 2, true);
	cv.gcenter("OK", kNoticeW / 2 - 50, kNoticeW / 2 + 50, nh - 36, 2, kGold);
	upload(noticeTex, cv.px, kNoticeW, nh, "rappel");
	noticeDirty = false;
}

void Ui::Impl::renderHint() {
	Canvas cv{kHintW, kHintH, std::vector<uint8_t>((size_t)kHintW * kHintH * 4)};
	cv.window();
	// L'engrenage du poignet, à gauche
	for (int pass = 0; pass < 2; pass++)
		for (int y = 0; y < kGearGrid; y++)
			for (int x = 0; x < kGearGrid; x++) {
				const char c = gearCell(x, y);
				if (c == '.' || (!pass && c == 'D'))
					continue;
				const Rgb col = !pass ? kDark : gearColor(c);
				const int px = 12 + x * 2 - (pass ? 0 : 2), py = (kHintH - 2 * kGearGrid) / 2 + y * 2 + (pass ? 0 : 2);
				cv.rect(px, py, px + 2, py + 2, col);
			}
	const std::string l1 = latin1(leftHanded ? tr(language, "Look at your right wrist:", "Regarde ton poignet droit :", "Schau auf dein rechtes Handgelenk:") : tr(language, "Look at your left wrist:", "Regarde ton poignet gauche :", "Schau auf dein linkes Handgelenk:"));
	const std::string l2 = latin1(tr(language, "the gear opens the game menu.", "l'engrenage ouvre le menu du jeu.", "das Zahnrad öffnet das Spielmenü."));
	cv.gtext(l1, 80, 18, Canvas::fit(l1, kHintW - 92, 2), kWhite);
	cv.gtext(l2, 80, 46, Canvas::fit(l2, kHintW - 92, 2), kGold);
	upload(hintTex, cv.px, kHintW, kHintH, "invitation");
	hintDirty = false;
}

Ui::Ui() : d(new Impl()) {
	d->buildKeys();
	Impl::Profile classic;
	memcpy(classic.fn, kClassicMap, kSlotCount);
	d->profiles.push_back(classic);
	d->selectProfileIndex(0);
}

const uint8_t *Ui::buttonMap() const {
	return d->draft;
}

void Ui::addProfile(const std::string &name, const uint8_t *fns) {
	if (name.empty())
		return;
	Impl::Profile p;
	p.name = name.substr(0, 18);
	for (int i = 0; i < kSlotCount; i++)
		p.fn[i] = fns[i] < kFnCount ? fns[i] : (uint8_t)kFnNone;
	for (size_t i = 1; i < d->profiles.size(); i++)
		if (d->profiles[i].name == p.name) {
			d->profiles[i] = p;
			return;
		}
	d->profiles.push_back(p);
}

void Ui::selectProfile(const std::string &name) {
	for (size_t i = 0; i < d->profiles.size(); i++)
		if (d->profiles[i].name == name) {
			d->selectProfileIndex((int)i);
			return;
		}
	d->selectProfileIndex(0);
}

std::string Ui::profilesText() const {
	std::string out;
	char buf[128];
	for (size_t i = 1; i < d->profiles.size(); i++) {
		const Impl::Profile &p = d->profiles[i];
		snprintf(buf, sizeof(buf), "profil %d %d %d %d %d %d %d %s\n", p.fn[0], p.fn[1], p.fn[2], p.fn[3], p.fn[4], p.fn[5], p.fn[6], p.name.c_str());
		out += buf;
	}
	out += "profilactif " + d->profiles[d->activeProfile].name + "\n";
	return out;
}

Ui::~Ui() {
	delete d;
}

const char *Ui::panelKey(int id) {
	static const char *names[kUiPanelCount] = {"groupe3", "inventaire", "sorts2", "atlas", "colonne", "clavier", "aide"};
	return id >= 0 && id < kUiPanelCount ? names[id] : "";
}

void Ui::initGl(bool srgb) {
	d->srgb = srgb;
	d->kbDirty = true;
}

void Ui::setLanguage(int language) {
	if (language != d->language) {
		d->language = language;
		d->kbDirty = true;
		d->helpDirty = true;
		d->editDirty = true;
		d->menuDirty = true;
		d->hintDirty = true;
		d->chooserDirty = true;
		d->noticeDirty = true;
	}
}

void Ui::setVrState(int mode, int view) {
	if (mode != d->vrMode || view != d->classicView) {
		d->vrMode = mode;
		d->classicView = view;
		d->menuDirty = true;
	}
}

void Ui::openDevPanel(int kind) {
	d->noticeKind = kind == 3 ? 3 : 2;
	d->noticeDirty = true;
	d->noticeOpen = true;
	d->noticeAhead = true;
}

void Ui::openViewNotice() {
	if (d->noticeKind != 0)
		d->noticeDirty = true;
	d->noticeKind = 0;
	d->noticeOpen = true;
	d->noticeAhead = true;
}

void Ui::setOptions(bool fireOn, bool detached) {
	if (fireOn != d->fireOn || detached != d->detached)
		d->kbDirty = true;
	if (detached != d->detached)
		d->menuDirty = true;
	d->fireOn = fireOn;
	d->detached = detached;
}

void Ui::openMenu() {
	d->menuOpen = true;
	d->menuPage = 0;
	d->menuAhead = true;
	d->menuDirty = true;
}

bool Ui::settingsOpen() const { return d->menuOpen || d->noticeOpen; } // (et leurs fenêtres : liste, rapport, crédits)

bool Ui::spellsCollapsed() const {
	return d->spellsCollapsed;
}

void Ui::setSpellsCollapsed(bool collapsed) {
	collapsed = false; // (le livre de sorts ne se replie plus)
	if (collapsed != d->spellsCollapsed) {
		d->spellsCollapsed = collapsed;
		d->comp[kCompSpells].key = -1;
	}
}

bool Ui::inventoryExpanded() const { return d->invExpanded; }
void Ui::setInventoryExpanded(bool expanded) {
	d->invExpanded = expanded;
	d->comp[kCompInv].key = -1;
}
bool Ui::atlasCollapsed() const {
	return d->atlasCollapsed;
}

void Ui::setAtlasCollapsed(bool collapsed) {
	if (collapsed != d->atlasCollapsed) {
		d->atlasCollapsed = collapsed;
		d->atlasKey = -1;
	}
}

void Ui::setComfort(const UiComfort &c) {
	UiComfort &o = d->comfort;
	if (c.vignette != o.vignette || c.step != o.step || c.haptics != o.haptics || c.brightness != o.brightness || c.presencePause != o.presencePause ||
	    c.spatialAudio != o.spatialAudio || c.spriteRelief != o.spriteRelief) {
		o = c;
		d->menuDirty = true;
	}
}

const UiComfort &Ui::comfort() const {
	return d->comfort;
}

void Ui::setMapClassic(bool on) {
	if (on != d->mapClassic) {
		d->mapClassic = on;
		d->menuDirty = true;
	}
}

float Ui::wristMapWidth() const { return d->wristMapHalfW * 2.0f; }
void Ui::setLeftHanded(bool on) {
	if (on != d->leftHanded) {
		d->leftHanded = on;
		d->menuDirty = d->helpDirty = d->hintDirty = true;
	}
}
float Ui::wristMenuLift() const { return d->wristMenuLift; }
void Ui::setWristMenuLift(float m) { d->wristMenuLift = clampf(m, kWristLiftMin, kWristLiftMax); }
float Ui::wristMapLift() const { return d->wristMapLift; }
void Ui::setWristMapLift(float m) { d->wristMapLift = clampf(m, kWristLiftMin, kWristLiftMax); }
WristAdjust Ui::wristAdjust(int k) const { return d->wristAdj[k ? 1 : 0]; }
void Ui::setWristAdjust(int k, const WristAdjust &a) {
	WristAdjust &o = d->wristAdj[k ? 1 : 0];
	o.x = clampf(a.x, -0.30f, 0.30f);
	o.z = clampf(a.z, -0.30f, 0.30f);
	o.yawDeg = clampf(a.yawDeg, -90.0f, 90.0f);
	d->menuDirty = true;
}
float Ui::wristMenuScale() const { return d->wristMenuScale; }
void Ui::setWristMenuScale(float s) { d->wristMenuScale = clampf(s, kWristMenuMinScale, kWristMenuMaxScale); }
void Ui::setWristMapWidth(float w) { d->wristMapHalfW = clampf(w * 0.5f, kWristMapMinHalfW, kWristMapMaxHalfW); }

void Ui::setMapWrist(int side) {
	if (side != d->mapWrist) {
		d->mapWrist = side;
		d->menuDirty = true;
	}
}

void Ui::setAtlasOption(bool on) {
	if (on != d->atlasOn) {
		d->atlasOn = on;
		d->menuDirty = true;
	}
}

void Ui::setDungeonOption(int mode) {
	if (mode != d->dungeonMode) {
		const int oldK = d->dungeonMode ? 1 : 0, newK = mode ? 1 : 0;
		bool restored = false;
		if (placed && oldK != newK) {
			for (int i = 0; i < kUiPanelCount; i++)
				d->modePlacement[oldK][i] = placement[i];
			d->modeSaved[oldK] = true;
			if (d->modeSaved[newK]) {
				for (int i = 0; i < kUiPanelCount; i++)
					placement[i] = d->modePlacement[newK][i];
				restored = true;
			}
		}
		d->dungeonMode = mode;
		d->menuDirty = true;
		if (d->hudMode != 0 && placed && !restored)
			d->partyReplace = true; // (la barre du bas et les fenêtres séparées n'existent qu'en mode immersif)
	}
}

void Ui::setInfo(const std::string &line1, const std::string &line2) {
	if (line1 != d->info[0] || line2 != d->info[1])
		d->kbDirty = true;
	d->info[0] = line1;
	d->info[1] = line2;
}

namespace {

// Une entrée d'une archive .PAK du jeu : une table (position sur 4 octets, nom terminé par un zéro)
// jusqu'à la première donnée.
bool readPakEntry(const std::string &path, const char *wanted, std::vector<uint8_t> &out) {
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	fseek(f, 0, SEEK_END);
	const long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	std::vector<uint8_t> head((size_t)(size < 65536 ? (size > 0 ? size : 0) : 65536));
	head.resize(fread(head.data(), 1, head.size(), f));
	bool found = false;
	size_t pos = 0;
	long first = -1;
	while (pos + 4 <= head.size()) {
		long off = (long)(head[pos] | head[pos + 1] << 8 | head[pos + 2] << 16 | (uint32_t)head[pos + 3] << 24);
		pos += 4;
		size_t end = pos;
		while (end < head.size() && head[end])
			end++;
		if (end >= head.size())
			break;
		std::string name((const char *)&head[pos], end - pos);
		pos = end + 1;
		if (name.empty() || off <= 0 || off > size)
			break;
		if (first < 0)
			first = off;
		if (!strcasecmp(name.c_str(), wanted)) {
			// La fin : la position de l'entrée suivante, ou la fin du fichier.
			long next = size;
			if (pos + 4 <= head.size()) {
				long n = (long)(head[pos] | head[pos + 1] << 8 | head[pos + 2] << 16 | (uint32_t)head[pos + 3] << 24);
				if (n > off && n <= size)
					next = n;
			}
			if (next - off > 0 && next - off < 65536) {
				out.resize((size_t)(next - off));
				fseek(f, off, SEEK_SET);
				found = fread(out.data(), 1, out.size(), f) == out.size();
			}
			break;
		}
		if ((long)pos >= first)
			break;
	}
	fclose(f);
	return found;
}

} // namespace

bool Ui::loadGameFont(const std::string &gameDir) {
	if (g_font.ok())
		return true;
	DIR *dir = opendir(gameDir.c_str());
	if (!dir)
		return false;
	std::vector<std::string> paks;
	while (dirent *e = readdir(dir)) {
		size_t n = strlen(e->d_name);
		if (n > 4 && !strcasecmp(e->d_name + n - 4, ".PAK"))
			paks.push_back(gameDir + "/" + e->d_name);
	}
	closedir(dir);
	// FONT9P.FNT (le menu du jeu), sinon sa variante FONT9PN.FNT.
	for (const char *name : {"FONT9P.FNT", "FONT9PN.FNT"})
		for (const std::string &p : paks) {
			std::vector<uint8_t> data;
			if (readPakEntry(p, name, data) && g_font.parse(std::move(data))) {
				d->kbDirty = d->helpDirty = d->menuDirty = d->hintDirty = d->chooserDirty = d->editDirty = true;
				d->comp[kCompSpells].key = -1;
				d->atlasKey = -1;
				return true;
			}
		}
	return false;
}

void Ui::placeParty(const UiFrameInput &in) {
	// Comme resetLayout : dans le plan de l'écran, autour de la vue du donjon.
	const float fullW = in.fullW > 0.05f ? in.fullW : 0.05f;
	const float viewH = kSplitViewHeight, viewW = viewH * 176.0f / 144.0f, viewY = kSplitViewLift;
	const float bottom = viewY - viewH * 0.5f;
	auto set = [&](int id, float x, float y, float scale) {
		Vec3 c = in.basePos + rotate(in.screenRot, Vec3{x, y, 0.0f} * fullW);
		Vec3 v = c - in.anchorPos;
		float dist = clampf(length(v), 0.20f, 6.0f);
		UiPlacement &pl = placement[id];
		pl.c = dist;
		pl.b = clampf(asinf(clampf(v.y / dist, -1.0f, 1.0f)), -1.35f, 1.35f);
		pl.a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw);
		pl.scale = clampf(scale * fullW, 0.0004f, 0.02f);
	};
	if (d->classicBar()) {
		// La barre du bas du jeu, centrée sous la vue.
		const float s = 0.0024f, hh = 79.0f * 1.2f * s * 0.5f;
		set(kPanelParty, 0.0f, bottom - 0.03f - hh, s);
	} else if (d->splitWins()) {
		// Des fenêtres séparées, comme avant le grand bloc : le livre de sorts à gauche de la vue, la
		// colonne de la boussole à sa droite (le haut au niveau du haut de la vue) ; sous la vue, les
		// personnages (la ligne de messages au-dessus) et, à leur droite, l'inventaire (ses onglets
		// au-dessus), le bas au même niveau.
		const float s = 0.0026f, hh = 57.0f * 1.2f * s * 0.5f, pw = 235.0f * s, iw = 176.0f * s, gap = 0.04f;
		const float frame = 0.092f * viewW, top = viewY + viewH * 0.5f, frameBelow = frame + 0.015f;
		const float py = bottom - frameBelow - hh, total = pw + gap + iw;
		set(kPanelParty, -total * 0.5f + pw * 0.5f, py, s);
		set(kPanelInventory, total * 0.5f - iw * 0.5f, py - hh + 22.0f * 1.2f * s * 0.5f, s);
		const float sSp = 0.0018f, spH = 244.0f * 1.2f * sSp;
		set(kPanelSpells, -(viewW * 0.5f + frame + 0.035f + 236.0f * sSp * 0.5f), top - spH * 0.5f, sSp);
		const float sCol = 0.0026f, colH = 122.0f * 1.2f * sCol;
		set(kPanelColumn, viewW * 0.5f + frame + 0.035f + 32.0f * sCol * 0.5f, top - colH * 0.5f, sCol);
	} else {
		// Un seul grand bloc sous la vue, comme le bas de l'écran du jeu : à gauche le livre de sorts,
		// au milieu les messages, les personnages et l'inventaire, à droite la colonne de la boussole
		// (posés autour des personnages à chaque image). Le bloc entier est centré.
		// (l'inventaire et ses onglets au-dessus : le haut des onglets un peu sous la vue)
		const float s = 0.0026f, hh = 57.0f * 1.2f * s * 0.5f, inv = 235.0f / 176.0f * s * 1.2f;
		const float stackH = 2.0f * hh + 22.0f * inv, left = 112.0f * stackH / (244.0f * 1.2f), right = 32.0f * stackH / (122.0f * 1.2f);
		const float frameBelow = 0.092f * viewW + 0.015f; // (le cadre doré déborde sous l'image)
		set(kPanelParty, (left - right) * 0.5f, bottom - frameBelow - 22.0f * inv - 2.0f * hh + hh, s);
	}
	// À côté des personnages : l'atlas.
	d->placeAtlas(placement);
}

void Ui::setHudClassic(bool classic) { setHudMode(classic ? 1 : 0); }

bool Ui::hudClassic() const { return d->hudMode == 1; }

void Ui::setHudMode(int mode) {
	mode = mode < 0 || mode > 2 ? 0 : mode;
	if (mode != d->hudMode) {
		d->hudMode = mode;
		d->menuDirty = true;
		d->comp[kCompParty].key = -1;
		d->comp[kCompSpells].key = -1;
		d->comp[kCompInv].key = -1;
		if (placed && d->dungeonMode)
			d->partyReplace = true;
	}
}

int Ui::hudMode() const { return d->hudMode; }

void Ui::setCinema(int size, bool intro) {
	size = size < 0 || size > 3 ? 0 : size;
	if (size != d->cinemaSize || intro != d->cinemaIntro) {
		d->cinemaSize = size;
		d->cinemaIntro = intro;
		d->menuDirty = true;
	}
}

void Ui::setInventoryGrouped(bool) {} // (plus de fenêtres détachables : tout reste collé)

bool Ui::inventoryGrouped() const { return true; }

void Ui::setColumnGrouped(bool) {}

bool Ui::columnGrouped() const { return true; }

UiPlacement Ui::defaultHelpPlacement(float yaw) {
	// Devant soi, à hauteur des yeux, bien lisible.
	return {yaw, 0.03f, 1.05f, 0.0013f};
}

void Ui::resetLayout(const UiFrameInput &in) {
	cineCustom = false; // (la disposition des scènes repart de l'automatique)
	// Au départ, tout est dans le plan de l'écran, autour de la vue du donjon. Chaque fenêtre est
	// ensuite indépendante : sa position est notée par rapport au joueur (lacet, tangage, distance),
	// et plus rien ne la lie à l'écran. Unités de travail : fractions de la largeur de l'image entière.
	const float fullW = in.fullW > 0.05f ? in.fullW : 0.05f;
	const float viewH = kSplitViewHeight, viewW = viewH * 176.0f / 144.0f, viewY = kSplitViewLift;
	const float frame = 0.092f * viewW, top = viewY + viewH * 0.5f;
	auto set = [&](int id, float x, float y, float scale) {
		Vec3 c = in.basePos + rotate(in.screenRot, Vec3{x, y, 0.0f} * fullW);
		Vec3 v = c - in.anchorPos;
		float dist = clampf(length(v), 0.20f, 6.0f);
		UiPlacement &pl = placement[id];
		pl.c = dist;
		pl.b = clampf(asinf(clampf(v.y / dist, -1.0f, 1.0f)), -1.35f, 1.35f);
		pl.a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw);
		pl.scale = clampf(scale * fullW, 0.0004f, 0.02f);
	};
	auto srcW = [&](int id) { int c = d->compOf(id); return c >= 0 && d->comp[c].w ? (float)d->comp[c].w : kSources[id].w; };
	auto srcH = [&](int id) { int c = d->compOf(id); return c >= 0 && d->comp[c].h ? (float)d->comp[c].h : kSources[id].h; };
	auto halfW = [&](int id, float scale) { return srcW(id) * scale * 0.5f; };
	auto halfH = [&](int id, float scale) { return srcH(id) * pixelAspect(id) * scale * 0.5f; };

	// À gauche : le parchemin des sorts (pixels doublés dans la fenêtre recomposée) et la colonne de
	// la boussole, le haut à la hauteur du haut de la vue.
	const float sSpells = 0.0018f, spellsW = 236.0f, spellsH = 244.0f * 1.2f * sSpells;
	set(kPanelSpells, -(viewW * 0.5f + frame + 0.035f + spellsW * sSpells * 0.5f), top - spellsH * 0.5f, sSpells);
	(void)halfW; (void)halfH;
	// Les personnages (et les messages au-dessus) sous la vue, l'inventaire juste dessous.
	placeParty(in);

	// Le clavier vient se poser devant soi, par-dessus le reste.
	Vec3 v = in.basePos - in.anchorPos;
	float screenYaw = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw);
	placement[kPanelKeyboard] = {screenYaw, -29.0f * 3.14159265f / 180.0f, 0.58f, 0.0011f};
	placement[kPanelHelp] = defaultHelpPlacement(screenYaw);
	placed = true;
}

namespace {

// Garde un panneau dans la bibliothèque : au-dessus du plancher, devant les murs.
Vec3 clampToRoom(const UiFrameInput &in, Vec3 c, float hw, float hh) {
	Quat q = quatYaw(in.roomYaw);
	Vec3 p = rotate(conjugate(q), c - in.roomPos);
	float mx = fmaxf(0.0f, kRoomHalfX - 0.40f - hw * 0.8f);
	p.x = clampf(p.x, -mx, mx);
	p.z = clampf(p.z, kRoomFrontZ + 0.12f, kRoomBackZ - 0.25f);
	float lo = hh + 0.04f, hi = kRoomHeight - hh - 0.06f;
	if (hi < lo)
		hi = lo;
	p.y = clampf(p.y, lo, hi);
	return rotate(q, p) + in.roomPos;
}

} // namespace

// Gâchette maintenue sur une fenêtre (ou l'écran) : au bout d'un instant, la fenêtre suit le doigt.
// Relâchée avant, c'est un clic ordinaire, joué au relâcher.
void Ui::update(const UiFrameInput &in0, UiFrameOutput &out, SceneState &scene) {
	if (!in0.holdToMove) {
		d->pendPress = false;
		updateFrame(in0, out, scene);
		return;
	}
	static const double kHoldToMove = 0.4;
	UiFrameInput in = in0;
	bool synth = false, startDrag = false;
	if (d->pendPress) {
		if (!in0.triggerDown || !in0.aimValid) {
			d->pendPress = false;
			synth = in0.aimValid;
			in.triggerPressed = synth;
			in.triggerDown = synth;
		} else if (in0.time - d->pendSince >= kHoldToMove) {
			d->pendPress = false;
			startDrag = d->lastHoldTarget != -1;
			in.triggerPressed = false;
		} else {
			in.triggerPressed = false;
			in.triggerDown = false;
		}
	} else if (in0.triggerPressed && in0.aimValid && d->drag == -1 && d->resize == -1 && d->lastHoldable) {
		d->pendPress = true;
		d->pendSince = in0.time;
		in.triggerPressed = false;
		in.triggerDown = false;
	}
	if (startDrag) {
		d->drag = d->lastHoldTarget;
		d->grabDist = d->lastHoldT;
		d->grabOffset = d->lastHoldOffset;
	}
	// Mode cinéma réglé à la main : la disposition des scènes prend la place de l'autre le temps de
	// l'image (le déplacement, la taille, le grand bloc s'y appliquent tels quels).
	// (plus de disposition à part pendant les scènes : les fenêtres restent à leur place)
	const bool cineSwap = false;
	auto swapCine = [&]() {
		for (int i = 0; i < kUiPanelCount; i++)
			std::swap(placement[i], cinePlacement[i]);
	};
	if (cineSwap)
		swapCine();
	updateFrame(in, out, scene);
	if (cineSwap)
		swapCine();
	// (la première fenêtre du jeu saisie pendant une scène : la disposition des scènes part de ce
	// qu'on voit)
	if (false && in.cinemaOn && !cineCustom && ((d->drag >= 0 && d->drag < kPanelKeyboard) || (d->resize >= 0 && d->resize < kPanelKeyboard))) {
		// (de là où chacune est montrée : le grand bloc garde des places notées autrement)
		for (int i = 0; i < kUiPanelCount; i++) {
			cinePlacement[i] = placement[i];
			const Vec3 v = d->shownC[i] - in.anchorPos;
			const float len = length(v);
			if (i < kPanelKeyboard && len > 0.2f) {
				cinePlacement[i].c = clampf(len, 0.20f, 6.0f);
				cinePlacement[i].b = clampf(asinf(clampf(v.y / len, -1.0f, 1.0f)), -1.35f, 1.35f);
				cinePlacement[i].a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw - in.cinemaYaw);
			}
		}
		cineCustom = true;
		out.layoutChanged = true;
	}
	if (startDrag)
		out.grabbed = true;
	if (synth)
		out.gameClick = out.pointerValid && out.buttonsToGame;
	out.pressPending = d->pendPress;
}

void Ui::updateFrame(const UiFrameInput &in, UiFrameOutput &out, SceneState &scene) {
	out = UiFrameOutput();
	// Mode développeur : la liste, la note et l'état du rapport, tels que l'application les tient.
	if (in.devMode != d->devMode) {
		d->devMode = in.devMode;
		d->menuDirty = true;
		if (!in.devMode && d->noticeKind >= 2)
			d->noticeOpen = false;
	}
	if (in.devItems)
		d->devItems = *in.devItems;
	if (d->noticeOpen && d->noticeKind >= 2) {
		std::string sig = in.devNote + "\x01" + in.devName + "\x01" + std::to_string(d->devFocus) + "\x01" + in.devStatus + "\x01" + std::to_string(d->devPage) + "\x01" + std::to_string(d->devItem);
		for (const DevItem &it : d->devItems)
			sig += it.checked ? '1' : '0';
		if (sig != d->devSig) {
			d->devSig = sig;
			d->noticeDirty = true;
		}
	}
	d->devNote = in.devNote;
	d->devName = in.devName;
	d->devStatus = in.devStatus;
	out.devFocus = d->devFocus;
	out.devItem = d->devItem;
	out.devReportOpen = d->noticeOpen && d->noticeKind == 3;
	for (int i = 0; i < SceneState::kMaxPanels; i++)
		scene.panels[i].visible = false;
	for (int i = 0; i < SceneState::kMaxHandles; i++)
		scene.handles[i].visible = false;
	if (d->kbDirty)
		d->renderKeyboard();
	// L'aide fermée : retour à l'aide, nom abandonné, changements non enregistrés oubliés.
	if (d->helpWasOpen && !in.helpOpen) {
		d->helpMode = 0;
		if (d->naming) {
			d->naming = false;
			out.action = kUiActionCloseKeyboard;
		}
		if (d->draftChanged())
			d->selectProfileIndex(d->activeProfile);
	}
	d->helpWasOpen = in.helpOpen;
	// Le nom en cours : le clavier refermé l'abandonne.
	if (d->naming) {
		if (in.keyboardOpen)
			d->namingKbSeen = true;
		else if (d->namingKbSeen) {
			d->naming = false;
			d->editDirty = true;
		}
	}
	if (d->helpDirty || !d->helpTex)
		d->renderHelp();
	if (d->helpMode == 1 && (d->editDirty || !d->editTex))
		d->renderEditor();
	if (!d->gearTex || d->btnBgDirty) {
		d->btnBgDirty = false;
		d->renderGear();
	}
	if (in.keyboardOpen != d->menuKeyboard) {
		d->menuKeyboard = in.keyboardOpen;
		d->menuDirty = true;
	}
	if (d->calibratedShown && in.time - d->calibratedAt > 1.5) {
		d->calibratedShown = false;
		d->menuDirty = true;
	}
	if (d->menuDirty || !d->menuTex)
		d->renderMenu();
	if (d->noticeOpen && (d->noticeDirty || !d->noticeTex))
		d->renderNotice();
	if (in.gearHint && (d->hintDirty || !d->hintTex))
		d->renderHint();
	if (in.chooserOpen && (d->chooserDirty || !d->chooserTex))
		d->renderChooser();
	d->pressFlash -= in.dt;

	// Tant que la disposition n'est pas établie (écran pas encore placé), aucun panneau.
	bool visible[kUiPanelCount];
	for (int i = 0; i <= kPanelSpells; i++)
		visible[i] = placed && in.split;
	if (d->classicBar()) // (la ligne d'objets est dans la barre du bas)
		visible[kPanelInventory] = false;
	// (0.96) Mode immersif, la carte flottante ou au poignet : la lampe, l'atlas, la boussole et la
	// bourse deviennent des boutons des poignets, et la colonne quitte l'interface.
	d->readStrip(in);
	// (0.98) Sur les bras : en mode immersif, et en réalité mixte vue Fenêtres (l'engrenage, la disquette et
	// le ZZZ seulement) ; rien en mode classique ni en réalité mixte PC 486 ou grand écran (tout est à l'écran).
	const bool armsOn = d->dungeonMode || (d->vrMode == 2 && d->classicView == 1);
	// (1.5) Aussi en mode classique, l'interface séparée du jeu : la colonne (boussole, atlas, lanterne, bourse)
	// sur le bras, comme en immersif.
	const bool wristIcons = (d->dungeonMode ? armsOn : true) && placed && in.split && !d->classicBar() && !d->mapClassic && !in.compassBlank && d->stripRead;
	// La colonne de la boussole, détachée du livre de sorts
	visible[kPanelColumn] = placed && in.split && !d->classicBar() && !wristIcons;
	// (0.98) La fiche d'un personnage couvre la colonne dans le jeu : sa fenêtre à part, éteinte, faisait une
	// barre noire à côté de l'écran (interface en fenêtres) ; elle s'efface le temps de la fiche.
	if (in.compassBlank && !d->grouped())
		visible[kPanelColumn] = false;
	if (visible[kPanelColumn])
		d->compose(kCompColumn, in);
	if (visible[kPanelParty]) {
		d->compose(kCompParty, in);
		if (d->partyReplace) { // l'interface vient de changer : la fenêtre à sa place par défaut
			d->partyReplace = false;
			placeParty(in);
			out.layoutChanged = true;
		}
	}
	if (visible[kPanelInventory])
		d->compose(kCompInv, in);
	if (visible[kPanelSpells])
		d->compose(kCompSpells, in);
	// L'atlas : quand le groupe a la carte (et le réglage le montre).
	visible[kPanelAtlas] = placed && in.split && in.atlasOn && !in.cinemaOn && in.map && in.map->available && in.map->rgb;
	// (0.96) La main de l'engrenage (la gauche d'un droitier) porte les fenêtres du poignet : la carte,
	// les menus. Elles montent du poignet, tournées vers les yeux, le haut vers le ciel.
	const bool gearLeft = !d->leftHanded;
	const bool gearHandValid = armsOn && (gearLeft ? in.wristValid : in.palmValid);
	// (1.4) L'engrenage, la disquette et le ZZZ restent sur le bras dans tous les modes (en mode classique, rien
	// ne permettait plus d'ouvrir les réglages, sauf L3) ; les fenêtres du poignet, elles, seulement avec les bras.
	const bool gearButtonsValid = gearLeft ? in.wristValid : in.palmValid;
	if (!armsOn)
		d->wristHave = false; // (0.98 : rien sur les bras, les menus devant)
	if (gearHandValid) {
		d->gearArmPos = gearLeft ? in.wristPos : in.palmPos;
		d->gearArmRot = gearLeft ? in.wristRot : in.palmRot;
		d->wristHave = true;
	}
	// (1.0) La carte, au-dessus de l'autre bras (le droit d'un droitier), celui des icônes et de l'atlas.
	const bool mapHandValid = armsOn && (gearLeft ? in.palmValid : in.wristValid);
	if (!armsOn)
		d->mapHave = false;
	if (mapHandValid) {
		d->mapArmPos = gearLeft ? in.palmPos : in.wristPos;
		d->mapArmRot = gearLeft ? in.palmRot : in.wristRot;
		d->mapHave = true;
	}
	// (1.2) Voir wristWindow : sur le milieu du bras, le bord côté main au poignet, à la hauteur de la tige.
	auto onWrist = [&](Quad &q, float hw, float hh, bool map = false) {
		const WristWindow w = wristWindow(map ? d->mapArmPos : d->gearArmPos, map ? d->mapArmRot : d->gearArmRot, in.headPos, hw, hh,
		                                  map ? d->wristMapLift : d->wristMenuLift, d->wristAdj[map ? 1 : 0]);
		q.hw = hw;
		q.hh = hh;
		q.r = w.r;
		q.u = {0, 1, 0};
		q.c = w.c;
	};
	// Les menus au poignet : le menu des réglages VR, ses fenêtres (crédits, liste de contrôle), l'aide
	// des manettes, un menu du jeu montré seul. (Le rapport reste devant, avec le clavier.)
	const bool helpWrist = d->wristHave && in.helpOpen && !in.chooserOpen;
	const bool noticeWrist = d->wristHave && d->noticeOpen && (d->noticeKind == 1 || d->noticeKind == 2);
	const bool menuWrist = d->wristHave && d->menuOpen;
	// (0.94) La carte au-dessus du poignet : quand la manette est suivie, et pas sous un menu (il prend sa place).
	const bool atlasWrist = d->mapWrist != 0 && armsOn;
	if (atlasWrist && !mapHandValid) // (1.0 : sur l'autre bras que les menus, elle reste avec eux)
		visible[kPanelAtlas] = false;
	if (visible[kPanelAtlas]) {
		if (placement[kPanelAtlas].c < 0.19f) // (une disposition d'avant l'atlas)
			d->placeAtlas(placement);
		d->composeAtlas(in);
	}
	visible[kPanelKeyboard] = placed && in.keyboardOpen;
	visible[kPanelHelp] = placed && (in.helpOpen || in.chooserOpen);
	d->chooserHot = -1;
	d->helpHot = d->editHot = -1;
	auto isPanel = [](int target) { return target >= 0 && target < kUiPanelCount; };

	Vec3 screenR = rotate(in.screenRot, {1, 0, 0}), screenU = rotate(in.screenRot, {0, 1, 0}), screenN = rotate(in.screenRot, {0, 0, 1});
	Quat screenInv = conjugate(in.screenRot);
	float screenDist = length(in.screenPos - in.anchorPos);
	if (screenDist < 0.3f)
		screenDist = 0.3f;
	// --- 1. Poignée tenue : l'objet suit le rayon du doigt ---
	if (d->drag != -1) {
		bool gone = isPanel(d->drag) && !visible[d->drag];
		if (!in.triggerDown || !in.aimValid || gone) {
			d->drag = -1;
			out.released = true;
			out.layoutChanged = true;
		} else {
			d->grabDist = clampf(d->grabDist * expf(in.stickY * 1.3f * in.dt), 0.20f, 6.0f);
			Vec3 c = in.tip + in.dir * d->grabDist + d->grabOffset;
			out.dragging = true;
			if (d->drag == Impl::kScreenTarget) {
				out.screenDragging = true;
				out.screenCenter = c;
				out.screenZoom = expf(in.stickX * 0.9f * in.dt);
			} else {
				UiPlacement &pl = placement[d->drag];
				const UiPlacement before = pl;
				Vec3 v = c - in.anchorPos;
				pl.c = clampf(length(v), 0.20f, 6.0f);
				pl.b = clampf(asinf(clampf(v.y / pl.c, -1.0f, 1.0f)), -1.35f, 1.35f);
				pl.a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw - 0.0f);
				pl.scale = clampf(pl.scale * expf(in.stickX * 0.9f * in.dt), 0.0004f, 0.02f);
				// Le grand bloc (sorts, personnages, inventaire, colonne) bouge d'une pièce : on déplace les
				// personnages d'autant, les autres se reposent autour d'eux.
				if (d->grouped() && !d->classicBar() && d->drag != kPanelParty && Impl::isBlock(d->drag)) {
					UiPlacement &pp = placement[kPanelParty];
					pp.a = wrapAngle(pp.a + (pl.a - before.a));
					pp.b = clampf(pp.b + (pl.b - before.b), -1.35f, 1.35f);
					pp.c = clampf(pp.c * pl.c / before.c, 0.20f, 6.0f);
					pp.scale = clampf(pp.scale * pl.scale / before.scale, 0.0004f, 0.02f);
				}
			}
		}
	}
	// Coin tenu : relâché ?
	if (d->resize != -1) {
		bool gone = (isPanel(d->resize) && !visible[d->resize]) || (d->resize == Impl::kWristMenuTarget && !menuWrist) || (d->resize == Impl::kWristNoticeTarget && !noticeWrist);
		if (!in.triggerDown || !in.aimValid || gone) {
			d->resize = -1;
			out.released = true;
			out.layoutChanged = true;
		}
	}

	// --- 2. Pose des panneaux et de leurs poignées ---
	// Poignées : une par panneau, puis celle de l'écran.
	const int kHandleScreen = kUiPanelCount, kHandleCount = kUiPanelCount + 1;
	Quad content[kUiPanelCount], handle[kUiPanelCount + 1];
	float panelDist[kUiPanelCount];
	// Mode cinéma : les fenêtres du jeu suivent l'écran courbe (même lacet) et passent sous son bord du
	// bas si elles le chevauchent (toutes ensemble : leur disposition ne change pas).
	// (la descente est mesurée sur les fenêtres telles qu'elles sont posées, à la fin de l'étape 2)
	if (!in.cinemaOn)
		d->cinePitch = 0.0f;
	const float cineYaw = in.cinemaOn ? in.cinemaYaw : 0.0f, cinePitch = d->cinePitch;
	// Les fenêtres posées à côté de l'image (plus haut que son centre) s'écartent sur le côté ; celles
	// d'en dessous descendent ensemble.
	bool cineDown[kUiPanelCount] = {false};
	float cineScreenYaw = 0.0f, cineScreenElev = 0.0f, cineHalfYaw = 0.0f;
	if (in.cinemaOn) {
		const Vec3 v = in.screenPos - in.anchorPos;
		const float hd = sqrtf(v.x * v.x + v.z * v.z);
		cineScreenYaw = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw);
		cineScreenElev = atan2f(v.y, hd);
		cineHalfYaw = atan2f(in.dispW * 0.5f, fmaxf(hd, 0.3f));
	}
	for (int i = 0; i < kUiPanelCount; i++) {
		const UiPlacement &pl = placement[i];
		Quad &q = content[i];
		// (les fenêtres restent où elles sont pendant une scène : elles tournaient avec l'écran courbe et
		// descendaient sous son bord, puis revenaient à la fin — l'interface bougeait à chaque scène)
		const bool cineMoved = false && in.cinemaOn && i < kPanelKeyboard;
		float cineA = 0.0f, cineB = 0.0f;
		if (cineMoved && cineCustom) {
			cineA = cineYaw; // (réglée à la main : seulement tournée avec l'écran)
		} else if (cineMoved) {
			cineA = cineYaw;
			cineDown[i] = pl.b < cineScreenElev;
			if (cineDown[i]) {
				cineB = cinePitch;
			} else {
				// À côté : écartée juste assez pour ne pas toucher l'image.
				const int ci = d->compOf(i);
				const float sw = ci >= 0 && d->comp[ci].w ? (float)d->comp[ci].w : kSources[i].w;
				const float half = atanf(sw * pl.scale * 0.5f / fmaxf(pl.c, 0.2f));
				const float off = wrapAngle(pl.a + cineYaw - cineScreenYaw), need = cineHalfYaw + 0.03f + half;
				if (fabsf(off) < need)
					cineA += (off < 0.0f ? -need : need) - off;
			}
		}
		d->cineOffA[i] = cineA;
		d->cineOffB[i] = cineB;
		q.c = in.anchorPos + directionFor(in.anchorYaw + pl.a + cineA, pl.b - cineB) * pl.c;
		float scale = pl.scale;
		const int ci = d->compOf(i);
		float sw = ci >= 0 && d->comp[ci].w ? (float)d->comp[ci].w : kSources[i].w, sh = ci >= 0 && d->comp[ci].h ? (float)d->comp[ci].h : kSources[i].h;
		if (i == kPanelHelp && in.chooserOpen)
			sh = (float)kChooserH;
		q.hw = sw * scale * 0.5f;
		q.hh = sh * pixelAspect(i) * scale * 0.5f;
		if (in.roomClamp)
			q.c = clampToRoom(in, q.c, q.hw, q.hh);
		// Chaque panneau est tourné vers le joueur.
		Vec3 v = q.c - in.anchorPos;
		float dist = length(v);
		if (dist < 0.15f) {
			q.c = in.anchorPos + (dist > 1e-4f ? v * (0.15f / dist) : Vec3{0, 0, -0.15f});
			v = q.c - in.anchorPos;
			dist = 0.15f;
		}
		panelDist[i] = dist;
		Vec3 n = v * (-1.0f / dist);
		Vec3 r = cross({0, 1, 0}, n);
		float rl = length(r);
		q.r = rl > 1e-4f ? r * (1.0f / rl) : Vec3{1, 0, 0};
		q.u = cross(n, q.r);
		Quad &hq = handle[i];
		float border = clampf(0.012f * dist, 0.004f, 0.012f);
		float thick = clampf(0.017f * dist, 0.008f, 0.06f), longSide = clampf(0.10f * dist, 0.03f, 0.35f);
		hq.r = q.r;
		hq.u = q.u;
		if (i < kPanelKeyboard) {
			// Fenêtres du jeu (inventaire, livre de sorts, personnages) : barrette dessous, toujours.
			hq.hh = thick;
			hq.hw = fminf(q.hw, longSide);
			hq.c = q.c - q.u * (q.hh + border + hq.hh + 0.002f);
		} else {
			// Clavier, aide : barrette au-dessus.
			hq.hh = thick;
			hq.hw = fminf(q.hw, longSide);
			hq.c = q.c + q.u * (q.hh + border + hq.hh + 0.002f);
		}
	}
	// (0.94) La minicarte au poignet : environ 20 cm de large, son bord du bas juste au-dessus du poignet,
	// tournée vers les yeux, le haut vers le ciel (elle ne tourne pas avec la main, pour rester lisible).
	if (atlasWrist && visible[kPanelAtlas]) {
		onWrist(content[kPanelAtlas], d->wristMapHalfW, d->wristMapHalfW * (float)kAtlasH * pixelAspect(kPanelAtlas) / (float)kAtlasW, true);
		panelDist[kPanelAtlas] = length(content[kPanelAtlas].c - in.anchorPos);
	}
	// (0.96) L'aide des manettes au poignet, à l'échelle des menus.
	if (helpWrist && visible[kPanelHelp]) {
		onWrist(content[kPanelHelp], (float)kHelpW * d->wristMenuScale * 0.5f, (float)kHelpH * d->wristMenuScale * 0.5f);
		panelDist[kPanelHelp] = length(content[kPanelHelp].c - in.anchorPos);
	}
	// Collé : l'inventaire prolonge le bloc des personnages, juste dessous, dans le même plan et à la
	// même échelle (les deux cadres n'en font qu'un).
	// Le grand bloc : ses fenêtres se touchent par leurs fins bords sombres ; son contour (frameQ) sert
	// à l'agrandir par ses quatre coins.
	Quad frameQ;
	bool frameVis = false;
	const float blockThin = clampf(0.0015f * panelDist[kPanelParty], 0.0008f, 0.002f), blockGap = 2.0f * blockThin;
	// L'inventaire ouvert passe devant tout (la vue, le cadre de l'écran) : un peu plus près, un peu
	// plus petit d'autant, il paraît à la même place et de la même taille.
	auto popOut = [&](Quad &q, float scale) {
		if (!d->invExpanded)
			return scale;
		// Il grandit sur place, dans le plan des autres fenêtres. Seulement s'il passe derrière l'écran
		// (son image ou son cadre), juste assez en avant pour rester devant lui.
		// (l'écran courbe du mode cinéma passe toujours derrière les fenêtres : rien à faire, sinon
		// l'inventaire ouvert pendant une scène se rapprochait, plus petit et surélevé)
		float k = 1.0f;
		if (!in.screenHidden && in.curveRadius <= 0.0f) {
			const float base = dot(in.screenPos - in.anchorPos, screenN);
			for (int cx = -1; cx <= 1; cx += 2)
				for (int cy = -1; cy <= 1; cy += 2) {
					const Vec3 p = q.c + q.r * (cx * q.hw * 1.3f) + q.u * (cy * (q.hh + q.hw * 0.4f)) - in.anchorPos;
					const float along = dot(p, screenN);
					if ((base < 0.0f) == (along < 0.0f) && fabsf(along) > 1e-4f) {
						const float sPlane = base / along; // (le plan de l'écran, en fraction du chemin)
						const Vec3 h = in.anchorPos + p * sPlane - in.screenPos;
						const bool onScreen = fabsf(dot(h, screenR)) < in.dispW * 0.62f && fabsf(dot(h, screenU)) < in.dispH * 0.5f + in.dispW * 0.11f;
						if (onScreen && sPlane < 1.0f + 0.01f)
							k = fminf(k, sPlane - 0.01f);
					}
				}
		}
		k = clampf(k, 0.45f, 1.0f);
		q.c = in.anchorPos + (q.c - in.anchorPos) * k;
		q.hw *= k;
		q.hh *= k;
		return scale * k;
	};
	auto note = [&](int id, float scale) {
		panelDist[id] = length(content[id].c - in.anchorPos);
		UiPlacement &pl = placement[id];
		const Vec3 v = content[id].c - in.anchorPos;
		pl.c = clampf(length(v), 0.20f, 6.0f);
		pl.b = clampf(asinf(clampf(v.y / pl.c, -1.0f, 1.0f)), -1.35f, 1.35f);
		// (disposition des scènes : le lacet est relatif à l'écran courbe)
		pl.a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw - 0.0f);
		pl.scale = scale;
	};
	if (d->grouped() && visible[kPanelParty]) {
		// Fenêtres : l'inventaire en haut, les personnages (la ligne de messages, les portraits) en bas ;
		// à gauche le livre de sorts, à droite la colonne de la boussole, de toute la hauteur. Ouvert,
		// l'inventaire grandit vers le haut.
		const Quad &pq = content[kPanelParty];
		Quad &iq = content[kPanelInventory];
		const UiPlacement &pp = placement[kPanelParty];
		const Composite &ci = d->comp[kCompInv];
		const float sw = ci.w ? (float)ci.w : 235.0f, sh = ci.h ? (float)ci.h : 22.0f;
		const float invScale = 2.0f * pq.hw / sw; // (aussi large que les personnages, tels qu'ils sont posés)
		(void)pp;
		iq.r = pq.r;
		iq.u = pq.u;
		iq.hw = sw * invScale * 0.5f;
		iq.hh = sh * pixelAspect(kPanelInventory) * invScale * 0.5f;
		iq.c = pq.c + pq.u * (pq.hh + blockGap + iq.hh);
		const float invShutH = (in.invRgb ? 22.0f : sh) * pixelAspect(kPanelInventory) * invScale; // (1.3 : une rangée)
		note(kPanelInventory, popOut(iq, invScale));
		const Vec3 bottom = pq.c - pq.u * pq.hh;
		const float stackH = 2.0f * pq.hh + blockGap + invShutH;
		float leftW = 0.0f, rightW = 0.0f;
		auto attach = [&](int id, float w, float h, float side) {
			Quad &q = content[id];
			const float scale = stackH / (h * pixelAspect(id));
			q.r = pq.r;
			q.u = pq.u;
			q.hw = w * scale * 0.5f;
			q.hh = stackH * 0.5f;
			q.c = bottom + pq.r * (side * (pq.hw + blockGap + q.hw)) + pq.u * q.hh;
			note(id, scale);
			(side < 0.0f ? leftW : rightW) = blockGap + 2.0f * q.hw;
		};
		if (visible[kPanelSpells]) {
			// (0.99) Le parchemin découpé flotte à gauche du bloc, hors de son cadre.
			const Composite &cs = d->comp[kCompSpells];
			attach(kPanelSpells, cs.w ? (float)cs.w : 236.0f, cs.h ? (float)cs.h : 244.0f, -1.0f);
			leftW = 0.0f;
			content[kPanelSpells].c = content[kPanelSpells].c - pq.r * (blockThin * 2.0f);
			// (1.4) Et à l'écart de l'onglet de l'inventaire (ouvrir), qui sort à gauche de 15 pixels : il le
			// touchait presque.
			if (visible[kPanelInventory] && in.invRgb)
				content[kPanelSpells].c = content[kPanelSpells].c - pq.r * (17.0f * invScale);
		}
		if (visible[kPanelColumn])
			attach(kPanelColumn, 32.0f, 122.0f, 1.0f);
		frameVis = true;
		frameQ.r = pq.r;
		frameQ.u = pq.u;
		frameQ.hw = pq.hw + (leftW + rightW) * 0.5f + blockThin;
		frameQ.hh = stackH * 0.5f + blockThin;
		frameQ.c = bottom + pq.r * ((rightW - leftW) * 0.5f) + pq.u * (stackH * 0.5f);
	}
	if (frameVis)
		frameQ.c = frameQ.c - cross(frameQ.r, frameQ.u) * 0.002f; // (derrière le bloc)
	else if (visible[kPanelInventory] && in.invRgb) // (fenêtre seule, ouverte : devant le reste aussi)
		popOut(content[kPanelInventory], 1.0f);
	// Les onglets au-dessus de l'inventaire, comme dans Lands of Lore 2 : à droite, ouvrir / fermer
	// (deux flèches opposées) ; à gauche, trier (les lignes 3 à 6).
	// (1.3) Les onglets sur les côtés de l'inventaire (la maquette choisie) : à gauche, sur toute la hauteur de
	// la rangée du haut, ouvrir / fermer ; à droite de la rangée (fermé), ▲ et ▼ l'un sur l'autre, pour
	// changer de rangée ; ouvert, le tri, accroché à la case du bas à droite.
	enum { kBtnExpand = 0, kBtnSort, kBtnUp, kBtnDown, kBtnCount };
	Quad btnQ[kBtnCount];
	bool btnVis[kBtnCount] = {false, false, false, false};
	if (visible[kPanelInventory] && in.invRgb) {
		const Quad &iq = content[kPanelInventory];
		const float sc = 2.0f * iq.hw / (float)(d->comp[kCompInv].w > 0 ? d->comp[kCompInv].w : 176);
		const float depth = 15.0f * sc, cell = 22.0f * sc; // (combien l'onglet sort ; une case)
		const Vec3 fwd = cross(iq.r, iq.u) * 0.0015f;
		// side +1 à droite, -1 à gauche ; yTop : du haut de l'inventaire au haut de l'onglet ; len : sa hauteur.
		// (l'image de l'onglet a son haut vers l'extérieur : voir makeButtons)
		auto tab = [&](int b, float side, float yTop, float len) {
			Quad &q = btnQ[b];
			q.u = iq.r * side;
			q.r = iq.u * -side;
			q.hw = len * 0.5f;
			q.hh = depth * 0.5f;
			q.c = iq.c + iq.r * (side * (iq.hw + depth * 0.5f)) + iq.u * (iq.hh - yTop - len * 0.5f) + fwd;
			btnVis[b] = true;
		};
		tab(kBtnExpand, -1.0f, 0.0f, cell);
		if (d->invExpanded) {
			tab(kBtnSort, 1.0f, 2.0f * iq.hh - cell, cell);
		} else {
			tab(kBtnUp, 1.0f, 0.0f, cell * 0.5f);
			tab(kBtnDown, 1.0f, cell * 0.5f, cell * 0.5f);
		}
	}
	if (visible[kPanelParty]) {
		const Quad &pq = content[kPanelParty];
		const Composite &cp = d->comp[kCompParty];
		out.partyBlockValid = cp.w > 0;
		out.partyBlockTopLeft = pq.c - pq.r * pq.hw + pq.u * pq.hh;
		out.partyBlockRight = pq.r;
		out.partyBlockUp = pq.u;
		out.partyBlockPixel = cp.w > 0 ? 2.0f * pq.hw / (float)cp.w : 0.0f;
		out.partyBlockGameX = d->classicBar() ? 0.0f : 83.0f;
		out.partyBlockGameY = 121.0f;
		out.partyBlockGameW = d->classicBar() ? 320.0f : 235.0f;
		out.partyBlockGameBottom = d->classicBar() ? 200.0f : 178.0f;
		out.partyBlockLiveLine = !d->classicBar();
	}
	// Poignée de l'écran : au-dessus du cadre (ou du moniteur)
	{
		Quad &hq = handle[kUiPanelCount];
		hq.r = screenR;
		hq.u = screenU;
		hq.hh = clampf(0.020f * screenDist, 0.008f, 0.07f);
		hq.hw = clampf(0.11f * screenDist, 0.03f, 0.40f);
		float top = in.crt ? 0.50f * in.dispW : in.dispH * 0.5f + 0.165f * in.dispW;
		hq.c = in.screenPos + screenU * (top + hq.hh) + screenN * (in.crt ? -0.02f * in.dispW : 0.02f * in.dispW);
	}

	// (le grand bloc n'a qu'une barrette, celle des personnages, posée sous l'inventaire)
	auto handleShown = [&](int i) {
		if (in.holdToMove)
			return false;
		if (i == kHandleScreen)
			return !in.screenHidden && !in.screenLocked && !in.screenOnWrist;
		if (d->grouped() && i != kPanelParty && Impl::isBlock(i))
			return false;
		if ((i == kPanelAtlas && atlasWrist) || (i == kPanelHelp && helpWrist)) // (0.94 : au poignet, elle suit la main)
			return false;
		return visible[i];
	};
	if ((in.screenHidden || in.screenLocked) && (d->drag == Impl::kScreenTarget || d->resize == Impl::kScreenTarget)) {
		d->drag = -1;
		d->resize = -1;
	}

	// Les boutons des poignets, toujours là : à gauche la disquette (le menu du jeu), à droite le repos
	// (ZZZ). Ils sont sur le côté du poignet, côté pouce, comme une montre qu'on regarde de côté ; le
	// haut de l'icône vers -X du repère de la main (la paume à droite, le dos de la main à gauche).
	// L'autre main clique.
	auto watch = [&](const Vec3 &pos, const Quat &rot, float side, Quad &q, float half) {
		q.c = pos + rotate(rot, wristButtonOffset(side > 0.0f));
		const Vec3 n = normalize(rotate(rot, wristButtonNormal()));
		// (0.98) Le haut des boutons, à travers le bras : -X à gauche, +X à droite (les bras en miroir ; à
		// droite, la boussole et la bourse étaient à l'envers — le ZZZ ne le montrait pas)
		q.u = normalize(rotate(rot, {side > 0.0f ? -1.0f : 1.0f, 0.0f, 0.0f}));
		q.r = normalize(cross(q.u, n));
		q.hw = q.hh = half;
	};
	bool gearVisible = false, floppyVisible = false;
	Quad gearQ, menuQ, floppyQ;
	// (0.98) Sur l'avant-bras de la main de l'engrenage (la gauche d'un droitier), de la main vers le
	// coude : le repos (ZZZ), l'engrenage, la disquette. Sur l'autre (la main qui vise), la bande de pierre :
	// la boussole, l'atlas, la lanterne, la bourse (mode immersif, carte flottante ou au poignet). Tous à la
	// même hauteur au-dessus du bras.
	const Vec3 &gHandPos = gearLeft ? in.wristPos : in.palmPos, &oHandPos = gearLeft ? in.palmPos : in.wristPos;
	const Quat &gHandRot = gearLeft ? in.wristRot : in.palmRot, &oHandRot = gearLeft ? in.palmRot : in.wristRot;
	const float gSide = gearLeft ? 1.0f : -1.0f;
	// (1.2) Tous sur la même ligne droite et dans le même plan, penché comme la ligne monte vers le coude :
	// le ZZZ, l'engrenage et la disquette alignés comme les cases de la bande (avant, chacun à plat à sa
	// hauteur, ils faisaient des marches).
	auto slot = [&](const Vec3 &pos, const Quat &rot, float side, Quad &q, float half, float k) {
		watch(pos, rot, side, q, half);
		q.c = pos + rotate(rot, wristSlotOffset(side > 0.0f, k));
		const Vec3 aW = rotate(rot, wristSlotAlong()), nW = normalize(rotate(rot, wristButtonNormal()));
		q.r = normalize(q.r + nW * (kWristRise / 0.054f * (dot(q.r, aW) > 0.0f ? 1.0f : -1.0f)));
	};
	if (placed && gearButtonsValid) {
		gearVisible = true;
		// Tant que le joueur ne l'a jamais ouverte, la montre bat doucement pour se faire remarquer.
		slot(gHandPos, gHandRot, gSide, gearQ, in.gearHint && !d->menuOpen ? 0.024f * (1.15f + 0.15f * sinf((float)in.time * 6.0f)) : 0.024f, 1.0f);
		// La disquette : une sauvegarde rapide (là où elle sert).
		if (in.quickSaveOk || in.quickSaveShown) {
			floppyVisible = true;
			slot(gHandPos, gHandRot, gSide, floppyQ, 0.024f, 2.0f);
		}
	}
	d->gearShown = gearVisible;
	bool palmVisible = false;
	Quad palmQ;
	// (le ZZZ n'est là que si le jeu montre son bouton de repos : pas dans l'introduction)
	const bool zzzLive = d->readZzz(in);
	if (placed && gearButtonsValid && d->zzzTex && (zzzLive || in.textBoxActive || in.gameModal)) {
		palmVisible = true;
		slot(gHandPos, gHandRot, gSide, palmQ, 0.024f, 0.0f);
	}
	// La bande : quatre cases de 4,8 cm, de la main vers le coude (lue de gauche à droite, le bras devant soi).
	Quad stripQ;
	const bool stripVisible = placed && (gearLeft ? in.palmValid : in.wristValid) && wristIcons && d->stripTex;
	if (stripVisible) {
		slot(oHandPos, oHandRot, -gSide, stripQ, 0.024f, 1.5f);
		stripQ.hw = 0.024f * (float)Impl::kIconCount;
		stripQ.hh = 0.024f * 1.2f;
	}
	d->palmShown = palmVisible;
	const float kMenuScale = 0.0009f;
	// Ouvert depuis le menu du jeu : devant le joueur, un peu sous le regard, tourné vers lui.
	if (menuWrist)
		d->menuAhead = false; // (0.96 : au poignet)
	if (d->menuOpen && d->menuAhead) {
		Vec3 f{in.headDir.x, 0.0f, in.headDir.z};
		float fl = length(f);
		f = fl > 1e-3f ? f * (1.0f / fl) : Vec3{0, 0, -1};
		d->menuPos = in.headPos + f * 0.55f + Vec3{0, -0.10f, 0};
		d->menuRight = cross({0, 1, 0}, f * -1.0f);
		d->menuUp = {0, 1, 0};
		d->menuAhead = false;
	}
	const float kNoticeScale = 0.0009f;
	if (noticeWrist)
		d->noticeAhead = false;
	if (d->noticeOpen && d->noticeAhead) {
		Vec3 f{in.headDir.x, 0.0f, in.headDir.z};
		float fl = length(f);
		f = fl > 1e-3f ? f * (1.0f / fl) : Vec3{0, 0, -1};
		d->noticePos = in.headPos + f * 0.6f + Vec3{0, -0.05f, 0};
		d->noticeRight = cross({0, 1, 0}, f * -1.0f);
		d->noticeUp = {0, 1, 0};
		d->noticeAhead = false;
	}
	if (d->noticeDrag) {
		if (!in.triggerDown || !d->noticeOpen || !in.aimValid) {
			d->noticeDrag = false;
		} else {
			// au bout du rayon, à la même distance ; tournée vers la tête
			d->noticePos = in.tip + in.dir * d->noticeDragDist - d->noticeDragOff;
			Vec3 f = d->noticePos - in.headPos;
			f.y = 0.0f;
			const float fl = length(f);
			if (fl > 1e-3f) {
				f = f * (1.0f / fl);
				d->noticeRight = cross({0, 1, 0}, f * -1.0f);
			}
			d->noticeUp = {0, 1, 0};
		}
	}
	Quad noticeQ;
	noticeQ.c = d->noticePos;
	noticeQ.r = d->noticeRight;
	noticeQ.u = d->noticeUp;
	noticeQ.hw = kNoticeW * kNoticeScale * 0.5f;
	noticeQ.hh = d->noticeH() * kNoticeScale * 0.5f;
	if (noticeWrist)
		onWrist(noticeQ, (float)kNoticeW * d->wristMenuScale * 0.5f, (float)d->noticeH() * d->wristMenuScale * 0.5f);
	if (menuWrist) {
		onWrist(menuQ, (float)kMenuW * d->wristMenuScale * 0.5f, (float)d->menuH() * d->wristMenuScale * 0.5f);
	} else if (d->menuOpen) {
		menuQ.c = d->menuPos;
		menuQ.r = d->menuRight;
		menuQ.u = d->menuUp;
		menuQ.hw = kMenuW * kMenuScale * 0.5f;
		menuQ.hh = d->menuH() * kMenuScale * 0.5f;
	}
	d->menuHot = -1;

	// Coins : une zone de prise juste à l'extérieur de chaque fenêtre (sur le cadre, pour l'écran).
	Quad screenQuad;
	screenQuad.c = in.screenPos;
	screenQuad.r = screenR;
	screenQuad.u = screenU;
	screenQuad.hw = in.dispW * 0.5f;
	screenQuad.hh = in.dispH * 0.5f;
	// (1.2) Les tiges : sous la fenêtre du poignet, de la manchette à son bord du bas ; tenue et tirée, elle
	// monte ou descend la fenêtre (la hauteur est gardée). 0 : les menus (bras de l'engrenage), 1 : la carte.
	Quad stemQ[2];
	bool stemOn[2] = {false, false};
	auto makeStem = [&](int k, const Quad &w) {
		const WristWindow ww = k == 0 ? wristWindow(d->gearArmPos, d->gearArmRot, in.headPos, 0.0f, 0.0f, 0.0f)
		                              : wristWindow(d->mapArmPos, d->mapArmRot, in.headPos, 0.0f, 0.0f, 0.0f);
		const float top = w.c.y - w.hh, bottom = ww.armTop;
		if (top - bottom < 0.01f)
			return;
		// (debout sur la manchette, 4 cm après le poignet : sous le bord de la fenêtre côté main)
		const Vec3 at = ww.foot + ww.toElbow * fminf(0.04f, w.hw);
		stemQ[k].c = {at.x, (top + bottom) * 0.5f, at.z};
		stemQ[k].r = w.r;
		stemQ[k].u = {0, 1, 0};
		stemQ[k].hw = 0.0035f;
		stemQ[k].hh = (top - bottom) * 0.5f;
		stemOn[k] = true;
	};
	if (d->wristHave) {
		if (menuWrist)
			makeStem(0, menuQ);
		else if (noticeWrist)
			makeStem(0, noticeQ);
		else if (helpWrist)
			makeStem(0, content[kPanelHelp]);
		else if (in.screenOnWrist)
			makeStem(0, screenQuad);
	}
	if (d->mapHave && atlasWrist && visible[kPanelAtlas])
		makeStem(1, content[kPanelAtlas]);
	// (1.4) Plus de tige : la gâchette tenue sur la fenêtre même, puis la main levée ou baissée de plus de
	// 2 cm, la fenêtre monte ou descend (seulement de haut en bas ; un simple clic reste un clic).
	if (d->liftCand && !d->stemDrag) {
		if (!in.triggerDown || !stemOn[d->liftCand - 1]) {
			d->liftCand = 0;
		} else {
			const float den = dot(in.dir, d->stemN);
			if (fabsf(den) > 1e-3f) {
				const float t = dot(d->stemP - in.tip, d->stemN) / den;
				if (t > 0.0f && fabsf(in.tip.y + in.dir.y * t - d->stemY0) > 0.02f) {
					d->stemDrag = d->liftCand;
					d->liftCand = 0;
				}
			}
		}
	}
	if (d->stemDrag) {
		if (!in.triggerDown || !stemOn[d->stemDrag - 1]) {
			d->stemDrag = 0;
			out.wristLiftChanged = true;
		} else {
			out.dragging = true;
			const float den = dot(in.dir, d->stemN);
			if (fabsf(den) > 1e-3f) {
				const float t = dot(d->stemP - in.tip, d->stemN) / den;
				if (t > 0.0f) {
					const float lift = clampf(d->stemLift0 + (in.tip.y + in.dir.y * t) - d->stemY0, kWristLiftMin, kWristLiftMax);
					(d->stemDrag == 1 ? d->wristMenuLift : d->wristMapLift) = lift;
				}
			}
		}
	}
	float cornerMargin[kUiPanelCount + 1];
	for (int i = 0; i < kUiPanelCount; i++)
		cornerMargin[i] = clampf(0.012f * panelDist[i], 0.004f, 0.012f) + 0.004f;
	// (0.96-0.98 : sans cadre — au poignet, le cinéma, un menu montré seul — l'équerre tout contre le coin)
	cornerMargin[kUiPanelCount] = in.screenOnWrist || in.cinemaOn || in.screenFrameless ? 0.006f : 0.095f * in.dispW;
	// (le grand bloc s'agrandit par les coins de son cadre, autour des personnages)
	if (frameVis)
		cornerMargin[kPanelParty] = clampf(0.012f * panelDist[kPanelParty], 0.004f, 0.012f) + blockThin + 0.004f;
	auto targetQuad = [&](int target) -> const Quad & {
		return target == Impl::kScreenTarget ? screenQuad : target == Impl::kWristMenuTarget ? menuQ : target == Impl::kWristNoticeTarget ? noticeQ : target == kPanelParty && frameVis ? frameQ : content[target];
	};
	auto targetMargin = [&](int target) {
		if (target == Impl::kScreenTarget)
			return cornerMargin[kUiPanelCount];
		if (target == Impl::kWristMenuTarget || target == Impl::kWristNoticeTarget)
			return 0.006f;
		const Quad &q = targetQuad(target);
		return fminf(cornerMargin[target], fmaxf(0.12f * fminf(q.hw, q.hh), 0.002f)); // (petite fenêtre, petit coin)
	};

	// Coin tenu : la fenêtre grandit ou rapetisse autour de son centre, le coin suit le doigt.
	if (d->resize != -1) {
		const Quad &q = targetQuad(d->resize);
		float m = targetMargin(d->resize), t, x, y;
		out.dragging = true;
		if (rayQuad(in.tip, in.dir, q, t, x, y)) {
			float dd = sqrtf(x * q.hw * x * q.hw + y * q.hh * y * q.hh);
			float cornerDist = sqrtf((q.hw + m) * (q.hw + m) + (q.hh + m) * (q.hh + m));
			if (dd > 0.01f && cornerDist > 0.01f && d->resizeRef > 0.05f) {
				float ratio = clampf(dd / d->resizeRef / cornerDist, 0.90f, 1.10f);
				if (d->resize == Impl::kScreenTarget) {
					out.screenResizing = true;
					out.screenZoom = ratio;
				} else if (d->resize == Impl::kWristMenuTarget || d->resize == Impl::kWristNoticeTarget || (d->resize == kPanelHelp && helpWrist)) {
					// (0.96) Les menus au poignet : une seule échelle pour tous, ils restent collés au poignet.
					d->wristMenuScale = clampf(d->wristMenuScale * ratio, kWristMenuMinScale, kWristMenuMaxScale);
				} else if (d->resize == kPanelAtlas && atlasWrist) {
					// (0.95) La carte au poignet : seule sa taille change, elle reste collée au poignet.
					d->wristMapHalfW = clampf(d->wristMapHalfW * ratio, kWristMapMinHalfW, kWristMapMaxHalfW);
				} else {
					UiPlacement &pl = placement[d->resize];
					pl.scale = clampf(pl.scale * ratio, 0.0004f, 0.02f);
					// (l'inventaire collé : tout le bloc grandit)
					if (d->resize != kPanelParty && Impl::isBlock(d->resize) && d->grouped())
						placement[kPanelParty].scale = clampf(placement[kPanelParty].scale * ratio, 0.0004f, 0.02f);
				}
			}
		}
	}

	for (int i = 0; i < kUiPanelCount; i++)
		d->shownC[i] = content[i].c;
	// Mode cinéma : le haut des fenêtres du jeu (sans la descente) ; elles descendent juste assez pour
	// passer sous le bord du bas de l'écran courbe.
	if (in.cinemaOn && !cineCustom) {
		float top = -10.0f;
		for (int i = 0; i < kPanelKeyboard; i++) {
			if (!visible[i] || (!cineDown[i] && !(d->grouped() && Impl::isBlock(i) && cineDown[kPanelParty])))
				continue;
			const Quad &q = content[i];
			for (int sx = -1; sx <= 1; sx++) { // (le haut d'une fenêtre plate sous les yeux : ses coins paraissent plus hauts)
				const Vec3 p = q.c + q.u * q.hh + q.r * (q.hw * (float)sx) - in.anchorPos;
				const float len = length(p);
				if (len > 1e-3f)
					top = fmaxf(top, asinf(clampf(p.y / len, -1.0f, 1.0f)));
			}
		}
		if (top > -9.0f)
			d->cinePitch = fmaxf(0.0f, top + d->cinePitch - (in.cinemaBottom - 0.04f));
	}

	bool tabHot = false; // le doigt est sur le bandeau du livre de sorts
	bool atlasHot = false; // … ou sur celui de l'atlas
	int invHot = -1;       // … ou sur une case de la fenêtre d'inventaire
	int hotButton = -1;    // … ou sur un bouton hors des fenêtres
	// --- 3. Que vise le doigt ? ---
	enum { kHitNone, kHitHandle, kHitPanel, kHitScreen, kHitCorner, kHitWrist, kHitButton, kHitIcon, kHitStem };
	int hitKind = kHitNone, hitIndex = -1;
	float bestT = 1e9f, hx = 0, hy = 0;
	// Repli : quand le doigt passe juste à côté d'une fenêtre, on prend la plus proche.
	int nearKind = kHitNone, nearIndex = -1;
	float nearExcess = 1e9f, nearT = 0, nearX = 0, nearY = 0;
	bool screenHitOk = false;
	float screenU01 = 0, screenV01 = 0, screenZ = 0;
	d->lastHotKey = d->hotKey;
	d->hotKey = -1;
	int cornerTarget = -1;
	float cornerSx = 1.0f, cornerSy = 1.0f, cornerK = 1.0f;
	if (in.aimValid && d->drag == -1 && d->resize == -1) {
		for (int k = 0; k < 2; k++) { // (1.2 : les tiges, un peu plus larges à viser qu'à voir)
			if (true || !stemOn[k] || d->stemDrag) // (1.4 : plus de tige à viser)
				continue;
			Quad h = stemQ[k];
			h.hw = 0.012f;
			float t, x, y;
			if (rayQuad(in.tip, in.dir, h, t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && t < bestT) {
				bestT = t;
				hitKind = kHitStem;
				hitIndex = k;
				hx = x;
				hy = y;
			}
		}
		for (int i = 0; i < kHandleCount; i++) {
			if (!handleShown(i))
				continue;
			float t, x, y;
			// Zone de prise un peu plus généreuse que la poignée dessinée
			bool upright = handle[i].hh > handle[i].hw;
			if (rayQuad(in.tip, in.dir, handle[i], t, x, y) && t < bestT && fabsf(x) <= (upright ? 1.35f : 1.15f) && fabsf(y) <= (upright ? 1.15f : 1.35f)) {
				bestT = t; hitKind = kHitHandle; hitIndex = i; hx = x; hy = y;
			}
		}
		for (int i = 0; i < kUiPanelCount; i++) {
			if (!visible[i])
				continue;
			float t, x, y;
			if (!rayQuad(in.tip, in.dir, content[i], t, x, y))
				continue;
			if (fabsf(x) <= 1.0f && fabsf(y) <= 1.0f) {
				if (t < bestT) {
					bestT = t; hitKind = kHitPanel; hitIndex = i; hx = x; hy = y;
				}
			} else {
				float e = fmaxf((fabsf(x) - 1.0f) * content[i].hw, (fabsf(y) - 1.0f) * content[i].hh);
				if (e < 0.05f * t && e < nearExcess) {
					nearExcess = e; nearKind = kHitPanel; nearIndex = i; nearT = t;
					nearX = clampf(x, -1.0f, 1.0f); nearY = clampf(y, -1.0f, 1.0f);
				}
			}
		}
		// L'engrenage et le menu du poignet
		for (int w = 0; w < 5; w++) {
			if (w == 0 ? !gearVisible : w == 1 ? !d->menuOpen : w == 2 ? !d->noticeOpen : w == 3 ? !palmVisible : !floppyVisible)
				continue;
			float t, x, y;
			if (rayQuad(in.tip, in.dir, w == 0 ? gearQ : w == 1 ? menuQ : w == 2 ? noticeQ : w == 3 ? palmQ : floppyQ, t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && t < bestT) {
				bestT = t; hitKind = kHitWrist; hitIndex = w; hx = x; hy = y;
			}
		}
		// (0.98) La bande de pierre du bras
		if (stripVisible) {
			float t, x, y;
			if (rayQuad(in.tip, in.dir, stripQ, t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && t < bestT) {
				bestT = t; hitKind = kHitIcon; hx = x; hy = y;
				hitIndex = (int)((x + 1.0f) * 0.5f * (float)Impl::kIconCount);
				hitIndex = hitIndex < 0 ? 0 : hitIndex >= Impl::kIconCount ? Impl::kIconCount - 1 : hitIndex;
			}
		}
		for (int b = 0; b < kBtnCount; b++) {
			float t, x, y;
			if (btnVis[b] && rayQuad(in.tip, in.dir, btnQ[b], t, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && t < bestT) {
				bestT = t; hitKind = kHitButton; hitIndex = b; hx = x; hy = y;
			}
		}
		// L'écran principal (la dalle du moniteur cathodique est bombée : on affine le point d'impact)
		if (!in.screenHidden) {
			Vec3 origin = rotate(screenInv, in.tip - in.screenPos);
			Vec3 dir = rotate(screenInv, in.dir);
			const float R = in.curveRadius;
			if (R > 0.05f && !in.crt && dir.z < -1e-4f) {
				// Mode cinéma : l'écran courbe, un cylindre vertical d'axe (0, y, R), le joueur dedans.
				const float A = atanf(in.dispW * 0.5f / R);
				const float ox = origin.x, oz = origin.z - R;
				const float a2 = dir.x * dir.x + dir.z * dir.z, b = 2.0f * (ox * dir.x + oz * dir.z), c = ox * ox + oz * oz - R * R;
				const float disc = b * b - 4.0f * a2 * c;
				if (a2 > 1e-8f && disc >= 0.0f) {
					const float t = (-b + sqrtf(disc)) / (2.0f * a2);
					const Vec3 hit = origin + dir * t;
					if (t > 0.0f) {
						const float ang = atan2f(hit.x, R - hit.z);
						float u = (ang / A + 1.0f) * 0.5f, v = 0.5f - hit.y / in.dispH;
						float e = fmaxf((fabsf(ang) - A) * R, fmaxf(-v, v - 1.0f) * in.dispH);
						screenU01 = clampf(u, 0.0f, 1.0f);
						screenV01 = clampf(v, 0.0f, 1.0f);
						screenZ = 0.0f;
						if (e <= 0.0f) {
							if (t < bestT) {
								bestT = t; hitKind = kHitScreen; hitIndex = 0;
							}
						} else if (e < 0.05f * t && e < nearExcess) {
							nearExcess = e; nearKind = kHitScreen; nearIndex = 0; nearT = t;
						}
						screenHitOk = true;
					}
				}
			} else if (dir.z < -1e-4f && origin.z > 0.0f) {
				float zPlane = 0.0f, t = 0.0f;
				Vec3 hit = origin;
				for (int it = 0; it < (in.crt ? 3 : 1); it++) {
					t = (zPlane - origin.z) / dir.z;
					hit = origin + dir * t;
					if (in.crt)
						zPlane = in.dispW * crtGlassZ(hit.x / in.dispW, hit.y / in.dispW);
				}
				float u = hit.x / in.dispW + 0.5f, v = 0.5f - hit.y / in.dispH;
				float e = fmaxf(fmaxf(-u, u - 1.0f) * in.dispW, fmaxf(-v, v - 1.0f) * in.dispH);
				screenU01 = clampf(u, 0.0f, 1.0f);
				screenV01 = clampf(v, 0.0f, 1.0f);
				screenZ = zPlane;
				if (e <= 0.0f) {
					if (t < bestT) {
						bestT = t; hitKind = kHitScreen; hitIndex = 0;
					}
				} else if (e < 0.05f * t && e < nearExcess) {
					nearExcess = e; nearKind = kHitScreen; nearIndex = 0; nearT = t;
				}
				screenHitOk = true;
			}
		}
		// Les coins
		{
			float cornerT = 1e9f, cornerBest = 1e9f;
			for (int i = 0; i <= kUiPanelCount; i++) {
				if (i < kUiPanelCount ? !visible[i] : (in.screenHidden || in.screenLocked))
					continue;
				if (frameVis && i != kPanelParty && Impl::isBlock(i))
					continue; // (les coins du bloc sont ceux de son cadre)
				const Quad &q = i < kUiPanelCount ? targetQuad(i) : screenQuad;
				float t, x, y;
				if (!rayQuad(in.tip, in.dir, q, t, x, y) || (fabsf(x) <= 1.0f && fabsf(y) <= 1.0f))
					continue; // à l'intérieur, les clics sont pour le jeu
				// (la zone de prise et l'équerre suivent la taille de la fenêtre)
				const float small = fminf(q.hw, q.hh);
				float m = targetMargin(i < kUiPanelCount ? i : Impl::kScreenTarget);
				float px = fabsf(x) * q.hw - (q.hw + m), py = fabsf(y) * q.hh - (q.hh + m);
				float e = sqrtf(px * px + py * py);
				if (e < fminf(0.045f * t, 0.5f * small + 0.012f) && e < cornerBest) {
					cornerBest = e; cornerT = t;
					cornerTarget = i < kUiPanelCount ? i : Impl::kScreenTarget;
					cornerSx = x < 0.0f ? -1.0f : 1.0f;
					cornerSy = y < 0.0f ? -1.0f : 1.0f;
					float dd = sqrtf(x * q.hw * x * q.hw + y * q.hh * y * q.hh);
					cornerK = dd / sqrtf((q.hw + m) * (q.hw + m) + (q.hh + m) * (q.hh + m));
				}
			}
			// (0.96) Les coins des menus au poignet.
			for (int k = 0; k < 2; k++) {
				if (k == 0 ? !menuWrist : !noticeWrist)
					continue;
				const int target = k == 0 ? Impl::kWristMenuTarget : Impl::kWristNoticeTarget;
				const Quad &q = k == 0 ? menuQ : noticeQ;
				float t, x, y;
				if (!rayQuad(in.tip, in.dir, q, t, x, y) || (fabsf(x) <= 1.0f && fabsf(y) <= 1.0f))
					continue;
				const float small = fminf(q.hw, q.hh);
				const float m = targetMargin(target);
				float px = fabsf(x) * q.hw - (q.hw + m), py = fabsf(y) * q.hh - (q.hh + m);
				float e = sqrtf(px * px + py * py);
				if (e < fminf(0.045f * t, 0.5f * small + 0.012f) && e < cornerBest) {
					cornerBest = e; cornerT = t;
					cornerTarget = target;
					cornerSx = x < 0.0f ? -1.0f : 1.0f;
					cornerSy = y < 0.0f ? -1.0f : 1.0f;
					float dd = sqrtf(x * q.hw * x * q.hw + y * q.hh * y * q.hh);
					cornerK = dd / sqrtf((q.hw + m) * (q.hw + m) + (q.hh + m) * (q.hh + m));
				}
			}
			// Une poignée garde la priorité ; une fenêtre placée devant le coin aussi.
			if (cornerTarget != -1 && hitKind != kHitHandle && (hitKind == kHitNone || cornerT < bestT - 0.01f)) {
				hitKind = kHitCorner;
				bestT = cornerT;
			} else {
				cornerTarget = -1;
			}
		}
		if (hitKind == kHitNone && nearKind != kHitNone) {
			hitKind = nearKind; hitIndex = nearIndex; bestT = nearT; hx = nearX; hy = nearY;
		}
	}

	float handleGlow[kUiPanelCount + 1];
	for (int i = 0; i < kHandleCount; i++)
		handleGlow[i] = 0.0f;
	if (d->drag != -1)
		handleGlow[d->drag == Impl::kScreenTarget ? kHandleScreen : d->drag] = 1.0f;
	out.pointerLong = hitKind != kHitScreen && hitKind != kHitPanel && hitKind != kHitWrist && hitKind != kHitButton;
	// Une touche du clavier enfoncée (au doigt pointé ou du bout du doigt)
	auto pressKey = [&](int idx) {
		if (idx < 0 || idx >= (int)d->keys.size())
			return;
		const Key &key = d->keys[idx];
		out.clicked = true;
		d->pressKey = idx;
		d->pressFlash = 0.15f;
		if (key.action == -1) {
			d->shift = !d->shift;
			d->kbDirty = true;
		} else if (key.action != kUiActionNone) {
			out.action = key.action;
		} else if (d->naming && key.key) {
			// Le nom d'un nouveau profil de manettes
			const unsigned c = key.key;
			if (c == 13 || c == 27) {
				if (c == 13) {
					std::string nm = d->nameText;
					while (!nm.empty() && nm.back() == ' ')
						nm.pop_back();
					if (nm.empty())
						nm = "Profil " + std::to_string(d->profiles.size());
					uint8_t fns[kSlotCount];
					memcpy(fns, d->draft, kSlotCount);
					addProfile(nm, fns);
					selectProfile(nm.substr(0, 18));
					out.layoutChanged = true;
				}
				d->naming = false;
				out.action = kUiActionCloseKeyboard;
			} else if (c == 8) {
				if (!d->nameText.empty())
					d->nameText.pop_back();
			} else if (c >= 32 && c < 127 && d->nameText.size() < 18) {
				const bool letter = c >= 'a' && c <= 'z';
				d->nameText += (char)(letter && d->shift ? c - 32 : c);
				if (d->shift) {
					d->shift = false;
					d->kbDirty = true;
				}
			}
			d->editDirty = true;
		} else if (key.key && out.keyCount < 4) {
			bool letter = key.key >= 'a' && key.key <= 'z';
			out.keys[out.keyCount] = key.key;
			out.keyMods[out.keyCount] = (letter && d->shift) ? kUiModShift : 0;
			out.keyCount++;
			if (d->shift) {
				d->shift = false;
				d->kbDirty = true;
			}
		}
	};
	// Du bout du doigt : l'index qui traverse la surface du clavier enfonce la touche dessous ; il faut
	// le ressortir (2 cm) pour taper la suivante.
	for (int h = 0; h < 2; h++) {
		bool near = false;
		if (in.pokeValid[h] && visible[kPanelKeyboard] && d->drag == -1) {
			const Quad &q = content[kPanelKeyboard];
			const Vec3 n = cross(q.r, q.u);
			const float side = dot(in.anchorPos - q.c, n) >= 0.0f ? 1.0f : -1.0f;
			const Vec3 rel = in.poke[h] - q.c;
			const float dist = side * dot(rel, n), x = dot(rel, q.r) / q.hw, y = dot(rel, q.u) / q.hh;
			if (fabsf(x) <= 1.0f && fabsf(y) <= 1.0f && dist > -0.06f && dist < 0.10f) {
				near = true;
				if (dist > 0.02f) {
					d->pokeArmed[h] = true;
				} else if (dist < 0.006f && d->pokeArmed[h]) {
					d->pokeArmed[h] = false;
					const float u = (x + 1.0f) * 0.5f, v = (1.0f - y) * 0.5f;
					const int col = (int)(u * (float)kCols), row = (int)(v * (float)kKbH / (float)kCellH);
					for (size_t k = 0; k < d->keys.size(); k++) {
						const Key &key = d->keys[k];
						if (key.row == row && col >= key.col && col < key.col + key.span) {
							pressKey((int)k);
							out.pokeHand = h;
							break;
						}
					}
				}
			}
		}
		if (!near)
			d->pokeArmed[h] = true;
	}
	// Ce qu'une gâchette maintenue déplacerait (voir update).
	d->lastHoldable = false;
	if (in.aimValid && d->drag == -1 && d->resize == -1 && ((hitKind == kHitPanel && hitIndex >= 0 && hitIndex < kUiPanelCount && !(hitIndex == kPanelAtlas && atlasWrist) && !(hitIndex == kPanelHelp && helpWrist)) || (hitKind == kHitScreen && !in.screenHidden && !in.screenLocked && !in.screenOnWrist))) {
		const Vec3 p = in.tip + in.dir * bestT;
		d->lastHoldable = true;
		d->lastHoldTarget = hitKind == kHitScreen ? Impl::kScreenTarget : hitIndex;
		d->lastHoldT = bestT;
		d->lastHoldOffset = (hitKind == kHitScreen ? in.screenPos : content[hitIndex].c) - p;
	}

	// (1.4) La gâchette appuyée sur une fenêtre du poignet : peut-être pour la monter ou la descendre.
	if (in.triggerPressed && !d->stemDrag) {
		int k = -1;
		const Quad *wq = nullptr;
		if (hitKind == kHitWrist && hitIndex == 1 && stemOn[0]) {
			k = 0;
			wq = &menuQ;
		} else if (hitKind == kHitWrist && hitIndex == 2 && stemOn[0]) {
			k = 0;
			wq = &noticeQ;
		} else if (hitKind == kHitPanel && hitIndex == kPanelHelp && helpWrist && stemOn[0]) {
			k = 0;
			wq = &content[kPanelHelp];
		} else if (hitKind == kHitPanel && hitIndex == kPanelAtlas && stemOn[1]) {
			k = 1;
			wq = &content[kPanelAtlas];
		}
		if (wq) {
			d->liftCand = k + 1;
			d->stemP = wq->c;
			d->stemN = normalize(cross(wq->r, wq->u));
			const float den = dot(in.dir, d->stemN);
			const float t = fabsf(den) > 1e-3f ? dot(d->stemP - in.tip, d->stemN) / den : 0.0f;
			d->stemY0 = in.tip.y + in.dir.y * t;
			d->stemLift0 = k == 0 ? d->wristMenuLift : d->wristMapLift;
		}
	}
	if (hitKind == kHitScreen && screenHitOk) {
		out.pointerValid = true;
		out.buttonsToGame = true;
		out.hitValid = true;
		out.hitRadius = 0.0f;
		float rowY = screenV01 * (in.cropH + in.bandH);
		if (in.bandH > 0.0f && rowY > in.cropH) {
			// La bande collée sous la vue : la ligne de messages, ou la boîte de dialogue agrandie.
			out.gu = (in.bandRect[0] + in.bandRect[2] * screenU01) / 320.0f;
			out.gv = (in.bandRect[1] + (rowY - in.cropH) * in.bandRect[3] / in.bandH) / 200.0f;
		} else {
			out.gu = (in.cropX + in.cropW * screenU01) / 320.0f;
			out.gv = (in.cropY + rowY) / 200.0f;
		}
		Vec3 local{(screenU01 - 0.5f) * in.dispW, (0.5f - screenV01) * in.dispH, screenZ + 0.004f};
		Vec3 right{1, 0, 0};
		if (in.curveRadius > 0.05f && !in.crt) {
			const float R = in.curveRadius, ang = (screenU01 * 2.0f - 1.0f) * atanf(in.dispW * 0.5f / R);
			local = cinemaPoint(R, ang, (0.5f - screenV01) * in.dispH) + Vec3{-sinf(ang), 0, cosf(ang)} * 0.004f;
			right = {cosf(ang), 0, sinf(ang)};
		}
		out.hit = rotate(in.screenRot, local) + in.screenPos;
		out.hitRight = rotate(in.screenRot, right);
		out.hitUp = rotate(in.screenRot, Vec3{0, 1, 0});
		out.hitPixel = in.cropW > 0.0f ? in.dispW / in.cropW : 0.0f;
	} else if (hitKind == kHitHandle) {
		handleGlow[hitIndex] = 0.7f;
		const Quad &hq = handle[hitIndex];
		Vec3 p = in.tip + in.dir * bestT;
		out.hitValid = true;
		out.hit = p;
		out.hitRight = hq.r;
		out.hitUp = hq.u;
		out.hitRadius = 0.016f * bestT;
		if (in.triggerPressed) {
			d->drag = hitIndex == kHandleScreen ? Impl::kScreenTarget : hitIndex;
			d->grabDist = bestT;
			d->grabOffset = (hitIndex == kHandleScreen ? in.screenPos : content[hitIndex].c) - p;
			handleGlow[hitIndex] = 1.0f;
			out.grabbed = true;
			out.dragging = true;
			if (d->drag == Impl::kScreenTarget) {
				out.screenDragging = true;
				out.screenCenter = in.screenPos;
			}
		}
	} else if (hitKind == kHitCorner) {
		const Quad &q = targetQuad(cornerTarget);
		out.hitValid = true;
		out.hit = in.tip + in.dir * bestT;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.012f * bestT;
		if (in.triggerPressed) {
			d->resize = cornerTarget;
			d->resizeSx = cornerSx;
			d->resizeSy = cornerSy;
			d->resizeRef = clampf(cornerK, 0.3f, 3.0f);
			out.grabbed = true;
			out.dragging = true;
		}
	} else if (hitKind == kHitStem) {
		const Quad &q = stemQ[hitIndex];
		out.hitValid = true;
		out.hit = q.c + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.002f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.008f * bestT;
		if (in.triggerPressed) {
			d->stemDrag = hitIndex + 1;
			d->stemP = q.c;
			d->stemN = normalize(cross(q.r, q.u));
			d->stemY0 = out.hit.y;
			d->stemLift0 = hitIndex == 0 ? d->wristMenuLift : d->wristMapLift;
			out.grabbed = true;
			out.dragging = true;
		}
	} else if (hitKind == kHitButton) {
		const Quad &q = btnQ[hitIndex];
		out.hitValid = true;
		out.hit = q.c + q.r * (hx * q.hw) + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.001f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.010f * bestT;
		hotButton = hitIndex;
		if (in.triggerPressed) {
			out.clicked = true;
			if (hitIndex == kBtnExpand) {
				Composite &cc = d->comp[kCompInv];
				const int oldH = cc.h;
				d->invExpanded = !d->invExpanded;
				cc.key = -1;
				d->composeInv(in);
				UiPlacement &pl = placement[kPanelInventory];
				const float dh = (float)(cc.h - oldH) * pixelAspect(kPanelInventory) * pl.scale * 0.5f;
				if (d->splitWins()) // (fenêtre seule : elle s'ouvre vers le haut, le bas reste en place)
					pl.b = clampf(pl.b + atan2f(dh, pl.c), -1.35f, 1.35f);
				out.layoutChanged = true;
			} else if (hitIndex == kBtnSort) {
				out.invSort = true;
			} else if (hitIndex == kBtnUp || hitIndex == kBtnDown) {
				const int row = d->invRow + (hitIndex == kBtnUp ? -1 : 1);
				if (row >= 0 && row <= 5) {
					d->invRow = row;
					d->comp[kCompInv].key = -1;
				}
			}
		}
	} else if (hitKind == kHitIcon) {
		// (0.96) Une icône du poignet : l'atlas ouvre la carte (flottante ou au poignet) ; la lampe, la
		// boussole et la bourse reçoivent le clic du jeu, comme dans la colonne.
		const Quad &q = stripQ;
		out.hitValid = true;
		out.hit = q.c + q.r * (hx * q.hw) + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.001f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.010f * bestT;
		if (hitIndex == Impl::kIconAtlas && in.map && in.map->available) {
			if (in.triggerPressed) {
				out.action = kUiActionToggleAtlas;
				out.clicked = true;
			}
		} else {
			// (le point visé dans la case, ramené à la colonne du jeu)
			int h = 0;
			const int y0 = Impl::stripRows(hitIndex, h), top = (Impl::kStripCell - h) / 2;
			const float cx = ((hx + 1.0f) * 0.5f * (float)Impl::kIconCount - (float)hitIndex) * (float)Impl::kStripCell;
			const float cy = clampf((1.0f - hy) * 0.5f * (float)Impl::kStripCell - (float)top, 0.0f, (float)h - 0.5f);
			out.pointerValid = true;
			out.buttonsToGame = true;
			out.gu = clampf((288.0f + cx) / 320.0f, 0.0f, 0.999f);
			out.gv = clampf(((float)y0 + cy) / 200.0f, 0.0f, 0.999f);
			// (1.0 : pas de flèche du jeu sur les icônes, le pointeur de la manette suffit)
			out.hitPixel = 0.0f;
		}
	} else if (hitKind == kHitWrist) {
		const Quad &q = hitIndex == 0 ? gearQ : hitIndex == 1 ? menuQ : hitIndex == 2 ? noticeQ : hitIndex == 3 ? palmQ : floppyQ;
		out.hitValid = true;
		out.hit = q.c + q.r * (hx * q.hw) + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.001f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.010f * bestT;
		if (hitIndex == 4) {
			// La disquette (0.97) : un clic, une sauvegarde rapide (au relâchement) ; tenue 2 s, le
			// chargement de la plus récente (voir plus bas).
			if (in.triggerPressed) {
				d->floppyHold = true;
				d->floppyFired = false;
				d->floppyHeldT = 0.0f;
				out.clicked = true;
			}
		} else if (hitIndex == 3) {
			// Le repos : le bouton ZZZ du jeu
			if (in.triggerPressed) {
				out.restClick = true;
				out.clicked = true;
			}
		} else if (hitIndex == 2 && (d->noticeKind == 2 || d->noticeKind == 3)) {
			// Mode développeur : les boutons de la liste ou du rapport
			if (in.triggerPressed) {
				out.clicked = true;
				const float py = (1.0f - hy) * 0.5f * (float)d->noticeH();
				if (py < 38.0f && !noticeWrist) {
					// le titre : la fenêtre se déplace tant que la gâchette est tenue
					d->noticeDrag = true;
					d->noticeDragDist = bestT;
					d->noticeDragOff = out.hit - d->noticePos;
				} else {
					d->devClick((hx + 1.0f) * 0.5f * (float)kNoticeW, py, out);
				}
			}
		} else if (hitIndex == 2) {
			// Le rappel : un clic n'importe où le ferme
			if (in.triggerPressed) {
				d->noticeOpen = false;
				out.clicked = true;
			}
		} else if (hitIndex == 0) {
			if (in.triggerPressed && (in.gearOk || d->menuOpen)) {
				// L'engrenage : le menu du jeu (sauvegarder, charger, et les réglages VR).
				out.action = kUiActionGameMenu;
				out.gearMenuOpened = true;
				out.clicked = true;
			} else if (in.triggerPressed) {
				// (0.98) Sans menu du jeu (l'introduction, une scène) : les réglages VR directement.
				d->menuOpen = true;
				d->menuPage = 0;
				d->menuAhead = true;
				d->menuDirty = true;
				out.gearMenuOpened = true;
				out.clicked = true;
			}
		} else {
			const int rows = d->menuRows();
			int hotRow = (int)((1.0f - hy) * 0.5f * (float)d->menuH()) / kMenuRowH;
			hotRow = hotRow < 0 ? 0 : hotRow >= rows ? -1 : hotRow; // (les remerciements : rien)
			d->menuHot = hotRow;
			const int row = hotRow < 0 ? -1 : d->menuItem(hotRow);
			if (in.triggerPressed && row >= 1) {
				out.clicked = true;
				UiComfort &c = d->comfort;
				if (row == 11 || row == 29 || row == 30 || row == 39) {
					// Le sous-menu du confort, et le retour aux réglages ; (1.5) la page « Poignet », et le retour au confort
					d->menuPage = row == 11 || row == 39 ? 1 : row == 30 ? 2 : 0;
					d->menuHot = -1;
					d->menuDirty = true;
				} else if (row >= 31 && row <= 38) {
					// (1.5) moins sur la moitié gauche du bouton, plus sur la droite : 1 cm, 5°
					const float px = (hx + 1.0f) * 0.5f * (float)kMenuW;
					const float dir = px < (196.0f + (float)(kMenuW - 12)) * 0.5f ? -1.0f : 1.0f;
					const int k = row >= 35 ? 1 : 0, a = (row - 31) % 4;
					WristAdjust w = d->wristAdj[k];
					if (a == 0)
						w.x += 0.01f * dir;
					else if (a == 2)
						w.z += 0.01f * dir;
					else if (a == 3)
						w.yawDeg += 5.0f * dir;
					if (a == 1) {
						float &lift = k ? d->wristMapLift : d->wristMenuLift;
						lift = clampf(lift + 0.01f * dir, kWristLiftMin, kWristLiftMax);
					} else {
						w.x = clampf(w.x, -0.30f, 0.30f);
						w.z = clampf(w.z, -0.30f, 0.30f);
						w.yawDeg = clampf(w.yawDeg, -90.0f, 90.0f);
						d->wristAdj[k] = w;
					}
					out.wristLiftChanged = true; // (gardés)
					d->menuDirty = true;
				} else if (row >= 21 && row <= 28) {
					if (row == 21)
						c.vignette = (c.vignette + 1) % 3;
					else if (row == 22)
						c.step = (c.step + 1) % 3;
					else if (row == 23)
						c.haptics = (c.haptics + 1) % 4;
					else if (row == 24) {
						// (moins sur la moitié gauche du bouton, plus sur la droite)
						const float px = (hx + 1.0f) * 0.5f * (float)kMenuW;
						const int dir = px < (196.0f + (float)(kMenuW - 12)) * 0.5f ? -1 : 1;
						c.brightness = c.brightness + dir < 0 ? 0 : c.brightness + dir >= kBrightnessSteps ? kBrightnessSteps - 1 : c.brightness + dir;
					} else if (row == 26)
						c.presencePause = !c.presencePause;
					else if (row == 27)
						c.spatialAudio = !c.spatialAudio;
					if (row == 28) {
						out.action = kUiActionToggleHanded; // (0.96 : droitier ou gaucher)
					} else if (row == 25) {
						out.action = kUiActionCalibrateHeight;
						d->calibratedAt = in.time;
						d->calibratedShown = true;
					} else {
						out.action = kUiActionComfortChanged;
					}
					d->menuDirty = true;
				} else if (row == 1) {
					out.action = kUiActionToggleDungeon; // le mode VR suivant
				} else if (row == 2) {
					out.action = d->dungeonMode ? kUiActionToggleHud : kUiActionCycleView;
				} else if (row == 3) {
					out.action = kUiActionCycleCinema;
				} else if (row == 4) {
					out.action = kUiActionToggleCinemaIntro;
				} else if (row == 10) {
					out.action = kUiActionToggleMapClassic;
				} else if (row == 5) {
					out.action = kUiActionToggleHelp;
					d->menuOpen = false;
				} else if (row == 8 || row == 9) {
					// Mode développeur : la liste de contrôle, ou un rapport, devant le joueur.
					d->noticeKind = row == 8 ? 2 : 3;
					d->noticeDirty = true;
					d->noticeOpen = true;
					d->noticeAhead = true;
					d->menuOpen = false;
				} else if (row == 6) {
					// Crédits et prérequis : un petit mot devant le joueur, un clic le ferme.
					d->noticeKind = 1;
					d->noticeDirty = true;
					d->noticeOpen = true;
					d->noticeAhead = true;
					d->menuOpen = false;
				} else {
					d->menuOpen = false;
				}
			}
		}
	} else if (hitKind == kHitPanel) {
		const Quad &q = content[hitIndex];
		out.hitValid = true;
		out.hit = q.c + q.r * (hx * q.hw) + q.u * (hy * q.hh) + cross(q.r, q.u) * 0.001f;
		out.hitRight = q.r;
		out.hitUp = q.u;
		out.hitRadius = 0.010f * bestT;
		float u = (hx + 1.0f) * 0.5f, v = (1.0f - hy) * 0.5f;
		if (hitIndex == kPanelHelp && in.chooserOpen) {
			// Choix de la vue : un des deux grands boutons.
			int px = (int)(u * (float)kHelpW), py = (int)(v * (float)kChooserH);
			for (int b = 0; b < 3; b++)
				if (px >= kChooseX[b][0] && px < kChooseX[b][1] && py >= kChooseY0 && py < kChooseY1)
					d->chooserHot = b;
			// La langue : 10, 11, 12 (anglais, français, allemand) ; la fenêtre reste ouverte.
			for (int b = 0; b < 3; b++)
				if (px >= kLangX[b][0] && px < kLangX[b][1] && py >= kLangY0 && py < kLangY1)
					d->chooserHot = 10 + b;
			if (in.triggerPressed && d->chooserHot >= 10) {
				out.action = kUiActionChooseLanguage;
				out.language = d->chooserHot - 10;
				out.clicked = true;
			} else if (in.triggerPressed && d->chooserHot >= 0) {
				out.action = d->chooserHot == 0 ? kUiActionChooseClassic : d->chooserHot == 1 ? kUiActionChooseMixed : kUiActionChooseImmersive;
				out.clicked = true;
			}
		} else if (hitIndex == kPanelHelp && d->helpMode == 0) {
			// L'aide : Modifier (la fenêtre des boutons), Fermer.
			const int px = (int)(u * (float)kHelpW), py = (int)(v * (float)kHelpH);
			for (int k = 0; k < 2; k++)
				if (px >= kHelpBtnX[k][0] && px < kHelpBtnX[k][1] && py >= kHelpBtnY0 && py < kHelpBtnY1)
					d->helpHot = k;
			if (in.triggerPressed && d->helpHot >= 0) {
				out.clicked = true;
				if (d->helpHot == 0) {
					d->helpMode = 1;
					d->editDirty = true;
				} else {
					out.action = kUiActionCloseHelp;
				}
			}
		} else if (hitIndex == kPanelHelp) {
			const int zone = editorZone((int)(u * (float)kHelpW), (int)(v * (float)kHelpH));
			d->editHot = zone;
			if (in.triggerPressed && zone >= 0) {
				out.clicked = true;
				const int n = (int)d->profiles.size();
				auto endNaming = [&]() {
					if (d->naming) {
						d->naming = false;
						out.action = kUiActionCloseKeyboard;
					}
				};
				if (zone <= 1) {
					endNaming();
					d->selectProfileIndex((d->activeProfile + (zone ? 1 : n - 1)) % n);
					out.layoutChanged = true; // (le profil choisi est retenu)
				} else if (zone >= 10 && zone < 30) {
					const int sl = zone % 10;
					d->draft[sl] = (uint8_t)((d->draft[sl] + (zone >= 20 ? kFnCount - 1 : 1)) % kFnCount);
					d->helpDirty = d->editDirty = true;
				} else if (zone == 30) {
					if (d->activeProfile > 0 && d->draftChanged()) {
						memcpy(d->profiles[d->activeProfile].fn, d->draft, kSlotCount);
						d->helpDirty = d->editDirty = true;
						out.layoutChanged = true;
					}
				} else if (zone == 31) {
					d->naming = true;
					d->namingKbSeen = false;
					d->nameText.clear();
					d->editDirty = true;
					out.action = kUiActionOpenKeyboard;
				} else if (zone == 32) {
					if (d->activeProfile > 0) {
						endNaming();
						d->profiles.erase(d->profiles.begin() + d->activeProfile);
						d->selectProfileIndex(0);
						out.layoutChanged = true;
					}
				} else {
					endNaming();
					d->helpMode = 0;
					d->helpDirty = true;
				}
			}
		} else if (hitIndex == kPanelKeyboard) {
			int col = (int)(u * (float)kCols), row = (int)(v * (float)kKbH / (float)kCellH);
			for (size_t k = 0; k < d->keys.size(); k++) {
				const Key &key = d->keys[k];
				if (key.row == row && col >= key.col && col < key.col + key.span)
					d->hotKey = (int)k;
			}
			// (0.91) Un léger tic dans la main qui vise, quand la touche visée change
			if (d->hotKey >= 0 && d->hotKey != d->lastHotKey)
				out.keyTick = true;
			if (d->hotKey >= 0 && in.triggerPressed)
				pressKey(d->hotKey);
		} else {
			if (false) {
				// Le bandeau : ouvrir ou replier le livre de sorts. Le bas de la fenêtre (les messages)
				// ne bouge pas.
				tabHot = true;
				if (in.triggerPressed) {
					Composite &c = d->comp[kCompSpells];
					const int oldH = c.h;
					d->spellsCollapsed = !d->spellsCollapsed;
					c.key = -1;
					d->compose(kCompSpells, in);
					UiPlacement &pl = placement[kPanelSpells];
					float dh = (float)(c.h - oldH) * pixelAspect(kPanelSpells) * pl.scale * 0.5f;
					pl.b += atan2f(dh, pl.c);
					out.clicked = true;
					out.layoutChanged = true;
				}
			} else if (hitIndex == kPanelAtlas) {
				// La case « Fermer » de la page de l'atlas.
				const float ax = u * (float)kAtlasW, ay = v * (float)kAtlasH;
				if (in.atlasLive) {
					// L'atlas du jeu dans la fenêtre : ses flèches et EXIT, cliqués comme dans le jeu.
					out.pointerValid = true;
					out.buttonsToGame = true;
					out.gu = clampf(ax / (float)kAtlasW, 0.0f, 0.999f);
					out.gv = clampf(ay / (float)kAtlasH, 0.0f, 0.999f);
					out.hitPixel = 2.0f * q.hw / 320.0f;
				} else if (ax >= kAtlasCloseX0 && ax < kAtlasCloseX1 && ay >= kAtlasCloseY0 && ay < kAtlasCloseY1) {
					atlasHot = true;
					if (in.triggerPressed) {
						out.action = kUiActionToggleAtlas;
						out.clicked = true;
					}
				} else if (ax >= 462.0f && ax < 546.0f && ay >= 350.0f && ay < 400.0f && in.triggerPressed) {
					// Les flèches : les cartes des autres niveaux, dans l'atlas du jeu lui-même (il les
					// recharge) ; il s'ouvre sur l'écran, déjà tourné d'une page.
					out.action = ax < 504.0f ? kUiActionAtlasPrev : kUiActionAtlasNext;
					out.clicked = true;
				}
			} else if (hitIndex == kPanelInventory && in.invRgb) {
				// La fenêtre d'inventaire de l'application : une case, le bouton qui déplie, le tri.
				const Composite &c = d->comp[kCompInv];
				const float cx = u * (float)c.w, cy = v * (float)c.h;
				// Le curseur du jeu (l'objet tenu) se dessine ici aussi ; le pointeur du jeu attend sur sa
				// propre bande d'objets, sans clic.
				out.pointerValid = true;
				out.buttonsToGame = false;
				out.gu = 160.0f / 320.0f;
				out.gv = 189.0f / 200.0f;
				out.hitPixel = c.w > 0 ? 2.0f * q.hw / (float)c.w : 0.0f;
				if (cx < 176.0f && cy >= 0.0f && cy < (float)c.h)
					invHot = ((int)cy / 22 + (d->invExpanded ? 0 : d->invRow)) * 8 + (int)cx / 22;
				if (invHot >= 0 && in.triggerPressed) {
					out.invSlot = invHot;
					out.clicked = true;
				}
			} else if (d->compOf(hitIndex) >= 0) {
				// Fenêtre recomposée : retrouver le morceau visé, et l'endroit du jeu qu'il montre.
				const Composite &c = d->comp[d->compOf(hitIndex)];
				// (au bord exact d'une fenêtre : dans son dernier pixel)
				float cx = clampf(u * (float)c.w, 0.0f, (float)c.w - 0.001f), cy = clampf(v * (float)c.h, 0.0f, (float)c.h - 0.001f);
				for (const Piece &pc : c.pieces) {
					if (!pc.contains(cx, cy))
						continue;
					if (pc.sx == 288 && in.compassBlank) // fenêtre éteinte : aucun clic
						break;
					out.pointerValid = true;
					out.buttonsToGame = true;
					out.gu = ((float)pc.sx + (cx - (float)pc.dx) * (float)pc.sw / (float)pc.dw) / 320.0f;
					out.gv = ((float)pc.sy + (cy - (float)pc.dy) * (float)pc.sh / (float)pc.dh) / 200.0f;
					out.hitPixel = 2.0f * q.hw / (float)c.w * (float)pc.dw / (float)(pc.sw > 0 ? pc.sw : 1);
					// L'icône de l'atlas (le livre ouvert, sous la boussole) ouvre la fenêtre de l'atlas,
					// à la place de la page plein écran du jeu.
					if (pc.sx == 288 && in.map && in.map->available && !d->mapClassic) {
						const float gx = out.gu * 320.0f, gy = out.gv * 200.0f;
						if (gx >= 289.0f && gx < 319.0f && gy >= 31.0f && gy < 52.0f) {
							out.buttonsToGame = false;
							if (in.triggerPressed) {
								out.action = kUiActionToggleAtlas;
								out.clicked = true;
							}
						}
					}
					break;
				}
			} else {
				const Source &src = kSources[hitIndex];
				out.pointerValid = true;
				out.buttonsToGame = true;
				out.gu = (src.x + u * src.w) / 320.0f;
				out.gv = (src.y + v * src.h) / 200.0f;
				out.hitPixel = src.w > 0 ? 2.0f * q.hw / (float)src.w : 0.0f;
			}
		}
	}

	// (0.98) Où le curseur du jeu va (la bande ne se relève pas quand il est dans la colonne)
	if (out.pointerValid) {
		d->cursorU = out.gu;
		d->cursorV = out.gv;
	}
	// (0.97) La disquette tenue : relâchée avant 2 s, une sauvegarde rapide ; à 2 s, le chargement rapide
	// (une fois ; le relâchement ensuite ne fait rien).
	if (d->floppyHold) {
		if (!in.triggerDown || !floppyVisible) {
			if (!d->floppyFired && floppyVisible)
				out.action = kUiActionQuickSave;
			d->floppyHold = false;
		} else if (!d->floppyFired) {
			d->floppyHeldT += in.dt;
			out.floppyHold = clampf(d->floppyHeldT / 2.0f, 0.0f, 1.0f);
			if (d->floppyHeldT >= 2.0f) {
				d->floppyFired = true;
				out.action = kUiActionQuickLoad;
			}
		}
	}
	if (invHot != d->invHot) {
		d->invHot = invHot;
		d->comp[kCompInv].key = -1;
	}
	if (atlasHot != d->atlasTabHot) {
		d->atlasTabHot = atlasHot;
		d->atlasKey = -1;
	}
	if (tabHot != d->spellTabHot) {
		d->spellTabHot = tabHot;
		d->comp[kCompSpells].key = -1;
	}

	// --- 4. Ce que la scène doit dessiner ---
	int np = 0, nh = 0;
	for (int i = 0; i < kUiPanelCount; i++) {
		if (!visible[i])
			continue;
		const Quad &q = content[i];
		const Source &src = kSources[i];
		if (np < SceneState::kMaxPanels - 3) {
			SceneState::Panel &p = scene.panels[np++];
			p = SceneState::Panel();
			p.visible = true;
			p.center = q.c;
			p.right = q.r;
			p.up = q.u;
			p.halfW = q.hw;
			p.halfH = q.hh;
			p.border = clampf(0.0035f * panelDist[i], 0.0015f, 0.004f); // (une ligne sombre, comme le jeu)
			// (dans le grand bloc, un filet : le cadre est celui du bloc ; l'inventaire ouvert a le sien)
			if (frameVis && Impl::isBlock(i) && !(i == kPanelInventory && d->invExpanded))
				p.border = blockThin;
			if (i == kPanelSpells && !d->classicBar()) {
				p.border = 0.0f; // (0.99 : le parchemin découpé, sans cadre)
				p.cutout = true;
			}
			if (i == kPanelParty && d->partyCut) {
				p.border = 0.0f; // (1.3 : les cases des personnages découpées, sans cadre)
				p.cutout = true;
			}
			if (i == kPanelInventory && d->invExpanded)
				p.layer = 1; // (ouvert, il passe par-dessus les fenêtres voisines)
			if (i == kPanelHelp && in.chooserOpen) {
				p.texture = d->chooserTex;
				p.texW = kHelpW;
				p.texH = kChooserH;
				if (d->chooserHot >= 0) {
					p.hotOutline = true;
					const bool lg = d->chooserHot >= 10;
					const int *xs = lg ? kLangX[d->chooserHot - 10] : kChooseX[d->chooserHot];
					p.hot[0] = (float)xs[0] / (float)kHelpW;
					p.hot[1] = (float)(lg ? kLangY0 : kChooseY0) / (float)kChooserH;
					p.hot[2] = (float)xs[1] / (float)kHelpW;
					p.hot[3] = (float)(lg ? kLangY1 : kChooseY1) / (float)kChooserH;
				}
			} else if (i == kPanelHelp) {
				p.texture = d->helpMode == 1 && d->editTex ? d->editTex : d->helpTex;
				p.texW = kHelpW;
				p.texH = kHelpH;
				// Le bouton visé, encadré
				int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
				if (d->helpMode == 0 && d->helpHot >= 0) {
					x0 = kHelpBtnX[d->helpHot][0]; x1 = kHelpBtnX[d->helpHot][1]; y0 = kHelpBtnY0; y1 = kHelpBtnY1;
				} else if (d->helpMode == 1 && d->editHot >= 0) {
					const int z = d->editHot;
					if (z <= 1) {
						x0 = kEditArrowX[z][0]; x1 = kEditArrowX[z][1]; y0 = kEditProfY0; y1 = kEditProfY1;
					} else if (z < 30) {
						x0 = z >= 20 ? kEditValX0 : kEditValX0 + 44; x1 = z >= 20 ? kEditValX0 + 44 : kEditValX1;
						y0 = kEditRowY0 + (z % 10) * kEditRowH + 3; y1 = y0 + kEditRowH - 6;
					} else {
						x0 = kEditBtnX[z - 30][0]; x1 = kEditBtnX[z - 30][1]; y0 = kEditBtnY0; y1 = kEditBtnY1;
					}
				}
				if (x1 > x0) {
					p.hotOutline = true;
					p.hot[0] = (float)x0 / kHelpW;
					p.hot[1] = (float)y0 / kHelpH;
					p.hot[2] = (float)x1 / kHelpW;
					p.hot[3] = (float)y1 / kHelpH;
				}
			} else if (i == kPanelKeyboard) {
				p.texture = d->kbTex;
				p.texW = kKbW;
				p.texH = kKbH;
				int k = d->pressFlash > 0.0f ? d->pressKey : d->hotKey;
				if (k >= 0) {
					const Key &key = d->keys[k];
					p.hotKey = true;
					p.hot[0] = (float)(key.col * kCellW) / (float)kKbW;
					p.hot[1] = (float)(key.row * kCellH) / (float)kKbH;
					p.hot[2] = (float)((key.col + key.span) * kCellW) / (float)kKbW;
					p.hot[3] = (float)((key.row + 1) * kCellH) / (float)kKbH;
				}
			} else if (d->compOf(i) >= 0) {
				const Composite &c = d->comp[d->compOf(i)];
				p.texture = c.tex;
				p.texW = c.texW;
				p.texH = c.texH;
				p.u0 = 0.0f;
				p.v0 = 0.0f;
				p.u1 = (float)c.w / (float)c.texW;
				p.v1 = (float)c.h / (float)c.texH;
				// Le personnage choisi pour les boutons d'attaque et de magie : son portrait encadré.
				// (pas pendant que la zone de texte du jeu s'agrandit sur les portraits)
				if (i == kPanelParty && in.partyMark[2] > 0.0f && !in.partyMarkOff) {
					for (const Piece &pc : c.pieces) {
						const float mx = in.partyMark[0], my = in.partyMark[1];
						if (mx < pc.sx || mx >= pc.sx + pc.sw || my < pc.sy || my >= pc.sy + pc.sh)
							continue;
						const float kx = (float)pc.dw / (float)pc.sw, ky = (float)pc.dh / (float)pc.sh;
						p.hotOutline = true;
						p.hot[0] = (pc.dx + (mx - pc.sx) * kx) / (float)c.texW;
						p.hot[1] = (pc.dy + (my - pc.sy) * ky) / (float)c.texH;
						p.hot[2] = (pc.dx + (mx + in.partyMark[2] - pc.sx) * kx) / (float)c.texW;
						p.hot[3] = (pc.dy + (my + in.partyMark[3] - pc.sy) * ky) / (float)c.texH;
					}
				}
				// Le menu de magie ouvert : le niveau qui partira au prochain B, encadré.
				if (i == kPanelParty && in.magicMark[2] > 0.0f) {
					for (const Piece &pc : c.pieces) {
						const float mx = in.magicMark[0], my = in.magicMark[1];
						if (mx < pc.sx || mx >= pc.sx + pc.sw || my < pc.sy || my >= pc.sy + pc.sh)
							continue;
						const float kx = (float)pc.dw / (float)pc.sw, ky = (float)pc.dh / (float)pc.sh;
						p.hotOutline = true;
						p.hot[0] = (pc.dx + (mx - pc.sx) * kx) / (float)c.texW;
						p.hot[1] = (pc.dy + (my - pc.sy) * ky) / (float)c.texH;
						p.hot[2] = (pc.dx + (mx + in.magicMark[2] - pc.sx) * kx) / (float)c.texW;
						p.hot[3] = (pc.dy + (my + in.magicMark[3] - pc.sy) * ky) / (float)c.texH;
					}
				}
			} else {
				p.u0 = src.x / 320.0f;
				p.u1 = (src.x + src.w) / 320.0f;
				p.v0 = src.y / 200.0f;
				p.v1 = (src.y + src.h) / 200.0f;
			}
		}
	}
	// Invitation du premier lancement : un peu sous le regard, à portée de lecture, elle suit la tête
	// sans à-coups. Elle s'efface quand on regarde sa main (l'engrenage prend le relais).
	// (l'invitation s'efface dès qu'on regarde la montre)
	const bool gearLooked = gearVisible && dot(normalize(gearQ.c - in.headPos), in.headDir) > 0.90f;
	if (in.gearHint && placed && !d->menuOpen && !gearLooked && d->hintTex && np < SceneState::kMaxPanels - 3) {
		Vec3 flat = {in.headDir.x, 0.0f, in.headDir.z};
		float fl = length(flat);
		flat = fl > 1e-3f ? flat * (1.0f / fl) : Vec3{0, 0, -1};
		Vec3 target = in.headPos + flat * 0.80f + Vec3{0, -0.36f, 0};
		if (!d->hintPlaced) {
			d->hintPos = target;
			d->hintPlaced = true;
		}
		d->hintPos = d->hintPos + (target - d->hintPos) * clampf(in.dt * 2.0f, 0.0f, 1.0f);
		Vec3 n = in.headPos - d->hintPos;
		float nl = length(n);
		n = nl > 1e-3f ? n * (1.0f / nl) : Vec3{0, 0, 1};
		Vec3 r = cross({0, 1, 0}, n);
		float rl = length(r);
		r = rl > 1e-4f ? r * (1.0f / rl) : Vec3{1, 0, 0};
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = d->hintPos;
		p.right = r;
		p.up = cross(n, r);
		p.halfW = 0.21f;
		p.halfH = 0.21f * (float)kHintH / (float)kHintW;
		p.border = 0.003f;
		p.texture = d->hintTex;
		p.texW = kHintW;
		p.texH = kHintH;
	}
	if (in.invRgb && in.invSerial != d->tabPatchSerial) {
		d->tabPatchSerial = in.invSerial;
		if (d->readTabPatch(in.invRgb))
			d->makeButtons();
	}
	if (!d->buttonTex)
		d->makeButtons();
	for (int b = 0; b < kBtnCount; b++) {
		if (!btnVis[b] || np >= SceneState::kMaxPanels - 3)
			continue;
		const bool hot = hotButton == b;
		const int img = (b == kBtnSort ? 0 : b == kBtnExpand ? 2 : b == kBtnUp ? 4 : 6) + (hot ? 1 : 0); // (voir makeButtons)
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = btnQ[b].c;
		p.right = btnQ[b].r;
		p.up = btnQ[b].u;
		p.halfW = btnQ[b].hw;
		p.halfH = btnQ[b].hh;
		p.border = 0.0f;
		p.cutout = true;
		p.layer = 2; // (par-dessus le cadre de l'inventaire : l'onglet en sort)
		p.texture = d->buttonTex;
		p.texW = 64 * 8;
		p.texH = 32;
		p.u0 = img / 8.0f;
		p.u1 = (img + 1) / 8.0f;
		p.v0 = 0.0f;
		p.v1 = 1.0f;
	}
	if (palmVisible && np < SceneState::kMaxPanels - 3) {
		// (le ZZZ du bouton du jeu)
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = palmQ.c;
		p.right = palmQ.r;
		p.up = palmQ.u;
		p.halfW = palmQ.hw;
		p.halfH = palmQ.hh;
		p.border = 0.0f; // (le bouton du jeu, sans cadre autour)
		p.texture = d->zzzTex;
		p.texW = 20;
		p.texH = 20;
	}
	// (0.98) La bande de pierre, telle que la colonne du jeu, sans cadre (comme le ZZZ).
	if (stripVisible && np < SceneState::kMaxPanels - 3) {
		const Quad &q = stripQ;
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = q.c;
		p.right = q.r;
		p.up = q.u;
		p.halfW = q.hw;
		p.halfH = q.hh;
		p.border = 0.0f;
		p.texture = d->stripTex;
		p.texW = Impl::kStripW;
		p.texH = Impl::kStripCell;
	}
	for (int w = 0; w < 4; w++) {
		if ((w == 0 ? !gearVisible : w == 1 ? !d->menuOpen : w == 2 ? !d->noticeOpen : !floppyVisible) || np >= SceneState::kMaxPanels - 3)
			continue;
		const Quad &q = w == 0 ? gearQ : w == 1 ? menuQ : w == 2 ? noticeQ : floppyQ;
		SceneState::Panel &p = scene.panels[np++];
		p = SceneState::Panel();
		p.visible = true;
		p.center = q.c;
		p.right = q.r;
		p.up = q.u;
		p.halfW = q.hw;
		p.halfH = q.hh;
		p.border = 0.0f; // (1.5 : aucune fenêtre VR avec une bande noire — menus, liste de contrôle, avis —, comme le menu du jeu)
		p.texture = w == 0 ? d->gearTex : w == 1 ? d->menuTex : w == 2 ? d->noticeTex : in.quickSaveOk ? d->floppyTex : d->floppyOffTex;
		p.texW = w == 0 || w == 3 ? kGearSize : w == 1 ? kMenuW : kNoticeW;
		p.texH = w == 0 || w == 3 ? kGearSize : w == 1 ? d->menuH() : d->noticeH();
		if (w == 1 && d->menuHot >= 1) {
			p.hot[0] = 0.0f;
			p.hot[1] = (float)(d->menuHot * kMenuRowH) / (float)d->menuH();
			p.hot[2] = 1.0f;
			p.hot[3] = (float)((d->menuHot + 1) * kMenuRowH) / (float)d->menuH();
		}
	}
	for (int i = 0; i < kHandleCount; i++) {
		if (!handleShown(i) || nh >= SceneState::kMaxHandles)
			continue;
		SceneState::Handle &h = scene.handles[nh++];
		const Quad &hq = handle[i];
		h.visible = true;
		h.center = hq.c;
		h.right = hq.r;
		h.up = hq.u;
		h.halfW = hq.hw;
		h.halfH = hq.hh;
		h.glow = handleGlow[i];
		h.alpha = 0.8f + 0.2f * handleGlow[i];
	}
	// (1.2) Les tiges des fenêtres du poignet : une barrette de laiton debout, plus vive visée ou tenue.
	for (int k = 0; k < 2; k++) {
		if (true || !stemOn[k] || nh >= SceneState::kMaxHandles) // (1.4 : plus de tige dessinée)
			continue;
		SceneState::Handle &h = scene.handles[nh++];
		h.visible = true;
		h.center = stemQ[k].c;
		h.right = stemQ[k].r;
		h.up = stemQ[k].u;
		h.halfW = stemQ[k].hw;
		h.halfH = stemQ[k].hh;
		h.glow = d->stemDrag == k + 1 || (hitKind == kHitStem && hitIndex == k) ? 1.0f : 0.0f;
		h.alpha = 0.85f + 0.15f * h.glow;
	}
	// Le coin visé ou tenu : une équerre de laiton.
	int shown = d->resize != -1 ? d->resize : cornerTarget;
	if (shown != -1) {
		const Quad &q = targetQuad(shown);
		const float m = targetMargin(shown);
		float sx = d->resize != -1 ? d->resizeSx : cornerSx, sy = d->resize != -1 ? d->resizeSy : cornerSy;
		float dist = length(q.c - in.anchorPos);
		// (à la mesure de la fenêtre : petite fenêtre, petite équerre)
		const float small = fminf(q.hw, q.hh);
		float len = fminf(clampf(0.075f * dist, 0.03f, 0.26f), fmaxf(0.35f * small, 0.008f));
		float th = fmaxf(fminf(clampf(0.008f * dist, 0.003f, 0.03f), len * 0.12f), 0.0012f);
		// Devant le cadre en relief de l'écran ; à fleur des autres fenêtres.
		float lift = shown == Impl::kScreenTarget && !(in.screenOnWrist || in.cinemaOn || in.screenFrameless) ? 0.07f * in.dispW : 0.003f;
		Vec3 corner = q.c + q.r * (sx * (q.hw + m)) + q.u * (sy * (q.hh + m)) + cross(q.r, q.u) * lift;
		for (int k = 0; k < 2 && nh < SceneState::kMaxHandles; k++) {
			SceneState::Handle &h = scene.handles[nh++];
			h.visible = true;
			h.right = q.r;
			h.up = q.u;
			h.center = k == 0 ? corner - q.r * (sx * (len * 0.5f - th)) : corner - q.u * (sy * (len * 0.5f - th));
			h.halfW = k == 0 ? len * 0.5f : th;
			h.halfH = k == 0 ? th : len * 0.5f;
			h.glow = d->resize != -1 ? 1.0f : 0.7f;
			h.alpha = 1.0f;
		}
	}
}

} // namespace lolvr

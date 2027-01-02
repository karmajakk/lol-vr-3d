// lol-vr — interface détachée : les fenêtres dessinées par l'application (clavier, boutons, menu VR, aide, profils de manettes, engrenage, liste de contrôle, notes).

#include "ui_impl.h"
#include "model3d.h"
#include "tips.h"
#include "column_icons.h"

namespace lolvr {


void Ui::Impl::buildKeys() {
	keys.clear();
	const char *digits = "1234567890";
	for (int i = 0; i < 10; i++)
		keys.push_back({i, 0, 1, std::string(1, digits[i]), "", (unsigned)digits[i], kUiActionNone});
	keys.push_back({10, 0, 1, "<-", "", 8, kUiActionNone});
	const char *rows[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
	for (int i = 0; i < 10; i++)
		keys.push_back({i, 1, 1, std::string(1, rows[0][i]), std::string(1, (char)(rows[0][i] - 32)), (unsigned)rows[0][i], kUiActionNone});
	keys.push_back({10, 1, 1, "-", "", '-', kUiActionNone});
	for (int i = 0; i < 9; i++)
		keys.push_back({i, 2, 1, std::string(1, rows[1][i]), std::string(1, (char)(rows[1][i] - 32)), (unsigned)rows[1][i], kUiActionNone});
	keys.push_back({9, 2, 1, "'", "", '\'', kUiActionNone});
	keys.push_back({10, 2, 1, "!", "", '!', kUiActionNone});
	keys.push_back({0, 3, 1, "Maj", "MAJ", 0, -1});
	for (int i = 0; i < 7; i++)
		keys.push_back({1 + i, 3, 1, std::string(1, rows[2][i]), std::string(1, (char)(rows[2][i] - 32)), (unsigned)rows[2][i], kUiActionNone});
	keys.push_back({8, 3, 1, ",", "", ',', kUiActionNone});
	keys.push_back({9, 3, 1, ".", "", '.', kUiActionNone});
	keys.push_back({10, 3, 1, "?", "", '?', kUiActionNone});
	keys.push_back({0, 4, 2, "\xC9" "chap", "", 27, kUiActionNone});
	keys.push_back({2, 4, 6, "Espace", "", ' ', kUiActionNone});
	keys.push_back({8, 4, 3, "Entr\xE9" "e", "", 13, kUiActionNone});
}

void Ui::Impl::renderKeyboard() {
	Canvas cv{kKbW, kKbH, std::vector<uint8_t>((size_t)kKbW * kKbH * 4)};
	cv.window();
	const int lg = language;
	// (en Latin-1, comme les touches)
	for (Key &k : keys) {
		if (k.action == -1) {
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
		const bool lit = k.action == -1 && shift;
		// Une touche est un bouton du jeu ; Maj active est enfoncée, en bleu.
		cv.bevel(x0, y0, x1, y1, 2, !lit);
		const Rgb col = lit ? kBlue : kGold;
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
// Sous les flèches du sac, un point par colonne, dans l'ordre du sac ouvert en entier : doré pour la barre rapide, clair pour les
// autres ; celui de la colonne montrée est plein et plus gros.
void Ui::Impl::makeBagDots() {
	const int key = invRow % 8 + (bagRight ? 8 : 0);
	if (colDotTex && colDotKey == key)
		return;
	colDotKey = key;
	std::vector<uint8_t> px((size_t)kDotW * kDotH * 4, 0);
	for (int k = 0; k < 8; k++) {
		const int col = bagRight ? k : 7 - k;
		const bool on = col == invRow % 8;
		const float cx = ((float)k + 0.5f) * 11.0f, cy = kDotH * 0.5f, r = on ? 4.3f : 2.4f;
		const Rgb ink = col == 0 ? kGold : kWhite;
		for (int y = 0; y < kDotH; y++)
			for (int x = k * 11; x < k * 11 + 11; x++) {
				const float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, e = sqrtf(dx * dx + dy * dy);
				if (e > r + 1.0f)
					continue;
				uint8_t *p = &px[((size_t)y * kDotW + x) * 4];
				const float f = e > r ? 0.1f : on ? 1.0f : 0.6f; // (un bord sombre : lisible sur un mur clair)
				p[0] = (uint8_t)(ink.r * f);
				p[1] = (uint8_t)(ink.g * f);
				p[2] = (uint8_t)(ink.b * f);
				p[3] = 255;
			}
	}
	upload(colDotTex, px, kDotW, kDotH, "points du sac");
}

// (1.24) Les boutons du sac debout, normal puis visé : les flèches (24 x 24) vers la gauche et la droite ; (1.25.1) tout le sac,
// la barre seule, le tri (48 x 24). (1.25.3) Sur la terre cuite des boutons du jeu, celle du ZZZ et de la disquette.
void Ui::Impl::makeColumnButtons() {
	// (1.29) Cinq boutons, chacun normal puis visé : la flèche de gauche, celle de droite, tout le sac, la barre seule, le tri
	const int C = kColBtnCell, N = kColBtnH;
	Canvas cv{C * 10, N, std::vector<uint8_t>((size_t)C * 10 * N * 4)};
	const bool clay = btnBg.size() == 20 * 20 * 3;
	auto face = [&](int x0, int w, bool hot) {
		if (!clay) {
			cv.bevel(x0, 0, x0 + w, N, 2, true, hot ? kLight : kFace);
			return;
		}
		for (int y = 0; y < N; y++)
			for (int x = 0; x < w; x++) {
				// (l'intérieur du bouton du jeu, 16 x 16, à la suite et en miroir : sans couture)
				const int kx = x % 32, ky = y % 32, sx = 2 + (kx < 16 ? kx : 31 - kx), sy = 2 + (ky < 16 ? ky : 31 - ky);
				const uint8_t *q = &btnBg[((size_t)sy * 20 + sx) * 3];
				uint8_t *p = &cv.px[((size_t)y * cv.w + x0 + x) * 4];
				const int e = std::min(std::min(x, w - 1 - x), std::min(y, N - 1 - y));
				const bool lit = y == 1 || (x == 1 && y < N - 2);
				for (int c = 0; c < 3; c++) {
					int v = hot ? q[c] * 5 / 4 + 10 : q[c];
					v = e == 0 ? 10 : e == 1 ? (lit ? v * 13 / 10 : v * 6 / 10) : v;
					p[c] = (uint8_t)std::min(255, v);
				}
				p[3] = 255;
			}
	};
	for (int hot = 0; hot < 2; hot++) {
		// (chaque dessin deux fois : son ombre d'abord, d'un pixel)
		for (int sh = 1; sh >= 0; sh--) {
			const Rgb ink = sh ? Rgb{44, 20, 16} : hot ? kWhite : kGold;
			for (int b = 0; b < 5; b++) {
				const int x0 = (b * 2 + hot) * C, w = b < 2 ? kColBtnThin : C, cx = x0 + w / 2 + sh, cy = N / 2 + sh;
				if (sh)
					face(x0, w, hot != 0);
				if (b < 2) {
					for (int k = 0; k < 9; k++) { // (la pointe, puis de plus en plus haut)
						const int x = b == 0 ? cx - 4 + k : cx + 4 - k;
						cv.rect(x, cy - k, x + 1, cy + k + 1, ink);
					}
				} else if (b < 4) { // (les cases du sac : plusieurs colonnes, ou une)
					const int n = b == 2 ? 4 : 1;
					for (int i = 0; i < n; i++)
						for (int j = 0; j < 3; j++)
							cv.rect(cx - n * 7 / 2 + i * 7 + 1, cy - 9 + j * 7, cx - n * 7 / 2 + i * 7 + 6, cy - 4 + j * 7, ink);
				} else // (le tri : trois lignes de plus en plus courtes)
					for (int j = 0; j < 3; j++)
						cv.rect(cx - 11, cy - 9 + j * 7, cx + 11 - j * 6, cy - 5 + j * 7, ink);
			}
		}
	}
	upload(colBtnTex, cv.px, C * 10, N, "boutons de la colonne");
}

void Ui::Impl::readStone(const UiFrameInput &in) {
	if (cursorU * 320.0f < 100.0f && cursorV * 200.0f > 80.0f && cursorV * 200.0f < 150.0f)
		return; // (le curseur du jeu est dessus)
	std::vector<uint8_t> px((size_t)kStoneW * kStoneH * 3);
	for (int y = 0; y < kStoneH; y++)
		for (int x = 0; x < kStoneW; x++) {
			const uint8_t *q = in.gameRgba + ((size_t)((103 + y) * in.gameH / 200) * in.gameW + (size_t)((1 + x) * in.gameW / 320)) * 4;
			// (de la pierre brune partout, sinon ce n'est pas l'écran du donjon)
			if (q[0] < q[1] || q[1] < q[2] || q[0] < 25 || q[0] > 190 || q[0] - q[2] > 70)
				return;
			memcpy(&px[((size_t)y * kStoneW + x) * 3], q, 3);
		}
	stonePx = px;
}

// hot : ce qui est visé (0 le sac, 1 le livre, -1 rien). scrollH : la place du livre ouvert, 0 fermé.
void Ui::Impl::makePlate(int partyH, int headH, int scrollH, bool bag, bool book, int hot) {
	// (1.33 : headH, la place du livre collé au-dessus ; dessous, scrollH : la pierre et son bord en font le tour)
	const int H0 = kPlateRim + (headH > 0 ? headH + kPlateGap : 0) + partyH + kPlateGap + kPlateRow + kPlateGap, H = H0 + (scrollH > 0 ? scrollH + kPlateGap : 0), W = kPlateW;
	const uint32_t key = ((((((uint32_t)H * 128 + (uint32_t)headH) * 128 + (uint32_t)scrollH) * 2 + (bag ? 1 : 0)) * 2 + (book ? 1 : 0)) * 3 + (uint32_t)(hot + 1)) * 2 + (compassOn ? 1 : 0);
	if (plateTex && key == plateKey && plateStamp == stripStamp && plateStone == !stonePx.empty())
		return;
	plateKey = key;
	plateStamp = stripStamp;
	plateStone = !stonePx.empty();
	plateH = H;
	Canvas cv{W, H, std::vector<uint8_t>((size_t)W * H * 4)};
	// La pierre, d'un seul morceau en largeur ; en hauteur, posée à l'endroit puis en miroir : sans couture.
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) {
			uint8_t *p = &cv.px[((size_t)y * W + x) * 4];
			const int k = y % kStoneH, sy = (y / kStoneH) % 2 ? kStoneH - 1 - k : k;
			if (plateStone)
				memcpy(p, &stonePx[((size_t)sy * kStoneW + x + 3) * 3], 3);
			else
				p[0] = 84, p[1] = 66, p[2] = 50;
			p[3] = 255;
			// Le bord : un filet sombre, puis une arête claire en haut et à gauche, sombre en bas et à droite.
			const int e = std::min(std::min(x, W - 1 - x), std::min(y, H - 1 - y));
			if (e == 0)
				p[0] = 24, p[1] = 16, p[2] = 12;
			else if (e == 1)
				for (int c = 0; c < 3; c++)
					p[c] = (uint8_t)std::min(255, y == 1 || (x == 1 && y < H - 2) ? p[c] * 3 / 2 : p[c] * 3 / 5);
		}
	const int y0 = H0 - kPlateGap - kPlateRow;
	// (1.25.2) Le reste en demi-pixels du jeu : la boussole un peu réduite, le sac et le parchemin plus fins, à l'écart des bords.
	Canvas fine{W * 2, H * 2, std::vector<uint8_t>((size_t)W * H * 16)};
	for (int y = 0; y < H * 2; y++)
		for (int x = 0; x < W * 2; x++)
			memcpy(&fine.px[((size_t)y * W * 2 + x) * 4], &cv.px[((size_t)(y / 2) * W + x / 2) * 4], 4);
	const float rowY = (float)y0 + 13.0f; // (le milieu de la rangée des boutons)
	// La boussole du jeu, détourée (un ovale), au milieu. Le groupe ne l'a pas encore : la pierre nue, comme dans le jeu.
	const bool gift = !giftPx.empty(); // (1.25.3 : pendant qu'elle apparaît, ce que l'animation du jeu dessine)
	if (gift || compassOn) {
		const int F = 4;
		const float k = 24.0f / 29.2f; // (24 pixels de large, au lieu de 29)
		for (int y = 0; y < kPlateRow * 2; y++)
			for (int x = 0; x < 32 * 2; x++) {
				int sum[3] = {0, 0, 0}, n = 0;
				for (int s = 0; s < F * F; s++) { // (chaque point : la moyenne de seize prises)
					const float dx = (((float)x + ((float)(s % F) + 0.5f) / (float)F) * 0.5f - 16.0f) / k;
					const float dy = (((float)y + ((float)(s / F) + 0.5f) / (float)F) * 0.5f - 13.0f) / k;
					if (!gift && dx * dx / (14.6f * 14.6f) + dy * dy / (12.1f * 12.1f) > 1.0f)
						continue;
					const int gx = (int)floorf(17.0f + dx), gy = (int)floorf(12.5f + dy);
					if (gx < 0 || gx > 31 || gy < 0 || gy > 27)
						continue;
					const uint8_t *q = &(gift ? giftPx : compassPx)[((size_t)gy * 32 + gx) * 4];
					if (!q[3])
						continue;
					for (int c = 0; c < 3; c++)
						sum[c] += q[c];
					n++;
				}
				uint8_t *p = &fine.px[((size_t)(y0 * 2 + y) * W * 2 + (W - 32 + x)) * 4];
				for (int c = 0; c < 3; c++)
					p[c] = (uint8_t)((sum[c] + p[c] * (F * F - n)) / (F * F));
			}
	}
	auto icon = [&](const ColIcon &ic, float cx, int which) {
		const int x0 = (int)(cx * 2.0f) - ic.w / 2, iy = (int)(rowY * 2.0f) - ic.h / 2;
		for (int y = 0; y < ic.h; y++)
			for (int x = 0; x < ic.w; x++) {
				if (ic.art[y][x] == '.')
					continue;
				const uint8_t *c = ic.pal[ic.art[y][x] - 'a'];
				auto lit = [&](uint8_t v) { return (uint8_t)(hot == which ? std::min(255, v * 5 / 4 + 14) : v); };
				fine.rect(x0 + x, iy + y, x0 + x + 1, iy + y + 1, lit(c[0]), lit(c[1]), lit(c[2]));
			}
	};
	if (bag)
		icon(kPouch, 13.5f, 0);
	if (book)
		icon(kScroll, (float)W - 13.5f, 1);
	upload(plateTex, fine.px, W * 2, H * 2, "plaque");
}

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
	tipKey.clear();
}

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
	cv.gcenter(latin1(tr(language, "Choose, then confirm", "Fais tes choix, puis confirme", "Wähle aus, dann bestätige")), 0, kHelpW, 20, 3, kWhite);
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
		const bool on = chooserView == b;
		cv.bevel(x0, kChooseY0, x1, kChooseY1, 3, !on);
		const std::string lb = latin1(labels[lang][b]);
		cv.gcenterFit(lb, x0, x1, kChooseY0 + 22, x1 - x0 - 16, 3, on ? kBlue : kGold);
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
	// (1.13) Les notes d'aide pendant la partie ; (1.33) les sous-titres des voix
	auto ask = [&](const char *text, int y0, int y1, bool value) {
		const std::string q = latin1(text);
		cv.gtextFit(q, 24, y0 + (y1 - y0 - Canvas::textH(2)) / 2, kNotesX[0][0] - 36, 2, kWhite);
		static const char *const yes[3][2] = {{"Yes", "No"}, {"Oui", "Non"}, {"Ja", "Nein"}};
		for (int b = 0; b < 2; b++) {
			const bool on = value == (b == 0);
			const int x0 = kNotesX[b][0], x1 = kNotesX[b][1], o = on ? 1 : 0;
			cv.bevel(x0, y0, x1, y1, 3, !on);
			cv.gcenter(latin1(yes[lang][b]), x0 + o, x1 + o, y0 + (y1 - y0 - Canvas::textH(2)) / 2 + o, 2, on ? kBlue : kGold);
		}
	};
	ask(tr(language, "Show help notes while playing?", "Afficher des notes d'aide en jeu ?", "Hilfenotizen im Spiel zeigen?"), kNotesY0, kNotesY1, comfort.tips);
	ask(tr(language, "Show subtitles with the voices?", "Afficher les sous-titres des voix ?", "Untertitel zu den Stimmen zeigen?"), kSubsY0, kSubsY1, subtitles);
	int y = 502;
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
		y += 15;
	}
	cv.bevel(kConfirmX0, kConfirmY0, kConfirmX1, kConfirmY1, 3, true);
	cv.gcenter(latin1(tr(language, "Confirm", "Confirmer", "Bestätigen")), kConfirmX0, kConfirmX1, kConfirmY0 + (kConfirmY1 - kConfirmY0 - Canvas::textH(3)) / 2, 3, kGold);
	upload(chooserTex, cv.px, kHelpW, kChooserH, "choix");
	chooserDirty = false;
}

// --- Profils de manettes --------------------------------------------------------------------------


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

// (1.27.2) Une action en quelques mots, au long : l'étiquette d'une manette (hand : 0 gauche, 1 droite), ou la ligne de
// « Modifier » (hand -1). immersive : la vue y est la carte (1.8.1).
static const char *fnShort(int lang, int f, bool immersive, int hand) {
	switch (f) {
	case kFnAttack: return tr(lang, "Attack", "Attaquer", "Angreifen");
	case kFnMagic: return tr(lang, "Magic", "Magie", "Magie");
	case kFnRightClick: return tr(lang, "Use", "Utiliser", "Benutzen");
	case kFnMap: return tr(lang, "Map", "Carte", "Karte");
	case kFnStore: return tr(lang, "Store item", "Ranger l'objet", "Einpacken");
	case kFnRecenter: return tr(lang, "Recenter", "Recentrer", "Zentrieren");
	case kFnView:
		if (hand < 0) // (à ne pas confondre avec « Carte », dans la liste)
			return immersive ? tr(lang, "Map + screen size", "Carte + taille écran", "Karte + Bildgröße") : tr(lang, "View + screen size", "Vue + taille écran", "Ansicht + Bildgröße");
		return immersive ? tr(lang, "Map", "Carte", "Karte") : tr(lang, "View", "Vue", "Ansicht");
	case kFnEnter: return tr(lang, "Enter", "Entrée", "Eingabe");
	case kFnEscape: return tr(lang, "Escape", "Échap", "Esc");
	case kFnAtlas: return tr(lang, "Atlas", "Atlas", "Atlas");
	case kFnNextChar: return hand < 0 ? tr(lang, "Change character", "Changer de personnage", "Figur wechseln") : hand ? tr(lang, "Next character", "Personnage suivant", "Nächste Figur") : tr(lang, "Previous character", "Personnage précédent", "Vorige Figur");
	case kFnKeyboard: return tr(lang, "Keyboard", "Clavier", "Tastatur");
	case kFnNextSpell: return tr(lang, "Next spell", "Sort suivant", "Nächster Zauber");
	default: return tr(lang, "Nothing", "Rien", "Nichts");
	}
}

// (1.27.2) … et en une phrase, pour la page des contrôles.
static const char *fnSentence(int L, int f, bool immersive) {
	switch (f) {
	case kFnAttack: return tr(L, "Attack. In a menu: confirm", "Attaquer. Dans un menu : valider", "Angreifen. Im Menü: bestätigen");
	case kFnMagic: return tr(L, "Magic: opens the levels, right stick up or down to choose, again to cast. In a menu: back", "Magie : ouvre les niveaux, joystick droit haut ou bas pour choisir, encore pour lancer. Dans un menu : retour", "Magie: öffnet die Stufen, rechter Stick hoch oder runter wählt, nochmal wirkt. Im Menü: zurück");
	case kFnNextSpell: return tr(L, "Next spell, or next level while the levels are open", "Sort suivant, ou niveau suivant si les niveaux sont ouverts", "Nächster Zauber, oder nächste Stufe, wenn die Stufen offen sind");
	case kFnNextChar: return tr(L, "Left: previous character. Right: next character", "Gauche : personnage précédent. Droite : personnage suivant", "Links: vorige Figur. Rechts: nächste Figur");
	case kFnRightClick: return tr(L, "Use an item (right click): drink, eat, read", "Utiliser un objet (clic droit) : boire, manger, lire", "Gegenstand benutzen (Rechtsklick): trinken, essen, lesen");
	case kFnView:
		return immersive ? tr(L, "Open the map. Held: change the screen size", "Ouvrir la carte. Maintenu : changer la taille de l'écran", "Karte öffnen. Gehalten: Bildgröße ändern")
		                 : tr(L, "Change the view. Held: change the screen size", "Changer de vue. Maintenu : changer la taille de l'écran", "Ansicht wechseln. Gehalten: Bildgröße ändern");
	case kFnStore: return tr(L, "Put the item in hand, or the one you aim at on the ground, in the bag", "Ranger dans le sac l'objet en main, ou celui que tu vises au sol", "Den Gegenstand in der Hand oder den anvisierten einpacken");
	case kFnMap: return tr(L, "Open the map", "Ouvrir la carte", "Karte öffnen");
	case kFnRecenter: return tr(L, "Recenter the view", "Recentrer la vue", "Ansicht zentrieren");
	case kFnAtlas: return tr(L, "Open the atlas window", "Ouvrir la fenêtre de l'atlas", "Atlas-Fenster öffnen");
	case kFnKeyboard: return tr(L, "Open the keyboard", "Ouvrir le clavier", "Tastatur öffnen");
	case kFnEscape: return tr(L, "Escape: skip, go back", "Échap : passer, revenir en arrière", "Esc: überspringen, zurück");
	default: return fnShort(L, f, immersive, -1);
	}
}

// Le nom d'un profil, en Latin-1 (« Classique » dans la langue de l'application).
static std::string profileLabel(int lang, const std::string &name) {
	return name.empty() ? latin1(tr(lang, "Classic", "Classique", "Klassisch")) : name;
}


// (1.8) La page des contrôles, rangée par intention (se déplacer, combattre, sauvegarder, les fenêtres) et
// non plus par bouton : on y cherche « comment je sauvegarde ». Chaque bouton va dans le groupe de ce qu'il
// fait dans le profil actif ; les boutons du poignet y ont leur vraie icône (les mêmes pixels, wristButton).
static std::string tipText(int L, int tip, const uint8_t *map, bool left, bool immersive, bool many, bool onArm, bool screen, bool column);

// (1.27.2) Deux pages, une seule taille de texte ; une phrase trop longue passe à la ligne (avant, elle rapetissait).
// Page 1 : se déplacer, combattre. Page 2 : la carte et les fenêtres, le poignet.
void Ui::Impl::renderHelp() {
	if (helpBar) {
		renderBar();
		return;
	}
	const int L = language;
	enum { kNoIcon = -1, kIcoGear = 0, kIcoFloppy, kIcoUndo, kIcoZzz };
	struct Row {
		int group, icon;
		std::string left, right;
		uint32_t held; // (1.8.3) le bouton qui allume la ligne
	};
	std::vector<Row> rows;
	std::vector<const char *> groups;
	auto add = [&](int g, int icon, const char *l, const char *r, uint32_t held = 0) { rows.push_back({g, icon, latin1(l), latin1(r), held}); };
	helpRows.clear();
	helpOther = 0;
	auto slots = [&](int g, std::initializer_list<int> fns) { // (g < 0 : de l'autre page)
		for (int f : fns)
			for (int sl = 0; sl < kSlotCount; sl++)
				if (draft[sl] == f) {
					if (g < 0)
						helpOther |= 1u << sl;
					else
						add(g, kNoIcon, sl == kSlotGrip ? tr(L, "Grips", "Poignées", "Griffe") : slotName(L, sl), fnSentence(L, f, dungeonMode), 1u << sl);
				}
	};
	const int first = helpPage == 0 ? 0 : -9, second = helpPage == 0 ? -9 : 0;
	if (helpPage == 0) {
		groups = {tr(L, "Move", "Se déplacer", "Bewegen"), tr(L, "Act and fight", "Agir et combattre", "Handeln und kämpfen")};
		add(0, kNoIcon, tr(L, "Left stick", "Joystick gauche", "Linker Stick"), tr(L, "Walk where you look", "Marcher là où tu regardes", "Dorthin gehen, wohin du schaust"), kHeldLeftStick);
		add(0, kNoIcon, tr(L, "Right stick", "Joystick droit", "Rechter Stick"), tr(L, "Turn. Down: about-face. Up: use the item in hand", "Tourner. Bas : demi-tour. Haut : utiliser l'objet en main", "Drehen. Unten: umdrehen. Oben: Gegenstand benutzen"), kHeldRightStick);
	}
	slots(first, {kFnRecenter});
	if (helpPage == 0)
		add(1, kNoIcon, tr(L, "Trigger", "Gâchette", "Abzug"), tr(L, "Take, open. Held on a character: use the item in hand", "Prendre, ouvrir. Tenue sur un personnage : utiliser l'objet en main", "Nehmen, öffnen. Auf einer Figur gehalten: Gegenstand benutzen"), kHeldTrigger);
	slots(first + 1, {kFnAttack, kFnMagic, kFnNextSpell, kFnNextChar, kFnStore, kFnRightClick});
	slots(second, {kFnView, kFnMap, kFnAtlas, kFnKeyboard, kFnEnter, kFnEscape, kFnNone});
	if (helpPage == 0) {
		helpOther |= kHeldMenu;
	} else {
		groups = {helpWindows ? tr(L, "Map and windows", "Carte et fenêtres", "Karte und Fenster") : tr(L, "Map and views", "Carte et vues", "Karte und Ansichten"),
		          // (gaucher : l'engrenage et ses voisins sont au poignet droit)
		          leftHanded ? tr(L, "On the right wrist: save, rest, menu", "Au poignet droit : sauvegarder, se reposer, menu", "Am rechten Handgelenk: speichern, rasten, Menü")
		                     : tr(L, "On the left wrist: save, rest, menu", "Au poignet gauche : sauvegarder, se reposer, menu", "Am linken Handgelenk: speichern, rasten, Menü")};
		if (helpWindows) { // (seulement s'il y a des fenêtres à déplacer à l'écran)
			add(0, kNoIcon, tr(L, "A window", "Une fenêtre", "Ein Fenster"), tr(L, "Hold the trigger on it to move it", "Tenir la gâchette dessus pour la déplacer", "Abzug darauf halten, um es zu bewegen"));
			add(0, kNoIcon, tr(L, "Its corner", "Son coin", "Seine Ecke"), tr(L, "Hold the trigger on it to resize the window", "Tenir la gâchette dessus pour agrandir ou réduire", "Abzug darauf halten, um die Größe zu ändern"));
		}
		add(1, kIcoFloppy, tr(L, "Floppy disk", "Disquette", "Diskette"), tr(L, "Quick save. Held for 1 second: load that save", "Sauvegarde rapide. Tenue 1 seconde : recharger cette sauvegarde", "Schnellspeichern. 1 Sekunde gehalten: diesen Stand laden"));
		add(1, kIcoUndo, tr(L, "Arrow", "Flèche", "Pfeil"), tr(L, "Undo the load, for 8 seconds after it", "Annuler le chargement, pendant les 8 secondes qui suivent", "Laden rückgängig machen, 8 Sekunden lang danach"));
		add(1, kIcoZzz, "Z", tr(L, "Rest", "Se reposer", "Rasten"));
		add(1, kIcoGear, tr(L, "Gear", "Engrenage", "Zahnrad"), tr(L, "Game menu and VR settings. The menu button opens it too", "Menu du jeu et réglages VR. Le bouton menu l'ouvre aussi", "Spielmenü und VR-Optionen. Die Menütaste öffnet es auch"), kHeldMenu);
	}
	Canvas cv{kHelpW, kHelpH, std::vector<uint8_t>((size_t)kHelpW * kHelpH * 4)};
	cv.window();
	// Le titre et la page ; à droite le profil de boutons actif
	// (1.34.1 : les manettes sont l'autre page : celle-ci n'est plus « 2 / 2 »)
	const std::string title = helpIcons ? latin1(tr(L, "The wrist's icons", "Les icônes au poignet", "Die Symbole am Handgelenk")) : latin1(tr(L, "Controls", "Les contrôles", "Steuerung")) + "  " + std::to_string(helpPage + 1) + " / 2";
	const std::string prof = latin1(tr(L, "Buttons", "Boutons", "Tasten")) + " : " + profileLabel(L, profiles[activeProfile].name) + (draftChanged() ? " *" : "");
	cv.gtext(title, 14, 13, 2, kWhite);
	cv.grightFit(prof, kHelpW - 14, 13, kHelpW - 60 - Canvas::textW(title, 2), 2, kPale); // (un nom de profil très long)
	const int top = 42, bottom = kHelpBtnY0 - 6, headH = 23, ico = 26, x0 = 22, xMax = kHelpW - 14;
	// Une taille pour toute la page. (La petite : seulement si un profil met presque tous ses boutons sur la même page.)
	int col = x0, lineH = 0, used = 0;
	std::vector<std::vector<std::string>> texts;
	for (helpScale = 2; helpScale >= 1; helpScale--) {
		lineH = Canvas::textH(helpScale) + 2;
		col = x0;
		for (const Row &r : rows)
			col = std::max(col, x0 + (r.icon != kNoIcon ? ico + 8 : 0) + Canvas::textW(r.left, helpScale) + 18);
		texts.clear();
		used = (int)groups.size() * headH;
		for (const Row &r : rows) {
			texts.push_back(Canvas::wrap(r.right, xMax - col - 6 * helpScale /* (un « : » ne passe pas à la ligne) */, helpScale));
			used += std::max((int)texts.back().size() * lineH, r.icon != kNoIcon ? ico : 0);
		}
		if (used <= bottom - top || helpScale == 1)
			break;
	}
	const int gap = std::max(0, std::min(10, (bottom - top - used) / (int)(rows.size() + groups.size() - 1)));
	int y = top;
	for (size_t g = 0; g < groups.size(); g++) {
		cv.gtext(latin1(groups[g]), 14, y, 2, kWhite);
		cv.rect(10, y + 17, kHelpW - 10, y + 18, kDark);
		cv.rect(10, y + 18, kHelpW - 10, y + 19, kLight);
		y += headH;
		for (size_t k = 0; k < rows.size(); k++) {
			const Row &r = rows[k];
			if (r.group != (int)g)
				continue;
			const int th = (int)texts[k].size() * lineH, h = std::max(th, r.icon != kNoIcon ? ico : 0) + gap;
			int x = x0;
			if (r.icon != kNoIcon) {
				int sw = kGearSize, sh = kGearSize;
				std::vector<uint8_t> px;
				if (r.icon == kIcoZzz) {
					px = zzzPx; // (relevé dans le jeu ; pas encore vu : son nom seul)
					sw = sh = 20;
				} else {
					px = wristButton(r.icon == kIcoGear ? 0 : r.icon == kIcoFloppy ? 1 : 2).px;
				}
				if (px.size() == (size_t)sw * sh * 4)
					cv.icon(px, sw, sh, x, y + (h - ico) / 2, ico);
				x += ico + 8;
			}
			int ty = y + (h - th) / 2;
			cv.gtext(r.left, x, r.icon != kNoIcon ? y + (h - Canvas::textH(helpScale)) / 2 : ty, helpScale, kGold);
			for (const std::string &l : texts[k]) {
				cv.gtext(l, col, ty, helpScale, kPale);
				ty += lineH;
			}
			if (r.held)
				helpRows.push_back({r.held, y, y + h});
			y += h;
		}
		y += gap;
	}
	// En bas : modifier les boutons, l'autre page, fermer. (1.38 : les astuces ont leur ligne dans les réglages VR)
	const char *labels[3] = {tr(L, "Customize", "Modifier", "Anpassen"),
	                         helpPage == 0 ? tr(L, "Page 2", "Page 2", "Seite 2") : (helpIcons ? tr(L, "Back", "Retour", "Zurück") : tr(L, "Page 1", "Page 1", "Seite 1")), tr(L, "Close", "Fermer", "Schließen")};
	for (int k = 0; k < 3; k++) {
		cv.bevel(kHelpBtnX[k][0], kHelpBtnY0, kHelpBtnX[k][1], kHelpBtnY1, 2, true);
		cv.gcenterFit(latin1(labels[k]), kHelpBtnX[k][0], kHelpBtnX[k][1], (kHelpBtnY0 + kHelpBtnY1 - Canvas::textH(2)) / 2, kHelpBtnX[k][1] - kHelpBtnX[k][0] - 8, 2, kGold);
	}
	upload(helpTex, cv.px, kHelpW, kHelpH, "aide");
	helpDirty = false;
	tipListDirty = true; // (la langue, les boutons ont pu changer)
}

// (1.34) Les boutons de la page des manettes, sous les étiquettes.
void Ui::Impl::renderBar() {
	const int L = language;
	Canvas cv{kHelpW, kBarH, std::vector<uint8_t>((size_t)kHelpW * kBarH * 4)};
	cv.window();
	const std::string title = latin1(tr(L, "Controls", "Les contrôles", "Steuerung"));
	const std::string prof = latin1(tr(L, "Buttons", "Boutons", "Tasten")) + " : " + profileLabel(L, profiles[activeProfile].name) + (draftChanged() ? " *" : "") + " " + std::to_string(activeProfile + 1) + "/" + std::to_string(profiles.size());
	cv.gtext(title, 14, 12, 2, kWhite);
	cv.grightFit(prof, kHelpW - 14, 12, kHelpW - 60 - Canvas::textW(title, 2), 2, kPale);
	{ // (1.38 : à la taille du reste, sur deux lignes)
		int ty = 38;
		for (const std::string &l : Canvas::wrap(latin1(tr(L, "Hold the trigger on a controller and move the right stick to turn it.", "Tiens la gâchette sur une manette et bouge le joystick droit pour la tourner.", "Abzug auf einem Controller halten, rechter Stick dreht ihn.")), kHelpW - 28, 2)) {
			cv.gcenter(l, 0, kHelpW, ty, 2, kPale);
			ty += Canvas::textH(2) + 3;
		}
	}
	const char *labels[3] = {tr(L, "Customize", "Modifier", "Anpassen"), tr(L, "Wrist icons", "Icônes au poignet", "Symbole am Handgelenk"), tr(L, "Close", "Fermer", "Schließen")};
	for (int k = 0; k < 3; k++) {
		cv.bevel(kBarBtnX[k][0], kBarBtnY0, kBarBtnX[k][1], kBarBtnY1, 2, true);
		cv.gcenterFit(latin1(labels[k]), kBarBtnX[k][0], kBarBtnX[k][1], (kBarBtnY0 + kBarBtnY1 - Canvas::textH(2)) / 2, kBarBtnX[k][1] - kBarBtnX[k][0] - 8, 2, kGold);
	}
	upload(helpTex, cv.px, kHelpW, kBarH, "manettes");
	helpRows.clear();
	helpOther = 0;
	helpDirty = false;
	tipListDirty = true;
}

// Les lettres des boutons, posées sur les vraies manettes : cinq cases de 32 pixels.
void Ui::Impl::makeLetters() {
	static const char *const art[6][9] = {
		{"..###..", ".##.##.", "##...##", "##...##", "#######", "##...##", "##...##", "##...##", "##...##"},
		{"######.", "##...##", "##...##", "##...##", "######.", "##...##", "##...##", "##...##", "######."},
		{"##...##", "##...##", ".##.##.", "..###..", "..###..", "..###..", ".##.##.", "##...##", "##...##"},
		{"##...##", "##...##", "##...##", ".##.##.", "..###..", "...#...", "..##...", "..##...", "..##..."},
		{".......", "#######", "#######", ".......", "#######", "#######", ".......", "#######", "#######"},
		{"...#...", "..###..", ".#####.", "#######", ".#####.", ".##.##.", ".##.##.", ".##.##.", "......."}};
	std::vector<uint8_t> px((size_t)192 * 32 * 4, 0);
	for (int k = 0; k < 6; k++)
		for (int y = 0; y < 27; y++)
			for (int x = 0; x < 21; x++)
				if (art[k][y / 3][x / 3] == '#') {
					uint8_t *p = &px[((size_t)(y + 2) * 192 + k * 32 + 5 + x) * 4];
					p[0] = 30; p[1] = 18; p[2] = 10; p[3] = 255;
				}
	upload(letterTex, px, 192, 32, "lettres");
}

// Les étiquettes d'une manette, de haut en bas dans l'ordre de ses boutons (les fils ne se croisent pas). (1.34 : des phrases
// entières, celles de l'ancienne fenêtre de texte.)
void Ui::Impl::renderTags(int hand, uint32_t held) {
	const int L = language;
	std::vector<Tag> &t = tags[hand];
	t.clear();
	auto add = [&](int piece, uint32_t bit, std::initializer_list<std::string> what) {
		Tag g{piece, bit, {}, 0, 0};
		for (const std::string &w : what)
			for (const std::string &l : Canvas::wrap(latin1(w.c_str()), kTagW - 28, 2))
				g.lines.push_back(l);
		t.push_back(g);
	};
	auto says = [&](int sl) -> std::string {
		if (draft[sl] == kFnNextChar)
			return fnShort(L, kFnNextChar, dungeonMode, hand);
		return fnSentence(L, draft[sl], dungeonMode);
	};
	const std::string pressed = tr(L, "Pressed: ", "Enfoncé : ", "Gedrückt: ");
	// (1.38 : les deux gâchettes font la même chose ; le texte une fois)
	if (!hand)
		add(kPieceTrigger, kHeldTrigger, {tr(L, "Same as the right one", "Comme à droite", "Wie rechts")});
	else
		add(kPieceTrigger, kHeldTrigger, {tr(L, "Take, open. Held on a character: use the item in hand", "Prendre, ouvrir. Tenue sur un personnage : utiliser l'objet en main", "Nehmen, öffnen. Auf einer Figur gehalten: Gegenstand benutzen")});
	if (hand)
		add(kPieceStick, kHeldRightStick | 1u << kSlotR3, {tr(L, "Turn. Down: about-face", "Tourner. Bas : demi-tour", "Drehen. Unten: umdrehen"), tr(L, "Up: use the item in hand", "Haut : utiliser l'objet en main", "Oben: Gegenstand benutzen"), tr(L, "Aiming at the one-column bag: change column", "En visant le sac à une colonne : changer de colonne", "Auf die einspaltige Tasche gezielt: Spalte wechseln"), pressed + says(kSlotR3)});
	else
		add(kPieceStick, kHeldLeftStick | 1u << kSlotL3, {tr(L, "Walk where you look", "Marcher là où tu regardes", "Dorthin gehen, wohin du schaust"), pressed + says(kSlotL3)});
	add(kPieceUpper, 1u << (hand ? kSlotB : kSlotY), {says(hand ? kSlotB : kSlotY)});
	add(kPieceLower, 1u << (hand ? kSlotA : kSlotX), {says(hand ? kSlotA : kSlotX)});
	if (!hand)
		add(kPieceMenu, kHeldMenu, {tr(L, "Game menu and VR settings", "Menu du jeu et réglages VR", "Spielmenü und VR-Optionen")});
	add(kPieceGrip, 1u << kSlotGrip, {says(kSlotGrip)});
	const int lineH = Canvas::textH(2) + 3;
	std::string key;
	int y = 0;
	for (Tag &g : t) {
		g.y0 = y;
		y += (int)g.lines.size() * lineH + 17;
		g.y1 = y;
		for (const std::string &l : g.lines)
			key += l + "|";
		key += (g.held & held) ? "*" : ".";
	}
	key += g_font.ok() ? "j" : "s";
	if (key == tagKey[hand] && tagTex[hand])
		return;
	tagKey[hand] = key;
	Canvas cv{kTagW, tagTexH(hand), std::vector<uint8_t>((size_t)kTagW * tagTexH(hand) * 4)};
	for (const Tag &g : t) {
		const bool on = (g.held & held) != 0;
		cv.bevel(0, g.y0, kTagW, g.y1, 2, !on, on ? kLight : kFace);
		int ty = g.y0 + 9;
		for (const std::string &l : g.lines) {
			cv.gtext(l, 14, ty, 2, on ? kWhite : kPale);
			ty += lineH;
		}
	}
	upload(tagTex[hand], cv.px, kTagW, tagTexH(hand), hand ? "etiquettes_d" : "etiquettes_g");
}

// (1.27.1) Les astuces, à lire quand on veut : rien ne revient en jeu. (Avant, « Revoir les astuces » les remontrait toutes, une
// après l'autre, sans retour possible.) Cinq par page ; les textes sont ceux des notes, avec les boutons du profil actif.
void Ui::Impl::renderTipList() {
	const int L = language;
	static const struct { int tip; const char *en, *fr, *de; } list[] = {
		{kTipAttack, "Fighting", "Combattre", "Kämpfen"}, {kTipGrips, "Changing character", "Changer de personnage", "Figur wechseln"}, {kTipSpell, "Magic", "La magie", "Magie"},
		{kTipFlee, "Fleeing", "Fuir", "Fliehen"}, {kTipBehind, "Hit from behind", "Frappé dans le dos", "Treffer im Rücken"}, {kTipFallen, "A fallen character", "Un personnage à terre", "Eine gefallene Figur"},
		{kTipRest, "Resting", "Se reposer", "Rasten"}, {kTipPotion, "Using an item", "Utiliser un objet", "Etwas benutzen"}, {kTipInventory, "The bag", "Le sac", "Die Tasche"},
		{kTipFloppy, "Quick save", "Sauvegarde rapide", "Schnellspeichern"}, {kTipAtlas, "The atlas", "L'atlas", "Der Atlas"}, {kTipAtlasUse, "Reading the map", "Lire la carte", "Die Karte lesen"},
		{kTipLantern, "The lantern", "La lanterne", "Die Laterne"}, {kTipMenuWin, "The windows", "Les fenêtres", "Die Fenster"}, {kTipComfort, "Comfort", "Le confort", "Komfort"}};
	const int count = (int)(sizeof(list) / sizeof(list[0])), perPage = 5;
	tipPages = (count + perPage - 1) / perPage;
	tipPage = ((tipPage % tipPages) + tipPages) % tipPages;
	Canvas cv{kHelpW, kHelpH, std::vector<uint8_t>((size_t)kHelpW * kHelpH * 4)};
	cv.window();
	cv.gtext(latin1(tr(L, "TIPS", "LES ASTUCES", "TIPPS")), 14, 13, 2, kWhite);
	const std::string pg = std::to_string(tipPage + 1) + " / " + std::to_string(tipPages);
	cv.gtext(pg, kHelpW - 14 - Canvas::textW(pg, 2), 13, 2, kPale);
	cv.rect(10, 34, kHelpW - 10, 35, kDark);
	cv.rect(10, 35, kHelpW - 10, 36, kLight);
	// Le texte de chacune ; plus petit si la page déborde.
	const int top = 42, bottom = kHelpBtnY0 - 6;
	std::vector<std::vector<std::string>> texts;
	int sc = 2, lineH = 0, used = 0;
	for (; sc >= 1; sc--) {
		lineH = Canvas::textH(sc) + 2;
		texts.clear();
		used = 0;
		for (int i = tipPage * perPage; i < std::min(count, (tipPage + 1) * perPage); i++) {
			texts.push_back(Canvas::wrap(latin1(tipText(L, list[i].tip, draft, leftHanded, dungeonMode, true, dungeonMode || windowsOn(), !dungeonMode && !windowsOn(), columnView()).c_str()), kHelpW - 48, sc));
			used += Canvas::textH(2) + 3 + (int)texts.back().size() * lineH;
		}
		if (used + 4 * 4 <= bottom - top)
			break;
	}
	const int gap = texts.size() > 1 ? std::max(2, std::min(16, (bottom - top - used) / (int)(texts.size() - 1))) : 0;
	int y = top;
	for (size_t k = 0; k < texts.size(); k++) {
		const auto &e = list[tipPage * perPage + (int)k];
		cv.gtext(latin1(tr(L, e.en, e.fr, e.de)), 14, y, 2, kGold);
		y += Canvas::textH(2) + 3;
		for (const std::string &l : texts[k]) {
			cv.gtext(l, 26, y, sc < 1 ? 1 : sc, kPale);
			y += lineH;
		}
		y += gap;
	}
	const char *labels[3] = {tr(L, "< Previous", "< Précédentes", "< Zurück"), tr(L, "Next >", "Suivantes >", "Weiter >"), tr(L, "Close", "Fermer", "Schließen")};
	for (int k = 0; k < 3; k++) {
		cv.bevel(kHelpBtnX[k][0], kHelpBtnY0, kHelpBtnX[k][1], kHelpBtnY1, 2, true);
		cv.gcenterFit(latin1(labels[k]), kHelpBtnX[k][0], kHelpBtnX[k][1], (kHelpBtnY0 + kHelpBtnY1 - Canvas::textH(2)) / 2, kHelpBtnX[k][1] - kHelpBtnX[k][0] - 8, 2, kGold);
	}
	upload(tipListTex, cv.px, kHelpW, kHelpH, "astuces");
	tipListDirty = false;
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
	cv.gcenterFit(pname, kEditArrowX[0][1] + 6, kEditArrowX[1][0] - 6, (kEditProfY0 + kEditProfY1 - th) / 2, kEditArrowX[1][0] - kEditArrowX[0][1] - 24, 2, kBlue);
	// Les boutons
	for (int sl = 0; sl < kSlotCount; sl++) {
		const int y0 = kEditRowY0 + sl * kEditRowH, by0 = y0 + 3, by1 = y0 + kEditRowH - 3, ty = (by0 + by1 - th) / 2;
		const std::string n = latin1(slotName(L, sl)), v = latin1(fnShort(L, draft[sl], dungeonMode, -1));
		cv.gtextFit(n, 22, ty, kEditValX0 - 34, 2, kGold);
		cv.bevel(kEditValX0, by0, kEditValX1, by1, 2, true);
		cv.gcenterFit(v, kEditValX0 + 8, kEditValX1 - 34, ty, kEditValX1 - kEditValX0 - 50, 2, kPale);
		for (int k = 0; k < 5; k++) // (la flèche d'une liste déroulante)
			cv.rect(kEditValX1 - 30 + 2 * k, (by0 + by1) / 2 - 5 + 2 * k, kEditValX1 - 12 - 2 * k, (by0 + by1) / 2 - 3 + 2 * k, kLight);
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
		cv.gcenterFit(l, kEditBtnX[k][0], kEditBtnX[k][1], (kEditBtnY0 + kEditBtnY1 - th) / 2, kEditBtnX[k][1] - kEditBtnX[k][0] - 12, 2, off ? kDark : kGold);
	}
	const char *hint = naming ? tr(L, "Type the name on the keyboard: Enter saves, Esc cancels.", "Tape le nom au clavier : Entrée enregistre, Échap annule.", "Tippe den Namen: Eingabe speichert, Esc bricht ab.")
	                          : tr(L, "Click a button's action to choose another. Classic stays as it is.", "Clique sur l'action d'un bouton pour en choisir une autre. Classique ne change pas.", "Klicke auf eine Aktion, um sie zu ändern. Klassisch bleibt, wie es ist.");
	cv.gcenter(latin1(hint), 0, kHelpW, kEditBtnY1 + 14, 1, kPale);
	if (dropSlot >= 0) { // (1.31) la liste ouverte, par-dessus : toutes les actions, celle du bouton en bleu
		const int y0 = dropY0(dropSlot);
		cv.bevel(kEditValX0, y0, kEditValX1, y0 + kFnCount * kDropRowH + 8, 4, true);
		for (int f = 0; f < kFnCount; f++) {
			const std::string v = latin1(fnShort(L, f, dungeonMode, -1));
			const int y = y0 + 4 + f * kDropRowH;
			if (f == draft[dropSlot])
				cv.rect(kEditValX0 + 4, y, kEditValX1 - 4, y + kDropRowH, kDark);
			cv.gcenterFit(v, kEditValX0 + 8, kEditValX1 - 8, y + (kDropRowH - th) / 2, kEditValX1 - kEditValX0 - 24, 2, f == draft[dropSlot] ? kBlue : kPale);
		}
	}
	upload(editTex, cv.px, kHelpW, kHelpH, "boutons");
	editDirty = false;
}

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

// (1.30.1) Le menu du jeu : l'engrenage d'acier d'avant la 1.21.1 (doré de la 1.28.2 à la 1.30.0). Le même, plus petit, dans
// l'image du jeu (gui_lol.cpp). La disquette fait la sauvegarde rapide.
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

// (1.6.2) Annuler le chargement : une flèche qui revient en arrière, claire comme l'engrenage
static const char *const kUndo[16] = {
	"................",
	"................",
	".....A..........",
	"....AA..........",
	"...AAAAAAAAAA...",
	"..AAAAAAAAAAAA..",
	"...AAAAAAAAAAAA.",
	"....AA......AAA.",
	".....A.......AA.",
	".............AA.",
	".............AA.",
	"............AAA.",
	"....AAAAAAAAAA..",
	"....AAAAAAAAA...",
	"................",
	"................",
};

static Rgb glyphColor(int which, char c) {
	if (which == 2)
		return Rgb{222, 224, 228};
	return c == 'L' ? Rgb{184, 176, 216} : c == 'W' ? Rgb{150, 142, 190} : c == 'S' ? Rgb{168, 168, 184} : c == 'D' ? Rgb{48, 48, 64} : Rgb{56, 60, 104};
}

// L'image d'un bouton du poignet : 0 l'engrenage (le menu du jeu), 1 la disquette
// (la sauvegarde rapide), 2 annuler le chargement. (1.8 : à part, la
// page des contrôles montre les mêmes.)
Canvas Ui::Impl::wristButton(int which) const {
	const int N = kGearSize, S = 3, ox = (N - 16 * S) / 2 + 1, oy = (N - 16 * S) / 2;
	{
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
					const char c = which == 0 ? gearCell(x, y) : which == 2 ? kUndo[y][x] : kFloppy[y][x];
					if (c == '.')
						continue;
					const Rgb col = !pass ? kDark : which == 0 ? gearColor(c) : glyphColor(which, c); // (l'ombre d'abord)
					const int px = gx + x * sc - (pass ? 0 : 2), py = gy + y * sc + (pass ? 0 : 2);
					cv.rect(px, py, px + sc, py + sc, col);
				}
		return cv;
	}
}

void Ui::Impl::renderGear() {
	// Deux boutons de terre cuite, sans cadre : l'engrenage (le menu du jeu) et la disquette (une
	// sauvegarde rapide) ; et (1.6.2) la flèche qui annule un chargement.
	const int N = kGearSize;
	for (int which = 0; which < 3; which++) {
		const Canvas cv = wristButton(which);
		if (which == 2) {
			upload(undoTex, cv.px, N, N, "annuler le chargement");
			continue;
		}
		upload(which == 0 ? gearTex : floppyTex, cv.px, N, N, which == 0 ? "engrenage" : "disquette");
		{ // (1.1 : l'engrenage aussi, grisé pendant le menu du jeu)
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
	cv.grid = true;
	cv.window();
	static const char *const modes[3][3] = {{"Immersive", "Classic", "Mixed reality"}, {"Immersif", "Classique", "Réalité mixte"}, {"Immersiv", "Klassisch", "Mixed Reality"}};
	static const char *const views[3][4] = {{"Big screen", "Windows", "486 PC", "Column"}, {"Grand écran", "Fenêtres", "PC 486", "Colonne"}, {"Großbild", "Fenster", "486er-PC", "Spalte"}};
	const int L = language, lg = L == kLangFrench ? 1 : L == kLangGerman ? 2 : 0, mode = dungeonMode ? 0 : vrMode, view = classicView < 0 || classicView > 3 ? 0 : classicView;
	// (1.28) En immersif, à la place de la vue, l'interface : la colonne ou le grand bloc.
	const char *hud = hudMode == 4 ? tr(L, "Column", "Colonne", "Spalte") : tr(L, "Grouped", "Regroupée", "Gruppiert");
	const char *names[2] = {tr(L, "VR mode", "Mode VR", "VR-Modus"), dungeonMode ? tr(L, "Interface", "Interface", "Oberfläche") : tr(L, "View (L3)", "Vue (L3)", "Ansicht (L3)")};
	const char *values[2] = {modes[lg][mode < 0 || mode > 2 ? 1 : mode], dungeonMode ? hud : views[lg][view]};
	const int split = kMenuSplit, th = Canvas::textH(2);
	auto setting = [&](const std::string &n, const std::string &v, int ty, int by0, int by1, int split = kMenuSplit) {
		cv.grightFit(n, split - 10, ty, split - 20, 2, kGold);
		cv.bevel(split, by0, kMenuW - 12, by1, 2, true);
		cv.gcenterFit(v, split, kMenuW - 12, ty, kMenuW - 24 - split, 2, kGold);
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
			const int i = menuItem(r), y0 = r * kMenuRowH, by0 = y0 + 3, by1 = y0 + kMenuRowH - 3, ty = (by0 + by1 - th) / 2;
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
			} else if (i == 40) { // (1.38) la vraie pièce assombrie
				const std::string v = "<   " + std::to_string(-10 * c.roomDim) + " %   >";
				setting(latin1(tr(L, "Room light", "Pièce", "Zimmer")), v, ty, by0, by1);
			} else if (i == 26)
				setting(latin1(tr(L, "Headset off", "Casque retiré", "Abgesetzt")), latin1(c.presencePause ? tr(L, "Pause", "Pause", "Pause") : tr(L, "No pause", "Sans pause", "Ohne Pause")), ty, by0, by1);
			else if (i == 27)
				setting(latin1(tr(L, "3D sound", "Son 3D", "3D-Klang")), latin1(yesNo[lg][c.spatialAudio ? 1 : 0]), ty, by0, by1);
			else if (i == 14)
				setting(latin1(tr(L, "Tips", "Astuces", "Tipps")), latin1(yesNo[lg][c.tips ? 1 : 0]), ty, by0, by1);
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
			const int i = menuItem(r), y0 = r * kMenuRowH, by0 = y0 + 3, by1 = y0 + kMenuRowH - 3, ty = (by0 + by1 - th) / 2;
			if (i >= 31 && i <= 38) {
				const int k = i >= 35 ? 1 : 0, a = (i - 31) % 4;
				static const char *const axes[3][4] = {{"left-right", "up-down", "near-far", "turn"}, {"gauche-droite", "haut-bas", "avant-arrière", "rotation"}, {"links-rechts", "oben-unten", "vor-zurück", "Drehung"}};
				const std::string n = latin1((std::string(k ? tr(L, "Map", "Carte", "Karte") : tr(L, "Menus", "Menus", "Menüs")) + ", " + axes[lg][a]).c_str());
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
				setting(n, latin1(v), ty, by0, by1, kWristSplit);
			} else {
				cv.bevel(12, by0, kMenuW - 12, by1, 2, true);
				cv.gcenter(latin1(tr(L, "Back", "Retour", "Zurück")), 12, kMenuW - 12, ty, 2, kGold);
			}
		}
	} else {
	cv.gcenter(latin1(tr(L, "VR controls", "Réglages VR", "VR-Optionen")), 0, kMenuW, (kMenuRowH - th) / 2 + 2, 2, kWhite);
	for (int r = 1; r < kMenuRows; r++) {
		const int i = menuItem(r), y0 = r * kMenuRowH, by0 = y0 + 3, by1 = y0 + kMenuRowH - 3, ty = (by0 + by1 - th) / 2;
		if (i == 10) {
			// (0.94 : la minicarte flottante, ou au-dessus d'un poignet)
			// (0.96 : le poignet de l'engrenage, selon la main)
			static const char *const maps[3][3] = {{"Floating", "Wrist", "Classic"}, {"Flottante", "Poignet", "Classique"}, {"Schwebend", "Handgelenk", "Klassisch"}};
			const std::string n = latin1(tr(L, "Map", "Carte", "Karte")), v = latin1(maps[lg][mapClassic ? 2 : mapWrist ? 1 : 0]);
			cv.grightFit(n, split - 10, ty, split - 16, 2, kGold);
			cv.bevel(split, by0, kMenuW - 12, by1, 2, true);
			cv.gcenterFit(v, split, kMenuW - 12, ty, kMenuW - 24 - split, 2, kGold);
		} else if (i <= 4) {
			static const char *const cines[3][4] = {{"Medium", "Large, far", "Small, near", "Off"}, {"Moyen", "Grand, loin", "Petit, proche", "Sans"}, {"Mittel", "Groß, fern", "Klein, nah", "Aus"}};
			static const char *const intros[3][2] = {{"Scenery", "Dark"}, {"Décor", "Noir"}, {"Kulisse", "Dunkel"}};
			const std::string n = latin1(i <= 2 ? names[i - 1] : i == 3 ? tr(L, "Cinema", "Cinéma", "Kino") : tr(L, "Intro, menus", "Intro, menus", "Intro, Menüs"));
			const std::string v = latin1(i <= 2 ? values[i - 1] : i == 3 ? cines[lg][cinemaSize < 0 || cinemaSize > 3 ? 0 : cinemaSize] : intros[lg][cinemaIntro ? 1 : 0]);
			cv.grightFit(n, split - 10, ty, split - 16, 2, kGold);
			cv.bevel(split, by0, kMenuW - 12, by1, 2, true);
			cv.gcenterFit(v, split, kMenuW - 12, ty, kMenuW - 24 - split, 2, kGold);
		} else {
			const std::string l = latin1(i == 5 ? tr(L, "Controller mapping", "Manettes et boutons", "Steuerung und Tasten") : i == 12 ? tr(L, "Tips", "Astuces", "Tipps") : i == 6 ? creditsTitle(L) :
			                             i == 11 ? tr(L, "Comfort", "Confort", "Komfort") :
			                             i == 9 ? "Signaler un bug" :
			                             i == 13 ? (freshAsked ? tr(L, "Sure? Current game lost", "Sûr ? Partie en cours perdue", "Sicher? Laufendes Spiel weg") : tr(L, "Start over, like new", "Tout recommencer à neuf", "Ganz neu beginnen")) : tr(L, "Close", "Fermer", "Schließen"));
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
		cv.gcenter(t, 0, kMenuW, kMenuH - kMenuFootH + 6, 1, kPale);
		const std::string u = latin1(tr(L, "Unofficial fan project, not affiliated with EA, Westwood or Virgin", "Projet de fan non officiel, non affilié à EA, Westwood ou Virgin", "Inoffizielles Fanprojekt, nicht mit EA, Westwood oder Virgin verbunden"));
		// (1.6) Sur deux lignes, coupé à la virgule : sur une seule, la mention dépassait des deux côtés
		const size_t comma = u.find(", ");
		cv.gcenter(comma == std::string::npos ? u : u.substr(0, comma + 1), 0, kMenuW, kMenuH - kMenuFootH + 19, 1, kPale);
		if (comma != std::string::npos)
			cv.gcenter(u.substr(comma + 2), 0, kMenuW, kMenuH - kMenuFootH + 32, 1, kPale);
	}
	upload(menuTex, cv.px, kMenuW, kMenuH, "menu");
	menuDirty = false;
}

// Invitation du premier lancement : un engrenage et deux lignes.

int Ui::Impl::noticeH() const { return noticeKind == 1 ? kCreditsH : noticeKind >= 2 ? kDevH : kNoticeH; }

static const int kTicketX[4][2] = {{12, 72}, {78, 128}, {352, 402}, {408, 468}};
static const char *const kTicketText[4] = {"-10", "-1", "+1", "+10"};

void Ui::Impl::renderDev(Canvas &cv) {
	const int W = kNoticeW, th = Canvas::textH(2);
	auto button = [&](int x0, int x1, const std::string &l) {
		cv.bevel(x0, kDevFootY, x1, kDevFootY + 40, 2, true);
		cv.gcenterFit(l, x0, x1, kDevFootY + (40 - th) / 2, x1 - x0 - 8, 2, kGold);
	};
	// Le rapport
	cv.gcenter(latin1("Signaler un bug"), 0, W, 12, 2, kWhite);
	cv.gtext(latin1("Billet de la feuille :"), 16, 48, 2, kPale); // (1.31 ; avant, un point de la liste de contrôle)
	for (int k = 0; k < 4; k++) {
		cv.bevel(kTicketX[k][0], 72, kTicketX[k][1], 112, 2, true);
		cv.gcenter(kTicketText[k], kTicketX[k][0], kTicketX[k][1], 72 + (40 - th) / 2, 2, kGold);
	}
	cv.bevel(kTicketX[1][1] + 6, 72, kTicketX[2][0] - 6, 112, 2, false, kDark);
	const std::string item = devTicket > 0 ? latin1("n° ") + std::to_string(devTicket) : latin1("Aucun");
	cv.gcenter(item, kTicketX[1][1] + 6, kTicketX[2][0] - 6, 72 + (40 - th) / 2, 2, kGold);
	// Le nom du rapport (le nom du fichier) et la note : un clic choisit où écrit le clavier.
	cv.gtext(latin1("Nom du rapport :"), 16, 120, 2, devFocus == 1 ? kGold : kPale);
	cv.bevel(12, 142, W - 12, 180, 2, false, kDark);
	{
		const std::string nm = latin1((devName + (devFocus == 1 ? "_" : "")).c_str());
		cv.gtextFit(nm, 22, 150, W - 44, 2, kWhite);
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
		cv.gcenterFit(latin1(devStatus.c_str()), 0, W, 432, W - 24, 2, kBlue);
	button(12, 300, latin1("Enregistrer le rapport"));
	button(318, W - 12, latin1("Fermer"));
}

void Ui::Impl::devClick(float x, float y, UiFrameOutput &out) {
	const bool foot = y >= kDevFootY && y <= kDevFootY + 40;
	// (1.6) Un clic dans le nom ou la note rouvre aussi le clavier, s'il a été fermé
	if (y >= 142 && y <= 180) {
		devFocus = 1;
		noticeDirty = true;
		out.action = kUiActionOpenKeyboard;
		return;
	}
	if (y >= 210 && y <= 420) {
		devFocus = 0;
		noticeDirty = true;
		out.action = kUiActionOpenKeyboard;
		return;
	}
	if (y >= 72 && y <= 112) {
		static const int step[4] = {-10, -1, 1, 10};
		for (int k = 0; k < 4; k++)
			if (x >= kTicketX[k][0] && x < kTicketX[k][1])
				devTicket = std::max(0, std::min(999, devTicket + step[k]));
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

// (application d'essai) La fiche « Mon test » : un billet à la fois, trois réponses, et de quoi passer ou revenir.
// Ses boutons : la réponse en haut ; en bas, passer, fermer, finir. Au bilan, revenir et fermer.
struct TestButton {
	int x0, x1, y0, y1, does; // does : 1 à 3 la réponse, 4 avant, 5 après, 6 fermer, 7 j'ai terminé
	const char *text;
};
static const TestButton kTestButtons[] = {
    {12, 158, 404, 458, 1, "Marche"}, {166, 312, 404, 458, 2, "Presque"}, {320, 468, 404, 458, 3, "Ne marche pas"},
    {12, 92, 484, 526, 4, "<"},       {100, 180, 484, 526, 5, ">"},        {188, 308, 484, 526, 6, "Fermer"}, {316, 468, 484, 526, 7, "J'ai terminé"}};

static bool testShows(const TestButton &b, bool empty, bool end) { return b.does == 6 || (!empty && (!end || b.does == 4)); }

void Ui::Impl::renderTest(Canvas &cv) {
	const int W = kNoticeW, th = Canvas::textH(2), row = th + 2, bottom = 380;
	cv.gcenterFit(latin1(testTitle.c_str()), 0, W, 12, W - 24, 2, kWhite);
	cv.rect(12, 36, W - 12, 37, kDark);
	cv.rect(12, 37, W - 12, 38, kLight);
	int y = 46;
	// (jamais sur les boutons : un texte trop long est coupé, avec trois points ; « | » : une nouvelle ligne)
	auto lines = [&](const std::string &s, Rgb col) {
		for (size_t i = 0; i <= s.size();) {
			const size_t e = std::min(s.find('|', i), s.size());
			for (const std::string &l : Canvas::wrap(latin1(s.substr(i, e - i).c_str()), W - 36, 2)) {
				if (y + row > bottom)
					return;
				const bool last = y + 2 * row > bottom;
				cv.gtext(last ? "..." : l, 18, y, 2, col);
				y += row;
			}
			i = e + 1;
		}
	};
	if (!testPlace.empty())
		lines(testPlace, kPale);
	if (!testSave.empty())
		lines("Partie à charger : " + testSave, kPale);
	y += 8;
	lines(testTodo, kWhite);
	y += 8;
	if (!testSee.empty()) {
		lines("Tu devrais voir :", kPale);
		lines(testSee, kGold);
	}
	if (!testStatus.empty())
		cv.gcenterFit(latin1(testStatus.c_str()), 0, W, 382, W - 24, 2, kBlue);
	for (const TestButton &b : kTestButtons) {
		if (!testShows(b, testTodo.empty(), testEnd))
			continue;
		const bool given = b.does == testAnswer && !testEnd;
		cv.bevel(b.x0, b.y0, b.x1, b.y1, 2, !given);
		cv.gcenterFit(latin1(b.text), b.x0, b.x1, (b.y0 + b.y1 - th) / 2, b.x1 - b.x0 - 12, 2, given ? kWhite : kGold);
	}
}

void Ui::Impl::testClick(float x, float y, UiFrameOutput &out) {
	for (const TestButton &b : kTestButtons) {
		if (!testShows(b, testTodo.empty(), testEnd) || x < (float)b.x0 || x > (float)b.x1 || y < (float)b.y0 || y > (float)b.y1)
			continue;
		if (b.does <= 3)
			out.testAnswer = b.does;
		else if (b.does <= 5)
			out.testBrowse = b.does == 4 ? -1 : 1;
		else if (b.does == 7)
			out.testDone = true;
		else
			noticeOpen = false;
	}
}

void Ui::Impl::renderNotice() {
	const int nh = noticeH();
	Canvas cv{kNoticeW, nh, std::vector<uint8_t>((size_t)kNoticeW * nh * 4)};
	cv.window();
	if (noticeKind >= 3) {
		noticeKind == 4 ? renderTest(cv) : renderDev(cv);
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
	for (const std::string &l : Canvas::wrap(latin1(tr(language, "Click the left stick (L3) to go from the big screen to the windows, the column, then the 486 PC.",
	                                                   "Clique sur le joystick gauche (L3) pour passer du grand écran aux fenêtres, à la colonne, puis au PC 486.",
	                                                   "Klicke auf den linken Stick (L3), um vom Großbild zu den Fenstern, zur Spalte und dann zum 486er-PC zu wechseln.")),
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

// (1.9) Le texte d'une astuce, dans la langue du jeu : le bouton nommé est celui du profil actif, le poignet
// celui du joueur. Une phrase pour le moment, une pour le geste.
static std::string tipText(int L, int tip, const uint8_t *map, bool left, bool immersive, bool many, bool onArm, bool screen, bool column) {
	auto slotOf = [&](int fn) {
		for (int s = 0; s < kSlotCount; s++)
			if (map[s] == fn)
				return s;
		return -1;
	};
	auto name = [&](int s) -> std::string {
		switch (s) {
		case kSlotA: return "A";
		case kSlotB: return "B";
		case kSlotX: return "X";
		case kSlotY: return "Y";
		case kSlotGrip: return tr(L, "a grip", "une poignée", "einen Griff");
		case kSlotL3: return tr(L, "the left stick click", "le clic du joystick gauche", "den linken Stick-Klick");
		default: return tr(L, "the right stick click", "le clic du joystick droit", "den rechten Stick-Klick");
		}
	};
	const std::string wrist = left ? tr(L, "right wrist", "poignet droit", "rechten Handgelenk") : tr(L, "left wrist", "poignet gauche", "linken Handgelenk");
	const std::string other = left ? tr(L, "left wrist", "poignet gauche", "linken Handgelenk") : tr(L, "right wrist", "poignet droit", "rechten Handgelenk"); // (la boussole, l'atlas, la lanterne)
	switch (tip) {
	case kTipAttack: {
		const std::string b = name(slotOf(kFnAttack));
		return tr(L, "To arms! The game waits for you. Press ", "Aux armes ! Le jeu t'attend. Appuie sur ", "Zu den Waffen! Das Spiel wartet auf dich. Drücke ") + b +
		       tr(L, ": the framed character strikes, then needs a moment before the next blow (the weapon turns grey).",
		          " : le personnage encadré frappe, puis il lui faut un moment avant le coup suivant (son arme devient grise).",
		          ": Die eingerahmte Figur schlägt zu und braucht dann einen Moment bis zum nächsten Hieb (ihre Waffe wird grau).");
	}
	case kTipGrips: {
		const int s = slotOf(kFnNextChar);
		if (s == kSlotGrip)
			return tr(L, "You are not alone: the left and right grips choose who fights.", "Tu n'es pas seul : les poignées gauche et droite choisissent qui se bat.",
			          "Du bist nicht allein: Der linke und der rechte Griff wählen, wer kämpft.");
		return tr(L, "You are not alone: press ", "Tu n'es pas seul : appuie sur ", "Du bist nicht allein: Drücke ") + name(s) +
		       tr(L, " to choose who fights.", " pour choisir qui se bat.", ", um zu wählen, wer kämpft.");
	}
	case kTipSpell: {
		// (1.9.2 : aussi comment choisir le niveau)
		const std::string b = name(slotOf(kFnMagic));
		const int s = slotOf(kFnNextSpell);
		// (1.28.2 : le niveau au joystick droit ; avant, B tenu)
		std::string t = tr(L, "Magic: ", "La magie : ", "Magie: ") + b + tr(L, " opens the levels; the right stick, up or down, picks one; ", " ouvre les niveaux ; le joystick droit, vers le haut ou le bas, en choisit un ; ", " öffnet die Stufen; der rechte Stick, hoch oder runter, wählt eine; ") + b +
		                tr(L, " again casts it. A grey level is still too hard.", " encore le lance. Un niveau gris est encore trop fort.", " noch einmal wirkt sie. Eine graue Stufe ist noch zu schwer.");
		if (many && s >= 0)
			t += std::string(" ") + tr(L, "Levels closed, ", "Niveaux fermés, ", "Stufen geschlossen: ") + name(s) + tr(L, " goes to the next spell.", " passe au sort suivant.", " wählt den nächsten Zauber.");
		return t;
	}
	case kTipPotion: // (1.30 : sans bouton)
		return tr(L, "This can be used: hold the trigger on a character, or push the right stick up.", "Cela s'utilise : garde la gâchette enfoncée sur un personnage, ou pousse le joystick droit vers le haut.",
		          "Das lässt sich benutzen: Halte den Abzug auf einer Figur gedrückt oder schiebe den rechten Stick nach oben.");
	case kTipRest:
		return (screen ? std::string(tr(L, "You are wounded. The ZZZ at the bottom of the screen", "Tu es blessé. Le ZZZ en bas de l'écran", "Du bist verletzt. Das ZZZ unten im Bild"))
		               : tr(L, "You are wounded. The ZZZ on your ", "Tu es blessé. Le ZZZ de ton ", "Du bist verletzt. Das ZZZ an deinem ") + wrist) +
		       tr(L, " lets you sleep: the best way to get health and magic back. In a dangerous place, though, enemies may wake you.",
		          " fait dormir : le meilleur moyen de retrouver vie et magie. Mais dans un lieu peu sûr, des ennemis peuvent te réveiller.",
		          " lässt dich schlafen: So kehren Leben und Magie am besten zurück. An unsicheren Orten können dich aber Feinde wecken.");
	case kTipFlee:
		return tr(L, "A fight going badly? You may also flee: step back, or turn around, right stick down.",
		          "Un combat tourne mal ? Tu peux aussi fuir : recule, ou fais demi-tour, joystick droit vers le bas.",
		          "Ein Kampf läuft schlecht? Du darfst auch fliehen: zurückgehen oder umdrehen, rechter Stick nach unten.");
	case kTipFloppy:
		return tr(L, "The floppy on your ", "La disquette de ton ", "Die Diskette an deinem ") + wrist +
		       tr(L, " saves your game in one click. Held one second, it loads it back.", " sauvegarde ta partie d'un clic. Tenue une seconde, elle la recharge.",
		          " speichert mit einem Klick. Eine Sekunde gehalten, lädt sie den Stand.");
	case kTipInventory:
		if (column) // (1.24)
			return tr(L, "This part of your bag is full. Under it, the arrows show the rest; the button above opens the whole bag.",
			          "Cette partie de ton sac est pleine. Dessous, les flèches montrent la suite ; le bouton du dessus ouvre tout le sac.",
			          "Dieser Teil deiner Tasche ist voll. Darunter zeigen die Pfeile den Rest; der Knopf darüber öffnet die ganze Tasche.");
		return tr(L, "This row of your bag is full. The arrows on its right show the others. The tab on its left opens the whole bag.",
		          "Cette rangée de ton sac est pleine. Les flèches à sa droite montrent les autres. L'onglet à sa gauche ouvre tout le sac.",
		          "Diese Reihe deiner Tasche ist voll. Die Pfeile rechts zeigen die anderen. Der Reiter links öffnet die ganze Tasche.");
	case kTipAtlas:
		if (onArm && immersive && slotOf(kFnView) >= 0) // (1.10 : le bouton qui l'ouvre aussi)
			return tr(L, "The magic atlas! It is on your ", "L'atlas magique ! Il est sur ton ", "Der magische Atlas! Er ist an deinem ") + other +
			       tr(L, ". Click it, or use ", ". Clique-le, ou utilise ", ". Klicke darauf oder nutze ") + name(slotOf(kFnView)) +
			       tr(L, ", to open the map.", ", pour ouvrir la carte.", ", um die Karte zu öffnen.");
		if (onArm)
			return tr(L, "The magic atlas! It is on your ", "L'atlas magique ! Il est sur ton ", "Der magische Atlas! Er ist an deinem ") + other +
			       tr(L, ". Aim at it and click: it opens the map.", ". Vise-le et clique : il ouvre la carte.", ". Ziele darauf und klicke: Er öffnet die Karte.");
		return tr(L, "The magic atlas! Click on this book, right of the view: it opens the map.", "L'atlas magique ! Clique sur ce livre, à droite de la vue : il ouvre la carte.",
		          "Der magische Atlas! Klicke auf dieses Buch rechts neben der Ansicht: Es öffnet die Karte.");
	case kTipLantern:
		return tr(L, "You have found a lantern. It lights dark places by itself, and dims as its oil runs low. Click it to see how much is left.",
		          "Tu as trouvé une lanterne. Elle éclaire d'elle-même les lieux sombres et faiblit quand l'huile baisse. Clique-la pour voir ce qu'il en reste.",
		          "Du hast eine Laterne gefunden. Sie erhellt dunkle Orte von selbst und wird schwächer, wenn das Öl zur Neige geht. Klicke sie an, um den Rest zu sehen.");
	case kTipComfort:
		return tr(L, "Make yourself at ease: the gear, then VR controls, has the comfort options, the left hand and the buttons.",
		          "Mets-toi à l'aise : l'engrenage, puis Réglages VR, offre les options de confort, la main gauche et les boutons.",
		          "Mach es dir bequem: Zahnrad, dann VR-Optionen: Komfort, linke Hand und Tasten.");
	// (1.11) Ce que dit le manuel du jeu, dans nos mots, avec nos boutons.
	case kTipMenuWin:
		return tr(L, "A golden corner, trigger held, resizes this window; trigger held on a window or its bar moves it. It works for all of them: scenes, party, bag. Finer settings: VR controls, Comfort.",
		          "Un coin doré, gâchette tenue, change la taille de cette fenêtre ; sa barre la monte ou la descend. C'est pareil pour les scènes, le groupe et le sac. Plus précis : Réglages VR, Confort.",
		          "Eine goldene Ecke, Abzug gehalten, ändert die Größe dieses Fensters; seine Leiste bewegt es. Das gilt auch für Szenen, Gruppe und Tasche. Genauer: VR-Optionen, Komfort.");
	case kTipAtlasUse:
		return tr(L, "The flashing arrow is you. The atlas draws what you explore from now on, with its legend; its arrows turn the pages of the other places.",
		          "La flèche qui clignote, c'est toi. L'atlas dessine ce que tu explores à partir de maintenant, avec sa légende ; ses flèches tournent les pages des autres lieux.",
		          "Der blinkende Pfeil bist du. Der Atlas zeichnet, was du ab jetzt erkundest, mit Legende; seine Pfeile blättern zu anderen Orten.");
	case kTipFallen: {
		std::string t = tr(L, "One of yours has fallen! Sleep will not be enough: it takes aloe, a salve, ginseng or a healing spell.",
		                   "Un des tiens est à terre ! Dormir ne suffira pas : il faut de l'aloès, un baume, du ginseng ou un sort de soin.",
		                   "Einer von euch liegt am Boden! Schlaf reicht nicht: Es braucht Aloe, eine Salbe, Ginseng oder einen Heilzauber.");
		t += tr(L, " Remedy in hand, hold the trigger on the portrait.", " Le remède en main, garde la gâchette enfoncée sur son portrait.", " Mit dem Mittel in der Hand den Abzug auf dem Porträt gedrückt halten.");
		return t;
	}
	case kTipBehind:
		return tr(L, "Behind you! A red flash at the edge of your sight means an enemy is striking your back. Turn around: right stick down.",
		          "Derrière toi ! Un éclair rouge au bord de la vue veut dire qu'un ennemi te frappe dans le dos. Retourne-toi : joystick droit vers le bas.",
		          "Hinter dir! Ein rotes Aufblitzen am Rand der Sicht heißt: Ein Feind trifft dich im Rücken. Dreh dich um: rechter Stick nach unten.");
	case kTipMenuLater:
		return tr(L, "The game menu comes back after this scene.", "Le menu du jeu revient après cette scène.", "Das Spielmenü ist nach dieser Szene wieder da.");
	default: return "";
	}
}

void Ui::Impl::renderTip(int tip, bool many, bool onArm) {
	const int L = language;
	const std::string text = tipText(L, tip, draft, leftHanded, dungeonMode, many, onArm, !dungeonMode && !windowsOn(), columnView());
	const std::string key = std::to_string(tip) + (leftHanded ? "g" : "d") + (zzzPx.empty() ? "" : "z") + (btnBg.empty() ? "" : "b") + ((tip == kTipAtlas || tip == kTipAtlasUse || tip == kTipLantern) ? std::to_string(stripStamp) : std::string()) + text;
	if (tipTex && key == tipKey)
		return;
	tipKey = key;
	const int x0 = 84, ico = 56;
	const std::vector<std::string> lines = Canvas::wrap(latin1(text.c_str()), kHintW - x0 - 14, 2);
	const int lineH = Canvas::textH(2) + 4;
	tipH = std::min(kTipMaxH, std::max(kHintH, 14 + (int)lines.size() * lineH + 22));
	Canvas cv{kHintW, tipH, std::vector<uint8_t>((size_t)kHintW * tipH * 4)};
	cv.window();
	int y = 12;
	for (size_t i = 0; i < lines.size(); i++, y += lineH)
		cv.gtext(lines[i], x0, y, 2, kWhite);
	const std::string foot = latin1(tr(L, "Aim here + trigger: close", "Vise ici + gâchette : fermer", "Hierher zielen + Abzug: schließen"));
	cv.gtext(foot, kHintW - 12 - Canvas::textW(foot, 1), tipH - 8 - Canvas::textH(1), 1, kPale);
	// L'image, à gauche : le bouton de la manette, ou la vraie icône du poignet
	const int iy = (tipH - ico) / 2, ix = 14;
	auto letter = [&](const std::string &s) {
		// une touche ronde, de laiton
		for (int v = 0; v < ico; v++)
			for (int u = 0; u < ico; u++) {
				const float a = (float)u - ico * 0.5f + 0.5f, b = (float)v - ico * 0.5f + 0.5f, r = sqrtf(a * a + b * b);
				if (r < ico * 0.5f)
					cv.rect(ix + u, iy + v, ix + u + 1, iy + v + 1, r > ico * 0.5f - 3.0f ? kDark : r > ico * 0.5f - 7.0f ? kGold : kFace);
			}
		const int sc = Canvas::fit(s, ico - 18, 4);
		cv.gcenter(s, ix, ix + ico, iy + (ico - Canvas::textH(sc)) / 2, sc, kWhite);
	};
	auto slotIcon = [&](int fn) {
		static const char *const names[kSlotCount] = {"A", "B", "X", "Y", "< >", "L3", "R3"};
		for (int s = 0; s < kSlotCount; s++)
			if (draft[s] == fn) {
				letter(names[s]);
				return;
			}
	};
	if (tip == kTipAttack)
		slotIcon(kFnAttack);
	else if (tip == kTipGrips)
		slotIcon(kFnNextChar);
	else if (tip == kTipSpell)
		slotIcon(kFnMagic);
	else if (tip == kTipPotion)
		slotIcon(kFnRecenter); // (le joystick droit)
	else if (tip == kTipFlee)
		slotIcon(kFnRecenter); // (le joystick droit)
	else if (tip == kTipFloppy)
		cv.icon(wristButton(1).px, kGearSize, kGearSize, ix, iy, ico);
	else if (tip == kTipRest && zzzPx.size() == 20 * 20 * 4)
		cv.icon(zzzPx, 20, 20, ix, iy, ico);
	else if (tip == kTipComfort || tip == kTipMenuLater)
		cv.icon(wristButton(0).px, kGearSize, kGearSize, ix, iy, ico);
	else if ((tip == kTipAtlas || tip == kTipAtlasUse || tip == kTipLantern) && stripPx.size() == (size_t)kStripW * kStripCell * 4) {
		std::vector<uint8_t> cell((size_t)kStripCell * kStripCell * 4);
		for (int v = 0; v < kStripCell; v++)
			memcpy(&cell[(size_t)v * kStripCell * 4], &stripPx[((size_t)v * kStripW + (tip == kTipLantern ? kIconLamp : kIconAtlas) * kStripCell) * 4], (size_t)kStripCell * 4);
		cv.icon(cell, kStripCell, kStripCell, ix, iy, ico);
	} else if (tip == kTipInventory) { // quatre cases pleines, et l'onglet
		cv.rect(ix, iy + 14, ix + 8, iy + 42, kGold);
		for (int k = 0; k < 4; k++) {
			const int cx = ix + 10 + (k & 1) * 23, cy = iy + 6 + (k >> 1) * 23;
			cv.bevel(cx, cy, cx + 22, cy + 22, 2, false);
			cv.rect(cx + 7, cy + 7, cx + 15, cy + 15, kGold);
		}
	} else if (tip == kTipBehind || tip == kTipFallen) { // un avertissement
		cv.bevel(ix, iy, ix + ico, iy + ico, 3, true);
		cv.gcenter("!", ix, ix + ico, iy + (ico - Canvas::textH(4)) / 2, 4, kWhite);
	} else { // une fenêtre, une équerre à son coin
		cv.bevel(ix + 6, iy + 10, ix + ico - 10, iy + ico - 12, 3, true, kDark);
		cv.rect(ix + ico - 20, iy + ico - 8, ix + ico - 4, iy + ico - 4, kGold);
		cv.rect(ix + ico - 8, iy + ico - 22, ix + ico - 4, iy + ico - 4, kGold);
	}
	upload(tipTex, cv.px, kHintW, tipH, ("astuce " + std::to_string(tip)).c_str());
}

void Ui::Impl::renderHint() {
	Canvas cv{kHintW, kHintH, std::vector<uint8_t>((size_t)kHintW * kHintH * 4)};
	cv.window();
	// Le bouton du poignet, à gauche
	cv.icon(wristButton(0).px, kGearSize, kGearSize, 10, (kHintH - 56) / 2, 56);
	hintOnArm = dungeonMode || windowsOn() || hintPending;
	const std::string l1 = latin1(!hintOnArm ? tr(language, "Menu button, left controller:", "Bouton menu, manette gauche :", "Menütaste, linker Controller:")
	                              : leftHanded ? tr(language, "Look at your right wrist:", "Regarde ton poignet droit :", "Schau auf dein rechtes Handgelenk:")
	                                           : tr(language, "Look at your left wrist:", "Regarde ton poignet gauche :", "Schau auf dein linkes Handgelenk:"));
	const std::string l2 = latin1(hintPending ? tr(language, "click the gear to choose how to play.", "clique l'engrenage pour choisir ton mode de jeu.", "klicke das Zahnrad an und wähle deinen Spielmodus.")
	                              : !hintOnArm ? tr(language, "it opens the game menu and VR settings.", "il ouvre le menu du jeu et les réglages VR.", "öffnet Spielmenü und VR-Einstellungen.")
	                                         : tr(language, "the gear opens the game menu.", "l'engrenage ouvre le menu du jeu.", "das Zahnrad öffnet das Spielmenü."));
	cv.gtextFit(l1, 80, 18, kHintW - 92, 2, kWhite);
	cv.gtextFit(l2, 80, 46, kHintW - 92, 2, kGold);
	upload(hintTex, cv.px, kHintW, kHintH, "invitation");
	hintDirty = false;
}


} // namespace lolvr

// lol-vr — interface détachée : les fenêtres recomposées de l'image du jeu (groupe, sorts, colonne, inventaire, atlas) et leurs découpes.

#include "ui_impl.h"

namespace lolvr {

void Ui::Impl::composeInv(const UiFrameInput &in) {
	Composite &c = comp[kCompInv];
	const int key = 1000 + (invExpanded ? 1 : 0) + invRow * 2 + (columnView() ? 2000 + colBag * 100 + (stonePx.empty() ? 0 : 50) : 0);
	if (c.tex && c.serial == in.invSerial && c.key == key)
		return;
	c.serial = in.invSerial;
	c.key = key;
	c.texW = kCompTexW[kCompInv];
	c.texH = kCompTexH[kCompInv];
	c.pieces.clear();
	if (columnView()) {
		// (1.24) Debout, comme dans Lands of Lore 2 : chaque rangée du sac est une colonne de huit cases. Une rangée : celle
		// choisie. Toutes : la première à droite, contre les personnages, les suivantes vers la gauche.
		const int cols = colBag == 2 ? 6 : 1;
		c.texW = c.texH = 176;
		c.w = 22 * cols;
		c.h = 176;
		c.px.assign((size_t)c.texW * c.texH * 4, 0);
		for (int k = 0; k < cols; k++) {
			const int row = cols == 1 ? invRow : k, x0 = (bagRight ? k : cols - 1 - k) * 22; // (1.28 : la barre rapide toujours contre les personnages)
			for (int y = 0; y < 176; y++)
				for (int x = 0; x < 22; x++) {
					const uint8_t *s = in.invRgb + ((size_t)(row * 22 + y % 22) * 176 + (size_t)(y / 22) * 22 + x) * 3;
					uint8_t *p = &c.px[((size_t)y * c.texW + x0 + x) * 4];
					p[0] = s[0]; p[1] = s[1]; p[2] = s[2]; p[3] = 255;
				}
		}
		// (1.25.1) La barre rapide, la première rangée, que le tri ne touche jamais : un cadre autour. (1.27.3 : de la pierre
		// de la colonne ; avant, un filet doré)
		if (cols > 1 || invRow == 0)
			for (int y = 0; y < 176; y++)
				for (int x = 0; x < 22; x++) {
					const int l = std::min(x, y), r = std::min(21 - x, 175 - y), e = std::min(l, r);
					if (e > 2)
						continue;
					uint8_t *p = &c.px[((size_t)y * c.texW + (bagRight ? 0 : cols - 1) * 22 + x) * 4];
					const uint8_t *q = stonePx.empty() ? nullptr : &stonePx[((size_t)(y % kStoneH) * kStoneW + (x + y / kStoneH * 7) % kStoneW) * 3];
					const int base[3] = {84, 66, 50};
					for (int k = 0; k < 3; k++) {
						const int v = q ? q[k] : base[k];
						p[k] = (uint8_t)std::min(255, e == 0 ? (l <= r ? v * 9 / 5 : v * 4 / 5) : e == 1 ? v * 5 / 4 : v * 2 / 5);
					}
				}
		upload(c.tex, c.px, c.texW, c.texH, "inventaire debout");
		return;
	}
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
	// (1.10 : plus de cadre doré autour de la rangée choisie, inventaire ouvert)
	// (1.1 : plus de cadre jaune sur la case visée — le curseur et l'objet tenu suffisent)
	upload(c.tex, c.px, c.texW, c.texH, "inventaire");
}

// (1.24) Les personnages l'un sous l'autre : chaque case du jeu entière (portrait, nom, barres, attaque et magie), sans la
// ligne de messages (elle a sa propre fenêtre, le temps d'un texte).
void Ui::Impl::composePartyColumn(const UiFrameInput &in, const uint8_t *game) {
	Composite &c = comp[kCompParty];
	const int n = in.characters < 1 ? 1 : in.characters > 4 ? 4 : in.characters;
	if (!game || in.gameW < 320 || in.gameH < 200) { // (pas encore d'image du jeu : la place vide, à sa taille)
		c.texW = 72;
		c.texH = 144;
		c.w = 66;
		c.h = kPartyH;
		c.px.assign((size_t)c.texW * c.texH * 4, 0);
		partyCut = true;
		upload(c.tex, c.px, c.texW, c.texH, "groupe debout");
		return;
	}
	auto src = [&](int x, int y) { return game + ((size_t)(y * in.gameH / 200) * in.gameW + (size_t)(x * in.gameW / 320)) * 4; };
	// Où le jeu les dessine : le bord du haut de chaque case, noir, ou bleu pâle pour le personnage choisi.
	int bx[4], nb = 0;
	for (int x = 0; x < 235 && nb < 4;) {
		const uint8_t *p = src(83 + x, 143);
		int e = x;
		while (e < 235) {
			const uint8_t *q = src(83 + e, 143);
			if (p[0] + p[1] + p[2] < 30 ? q[0] + q[1] + q[2] >= 30 : abs(q[0] - p[0]) + abs(q[1] - p[1]) + abs(q[2] - p[2]) >= 12)
				break;
			e++;
		}
		if (e - x >= 60 && e - x <= 70)
			bx[nb++] = x;
		x = e > x ? e : x + 1;
	}
	if (nb == 0) { // (leurs places, calculées comme le jeu)
		const int t = (235 - n * 66) / (n + 1);
		for (int i = 0; i < n; i++)
			bx[i] = i * 66 + t * (i + 1);
		nb = n;
	}
	c.texW = 72;
	c.texH = 144;
	c.w = 66;
	// (1.25.1) Toujours la hauteur de trois : un personnage au milieu, deux à égale distance des bords et l'un de l'autre.
	c.h = std::max((int)kPartyH, nb * 36 - 2);
	auto top = [&](int i) { return nb >= 3 ? i * 36 : (i + 1) * (c.h - nb * 34) / (nb + 1) + i * 34; };
	c.px.assign((size_t)c.texW * c.texH * 4, 0);
	for (int i = 0; i < nb; i++) {
		c.pieces.push_back({0, top(i), 66, 34, 83 + bx[i], 143, 66, 34});
		const uint8_t *e = src(83 + bx[i], 143);
		const bool chosen = e[0] + e[1] + e[2] >= 90 && abs(e[0] - e[1]) <= 30 && e[2] >= e[0] + 10;
		for (int y = 0; y < 34; y++)
			for (int x = 0; x < 66; x++) {
				uint8_t *p = &c.px[((size_t)(top(i) + y) * c.texW + x) * 4];
				const uint8_t *q = src(83 + bx[i] + x, 143 + y);
				p[0] = q[0]; p[1] = q[1]; p[2] = q[2]; p[3] = 255;
				if (chosen && (x == 0 || y == 0 || x == 65 || y == 33)) {
					p[0] = 160; p[1] = 185; p[2] = 255;
				}
			}
	}
	partyCut = true;
	upload(c.tex, c.px, c.texW, c.texH, "groupe debout");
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
	                (which == kCompColumn ? (blank ? 4096 : 0) : 0) + (columnView() ? 16384 : 0);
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
	if (which == kCompParty && columnView()) {
		composePartyColumn(in, game);
		return;
	}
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
					if (off) { // (1.17 : la colonne d'avant la fiche, au lieu d'un carré noir)
						const int ox = pc.sx - 288 + x * pc.sw / pc.dw, oy = pc.sy + y * pc.sh / pc.dh;
						const bool old = columnPx.size() == (size_t)32 * 122 * 3 && ox >= 0 && ox < 32 && oy >= 0 && oy < 122;
						for (int k = 0; k < 3; k++)
							p[k] = old ? columnPx[((size_t)oy * 32 + ox) * 3 + k] : 0;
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
					// (1.6) La colonne dans la barre classique, sous une scène sur toute la largeur : celle d'avant.
					if (which == kCompParty && classicBar() && pc.sx == 288 && in.sceneOverColumn && columnPx.size() == (size_t)32 * 122 * 3 &&
					    gx >= 288 && gx < 320 && gy >= 0 && gy < 122) {
						const uint8_t *q = &columnPx[((size_t)gy * 32 + (gx - 288)) * 3];
						p[0] = q[0]; p[1] = q[1]; p[2] = q[2];
						continue;
					}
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
	// (1.25) « Colonne » : le parchemin seul, sans la marge vide autour (il se pose au-dessus des personnages, à leur largeur).
	if (which == kCompSpells && columnView()) {
		int x0 = c.w, x1 = -1, y0 = c.h, y1 = -1;
		for (int y = 0; y < c.h && y < c.texH; y++)
			for (int x = 0; x < c.w && x < c.texW; x++)
				if (c.px[((size_t)y * c.texW + x) * 4 + 3]) {
					x0 = std::min(x0, x); x1 = std::max(x1, x);
					y0 = std::min(y0, y); y1 = std::max(y1, y);
				}
		if (x1 > x0 && y1 > y0) {
			for (int y = y0; y <= y1; y++)
				memmove(&c.px[(size_t)(y - y0) * c.texW * 4], &c.px[((size_t)y * c.texW + x0) * 4], (size_t)(x1 - x0 + 1) * 4);
			c.w = x1 - x0 + 1;
			c.h = y1 - y0 + 1;
			for (Piece &pc : c.pieces) {
				pc.dx -= x0;
				pc.dy -= y0;
			}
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
			// (1.10.1) Le personnage choisi : son bord est bleu pâle (couleur 212), pas noir. À deux, sa case
			// n'était pas trouvée, celle de l'autre oui : la sienne devenait transparente.
			if (e == x)
				while (e < W && abs(px(e, 22)[0] - px(x, 22)[0]) + abs(px(e, 22)[1] - px(x, 22)[1]) + abs(px(e, 22)[2] - px(x, 22)[2]) < 12)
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
		// (1.17) Le personnage choisi : le cadre bleu pâle du jeu un peu plus vif. (1.21 : un seul pixel)
		for (int i = 0; i < nb; i++) {
			const uint8_t *e = px(bx[i], 22);
			if (e[0] + e[1] + e[2] < 90 || abs(e[0] - e[1]) > 30 || e[2] < e[0] + 10)
				continue; // (noir : pas lui)
			for (int y = 22; y <= 55 && y < H; y++)
				for (int x = bx[i]; x <= bx[i] + 65; x++) {
					const int in2 = std::min(std::min(x - bx[i], bx[i] + 65 - x), std::min(y - 22, 55 - y));
					if (x < 0 || x >= W || in2 > 0)
						continue;
					uint8_t *p = px(x, y);
					p[0] = 160; p[1] = 185; p[2] = 255; p[3] = 255;
				}
		}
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
					if (!px(x, y)[3])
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



} // namespace lolvr

// lol-vr-3d — screen_layout.cpp (voir app.h)
#include "app.h"

#include <string.h>

namespace lolvrapp {

// Centre de ce que l'écran affiche (la vue du donjon seule est remontée).
// L'objet tenu par le pointeur, posé sur le point visé du donjon en 3D : le curseur du jeu (l'icône
// de l'objet) que le jeu ne dessine que sur son image à plat. Face au joueur, il garde la même
// taille apparente quelle que soit la distance ; son point chaud tombe sur le point visé.
// Le curseur du jeu (flèche, ou l'objet tenu), posé à plat au point visé : son point chaud sur le
// point, « pixel » mètres par pixel du jeu. Dessiné par-dessus tout, dans le dernier panneau.
void drawGameCursor(App &app, Vec3 pos, Vec3 right, Vec3 up, float pixel, float ring) {
	const lolvr::LevelSnapshot &l = app.level;
	if (l.cursorW <= 0 || l.cursorH <= 0 || l.cursorRgba.size() < (size_t)l.cursorW * l.cursorH * 4)
		return;
	// (1.30) L'objet sert bientôt : un cercle doré se remplit autour de lui, dans le sens des aiguilles d'une montre.
	const int N = 40, steps = 48, fill = ring > 0.0f ? 1 + (int)(clampf(ring, 0.0f, 1.0f) * (float)(steps - 1)) : -1;
	const int texW = fill > 0 ? N : l.cursorW, texH = fill > 0 ? N : l.cursorH;
	const int ox = fill > 0 ? (N - l.cursorW) / 2 : 0, oy = fill > 0 ? (N - l.cursorH) / 2 : 0;
	std::vector<uint8_t> around;
	if (fill > 0 && (fill != app.cursorRing || app.cursorTexSerial != l.cursorSerial || !app.cursorTex)) {
		around.assign((size_t)N * N * 4, 0);
		for (int y = 0; y < N; y++)
			for (int x = 0; x < N; x++) {
				uint8_t *q = &around[((size_t)y * N + x) * 4];
				const float dx = (float)x + 0.5f - N * 0.5f, dy = ((float)y + 0.5f - N * 0.5f), d = sqrtf(dx * dx + dy * dy);
				if (d > 15.5f && d < 19.8f) {
					float a = atan2f(dx, -dy) / 6.2831853f;
					a = a < 0.0f ? a + 1.0f : a;
					const bool on = a * (float)steps < (float)fill, edge = d < 16.5f || d > 18.8f;
					q[0] = edge ? 40 : on ? 250 : 92;
					q[1] = edge ? 24 : on ? 214 : 66;
					q[2] = edge ? 12 : on ? 120 : 40;
					q[3] = 255;
				}
				const int cx = x - ox, cy = y - oy;
				if (cx >= 0 && cy >= 0 && cx < l.cursorW && cy < l.cursorH) {
					const uint8_t *c = &l.cursorRgba[((size_t)cy * l.cursorW + cx) * 4];
					if (c[3])
						memcpy(q, c, 4);
				}
			}
	}
	if (app.cursorTexSerial != l.cursorSerial || !app.cursorTex || fill != app.cursorRing) {
		if (!app.cursorTex)
			glGenTextures(1, &app.cursorTex);
		glBindTexture(GL_TEXTURE_2D, app.cursorTex);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, app.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, texW, texH, 0, GL_RGBA, GL_UNSIGNED_BYTE, fill > 0 ? around.data() : l.cursorRgba.data());
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindTexture(GL_TEXTURE_2D, 0);
		app.cursorTexSerial = l.cursorSerial;
		app.cursorRing = fill;
	}
	lolvr::SceneState::Panel &p = app.ss.panels[lolvr::SceneState::kMaxPanels - 1];
	p = lolvr::SceneState::Panel();
	p.visible = true;
	p.cutout = true;
	p.onTop = true;
	p.texture = app.cursorTex;
	p.texW = texW;
	p.texH = texH;
	p.right = right;
	p.up = up;
	p.halfW = texW * pixel * 0.5f;
	p.halfH = texH * pixel * 0.5f;
	p.center = pos + cross(right, up) * 0.002f + right * ((l.cursorW * 0.5f - l.cursorHotX) * pixel) - up * ((l.cursorH * 0.5f - l.cursorHotY) * pixel);
}

// L'objet tenu par le pointeur, posé sur le point visé du donjon en 3D : le curseur du jeu (l'icône
// de l'objet) que le jeu ne dessine que sur son image à plat. Face au joueur, il garde la même
// taille apparente quelle que soit la distance ; son point chaud tombe sur le point visé.
void showHeldItem(App &app, Vec3 hit) {
	if (!app.level.itemInHand)
		return;
	Vec3 toEye = app.headPos - hit;
	const float dist = length(toEye);
	if (dist < 0.05f)
		return;
	toEye = toEye * (1.0f / dist);
	Vec3 right = cross(Vec3{0, 1, 0}, toEye);
	if (length(right) < 0.01f)
		right = rotate(app.headRot, {1, 0, 0});
	right = normalize(right);
	const Vec3 up = normalize(cross(toEye, right));
	drawGameCursor(app, hit + toEye * 0.01f, right, up, 0.0032f * dist); // un pixel du jeu : à peu près sa taille sur le grand écran
}

Vec3 viewCenter(const App &app) {
	if (app.menuOnWrist && app.aimValid[app.leftHanded ? kRight : kLeft])
		return wristMenuCenter(app); // (0.96 : un menu du jeu au poignet)
	if (cinemaPlaced(app))
		return app.cinemaCenter;
	if (sheetGlued(app))
		return app.sheetC;
	Vec3 c = app.screenPos + Vec3{0, app.viewLift, 0} + rotate(screenRot(app), {app.viewShift, 0, 0});
	// Une petite boîte du menu du jeu seule (« quitter le jeu ? ») : à hauteur des yeux, où que soit la
	// fenêtre du menu.
	if (app.menuAlone) {
		const float mh = (float)((app.level.menuRect >> 25) & 127) * 2.0f;
		if (mh > 0.0f && mh < 100.0f && app.headPos.y != 0.0f)
			c.y = app.headPos.y;
	}
	return c;
}

// Mode cinéma : le rayon de l'écran courbe, la distance (à plat) du joueur au centre de l'écran.
float cinemaRadius(const App &app) { return app.cinemaR; }

// Les textes du jeu — la ligne de messages, la boîte d'une conversation, les choix — à leur place d'origine : la ligne
// au haut du bloc des personnages, la boîte qui descend sur les portraits, dans le donjon comme pendant une scène.
// (1.12 à 1.14 : une fenêtre à part, au-dessus du sac ou sous l'image. Retirée en 1.15 : le portrait de celui qui
// parle y paraissait en double, et sa taille changeait d'une scène à l'autre.)
// (1.24) Y a-t-il un texte dans la ligne de messages du jeu (83, 122, 234 x 20), et depuis quand est-il le même ?
// Le fond brun des textes du jeu, (66, 44, 33), un peu plus sombre pendant un fondu.
static bool boxBrown(const App &app, int x, int y) {
	const int fw = app.frame.width, fh = app.frame.height;
	const uint8_t *q = app.frame.rgba.data() + ((size_t)(y * fh / 200) * fw + (size_t)(x * fw / 320)) * 4;
	return q[0] >= 24 && q[0] <= 78 && abs(q[1] * 3 - q[0] * 2) <= 18 && abs(q[2] * 2 - q[0]) <= 14;
}

// Le curseur du jeu, dessiné dans son image, n'est pas du texte : blanc, resté dans la ligne après un clic sur EXIT, il y
// faisait paraître une boîte vide. Ses quatre dernières places (l'image a un peu de retard sur le doigt).
struct CursorSpots {
	float x[4] = {-99, -99, -99, -99}, y[4] = {-99, -99, -99, -99};
	int next = 0;
	float w = 20, h = 20, hx = 0, hy = 0;
	void note(const App &app) {
		float u, v;
		CoreHost::get().pointer(u, v);
		u *= 320.0f;
		v *= 200.0f;
		const int last = (next + 3) & 3;
		if (fabsf(u - x[last]) > 0.5f || fabsf(v - y[last]) > 0.5f) {
			x[next] = u;
			y[next] = v;
			next = (next + 1) & 3;
		}
		w = (float)std::max(16, app.level.cursorW);
		h = (float)std::max(16, app.level.cursorH);
		hx = (float)app.level.cursorHotX;
		hy = (float)app.level.cursorHotY;
	}
	bool over(int px, int py) const {
		for (int k = 0; k < 4; k++)
			if ((float)px >= x[k] - hx - 2 && (float)px <= x[k] - hx + w + 2 && (float)py >= y[k] - hy - 2 && (float)py <= y[k] - hy + h + 2)
				return true;
		return false;
	}
};
static CursorSpots gCursor;

// (1.25.3) « Colonne » : la boîte de texte agrandie du jeu couvre la place des portraits, qui ne sont pas là. On n'en
// montre que ce qui sert : du haut jusqu'à la dernière ligne écrite, rien tant qu'elle est vide ou qu'elle s'ouvre. Elle
// grandit avec le texte et ne rapetisse qu'une fois vidée. Rend sa hauteur, 0 pour ne rien montrer.
// (1.30.1) Vidée, elle disparaît aussitôt : on la voyait vide près d'une demi-seconde à la fin de chaque réplique. Le temps
// d'être sûr qu'aucun texte ne suit (kBoxGap, le jeu efface une réplique puis écrit l'autre), elle garde la dernière image
// où il y en avait un : jamais une boîte vide.
static const double kBoxGap = 0.12;
static void keepBox(App &app) {
	const int fw = app.frame.width, fh = app.frame.height;
	if (app.boxTex && app.boxTexSerial == app.frame.serial)
		return;
	if (!app.boxTex) {
		glGenTextures(1, &app.boxTex);
		glBindTexture(GL_TEXTURE_2D, app.boxTex);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	glBindTexture(GL_TEXTURE_2D, app.boxTex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	const uint8_t *from = app.frame.rgba.data() + (size_t)(fh / 2) * fw * 4;
	if (app.boxTexW != fw || app.boxTexH != fh / 2)
		glTexImage2D(GL_TEXTURE_2D, 0, app.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, fw, fh / 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, from);
	else
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, fw, fh / 2, GL_RGBA, GL_UNSIGNED_BYTE, from);
	glBindTexture(GL_TEXTURE_2D, 0);
	app.boxTexW = fw;
	app.boxTexH = fh / 2;
	app.boxTexSerial = app.frame.serial;
}

static float columnBox(App &app, double now, float bx, float by, float bw, float bh) {
	const int fw = app.frame.width, fh = app.frame.height;
	if (fw < 320 || fh < 200 || app.frame.rgba.size() < (size_t)fw * fh * 4)
		return app.boxH;
	if (app.frame.serial == app.boxSerial && now - app.boxLitAt < 0.05 && !app.level.answersBottom)
		return app.boxH;
	app.boxSerial = app.frame.serial;
	const int x0 = (int)bx + 4, x1 = std::min(319, (int)(bx + bw)) - 6, y0 = (int)by, y1 = std::min(200, (int)(by + bh));
	int bottom = y0, last = -1, total = 0;
	for (int y = y0; y < y1; y++) {
		if (!(boxBrown(app, x0, y) && boxBrown(app, x1, y))) {
			if (y - y0 < 4)
				continue; // (son bord du haut)
			break; // (la boîte s'ouvre : dessous, encore les portraits)
		}
		bottom = y + 1;
		int lit = 0;
		for (int x = x0 + 2; x < x1 - 2; x++) {
			const uint8_t *q = app.frame.rgba.data() + ((size_t)(y * fh / 200) * fw + (size_t)(x * fw / 320)) * 4;
			lit += std::max({q[0], q[1], q[2]}) > 120 && !gCursor.over(x, y) ? 1 : 0;
		}
		total += lit;
		if (lit > 0)
			last = y;
	}
	if (total >= 24) {
		if (now - app.boxLitAt > kBoxGap)
			app.boxH = 0.0f; // (un nouveau texte : à sa taille)
		app.boxLitAt = now;
		keepBox(app);
		app.boxH = fmaxf(app.boxH, fminf((float)(bottom - y0), fmaxf(20.0f, (float)(last - y0) + 7.0f)));
	} else if (now - app.boxLitAt > kBoxGap) {
		app.boxH = 0.0f;
	}
	// (1.28.1) Des réponses au bas de la boîte (AIDER, TUER, PARTIR) : jusque sous elles. Leur trait sombre passait pour la fin.
	const float answers = (float)app.level.answersBottom - by;
	return answers > 8.0f && now - app.boxLitAt <= kBoxGap ? fminf(bh, fmaxf(app.boxH, answers)) : app.boxH;
}

static void readMessageLine(App &app, double now) {
	const int fw = app.frame.width, fh = app.frame.height;
	if (fw < 320 || fh < 200 || app.frame.rgba.size() < (size_t)fw * fh * 4 || app.frame.serial == app.lineSerial)
		return;
	app.lineSerial = app.frame.serial;
	gCursor.note(app);
	uint32_t h = 2166136261u;
	int lit = 0;
	for (int y = 125; y < 139; y++)
		for (int x = 88; x < 312; x++) {
			const uint8_t *q = app.frame.rgba.data() + ((size_t)(y * fh / 200) * fw + (size_t)(x * fw / 320)) * 4;
			const bool on = std::max({q[0], q[1], q[2]}) > 120 && !gCursor.over(x, y);
			lit += on ? 1 : 0;
			h = (h ^ (on ? (uint32_t)(y * 320 + x) : 7u)) * 16777619u;
		}
	// (1.25.3) Seulement si la ligne est bien là, son fond brun aux deux bouts (à la sortie de l'auberge, le bas de son
	// image passait un instant pour un texte) ; et pas « vous ne pouvez pas aller par là » : on sent le mur et on l'entend.
	bool bare = true;
	for (int y = 126; y < 139 && bare; y += 3)
		bare = boxBrown(app, 86, y) && boxBrown(app, 314, y);
	const bool text = lit >= 24 && bare && !app.level.lineWall;
	if (text && (!app.lineText || h != app.lineHash))
		app.lineTextAt = now;
	app.lineText = text;
	if (!text)
		app.lineClosed = 0;
	app.lineHash = h;
}

// (1.33) Où le doigt touche la boîte de texte, plate ou courbe : la distance (< 0 : à côté), et le point dans son plan
// déroulé. Une boîte courbe a ses bords plus près que son plan : ses coins ne se prenaient pas.
static float bandRay(const App::BandQuad &q, Vec3 tip, Vec3 dir, float &x, float &y) {
	float t = -1.0f;
	x = y = 0.0f;
	const Vec3 o = tip - q.c;
	if (q.bend > 0.05f) { // (un cylindre debout, celui qui regarde au milieu)
		const float ox = dot(o, q.r), oz = dot(o, q.n) - q.bend, dx = dot(dir, q.r), dz = dot(dir, q.n);
		const float a2 = dx * dx + dz * dz, b2 = 2.0f * (ox * dx + oz * dz), c2 = ox * ox + oz * oz - q.bend * q.bend, disc = b2 * b2 - 4.0f * a2 * c2;
		if (a2 < 1e-8f || disc < 0.0f)
			return -1.0f;
		t = (-b2 + sqrtf(disc)) / (2.0f * a2);
		x = atan2f(ox + dx * t, -(oz + dz * t)) / atanf(q.hw / q.bend) * q.hw;
	} else {
		const float den = dot(dir, q.n);
		if (fabsf(den) < 1e-4f)
			return -1.0f;
		t = -dot(o, q.n) / den;
		x = dot(o + dir * t, q.r);
	}
	y = dot(o + dir * t, q.u);
	return t;
}

static float bandReach(float t) { return fminf(0.045f * t, 0.09f); }

static bool bandAtCorner(const App::BandQuad &q, float t, float x, float y) {
	const float k = bandReach(t);
	x = fabsf(x);
	y = fabsf(y);
	return x > q.hw - k * 0.4f && x < q.hw + k && y > q.hh - k * 0.4f && y < q.hh + k;
}

// (1.33) Avant les fenêtres : la boîte de texte cache ce qui est derrière elle. Pendant une scène, posée devant l'image, c'était
// l'image qui se prenait, et ses coins qui se tiraient. (Sa place de l'image d'avant ; elle est dessinée par-dessus l'image :
// elle passe donc avant, même un peu derrière.)
float bandCover(const App &app, Vec3 tip, Vec3 dir) {
	if (!app.bandShown || !app.bandQuad.on)
		return 1e9f;
	if (app.bandHold > 0)
		return 0.0f;
	float x, y;
	const float t = bandRay(app.bandQuad, tip, dir, x, y);
	if (t <= 0.0f || !((fabsf(x) <= app.bandQuad.hw && fabsf(y) <= app.bandQuad.hh) || bandAtCorner(app.bandQuad, t, x, y)))
		return 1e9f;
	return cinemaPlaced(app) ? 0.75f * t : t;
}

void placeBand(App &app, const lolvr::UiFrameInput &in, lolvr::UiFrameOutput &out) {
	app.bandQuad.on = false;
	app.bandAim = app.bandCorner = false;
	if (!app.bandShown || !app.screenPlaced)
		return;
	float bx = app.bandRect[0], by = app.bandRect[1], bw = app.bandRect[2], bh = app.bandRect[3];
	if (out.partyBlockValid && out.partyBlockPixel > 0.0f) {
		// Sur le bloc des personnages : la ligne de messages seule, il la montre déjà (rien par-dessus) ;
		// une zone de texte agrandie se pose sur les portraits, sans déborder sur l'inventaire.
		if (app.level.textRect == 0 && out.partyBlockLiveLine)
			return;
		// (toute sa largeur : coupée à celle du bloc, le début des lignes manquait, « ore » pour « more »)
		const float x0 = bx, y0 = fmaxf(by, out.partyBlockGameY);
		float x1 = bx + bw, y1 = fminf(by + bh, out.partyBlockGameBottom);
		// (presque jusqu'au bas des portraits : jusqu'au bas, sinon elle semblait flotter au-dessus
		// d'une mince bande de portraits)
		if (out.partyBlockGameBottom - y1 < 14.0f)
			y1 = out.partyBlockGameBottom;
		// (1.4) La grande boîte d'une conversation (jusqu'au bas de l'écran du jeu) : entière, quitte à
		// dépasser sous les portraits — coupée à leur bas, sa dernière ligne manquait.
		if (by + bh > out.partyBlockGameBottom + 4.0f && app.level.textRect != 0)
			y1 = by + bh;
		if (x1 - x0 < 8.0f || y1 - y0 < 8.0f)
			return;
		bx = x0; by = y0; bw = x1 - x0; bh = y1 - y0;
	}
	const bool column = app.dungeonMode && app.hudMode == 4;
	bool movable = false;
	if (column)
		gCursor.note(app);
	if (column && app.level.textRect != 0) {
		bh = fminf(bh, columnBox(app, nowSeconds(), bx, by, bw, bh));
		if (bh < 8.0f)
			return;
	}
	float bend = !app.dungeonMode && !out.partyBlockValid ? screenCurveRadius(app) : 0.0f; // (1.37 : la courbe de l'écran au-dessus)
	const float viewPx = app.dispW / (app.cropW > 0.0f ? app.cropW : 176.0f);
	const float px = fminf(viewPx, app.dispW * 1.25f / bw); // mètres par pixel du jeu
	const Quat rot = screenRot(app);
	Vec3 r = rotate(rot, {1, 0, 0}), u = rotate(rot, {0, 1, 0}), n = rotate(rot, {0, 0, 1});
	float halfW = bw * px * 0.5f, halfH = bh * px * 1.2f * 0.5f;
	// Sous le cadre doré (il déborde de 9 % de la largeur sous l'image), un peu en avant.
	Vec3 c = viewCenter(app) - u * (app.dispH * 0.5f + app.dispW * (lolvr::kFrameRim + 0.013f) + halfH + 0.012f) + n * 0.03f;
	float pxUsed = px;
	if (out.partyBlockValid && out.partyBlockPixel > 0.0f) {
		// Le bloc des personnages (la ligne de messages, les portraits) est là : la bande s'y pose,
		// comme dans le jeu, où la zone de texte agrandie couvre les portraits. Sinon elle passait
		// devant ou derrière lui (deux textes l'un sur l'autre).
		const float pxb = out.partyBlockPixel;
		pxUsed = pxb;
		r = out.partyBlockRight;
		u = out.partyBlockUp;
		n = cross(r, u);
		// (une scène plus haute que la vue — l'auberge, Laura dans les cocons — : la zone de texte commence
		// sous son image ; la fenêtre, elle, monte jusqu'en haut du bloc, un peu étirée, sinon le bas de
		// l'image se voyait entre elle et le haut du bloc)
		const float gy = by > out.partyBlockGameY && by - out.partyBlockGameY < 32.0f ? out.partyBlockGameY : by;
		const float gh = by + bh - gy;
		// (1.3 : la boîte de texte aussi large que l'inventaire — 237 pixels du jeu depuis x 83 — posée sur le
		// bloc des personnages, qui en a 235 : ses bords sur ceux du bloc et de l'inventaire)
		const float pxX = out.partyBlockGameX > 0.0f && bx <= out.partyBlockGameX + 0.5f && bx + bw >= 319.5f ? pxb * 235.0f / (320.0f - out.partyBlockGameX) : pxb;
		halfW = bw * pxX * 0.5f;
		halfH = gh * pxb * 1.2f * 0.5f;
		c = out.partyBlockTopLeft + r * ((bx + bw * 0.5f - out.partyBlockGameX) * pxX) -
		    u * ((gy + gh * 0.5f - out.partyBlockGameY) * pxb * 1.2f) + n * 0.002f;
	}
	const bool scene = column && cinemaPlaced(app);
	if (scene && !app.sceneTextMoved) {
		// (1.24) « Colonne », pendant une scène : sous son image. (1.33 : à la proportion du jeu, dont l'écran entier fait 320
		// pixels de large ; avant, étirée à toute la largeur de l'image : des lettres énormes. Jamais trop petite pour être lue.)
		const float wide = fminf(app.dispW, app.dispH * 4.0f / 3.0f);
		pxUsed = fminf(wide / bw, fmaxf(wide / 320.0f, 0.0026f * length(viewCenter(app) - app.cinemaHead)));
		halfW = bw * pxUsed * 0.5f;
		halfH = bh * pxUsed * 0.6f;
		c = viewCenter(app) - u * (app.dispH * 0.5f + 0.02f + halfH) + n * 0.02f;
		bend = app.cinema > 0.0f ? cinemaRadius(app) : 0.0f; // (1.25.3 : la courbe de l'image au-dessus)
		// (1.32) Tenue, elle se déplace et se redimensionne, comme dans le donjon ; sa place vaut pour toutes les scènes.
		movable = true;
		app.bandAnchor = c + u * (halfH - 10.0f * pxUsed * 1.2f);
		if (app.bandHold >= 2) {
			const Vec3 v = app.bandAnchor - app.cinemaHead;
			const float d = clampf(length(v), 0.5f, 6.0f);
			app.sceneTextPl = {wrapAngle(atan2f(-v.x, -v.z) - app.cinemaYaw), asinf(clampf(v.y / d, -0.95f, 0.95f)), d, pxUsed};
			app.sceneTextMoved = true;
		}
	} else if (column) {
		// … et dans le donjon : en bas devant soi, tournée vers les yeux. (1.27.1 : ou là où le joueur l'a mise)
		// (1.32 : pendant une scène, sa place à elle, vue des yeux et par rapport à l'image)
		movable = true;
		lolvr::UiPlacement &pl = scene ? app.sceneTextPl : app.textPl;
		const Vec3 from = scene ? app.cinemaHead : in.anchorPos;
		const float ahead = scene ? app.cinemaYaw : in.anchorYaw;
		if (app.bandHold == 2 && in.aimValid) {
			const Vec3 want = in.tip + in.dir * app.bandAimT + app.bandOff - from;
			const float d = clampf(length(want), 0.5f, scene ? 6.0f : 5.0f);
			pl.c = d;
			pl.b = clampf(asinf(clampf(want.y / d, -1.0f, 1.0f)), -1.3f, 1.3f);
			pl.a = wrapAngle(atan2f(-want.x, -want.z) - ahead);
		}
		const float yaw = ahead + pl.a, cb = cosf(pl.b);
		const Vec3 at = Vec3{-sinf(yaw) * cb, sinf(pl.b), -cosf(yaw) * cb} * pl.c;
		n = normalize(at * -1.0f);
		r = normalize(cross(Vec3{0, 1, 0}, n));
		u = cross(n, r);
		if (scene) { // (1.33 : debout et courbe, comme l'image)
			n = normalize(Vec3{-at.x, 0.0f, -at.z});
			r = normalize(cross(Vec3{0, 1, 0}, n));
			u = {0, 1, 0};
			bend = app.cinema > 0.0f ? sqrtf(at.x * at.x + at.z * at.z) : 0.0f;
		}
		app.bandAnchor = from + at;
		if (app.bandHold == 3 && in.aimValid) {
			float x, y;
			App::BandQuad q = {true, app.bandAnchor, r, u, n, bw * pl.scale * 0.5f, 1.0f, bend};
			if (bandRay(q, in.tip, in.dir, x, y) > 0.0f)
				pl.scale = clampf(2.0f * fabsf(x) / bw, 0.0018f, scene ? 0.028f : 0.012f);
		}
		pxUsed = pl.scale;
		halfW = bw * pxUsed * 0.5f;
		halfH = bh * pxUsed * 0.6f;
		// (1.25.3 : son bas ne bouge pas, qu'il y ait une ligne ou six ; 1.32 : dans une scène son haut, elle est sous l'image)
		c = app.bandAnchor + u * ((halfH - 10.0f * pxUsed * 1.2f) * (scene ? -1.0f : 1.0f));
	}
	app.bandQuad = {movable, c, r, u, n, halfW, halfH, bend};
	lolvr::SceneState::Panel &p = app.ss.panels[lolvr::SceneState::kMaxPanels - 2];
	p = lolvr::SceneState::Panel();
	p.visible = true;
	p.center = c;
	p.right = r;
	p.up = u;
	p.halfW = halfW;
	p.halfH = halfH;
	p.u0 = bx / 320.0f;
	p.v0 = by / 200.0f;
	p.u1 = (bx + bw) / 320.0f;
	p.v1 = (by + bh) / 200.0f;
	if (column && app.level.textRect != 0 && app.boxTex) { // (1.30.1 : la dernière image où elle disait quelque chose)
		p.texture = app.boxTex;
		p.texW = app.boxTexW;
		p.texH = app.boxTexH;
		p.v0 = p.v0 * 2.0f - 1.0f;
		p.v1 = p.v1 * 2.0f - 1.0f;
		p.likeGame = true;
	}
	p.border = column ? 3.0f * pxUsed : out.partyBlockValid ? 0.002f : 0.004f; // (une ligne sombre, comme les fenêtres)
	p.bend = bend;
	p.layer = 1; // (dessinée après le bloc qu'elle recouvre)
	// (son cadre, dans le jeu, a des lignes claires — sous l'image de l'auberge, avec Timothy — : on les
	// voyait en blanc autour de la fenêtre ; à la place, une rangée d'un pixel brun, la couleur du fond ;
	// seulement sous une scène du mode cinéma)
	// (1.28.1) Dans la colonne, un vrai cadre : une ligne claire entre deux sombres, de la même épaisseur sur les quatre côtés.
	p.edgeBrown = column ? 1.5f : app.cinema > 0.5f ? 1.0f : 0.0f;
	// Le pointeur sur la bande (si rien d'autre n'est visé devant elle ; posée sur le bloc des
	// personnages, elle passe devant lui)
	if (movable && in.aimValid && !out.dragging) { // (1.27.1) la prendre : son milieu la déplace, ses coins la redimensionnent
		float hx, hy;
		const float t = bandRay(app.bandQuad, in.tip, in.dir, hx, hy), x = fabsf(hx), y = fabsf(hy);
		const bool front = t > 0.0f && !(out.hitValid && length(out.hit - in.tip) < t * (scene ? 0.75f : 1.0f) - 0.002f);
		app.bandCorner = front && bandAtCorner(app.bandQuad, t, hx, hy);
		app.bandAim = front && (app.bandCorner || (x <= halfW && y <= halfH));
		if (app.bandHold == 0 && app.bandAim)
			app.bandAimT = t;
		if (app.bandCorner || app.bandHold == 3) { // l'équerre de laiton, comme aux fenêtres
			const float sx = hx < 0.0f ? -1.0f : 1.0f, sy = hy < 0.0f ? -1.0f : 1.0f, len = 0.07f, th = 0.005f;
			// (courbe : le bord avance vers les yeux et tourne avec elle)
			const float turn = bend > 0.05f ? sx * atanf(halfW / bend) : 0.0f, side = bend > 0.05f ? bend * sinf(turn) : sx * halfW;
			const Vec3 r0 = r, n0 = n;
			const Vec3 r = r0 * cosf(turn) + n0 * sinf(turn), n = n0 * cosf(turn) - r0 * sinf(turn);
			const Vec3 at = c + r0 * side + n0 * (bend > 0.05f ? bend * (1.0f - cosf(turn)) : 0.0f) + r * (sx * 0.010f) + u * (sy * (halfH + 0.010f)) + n * 0.004f;
			for (int k = 0, i = 0; k < 2 && i < lolvr::SceneState::kMaxHandles; i++) {
				lolvr::SceneState::Handle &hd = app.ss.handles[i];
				if (hd.visible)
					continue;
				hd = lolvr::SceneState::Handle();
				hd.visible = true;
				hd.right = r;
				hd.up = u;
				hd.center = k == 0 ? at - r * (sx * (len * 0.5f - th)) : at - u * (sy * (len * 0.5f - th));
				hd.halfW = k == 0 ? len * 0.5f : th;
				hd.halfH = k == 0 ? th : len * 0.5f;
				hd.glow = app.bandHold == 3 ? 1.0f : 0.7f;
				k++;
			}
		}
	}
	if (app.bandHold >= 2) {
		out.dragging = true; // (ni clic ni virage pendant qu'on la tient)
		return;
	}
	if (!in.aimValid || out.dragging)
		return;
	// (1.28.1) Un simple message arrête le doigt sur toute sa surface : tenu, il se déplace ; un clic bref le ferme (input.cpp).
	const bool plain = column && app.level.textRect == 0 && !app.level.sceneBusy && !app.cutscene;
	float t = -1.0f, hx = 0.0f, hy = 0.0f;
	if (bend > 0.05f) { // (un cylindre debout, celui qui regarde au milieu)
		const Vec3 o = in.tip - c;
		const float ox = dot(o, r), oz = dot(o, n) - bend, dx = dot(in.dir, r), dz = dot(in.dir, n);
		const float a2 = dx * dx + dz * dz, b2 = 2.0f * (ox * dx + oz * dz), c2 = ox * ox + oz * oz - bend * bend, disc = b2 * b2 - 4.0f * a2 * c2;
		if (a2 < 1e-8f || disc < 0.0f)
			return;
		t = (-b2 + sqrtf(disc)) / (2.0f * a2);
		hx = atan2f(ox + dx * t, -(oz + dz * t)) / atanf(halfW / bend);
	} else {
		const float den = dot(in.dir, n);
		if (fabsf(den) < 1e-4f)
			return;
		t = dot(c - in.tip, n) / den;
		hx = dot(in.tip + in.dir * t - c, r) / halfW;
	}
	if (t <= 0.0f)
		return;
	if (out.hitValid && length(out.hit - in.tip) < t - 0.002f)
		return;
	const Vec3 h = in.tip + in.dir * t;
	hy = dot(h - c, u) / halfH;
	if (fabsf(hx) > 1.0f || fabsf(hy) > 1.0f)
		return;
	out.pointerValid = !plain;
	out.buttonsToGame = !plain;
	out.hitValid = true;
	out.hit = h + n * 0.002f;
	out.hitRight = r;
	out.hitUp = u;
	out.hitRadius = 0.010f * t;
	out.hitPixel = pxUsed;
	out.pointerLong = false;
	out.gu = (bx + (hx + 1.0f) * 0.5f * bw) / 320.0f;
	out.gv = (by + (1.0f - hy) * 0.5f * bh) / 200.0f;
}

void updateLayout(App &app, double now) {
	const float kViewX = 112, kViewY = 0, kViewW = 176, kViewH = 120; // vue du donjon dans l'image 320x200
	// On attend que l'état soit stable un court instant, pour ne pas clignoter pendant une transition.
	bool allowed = (app.detached || app.dungeonMode) && !lolvr::isCrtEnv(app.environment);
	if (!allowed) {
		if (app.split && app.screenPlaced) {
			app.split = false;
			placeScreen(app, false);
		}
		app.split = false;
	} else if (app.splitWanted != app.split && now - app.splitWantedSince > (app.splitWanted ? 0.35 : 0.05)) {
		app.split = app.splitWanted;
		// L'image entière est plus haute que la vue seule : on la garde au-dessus du plancher.
		if (app.screenPlaced)
			placeScreen(app, false);
	}
	float w = shownWidth(app);
	// Mode cinéma : la taille ne se règle pas à la main ; l'écran couvre un angle fixe (le réglage).
	const bool cinemaSized = (app.cinemaWanted || app.cinema > 0.0f) && !(app.menuAlone && app.split);
	if (cinemaSized && app.cinemaW > 0.0f)
		w = app.cinemaW;
	if (app.split) {
		// La vue seule est un peu moins haute que l'image entière et remontée, pour laisser la place
		// aux fenêtres du groupe et de l'inventaire dessous, dans le même plan.
		// La fiche d'un personnage couvre la vue et la colonne de droite : l'écran s'élargit vers la
		// droite pour la montrer en entier, et les fenêtres restent en place.
		float cw = app.charSheet ? 320.0f - kViewX : kViewW, cx = kViewX, ch = kViewH;
		// Une cinématique plus large que la vue (l'empoisonnement du roi Richard, la cage de Baccata) :
		// l'écran s'élargit à toute la scène, ses personnages et son bouton de sortie.
		const uint32_t sr = app.level.sceneRect;
		float cy = kViewY;
		if (app.menuAlone) {
			const uint32_t mr = app.level.menuRect;
			float mx = (float)(mr & 511), my = (float)((mr >> 9) & 127), mw = (float)((mr >> 16) & 511), mh = (float)((mr >> 25) & 127) * 2.0f;
			if (mw >= 16.0f && mh >= 16.0f && mx + mw <= 320.0f && my + mh <= 200.0f) {
				// (la boîte de la défaite laisse des bandes noires dessus et dessous : on ne les montre pas)
				auto rowBlack = [&](int y) {
					const int fw = app.frame.width, fh = app.frame.height;
					if (fw < 320 || fh < 200 || app.frame.rgba.size() < (size_t)fw * fh * 4 || y < 0 || y >= 200)
						return false;
					// (sombre : peu de pixels clairs ; l'écran derrière la boîte est noir, assombri ou
					// tramé, alors que la boîte est claire presque partout)
					const uint8_t *row = app.frame.rgba.data() + (size_t)(y * fh / 200) * fw * 4;
					int n = 0, bright = 0;
					for (int x = (int)mx; x < (int)(mx + mw); x++, n++) {
						const uint8_t *q = row + (size_t)(x * fw / 320) * 4;
						bright += q[0] + q[1] + q[2] > 150 ? 1 : 0;
					}
					return n > 0 && bright * 10 < n;
				};
				const float mh0 = mh;
				while (mh > 16.0f && mh > mh0 * 0.3f && rowBlack((int)my)) {
					my += 1.0f;
					mh -= 1.0f;
				}
				while (mh > 16.0f && mh > mh0 * 0.3f && rowBlack((int)(my + mh) - 1))
					mh -= 1.0f;
				// (et à gauche et à droite : la question « quitter le jeu ? »)
				auto colBlack = [&](int x) {
					const int fw = app.frame.width, fh = app.frame.height;
					if (fw < 320 || fh < 200 || app.frame.rgba.size() < (size_t)fw * fh * 4 || x < 0 || x >= 320)
						return false;
					int n = 0, bright = 0;
					for (int y = (int)my; y < (int)(my + mh); y++, n++) {
						const uint8_t *q = app.frame.rgba.data() + ((size_t)(y * fh / 200) * fw + (size_t)(x * fw / 320)) * 4;
						bright += q[0] + q[1] + q[2] > 150 ? 1 : 0;
					}
					return n > 0 && bright * 10 < n;
				};
				const float mw0 = mw;
				while (mw > 16.0f && mw > mw0 * 0.3f && colBlack((int)mx)) {
					mx += 1.0f;
					mw -= 1.0f;
				}
				while (mw > 16.0f && mw > mw0 * 0.3f && colBlack((int)(mx + mw) - 1))
					mw -= 1.0f;
				cx = mx;
				cy = my;
				cw = mw;
				ch = mh;
			}
		} else if ((app.dungeonMode || windowsView(app)) && app.level.scenePicture && sr && !app.charSheet) {
			const float rx = (float)(sr & 511), rw = (float)((sr >> 16) & 511), rh = (float)((sr >> 25) & 127) * 2.0f;
			if (rw > kViewW + 1.0f && rx + rw <= 320.0f && rh >= 60.0f) {
				cx = rx;
				cw = rw;
				ch = rh;
			}
		}
		app.cropX = cx; app.cropY = cy; app.cropW = cw; app.cropH = ch;
		// Mode immersif, boutique ou rencontre : la ligne de messages (les choix à faire) est collée
		// sous la scène, à sa largeur.
		bool band = (app.dungeonMode || windowsView(app)) && (app.level.sceneBusy || app.level.textRect != 0 || app.cutscene || app.noteShown) && !app.charSheet && !app.menuAlone;
		// (1.24) « Colonne » : la ligne de messages n'est dans aucune fenêtre ; elle paraît quand le jeu y écrit, et
		// s'efface quatre secondes après le dernier changement. Pendant une scène, tant qu'elle dit quelque chose.
		// (1.28.1) Aussi quand le jeu tient les commandes, seulement si elle dit quelque chose : à la sortie de l'auberge, une
		// boîte vide paraissait dans le noir. Et rien par-dessus un parchemin qu'on lit.
		if (app.dungeonMode && app.hudMode == 4 && app.noteShown)
			band = false;
		else if (columnShown(app) && app.level.textRect == 0) { // (1.35 : la Colonne classique aussi ; sa ligne est sous l'écran)
			readMessageLine(app, now);
			const bool under = !(app.level.scenePicture && sr && (int)((sr >> 9) & 127) + (int)((sr >> 25) & 127) * 2 > 124); // (pas sous l'image)
			band = (app.lineText || app.bandHold > 0) && under && app.gameStarted && !app.gameMenuOpen && !app.automapOpen && !app.menuAlone && (app.level.sceneBusy || app.cutscene || app.bandHold > 0 || now - app.lineTextAt < 4.0) && (app.bandHold > 0 || app.lineHash != app.lineClosed); // (1.27.1 : tenue, elle reste)
		}
		// Une conversation ou la remarque d'un personnage : toute la zone de texte, avec le portrait de
		// celui qui parle (le moteur dit où elle est). La bande est une fenêtre à part, sous le cadre :
		// collée dans le cadre, elle bouchait la vue.
		const uint32_t tr = app.level.textRect;
		const bool box = band && tr != 0;
		app.bandRect[0] = box ? (float)(tr & 511) : kBandX;
		app.bandRect[1] = box ? (float)(((tr >> 9) & 127) + 100) : kBandY;
		app.bandRect[2] = box ? (float)((tr >> 16) & 511) : kBandW;
		app.bandRect[3] = box ? (float)((tr >> 25) & 127) : kBandH;
		if (app.bandRect[2] < 8.0f || app.bandRect[3] < 8.0f || app.bandRect[0] + app.bandRect[2] > 320.0f || app.bandRect[1] + app.bandRect[3] > 200.0f) {
			app.bandRect[0] = kBandX; app.bandRect[1] = kBandY; app.bandRect[2] = kBandW; app.bandRect[3] = kBandH;
		}
		// Une scène plus haute que la vue (l'auberge, Scotia : 320 x 130) couvre le haut de la zone de
		// texte : la bande commence sous l'image, sinon on en voit le bas (et le bouton EXIT) dans
		// l'interface.
		if (box && app.level.scenePicture && sr) {
			const float sb = (float)((sr >> 9) & 127) + (float)((sr >> 25) & 127) * 2.0f;
			const float top = app.bandRect[1], bot = app.bandRect[1] + app.bandRect[3];
			if (sb > top && sb < bot - 16.0f && sb <= 200.0f) {
				app.bandRect[1] = sb;
				app.bandRect[3] = bot - sb;
			}
		}
		app.bandShown = band;
		app.bandH = 0.0f;
		const float viewOnlyH = w * lolvr::kSplitViewHeight;
		app.dispH = viewOnlyH * (ch + app.bandH) / kViewH;
		app.dispW = viewOnlyH * cw / (kViewH * 1.2f);
		app.viewLift = w * lolvr::kSplitViewLift - (app.dispH - viewOnlyH) * 0.5f;
		// le centre de ce qui est montré, par rapport au centre de la vue
		app.viewShift = ((cx + cw * 0.5f) - (kViewX + kViewW * 0.5f)) * viewOnlyH / (kViewH * 1.2f);
		float so, ss;
		if (!app.dungeonMode && columnShown(app) && app.charSheet && app.ui.stickSide(lolvr::kPanelParty, so, ss) != 1)
			app.viewShift = -app.viewShift; // (1.35) la fiche, plus large que la vue, déborde à gauche : à droite, il y a la Colonne
		if (app.dungeonMode && !app.menuAlone && !app.charSheet)
			app.viewLift = app.viewShift = 0.0f; // (1.21 : une scène seule devant soi : centrée ; ces décalages la logeaient dans l'image du jeu)
	} else {
		app.viewShift = 0.0f;
		app.bandH = 0.0f;
		app.bandShown = false;
		app.cropX = 0; app.cropY = 0; app.cropW = 320; app.cropH = 200;
		app.dispW = w;
		// (0.92 : en vue classique « fenêtres », un menu du jeu ou la défaite montrent l'image entière, à
		// la place de la vue seule : le cadre garde la largeur de la vue, au lieu de grandir le temps du menu)
		if (!app.dungeonMode && app.detached && !lolvr::isCrtEnv(app.environment))
			app.dispW = w * lolvr::kSplitViewHeight * kViewW / (kViewH * 1.2f);
		app.dispH = app.dispW * 0.75f;
		app.viewLift = 0.0f;
	}
	if (cinemaSized && app.dispW > 1e-3f) {
		// Largeur apparente : moyen, grand, petit. Tout est proportionnel à w. (1.19 : plus petit, l'image du jeu y est plus nette ; 53, 66, 43 avant)
		const float a = cinemaAngle(app.cinemaSize);
		float want = 2.0f * cinemaRadius(app) * tanf(a * 0.5f) * app.cinemaZoom;
		// (1.4) Un parchemin, une note qu'on lit : moitié moins grand que l'écran du cinéma.
		if (app.noteShown && app.dungeonMode && app.inDungeon)
			want *= 0.5f;
		app.cinemaW = clampf(w * want / app.dispW, 0.2f, 12.0f);
		// (1.22) À cette taille dès cette image : tout est proportionnel à w. Avant, la première image d'une scène, et celle
		// où sa largeur change, gardait la taille du grand écran : elle semblait venir vers le joueur.
		if (w > 1e-3f) {
			const float k = app.cinemaW / w;
			app.dispW *= k;
			app.dispH *= k;
			app.viewLift *= k;
			app.viewShift *= k;
		}
		// (1.21) Devant les yeux tels qu'ils sont quand la scène commence, puis fixe jusqu'à sa fin. Avant : la place et la
		// hauteur du début de la partie ; assis plus bas ou un pas plus loin, une scène proche n'était plus en face.
		if (!app.cinemaHeld && app.headValid) {
			app.cinemaHead = app.headPos;
			app.cinemaHeld = true;
		}
		app.cinemaYaw = app.dunYaw + app.cinemaYawOff;
		const Vec3 f{-sinf(app.cinemaYaw), 0.0f, -cosf(app.cinemaYaw)};
		app.cinemaCenter = Vec3{app.cinemaHead.x, cinemaBaseY(app) + app.cinemaLift, app.cinemaHead.z} + f * cinemaRadius(app);
	} else {
		app.cinemaW = 0.0f;
		if (!app.cinemaWanted && app.cinema <= 0.0f)
			app.cinemaHeld = false;
	}
}

// La clarté moyenne de la vue du jeu et de la partie montrée en mode cinéma (le noir entre deux scènes).
void frameLuma(App &app) {
	const int W = app.frame.width, Hh = app.frame.height;
	if (W < 320 || Hh < 200 || app.frame.rgba.size() < (size_t)W * Hh * 4)
		return;
	auto mean = [&](int x0, int y0, int x1, int y1) {
		double acc = 0.0;
		int n = 0;
		for (int y = y0; y < y1; y += 4)
			for (int x = x0; x < x1; x += 4, n++) {
				const uint8_t *q = app.frame.rgba.data() + ((size_t)(y * Hh / 200) * W + (size_t)(x * W / 320)) * 4;
				acc += q[0] * 0.3 + q[1] * 0.59 + q[2] * 0.11;
			}
		return n > 0 ? (float)(acc / n / 255.0) : 0.0f;
	};
	app.viewLuma = mean(112, 0, 288, 120);
	for (int k = 0; k < 4; k++) {
		app.viewEdge[k] = mean(112, k * 30, 132, k * 30 + 30);
		app.viewEdge[4 + k] = mean(268, k * 30, 288, k * 30 + 30);
		app.viewEdge[8 + k] = mean(112 + k * 44, 0, 156 + k * 44, 8);
	}
	const int cx0 = (int)app.cropX, cy0 = (int)app.cropY;
	const int cx1 = std::min(320, (int)(app.cropX + app.cropW)), cy1 = std::min(200, (int)(app.cropY + app.cropH));
	app.cropLuma = cx1 > cx0 + 8 && cy1 > cy0 + 8 ? mean(cx0, cy0, cx1, cy1) : app.viewLuma;
	// (0.88) L'image du jeu montre-t-elle le donjon ? Le moteur le dit : sa vue a exactement les pixels du
	// donjon qu'il vient de dessiner (avant : deviné d'après le panneau de pierre à gauche de la vue).
	app.frameIsDungeon = app.level.viewKind == 0 && app.level.viewSerial != 0;
	if (app.frameIsDungeon)
		app.dungeonFrameAt = nowSeconds();
	const double now = nowSeconds();
	// (0.89 : toute image qui n'est pas noire, même à demi éteinte par le fondu : la dernière avant le noir
	// en fait partie ; avant, seulement les claires — la dame, rallumée un instant dans les couleurs du
	// bateau, avait une bouche d'une image plus tôt : « pas la même », elle se montrait)
	if (app.cropLuma >= 0.03f && !app.cineStale && app.level.viewHash != app.brightHash[app.brightPos]) {
		app.brightPos = (app.brightPos + 1) & 7;
		app.brightHash[app.brightPos] = app.level.viewHash;
	}
	if (app.cropLuma < 0.03f) {
		if (!app.cropWasBlack) {
			app.cropWasBlack = true;
			app.cropBlackAt = now;
			memcpy(app.blackHash, app.brightHash, sizeof(app.blackHash));
		}
		app.cineStale = false;
	} else {
		// La même image qu'avant le noir revient (la dame de la marina, entre son fondu et le bateau) : le
		// moteur le dit — les mêmes pixels, quelle que soit la palette — (0.88 ; avant : deviné d'après la
		// forme de l'image, ses clartés ; la même image à demi rallumée l'est aussi : mêmes pixels).
		bool same = app.cropLuma < 0.06f;
		for (int k = 0; k < 8 && !same; k++)
			same = app.blackHash[k] != 0 && app.level.viewHash == app.blackHash[k];
		if (app.cropWasBlack && app.relightAt < app.cropBlackAt)
			app.relightAt = now;
		if (app.cropWasBlack && now - app.cropBlackAt < 2.0) {
			// (0.90 : une demi-seconde de noir de plus après le fondu d'une scène en mode immersif — la dame
			// de la marina revenait encore un instant avant le bateau)
			const double guard = app.dungeonMode && app.level.scenePicture ? 0.62 : 0.12;
			app.cineStale = now - app.relightAt < guard || (same && now - app.relightAt < 1.1);
			if (!app.cineStale)
				app.cropWasBlack = false; // (la nouvelle image, ou la même pour de bon : elle se montre)
		} else {
			app.cineStale = false;
			app.cropWasBlack = false;
		}
	}
}

// Donjon 3D : le grand écran n'apparaît que lorsqu'on en a besoin. Le donjon en 3D montre les murs,
// les monstres et les objets ; l'écran revient pour les boutiques, les dialogues et les scènes, la
// carte, les menus et la fiche d'un personnage, et reste un moment après.
void updateScreenShown(App &app, double now) {
	// La carte, une fiche, un menu : l'écran disparaît dès qu'ils se ferment. Une scène (boutique,
	// rencontre) : un court instant de grâce, le temps qu'une scène suivante enchaîne.
	bool need = !app.dungeonVisible || !app.splitWanted || app.charSheet || (app.automapOpen && !app.atlasLive) || app.menuAlone;
	// Une scène qui montre sa propre image (une boutique, un personnage, une cinématique). Une
	// remarque ou un monstre qui parle (les chandeliers, le gros orc) laisse le donjon dans la fenêtre
	// du jeu : seule la boîte de texte apparaît, le donjon en 3D le montre déjà.
	// Devant la porte d'un lieu (l'auberge, la hutte de Buck) : la vue du jeu montre le lieu, où l'on
	// clique la porte ; elle apparaît aussi.
	// (une animation d'un script hors conversation, un mur qui s'écroule sous le marteau : la vue du
	// jeu apparaît le temps qu'elle se joue)
	// (une note qu'on lit : son parchemin et son texte, sur la vue du jeu, jusqu'à ce que la vue revienne)
	// (la porte d'une boutique du château : le jeu y fond l'image de la boutique avant de commencer sa
	// scène ; le mode cinéma la montre dès qu'elle arrive, et la porte en direct s'efface)
	const bool holdScene = app.dungeonMode && app.atHold && app.level.sceneBusy && (app.holdPlaceShown || app.holdScene); // (sans trou, voir app.holdScene)
	// (une note qu'on lit : le jeu montre son parchemin et son texte sur sa vue, sans scène ; en mode
	// cinéma, sur fond noir, jusqu'à ce que la vue revienne)
	const bool noteScene = app.dungeonMode && app.noteShown && app.inDungeon;
	if (!app.noteShown) {
		app.noteBeforeHash = app.level.viewHash;
		app.noteSince = -1.0;
		app.noteReady = false;
	} else if (!app.noteReady) {
		if (app.noteSince < 0.0)
			app.noteSince = now;
		app.noteReady = (app.level.viewHash != app.noteBeforeHash && app.cropLuma >= 0.03f && now - app.palChangedAt >= 0.09) || now - app.noteSince > 2.0;
	}
	// (la carte « classique » : la page de la carte du jeu, en mode cinéma, comme une scène)
	const bool mapScene = app.dungeonMode && app.mapClassic && app.automapOpen && app.gameStarted;
	const bool sceneAny = ((app.level.scenePicture || holdScene || noteScene) && (app.level.sceneBusy || app.cutscene || (app.dungeonMode && (app.level.animBusy || app.noteShown || (app.doorAnim && app.level.sceneCinema))))) || mapScene;
	// (en mode immersif, un personnage qui parle devant le donjon — Timothy à la sortie de l'auberge,
	// un compagnon — n'ouvre pas de fenêtre : le donjon en 3D le montre déjà, son texte est en bas ;
	// seuls un lieu, une boutique, une séquence, ou la porte d'un lieu l'ouvrent)
	bool scene = sceneAny && (!app.dungeonMode || app.level.sceneCinema || holdScene || noteScene || mapScene);
	// Le début d'une nouvelle partie (après le choix du personnage) : le noir jusqu'à la première scène
	// (le garde qui nous parle), montrée en mode cinéma, sans voir le château avant ni entre les deux.
	// (une partie chargée ailleurs qu'au niveau 1, un pas du groupe, ou 8 s sans scène : on arrête)
	if (app.gameStarted && !app.prevStartGame) {
		// (l'écran du mode cinéma s'éteint d'un coup : en s'éteignant doucement, il montrait déjà le
		// château, que le jeu dessine juste avant la première scène)
		app.cinemaScreen = 0.0f;
		// (et le noir tout de suite : en fondu, le donjon du château apparaissait un instant, le garde
		// en 3D et les fenêtres, avant la scène — l'intro « saccadée »)
		if (app.dungeonMode && app.cinemaSize != 3 && !lolvr::isCrtEnv(app.environment))
			app.cinema = 1.0f;
		// (1.34.1 : le moteur dit si la partie est neuve. Avant, une partie chargée au premier niveau attendait aussi, huit
		// secondes dans le noir.)
		app.startWait = true;
		app.startWaitUntil = now + 8.0;
		app.startBlock = -1;
	}
	app.prevStartGame = app.gameStarted;
	if (app.startWait) {
		if (!app.gameStarted || (app.level.level > 0 && app.level.level != 1) || now > app.startWaitUntil) {
			app.startWait = false;
		} else if (app.level.level > 0 && !app.level.newGame) {
			app.startWait = false;
			app.startLoaded = true;
		} else if (sceneAny) {
			app.startWait = false;
			app.forceCinema = true;
			app.forceSeen = false;
		} else if (app.level.level == 1) {
			const int pos = app.level.block * 4 + (app.level.direction & 3);
			if (app.startBlock < 0)
				app.startBlock = pos;
			else if (pos != app.startBlock)
				app.startWait = false;
		}
	}
	if (app.forceCinema)
		scene = sceneAny; // (la première scène de la partie, le garde : en mode cinéma)
	if (app.forceCinema) {
		if (scene)
			app.forceSeen = true;
		else if (app.forceSeen || !app.gameStarted)
			app.forceCinema = false;
	}
	// (la sortie d'un lieu par son EXIT — l'auberge — : le jeu garde un instant l'image du lieu dans
	// ses drapeaux alors qu'il dessine déjà la forêt ; l'écran de scène la montrait, cadre compris)
	// (1.22) La scène qui finit mène tout de suite à une autre région (Gladstone, l'arrivée d'un bateau) : le noir jusque-
	// là. Avant, le mur de forêt derrière l'image du lieu se voyait un instant. (4 s au plus)
	if (!app.level.stepLeaves)
		app.leavesSince = -1.0;
	else if (app.leavesSince < 0.0)
		app.leavesSince = now;
	// (1.27.1) Sur la case d'un lieu, tourné ailleurs : la forêt d'un coup, même si un pas en avant y mènerait à une autre
	// région (la marina et son bateau) ; elle passait par le noir.
	const bool turnedAway = app.dungeonMode && app.gameStarted && app.atHold && app.holdAway && !app.level.sceneBusy && !app.previewOn && app.placeLeavingStep == 0;
	const bool leavesNow = app.level.stepLeaves && app.cinema > 0.0f && app.gameStarted && now - app.leavesSince < 4.0 && !turnedAway;
	const bool leavingPlace = !leavesNow && app.dungeonMode && (now - app.placeExitAt < 0.6 || turnedAway) && !app.level.sceneBusy && !app.facePlace; // (0.90 : un pas en arrière, face au lieu : sa fenêtre reste)
	if (leavingPlace)
		scene = false;
	if (scene)
		app.screenNeededAt = now;
	bool show = need || scene || now - app.screenNeededAt < 0.1;
	// Mode cinéma : une scène (en partie), ou l'avant-partie (intro, menus, choix du personnage).
	const bool cinemaOk = app.dungeonMode && app.cinemaSize != 3 && !lolvr::isCrtEnv(app.environment);
	// (seulement un lieu, une boutique ou une séquence : pas un personnage qui parle devant le donjon)
	// (et devant l'image d'un lieu — la hutte de Buck, la marina, le gouffre d'Yvel Wood — : comme une
	// scène, le reste est noir ; on y clique la porte, et la scène du lieu suit sans changer d'écran)
	// (l'image d'un lieu, dès le pas qui y mène : celle déjà connue, puis celle du jeu, sans écran
	// éteint entre les deux)
	const bool holdPicture = app.dungeonMode && app.atHold && app.previewEntered && app.level.scenePicture && app.level.sceneCinema;
	const bool cinemaScene = !leavingPlace && !app.menuGap && ((scene && ((app.level.sceneCinema && app.level.scenePicture) || app.forceCinema || holdScene || noteScene || mapScene)) ||
	                         (app.dungeonMode && (app.previewOn || holdPicture)));
	if (cinemaOk && cinemaScene && app.gameStarted && !app.charSheet && !app.menuAlone && (!app.automapOpen || mapScene)) {
		// (0.92) Une scène qui commence en plein donjon (Lyle, l'esprit en haut de l'escalier de la Tour
		// blanche) : le donjon en 3D reste tant que le jeu éteint sa vue et rallume sa première image ; puis
		// la fenêtre paraît d'un coup, l'image à ses couleurs. Avant : le noir du mode cinéma d'abord, le
		// fondu du jeu dedans, puis l'image — une coupure. (Pas pour une porte ouverte, un lieu, une lettre,
		// la carte : leur noir est voulu.)
		const bool fromWorld = app.cinema <= 0.0f && !app.cinemaWanted && !app.previewOn && !holdPicture && app.doorSceneBlock < 0 &&
		                       !app.atHold && !noteScene && !mapScene && !app.forceCinema && app.dungeonMode;
		bool wait = false;
		if (fromWorld) {
			if (app.sceneWaitFrom < 0.0)
				app.sceneWaitFrom = now;
			const bool ready = app.cropLuma >= 0.03f && now - app.palChangedAt >= 0.09 && !app.frameIsDungeon;
			wait = !ready && now - app.sceneWaitFrom < 1.2;
			// (1.1) Pendant cette attente, pas d'écran du tout : les voyous du début du jeu, un cadre doré au
			// noir paraissait au hasard dans le donjon avant leur image.
			if (wait)
				show = false;
			if (!wait) {
				app.cinema = 1.0f;
				app.cinemaScreen = ready ? 1.0f : app.cinemaScreen;
			}
		}
		if (!wait) {
			app.cinemaSeenAt = now;
			app.cinemaSceneAt = now;
		}
	} else {
		app.sceneWaitFrom = -1.0;
	}
	// (deux scènes qui s'enchaînent avec une pause entre elles — le pont du gouffre d'Yvel Wood qui se
	// brise : une demi-seconde — : tant que le jeu montre encore l'image de la scène, le mode cinéma
	// reste, jusqu'à 1,5 s)
	if (cinemaOk && app.gameStarted && app.dungeonMode && app.level.scenePicture && app.level.sceneCinema && !leavingPlace &&
	    now - app.cinemaSceneAt < 1.5 && !app.charSheet && !app.menuAlone && !app.automapOpen)
		app.cinemaSeenAt = now;
	// (une fois la partie commencée, plus d'avant-partie : en quittant le jeu, il n'y a plus de partie
	// un court instant avant la fin, et le cadre doré du mode cinéma apparaissait)
	if (app.gameStarted)
		app.everStarted = true;
	const bool beforeGame = cinemaOk && app.cinemaIntro && !app.gameStarted && !app.everStarted && app.coreStarted && !app.exitRequested;
	// (un court délai : deux scènes qui s'enchaînent ne rallument pas le donjon entre elles)
	// La partie commence (après l'intro, ou une partie chargée) : on reste dans le noir un moment, le
	// temps que la première scène (le garde) arrive, sans montrer le château avant.
	if (app.gameStarted && !app.prevGameStarted && cinemaOk)
		app.cinemaSeenAt = now + 1.5;
	if (app.startLoaded) { // (chargée : juste le temps que son décor arrive)
		app.cinemaSeenAt = fmin(app.cinemaSeenAt, now + 0.3);
		app.startLoaded = false;
	}
	if (app.startWait && cinemaOk)
		app.cinemaSeenAt = now;
	app.prevGameStarted = app.gameStarted;
	// Une scène du mode cinéma qui mène ailleurs (l'entrée de la mine) : on reste dans le noir le
	// temps que le nouveau décor arrive, puis un seul fondu (celui du mode cinéma) le montre.
	if (cinemaOk && app.cinema > 0.0f && app.levelFadeIn < 1.0f) {
		if (app.clock - app.gfxWaitAt < 0.05)
			app.cinemaSeenAt = fmax(app.cinemaSeenAt, now - 0.1);
		else
			app.levelFadeIn = 1.0f;
	}
	// Une porte qu'on ouvre (le trône de Richard, une boutique, le bureau du writ) : le jeu éteint sa vue
	// derrière la porte ouverte, puis montre sa scène. Le mode cinéma commence avec ce noir (en fondu,
	// avec celui du jeu), au lieu de laisser revoir la porte fermée en 3D un instant avant la scène.
	if (app.doorAnim && app.doorLive) {
		app.doorRefLuma = std::max(app.doorRefLuma, app.viewLuma);
		if (app.viewLuma < 0.12f && app.viewLuma < 0.4f * app.doorRefLuma)
			app.doorDarkAt = now;
		// (0.80 : la porte ouverte, le jeu avance par elle — sa vue grossit, bords compris — : sur la porte
		// en 3D, elle montait puis redescendait. Le noir tout de suite, dès que les bords de la vue bougent.)
		if (!app.doorEdgeSet) {
			memcpy(app.doorEdgeRef, app.viewEdge, sizeof(app.viewEdge));
			app.doorEdgeSet = true;
		} else {
			float dsum = 0.0f;
			for (int k = 0; k < 12; k++)
				dsum += fabsf(app.viewEdge[k] - app.doorEdgeRef[k]);
			if (dsum / 12.0f > 0.03f && now - app.doorDarkAt > 1.0 && cinemaOk && app.gameStarted) {
				app.doorDarkAt = now;
				app.cinema = 1.0f;
				app.doorLive = false;
			}
		}
	} else if (!app.doorHold) {
		app.doorRefLuma = 0.0f;
		app.doorEdgeSet = false;
	}
	if (cinemaOk && app.gameStarted && now - app.doorDarkAt < 0.3)
		app.cinemaSeenAt = now;
	// (un pas dans un grand décor — le gouffre — : le noir tout de suite, jusqu'à sa scène ; 2 s au plus)
	if (cinemaOk && app.gameStarted && now - app.sceneryEnterAt < 2.0 && app.atHold)
		app.cinemaSeenAt = now;
	// La scène qui commence derrière une porte ouverte : en ressortant, on se retrouvera dos à elle.
	const bool cineSceneNow = cinemaOk && cinemaScene && app.gameStarted;
	if (cineSceneNow && !app.sceneWasCinema) {
		app.exitHold = false;
		if ((app.doorLive && (app.doorAnim || app.doorHold)) || now - app.doorDarkAt < 1.0) {
			app.doorSceneBlock = app.level.block;
			app.doorSceneDir = app.level.direction & 3;
			app.doorSceneLevel = app.level.level;
		} else {
			app.doorSceneBlock = -1;
		}
		app.doorLive = false; // (la porte de la scène n'est plus montrée en direct : le jeu la referme à la sortie)
		app.doorHoldUntil = 0.0;
	}
	// La fin d'une scène : le noir reste, l'écran courbe s'efface ; le donjon revient en un seul fondu
	// quand le jeu a fini (plus d'image de scène, plus de porte qui bouge, la palette au repos 0,25 s),
	// sans ses images de passage (la vieille image dans la vue, la porte fermée, les couleurs du fondu).
	if (!cineSceneNow && app.sceneWasCinema && cinemaOk && app.gameStarted) {
		app.exitHold = true;
		app.exitHoldSince = now;
		app.exitSettledSince = -1.0;
		// (1.15.1) L'écran s'éteint d'un coup : en s'effaçant, il montrait déjà la vue du jeu, avec Scotia au milieu de
		// la forêt, une demi-seconde avant le donjon en 3D.
		app.cinemaScreen = 0.0f;
	}
	app.sceneWasCinema = cineSceneNow;
	// La sortie d'un lieu (l'auberge, une hutte) : le groupe est dehors, tourné vers la forêt ; le jeu
	// y est déjà. Plus d'écran ni de noir : la forêt tout de suite.
	// (0.82 : l'écran de la scène ne montre jamais le donjon du jeu — son panneau de pierre, sa vue — : la
	// sortie d'un lieu par EXIT, l'auberge, le laissait un instant à l'écran ; tout de suite le donjon en 3D)
	const bool showsDungeon = !leavesNow && app.dungeonMode && app.frameIsDungeon && app.cinemaScreen > 0.0f && !app.cinemaTexFresh &&
	                          !app.previewOn && !app.level.sceneBusy && !mapScene && !noteScene && !app.forceCinema && !app.atlasLive;
	if (leavesNow && !cineSceneNow && cinemaOk) {
		app.exitHold = true;
		app.exitHoldSince = now;
		app.exitSettledSince = -1.0;
		app.doorSceneBlock = -1;
		app.cinemaScreen = 0.0f;
	} else if (app.placeLeavingStep > 0) {
		// (1.10.1) la sortie de la marina : le noir jusqu'à ce que le groupe lui tourne le dos
		app.exitHold = true;
		app.exitHoldSince = now;
		app.exitSettledSince = -1.0;
		app.doorSceneBlock = -1;
	} else if (leavingPlace || showsDungeon) {
		app.exitHold = false;
		app.cinema = 0.0f;
		app.cinemaScreen = 0.0f;
		app.cinemaSeenAt = -10.0;
		app.doorSceneBlock = -1;
		// (0.89 : et pas d'écran ordinaire non plus — la sortie de l'auberge : le mode cinéma coupé, le grand
		// écran du jeu, encore « demandé » par la scène qui venait de finir, montrait un instant son donjon,
		// panneau de pierre compris ; puis le jeu gardait encore 80 ms son drapeau d'image, et le noir
		// revenait avant la forêt en 3D)
		app.cinemaSceneAt = -10.0;
		app.screenNeededAt = -10.0;
		show = need;
	}
	if (app.exitHold) {
		const bool settled = !(app.level.scenePicture && app.level.sceneCinema) && !app.doorAnim && !app.cutscene &&
		                     now - app.palChangedAt > 0.25 && app.turnAskedAt < 0.0;
		if (!settled)
			app.exitSettledSince = -1.0;
		else if (app.exitSettledSince < 0.0)
			app.exitSettledSince = now;
		// Sorti par la porte par laquelle on était entré, toujours tourné vers elle (le trône de Richard,
		// une boutique) : demi-tour, dans le noir.
		if (settled && now - app.exitSettledSince > 0.15 && app.doorSceneBlock >= 0 && app.level.block == app.doorSceneBlock &&
		    (app.level.direction & 3) == app.doorSceneDir && app.level.level == app.doorSceneLevel && !app.level.sceneBusy) {
			CoreHost::get().turnAround();
			app.turnAskedAt = now;
			app.turnFromDir = app.level.direction & 3;
			app.doorSceneBlock = -1;
			app.exitSettledSince = -1.0;
		}
		if (app.turnAskedAt >= 0.0 && ((app.level.direction & 3) != app.turnFromDir || now - app.turnAskedAt > 1.0)) {
			app.turnAskedAt = -1.0;
			app.exitSettledSince = now; // (la vue tournée est dessinée : encore un instant)
		}
		if ((app.exitSettledSince >= 0.0 && now - app.exitSettledSince > 0.25) || now - app.exitHoldSince > 1.8 || !app.dungeonMode) {
			app.exitHold = false;
			app.turnAskedAt = -1.0;
		} else {
			app.cinemaSeenAt = now;
		}
	}
	if (app.previewWasOn && !app.previewOn && app.cinemaScreen > 0.0f)
		app.previewEndAt = now;
	app.previewWasOn = app.previewOn;
	app.cinemaWanted = cinemaOk && (now - app.cinemaSeenAt < 0.25 || beforeGame);
	{
		const float dt = (float)clampf((float)(now - app.cinemaTime), 0.0f, 0.1f);
		app.cinemaTime = now;
		app.cinema = clampf(app.cinema + (app.cinemaWanted ? dt : -dt) / 0.4f, 0.0f, 1.0f);
		// (un pas dans un lieu — l'auberge, la marina — : le noir d'un coup ; en fondu, l'image du lieu sur
		// le mur, en gros, se mêlait à l'écran de la scène, plus petit : une mise au point de caméra)
		// (0.82 : et l'écran de la scène aussi, d'un coup, quand son image est là : un seul passage, net, du
		// mur à l'écran ; avant, le noir complet, puis l'écran en fondu)
		// (0.89 : au premier instant du pas, une seule fois ; avant, la condition « le noir pas encore
		// complet » n'était jamais vraie — le pas met déjà le noir —, et l'écran arrivait en fondu : l'image
		// du mur, le noir, puis la même image qui se rallumait plus petite — la mise au point de l'auberge)
		// (0.90 : aussi face à l'image d'un lieu, sur la case d'à côté : sa fenêtre d'un coup)
		if (app.cinemaWanted && app.dungeonMode && ((app.atHold && now - app.holdEnteredAt < 2.0) || app.facePlace)) {
			const double snap = app.placeSnapAt > app.holdEnteredAt ? app.placeSnapAt : app.holdEnteredAt;
			if (app.holdSnapFor != snap) {
				app.holdSnapFor = snap;
				// (l'image du lieu déjà connue, ou celle que le jeu montre déjà ; jamais sa vue du donjon)
				if (app.previewOn || (app.cropLuma > 0.05f && !app.frameIsDungeon && app.level.scenePicture))
					app.cinemaScreen = 1.0f;
			}
			app.cinema = 1.0f;
		}
		// L'écran lui-même : seulement quand il y a une scène (ou l'avant-partie) à montrer.
		// (la première scène de la partie : le garde, d'abord debout dans le couloir, montré tel quel et
		// gardé en copie ; quand son visage paraît en gros plan, le couloir s'efface en fondu, 0,6 s)
		const bool guardNow = app.forceCinema && app.level.textRect == 0 && app.level.sceneBusy;
		// (plus de fondu depuis le couloir : il n'est plus montré)
		if (!app.forceCinema)
			app.guardHasFrame = false;
		app.guardPhase = guardNow;
		const bool picture = cinemaOk && ((cinemaScene && app.gameStarted) || beforeGame) && !app.exitHold;
		// (une nouvelle scène : l'image figée de la précédente — les deux voyous avant Scotia — ne
		// doit pas reparaître le temps que la nouvelle arrive)
		if (picture && !app.cinemaLive)
			app.cinemaTexFresh = false;
		app.cinemaLive = picture;
		// L'écran courbe n'apparaît qu'avec une image : le noir que le jeu montre avant sa scène (le bureau
		// du writ, presque une seconde) reste le noir tout autour, sans écran noir au milieu. (1,5 s au plus)
		bool screenOn = picture;
		// (1.10.1) Une note : l'écran attend son parchemin. La première lecture d'une partie charge son image
		// (0,4 s), et l'écran montrait pendant ce temps la vue du jeu d'avant, panneaux compris.
		if (noteScene && !app.noteReady)
			screenOn = false;
		if (leavesNow) // (1.22 : la scène est finie, on part : le noir)
			screenOn = false;
		// (le début de la partie : le garde debout dans le couloir, puis son gros plan, faisaient deux
		// images à la suite ; le noir jusqu'au gros plan, une seule scène)
		if (app.forceCinema && !app.level.sceneCinema)
			screenOn = false;
		// (0.80 : et un court instant encore quand le gros plan s'annonce : l'écran montrait d'abord la
		// dernière image du couloir, le garde dans le jeu, une fraction de seconde)
		if (app.forceCinema && app.level.sceneCinema) {
			if (app.guardCloseAt < 0.0)
				app.guardCloseAt = now;
			if (now - app.guardCloseAt < 0.3)
				screenOn = false;
		} else {
			app.guardCloseAt = -1.0;
		}
		if (picture && app.cinemaScreen <= 0.0f && app.gameStarted && !app.previewOn) {
			if (app.picWaitSince < 0.0)
				app.picWaitSince = now;
			if (app.cropLuma < 0.03f && now - app.picWaitSince < 1.5)
				screenOn = false;
		} else if (!picture) {
			app.picWaitSince = -1.0;
		}
		// (1.22) L'écran est là d'un coup, à sa place : en fondu, il semblait arriver. (Il s'éteint toujours doucement.)
		app.cinemaScreen = screenOn ? 1.0f : clampf(app.cinemaScreen - dt / 0.4f, 0.0f, 1.0f);
		if (screenOn)
			app.cinema = 1.0f;
	}
	// Sa place : fixe, face au groupe (voir cinemaYawOff).
	if (!app.cinemaWanted && app.cinema <= 0.0f)
		app.cinemaArmed = true;
	if (app.cinemaWanted && app.cinemaArmed && app.headValid) {
		// (sa place ne dépend plus de la tête : fixe, face au groupe — voir cinemaYawOff)
		app.cinemaArmed = false;
	}
	if (show && !app.screenShown && app.cinemaSize == 3 && app.gameStarted && app.dungeonMode && app.headValid && app.screenPlaced && !app.menuAlone && !app.charSheet) {
		// (1.21) Cinéma « Sans », en immersif : l'écran d'une scène face au groupe et devant les yeux, comme les autres tailles.
		const float d = screenDistance(app);
		app.screenYaw = app.dunYaw;
		app.anchorDir = normalize(app.headPos + rotate(quatYaw(app.dunYaw), {0, 0, -1}) * d + Vec3{0, -0.10f * d, 0} - app.anchorPos);
		placeScreen(app, false);
	} else if (show && !app.screenShown && app.dungeonVisible && app.headValid && app.screenPlaced) {
		// Il revient là où le joueur regarde, à sa distance et à sa hauteur habituelles.
		Vec3 f = rotate(app.headRot, {0, 0, -1});
		float delta = atan2f(-f.x, -f.z) - app.screenYaw;
		while (delta > 3.14159265f) delta -= 6.2831853f;
		while (delta < -3.14159265f) delta += 6.2831853f;
		if (fabsf(delta) > 0.6f) {
			app.anchorDir = rotate(quatYaw(delta), app.anchorDir);
			app.screenYaw += delta;
			placeScreen(app, false);
		}
	}
	if (app.menuGap)
		show = false;
	app.screenShown = show;
}

} // namespace lolvrapp

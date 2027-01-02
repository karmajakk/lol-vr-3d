// lol-vr-3d — render.cpp (voir app.h)
#include "app.h"

// (1.16) La part du donjon qu'on devine au plus autour d'une scène (perçue ; 1 : en pleine lumière).
static const float kCinemaAround = 0.26f;
static const float kQuitFade = 0.50f; // (1.25.1) le fondu au noir de la fermeture (le moteur attend 0,7 s)

namespace lolvrapp {

// L'image d'un lieu, montrée en mode cinéma dès le pas qui y mène : à la place de la vue du jeu
// (320 x 200, le reste noir), comme le jeu la montrera.
void uploadPreview(App &app) {
	const lolvr::LevelSnapshot &l = app.level;
	if (!app.previewOn || app.previewPic < 0 || (size_t)(app.previewPic + 1) * 176 * 120 * 3 > l.placeRgb.size())
		return;
	if (app.previewTex && app.previewTexPic == app.previewPic && app.previewTexSerial == l.placeSerial)
		return;
	static std::vector<uint8_t> img;
	img.assign((size_t)320 * 200 * 4, 0);
	const uint8_t *pic = &l.placeRgb[(size_t)app.previewPic * 176 * 120 * 3];
	for (int y = 0; y < 200; y++)
		for (int x = 0; x < 320; x++) {
			uint8_t *d = &img[((size_t)y * 320 + x) * 4];
			d[3] = 255;
			if (x >= 112 && x < 288 && y < 120) {
				const uint8_t *q = pic + ((size_t)y * 176 + (x - 112)) * 3;
				d[0] = q[0]; d[1] = q[1]; d[2] = q[2];
			}
		}
	if (!app.previewTex) {
		glGenTextures(1, &app.previewTex);
		glBindTexture(GL_TEXTURE_2D, app.previewTex);
		glTexImage2D(GL_TEXTURE_2D, 0, app.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, 320, 200, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.data());
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	} else {
		glBindTexture(GL_TEXTURE_2D, app.previewTex);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 320, 200, GL_RGBA, GL_UNSIGNED_BYTE, img.data());
	}
	glBindTexture(GL_TEXTURE_2D, 0);
	app.previewTexPic = app.previewPic;
	app.previewTexSerial = l.placeSerial;
}

void uploadFrame(App &app) {
	if (!app.frameDirty || app.frame.width <= 0 || app.frame.height <= 0)
		return;
	app.frameDirty = false;
	glBindTexture(GL_TEXTURE_2D, app.srcTex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	if (app.srcTexW != app.frame.width || app.srcTexH != app.frame.height) {
		app.srcTexW = app.frame.width;
		app.srcTexH = app.frame.height;
		glTexImage2D(GL_TEXTURE_2D, 0, app.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, app.srcTexW, app.srcTexH, 0,
		             GL_RGBA, GL_UNSIGNED_BYTE, app.frame.rgba.data());
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	} else {
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, app.srcTexW, app.srcTexH, GL_RGBA, GL_UNSIGNED_BYTE, app.frame.rgba.data());
	}
	glBindTexture(GL_TEXTURE_2D, 0);
	// Mode cinéma : la copie de l'image pour l'écran courbe, tant que la scène dure.
	// (une scène qui mène dans une autre région — la porte de Gladstone — : dès que le niveau change,
	// l'écran garde sa dernière image ; la vue du jeu montre déjà l'intérieur du château)
	// (et le noir du jeu entre deux scènes — la marina, puis le bateau — : l'écran le suit, au lieu de
	// garder la dernière image de la scène d'avant, qui reparaissait un instant)
	// (0.92) Les fondus au noir du jeu dans une scène (l'auberge, Lyle, la dame puis le bateau, l'esprit de
	// la Tour blanche) : l'écran garde sa dernière image, puis passe d'un coup à la suivante, une fois
	// celle-ci à ses couleurs (la palette ne bouge plus). Le début d'un fondu : la même image, sa palette
	// qui change et s'assombrit — ou déjà le noir. Une image d'avant le noir qui revient dans d'autres
	// couleurs (la dame, dans celles du bateau) n'est pas « la suivante ». Le retour au donjon, lui, reste
	// noir jusqu'à la 3D (plus bas). Remplace le noir de 0.82-0.90 (« cineStale »).
	// (1.9.3 : une fois la partie commencée seulement. Avant — le menu principal, le choix du personnage —,
	// l'écran suit les fondus du jeu jusqu'au noir : il restait près d'une seconde sur l'image à demi éteinte.)
	if (app.dungeonMode && app.gameStarted && app.cinemaLive && !app.forceCinema && !app.atlasLive && !app.previewOn && !(app.noteShown && !app.noteReady)) {
		const double t = nowSeconds();
		const bool dark = app.cropLuma < 0.03f;
		const bool palMoving = t - app.palChangedAt < 0.09;
		if (!app.fadeHold) {
			if (app.cinemaTex && app.cinemaTexFresh && app.fadeLastLuma >= 0.03f &&
			    (dark || (palMoving && app.level.viewHash == app.fadeLastHash && app.cropLuma < app.fadeLastLuma - 0.004f))) {
				app.fadeHold = true;
				app.fadeHoldAt = t;
				app.fadeHoldHash = app.fadeLastHash;
				app.fadeHoldPal = app.fadeLastPal;
			}
		} else {
			const bool staleBack = app.level.viewHash == app.fadeHoldHash && app.palHash != app.fadeHoldPal;
			if ((!dark && !palMoving && !staleBack) || t - app.fadeHoldAt > 5.0 || app.frameIsDungeon)
				app.fadeHold = false;
		}
		if (!app.fadeHold) {
			app.fadeLastHash = app.level.viewHash;
			app.fadeLastLuma = app.cropLuma;
			app.fadeLastPal = app.palHash;
		}
	} else {
		app.fadeHold = false;
		app.fadeLastLuma = -1.0f;
	}
	const bool cineNow = !app.fadeHold && !(app.dungeonMode && app.noteShown && !app.noteReady) && app.cinemaLive && app.clock >= app.cineFreezeUntil && !(app.dungeonMode && app.frameIsDungeon && !app.forceCinema && !app.atlasLive) &&
	                     (!app.gameStarted || (app.level.sceneCinema && app.level.scenePicture && (app.level.sceneBusy || app.cutscene)) ||
	                      app.cropLuma < 0.03f ||
	                      // (une lettre, un parchemin : sans image de scène, mais c'est elle qu'on montre ; l'écran
	                      // restait noir, un cadre vide ; de même un lieu, ou le garde du début)
	                      (app.dungeonMode && (app.noteShown || app.holdScene || app.forceCinema || (app.mapClassic && app.automapOpen))));
	if (cineNow) {
		if (!app.cinemaTex)
			glGenTextures(1, &app.cinemaTex);
		glBindTexture(GL_TEXTURE_2D, app.cinemaTex);
		if (app.cinemaTexW != app.frame.width || app.cinemaTexH != app.frame.height) {
			app.cinemaTexW = app.frame.width;
			app.cinemaTexH = app.frame.height;
			glTexImage2D(GL_TEXTURE_2D, 0, app.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, app.cinemaTexW, app.cinemaTexH, 0, GL_RGBA, GL_UNSIGNED_BYTE, app.frame.rgba.data());
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		} else {
			glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, app.cinemaTexW, app.cinemaTexH, GL_RGBA, GL_UNSIGNED_BYTE, app.frame.rgba.data());
		}
		glBindTexture(GL_TEXTURE_2D, 0);
		app.cinemaTexFresh = true;
	}

	if (app.guardPhase) {
		if (!app.guardTex)
			glGenTextures(1, &app.guardTex);
		glBindTexture(GL_TEXTURE_2D, app.guardTex);
		if (app.guardTexW != app.frame.width || app.guardTexH != app.frame.height) {
			app.guardTexW = app.frame.width;
			app.guardTexH = app.frame.height;
			glTexImage2D(GL_TEXTURE_2D, 0, app.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, app.guardTexW, app.guardTexH, 0, GL_RGBA, GL_UNSIGNED_BYTE, app.frame.rgba.data());
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		} else {
			glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, app.guardTexW, app.guardTexH, GL_RGBA, GL_UNSIGNED_BYTE, app.frame.rgba.data());
		}
		glBindTexture(GL_TEXTURE_2D, 0);
		app.guardHasFrame = true;
	}

	if (!app.dungeonMode && app.split && app.inDungeon && !app.menuAlone) {
		// (l'avant-dernière : la dernière peut déjà montrer le menu)
		app.keepViewOld.swap(app.keepView);
		app.keepView = app.frame.rgba;
		app.keepW = app.frame.width;
		app.keepH = app.frame.height;
	}

	// Couleur moyenne de l'image : l'écran éclaire doucement les gants et la pièce.
	const uint8_t *px = app.frame.rgba.data();
	const size_t count = (size_t)app.frame.width * (size_t)app.frame.height;
	float sum[3] = {0, 0, 0};
	size_t n = 0;
	for (size_t i = 0; i < count; i += 53, n++)
		for (int k = 0; k < 3; k++) {
			float c = (float)px[i * 4 + k] * (1.0f / 255.0f);
			sum[k] += c * c; // approximation de la conversion sRGB -> linéaire
		}
	if (n > 0) {
		Vec3 avg{sum[0] / (float)n, sum[1] / (float)n, sum[2] / (float)n};
		app.screenGlow = lolvr::lerp(app.screenGlow, avg, 0.25f);
	}
	// Mode cinéma : la couleur de chaque bord de la partie montrée (une bande de 6 pixels), pour le
	// halo autour de l'écran courbe. Lissée, pour qu'il ne papillote pas.
	if (cineNow) {
		const int W = app.frame.width, Hh = app.frame.height;
		const float sx = (float)W / 320.0f, sy = (float)Hh / 200.0f;
		const int x0 = (int)(app.cropX * sx), y0 = (int)(app.cropY * sy);
		const int x1 = std::min(W, (int)((app.cropX + app.cropW) * sx)), y1 = std::min(Hh, (int)((app.cropY + app.cropH) * sy));
		const int bw = std::max(1, (int)(6 * sx)), bh = std::max(1, (int)(6 * sy));
		const int boxes[4][4] = {{x0, y0, x0 + bw, y1}, {x1 - bw, y0, x1, y1}, {x0, y0, x1, y0 + bh}, {x0, y1 - bh, x1, y1}};
		for (int k = 0; k < 4; k++) {
			float acc[3] = {0, 0, 0};
			int cnt = 0;
			for (int y = std::max(0, boxes[k][1]); y < std::min(Hh, boxes[k][3]); y += 2)
				for (int x = std::max(0, boxes[k][0]); x < std::min(W, boxes[k][2]); x += 2, cnt++)
					for (int c = 0; c < 3; c++) {
						const float v = (float)px[((size_t)y * W + x) * 4 + c] * (1.0f / 255.0f);
						acc[c] += v * v;
					}
			if (cnt > 0)
				app.cinemaEdge[k] = lolvr::lerp(app.cinemaEdge[k], Vec3{acc[0] / cnt, acc[1] / cnt, acc[2] / cnt}, 0.2f);
		}
	}
}

bool acquireImage(Swapchain &sc, uint32_t &index) {
	XrSwapchainImageAcquireInfo acquire{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
	if (XR_FAILED(xrAcquireSwapchainImage(sc.handle, &acquire, &index)))
		return false;
	XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
	wait.timeout = XR_INFINITE_DURATION;
	if (XR_FAILED(xrWaitSwapchainImage(sc.handle, &wait))) {
		XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
		xrReleaseSwapchainImage(sc.handle, &release);
		return false;
	}
	return true;
}

void releaseImage(Swapchain &sc) {
	XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
	xrReleaseSwapchainImage(sc.handle, &release);
}

bool renderQuad(App &app) {
	uint32_t index = 0;
	if (!acquireImage(app.quadSwapchain, index))
		return false;
	const int sw = app.quadSwapchain.width, sh = app.quadSwapchain.height;
	// L'image occupe le centre du calque, au format de ce qui est affiché, entourée d'une petite
	// marge noire cachée sous le cadre.
	float aspect = app.dispW / app.dispH;
	int vh = kQuadImageH, vw = (int)((float)vh * aspect + 0.5f);
	if (vw > kQuadImageW) {
		vw = kQuadImageW;
		vh = (int)((float)vw / aspect + 0.5f);
	}
	// (un menu montré seul, sans cadre — la boîte de la défaite — : sans marge, sinon ses bords noirs
	// faisaient deux bandes dessus et dessous)
	const bool frameless = screenFrameless(app);
	const int mX = frameless ? 0 : kQuadMarginX, mY = frameless ? 0 : kQuadMarginY;
	int vx = mX, vy = mY;
	app.quadRectW = vw + 2 * mX;
	app.quadRectH = vh + 2 * mY;
	app.quadScaleX = (float)app.quadRectW / (float)vw;
	app.quadScaleY = (float)app.quadRectH / (float)vh;
	(void)sh;
	glBindFramebuffer(GL_FRAMEBUFFER, app.fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, app.quadSwapchain.images[index].image, 0);
	glViewport(0, 0, sw, app.quadSwapchain.height);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	if (app.srcTexW > 0) {
		glViewport(vx, vy, vw, vh);
		glUseProgram(app.blitProgram);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, app.srcTex);
		glUniform2f(app.blitTexSize, (float)app.srcTexW, (float)app.srcTexH);
		glUniform1f(app.blitGamma, brightnessGamma(app.comfort.brightness));
		glUniform2f(app.blitOutSize, (float)vw, (float)vh);
		float sx = (float)app.srcTexW / 320.0f, sy = (float)app.srcTexH / 200.0f;
		// Avec la ligne de messages collée dessous : la scène en haut, la ligne en bas.
		int bandPx = app.bandH > 0.0f ? (int)((float)vh * app.bandH / (app.cropH + app.bandH) + 0.5f) : 0;
		glViewport(vx, vy + bandPx, vw, vh - bandPx);
		glUniform2f(app.blitOutSize, (float)vw, (float)(vh - bandPx));
		glUniform4f(app.blitRect, app.cropX * sx, app.cropY * sy, app.cropW * sx, app.cropH * sy);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		if (bandPx > 0) {
			glViewport(vx, vy, vw, bandPx);
			glUniform2f(app.blitOutSize, (float)vw, (float)bandPx);
			glUniform4f(app.blitRect, app.bandRect[0] * sx, app.bandRect[1] * sy, app.bandRect[2] * sx, app.bandRect[3] * sy);
			glDrawArrays(GL_TRIANGLES, 0, 3);
		}
		glBindTexture(GL_TEXTURE_2D, 0);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	releaseImage(app.quadSwapchain);
	return true;
}

// (1.30.2) Un menu de l'app sur sa propre couche, comme l'écran du jeu : le casque l'échantillonne à pleine résolution au lieu
// de la prendre dans l'image 3D des yeux.
static bool renderSharpLayer(App &app, int slot, XrCompositionLayerQuad &layer) {
	const SceneState::Panel *pn = nullptr;
	for (const SceneState::Panel &p : app.ss.panels)
		if (p.visible && p.sharp == slot)
			pn = &p;
	Swapchain &sc = app.sharpSwapchains[slot];
	if (!pn || sc.images.empty() || pn->texW < 1 || pn->texH < 1)
		return false;
	const int k = std::min(kSharpSize / pn->texW, kSharpSize / pn->texH); // (un nombre entier de points par pixel)
	uint32_t index = 0;
	if (k < 1 || !acquireImage(sc, index))
		return false;
	const int w = pn->texW * k, h = pn->texH * k;
	glBindFramebuffer(GL_FRAMEBUFFER, app.fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sc.images[index].image, 0);
	const bool ok = app.scene.renderSharp(app.ss, slot, w, h) != nullptr;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	releaseImage(sc);
	if (!ok)
		return false;
	layer = XrCompositionLayerQuad{XR_TYPE_COMPOSITION_LAYER_QUAD};
	layer.space = app.localSpace;
	layer.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
	layer.subImage.swapchain = sc.handle;
	layer.subImage.imageRect.offset = {0, 0};
	layer.subImage.imageRect.extent = {w, h};
	layer.pose.orientation = toXr(lolvr::quatBasis(pn->right, pn->up));
	layer.pose.position = toXr(pn->center);
	layer.size = {2.0f * (pn->halfW + pn->border), 2.0f * (pn->halfH + pn->border)};
	return true;
}

// (1.22) Le livre des sorts et la boussole, quand le groupe les reçoit : le jeu les fait apparaître sur ses panneaux de
// pierre, que le casque ne montre pas ; on ne voyait rien pendant une douzaine de secondes. L'image s'anime devant le
// joueur, dans l'air, sans la pierre : seuls les pixels qui ont changé depuis juste avant sont montrés.
static void giftPanel(App &app, double now, SceneState::Panel &p) {
	const int fw = app.frame.width, fh = app.frame.height;
	const bool frameOk = fw >= 320 && fh >= 200 && app.frame.rgba.size() >= (size_t)fw * fh * 4;
	// (1.25.3 : plus la boussole, que son bras — ou la colonne — montre apparaître à sa place)
	const uint32_t r = app.gameStarted && app.split && (app.level.giftRect & 511) < 288 ? app.level.giftRect : 0;
	auto at = [&](int x, int y) { return app.frame.rgba.data() + ((size_t)(y * fh / 200) * fw + (size_t)(x * fw / 320)) * 4; };
	static double stoneAt = -10.0;
	if (!r) {
		// (la pierre telle qu'elle est, gardée quatre fois par seconde : le parchemin à gauche, la boussole à droite)
		if (frameOk && app.gameStarted && app.split && now - stoneAt > 0.25) {
			stoneAt = now;
			app.giftStone.resize((size_t)320 * 200 * 4);
			for (int y = 0; y < 200; y++)
				for (int x = 0; x < 320; x++)
					memcpy(&app.giftStone[((size_t)y * 320 + x) * 4], at(x, y), 4);
		}
		app.giftRect = 0;
		return;
	}
	const int x0 = (int)(r & 511), y0 = (int)((r >> 9) & 127), w = (int)((r >> 16) & 511), h = (int)((r >> 25) & 127) * 2;
	if (!frameOk || app.giftStone.empty() || w < 8 || h < 8 || x0 + w > 320 || y0 + h > 200 || !app.headValid)
		return;
	if (app.giftRect != r) {
		app.giftRect = r;
		app.giftYaw = app.dungeonMode ? app.dunYaw : app.screenYaw;
		app.giftPos = app.headPos + rotate(quatYaw(app.giftYaw), {0, 0, -1}) * 0.90f + Vec3{0, -0.10f, 0};
		if (!app.giftTex)
			glGenTextures(1, &app.giftTex);
		if (x0 >= 112 && x0 < 288) // (dans la vue : telle qu'elle est maintenant, le groupe vient de faire un pas)
			for (int y = 0; y < 200; y++)
				for (int x = 0; x < 320; x++)
					memcpy(&app.giftStone[((size_t)y * 320 + x) * 4], at(x, y), 4);
	}
	static std::vector<uint8_t> img;
	img.assign((size_t)w * h * 4, 0);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			const uint8_t *q = at(x0 + x, y0 + y), *o = &app.giftStone[((size_t)(y0 + y) * 320 + x0 + x) * 4];
			uint8_t *d = &img[((size_t)y * w + x) * 4];
			if (abs(q[0] - o[0]) + abs(q[1] - o[1]) + abs(q[2] - o[2]) > 6) {
				memcpy(d, q, 3);
				d[3] = 255;
			}
		}
	glBindTexture(GL_TEXTURE_2D, app.giftTex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, app.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.data());
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
	p = SceneState::Panel();
	p.visible = true;
	p.texture = app.giftTex;
	p.texW = w;
	p.texH = h;
	p.center = app.giftPos;
	p.right = rotate(quatYaw(app.giftYaw), {1, 0, 0});
	p.up = {0, 1, 0};
	const float px = x0 >= 112 ? 0.0036f : 0.0021f; // (le parchemin : 44 cm ; le gaz d'un piège, à l'échelle de la vue)
	p.halfW = px * (float)w;
	p.halfH = px * 1.2f * (float)h;
	if (app.giftHeld && x0 < 112) { // (1.26) « Colonne » : le livre se forme à sa place, sur la pierre
		p.center = app.giftC;
		p.right = app.giftR;
		p.up = app.giftU;
		p.halfW = app.giftHW;
		p.halfH = app.giftHH;
		p.layer = 3;
	}
	p.cutout = true;
	p.border = 0.0f;
}

void fillSceneState(App &app, double now, bool focused) {
	SceneState &s = app.ss;
	// (1.13 : au premier lancement, la bibliothèque et l'intro sur son grand écran, la fenêtre du choix devant ; avant,
	// le noir jusqu'au choix)
	s.environment = app.environment;
	s.theme = app.shownTheme;
	s.time = now - app.startTime;
	s.screenPos = viewCenter(app);
	s.screenRot = screenRot(app);
	s.screenWidth = app.dispW;
	s.screenAspect = app.dispH / app.dispW;
	s.hitRight = app.hitRight;
	s.hitUp = app.hitUp;
	s.hitRadius = app.hitRadius;
	s.pointerLong = app.pointerLong;
	s.roomPos = app.roomPos;
	s.roomYaw = app.anchorYaw;
	// Le donjon : la case du groupe sous les pieds du joueur, la direction du groupe droit devant lui.
	s.dungeonVisible = app.dungeonVisible;
	s.dungeonModel = lolvr::dungeonModel(app.roomPos, app.dunYaw, app.partyX, app.partyZ, app.partyYaw);
	s.dungeonLight = app.dungeonLight;
	s.dungeonReach = app.dungeonReach;
	memcpy(s.dungeonTint, app.dungeonTint, sizeof(s.dungeonTint));
	// Le confort : la luminosité de la vue du jeu, la vignette pendant que le groupe bouge.
	s.gamma = brightnessGamma(app.comfort.brightness);
	s.blackout = app.gameQuitting ? fminf(1.0f, (float)(now - app.quitAt) / kQuitFade) : 0.0f;
	// Un coup dans le dos : l'éclair rouge au bord de la vue, qui s'éteint en un tiers de seconde.
	{
		static double last = now;
		app.hurtFlash = fmaxf(0.0f, app.hurtFlash - (float)(now - last) / 0.6f);
		last = now;
		s.flash = app.hurtFlash;
	}
	{
		const int v = app.comfort.vignette;
		s.vignette = v > 0 && app.dungeonVisible && app.cinema < 0.5f ? app.motion * (v == 2 ? 1.0f : 0.85f) : 0.0f;
		s.vignetteInner = v == 2 ? 0.45f : 0.90f;
		s.vignetteOuter = v == 2 ? 1.05f : 1.60f;
	}
	{
		lolvr::SceneState::Panel &p = s.panels[lolvr::SceneState::kMaxPanels - 3];
		p = lolvr::SceneState::Panel();
		if (app.liveWall && app.dungeonVisible && app.inDungeon && app.cinema <= 0.0f && app.srcTexW > 0) {
			p.visible = true;
			p.center = lolvr::transformPoint(s.dungeonModel, app.liveWallC);
			p.right = normalize(lolvr::transformDir(s.dungeonModel, app.liveWallR));
			p.up = normalize(lolvr::transformDir(s.dungeonModel, Vec3{0, 1, 0}));
			p.halfW = lolvr::kBlockSize * 0.5f;
			p.halfH = lolvr::kWallHeight * 0.5f;
			p.u0 = 112.0f / 320.0f; p.v0 = 0.0f; p.u1 = 288.0f / 320.0f; p.v1 = 120.0f / 200.0f;
			p.border = 0.0f;
			p.layer = -1;
		} else if ((((app.doorAnim && app.doorLive) || app.doorHold) || barrierWallAhead(app)) && !app.level.scenePicture && app.dungeonVisible && app.inDungeon && app.cinema <= 0.0f && app.srcTexW > 0 && app.visBlock >= 0) {
			// Une porte qui s'ouvre (une boutique du château, la herse) : le jeu l'anime sur sa vue ; la porte
			// en 3D montre la vue du jeu en direct, la part du mur à un pas (comme les murs capturés).
			static const int ddx[4] = {0, 1, 0, -1}, ddz[4] = {-1, 0, 1, 0};
			const int d = app.level.direction & 3, ahead = (app.visBlock + ddx[d] + ddz[d] * 32) & 1023;
			float bx, bz;
			lolvr::blockCenter(ahead, bx, bz);
			const float S = lolvr::kBlockSize;
			// (1.12.2 : dans le plan exact du mur — les panneaux passent toujours devant le donjon — ; à 3 cm devant,
			// la vue en direct paraissait un rien plus grande que le mur fixe)
			const Vec3 c{bx - ddx[d] * S * 0.5f, lolvr::kWallHeight * 0.5f, bz - ddz[d] * S * 0.5f};
			static float bandTab[lolvr::kDunTexSize][3];
			auto doorBands = [&](const std::vector<lolvr::FootBand> &list) {
				const float x0 = (float)list.front().x0, w = (float)list.back().x1 - x0;
				p.bandCount = 0;
				p.v1 = 0.0f;
				for (const lolvr::FootBand &b : list) {
					float *o = bandTab[p.bandCount++];
					o[0] = ((float)b.x0 - x0) / w;
					o[1] = ((float)b.x1 - x0) / w;
					o[2] = (8.0f + b.foot * (float)lolvr::kDunTexSize) / 200.0f;
					p.v1 = std::max(p.v1, o[2]);
				}
				p.bands = bandTab;
			};
			p.visible = true;
			p.center = lolvr::transformPoint(s.dungeonModel, c);
			p.right = normalize(lolvr::transformDir(s.dungeonModel, Vec3{(float)-ddz[d], 0.0f, (float)ddx[d]}));
			p.up = normalize(lolvr::transformDir(s.dungeonModel, Vec3{0, 1, 0}));
			p.halfW = S * 0.5f;
			p.halfH = lolvr::kWallHeight * 0.5f;
			p.u0 = 136.0f / 320.0f; p.v0 = 8.0f / 200.0f; p.u1 = 264.0f / 320.0f; p.v1 = 104.0f / 200.0f;
			// Une porte au fond de son renfoncement (les boutiques, le trône, le bureau du writ) : la vue du
			// jeu posée exactement comme la porte en 3D — au même plan, en profondeur, avec la même part du
			// dessin du jeu sur toute la largeur et la hauteur de la case. (Avant : la part du mur à un pas,
			// sur la face ; la porte du jeu, dessinée plus loin, y paraissait surélevée.)
			const int wt = app.level.walls[(size_t)ahead * 4 + ((d + 2) & 3)];
			const bool barrierWall = app.barrierAnim || barrierWallAhead(app);
			if (!barrierWall && wt > 0 && wt < 256 && app.dunTex.planeDepth[wt] > 0.0f && app.dunTex.typeLayer[wt] >= 0 &&
			    app.dunTex.planeFoot[wt] > app.dunTex.planeTop[wt] + 0.05f) {
				const float r = app.dunTex.planeDepth[wt], H = lolvr::kWallHeight, T = (float)lolvr::kDunTexSize;
				// (le même haut que la porte en 3D : sous le linteau, vu des yeux du jeu)
				const float fRows = (float)lolvr::kDunWallRows * (S * 0.5f) / H;
				const float yPlane = std::max(H, H * 0.5f + (56.0f - (8.0f + app.dunTex.planeTop[wt] * T)) / fRows * (S * 0.5f * r));
				const Vec3 cp{bx - ddx[d] * (S * 0.5f - (r - 1.0f) * S * 0.5f + 0.004f), yPlane * 0.5f,
				              bz - ddz[d] * (S * 0.5f - (r - 1.0f) * S * 0.5f + 0.004f)};
				p.center = lolvr::transformPoint(s.dungeonModel, cp);
				p.halfH = yPlane * 0.5f;
				p.u0 = (136.0f + app.dunTex.planeU0[wt] * T) / 320.0f;
				p.u1 = (136.0f + app.dunTex.planeU1[wt] * T) / 320.0f;
				p.v0 = (8.0f + app.dunTex.planeTop[wt] * T) / 200.0f;
				p.v1 = (8.0f + app.dunTex.planeFoot[wt] * T) / 200.0f;
				doorBands(lolvr::footBands(app.dunTex, wt, (int)lroundf(app.dunTex.planeU0[wt] * T), (int)lroundf(app.dunTex.planeU1[wt] * T)));
			} else if (!barrierWall && wt > 0 && wt < 256 && app.dunTex.footFit[wt] && app.dunTex.faceDepth[wt] == 1.0f && app.dunTex.doorLayer[wt] < 0) {
				// (1.9.3) Une porte peinte sur le mur, posée au sol par son pied (la salle du trône : le jeu la
				// dessine 15 pixels au-dessus du bas du mur ; dungeon_mesh.cpp étire chaque colonne jusqu'au sol) :
				// la vue en direct, étirée pareil. (1.12.2 : par les mêmes bandes de colonnes que le mur fixe, sur
				// toute sa largeur ; avec un seul pied pour toute la porte, ses côtés bougeaient encore un peu.)
				doorBands(lolvr::footBands(app.dunTex, wt, 0, lolvr::kDunTexSize));
			}
			if (!barrierWall) {
				// (1.12.2) La même lumière que le mur fixe : son ombre d'est et d'ouest, et la pénombre du lieu.
				float k = clampf(1.15f - length(p.center - app.headPos) / fmaxf(s.dungeonReach, 0.1f), 0.0f, 1.0f);
				k = k * k * (3.0f - 2.0f * k);
				const bool dim = s.dungeonReach < 5.5f;
				p.light = ((d & 1) ? 0.82f : 1.0f) * s.dungeonLight * ((dim ? 0.10f : 0.04f) * (1.0f - k) + (dim ? 0.75f : 1.0f) * k);
			}
			if (barrierWall) {
				// (0.81 : pas seulement pendant son animation — tout le temps qu'on lui fait face, à un ou deux
				// pas : un mur qui montre ce que le jeu en montre, sans contraste quand elle disparaît)
				// La barrière de Scotia : le jeu la dessine sur la face de sa case (à un pas : la face entière,
				// 136..264 x 8..104 ; à deux pas : 160..240 x 20..83). Sa vue en direct, cette part-là, posée
				// sur la barrière en 3D, à la même face (avant : toute la vue, sur un mur à un pas devant le
				// groupe, comme un nouveau mur en gros plan).
				int n = 0, bb = app.visBlock;
				for (int k = 1; k <= 2 && !n; k++) {
					bb = (bb + ddx[d] + ddz[d] * 32) & 1023;
					if (app.level.walls[(size_t)bb * 4 + ((d + 2) & 3)])
						n = k;
				}
				p.bands = nullptr;
				if (!n) {
					p.visible = false;
				} else {
					float qx, qz;
					lolvr::blockCenter(bb, qx, qz);
					const Vec3 cq{qx - ddx[d] * (S * 0.5f + 0.03f), lolvr::kWallHeight * 0.5f, qz - ddz[d] * (S * 0.5f + 0.03f)};
					p.center = lolvr::transformPoint(s.dungeonModel, cq);
					p.halfW = S * 0.5f;
					p.halfH = lolvr::kWallHeight * 0.5f;
					if (n == 1) {
						p.u0 = 136.0f / 320.0f; p.v0 = 8.0f / 200.0f; p.u1 = 264.0f / 320.0f; p.v1 = 104.0f / 200.0f;
						// (0.82 : gardée telle que le jeu la montre à un pas — de plus loin, il la dessine en plus
						// petit, moins détaillée : le mur changeait d'image en s'approchant)
						const int fw = app.frame.width, fh = app.frame.height;
						if (!app.barrierAnim && fw >= 320 && fh >= 200 && app.frame.rgba.size() >= (size_t)fw * fh * 4) {
							static std::vector<uint8_t> img((size_t)128 * 96 * 4);
							for (int y = 0; y < 96; y++)
								for (int x = 0; x < 128; x++)
									memcpy(&img[((size_t)y * 128 + x) * 4], app.frame.rgba.data() + ((size_t)((8 + y) * fh / 200) * fw + (size_t)((136 + x) * fw / 320)) * 4, 4);
							if (!app.barrierTex) {
								glGenTextures(1, &app.barrierTex);
								glBindTexture(GL_TEXTURE_2D, app.barrierTex);
								glTexImage2D(GL_TEXTURE_2D, 0, app.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, 128, 96, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.data());
								glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
								glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
								glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
								glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
							} else {
								glBindTexture(GL_TEXTURE_2D, app.barrierTex);
								glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
								glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 128, 96, GL_RGBA, GL_UNSIGNED_BYTE, img.data());
							}
							glBindTexture(GL_TEXTURE_2D, 0);
							app.barrierTexBlock = bb;
							app.barrierTexLevel = app.level.level;
						}
					} else if (!app.barrierAnim && app.barrierTex && app.barrierTexBlock == bb && app.barrierTexLevel == app.level.level) {
						p.texture = app.barrierTex;
						p.texW = 128;
						p.texH = 96;
						p.u0 = 0.0f; p.v0 = 0.0f; p.u1 = 1.0f; p.v1 = 1.0f;
					} else {
						p.u0 = 160.0f / 320.0f; p.v0 = 20.0f / 200.0f; p.u1 = 240.0f / 320.0f; p.v1 = 83.0f / 200.0f;
					}
				}
			}
			p.border = 0.0f;
			p.layer = -1;
		}
	}
	s.keepFrame = false; // (1.19 : il restait seul dans le vide une fois le menu fermé, jusqu'en immersif)
	if (!app.dungeonMode) {
		lolvr::SceneState::Panel &p = s.panels[lolvr::SceneState::kMaxPanels - 3];
		p = lolvr::SceneState::Panel();
		const bool keep = app.menuOnWrist && !app.keepViewOld.empty() && app.keepViewOld.size() == (size_t)app.keepW * app.keepH * 4;
		if (keep && !app.keepShown) {
			if (!app.keepTex)
				glGenTextures(1, &app.keepTex);
			glBindTexture(GL_TEXTURE_2D, app.keepTex);
			glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
			glTexImage2D(GL_TEXTURE_2D, 0, app.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, app.keepW, app.keepH, 0, GL_RGBA, GL_UNSIGNED_BYTE, app.keepViewOld.data());
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glBindTexture(GL_TEXTURE_2D, 0);
		}
		app.keepShown = keep;
		if (keep) {
			const float w = screenWidth(app), h = w * lolvr::kSplitViewHeight;
			const Quat rot = quatYaw(app.screenYaw);
			p.visible = true;
			p.texture = app.keepTex;
			p.texW = app.keepW;
			p.texH = app.keepH;
			p.center = app.screenPos + Vec3{0, w * lolvr::kSplitViewLift, 0};
			p.right = rotate(rot, {1, 0, 0});
			p.up = {0, 1, 0};
			p.halfH = h * 0.5f;
			p.halfW = h * 176.0f / (120.0f * 1.2f) * 0.5f;
			p.u0 = 112.0f / 320.0f; p.v0 = 0.0f; p.u1 = 288.0f / 320.0f; p.v1 = 120.0f / 200.0f;
			// (1.17) Son cadre doré reste autour (1.19 : en réalité mixte aussi)
			s.keepFrame = !lolvr::isCrtEnv(app.environment);
			s.keepPos = p.center;
			s.keepRot = rot;
			s.keepW = 2.0f * p.halfW;
			s.keepAspect = p.halfH / p.halfW;
			p.border = s.keepFrame ? 0.0f : 0.012f;
			p.layer = -1;
		}
	}
	giftPanel(app, now, s.panels[lolvr::SceneState::kMaxPanels - 3]);
	for (int h = 0; h < 2; h++) { // (1.27)
		s.controllers[h] = app.controls[h];
		s.controllers[h].visible = app.controlsShown && app.controllerReady[h];
		s.controllers[h].dressed = app.controllerKnown[h];
	}
	// Mode cinéma : l'écran plat (calque quad) laisse la place à l'écran courbe.
	s.screenVisible = app.screenShown && app.cinema <= 0.0f;
	s.cinema = app.cinema * app.cinema * (3.0f - 2.0f * app.cinema);
	s.cinemaScreenAlpha = app.cinemaScreen * app.cinemaScreen * (3.0f - 2.0f * app.cinemaScreen);
	if (app.cinema > 0.0f) {
		// (pendant la scène, la place et la taille suivent ; après, elles restent figées)
		if (app.cinemaLive || app.cineShowHalfH <= 0.0f) {
			app.cineShowPos = viewCenter(app);
			app.cineShowRot = screenRot(app);
			app.cineShowHalfA = atanf(app.dispW * 0.5f / cinemaRadius(app));
			app.cineShowHalfH = app.dispH * 0.5f;
			app.cineShowRect[0] = app.cropX / 320.0f;
			app.cineShowRect[1] = app.cropY / 200.0f;
			app.cineShowRect[2] = (app.cropX + app.cropW) / 320.0f;
			app.cineShowRect[3] = (app.cropY + app.cropH) / 200.0f;
			app.cineShowBandFrac = app.bandH > 0.0f ? app.bandH / (app.cropH + app.bandH) : 0.0f;
			app.cineShowBand[0] = app.bandRect[0] / 320.0f;
			app.cineShowBand[1] = app.bandRect[1] / 200.0f;
			app.cineShowBand[2] = (app.bandRect[0] + app.bandRect[2]) / 320.0f;
			app.cineShowBand[3] = (app.bandRect[1] + app.bandRect[3]) / 200.0f;
		}
		s.cinemaBandFrac = app.cineShowBandFrac;
		for (int k = 0; k < 4; k++)
			s.cinemaBandRect[k] = app.cineShowBand[k];
		s.cinemaPos = app.cineShowPos;
		s.cinemaRot = app.cineShowRot;
		s.cinemaRadius = cinemaRadius(app);
		s.cinemaHalfAngle = app.cineShowHalfA;
		s.cinemaHalfH = app.cineShowHalfH;
		for (int k = 0; k < 4; k++)
			s.cinemaRect[k] = app.cineShowRect[k];
		s.cinemaTexture = app.cinemaTexFresh ? app.cinemaTex : 0; // (0 : l'image du jeu, à jour)
		// (0.90 : et jamais le donjon du jeu sur cet écran, en mode immersif — le donjon est en 3D autour — :
		// la sortie de l'auberge par EXIT, le noir jusqu'à ce que la forêt en 3D paraisse ; un dixième de
		// seconde de plus, au cas où l'image du jeu et ce qu'en dit le moteur ne tomberaient pas ensemble)
		const bool dunFrame = app.dungeonMode && (app.frameIsDungeon || now - app.dungeonFrameAt < 0.1) && !app.forceCinema && !app.atlasLive &&
		                      !(app.mapClassic && app.automapOpen) && !app.noteShown;
		// (0.92 : en mode immersif, plus le noir d'après un fondu — l'écran garde la dernière image, voir
		// fadeHold — : seulement le donjon du jeu, jamais montré)
		s.cinemaBlack = dunFrame && app.dungeonMode && !app.previewOn && !app.fadeHold;
		if (app.previewOn && app.previewTex && app.previewTexPic == app.previewPic)
			s.cinemaTexture = app.previewTex; // (l'image du lieu, avant celle du jeu)
		s.cinemaPrevTexture = 0;
		s.cinemaPrevMix = 0.0f;
		// (de l'image connue d'un lieu à celle du jeu, la marina : un court fondu, sans saut)
		if (app.previewTex && now - app.previewEndAt < 0.3) {
			s.cinemaPrevTexture = app.previewTex;
			const float t = clampf((float)((now - app.previewEndAt) / 0.3), 0.0f, 1.0f);
			s.cinemaPrevMix = 1.0f - t * t * (3.0f - 2.0f * t);
		}
		if (app.guardTex && now - app.guardFadeAt < 0.6) {
			s.cinemaPrevTexture = app.guardTex;
			const float t = clampf((float)((now - app.guardFadeAt) / 0.6), 0.0f, 1.0f);
			s.cinemaPrevMix = 1.0f - t * t * (3.0f - 2.0f * t);
		}
		Vec3 mean{0, 0, 0};
		for (int k = 0; k < 4; k++) {
			s.cinemaEdge[k] = app.cinemaEdge[k];
			mean = mean + app.cinemaEdge[k] * 0.25f;
		}
		// Le fond : un noir teinté des couleurs de la scène, à peine.
		s.cinemaVoid = mean * (0.035f * s.cinemaScreenAlpha);
	}
	// (1.16) Le donjon deviné autour de la scène, très sombre : l'attention reste sur elle.
	// (1.16.1) Il est là dès la première image de la scène, sans fondu, et dans tous les formats (les scènes en 16:9,
	// l'auberge, prennent la main sur les commandes du jeu : elles en étaient exclues). La sortie d'une scène, les
	// changements de région et les lectures restent au noir.
	const bool around = app.cinemaLive && app.cinema > 0.0f && app.cinemaScreen > 0.0f && app.dungeonMode && app.dungeonVisible && app.gameStarted &&
	                    app.shownLevel == app.level.level && app.levelFadeIn >= 1.0f && !app.exitHold && !app.exitStep && !app.forceCinema &&
	                    !app.noteShown && !app.automapOpen && !app.atlasLive && !app.sleeping && app.placeLeavingStep == 0;
	s.cinemaAround = around ? kCinemaAround : 0.0f;
	if (around)
		s.dungeonLight = app.aroundLight;
	s.screenFrameless = screenFrameless(app);
	s.screenCurved = screenCurveRadius(app) > 0.0f;
	for (int h = 0; h < 2; h++) {
		lolvr::HandState &hand = s.hands[h];
		bool pointing = h == app.activeHand;
		hand.visible = focused && app.aimValid[h];
		hand.pos = toVec3(app.aimPose[h].position);
		hand.rot = toQuat(app.aimPose[h].orientation);
		// L'index qui vise ne se replie qu'un peu au clic, pour que le pointeur ne bouge pas.
		hand.trigger = pointing ? app.triggerValue[h] * 0.3f : app.triggerValue[h];
		hand.grip = app.squeezeValue[h];
		hand.pointing = pointing;
	}
	s.orbHand = focused ? app.gestureOut.orbHand : -1;
	s.orbLevel = app.gestureOut.orbLevel;
	s.orbAge = app.gestureOut.orbAge;
	s.bladeShoots = app.gestureOut.weapon == 2;
	s.bladeHand = focused && app.gestureOut.weapon ? (app.leftHanded ? kLeft : kRight) : -1;
	s.hitValid = focused && app.hitValid;
	s.hit = app.hitPoint;
	s.clickPulse = app.clickPulse;
	s.screenGlow = app.screenGlow;
	s.gameTexture = app.srcTexW > 0 ? app.srcTex : 0;
	s.gameWidth = app.srcTexW > 0 ? app.srcTexW : 320;
	s.gameHeight = app.srcTexH > 0 ? app.srcTexH : 200;
}

void renderFrame(App &app, float dt, int savedEnvironment) {
	XrFrameWaitInfo waitInfo{XR_TYPE_FRAME_WAIT_INFO};
	XrFrameState frameState{XR_TYPE_FRAME_STATE};
	if (XR_FAILED(xrWaitFrame(app.session, &waitInfo, &frameState)))
		return;
	XrFrameBeginInfo beginInfo{XR_TYPE_FRAME_BEGIN_INFO};
	if (XR_FAILED(xrBeginFrame(app.session, &beginInfo)))
		return;

	XrCompositionLayerQuad quadLayer{XR_TYPE_COMPOSITION_LAYER_QUAD};
	XrCompositionLayerQuad sharpLayers[SceneState::kSharp];
	XrCompositionLayerCylinderKHR cylinderLayer{XR_TYPE_COMPOSITION_LAYER_CYLINDER_KHR};
	XrCompositionLayerProjection projLayer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
	XrCompositionLayerProjectionView projViews[2] = {{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}, {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};
	std::vector<const XrCompositionLayerBaseHeader *> layers;

	if (frameState.shouldRender && !(app.gameQuitting && (app.exitRequested || nowSeconds() - app.quitAt > kQuitFade + 0.05))) {
		const XrTime time = frameState.predictedDisplayTime;
		const double now = nowSeconds();
		const bool focused = app.sessionState == XR_SESSION_STATE_FOCUSED;
		const bool visible = focused || app.sessionState == XR_SESSION_STATE_VISIBLE;

		updateHead(app, time);
		// Au premier affichage : on retrouve le décor choisi la dernière fois et on place l'écran.
		if (!app.environmentRestored && app.headValid) {
			app.environmentRestored = true;
			app.classicEnv = savedEnvironment;
			setEnvironment(app, app.dungeonMode ? lolvr::kEnvLibrary : savedEnvironment, time);
			// (1.21) Premier lancement : l'introduction d'abord ; au menu du titre, une note montre l'engrenage du bras,
			// qui ouvre le choix du mode (voir modePending). Avant, la fenêtre s'ouvrait avant l'introduction.
		}
		if (app.environmentReset && app.headValid) {
			app.environmentReset = false;
			setEnvironment(app, app.classicEnv, time);
		}
		if (app.headValid && !app.screenPlaced) {
			updateFloor(app, time);
			placeScreen(app, true);
		}

		updateGameEvents(app, now);
		updateLayout(app, now);
		if (app.scene.ready() && now - app.imagesCheckedAt > 4.0) {
			// Images du joueur (facultatives) : on regarde de temps en temps si elles sont arrivées.
			app.imagesCheckedAt = now;
			scanDecorImages(app);
		}
		if (focused) {
			updateInput(app, time, dt, now);
		} else {
			// (le clic du menu ouvert au retrait du casque passe aussi sans le regard du joueur)
			if (now < app.synthClickUntil) {
				CoreHost::get().setPointer(app.synthU, app.synthV);
				CoreHost::get().setMouseButtons(app.synthClickUntil - now > 0.06, false);
			} else {
				CoreHost::get().setMouseButtons(false, false);
			}
			lolvr::UiFrameOutput ui;
			updateUi(app, time, dt, now, false, false, XrVector2f{0, 0}, ui);
			releaseTypedKeys(app, now, true);
		}
		app.clickPulse *= expf(-dt * 7.0f);
		// (1.8.1 : au plus une fois par seconde — une fenêtre qu'on déplace les change à chaque image — ; le
		// reste à la fermeture, ou dès que le casque ne montre plus l'application : main_xr.cpp)
		if (app.settingsDirty && now - app.settingsSavedAt > 1.0) {
			app.settingsSavedAt = now;
			saveSettings(app);
		}

		uploadFrame(app);
		uploadPreview(app);
		updateDungeon(app, dt);
		const bool placedBefore = cinemaPlaced(app);
		updateScreenShown(app, now);
		if (cinemaPlaced(app) != placedBefore)
			updateLayout(app, now); // (1.22 : la scène à sa place et à sa taille dès sa première image)
		updateControllerModels(app);
		fillSceneState(app, now, focused);
		app.scene.prepare(app.ss);

		// Son : l'auditeur est la tête du joueur ; le son du jeu vient de l'écran.
		Ambience &ambience = Ambience::get();
		if (app.headValid)
			ambience.setListener(app.headPos, app.headRot);
		if (app.headValid)
			lolvr::Spatial::get().setListener(app.headPos, app.headRot);
		updateSpatialGate(app);
		ambience.setScreen(viewCenter(app), screenRot(app), app.dispW);
		ambience.setRoom(app.roomPos, app.anchorYaw);
		ambience.setFire(app.fireOn && !app.dungeonVisible);
		ambience.setMood(visible && lolvr::isLibraryEnv(app.environment) && app.scene.ready() && !app.dungeonVisible, app.shownTheme);

		// Calques, du fond vers l'avant : vraie pièce (réalité mixte), image du jeu, décor.
		if (app.passthroughActive)
			if (const XrCompositionLayerBaseHeader *pt = metaPassthroughLayer(app))
				layers.push_back(pt);
		if (app.screenPlaced && app.screenShown && app.cinema <= 0.0f && Scene::usesQuadLayer(app.environment) && renderQuad(app)) {
			quadLayer.space = app.localSpace;
			quadLayer.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
			quadLayer.subImage.swapchain = app.quadSwapchain.handle;
			quadLayer.subImage.imageRect.offset = {0, 0};
			quadLayer.subImage.imageRect.extent = {app.quadRectW, app.quadRectH};
			quadLayer.pose.orientation = toXr(screenRot(app));
			quadLayer.pose.position = toXr(viewCenter(app));
			quadLayer.size = {app.dispW * app.quadScaleX, app.dispH * app.quadScaleY};
			const float curveR = screenCurveRadius(app);
			if (app.devMoment.viewWanted && app.devMoment.bothEyes)
				app.devMoment.screen = {viewCenter(app), screenRot(app), app.dispW, app.dispH, curveR};
			if (curveR > 0.0f) {
				// (1.18) Le grand écran courbé : le même arc que son cadre et que le pointeur (voir kScreenCurve)
				const float arc = 2.0f * atanf(app.dispW * 0.5f / curveR) * app.quadScaleX;
				cylinderLayer.space = quadLayer.space;
				cylinderLayer.eyeVisibility = quadLayer.eyeVisibility;
				cylinderLayer.subImage = quadLayer.subImage;
				cylinderLayer.pose.orientation = quadLayer.pose.orientation;
				cylinderLayer.pose.position = toXr(viewCenter(app) + rotate(screenRot(app), Vec3{0, 0, curveR}));
				cylinderLayer.radius = curveR;
				cylinderLayer.centralAngle = arc;
				cylinderLayer.aspectRatio = arc * curveR / (app.dispH * app.quadScaleY);
				layers.push_back((const XrCompositionLayerBaseHeader *)&cylinderLayer);
			} else {
				layers.push_back((const XrCompositionLayerBaseHeader *)&quadLayer);
			}
		}

		for (int k = 0; k < SceneState::kSharp; k++) {
			// (le geste « bug » : le temps d'une image, les menus dans la vue des yeux, sinon sa photo n'y montre qu'un trou noir)
			const bool photo = app.devMoment.viewWanted && app.devMoment.bothEyes;
			app.ss.sharpReady[k] = !photo && app.screenPlaced && renderSharpLayer(app, k, sharpLayers[k]);
			if (app.ss.sharpReady[k])
				layers.push_back((const XrCompositionLayerBaseHeader *)&sharpLayers[k]);
		}

		XrViewLocateInfo locateInfo{XR_TYPE_VIEW_LOCATE_INFO};
		locateInfo.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
		locateInfo.displayTime = time;
		locateInfo.space = app.localSpace;
		XrViewState viewState{XR_TYPE_VIEW_STATE};
		XrView views[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};
		uint32_t viewCount = 0;
		bool viewsOk = XR_SUCCEEDED(xrLocateViews(app.session, &locateInfo, &viewState, 2, &viewCount, views)) && viewCount == 2 &&
		               (viewState.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT) &&
		               (viewState.viewStateFlags & XR_VIEW_STATE_POSITION_VALID_BIT);
		if (viewsOk && app.screenPlaced) {
			bool ok = true;
			for (int eye = 0; eye < 2 && ok; eye++) {
				Swapchain &sc = app.eyeSwapchains[eye];
				uint32_t index = 0;
				if (!acquireImage(sc, index)) {
					ok = false;
					break;
				}
				bindEyeTarget(app, eye, sc.images[index].image);
				glViewport(0, 0, sc.width, sc.height);
				const XrFovf &fov = views[eye].fov;
				Mat4 proj = lolvr::projectionFromTangents(tanf(fov.angleLeft), tanf(fov.angleRight), tanf(fov.angleDown), tanf(fov.angleUp), 0.05f, 60.0f);
				Mat4 view = lolvr::viewFromPose(toVec3(views[eye].pose.position), toQuat(views[eye].pose.orientation));
				app.scene.render(view, proj, app.ss);
				if (app.devMoment.viewWanted && (eye == 0 || app.devMoment.bothEyes)) {
					// Mode développeur : la vue de l'œil gauche pour le rapport (une seule fois) ; les deux yeux pour le geste « bug ».
					std::vector<uint8_t> &into = eye == 0 ? app.devMoment.view : app.devMoment.viewRight;
					app.devMoment.viewW = sc.width;
					app.devMoment.viewH = sc.height;
					into.assign((size_t)sc.width * sc.height * 4, 0);
					glPixelStorei(GL_PACK_ALIGNMENT, 1);
					glReadPixels(0, 0, sc.width, sc.height, GL_RGBA, GL_UNSIGNED_BYTE, into.data());
					app.devMoment.eyes[eye] = {toVec3(views[eye].pose.position), toQuat(views[eye].pose.orientation), tanf(fov.angleLeft), tanf(fov.angleRight), tanf(fov.angleDown), tanf(fov.angleUp)};
					if (eye == 1 || !app.devMoment.bothEyes)
						app.devMoment.viewWanted = false;
				}
				const GLenum discard[] = {GL_DEPTH_ATTACHMENT};
				glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, discard);
				glBindFramebuffer(GL_FRAMEBUFFER, 0);
				releaseImage(sc);
				projViews[eye].pose = views[eye].pose;
				projViews[eye].fov = views[eye].fov;
				projViews[eye].subImage.swapchain = sc.handle;
				projViews[eye].subImage.imageRect.offset = {0, 0};
				projViews[eye].subImage.imageRect.extent = {sc.width, sc.height};
			}
			if (ok) {
				// Le décor est en alpha prémultiplié : là où il est transparent (l'ouverture du
				// cadre, ou tout ce qui entoure l'écran en réalité mixte), on voit les calques du dessous.
				projLayer.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
				projLayer.space = app.localSpace;
				projLayer.viewCount = 2;
				projLayer.views = projViews;
				layers.push_back((const XrCompositionLayerBaseHeader *)&projLayer);
			}
		}
	}

	XrFrameEndInfo endInfo{XR_TYPE_FRAME_END_INFO};
	endInfo.displayTime = frameState.predictedDisplayTime;
	endInfo.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
	endInfo.layerCount = (uint32_t)layers.size();
	endInfo.layers = layers.empty() ? nullptr : layers.data();
	xrEndFrame(app.session, &endInfo);
}

} // namespace lolvrapp

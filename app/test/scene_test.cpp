// Banc d'essai du décor : rend la scène hors écran (EGL sans surface, Mesa) et écrit des images PPM.
// Usage : scene_test <dossier de sortie> [prise de vue…]
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "../src/test_cards.h"
#include "../src/proctex.h"
#include "../src/room.h"
#include "../src/scene.h"
#include "../src/model3d.h"
#include "../src/ui.h"
#include "../src/core_host.h"
#include "../src/tips.h"
#include "../src/gestures.h"
#include "../src/bag_stick.h"
#include "../src/item_use.h"
#include "../src/spell_stick.h"
#include "../src/dungeon_data.h"
#include "../src/frame_checks.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../src/third_party/stb_image.h"

using namespace lolvr;

#ifndef GL_SRGB8_ALPHA8
#define GL_SRGB8_ALPHA8 0x8C43
#endif

static const int W = 1600, H = 1400;

static GLuint makeProgram(const char *vs, const char *fs) {
	GLuint p = glCreateProgram();
	for (int i = 0; i < 2; i++) {
		GLuint s = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
		const char *src = i ? fs : vs;
		glShaderSource(s, 1, &src, nullptr);
		glCompileShader(s);
		GLint ok;
		glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
		if (!ok) {
			char log[1024];
			glGetShaderInfoLog(s, 1023, nullptr, log);
			fprintf(stderr, "shader: %s\n", log);
		}
		glAttachShader(p, s);
	}
	glLinkProgram(p);
	return p;
}

// Fausse image de jeu (aucune donnée du vrai jeu ici) : un schéma qui reprend la disposition de
// l'écran — vue du donjon, colonnes de gauche et de droite, messages, portraits, inventaire.
static GLuint makeFakeGame() {
	std::vector<uint8_t> px(320 * 200 * 4);
	auto in = [](int x, int y, int x0, int y0, int w, int h) { return x >= x0 && x < x0 + w && y >= y0 && y < y0 + h; };
	for (int y = 0; y < 200; y++)
		for (int x = 0; x < 320; x++) {
			uint8_t *p = &px[(y * 320 + x) * 4];
			float r = 0.16f, g = 0.13f, b = 0.10f; // pierre du pourtour
			if ((x / 8 + y / 8) % 2 == 0) { r *= 0.9f; g *= 0.9f; b *= 0.9f; }
			if (in(x, y, 112, 0, 176, 120)) {
				// Vue du donjon : un couloir
				float cx = (x - 200) / 88.0f, cy = (y - 60) / 60.0f;
				float d = fmaxf(fabsf(cx), fabsf(cy));
				float shade = 0.15f + 0.6f * d;
				r = 0.45f * shade; g = 0.40f * shade; b = 0.33f * shade;
				if (d < 0.25f) { r = 0.05f; g = 0.04f; b = 0.06f; }
				if (((int)(d * 8)) % 2 == 0) { r *= 0.85f; g *= 0.85f; b *= 0.85f; }
			} else if (in(x, y, 12, 0, 87, 100)) {
				// Parchemin des sorts
				r = 0.70f; g = 0.60f; b = 0.40f;
				if (y > 14 && (y - 14) % 12 < 2 && x > 20 && x < 20 + 40 + (y * 7) % 30) { r = 0.25f; g = 0.15f; b = 0.10f; }
			} else if (in(x, y, 12, 132, 63, 36)) {
				// Flèches de déplacement (3 x 2)
				int bx = (x - 12) % 21, by = (y - 132) % 18;
				r = 0.42f; g = 0.36f; b = 0.28f;
				if (bx > 6 && bx < 14 && by > 5 && by < 12) { r = 0.9f; g = 0.8f; b = 0.5f; }
				if (bx == 0 || by == 0) { r = 0.1f; g = 0.08f; b = 0.06f; }
			} else if (in(x, y, 12, 180, 40, 16)) {
				r = (x - 12) / 21 == 0 ? 0.3f : 0.55f; g = 0.35f; b = 0.5f; // options, repos
			} else if (in(x, y, 288, 0, 32, 32)) {
				// Boussole
				float dx = x - 304.0f, dy = y - 16.0f, rr = sqrtf(dx * dx + dy * dy);
				r = 0.2f; g = 0.2f; b = 0.25f;
				if (rr < 14) { r = 0.75f; g = 0.65f; b = 0.35f; }
				if (rr < 12 && fabsf(dx) < 1.5f && dy < 0) { r = 0.8f; g = 0.1f; b = 0.1f; }
			} else if (in(x, y, 290, 34, 28, 20)) {
				r = 0.45f; g = 0.25f; b = 0.12f; // atlas
			} else if (in(x, y, 292, 58, 24, 30)) {
				r = 0.85f; g = 0.7f; b = 0.25f; // lampe
			} else if (in(x, y, 83, 122, 235, 18)) {
				// Ligne de messages
				r = 0.06f; g = 0.05f; b = 0.07f;
				if (y > 127 && y < 134 && x > 90 && x < 250 && (x / 5) % 4 != 3) { r = 0.8f; g = 0.75f; b = 0.6f; }
			} else if (in(x, y, 84, 143, 232, 34)) {
				// Trois portraits avec leurs barres
				int slot = (x - 87) / 76, lx = (x - 87) % 76;
				if (x >= 87 && slot < 3 && lx < 66) {
					r = 0.22f + 0.06f * slot; g = 0.14f; b = 0.12f;
					if (lx > 1 && lx < 32) { r = 0.78f; g = 0.58f; b = 0.45f; }
					if (lx >= 33 && lx < 38) { r = 0.2f; g = 0.3f; b = 0.9f; }
					if (lx >= 39 && lx < 44) { r = 0.1f; g = 0.7f; b = 0.2f; }
					if (lx >= 46 && lx < 64 && y > 146 && y < 160) { r = 0.6f; g = 0.6f; b = 0.65f; }
					if (lx >= 46 && lx < 64 && y > 162 && y < 175) { r = 0.5f; g = 0.3f; b = 0.7f; }
				}
			} else if (in(x, y, 86, 179, 232, 20)) {
				// Inventaire : neuf cases et deux flèches
				int lx = (x - 106) % 21;
				r = 0.13f; g = 0.11f; b = 0.10f;
				if (x >= 106 && x < 295 && lx > 0 && lx < 20 && y > 180 && y < 198) { r = 0.30f; g = 0.26f; b = 0.20f; }
				if (x >= 106 && x < 295 && lx > 5 && lx < 15 && y > 184 && y < 194 && ((x - 106) / 21) % 3 != 2) { r = 0.75f; g = 0.6f; b = 0.25f; }
				if (x < 104 || x > 297) { r = 0.6f; g = 0.5f; b = 0.3f; }
			}
			p[0] = (uint8_t)(r * 255); p[1] = (uint8_t)(g * 255); p[2] = (uint8_t)(b * 255); p[3] = 255;
		}
	GLuint t;
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_2D, t);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, 320, 200, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	return t;
}

// Charge une image du dossier donné par la variable LOLVR_DECOR (facultatif).
static void loadDecor(Scene &scene, int slot, const char *name) {
	const char *dir = getenv("LOLVR_DECOR");
	if (!dir)
		return;
	std::string path = std::string(dir) + "/" + name + ".png";
	int w = 0, h = 0, comp = 0;
	unsigned char *px = stbi_load(path.c_str(), &w, &h, &comp, 4);
	if (!px) {
		fprintf(stderr, "image absente : %s\n", path.c_str());
		return;
	}
	scene.setImage(slot, px, w, h);
	stbi_image_free(px);
}

struct Shot {
	const char *name;
	int env, theme;
	Vec3 eye;
	float yawDeg, pitchDeg;
	float tanHalf; // demi-champ horizontal
	bool hands;
	float trigger, grip;
	int mode = 0; // 0 image entière, 1 interface détachée, 2 détachée + clavier ouvert
};

// (1.27) Le modèle d'une manette : un petit fichier fabriqué ici (deux pièces, l'une tournée et réduite), puis abîmé de
// toutes les façons ; et les deux sortes d'images KTX2 que le casque peut donner (16 x 16 : rouge en haut, bleu en bas).
static const uint8_t kTestUastc[] = {171,75,84,88,32,50,48,187,13,10,26,10,0,0,0,0,1,0,0,0,16,0,0,0,16,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1,0,0,0,2,0,0,0,104,0,0,0,44,0,0,0,148,0,0,0,36,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,184,0,0,0,0,0,0,0,37,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,44,0,0,0,0,0,0,0,2,0,40,0,166,1,2,0,3,3,0,0,16,0,0,0,0,0,0,0,0,0,127,0,0,0,0,0,0,0,0,0,255,255,255,255,31,0,0,0,75,84,88,119,114,105,116,101,114,0,66,97,115,105,115,32,85,110,105,118,101,114,115,97,108,32,50,46,49,48,0,0,40,181,47,253,96,0,0,221,0,0,128,23,25,197,227,127,208,199,0,215,131,71,250,191,6,196,2,3,0,21,164,220,102,166,240,2,46};
static const uint8_t kTestEtc1s[] = {171,75,84,88,32,50,48,187,13,10,26,10,0,0,0,0,1,0,0,0,16,0,0,0,16,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1,0,0,0,1,0,0,0,104,0,0,0,44,0,0,0,148,0,0,0,36,0,0,0,184,0,0,0,0,0,0,0,142,0,0,0,0,0,0,0,70,1,0,0,0,0,0,0,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,44,0,0,0,0,0,0,0,2,0,40,0,163,1,2,0,3,3,0,0,8,0,0,0,0,0,0,0,0,0,63,0,0,0,0,0,0,0,0,0,255,255,255,255,31,0,0,0,75,84,88,119,114,105,116,101,114,0,66,97,115,105,115,32,85,110,105,118,101,114,115,97,108,32,50,46,49,48,0,0,2,0,2,0,46,0,0,0,9,0,0,0,47,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,5,0,0,0,0,0,0,0,0,0,0,0,29,192,148,0,0,0,0,0,0,50,66,149,1,204,0,0,0,0,0,0,65,62,15,41,0,51,0,0,0,0,0,0,72,67,0,166,0,8,0,0,0,0,144,44,172,2,172,170,170,170,250,255,255,255,7,20,192,68,0,0,0,0,0,0,226,129,0,48,1,32,0,0,0,0,128,56,4,188,13,24,0,0,24,146,150,24,140,78,112,138,2,96,6,0,0,0,0,0,0,25,64,0,93,197,34,62,12};

static std::vector<uint8_t> testGlb(const std::string &json, const std::vector<uint8_t> &bin) {
	std::vector<uint8_t> g;
	auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) g.push_back((uint8_t)(v >> (8 * i))); };
	std::string j = json;
	while (j.size() % 4)
		j += ' ';
	std::vector<uint8_t> b = bin;
	while (b.size() % 4)
		b.push_back(0);
	g.insert(g.end(), {'g', 'l', 'T', 'F'});
	u32(2);
	u32((uint32_t)(28 + j.size() + b.size()));
	u32((uint32_t)j.size());
	u32(0x4E4F534Au);
	g.insert(g.end(), j.begin(), j.end());
	u32((uint32_t)b.size());
	u32(0x004E4942u);
	g.insert(g.end(), b.begin(), b.end());
	return g;
}

template <class Check>
static void modelTests(Check check) {
	const float tri[9] = {0, 0, 0, 100, 0, 0, 0, 100, 0};
	const uint16_t idx[3] = {0, 1, 2};
	std::vector<uint8_t> bin(sizeof(tri) + sizeof(idx) + 2);
	memcpy(bin.data(), tri, sizeof(tri));
	memcpy(bin.data() + sizeof(tri), idx, sizeof(idx));
	bin.insert(bin.end(), kTestUastc, kTestUastc + sizeof(kTestUastc));
	const std::string json = "{\"asset\":{\"version\":\"2.0\"},\"extensionsRequired\":[\"KHR_texture_basisu\"],\"scene\":0,\"scenes\":[{\"nodes\":[0]}],"
		"\"nodes\":[{\"name\":\"racine\",\"translation\":[0,0,1],\"children\":[1]},{\"name\":\"bouton\",\"mesh\":0,\"scale\":[0.01,0.01,0.01],\"rotation\":[0,0,0.70710678,0.70710678]}],"
		"\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]}],"
		"\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}],"
		"\"textures\":[{\"extensions\":{\"KHR_texture_basisu\":{\"source\":0}}}],\"images\":[{\"mimeType\":\"image/ktx2\",\"bufferView\":2}],"
		"\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}],"
		"\"bufferViews\":[{\"buffer\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6},{\"buffer\":0,\"byteOffset\":44,\"byteLength\":" + std::to_string(sizeof(kTestUastc)) + "}]}";
	const std::vector<uint8_t> glb = testGlb(json, bin);
	Model3D m;
	std::string why;
	const bool ok = loadModel(glb.data(), glb.size(), m, why);
	check(ok && m.parts.size() == 1 && m.index.size() == 3 && m.parts[0].image == 0, "manette 3D : un modèle lu, sa forme et son image");
	check(ok && fabsf(m.verts[1].pos[1] - 1.0f) < 0.001f && fabsf(m.verts[1].pos[2] - 1.0f) < 0.001f && fabsf(m.verts[2].pos[0] + 1.0f) < 0.001f, "manette 3D : chaque pièce à sa place, tournée et à l'échelle");
	check(m.notes.find("bouton") != std::string::npos, "manette 3D : les noms des pièces, pour les rapports");
	auto colors = [](const Model3D::Image &im) {
		if (im.w != 16 || im.h != 16 || im.rgba.size() != 1024)
			return false;
		const uint8_t *a = &im.rgba[(2 * 16 + 8) * 4], *b = &im.rgba[(13 * 16 + 8) * 4];
		return a[0] > 150 && a[2] < 90 && b[2] > 150 && b[0] < 90 && a[3] == 255;
	};
	check(ok && decodeModelImage(m.images[0], 1024, why) && colors(m.images[0]), "manette 3D : une image du casque décodée (UASTC), à l'endroit");
	Model3D::Image e;
	e.file.assign(kTestEtc1s, kTestEtc1s + sizeof(kTestEtc1s));
	check(decodeModelImage(e, 1024, why) && colors(e), "manette 3D : … et l'autre sorte (ETC1S)");
	int read = 0;
	for (size_t n = 0; n < glb.size(); n++)
		read += loadModel(glb.data(), n, m, why) ? 1 : 0;
	unsigned seed = 5;
	for (int k = 0; k < 20000; k++) {
		std::vector<uint8_t> bad = glb;
		for (int c = 0; c < 3; c++) {
			seed = seed * 1103515245u + 12345u;
			bad[(seed >> 8) % bad.size()] = (uint8_t)(seed >> 24);
		}
		if (loadModel(bad.data(), bad.size(), m, why))
			for (uint32_t i : m.index)
				read += i >= m.verts.size() ? 1000 : 0;
	}
	{ // (1.28) les pièces, repérées par leur place : une boîte par pièce, toutes dans un seul morceau de fichier, sans nom
		auto boxes = [](int hand, int without) {
			static const float b[6][6] = {{-0.030f, -0.030f, -0.050f, 0.038f, 0.022f, 0.074f}, {-0.005f, -0.039f, -0.042f, 0.024f, -0.018f, -0.010f}, {0.001f, -0.011f, 0.004f, 0.012f, 0.013f, 0.025f},
			                              {-0.018f, -0.011f, -0.041f, 0.0f, 0.007f, -0.023f}, {-0.003f, 0.004f, -0.023f, 0.007f, 0.013f, -0.013f}, {0.008f, -0.004f, -0.033f, 0.018f, 0.005f, -0.023f}};
			Model3D q;
			q.parts.emplace_back();
			for (int k = 0; k < 6; k++) {
				if (k == without)
					continue;
				const uint32_t at = (uint32_t)q.verts.size();
				for (int c = 0; c < 8; c++) {
					Model3D::Vert v = {};
					v.pos[0] = b[k][c & 1 ? 3 : 0] * (hand ? -1.0f : 1.0f);
					v.pos[1] = b[k][c & 2 ? 4 : 1];
					v.pos[2] = b[k][c & 4 ? 5 : 2];
					q.verts.push_back(v);
					q.lo = {fminf(q.lo.x, v.pos[0]), fminf(q.lo.y, v.pos[1]), fminf(q.lo.z, v.pos[2])};
					q.hi = {fmaxf(q.hi.x, v.pos[0]), fmaxf(q.hi.y, v.pos[1]), fmaxf(q.hi.z, v.pos[2])};
				}
				for (uint32_t c : {0u, 1u, 2u, 1u, 2u, 3u, 4u, 5u, 6u, 5u, 6u, 7u, 0u, 1u, 4u, 1u, 4u, 5u})
					q.index.push_back(at + c);
			}
			q.parts[0].count = (uint32_t)q.index.size();
			return q;
		};
		bool both = true;
		for (int h = 0; h < 2; h++) {
			Model3D q = boxes(h, -1);
			both = both && findControllerPieces(q, h) && q.verts[0].kind == 0.0f;
			for (int k = 1; k < 6; k++)
				both = both && q.verts[(size_t)k * 8].kind == (float)k;
		}
		check(both, "manette 3D : gâchette, grip, joystick et boutons repérés, à gauche et à droite");
		bool turned = true;
		for (int h = 0; h < 2; h++)
			for (int way = 0; way < 3; way++) { // (1.27.1 : à l'envers, tête en bas, couchée ; et décalée)
				Model3D q = boxes(h, -1);
				q.lo = {1, 1, 1};
				q.hi = {-1, -1, -1};
				for (Model3D::Vert &v : q.verts) {
					const Vec3 a = {v.pos[0], v.pos[1], v.pos[2]};
					const Vec3 b = (way == 0 ? Vec3{a.x, -a.y, -a.z} : way == 1 ? Vec3{-a.x, a.y, -a.z} : Vec3{a.x, -a.z, a.y}) + Vec3{0.01f, 0.02f, -0.03f};
					v.pos[0] = b.x; v.pos[1] = b.y; v.pos[2] = b.z;
					q.lo = {fminf(q.lo.x, b.x), fminf(q.lo.y, b.y), fminf(q.lo.z, b.z)};
					q.hi = {fmaxf(q.hi.x, b.x), fmaxf(q.hi.y, b.y), fmaxf(q.hi.z, b.z)};
				}
				const Model3D ref = boxes(h, -1);
				turned = turned && findControllerPieces(q, h);
				for (size_t i = 0; i < q.verts.size(); i++)
					turned = turned && fabsf(q.verts[i].pos[0] - ref.verts[i].pos[0]) < 0.006f && fabsf(q.verts[i].pos[2] - ref.verts[i].pos[2]) < 0.006f;
			}
		check(turned, "manette 3D : donnée à l'envers ou couchée, remise d'aplomb");
		bool boned = true;
		for (int h = 0; h < 2; h++) { // (1.28.2 : une seule forme articulée, tournée de 200 degrés ; ses os disent les pièces)
			Model3D q = boxes(h, -1);
			const Model3D ref = q;
			q.skinned = true;
			const float c = cosf(3.49f), sn = sinf(3.49f);
			for (size_t i = 0; i < q.verts.size(); i++) {
				Model3D::Vert &v = q.verts[i];
				const Vec3 a = {v.pos[0], v.pos[1], v.pos[2]};
				v.pos[0] = a.x + 0.007f; v.pos[1] = c * a.y - sn * a.z - 0.02f; v.pos[2] = sn * a.y + c * a.z - 0.03f;
				v.kind = (float)(i / 8);
			}
			boned = boned && findControllerPieces(q, h);
			for (size_t i = 0; i < q.verts.size(); i++)
				boned = boned && q.verts[i].kind == (float)(i / 8) && fabsf(q.verts[i].pos[0] - ref.verts[i].pos[0]) < 0.001f && fabsf(q.verts[i].pos[1] - ref.verts[i].pos[1]) < 0.001f && fabsf(q.verts[i].pos[2] - ref.verts[i].pos[2]) < 0.001f;
		}
		check(boned, "manette 3D : articulée et tournée, repérée par ses os et remise d'aplomb");
		Model3D q = boxes(0, kPieceTrigger), w = boxes(1, -1);
		check(!findControllerPieces(q, 0) && q.verts[8].kind == 0.0f, "manette 3D : une pièce manque, la manette garde son aspect");
		check(!findControllerPieces(w, 0), "manette 3D : une droite à la place d'une gauche, non reconnue");
	}
	check(read == 0, "manette 3D : un modèle coupé ou abîmé est refusé, sans planter");
}

int main(int argc, char **argv) {
	std::string out = argc > 1 ? argv[1] : ".";
	EGLDisplay dpy = eglGetPlatformDisplay(0x31DD, EGL_DEFAULT_DISPLAY, nullptr);
	if (!eglInitialize(dpy, nullptr, nullptr)) {
		fprintf(stderr, "eglInitialize\n");
		return 1;
	}
	EGLint ca[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE};
	EGLConfig cfg;
	EGLint n;
	eglChooseConfig(dpy, ca, &cfg, 1, &n);
	eglBindAPI(EGL_OPENGL_ES_API);
	EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
	EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, xa);
	eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx);

	GLuint fbo, color, depth;
	glGenFramebuffers(1, &fbo);
	glGenTextures(1, &color);
	glBindTexture(GL_TEXTURE_2D, color);
	glTexStorage2D(GL_TEXTURE_2D, 1, GL_SRGB8_ALPHA8, W, H);
	glGenRenderbuffers(1, &depth);
	glBindRenderbuffer(GL_RENDERBUFFER, depth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		fprintf(stderr, "fbo incomplet\n");
		return 1;
	}

	// Programme « dessous » : image du jeu (comme le calque quad) puis faux passthrough.
	GLuint under = makeProgram(
		"#version 300 es\nlayout(location=0) in vec3 aPos; uniform mat4 uMvp; uniform vec4 uRect; out vec2 vUv;\n"
		"void main(){ vUv = uRect.xy + uRect.zw * vec2(aPos.x + 0.5, 0.5 - aPos.y / 0.75); gl_Position = uMvp * vec4(aPos, 1.0); }",
		"#version 300 es\nprecision highp float; uniform sampler2D uTex; uniform float uMode; in vec2 vUv; out vec4 o;\n"
		"void main(){ if (uMode < 0.5) { o = vec4(texture(uTex, vUv).rgb, 1.0); } else {"
		" vec2 p = gl_FragCoord.xy / vec2(1600.0, 1400.0); vec3 wall = mix(vec3(0.55,0.52,0.47), vec3(0.78,0.76,0.72), p.y);"
		" vec3 fl = vec3(0.30,0.22,0.15) * (0.6 + p.y); o = vec4(pow(p.y < 0.33 ? fl : wall, vec3(2.2)), 1.0); } }");
	const float quad[] = {-0.5f, -0.375f, 0, 0.5f, -0.375f, 0, 0.5f, 0.375f, 0, -0.5f, -0.375f, 0, 0.5f, 0.375f, 0, -0.5f, 0.375f, 0};
	GLuint qvao, qvbo;
	glGenVertexArrays(1, &qvao);
	glGenBuffers(1, &qvbo);
	glBindVertexArray(qvao);
	glBindBuffer(GL_ARRAY_BUFFER, qvbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, nullptr);
	glBindVertexArray(0);

	GLuint game = makeFakeGame();
	Scene scene;
	scene.init(true);
	Ui ui;
	ui.initGl(true);
	// L'écriture du jeu, si l'on donne le dossier de ses fichiers (sinon la police de secours).
	if (const char *g = getenv("LOLVR_GAME_DIR"))
		printf("police du jeu : %s\n", ui.loadGameFont(g) ? "chargée" : "introuvable");
	ui.setOptions(false, true);

	SceneState st;
	st.screenPos = {0, 1.30f, -2.2f};
	st.screenWidth = 2.4f;
	st.roomPos = {0, 0, 0};
	st.gameTexture = game;
	st.screenGlow = {0.10f, 0.08f, 0.06f};
	st.time = 0.0;
	// Attente des textures
	for (int i = 0; i < 4000 && !scene.ready(); i++) {
		scene.prepare(st);
		usleep(5000);
	}
	loadDecor(scene, 0, "fenetre");
	loadDecor(scene, 1, "portrait");
	loadDecor(scene, 2, "tableau1");
	loadDecor(scene, 3, "tableau2");
	st.time = 3.0; // après le fondu d'apparition

	// Joueur assis à la table : yeux à 1,20 m.
	const Vec3 seat{0, 1.20f, 0};
	const Shot shots[] = {
		{"lib_front", kEnvLibrary, kThemeKeep, seat, 0, 0, 1.15f, true, 0.0f, 0.0f},
		{"lib_left", kEnvLibrary, kThemeKeep, seat, 75, 5, 1.15f, false, 0, 0},
		{"lib_right", kEnvLibrary, kThemeKeep, seat, -75, -5, 1.15f, false, 0, 0},
		{"lib_back", kEnvLibrary, kThemeKeep, seat, 180, 10, 1.15f, false, 0, 0},
		{"lib_up", kEnvLibrary, kThemeKeep, seat, 0, 55, 1.15f, false, 0, 0},
		{"lib_table", kEnvLibrary, kThemeKeep, seat, 0, -40, 1.15f, true, 0, 0},
		{"lib_wide", kEnvLibrary, kThemeKeep, {1.9f, 2.4f, 2.2f}, 40, -22, 1.0f, false, 0, 0},
		{"lib_stand", kEnvLibrary, kThemeKeep, {0, 1.70f, 0}, 0, 0, 1.15f, false, 0, 0},
		{"window_close", kEnvLibrary, kThemeKeep, {-0.6f, 1.6f, -0.3f}, 80, 12, 0.6f, false, 0, 0},
		{"portrait_close", kEnvLibrary, kThemeKeep, {0.4f, 1.5f, -0.6f}, -90, 18, 0.75f, false, 0, 0},
		{"relics", kEnvLibrary, kThemeKeep, {0, 1.4f, -1.2f}, 0, -8, 1.3f, false, 0, 0},
		{"forest_left", kEnvLibrary, kThemeForest, seat, 75, 5, 1.15f, false, 0, 0},
		{"pt_frame", kEnvPassthroughFrame, kThemeKeep, seat, 0, 0, 1.15f, true, 0.0f, 0.0f},
		{"pt_crt", kEnvPassthroughCrt, kThemeKeep, seat, 0, -8, 1.15f, true, 0.0f, 0.0f},
		{"lib_crt", kEnvLibraryCrt, kThemeKeep, seat, 0, -8, 1.15f, true, 0.0f, 0.0f},
		{"pt_crt_side", kEnvPassthroughCrt, kThemeKeep, {1.1f, 1.45f, -0.5f}, 38, -14, 0.8f, false, 0, 0},
		{"split_front", kEnvLibrary, kThemeKeep, seat, 0, 2, 1.25f, true, 0.0f, 0.0f, 1},
		{"split_wide", kEnvLibrary, kThemeKeep, {0, 1.20f, 0.9f}, 0, 2, 1.25f, false, 0.0f, 0.0f, 1},
		{"split_down", kEnvLibrary, kThemeKeep, seat, 0, -32, 1.0f, true, 0.0f, 0.0f, 1},
		{"split_left", kEnvLibrary, kThemeKeep, seat, 42, -10, 1.0f, false, 0, 0, 1},
		{"split_right", kEnvLibrary, kThemeKeep, seat, -42, -12, 1.0f, false, 0, 0, 1},
		{"split_pt", kEnvPassthroughFrame, kThemeKeep, seat, 0, -10, 1.25f, true, 0.0f, 0.0f, 1},
		{"corner", kEnvLibrary, kThemeKeep, seat, 0, 2, 1.25f, true, 0.0f, 0.0f, 3},
		{"help", kEnvLibrary, kThemeKeep, seat, 0, 2, 1.0f, false, 0.0f, 0.0f, 4},
		{"wrist", kEnvLibrary, kThemeKeep, seat, 10, -12, 0.6f, true, 0.0f, 0.0f, 5},
		{"gants", kEnvLibrary, kThemeKeep, {0.24f, 1.12f, -0.12f}, 0, -60, 0.30f, true, 0.2f, 0.3f},
		{"gants_dos", kEnvLibrary, kThemeKeep, {0.52f, 1.02f, -0.12f}, 50, -22, 0.22f, true, 0.2f, 0.3f},
		{"gants_cote", kEnvLibrary, kThemeKeep, {0.62f, 0.98f, -0.34f}, 90, -10, 0.25f, true, 0.6f, 0.8f},
		{"hint", kEnvLibrary, kThemeKeep, seat, 0, -10, 1.0f, false, 0.0f, 0.0f, 6},
		{"keyboard", kEnvLibrary, kThemeKeep, seat, 0, -26, 0.85f, true, 0.0f, 0.0f, 2},
		{"curseur", kEnvLibrary, kThemeKeep, seat, 0, 0, 0.6f, false, 0.0f, 0.0f, 7},
		{"block", kEnvLibrary, kThemeKeep, {0.0f, 1.10f, 0.2f}, 0, -6, 0.8f, false, 0.0f, 0.0f, 9},
		{"block_open", kEnvLibrary, kThemeKeep, {0.0f, 1.10f, 0.2f}, 0, -2, 0.8f, false, 0.0f, 0.0f, 10},
		{"split_windows", kEnvLibrary, kThemeKeep, {0.0f, 1.20f, 0.6f}, 0, -4, 1.1f, false, 0.0f, 0.0f, 8},
		{"cinema", kEnvLibrary, kThemeKeep, seat, 0, 0, 1.15f, true, 0.0f, 0.0f, 11},
		{"cinema_fondu", kEnvLibrary, kThemeKeep, seat, 0, 0, 1.15f, false, 0.0f, 0.0f, 12},
		{"cinema_pt", kEnvPassthroughFrame, kThemeKeep, seat, 20, 0, 1.15f, false, 0.0f, 0.0f, 11},
		{"cinema_bloc", kEnvLibrary, kThemeKeep, seat, 0, -10, 1.15f, false, 0.0f, 0.0f, 13},
		{"cinema_fenetres", kEnvLibrary, kThemeKeep, seat, 0, -10, 1.15f, false, 0.0f, 0.0f, 14},
		{"dev_rapport", kEnvLibrary, kThemeKeep, seat, 0, -5, 0.9f, false, 0.0f, 0.0f, 16},
		{"carte_poignet", kEnvLibrary, kThemeKeep, seat, 14, -10, 0.9f, true, 0.0f, 0.0f, 17},
		{"carte_poignet_grande", kEnvLibrary, kThemeKeep, seat, 14, -4, 0.9f, true, 0.0f, 0.0f, 18},
		{"poignets", kEnvLibrary, kThemeKeep, seat, 0, -38, 0.75f, true, 0.0f, 0.0f, 19},
		{"menu_poignet", kEnvLibrary, kThemeKeep, seat, 12, -8, 0.9f, true, 0.0f, 0.0f, 20},
		{"poignets_gaucher", kEnvLibrary, kThemeKeep, seat, 0, -38, 0.75f, true, 0.0f, 0.0f, 21},
		{"menu_ecran", kEnvLibrary, kThemeKeep, seat, 0, 2, 1.15f, true, 0.0f, 0.0f, 23}, // (1.13)
		{"menu_486", kEnvPassthroughCrt, kThemeKeep, seat, 0, -8, 0.6f, true, 0.0f, 0.0f, 23},
		{"choix", kEnvLibrary, kThemeKeep, seat, 0, 0, 1.0f, false, 0.0f, 0.0f, 24},
		{"parchemin", kEnvLibrary, kThemeKeep, seat, 0, -12, 0.9f, false, 0.0f, 0.0f, 22},
	};

	// --- Essai de l'interface sans casque : pointage, poignées, clavier, butées ---
	if (argc > 2 && !strcmp(argv[2], "uitest")) {
		int failures = 0;
		auto check = [&](bool ok, const char *what) {
			printf("%-62s %s\n", what, ok ? "ok" : "ÉCHEC");
			failures += ok ? 0 : 1;
		};
		modelTests(check);
		const float fullW = 2.4f;
		UiFrameInput in;
		in.anchorPos = seat;
		in.basePos = {0, 1.30f, -2.2f};
		in.fullW = fullW;
		in.screenPos = in.basePos + Vec3{0, fullW * kSplitViewLift, 0};
		in.dispH = fullW * kSplitViewHeight;
		in.dispW = in.dispH * 176.0f / 144.0f;
		in.cropX = 112; in.cropY = 0; in.cropW = 176; in.cropH = 120;
		in.split = true;
		in.characters = 2;
		in.portraitX[0] = 117;
		in.portraitX[1] = 217;
		in.roomClamp = true;
		in.aimValid = true;
		in.tip = {0.2f, 0.95f, -0.3f};
		ui.resetLayout(in);
		UiFrameOutput o;
		SceneState tmp;
		auto aimAt = [&](Vec3 target) { in.dir = normalize(target - in.tip); };
		// Centre et poignée d'un panneau, tels que la scène les reçoit
		auto panel = [&](int index) { ui.update(in, o, tmp); return tmp.panels[index]; };
		// 1. Le centre de l'écran donne le centre de la vue du donjon
		aimAt(in.screenPos);
		ui.update(in, o, tmp);
		check(o.pointerValid && fabsf(o.gu * 320 - 200) < 1.5f && fabsf(o.gv * 200 - 60) < 1.5f && o.buttonsToGame && !o.pointerLong, "écran : centre de la vue du donjon (200, 60)");
		// 1b. Mode cinéma : l'écran courbe autour du joueur. Un point de la courbe aux trois quarts de
		// la largeur (en angle) et au quart de la hauteur donne le pixel correspondant de la vue.
		{
			const float R = sqrtf((in.screenPos.x - in.anchorPos.x) * (in.screenPos.x - in.anchorPos.x) + (in.screenPos.z - in.anchorPos.z) * (in.screenPos.z - in.anchorPos.z));
			const float A = atanf(in.dispW * 0.5f / R);
			in.curveRadius = R;
			in.screenLocked = true;
			const Vec3 target = in.screenPos + rotate(in.screenRot, cinemaPoint(R, 0.5f * A, in.dispH * 0.25f));
			aimAt(target);
			ui.update(in, o, tmp);
			check(o.pointerValid && fabsf(o.gu * 320 - (112 + 176 * 0.75f)) < 1.5f && fabsf(o.gv * 200 - 30) < 1.5f && length(o.hit - target) < 0.01f,
			      "mode cinéma : un point de l'écran courbe donne le bon pixel");
			// (1.10.1) L'équerre au vrai coin de l'écran courbe : visé, elle y est (elle tombait sur l'image).
			in.screenLocked = false;
			in.cinemaOn = in.columnBeside = true;
			const float mg = 0.006f;
			const Vec3 cornerAt = in.screenPos + rotate(in.screenRot, cinemaPoint(R, A + mg / R, -(in.dispH * 0.5f + mg)));
			aimAt(cornerAt);
			ui.update(in, o, tmp);
			bool atCorner = false;
			for (const SceneState::Handle &h : tmp.handles)
				if (h.visible && h.halfW > h.halfH) {
					const Vec3 end = h.center + h.right * (h.halfW - h.halfH);
					atCorner = atCorner || length(end - cornerAt) < 0.012f;
				}
			check(atCorner, "mode cinéma : l'équerre au vrai coin de l'écran courbe");
			in.cinemaOn = in.columnBeside = false;
			in.curveRadius = 0.0f;
			in.screenLocked = false;
			aimAt(in.screenPos);
			ui.update(in, o, tmp);
		}
		// 2. Le centre de chaque panneau donne le centre de sa zone de l'image
		// Fenêtres recomposées : on vise un point donné de leur petite image.
		auto aimIn = [&](int i, float cx, float cy, float w, float h) {
			SceneState::Panel p = panel(i);
			aimAt(p.center + p.right * ((cx / w * 2.0f - 1.0f) * p.halfW) + p.up * ((1.0f - cy / h * 2.0f) * p.halfH));
			ui.update(in, o, tmp);
		};
		auto near = [&](float gu, float gv) { return o.pointerValid && o.buttonsToGame && fabsf(o.gu * 320 - gu) < 1.5f && fabsf(o.gv * 200 - gv) < 1.5f; };
		// Sous la vue (235 x 57), comme dans le jeu : la ligne de messages, les personnages côte à côte.
		aimIn(0, 167, 39, 235, 57);
		check(near(250, 160), "dessous : le second personnage, à droite");
		aimIn(0, 117, 11, 235, 57);
		check(near(200, 132), "dessous : la ligne de messages, au-dessus des personnages");
		{
			const SceneState::Panel pa = panel(0), iv = panel(1);
			check(iv.center.y > pa.center.y + pa.halfH && iv.center.y - iv.halfH < pa.center.y + pa.halfH + 0.02f && fabsf(iv.center.x - pa.center.x) < 0.02f,
			      "l'inventaire juste au-dessus des personnages, centré (un seul bloc)");
		}
		aimAt(panel(1).center);
		ui.update(in, o, tmp);
		check(near(201.5f, 189), "fenêtre de l'inventaire");
		// À gauche, le livre de sorts (296 x 244) : le parchemin, et à sa droite la colonne de la boussole.
		{
			aimIn(2, 118, 100, 236, 244);
			check(near(56, 50), "à gauche des personnages : le parchemin des sorts");
			aimIn(3, 16, 61, 32, 122);
			check(near(304, 61), "à droite des personnages : la colonne de la boussole");
			const SceneState::Panel pa = panel(0), sp = panel(2), co = panel(3);
			const SceneState::Panel iv = panel(1);
			auto lx = [&](const SceneState::Panel &q) { return dot(q.center - pa.center, pa.right); };
			auto ly = [&](const SceneState::Panel &q) { return dot(q.center - pa.center, pa.up); };
			const float top = ly(iv) + iv.halfH, bot = -pa.halfH;
			check(lx(sp) + sp.halfW < -pa.halfW && lx(sp) + sp.halfW > -pa.halfW - 0.02f && lx(co) - co.halfW > pa.halfW && lx(co) - co.halfW < pa.halfW + 0.02f &&
			      fabsf(ly(sp) + sp.halfH - top) < 0.005f && fabsf(ly(co) + co.halfH - top) < 0.005f &&
			      fabsf(ly(sp) - sp.halfH - bot) < 0.005f && fabsf(ly(co) - co.halfH - bot) < 0.005f,
			      "un seul bloc : les sorts à gauche, la colonne à droite, de toute la hauteur, côte à côte");
		}
		// Mode immersif, interface classique : la barre du bas du jeu (342 x 79 : 1.5, la colonne en une, plus petite) sous la vue, la colonne
		// de la boussole à sa droite ; plus de fenêtre d'inventaire.
		{
			ui.setDungeonOption(1);
			ui.setHudClassic(true);
			ui.update(in, o, tmp);
			const SceneState::Panel bar = panel(0);
			bool invShown = false;
			for (int k = 0; k < SceneState::kMaxPanels; k++)
				invShown |= tmp.panels[k].visible && tmp.panels[k].texW == 240 && tmp.panels[k].texH == 132;
			check(!invShown && bar.visible && fabsf(bar.halfH / bar.halfW - 79.0f * 1.2f / 342.0f) < 0.01f && bar.center.y < in.screenPos.y - 0.2f,
			      "interface classique : la barre du bas sous la vue, sans fenêtre d'inventaire");
			aimIn(0, 200, 39, 342, 79);
			check(near(200, 160), "interface classique : un personnage");
			aimIn(0, 40, 30, 342, 79);
			check(near(40, 151), "interface classique : les flèches de déplacement");
			aimIn(0, 150, 68, 342, 79);
			check(near(150, 189), "interface classique : la ligne d'objets du jeu");
			aimIn(0, 331, 26, 342, 79);
			check(near(304, 40), "interface classique : l'atlas, sous la boussole");
			aimIn(0, 331, 67, 342, 79);
			check(near(304, 104), "interface classique : la bourse, en bas de la colonne");
			ui.setHudClassic(false);
			ui.update(in, o, tmp);
			aimIn(0, 167, 39, 235, 57);
			check(near(250, 160), "interface en fenêtres : les personnages reviennent sous la vue");
		}
		// Fenêtres séparées (mode immersif) : chacune seule, à sa place ; l'inventaire s'ouvre vers le haut.
		{
			static std::vector<uint8_t> invPix((size_t)176 * 132 * 3, 90);
			in.invRgb = invPix.data();
			in.invSerial = 7;
			const bool hold = in.holdToMove;
			in.holdToMove = false;
			ui.setHudMode(2);
			ui.update(in, o, tmp);
			const SceneState::Panel pa = panel(0), inv = panel(1), sp = panel(2), co = panel(3);
			check(sp.center.x + sp.halfW < in.screenPos.x - in.dispW * 0.5f && co.center.x - co.halfW > in.screenPos.x + in.dispW * 0.5f,
			      "fenêtres séparées : le livre de sorts à gauche de la vue, la colonne à droite");
			check(pa.center.y + pa.halfH < in.screenPos.y - in.dispH * 0.5f && inv.center.x - inv.halfW > pa.center.x + pa.halfW &&
			      fabsf(inv.halfH / inv.halfW - 22.0f * 1.2f / 176.0f) < 0.01f, "fenêtres séparées : les personnages sous la vue, l'inventaire (une rangée, 1.3) à leur droite");
			bool framed = false;
			int handles = 0;
			for (int k = 0; k < SceneState::kMaxPanels; k++)
				framed |= tmp.panels[k].visible && tmp.panels[k].texW == 2 && tmp.panels[k].texH == 2;
			for (int k = 0; k < SceneState::kMaxHandles; k++)
				handles += tmp.handles[k].visible ? 1 : 0;
			check(!framed && handles >= 5, "fenêtres séparées : pas de grand cadre, une barrette par fenêtre");
			aimIn(0, 167, 39, 235, 57);
			check(near(250, 160), "fenêtres séparées : un personnage");
			// (1.3) Les onglets sur les côtés : à gauche ouvrir / fermer ; à droite ▲ ▼ (fermé) ou le tri (ouvert)
			auto findTab = [&](const SceneState::Panel &iv, bool right, bool lower = false) {
				int t = -1;
				float best = lower ? 1e9f : -1e9f;
				for (int k = 0; k < SceneState::kMaxPanels; k++) {
					const SceneState::Panel &b = tmp.panels[k];
					const float x = dot(b.center - iv.center, iv.right), y = dot(b.center - iv.center, iv.up);
					if (!b.visible || b.texW != 512 || (right ? x < iv.halfW : x > -iv.halfW))
						continue;
					if (lower ? y < best : y > best) {
						best = y;
						t = k;
					}
				}
				return t;
			};
			auto click = [&](Vec3 at) {
				aimAt(at);
				ui.update(in, o, tmp);
				in.triggerDown = in.triggerPressed = true;
				ui.update(in, o, tmp);
				in.triggerDown = in.triggerPressed = false;
			};
			panel(1);
			const int tl = findTab(inv, false), tup = findTab(inv, true), tdown = findTab(inv, true, true);
			check(tl >= 0 && tup >= 0 && tdown >= 0 && tup != tdown, "fenêtres séparées (1.3) : ouvrir à gauche de l'inventaire, ▲ et ▼ à droite");
			if (tl >= 0) {
				click(tmp.panels[tl].center);
				const SceneState::Panel inv1 = panel(1);
				check(fabsf(inv1.halfH / inv1.halfW - 132.0f * 1.2f / 176.0f) < 0.01f &&
				      length(normalize(inv1.center - inv1.up * inv1.halfH - in.anchorPos) - normalize(inv.center - inv.up * inv.halfH - in.anchorPos)) < 0.01f,
				      "fenêtres séparées : l'inventaire s'ouvre vers le haut, le bas reste en place");
				check(findTab(inv1, true) < 0, "fenêtres séparées (1.22) : ouvert, plus d'onglet de tri");
				const int tl2 = findTab(inv1, false);
				if (tl2 >= 0)
					click(tmp.panels[tl2].center);
				const SceneState::Panel inv2 = panel(1);
				check(fabsf(inv2.halfW - inv.halfW) < 0.001f && length(inv2.center - inv.center) < 0.01f, "fenêtres séparées : un autre clic le referme, à sa place");
			}
			ui.setHudMode(0);
			ui.update(in, o, tmp);
			{ // (1.23) « Grouped-fade » : le bloc s'efface devant ce que la tête regarde
				const Vec3 hp0 = in.headPos, hd0 = in.headDir;
				const float dt0 = in.dt;
				in.dt = 0.05f;
				const SceneState::Panel g0 = panel(1);
				ui.setHudMode(3);
				auto run = [&](float s) {
					for (float t = 0; t < s; t += in.dt) {
						in.time += in.dt;
						ui.update(in, o, tmp);
					}
				};
				in.headPos = in.anchorPos;
				in.headDir = normalize(g0.center - in.headPos);
				aimAt(g0.center + Vec3{0, 3.0f, 0});
				run(1.5f);
				check(length(panel(1).center - g0.center) < 0.01f && panel(1).alpha > 0.99f, "grouped-fade : la même place que le bloc, plein quand rien n'est derrière");
				in.fadeBehind = 1;
				run(0.5f);
				check(panel(1).alpha > 0.99f, "grouped-fade : un mur proche : pas tout de suite");
				run(1.0f);
				check(panel(1).alpha < 0.2f && panel(0).alpha < 0.2f, "grouped-fade : regardé un moment, le bloc s'efface");
				aimAt(g0.center);
				ui.update(in, o, tmp);
				check(!o.pointerValid && !o.hitValid, "grouped-fade : effacé, le doigt passe au travers");
				in.fadeBehind = 0;
				run(1.0f);
				check(panel(1).alpha > 0.99f && o.hitValid, "grouped-fade : plus rien derrière, il revient et se clique");
				in.fadeBehind = 1;
				run(2.0f);
				check(panel(1).alpha > 0.99f && o.hitValid, "grouped-fade : le doigt dessus, il reste plein devant un mur");
				in.fadeBehind = 2;
				run(1.0f);
				check(panel(1).alpha > 0.99f, "grouped-fade : ... et devant un objet que le doigt ne vise pas");
				in.fadeAim = true;
				run(1.0f);
				check(panel(1).alpha < 0.2f, "grouped-fade : un objet regardé et visé, il s'efface");
				in.headDir = Vec3{0, 1, 0};
				run(1.0f);
				check(panel(1).alpha > 0.99f, "grouped-fade : la tête ailleurs, il revient");
				ui.setHudMode(0);
				in.headDir = normalize(g0.center - in.headPos);
				run(2.0f);
				check(panel(1).alpha > 0.99f, "regroupée : jamais effacée");
				in.fadeBehind = 0;
				in.fadeAim = false;
				in.headPos = hp0;
				in.headDir = hd0;
				in.dt = dt0;
			}
			{ // (1.24) « Colonne » : les personnages l'un sous l'autre, le sac et le livre fermés
				const SceneState::Panel g0 = panel(0), i0 = panel(1);
				auto shown = [&](int id) {
					ui.update(in, o, tmp);
					int k = 0;
					for (int i = 0; i < SceneState::kMaxPanels; i++)
						k += tmp.panels[i].visible && tmp.panels[i].texW == 176 && tmp.panels[i].texH == 176 ? 1 : 0;
					return id == 1 ? k > 0 : false;
				};
				// (1.25) b : 0 le sac, 1 le livre, 4 la boussole (sur la plaque de pierre) ; 2 et 3 les flèches de la rangée, à gauche, à
				// droite ; (1.25.1) 5 tout le sac, 6 la barre seule, 7 le tri
				Vec3 at{};
				auto plate = [&]() {
					for (int i = 0; i < SceneState::kMaxPanels; i++)
						if (tmp.panels[i].visible && tmp.panels[i].texW == 148)
							return i;
					return -1;
				};
				auto btn = [&](int b) {
					if (b == 0 || b == 1 || b == 4) {
						const int i = plate();
						if (i < 0)
							return -1;
						const SceneState::Panel &p = tmp.panels[i];
						const float px = 2.0f * p.halfW / 74.0f, py = 4.0f * p.halfH / (float)p.texH;
						const float down = 4.0f + 106.0f + 3.0f + 13.0f; // (du haut de la plaque au milieu des boutons)
						at = p.center + p.right * ((b == 0 ? -24.0f : b == 1 ? 24.0f : 0.0f) * px) + p.up * (p.halfH - down * py);
						return i;
					}
					for (int i = 0; i < SceneState::kMaxPanels; i++)
						if (tmp.panels[i].visible && tmp.panels[i].texW == 420 && tmp.panels[i].texH == 29 && (int)(tmp.panels[i].u0 * 5.0f + 0.01f) == (b < 4 ? b - 2 : b - 3)) {
							at = tmp.panels[i].center;
							return i;
						}
					return -1;
				};
				auto press = [&](int b) {
					ui.update(in, o, tmp);
					const int i = btn(b);
					if (i < 0)
						return false;
					aimAt(at);
					in.triggerDown = in.triggerPressed = true;
					ui.update(in, o, tmp);
					in.triggerDown = in.triggerPressed = false;
					ui.update(in, o, tmp);
					return true;
				};
				const bool hid0 = in.screenHidden;
				in.screenHidden = true;
				ui.setHudMode(4);
				check(!shown(1) && o.colBag == 0 && !o.colBook && btn(0) >= 0 && btn(1) >= 0 && btn(2) < 0, "colonne : tout fermé au départ, deux boutons");
				check(press(0) && o.colBag == 1 && shown(1) && btn(2) >= 0 && btn(3) >= 0, "colonne : un clic sur le sac, une rangée debout et ses flèches");
				const SceneState::Panel *bag = nullptr;
				auto findBag = [&]() {
					bag = nullptr;
					for (int i = 0; i < SceneState::kMaxPanels; i++)
						if (tmp.panels[i].visible && tmp.panels[i].texW == 176 && tmp.panels[i].texH == 176)
							bag = &tmp.panels[i];
				};
				auto cellClick = [&](float cx, float cy) {
					findBag();
					aimAt(bag->center + bag->right * (cx * bag->halfW) + bag->up * (cy * bag->halfH));
					in.triggerDown = in.triggerPressed = true;
					ui.update(in, o, tmp);
					const int slot = o.invSlot;
					in.triggerDown = in.triggerPressed = false;
					ui.update(in, o, tmp);
					return slot;
				};
				{ // (1.25) la flèche de gauche : la rangée suivante ; celle de droite : retour
					const int a = cellClick(0.0f, 0.94f);
					press(2);
					const int b = cellClick(0.0f, 0.94f);
					press(3);
					const int c = cellClick(0.0f, 0.94f);
					check(b == (a + 6) % 48 && c == a, "colonne : flèches gauche et droite, la rangée suivante et retour");
					check(o.bagAim, "colonne au joystick : le sac visé est signalé");
					ui.stepBag(true);
					const int last = cellClick(0.0f, 0.94f);
					ui.stepBag(false);
					check(last == (a + 42) % 48 && cellClick(0.0f, 0.94f) == a, "colonne au joystick : ça boucle, de la barre rapide à la dernière colonne");
					int dots = 0;
					for (int i = 0; i < SceneState::kMaxPanels; i++)
						dots += tmp.panels[i].visible && tmp.panels[i].texW == 88 && tmp.panels[i].texH == 20;
					check(dots == 1, "colonne : les huit points sous le sac");
					btn(0);
					aimAt(at);
					ui.update(in, o, tmp);
					check(!o.bagAim, "colonne au joystick : la bourse visée, le joystick tourne comme avant");
				}
				findBag();
				const Vec3 right1 = bag->center + bag->right * bag->halfW;
				findBag();
				const float cell1 = bag->halfW;
				check(btn(5) >= 0 && btn(7) < 0 && press(5) && o.colBag == 2 && shown(1), "colonne : son bouton, tout le sac");
				cellClick(0.0f, 0.94f);
				check(!o.bagAim, "colonne au joystick : tout le sac ouvert, le joystick tourne comme avant");
				findBag();
				check(fabsf(bag->halfW / 8.0f - cell1) < 0.0005f, "colonne : les cases à la même taille, une rangée ou tout le sac");
				{ // (1.30.1) la barre rapide, cerclée d'un pixel d'or : sa colonne est contre la plaque, ici à droite du sac
					GLint was = 0;
					GLuint fb = 0;
					uint8_t px[2][4] = {};
					glGetIntegerv(GL_FRAMEBUFFER_BINDING, &was);
					glGenFramebuffers(1, &fb);
					glBindFramebuffer(GL_FRAMEBUFFER, fb);
					glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bag->texture, 0);
					glReadPixels(154, 60, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px[0]);
					glReadPixels(0, 60, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px[1]);
					glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)was);
					glDeleteFramebuffers(1, &fb);
					check(px[0][0] == 222 && px[0][1] == 172 && px[1][0] != 222, "colonne : le filet d'or autour de la barre rapide, pas du reste du sac");
				}
				{
					const SceneState::Panel pl = tmp.panels[plate()];
					check(fabsf(dot(pl.center - bag->center, pl.right) - pl.halfW - bag->halfW) < 0.001f, "colonne : le sac contre la plaque");
				}
				check(fabsf(dot(bag->center + bag->right * bag->halfW - right1, bag->right)) < 0.02f && bag->halfW > bag->halfH * 0.5f, "colonne : il grandit vers la gauche");
				{ // (1.29) six cases de haut, juste la hauteur de la colonne ; dans le même plan ; les boutons dehors
					const SceneState::Panel pl = tmp.panels[plate()];
					const Vec3 v = bag->center - pl.center;
					check(fabsf(dot(v, pl.up)) < 0.0005f && fabsf(bag->halfH - pl.halfH) < 0.0005f && fabsf(bag->halfH / 6.0f - bag->halfW / 8.0f * 1.2f) < 0.0005f, "colonne : le sac a exactement la hauteur de la colonne, six cases");
					check(fabsf(dot(v, cross(pl.right, pl.up))) < 0.0003f, "colonne : le sac dans le plan de la pierre");
					btn(6);
					const float yOne = dot(at - bag->center, bag->up);
					btn(7);
					check(yOne > bag->halfH && dot(at - bag->center, bag->up) > bag->halfH && btn(2) < 0, "colonne : tout le sac, la barre seule et le tri au-dessus, pas de flèches");
				}
				check(cellClick(0.95f, 0.94f) == 0 && cellClick(0.95f, -0.94f) == 5 && cellClick(-0.95f, 0.94f) == 42 && cellClick(-0.95f, -0.94f) == 47, "colonne : chaque case du sac à sa place");
				check(press(1) && o.colBook && o.colBag == 2 && shown(1), "colonne : le livre s'ouvre, le sac reste ouvert");
				{ // (1.25) le livre au-dessus des personnages, sur la même pierre ; la boussole reçoit le clic du jeu
					const SceneState::Panel st1 = tmp.panels[plate()];
					bool above = false;
					for (int i = 0; i < SceneState::kMaxPanels; i++) {
						const SceneState::Panel &p = tmp.panels[i];
						if (!p.visible || p.texW != 300)
							continue;
						const Vec3 v = p.center - panel(0).center;
// (1.33 : dans la pierre, dont le bord en fait le tour)
						const float low = dot(p.center - st1.center, p.up) - p.halfH + st1.halfH, sides = st1.halfW - p.halfW;
						above = low > 0.001f && low < 0.06f && sides > 0.001f && sides < 0.04f && fabsf(dot(v, p.right)) < 0.001f && fabsf(p.halfW - panel(0).halfW) < 0.0005f;
					}
					check(above, "colonne : le livre dessous, dans la pierre de la colonne, qui en fait le tour");
					btn(4);
					aimAt(at);
					ui.update(in, o, tmp);
					check(o.pointerValid && o.buttonsToGame && fabsf(o.gu * 320.0f - 305.0f) < 3.0f && fabsf(o.gv * 200.0f - 12.0f) < 4.0f, "colonne : la boussole, entre les deux boutons, cliquée comme dans le jeu");
					aimAt(st1.center - st1.right * (st1.halfW * 0.98f));
					in.triggerDown = in.triggerPressed = true;
					ui.update(in, o, tmp);
					in.triggerDown = in.triggerPressed = false;
					check(!o.pointerValid && o.hitValid && !o.clicked, "colonne : le bord de la pierre arrête le pointeur, sans clic");
				}
				{ // (1.29) la fiche d'un personnage : contre la colonne, du côté opposé au sac
					const SceneState::Panel pl = tmp.panels[plate()];
					auto side = [&]() { return dot(o.sheetCenter - pl.center, pl.right) / (pl.halfW + o.sheetHalfW); };
					auto flush = [&]() { return o.sheetValid && fabsf(fabsf(side()) - 1.0f) < 0.002f && fabsf(dot(o.sheetCenter - pl.center, pl.up) + o.sheetHalfH - pl.halfH) < 0.0005f && fabsf(dot(o.sheetCenter - pl.center, cross(pl.right, pl.up))) < 0.0003f; };
					const bool r0 = flush() && side() > 0.0f;
					ui.setBagRight(true);
					ui.update(in, o, tmp);
					const bool l0 = flush() && side() < 0.0f;
					ui.setBagRight(false);
					ui.setColumnOff(true, false, 2);
					ui.update(in, o, tmp);
					const bool l1 = flush() && side() < 0.0f;
					ui.setColumnOff(false, false, 2);
					ui.update(in, o, tmp);
					ui.update(in, o, tmp);
					check(r0 && l0 && l1, "fiche : contre la colonne, à l'opposé du sac ; à gauche s'il est décollé");
				}
				check(press(0) && o.colBook && o.colBag == 0 && press(0) && o.colBook && o.colBag == 2, "colonne : le sac se ferme et se rouvre comme il était, le livre ouvert");
				{ // (1.25.1) le tri, dans tout le sac seulement
					ui.update(in, o, tmp);
					const bool there = btn(7) >= 0;
					aimAt(at);
					in.triggerDown = in.triggerPressed = true;
					ui.update(in, o, tmp);
					const bool asked = o.invSort;
					in.triggerDown = in.triggerPressed = false;
					ui.update(in, o, tmp);
					check(there && asked && !o.invSort, "colonne : le tri, demandé une fois");
				}
				check(press(6) && o.colBag == 1 && btn(5) >= 0 && btn(6) < 0, "colonne : l'autre bouton, la barre seule");
				check(press(0) && o.colBag == 0 && !shown(1), "colonne : le bouton du sac le ferme");
				check(!o.partyBlockValid, "colonne : les textes ont leur propre fenêtre");
				{ // (1.26) le sac et le livre se décollent à la gâchette tenue, et se recollent à leur place
					in.holdToMove = true;
					in.time = 90.0;
					auto book = [&]() {
						for (int i = 0; i < SceneState::kMaxPanels; i++)
							if (tmp.panels[i].visible && tmp.panels[i].texW == 300)
								return tmp.panels[i];
						return SceneState::Panel();
					};
					auto tap = [&](int b) {
						ui.update(in, o, tmp);
						if (btn(b) < 0)
							return false;
						aimAt(at);
						in.triggerDown = in.triggerPressed = true;
						ui.update(in, o, tmp);
						in.triggerPressed = in.triggerDown = false;
						ui.update(in, o, tmp);
						ui.update(in, o, tmp);
						return true;
					};
					auto hold = [&](Vec3 from) {
						aimAt(from);
						ui.update(in, o, tmp);
						in.triggerDown = in.triggerPressed = true;
						ui.update(in, o, tmp);
						in.triggerPressed = false;
						in.time += 0.5;
						ui.update(in, o, tmp);
						return o.dragging;
					};
					auto pull = [&](Vec3 to) {
						aimAt(to);
						ui.update(in, o, tmp);
						return o.snapped;
					};
					auto drop = [&]() {
						in.triggerDown = false;
						in.time += 0.05;
						ui.update(in, o, tmp);
						ui.update(in, o, tmp);
					};
					bool offBag = false, offBook = false;
					int last = 0;
					tap(0);
					findBag();
					check(bag != nullptr, "décoller : le sac ouvert");
					const SceneState::Panel dock = *bag, party0 = panel(0);
					const Vec3 left = dock.right * -0.30f;
					hold(dock.center);
					check(!pull(dock.center + left * 0.1f), "décoller : à peine bougé, le sac reste collé");
					findBag();
					check(length(bag->center - dock.center) < 0.002f, "décoller : … exactement à sa place");
					const bool snap = pull(dock.center + left);
					drop();
					ui.columnOff(offBag, offBook, last);
					findBag();
					const SceneState::Panel away = *bag;
					check(snap && offBag && !offBook && length(away.center - dock.center) > 0.2f && fabsf(away.halfW - dock.halfW) < 0.001f, "décoller : tiré à gauche, le sac reste là, à la même taille");
					check(length(panel(0).center - party0.center) < 0.001f, "décoller : les personnages n'ont pas bougé");
					btn(2);
					check(btn(2) >= 0 && length(at - away.center) < away.halfH * 1.4f, "décoller : ses flèches le suivent");
					{
						findBag();
						aimAt(bag->center + bag->up * (bag->halfH * 0.94f));
						in.time += 1.0;
						in.triggerDown = in.triggerPressed = true;
						ui.update(in, o, tmp);
						in.triggerDown = in.triggerPressed = false;
						ui.update(in, o, tmp);
						check(o.invSlot >= 0 && o.invSlot % 6 == 0, "décoller : un clic bref prend toujours la case");
					}
					findBag();
					const Vec3 edge = bag->center + bag->right * bag->halfW;
					check(tap(5) && o.colBag == 2, "décoller : tout le sac, loin de la colonne");
					findBag();
					check(length(bag->center + bag->right * bag->halfW - edge) < 0.02f, "décoller : il grandit vers la gauche, la barre rapide reste où elle est");
					{ // (1.27.1) décollé, il se redimensionne seul, par n'importe quel coin ; la colonne ne change pas
						auto grab = [&](const SceneState::Panel p, float sx, float sy, float k) {
							auto corner = [&](float out2) {
								// (le sac et ses boutons dessus : 13,5 pixels au-dessus de 132)
								const float head = p.halfH * 13.5f / 132.0f;
								const Vec3 v = p.right * (sx * p.halfW) + p.up * (sy * (p.halfH + head));
								return p.center + p.up * head + v * out2 + normalize(v) * 0.010f;
							};
							in.time += 1.0;
							aimAt(corner(1.0f));
							ui.update(in, o, tmp);
							in.triggerDown = in.triggerPressed = true;
							ui.update(in, o, tmp);
							in.triggerPressed = false;
							for (int n = 1; n <= 12; n++) {
								aimAt(corner(1.0f + (k - 1.0f) * (float)n / 12.0f));
								in.time += 0.05;
								ui.update(in, o, tmp);
							}
							in.triggerDown = false;
							ui.update(in, o, tmp);
							ui.update(in, o, tmp);
						};
						for (int c = 0; c < 4; c++) {
							findBag();
							const float w0 = bag->halfW, party = panel(0).halfW;
							grab(*bag, c & 1 ? 1.0f : -1.0f, c & 2 ? 1.0f : -1.0f, 1.3f);
							findBag();
							const float w1 = bag->halfW;
							grab(*bag, c & 1 ? 1.0f : -1.0f, c & 2 ? 1.0f : -1.0f, 0.77f);
							findBag();
							check(w1 > w0 * 1.15f && bag->halfW < w1 * 0.9f && fabsf(panel(0).halfW - party) < 0.0005f, "décoller : un coin agrandit et rapetisse le sac, lui seul");
						}
					}
					tap(6);
					findBag();
					const Vec3 left0 = bag->center; // (après les agrandissements)
					tap(0);
					tap(0);
					findBag();
					check(bag && length(bag->center - left0) < 0.002f, "décoller : fermé puis rouvert, il revient où on l'a laissé");
					in.time += 1.0;
					hold(bag->center);
					const bool back = pull(dock.center + left * 0.05f);
					drop();
					ui.columnOff(offBag, offBook, last);
					findBag();
					check(back && !offBag && length(bag->center - dock.center) < 0.002f, "recoller : rapporté près de sa place, le sac s'y remet");
					tap(0);
					// le livre
					if (!o.colBook)
						tap(1);
					const SceneState::Panel bk = book();
					const float tallOpen = tmp.panels[plate()].halfH;
					in.time += 1.0;
					hold(bk.center);
					const bool bsnap = pull(bk.center + bk.right * -0.35f);
					drop();
					ui.columnOff(offBag, offBook, last);
					const SceneState::Panel bk2 = book();
					check(bk.visible && bsnap && offBook && !offBag && length(bk2.center - bk.center) > 0.2f && fabsf(bk2.halfW - bk.halfW) < 0.001f && fabsf(bk2.halfH - bk.halfH) < 0.002f, "décoller : le livre de sorts, à la même taille");
					check(tmp.panels[plate()].halfH < tallOpen - bk.halfH * 0.9f && length(panel(0).center - party0.center) < 0.001f, "décoller : la pierre se referme derrière le livre, les personnages n'ont pas bougé");
					{ // une nouvelle application, avec ces réglages : tout revient où c'était
						const SceneState::Panel keepP = panel(0);
						Ui again;
						again.setDungeonOption(1);
						again.setHudMode(4);
						again.setColumnOff(offBag, offBook, last);
						for (int i = 0; i < kUiPanelCount; i++) {
							again.placement[i] = {ui.placement[i].a, ui.placement[i].b, ui.placement[i].c, ui.placement[i].scale};
						}
						again.setHasLayout(true);
						again.setColumn(0, true);
						UiFrameOutput o2;
						static SceneState t2;
						again.update(in, o2, t2);
						again.update(in, o2, t2);
						bool samePlace = false, sameBook = false;
						for (int i = 0; i < SceneState::kMaxPanels; i++) {
							const SceneState::Panel &p = t2.panels[i];
							samePlace |= p.visible && length(p.center - keepP.center) < 0.01f;
							sameBook |= p.visible && p.texW == 300 && length(p.center - bk2.center) < 0.01f;
						}
						check(samePlace && sameBook, "décoller : après un redémarrage, la colonne et le livre sont où on les a laissés");
					}
					ui.update(in, o, tmp);
					in.time += 1.0;
					hold(book().center);
					const bool bback = pull(bk.center);
					drop();
					ui.columnOff(offBag, offBook, last);
					check(bback && !offBook && length(book().center - bk.center) < 0.002f && fabsf(tmp.panels[plate()].halfH - tallOpen) < 0.002f, "recoller : le livre retrouve la pierre");
					{ // (1.27.1) une scène : la colonne à côté de son image, le sac vers l'extérieur ; puis tout revient
						ui.setColumn(2, true);
						ui.update(in, o, tmp);
						ui.update(in, o, tmp);
						const SceneState::Panel p0 = panel(0);
						const UiPlacement pl0 = ui.placement[kPanelParty];
						const Vec3 sp = in.screenPos;
						const float w0 = in.dispW, r0 = in.curveRadius;
						for (int side = 0; side < 2; side++) {
							ui.placement[kPanelParty].a = side ? 0.2f : -0.2f; // (en plein dans l'image)
							ui.setColumnOff(true, true, 2);
							const UiPlacement mine = ui.placement[kPanelParty], bagPl = ui.placement[kPanelInventory];
							in.cinemaOn = in.columnBeside = true;
							in.curveRadius = 2.5f;
							in.dispW = 2.0f * 2.5f * tanf(0.40f);
							in.screenPos = in.anchorPos + Vec3{-sinf(in.anchorYaw), 0.0f, -cosf(in.anchorYaw)} * 2.5f;
							ui.update(in, o, tmp);
							ui.update(in, o, tmp);
							bool clear = true, there = false;
							for (int i = 0; i < SceneState::kMaxPanels; i++) {
								const SceneState::Panel &p = tmp.panels[i];
								if (!p.visible || !(p.texW == 148 || p.texW == 300 || (p.texW == 176 && p.texH == 176)))
									continue;
								there = there || p.texW == 176;
								for (float k : {-1.0f, 1.0f}) { // (chaque bord, vu des yeux : hors de l'image)
									const Vec3 v = p.center + p.right * (k * p.halfW) - in.anchorPos;
									const float a = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw);
									clear = clear && (side ? a > 0.40f : a < -0.40f);
								}
							}
							check(clear && there, side ? "scène : la colonne, le sac et le livre à gauche de l'image" : "scène : la colonne, le sac et le livre à droite de l'image");
							in.cinemaOn = in.columnBeside = false;
							in.screenPos = sp;
							in.dispW = w0;
							in.curveRadius = r0;
							bool a1, b1;
							int l1;
							ui.columnOff(a1, b1, l1);
							if (!side) { // (1.30.2) le noir d'une scène, sans image (la sortie de l'auberge) : la Colonne est déjà chez elle
								ui.placement[kPanelParty] = mine;
								ui.update(in, o, tmp);
								const Vec3 home = panel(0).center;
								in.cinemaOn = true;
								ui.update(in, o, tmp);
								ui.update(in, o, tmp);
								check(length(panel(0).center - home) < 1e-4f, "scène au noir, sans image : la colonne ne se décale pas");
								in.cinemaOn = false;
							}
							const bool kept = fabsf(ui.placement[kPanelParty].a - mine.a) < 1e-5f && fabsf(ui.placement[kPanelInventory].a - bagPl.a) < 1e-5f && a1 && b1;
							ui.update(in, o, tmp);
							check(kept, "scène finie : chaque pièce à sa place d'avant");
						}
						ui.placement[kPanelParty] = pl0;
						ui.setColumnOff(false, false, 1);
						ui.setColumn(0, true);
						ui.update(in, o, tmp);
						ui.update(in, o, tmp);
						check(length(panel(0).center - p0.center) < 0.002f, "scène finie : la colonne n'a pas bougé");
					}
					{ // (1.28) le sac se colle à droite : rapporté de ce côté, il s'ouvre par là, la barre rapide contre les personnages
						in.time += 1.0;
						ui.setColumnOff(false, false, 2);
						ui.setColumn(2, false);
						ui.update(in, o, tmp);
						ui.update(in, o, tmp);
						findBag();
						const Vec3 l0 = bag->center;
						const SceneState::Panel pl = tmp.panels[plate()];
						hold(bag->center);
						const Vec3 far = pl.center + pl.right * (pl.halfW + bag->halfW) + pl.up * dot(bag->center - pl.center, pl.up);
						pull(far + pl.up * -0.40f + pl.right * 0.10f); // (dans le vide d'abord)
						ui.columnOff(offBag, offBook, last);
						const bool loose = offBag;
						const bool snapR = pull(far);
						drop();
						ui.columnOff(offBag, offBook, last);
						findBag();
						check(loose && snapR && !offBag && ui.bagRight() && fabsf(dot(bag->center - pl.center, pl.right) - pl.halfW - bag->halfW) < 0.003f, "sac à droite : approché de ce côté, il s'y colle");
						check(o.sheetValid && fabsf(o.sheetHalfH - tmp.panels[plate()].halfH) < 0.002f, "fiche : de la hauteur de la colonne entière, la boussole comprise");
						{ // (1.32) le livre : rapporté au-dessus des personnages, il s'y colle ; dessous, il y revient
							ui.setColumn(0, true);
							in.time += 1.0;
							ui.update(in, o, tmp);
							ui.update(in, o, tmp);
							const SceneState::Panel b0 = book(), pt = tmp.panels[plate()];
							const Vec3 above = pt.center + pt.up * (pt.halfH + b0.halfH);
							hold(b0.center);
							pull(b0.center + pt.right * 0.60f);
							const bool snapT = pull(above);
							drop();
							ui.update(in, o, tmp);
							ui.columnOff(offBag, offBook, last);
							const SceneState::Panel b1 = book();
							check(snapT && !offBook && ui.bookTop() && [&]() { const SceneState::Panel pn = tmp.panels[plate()]; const float up = pn.halfH - dot(b1.center - pn.center, pn.up) - b1.halfH; return up > 0.001f && up < 0.06f && dot(b1.center - panel(0).center, pn.up) > panel(0).halfH + b1.halfH; }(), "livre : approché du haut de la colonne, il s'y colle");
							{ // (1.33) les coins de laiton font le tour du livre au-dessus ; son bloc grandit avec les sorts ; la fiche à part
								float hiY = -1e9f;
								in.time += 1.0;
								const SceneState::Panel pn = tmp.panels[plate()];
								aimAt(pn.center + pn.right * (pn.halfW + 0.012f) + pn.up * (pn.halfH + 0.012f));
								ui.update(in, o, tmp);
								ui.update(in, o, tmp);
								for (const SceneState::Handle &hd : tmp.handles)
									if (hd.visible)
										hiY = fmaxf(hiY, dot(hd.center - b1.center, b1.up));
								check(hiY > b1.halfH - 0.005f, "livre au-dessus : les coins du cadre passent au-dessus de lui");
								in.spellCount = 1;
								in.gameSerial++;
								ui.update(in, o, tmp);
								ui.update(in, o, tmp);
								const SceneState::Panel s1 = book();
								in.spellCount = 5;
								in.gameSerial++;
								ui.update(in, o, tmp);
								ui.update(in, o, tmp);
								const SceneState::Panel s5 = book();
								check(s1.halfH < 0.6f * s5.halfH && fabsf(s1.halfW - s5.halfW) < 1e-4f && fabsf(dot(s5.center - s1.center, s1.up) - (s5.halfH - s1.halfH)) < 0.002f, "livre : son bloc de pierre grandit avec les sorts, toujours collé");
								in.spellCount = 7;
								std::vector<uint8_t> sheet(208 * 120 * 3, 90);
								in.sheetRgb = sheet.data();
								in.sheetSerial = 1;
								aimAt(o.sheetCenter + o.sheetRight * (o.sheetHalfW * (180.0f / 104.0f - 1.0f)) - o.sheetUp * (o.sheetHalfH * (106.0f / 60.0f - 1.0f)));
								ui.update(in, o, tmp);
								in.triggerDown = in.triggerPressed = true;
								ui.update(in, o, tmp);
								in.triggerDown = in.triggerPressed = false;
								ui.update(in, o, tmp);
								check(abs(o.sheetX - 180) <= 1 && abs(o.sheetY - 106) <= 1 && o.hitValid && !o.pointerValid, "fiche à part : le clic y arrive, au bon pixel, et pas dans le jeu");
								in.coverT = 0.01f;
								in.triggerDown = in.triggerPressed = true;
								ui.update(in, o, tmp);
								in.triggerDown = in.triggerPressed = false;
								check(o.sheetX < 0 && !o.hitValid, "boîte de texte devant : rien derrière elle ne se vise");
								in.coverT = 1e9f;
								{ // (1.35) la fiche se décolle, s'agrandit par un coin, garde sa place, et se recolle
									ui.update(in, o, tmp);
									const Vec3 dock = o.sheetCenter, side = o.sheetRight * (dot(o.sheetCenter - pn.center, o.sheetRight) > 0.0f ? 1.0f : -1.0f);
									const float hw0 = o.sheetHalfW;
									UiPlacement at;
									hold(dock);
									pull(dock + side * 0.5f);
									drop();
									const Vec3 c1 = o.sheetCenter;
									check(ui.sheetOff(at) && length(c1 - dock) > 0.3f && fabsf(o.sheetHalfW - hw0) < 0.03f * hw0 + 0.01f, "fiche : tirée au loin, elle se décolle");
									const Vec3 out1 = o.sheetRight * (dot(side, o.sheetRight) > 0.0f ? 1.0f : -1.0f);
									aimAt(o.sheetCenter + out1 * (o.sheetHalfW + 0.006f) + o.sheetUp * (o.sheetHalfH + 0.006f));
									in.time += 1.0;
									ui.update(in, o, tmp);
									in.triggerDown = in.triggerPressed = true;
									ui.update(in, o, tmp);
									in.triggerPressed = false;
									const Vec3 cr = o.sheetCenter + out1 * (o.sheetHalfW * 1.5f) + o.sheetUp * (o.sheetHalfH * 1.5f);
									for (int k = 0; k < 20; k++) {
										aimAt(cr);
										ui.update(in, o, tmp);
									}
									in.triggerDown = false;
									ui.update(in, o, tmp);
									check(o.sheetHalfW > 1.3f * hw0 && length(o.sheetCenter - c1) < 0.01f, "fiche décollée : son coin l'agrandit, sur place");
									const float big = o.sheetHalfW;
									in.sheetRgb = nullptr;
									ui.update(in, o, tmp);
									in.sheetRgb = sheet.data();
									ui.update(in, o, tmp);
									check(fabsf(o.sheetHalfW - big) < 1e-4f && length(o.sheetCenter - c1) < 0.01f, "fiche décollée : rouverte, elle est où on l'a laissée");
									hold(o.sheetCenter);
									pull(dock);
									drop();
									ui.update(in, o, tmp);
									check(!ui.sheetOff(at) && length(o.sheetCenter - dock) < 0.01f && fabsf(o.sheetHalfW - hw0) < 1e-4f, "fiche : rapportée, elle se recolle à sa taille");
									{ // (1.37.1) … et de l'autre côté de la Colonne, le sac fermé, puis ouvert de ce côté-là
										const Vec3 plateC = tmp.panels[plate()].center, other = dock - side * (2.0f * fabsf(dot(dock - plateC, side)));
										hold(o.sheetCenter);
										pull(o.sheetCenter + side * 0.4f);
										for (int k = 1; k <= 20; k++)
											pull(dock + side * 0.4f + (other - dock - side * 0.4f) * ((float)k / 20.0f));
										drop();
										const float d1 = dot(o.sheetCenter - plateC, side);
										const int was = ui.sheetSide();
										check(!ui.sheetOff(at) && d1 < 0.0f, "fiche : elle se colle aussi de l'autre côté de la Colonne");
										ui.setSheetSide(-1);
										ui.update(in, o, tmp);
										check(was >= 0 && dot(o.sheetCenter - plateC, side) > 0.0f, "fiche : le côté choisi est gardé");
									}
								}
								in.sheetRgb = nullptr;
								ui.update(in, o, tmp);
							}
							hold(b1.center);
							pull(b1.center + pt.right * 0.60f);
							pull(b0.center);
							drop();
							ui.columnOff(offBag, offBook, last);
							check(!offBook && !ui.bookTop(), "livre : rapporté dessous, il y revient");
							ui.setColumn(2, false);
							in.time += 1.0;
							ui.update(in, o, tmp);
							ui.update(in, o, tmp);
						}
						auto slotAt = [&](float cx, float cy) { // (gâchette tenue pour déplacer : le clic part en la relâchant)
							in.time += 1.0;
							findBag();
							aimAt(bag->center + bag->right * (cx * bag->halfW) + bag->up * (cy * bag->halfH));
							ui.update(in, o, tmp);
							in.triggerDown = in.triggerPressed = true;
							ui.update(in, o, tmp);
							in.triggerDown = in.triggerPressed = false;
							ui.update(in, o, tmp);
							return o.invSlot;
						};
						check(slotAt(-0.95f, 0.94f) == 0 && slotAt(-0.95f, -0.94f) == 5 && slotAt(0.95f, 0.94f) == 42, "sac à droite : la barre rapide contre les personnages");
						tap(6);
						const int a = slotAt(0.0f, 0.94f);
						tap(3);
						const int a2 = slotAt(0.0f, 0.94f);
						check(a >= 0 && a2 == (a + 6) % 48, "sac à droite : la flèche de droite, la rangée suivante");
						tap(5);
						for (int side = 0; side < 2; side++) { // une scène : le côté choisi reste, la colonne s'écarte de l'image
							const UiPlacement mine = ui.placement[kPanelParty];
							const Vec3 sp = in.screenPos;
							const float w0 = in.dispW, r0 = in.curveRadius;
							ui.placement[kPanelParty].a = side ? 0.2f : -0.2f;
							in.cinemaOn = in.columnBeside = true;
							in.curveRadius = 2.5f;
							in.dispW = 2.0f * 2.5f * tanf(0.40f);
							in.screenPos = in.anchorPos + Vec3{-sinf(in.anchorYaw), 0.0f, -cosf(in.anchorYaw)} * 2.5f;
							ui.update(in, o, tmp);
							ui.update(in, o, tmp);
							findBag();
							bool clear = bag != nullptr;
							for (float k : {-1.0f, 1.0f}) {
								const Vec3 v = bag->center + bag->right * (k * bag->halfW) - in.anchorPos;
								const float ang = wrapAngle(atan2f(-v.x, -v.z) - in.anchorYaw);
								clear = clear && (side ? ang > 0.40f : ang < -0.40f);
							}
							const SceneState::Panel ps = tmp.panels[plate()];
							check(clear && dot(bag->center - ps.center, ps.right) > 0.0f, side ? "scène à gauche : le sac reste à droite de la colonne, sans couvrir l'image" : "scène à droite : le sac reste à droite de la colonne");
							in.cinemaOn = in.columnBeside = false;
							in.screenPos = sp;
							in.dispW = w0;
							in.curveRadius = r0;
							ui.placement[kPanelParty] = mine;
							ui.update(in, o, tmp);
						}
						ui.setBagRight(false);
						ui.update(in, o, tmp);
						ui.update(in, o, tmp);
						findBag();
						check(length(bag->center - l0) < 0.002f, "sac à gauche : revenu à sa place");
					}
					{ // (1.28) la colonne devant le bouton d'une porte, puis pendant une scène
						const SceneState::Panel pl = tmp.panels[plate()];
						const float dt0 = in.dt;
						in.dt = 1.0f / 72.0f;
						auto alpha = [&]() { return tmp.panels[plate()].alpha; };
						auto run = [&](double sec) {
							for (int n = 0; n < (int)(sec * 72.0); n++) {
								in.time += in.dt;
								ui.update(in, o, tmp);
							}
						};
						const Vec3 mid = pl.center - pl.up * (pl.halfH * 0.80f);
						aimAt(mid);
						run(0.6);
						const bool solid = alpha() > 0.99f && o.hitValid;
						in.doorAim = true;
						run(0.6);
						const bool open = alpha() < 0.25f && !o.hitValid && !o.pointerValid;
						in.triggerDown = in.triggerPressed = true;
						ui.update(in, o, tmp);
						const bool none = !o.clicked && !o.dragging;
						in.triggerDown = in.triggerPressed = false;
						in.doorAim = false;
						run(0.8);
						check(solid && open && none && alpha() > 0.99f, "bouton de porte : visé à travers la colonne, elle s'efface et le doigt passe ; puis elle revient");
						const Vec3 hd = in.headDir;
						in.aimValid = false;
						in.headDir = normalize(mid - in.headPos);
						in.doorSeen = true;
						run(0.8);
						check(alpha() < 0.5f && alpha() > 0.3f, "bouton de porte : regardé à travers la colonne, elle s'éclaircit");
						in.doorSeen = false;
						in.headDir = hd;
						run(0.8);
						in.aimValid = true;
						in.columnHide = true;
						run(0.5);
						check(alpha() < 0.01f && !o.hitValid, "dialogue : la colonne disparaît, le doigt passe");
						in.scrollGift = true;
						run(0.5);
						check(alpha() > 0.99f, "livre reçu pendant une scène : la colonne reste pour lui");
						in.scrollGift = false;
						in.columnHide = false;
						run(3.0);
						check(alpha() > 0.99f, "dialogue fini : la colonne revient");
						in.menuHide = true;
						run(0.5);
						check(alpha() < 0.01f, "un menu ouvert : la colonne s'efface");
						in.menuHide = false;
						run(3.0);
						check(alpha() > 0.99f, "menu fermé : la colonne revient");
						in.dt = dt0;
					}
					{ // Le sac à une colonne au joystick : une colonne par poussée, et jamais un virage avec elle
						BagStick k;
						auto push = [&](float x, float y, bool aimed) {
							int sum = 0;
							for (int i = 0; i < 20; i++)
								sum += k.update(x, y, aimed);
							return sum;
						};
						push(0, 0, true);
						check(push(0.9f, 0.1f, true) == 1 && k.owns() && push(0, 0, true) == 0 && !k.owns() && push(-0.9f, 0, true) == -1, "colonne au joystick : une par poussée, dans les deux sens");
						check(push(-0.9f, 0, false) == 0 && k.owns() && push(0, 0, false) == 0 && push(-0.9f, 0, false) == 0 && !k.owns(), "colonne au joystick : le sac quitté, pas de virage avant le retour au centre");
						check(push(-0.9f, 0, true) == 0 && !k.owns(), "colonne au joystick : un virage tenu qui passe sur le sac reste un virage");
						push(0, 0, true);
						check(push(0, -0.9f, true) == 0 && push(0.9f, 0, true) == 0 && !k.stepped(), "colonne au joystick : vers le bas, puis de côté, rien");
						push(0, 0, true);
						check(push(0.9f, 0, true) == 1 && push(0, -0.9f, true) == 0 && k.stepped(), "colonne au joystick : de côté, puis vers le bas, pas de demi-tour");
					}
					{ // (1.28.2) Les niveaux d'un sort au joystick : une ligne par poussée, répétée si on le garde ; pas de côté
						SpellStick k;
						double t = 5.0;
						auto push = [&](float x, float y, double s) {
							int sum = 0;
							for (double e = t + s; t < e; t += 1.0 / 72.0)
								sum += k.update(t, x, y);
							return sum;
						};
						k.reset(false);
						check(push(0, -0.9f, 0.2) == 1 && push(0, 0, 0.1) == 0 && push(0, 0.9f, 0.2) == -1, "niveau du sort : vers le bas, la ligne d'en dessous ; vers le haut, celle d'au-dessus");
						push(0, 0, 0.1);
						check(push(0, -0.9f, 1.0) == 3, "niveau du sort : le joystick gardé, les lignes défilent");
						push(0, 0, 0.1);
						check(push(0.9f, -0.5f, 0.5) == 0 && push(0.1f, 0.35f, 0.5) == 0, "niveau du sort : de côté, ou à peine : rien");
						k.reset(true);
						check(push(0, -0.9f, 1.0) == 0 && push(0, 0, 0.1) == 0 && push(0, -0.9f, 0.1) == 1, "niveau du sort : déjà poussé à l'ouverture, il doit repasser par le centre");
					}
					{ // (1.30) L'objet en main : la gâchette gardée, le joystick vers le haut, la bourse
						ItemHold h;
						auto hold = [&](double sec, int then) { // la gâchette sur le personnage 1 ; then : ce qu'on vise ensuite
							h.reset();
							h.start(1, 10.0);
							int got = 0;
							for (double t = 10.0; t < 10.0 + sec; t += 1.0 / 72.0)
								if (const int r = h.update(t, true, t > 10.15 ? then : 1, true))
									got = got * 10 + r;
							return got * 10 + h.update(10.0 + sec, false, then, true);
						};
						check(hold(0.10, 1) == ItemHold::kClick, "objet en main : un clic bref ouvre la fiche");
						check(hold(0.28, 1) == ItemHold::kCancel, "objet en main : relâché avant la fin, rien");
						check(hold(1.0, 1) == ItemHold::kUse * 10 + ItemHold::kCancel, "objet en main : gardé, utilisé une fois");
						check(hold(1.0, 2) == ItemHold::kCancel * 10 + ItemHold::kCancel, "objet en main : parti sur un autre, rien");
						StickUp up;
						double t = 20.0;
						auto push = [&](float x, float y, double sec, bool ok) {
							int sum = 0;
							for (double e = t + sec; t < e; t += 1.0 / 72.0)
								sum += up.update(t, x, y, ok);
							return sum;
						};
						push(0, 0, 0.1, true);
						check(push(0.1f, 0.95f, 1.0, true) == 1 && push(0, 0, 0.1, true) == 0 && push(0, 1.0f, 0.2, true) == 1, "objet en main : le joystick vers le haut, une fois par poussée");
						push(0, 0, 0.1, true);
						check(push(0.9f, 0.1f, 0.2, true) == 0 && push(0.2f, 0.95f, 0.5, true) == 0, "objet en main : un virage qui finit vers le haut, rien");
						push(0, 0, 0.1, true);
						check(push(0, 0.5f, 0.6, true) == 0 && push(0, 1.0f, 0.5, true) == 0, "objet en main : une poussée molle, rien");
						push(0, 0, 0.1, true);
						check(push(0, 1.0f, 0.3, false) == 0 && push(0, 1.0f, 0.3, true) == 0, "objet en main : poussé avant de tenir l'objet, rien");
						const int bagWas = o.colBag;
						in.itemInHand = true;
						btn(0);
						const bool kept = press(0) && o.colBag == bagWas;
						in.itemInHand = false;
						check(kept, "objet en main : la bourse cliquée range l'objet, le sac reste comme il est");
					}
					ui.setColumn(0, true);
					ui.update(in, o, tmp);
					ui.update(in, o, tmp);
					// le livre reçu dans l'histoire : ouvert d'office, l'image du jeu là où il s'ouvrira
					tap(1);
					const bool shut = !o.colBook;
					ui.setColumnOff(false, true, 1);
					const bool none0 = in.spellsNone;
					in.spellsNone = true;
					in.scrollGift = true;
					ui.update(in, o, tmp);
					ui.update(in, o, tmp);
					ui.columnOff(offBag, offBook, last);
const Vec3 gl = o.giftCenter - o.giftRight * (o.giftHalfW * (1.0f - 2.0f * 11.0f / 104.0f)) + o.giftUp * o.giftHalfH; // (le bloc de pierre commence à x = 11)
					check(shut && o.giftValid && o.colBook && !offBook, "livre reçu : ouvert d'office dans la colonne, son apparition à sa place");
					check(length(gl - (bk.center - bk.right * bk.halfW + bk.up * bk.halfH)) < 0.004f, "livre reçu : le parchemin qui se forme tombe sur le livre ouvert");
					in.scrollGift = false;
					in.spellsNone = none0;
					ui.update(in, o, tmp);
					ui.update(in, o, tmp);
					check(!o.giftValid && book().visible && length(book().center + book().up * book().halfH - bk.center - bk.up * bk.halfH) < 0.002f, "livre reçu : il reste ouvert ensuite");
					tap(1);
					in.holdToMove = false;
				}
				in.screenHidden = hid0;
				ui.setHudMode(0);
				ui.update(in, o, tmp);
				check(length(panel(0).center - g0.center) < 0.01f && length(panel(1).center - i0.center) < 0.01f, "colonne : revenu au bloc, à la place où il était");
			}
			in.holdToMove = hold;
			in.invRgb = nullptr;
			ui.update(in, o, tmp);
			aimIn(0, 167, 39, 235, 57);
			check(near(250, 160), "retour au bloc regroupé");
		}
		// Gâchette maintenue pour déplacer une fenêtre (plus de poignées) ; un appui bref reste un clic.
		{
			in.holdToMove = true;
			in.time = 100.0;
			const SceneState::Panel before = panel(1), partyBefore = panel(0);
			aimAt(before.center);
			ui.update(in, o, tmp);
			in.triggerDown = in.triggerPressed = true;
			ui.update(in, o, tmp);
			check(o.pressPending && !o.dragging && !o.gameClick, "gâchette enfoncée sur une fenêtre : en attente, rien au jeu");
			in.triggerPressed = false;
			in.time += 0.1;
			ui.update(in, o, tmp);
			in.triggerDown = false;
			in.time += 0.05;
			ui.update(in, o, tmp);
			check(o.gameClick && near(201.5f, 189), "appui bref sur une fenêtre : un clic au jeu, au relâcher");
			in.time += 1.0;
			ui.update(in, o, tmp);
			in.triggerDown = in.triggerPressed = true;
			ui.update(in, o, tmp);
			in.triggerPressed = false;
			in.time += 0.5;
			ui.update(in, o, tmp);
			check(o.dragging && o.grabbed && !o.gameClick, "gâchette maintenue : la fenêtre est prise");
			aimAt(before.center + Vec3{0.2f, 0, 0});
			in.time += 0.05;
			const SceneState::Panel moved = panel(1);
			check(fabsf(moved.center.x - before.center.x - 0.2f) < 0.05f, "gâchette maintenue : la fenêtre suit le doigt");
			const SceneState::Panel partyMoved = panel(0);
			check(length((partyMoved.center - partyBefore.center) - (moved.center - before.center)) < 0.03f, "l'inventaire déplacé : les personnages suivent (un seul bloc)");
			in.triggerDown = false;
			ui.update(in, o, tmp);
			check(o.released && !o.dragging && !o.gameClick, "gâchette relâchée : la fenêtre reste là, pas de clic");
			int handles = 0;
			for (int i = 0; i < SceneState::kMaxHandles; i++)
				handles += tmp.handles[i].visible ? 1 : 0;
			check(handles == 0, "plus de poignées sous les fenêtres");
			// Mode cinéma : les fenêtres restent où elles sont (avant, elles tournaient avec l'écran de la
			// scène, puis revenaient : l'interface bougeait à chaque scène).
			{
				const SceneState::Panel outside = panel(1);
				in.cinemaOn = in.columnBeside = true;
				in.cinemaYaw = 0.3f;
				in.time += 1.0;
				ui.update(in, o, tmp);
				ui.update(in, o, tmp);
				check(length(panel(1).center - outside.center) < 0.01f && !ui.cineCustom, "mode cinéma : les fenêtres restent à leur place");
				in.cinemaOn = in.columnBeside = false;
				in.time += 1.0;
				ui.update(in, o, tmp);
				check(length(panel(1).center - outside.center) < 0.01f, "après la scène, les fenêtres n'ont pas bougé");
				ui.cineCustom = false;
				ui.update(in, o, tmp);
			}
			// (1.3) Les onglets sur les côtés de l'inventaire : à gauche ouvrir / fermer, à droite ▲ ▼ ou le tri.
			{
				static std::vector<uint8_t> invPix((size_t)176 * 132 * 3, 90);
				in.invRgb = invPix.data();
				in.invSerial = 1;
				ui.resetLayout(in);
				in.holdToMove = false;
				const SceneState::Panel inv0 = panel(1);
				auto findTab = [&](const SceneState::Panel &iv, bool right, bool lower = false) {
					int t = -1;
					float best = lower ? 1e9f : -1e9f;
					for (int k = 0; k < SceneState::kMaxPanels; k++) {
						const SceneState::Panel &b = tmp.panels[k];
						const float x = dot(b.center - iv.center, iv.right), y = dot(b.center - iv.center, iv.up);
						if (!b.visible || b.texW != 512 || (right ? x < iv.halfW : x > -iv.halfW))
							continue;
						if (lower ? y < best : y > best) {
							best = y;
							t = k;
						}
					}
					return t;
				};
				auto click = [&](Vec3 at) {
					aimAt(at);
					ui.update(in, o, tmp);
					in.triggerDown = in.triggerPressed = true;
					ui.update(in, o, tmp);
					in.triggerDown = in.triggerPressed = false;
				};
				check(fabsf(inv0.halfH / inv0.halfW - 22.0f * 1.2f / 176.0f) < 0.01f, "inventaire fermé (1.3) : une seule rangée");
				const int tl = findTab(inv0, false), tdown = findTab(inv0, true, true);
				check(tl >= 0 && tdown >= 0, "inventaire fermé (1.3) : ouvrir à gauche, ▼ à droite");
				// (1.10) Les coins du bloc : autour des onglets, fermé puis ouvert
				auto corners = [&](const SceneState::Panel &iv, const char *what) {
					const float px = 2.0f * iv.halfW / 176.0f;
					bool out1 = true, onTab = false;
					for (int s = -1; s <= 1; s += 2) {
						aimAt(iv.center + iv.right * (s * (iv.halfW + 15.0f * px + 0.008f)) + iv.up * (iv.halfH + 0.008f));
						ui.update(in, o, tmp);
						out1 = out1 && o.hitValid && o.pointerLong && !o.pointerValid && !o.buttonsToGame;
						aimAt(iv.center + iv.right * (s * (iv.halfW + 7.0f * px)) + iv.up * (iv.halfH - 5.0f * px));
						ui.update(in, o, tmp);
						onTab = onTab || o.pointerLong;
					}
					check(out1 && !onTab, what);
				};
				corners(inv0, "coins (1.10) : inventaire fermé, au bord extérieur des onglets, les onglets libres");
				if (tl >= 0 && tdown >= 0) {
					const SceneState::Panel down = tmp.panels[tdown], left = tmp.panels[tl];
					click(down.center);
					ui.update(in, o, tmp);
					// la case du haut à gauche : maintenant celle de la 2e rangée (8)
					aimAt(inv0.center - inv0.right * (inv0.halfW * (1.0f - 11.0f / 88.0f)));
					ui.update(in, o, tmp);
					in.triggerDown = in.triggerPressed = true;
					ui.update(in, o, tmp);
					check(o.invSlot == 8, "inventaire fermé (1.3) : ▼, la rangée suivante (sa première case : 8)");
					in.triggerDown = in.triggerPressed = false;
					ui.update(in, o, tmp);
					click(left.center);
					ui.update(in, o, tmp);
					const SceneState::Panel inv1 = panel(1);
					check(fabsf(inv1.halfH / inv1.halfW - 132.0f * 1.2f / 176.0f) < 0.01f && length(normalize(inv1.center - inv1.up * inv1.halfH - in.anchorPos) - normalize(inv0.center - inv0.up * inv0.halfH - in.anchorPos)) < 0.01f,
					      "onglet de gauche : l'inventaire s'ouvre vers le haut (six rangées)");
					corners(inv1, "coins (1.10) : inventaire ouvert, tout en haut, au bord extérieur des onglets");
					panel(1);
					check(findTab(inv1, true) < 0, "ouvert (1.22) : plus d'onglet de tri");
				}
				for (int cine = 0; cine < 2; cine++) { // (1.10.2) ouvert, l'onglet reste en bas ; il referme, aussi pendant une scène
					const UiFrameInput was = in;
					if (cine) {
						in.cinemaOn = in.columnBeside = true;
						in.curveRadius = length(Vec3{in.screenPos.x - in.anchorPos.x, 0.0f, in.screenPos.z - in.anchorPos.z});
					}
					ui.setInventoryExpanded(true);
					const SceneState::Panel iv = panel(1);
					const int t = findTab(iv, false);
					const bool low = t >= 0 && dot(tmp.panels[t].center - iv.center, iv.up) < -iv.halfH * 0.5f;
					if (t >= 0)
						click(tmp.panels[t].center);
					check(low && !ui.inventoryExpanded(), cine ? "ouvert, en scène (1.10.2) : l'onglet en bas, et il referme" : "ouvert (1.10.2) : l'onglet en bas, et il referme");
					in = was;
					ui.update(in, o, tmp);
				}
				ui.setInventoryExpanded(false);
				{ // (1.15) la ligne de messages est de nouveau dans le bloc ; le clavier d'une sauvegarde, au-dessus du menu au bras
					const SceneState::Panel p0 = panel(0);
					check(fabsf(p0.halfH / p0.halfW - 57.0f * 1.2f / 235.0f) < 0.01f && o.partyBlockLiveLine, "textes (1.15) : la ligne de messages est dans le bloc des personnages");
					aimAt(p0.center + p0.up * (p0.halfH * (1.0f - 22.0f / 57.0f)));
					ui.update(in, o, tmp);
					check(o.pointerValid && fabsf(o.gv * 200.0f - 132.0f) < 1.5f, "textes (1.15) : un clic sur la ligne va à la ligne du jeu");
					const UiFrameInput was = in;
					in.keyboardOpen = in.screenOnWrist = true;
					in.dispW = 0.24f; in.dispH = 0.18f;
					in.screenPos = in.anchorPos + Vec3{-0.15f, -0.25f, -0.35f};
					ui.update(in, o, tmp);
					ui.update(in, o, tmp);
					bool above = false;
					for (const SceneState::Panel &b : tmp.panels)
						if (b.visible && fabsf(b.halfW - 0.24f * 0.65f) < 1e-4f) {
							const Vec3 v = b.center - in.screenPos;
							above = fabsf(dot(v, b.right)) < 0.001f && dot(v, b.up) - b.halfH > 0.09f && dot(v, b.up) - b.halfH < 0.12f;
						}
					check(above, "clavier (1.15) : juste au-dessus du menu au bras");
					in = was;
					ui.update(in, o, tmp);
					ui.update(in, o, tmp);
				}
				{ // (1.10.2) le livre de sorts que le jeu ne montre pas encore : sa place n'arrête pas le pointeur
					auto shownPanels = [&]() {
						ui.update(in, o, tmp);
						int k = 0;
						for (const SceneState::Panel &p : tmp.panels)
							k += p.visible ? 1 : 0;
						return k;
					};
					const int with = shownPanels();
					in.spellsNone = true;
					const int without = shownPanels();
					in.spellsNone = false;
					check(without == with - 1 && shownPanels() == with, "livre de sorts (1.10.2) : absent tant que le jeu ne le montre pas");
				}
				{ // (1.10) Une fenêtre posée regarde les yeux, pas la place du recentrage
					const UiFrameInput was = in;
					in.headPos = in.anchorPos + Vec3{0.10f, 0.25f, 0.05f};
					in.holdToMove = true;
					const SceneState::Panel p0 = panel(1);
					auto facing = [&](const SceneState::Panel &p, Vec3 eye) { return dot(normalize(cross(p.right, p.up)), normalize(eye - p.center)); };
					aimAt(p0.center + p0.right * (p0.halfW * 0.3f));
					ui.update(in, o, tmp);
					in.triggerDown = in.triggerPressed = true;
					ui.update(in, o, tmp);
					in.triggerPressed = false;
					for (int k = 0; k < 40; k++) {
						in.time += 0.02;
						ui.update(in, o, tmp);
					}
					in.triggerDown = false;
					in.time += 0.02;
					ui.update(in, o, tmp);
					const SceneState::Panel p1 = panel(0);
					check(facing(p1, in.headPos) > 0.9999f, "fenêtre posée (1.10) : tournée vers les yeux");
					in.anchorPos = in.anchorPos + Vec3{0.0f, 0.1f, 0.0f};
					const SceneState::Panel p2 = panel(0);
					check(facing(p2, in.anchorPos) > 0.9999f, "recentré (1.10) : tournée de nouveau vers la place du joueur");
					in = was;
					ui.resetLayout(in);
				}
				in.invRgb = nullptr;
			}
			in.holdToMove = false;
			ui.resetLayout(in);
		}
		// 3. Tout est dans le plan de l'écran, au-dessus du plancher
		{
			bool planar = true, above = true;
			for (int i = 0; i < 3; i++) {
				SceneState::Panel p = panel(i);
				// (l'inventaire, collé sous les personnages, est dans leur plan à eux)
				planar = planar && fabsf(p.center.z - in.basePos.z) < (i == 0 ? 0.02f : 0.25f); // (le bloc : dans le plan des personnages)
				above = above && p.center.y - p.halfH > 0.02f;
			}
			SceneState::Panel inv = panel(1);
			check(planar, "les fenêtres sont dans le plan de l'écran");
			check(above, "aucune fenêtre ne descend sous le plancher");
			check(inv.center.y + inv.halfH < in.screenPos.y - in.dispH * 0.5f - 0.10f, "l'inventaire est sous le cadre de l'écran");
		}
		// 4. Bas de l'écran : le rayon de la main arrive bien sur l'écran (rien devant), puis glisse
		//    vers le groupe et l'inventaire sans trou
		{
			aimAt(in.screenPos + Vec3{0.3f, -in.dispH * 0.5f + 0.03f, 0});
			ui.update(in, o, tmp);
			check(o.pointerValid && o.gv * 200 > 110 && o.gv * 200 < 120 && o.gu * 320 > 112 && o.gu * 320 < 288, "bas de l'écran : on vise bien le sol de la vue du donjon");
			SceneState::Panel party = panel(1);
			int valid = 0, total = 0;
			float y0 = in.screenPos.y - in.dispH * 0.5f, y1 = party.center.y + party.halfH;
			for (float y = y0; y >= y1; y -= 0.01f, total++) {
				aimAt({0.3f, y, in.basePos.z});
				ui.update(in, o, tmp);
				valid += (o.pointerValid || o.pointerLong) ? 1 : 0;
			}
			aimAt({0.3f, y1 + 0.02f, in.basePos.z});
			ui.update(in, o, tmp);
			check(valid == total, "entre l'écran et l'inventaire : toujours un retour visuel");
			// Aucune barrette sur le chemin : de l'écran à l'inventaire, à la verticale, on ne survole
			// que l'écran, son cadre et les fenêtres.
			SceneState::Panel inv = panel(1);
			bool clear = true;
			for (float y = y0; y >= inv.center.y - inv.halfH; y -= 0.01f) {
				aimAt({0.3f, y, in.basePos.z});
				in.triggerPressed = in.triggerDown = true;
				ui.update(in, o, tmp);
				clear = clear && !o.grabbed;
				in.triggerPressed = in.triggerDown = false;
				ui.update(in, o, tmp);
			}
			check(clear, "de l'écran à l'inventaire : aucune barrette sur le chemin");
		}
		// 5. Juste à côté d'une fenêtre : le pointeur s'y accroche
		{
			SceneState::Panel col = panel(3);
			aimAt(col.center + col.right * (col.halfW + 0.04f));
			ui.update(in, o, tmp);
			check(o.pointerValid && fabsf(o.gu * 320 - 320) < 2.0f, "juste à droite de la colonne : accroché à son bord");
		}
		// 6. Poignée de l'inventaire : on l'attrape, on la déplace, on la lâche
		{
			int id = kPanelInventory;
			ui.update(in, o, tmp);
			Vec3 handle = tmp.handles[0].center; // (la barrette du bloc, sous l'inventaire)
			UiPlacement before = ui.placement[id];
			aimAt(handle);
			ui.update(in, o, tmp);
			check(o.pointerLong && o.hitValid, "poignée visée : rayon entier jusqu'à la poignée");
			in.triggerDown = in.triggerPressed = true;
			ui.update(in, o, tmp);
			check(o.grabbed && o.dragging && !o.buttonsToGame, "poignée de l'inventaire : prise");
			in.triggerPressed = false;
			aimAt(handle + Vec3{0.25f, 0.10f, 0});
			ui.update(in, o, tmp);
			UiPlacement after = ui.placement[id];
			check(o.dragging && after.a < before.a - 0.03f && after.b > before.b + 0.02f, "la fenêtre suit le doigt (vers la droite et le haut)");
			in.stickX = 1.0f; in.dt = 0.5f;
			ui.update(in, o, tmp);
			check(ui.placement[id].scale > after.scale * 1.2f, "joystick à droite : la fenêtre grandit");
			in.stickX = 0; in.stickY = -1.0f;
			ui.update(in, o, tmp);
			check(ui.placement[id].c > 0.2f, "joystick vers soi : la fenêtre se rapproche");
			in.stickY = 0; in.dt = 0.016f;
			in.triggerDown = false;
			ui.update(in, o, tmp);
			check(o.released && o.layoutChanged && !o.dragging, "poignée lâchée : disposition à mémoriser");
		}
		// 7. Butées : une fenêtre poussée sous le plancher ou dans un mur est ramenée dans la pièce
		{
			ui.placement[kPanelParty] = {0.0f, -1.2f, 2.0f, 0.006f};
			SceneState::Panel p = panel(0);
			check(p.center.y - p.halfH > 0.0f, "fenêtre placée sous le plancher : remontée");
			ui.placement[kPanelSpells] = {1.5f, 0.0f, 5.0f, 0.006f};
			p = panel(2);
			check(p.center.x > -kRoomHalfX + 0.3f, "fenêtre placée dans le mur : ramenée dans la pièce");
			ui.resetLayout(in);
		}
		// 7b. Indépendance : déplacer ou agrandir l'écran ne bouge aucune fenêtre
		{
			Vec3 before[5];
			float size[5];
			for (int i = 0; i < 5; i++) { SceneState::Panel p = panel(i); before[i] = p.center; size[i] = p.halfW; }
			UiFrameInput saved = in;
			in.basePos = in.basePos + Vec3{0.6f, 0.2f, 0.3f};
			in.screenPos = in.screenPos + Vec3{0.6f, 0.2f, 0.3f};
			in.fullW *= 1.5f; in.dispW *= 1.5f; in.dispH *= 1.5f;
			bool same = true;
			for (int i = 0; i < 5; i++) { SceneState::Panel p = panel(i); same = same && length(p.center - before[i]) < 1e-3f && fabsf(p.halfW - size[i]) < 1e-4f; }
			check(same, "écran déplacé et agrandi : les fenêtres ne bougent pas");
			in = saved;
		}
		// 7c. Coins : on attrape un coin, on l'écarte, la fenêtre grandit ; pareil pour l'écran
		{
			// (le bloc : on prend le coin haut gauche de son cadre, derrière le livre de sorts ; tout suit)
			panel(0);
			SceneState::Panel inv = panel(2);
			{
				// (le contour du bloc : du coin haut gauche des personnages au coin bas droit de la colonne ; 0.99 :
				// le livre de sorts, découpé, flotte à gauche hors du cadre)
				const SceneState::Panel col = panel(3), top = panel(1);
				inv = panel(2);
				const Vec3 tl = top.center - top.right * top.halfW + top.up * top.halfH;
				const Vec3 br = col.center + col.right * col.halfW - col.up * col.halfH;
				inv.center = (tl + br) * 0.5f;
				inv.halfW = dot(br - tl, inv.right) * 0.5f;
				inv.halfH = dot(tl - br, inv.up) * 0.5f;
			}
			Vec3 corner = inv.center - inv.right * (inv.halfW + 0.01f) + inv.up * (inv.halfH + 0.01f);
			float scale0 = ui.placement[kPanelSpells].scale;
			aimAt(corner);
			ui.update(in, o, tmp);
			check(o.hitValid && o.pointerLong && !o.pointerValid, "coin du bloc visé : équerre, pas de clic pour le jeu");
			in.triggerDown = in.triggerPressed = true;
			ui.update(in, o, tmp);
			check(o.grabbed && o.dragging && !o.buttonsToGame, "coin du bloc : pris");
			in.triggerPressed = false;
			for (int k = 0; k < 30; k++) {
				aimAt(inv.center + (corner - inv.center) * 1.5f);
				ui.update(in, o, tmp);
			}
			float grown = ui.placement[kPanelSpells].scale / scale0;
			check(grown > 1.2f, "coin écarté : le bloc grandit");
			SceneState::Panel inv2 = panel(1), party2 = panel(0);
			const float gap = length((party2.center + party2.up * party2.halfH) - (inv2.center - inv2.up * inv2.halfH));
			check(gap < 0.03f && fabsf(party2.halfW / inv2.halfW - 1.0f) < 0.01f, "… tout le bloc grandit, l'inventaire reste collé au-dessus des personnages");
			for (int k = 0; k < 60; k++) {
				aimAt(inv.center + (corner - inv.center) * 0.7f);
				ui.update(in, o, tmp);
			}
			check(ui.placement[kPanelSpells].scale < scale0 * grown * 0.9f, "coin rapproché : le bloc rapetisse");
			in.triggerDown = false;
			ui.update(in, o, tmp);
			check(o.released && o.layoutChanged, "coin lâché : disposition à mémoriser");
			ui.resetLayout(in);
			// Écran : coin haut-gauche, sur le cadre
			Vec3 sc = in.screenPos + Vec3{-(in.dispW * 0.5f + 0.095f * in.dispW), in.dispH * 0.5f + 0.095f * in.dispW, 0};
			aimAt(sc);
			ui.update(in, o, tmp);
			check(o.hitValid && !o.pointerValid, "coin du cadre de l'écran visé");
			in.triggerDown = in.triggerPressed = true;
			ui.update(in, o, tmp);
			in.triggerPressed = false;
			aimAt(in.screenPos + (sc - in.screenPos) * 1.2f);
			ui.update(in, o, tmp);
			check(o.screenResizing && o.screenZoom > 1.05f && !o.screenDragging, "coin de l'écran écarté : l'écran grandit");
			in.triggerDown = false;
			ui.update(in, o, tmp);
			// Le coin de l'image elle-même reste au jeu
			aimAt(in.screenPos + Vec3{-(in.dispW * 0.5f - 0.02f), in.dispH * 0.5f - 0.02f, 0});
			ui.update(in, o, tmp);
			check(o.pointerValid && o.buttonsToGame, "coin de l'image du jeu : le clic va au jeu");
		}
		// 8. Poignée de l'écran
		{
			ui.update(in, o, tmp);
			Vec3 handle = tmp.handles[0].center;
			for (int k = 0; k < SceneState::kMaxHandles; k++)
				if (tmp.handles[k].visible && tmp.handles[k].center.y > in.screenPos.y)
					handle = tmp.handles[k].center; // (celle de l'écran, au-dessus)
			aimAt(handle);
			in.triggerDown = in.triggerPressed = true;
			ui.update(in, o, tmp);
			check(o.grabbed && o.screenDragging, "poignée de l'écran : prise");
			in.triggerPressed = false;
			aimAt(handle + Vec3{-0.5f, 0, 0});
			ui.update(in, o, tmp);
			check(o.screenDragging && o.screenCenter.x < in.screenPos.x - 0.3f && fabsf(o.screenCenter.y - in.screenPos.y) < 0.1f, "l'écran suit le doigt vers la gauche");
			in.triggerDown = false;
			ui.update(in, o, tmp);
		}
		// 9. Clavier : la touche « q », puis Maj + « a »
		{
			in.keyboardOpen = true;
			ui.update(in, o, tmp);
			SceneState::Panel kb = tmp.panels[4];
			auto keyPos = [&](float col, float row) {
				return kb.center + kb.right * ((col - 5.5f) / 5.5f * kb.halfW) + kb.up * ((1.0f - 2.0f * row * 40.0f / 200.0f) * kb.halfH);
			};
			auto press = [&](float col, float row) {
				aimAt(keyPos(col, row));
				in.triggerDown = in.triggerPressed = true;
				ui.update(in, o, tmp);
				UiFrameOutput first = o;
				in.triggerDown = in.triggerPressed = false;
				ui.update(in, o, tmp);
				return first;
			};
			UiFrameOutput k = press(0.5f, 1.5f);
			check(k.keyCount == 1 && k.keys[0] == 'q' && k.keyMods[0] == 0 && !k.buttonsToGame, "clavier : touche q");
			press(0.5f, 3.5f);
			k = press(0.5f, 2.5f);
			check(k.keyCount == 1 && k.keys[0] == 'a' && k.keyMods[0] == kUiModShift, "clavier : Maj puis a = A");
			k = press(9.5f, 4.5f);
			check(k.keyCount == 1 && k.keys[0] == 13, "clavier : Entrée");
			k = press(1.5f, 0.5f);
			check(k.keyCount == 1 && k.keys[0] == '2' && k.keyPressed, "clavier : les chiffres en haut, et la touche vibre");
			{ // (1.28.1) la touche part dès l'appui ; la main qui glisse en appuyant ne change pas la lettre
				const bool hold0 = in.holdToMove;
				in.holdToMove = true;
				const Vec3 d0 = in.dir;
				auto keyAt = [&](int col, int row) { aimAt(keyPos((float)col + 0.5f, (float)row + 0.5f)); };
				in.time += 1.0;
				for (int n = 0; n < 10; n++) {
					in.time += 1.0 / 72.0;
					keyAt(2, 1);
					ui.update(in, o, tmp);
				}
				in.time += 1.0 / 72.0;
				keyAt(3, 1); // (la secousse de la gâchette)
				in.triggerDown = in.triggerPressed = true;
				ui.update(in, o, tmp);
				const unsigned got = o.keyCount == 1 ? o.keys[0] : 0;
				in.triggerDown = in.triggerPressed = false;
				ui.update(in, o, tmp);
				check(got == 'e' && o.keyCount == 0, "clavier : la lettre part dès l'appui, celle qu'on visait");
				in.holdToMove = hold0;
				in.dir = d0;
			}
			// Du bout du doigt : traverser la surface tape la touche, une seule fois tant qu'on ne ressort pas
			{
				Vec3 n = cross(kb.right, kb.up);
				if (dot(in.anchorPos - kb.center, n) < 0.0f)
					n = n * -1.0f;
				in.aimValid = false;
				in.pokeValid[0] = true;
				in.poke[0] = keyPos(0.5f, 1.5f) + n * 0.05f;
				ui.update(in, o, tmp);
				check(o.keyCount == 0 && o.pokeHand < 0, "clavier au doigt : à 5 cm, rien");
				in.poke[0] = keyPos(0.5f, 1.5f) - n * 0.003f;
				ui.update(in, o, tmp);
				check(o.keyCount == 1 && o.keys[0] == 'q' && o.pokeHand == 0, "clavier au doigt : la touche q, et la main qui vibre");
				in.poke[0] = keyPos(0.5f, 1.5f) - n * 0.01f;
				ui.update(in, o, tmp);
				check(o.keyCount == 0, "clavier au doigt : pas de répétition sans ressortir");
				in.poke[0] = keyPos(0.5f, 1.5f) + n * 0.04f;
				ui.update(in, o, tmp);
				in.poke[0] = keyPos(0.5f, 1.5f) - n * 0.003f;
				ui.update(in, o, tmp);
				check(o.keyCount == 1 && o.keys[0] == 'q', "clavier au doigt : ressorti, la touche se retape");
				in.pokeValid[0] = false;
				in.aimValid = true;
				ui.update(in, o, tmp);
			}
			in.keyboardOpen = false;
			// Panneau d'aide : visible, et un clic dessus le ferme
			in.helpOpen = true;
			ui.update(in, o, tmp);
			SceneState::Panel help = tmp.panels[4];
			check(help.visible && help.texture != 0, "aide : le panneau est affiché");
			// Un point de l'aide (pixels de son image 640 x 520)
			auto helpAt = [&](float x, float y) {
				return help.center + help.right * ((x / 640.0f * 2.0f - 1.0f) * help.halfW) + help.up * ((1.0f - y / 520.0f * 2.0f) * help.halfH);
			};
			auto clickAt = [&](Vec3 target) {
				aimAt(target);
				in.triggerDown = in.triggerPressed = true;
				ui.update(in, o, tmp);
				UiFrameOutput first = o;
				in.triggerDown = in.triggerPressed = false;
				ui.update(in, o, tmp);
				return first;
			};
			check(clickAt(helpAt(320, 200)).action == kUiActionNone, "aide : un clic sur le texte ne la ferme pas");
			{ // (1.8.3) un bouton appuyé allume sa ligne, une seule, à sa place ; relâché, elle s'éteint
				aimAt(helpAt(320, 200));
				float rows[11] = {0};
				int turned = 0;
				bool each = true, off = true;
				for (int b = 0; b < 11; b++) {
					const uint32_t bit = b < 7 ? 1u << b : 1u << (16 + b - 7);
					in.heldButtons = bit;
					in.time += 0.02;
					ui.update(in, o, tmp);
					const SceneState::Panel &h = tmp.panels[4];
					rows[b] = h.hot[1] + (float)ui.helpPage(); // (1.27.2 : la page tourne d'elle-même)
					turned += ui.helpPage();
					each = each && h.hot[3] > h.hot[1] && h.hot[1] > 0.05f && h.hot[3] < 0.90f && !h.hotOutline;
					in.heldButtons = 0;
					in.time += 0.1;
					ui.update(in, o, tmp);
					each = each && tmp.panels[4].hot[3] > 0.0f; // (un appui bref se voit encore)
					in.time += 0.5;
					ui.update(in, o, tmp);
					off = off && tmp.panels[4].hot[3] == 0.0f;
				}
				check(turned > 0, "aide : un bouton de l'autre page tourne la page");
				for (int a = 0; a < 11; a++)
					for (int b = a + 1; b < 11; b++)
						each = each && rows[a] != rows[b];
				check(each, "aide : chaque bouton appuyé allume sa propre ligne");
				check(off, "aide : relâché, sa ligne s'éteint");
				in.heldButtons = kHeldTrigger; // (tenue avant que la page s'ouvre)
				{ // (1.27) les vraies manettes : une de chaque côté de la page, debout, sans la toucher
				ui.update(in, o, tmp);
				const SceneState::Panel *pg = nullptr;
				for (int i = 0; i < SceneState::kMaxPanels; i++)
					if (tmp.panels[i].visible && tmp.panels[i].texW == 640)
						pg = &tmp.panels[i];
				bool fine = pg && o.controlsShown;
				for (int h = 0; h < 2 && fine; h++) {
					const Vec3 c = transformPoint(o.controls[h].at, {0, 0, 0}), up = transformDir(o.controls[h].at, {0, 0, -0.065f}), side = transformDir(o.controls[h].at, {0.05f, 0, 0});
					fine = dot(c - pg->center, pg->right) * (h == 0 ? -1.0f : 1.0f) - length(side) > pg->halfW && dot(up, pg->up) > 0.0f && dot(side, pg->right) > 0.0f;
				}
				check(fine, "manettes 3D : la gauche à gauche de la page, la droite à droite, debout");
				// (1.28) reconnues : une étiquette par bouton, un fil vers chacun, et ce qu'on enfonce s'allume
				in.controllerKnown[0] = in.controllerKnown[1] = true;
				in.heldButtons = 0;
				in.helpOpen = false; // (elle s'ouvre toujours sur les manettes)
				ui.update(in, o, tmp);
				in.helpOpen = true;
				ui.update(in, o, tmp);
				ui.update(in, o, tmp);
				auto tagPanels = [&]() {
					int k = 0;
					for (int i = 0; i < SceneState::kMaxPanels; i++)
						k += tmp.panels[i].visible && tmp.panels[i].texW == 372 ? 1 : 0;
					return k;
				};
				check(tagPanels() == 2 && o.controls[0].wires == 12 && o.controls[1].wires == 10 && o.controls[0].lit[kPieceLower] == 0.0f, "manettes 3D : leurs étiquettes et leurs fils, rien d'allumé");
				{ // (1.34) plus de fenêtre de texte ; les étiquettes entre les manettes, sans se toucher ; les fils ne se croisent pas
					const SceneState::Panel *bar = nullptr, *tl = nullptr, *tr = nullptr;
					int letters = 0;
					for (int i = 0; i < SceneState::kMaxPanels; i++) {
						const SceneState::Panel &p = tmp.panels[i];
						if (!p.visible)
							continue;
						if (p.texW == 640) bar = &p;
						if (p.texW == 372) (tl ? tr : tl) = &p;
						if (p.texW == 160) letters++;
					}
					check(bar && tl && tr && bar->texH == 132 && letters == 0 && o.controls[0].letters, "manettes : la barre de boutons, deux colonnes d'étiquettes, les lettres");
					if (bar && tl && tr) {
						const Vec3 r = bar->right, u = bar->up;
						const float gap = dot(tr->center - tl->center, r) - tl->halfW - tr->halfW;
						const float below = dot(tl->center - bar->center, u) - tl->halfH - bar->halfH;
						check(gap > 0.0f && below > 0.0f && dot(tr->center - bar->center, u) - tr->halfH > bar->halfH, "manettes : étiquettes et boutons ne se touchent pas");
						bool clear = true;
						for (int h = 0; h < 2; h++) {
							const SceneState::Controller &ct = o.controls[h];
							const Vec3 c = transformPoint(ct.at, {0, 0, 0});
							clear = clear && (h ? dot(c - tr->center, r) - tr->halfW : dot(tl->center - c, r) - tl->halfW) > 0.02f;
							for (int a = 0; a < ct.wires; a += 2)
								for (int b = a + 2; b < ct.wires; b += 2) { // (vus de face : le même ordre aux deux bouts)
									auto cross2 = [&](Vec3 p, Vec3 q, Vec3 s) { return dot(q - p, r) * dot(s - p, u) - dot(q - p, u) * dot(s - p, r); };
									const Vec3 *w1 = ct.wire[a], *w2 = ct.wire[b];
									if (cross2(w1[0], w1[1], w2[0]) * cross2(w1[0], w1[1], w2[1]) < 0.0f && cross2(w2[0], w2[1], w1[0]) * cross2(w2[0], w2[1], w1[1]) < 0.0f) {
										printf("  fils croisés : main %d, %d et %d\n", h, a / 2, b / 2);
										clear = false;
									}
								}
						}
						check(clear, "manettes : aucun fil n'en croise un autre");
						const Mat4 was = o.controls[0].at;
						const Vec3 c = transformPoint(was, {0, 0, 0}), a0 = normalize(transformDir(was, {1, 0, 0}));
						in.time += 1.0;
						{ // (1.37.1) la main ne la tourne pas
							in.triggerDown = in.triggerPressed = true;
							aimAt(c);
							ui.update(in, o, tmp);
							const bool took = o.grabbed;
							in.triggerPressed = false;
							for (int k = 1; k <= 10; k++) {
								aimAt(c + r * (0.03f * (float)k));
								ui.update(in, o, tmp);
							}
							in.triggerDown = false;
							ui.update(in, o, tmp);
							ui.update(in, o, tmp);
							check(took && dot(normalize(transformDir(o.controls[0].at, {1, 0, 0})), a0) > 0.9999f, "manettes : tenue, elle ne suit pas la main");
						}
						{ // (1.37.1) à la gâchette : le joystick droit la bascule de haut en bas ; relâché, elle reste
							const Vec3 y0 = normalize(transformDir(o.controls[0].at, {0, 1, 0}));
							in.triggerDown = in.triggerPressed = true;
							aimAt(c);
							ui.update(in, o, tmp);
							const bool took = o.grabbed && o.dragging;
							in.triggerPressed = false;
							in.stickY = 1.0f;
							for (int k = 0; k < 20; k++)
								ui.update(in, o, tmp);
							in.stickY = 0.0f;
							in.triggerDown = false;
							ui.update(in, o, tmp);
							const Vec3 y1 = normalize(transformDir(o.controls[0].at, {0, 1, 0}));
							ui.update(in, o, tmp);
							check(took && dot(y0, y1) < 0.95f && !o.dragging, "manettes : tenue à la gâchette, le joystick droit la bascule");
						}
						in.helpOpen = false;
						ui.update(in, o, tmp);
						in.helpOpen = true;
						ui.update(in, o, tmp);
						ui.update(in, o, tmp);
						check(dot(normalize(transformDir(o.controls[0].at, {1, 0, 0})), a0) > 0.999f, "manettes : la page rouverte, elle est revenue");
					}
				}
				in.heldButtons = 1u << kSlotX;
				ui.update(in, o, tmp);
				check(o.controls[0].lit[kPieceLower] == 1.0f && o.controls[0].lit[kPieceUpper] == 0.0f && o.controls[1].lit[kPieceLower] == 0.0f, "manettes 3D : X tenu, le bouton X s'allume, lui seul");
				{ // (1.38) ses deux bouts de fil aussi, les autres non
					int lit = 0;
					for (int h = 0; h < 2; h++)
						for (int w = 0; w < o.controls[h].wires; w++)
							lit += o.controls[h].wireLit[w] ? h * 100 + 1 : 0;
					check(lit == 2, "manettes 3D : X tenu, son fil s'allume, lui seul");
				}
				in.stickAt[1][0] = 0.5f;
				in.pull[0] = 0.7f;
				in.squeeze[1] = 1.0f;
				ui.update(in, o, tmp);
				check(o.controls[1].stick[0] == 0.5f && o.controls[0].stick[0] == 0.0f && o.controls[0].press[kPieceTrigger] == 0.7f && o.controls[1].press[kPieceGrip] == 1.0f && o.controls[0].press[kPieceLower] == 1.0f && o.controls[1].press[kPieceLower] == 0.0f, "manettes 3D : le joystick, la gâchette, le grip et les boutons bougent en direct");
				in.stickAt[1][0] = in.pull[0] = in.squeeze[1] = 0.0f;
				in.heldButtons = 0;
				in.controllerKnown[0] = in.controllerKnown[1] = false;
				ui.update(in, o, tmp);
				check(tagPanels() == 0 && o.controls[0].wires == 0, "manettes 3D : non reconnues, sans étiquette");
			}
			in.helpOpen = false;
				ui.update(in, o, tmp);
				in.helpOpen = true;
				ui.update(in, o, tmp);
				check(tmp.panels[4].hot[3] == 0.0f, "aide : la gâchette qui l'ouvre n'allume rien");
				in.heldButtons = 0;
				ui.update(in, o, tmp);
			}
			{ // (1.27.2) deux pages ; le texte garde sa taille, dans les trois langues et les deux sortes de vue
				const int dungeonWas = 1;
				bool size = true;
				ui.setHelpPage(0);
				for (int l : {kLangEnglish, kLangFrench, kLangGerman})
					for (int pg = 0; pg < 2; pg++)
						for (int m = 0; m < 2; m++) {
							ui.setDungeonOption(m);
							ui.setLanguage(l);
							ui.setHelpPage(pg);
							ui.update(in, o, tmp);
							size = size && ui.helpFullSize();
						}
				ui.setDungeonOption(dungeonWas);
				ui.setLanguage(kLangEnglish);
				ui.setHelpPage(0);
				ui.update(in, o, tmp);
				check(size, "aide : le texte garde sa taille, sans rétrécir");
				const int a1 = clickAt(helpAt(398, 486)).action;
				const int p1 = ui.helpPage();
				in.heldButtons = kHeldTrigger;
				ui.update(in, o, tmp);
				in.heldButtons = 0;
				ui.update(in, o, tmp);
				const int p2 = ui.helpPage();
				clickAt(helpAt(398, 486));
				check(a1 == kUiActionNone && p1 == 1 && p2 == 1 && ui.helpPage() == 0, "aide : « Page 2 », puis « Page 1 » ; la gâchette ne tourne pas la page");
				ui.update(in, o, tmp);
			}
			{ // (1.27.1) la liste des astuces : on la lit, rien ne revient en jeu
				const unsigned page0 = tmp.panels[4].texture;
				ui.showTips(0);
				ui.update(in, o, tmp);
				const unsigned list = tmp.panels[4].texture;
				check(list != page0, "aide : la liste des astuces");
				clickAt(helpAt(320, 486));
				ui.update(in, o, tmp);
				check(tmp.panels[4].texture == list, "astuces : la page suivante");
				check(clickAt(helpAt(530, 486)).action == kUiActionCloseHelp, "astuces : fermer (1.38 : avant, retour aux contrôles)");
				in.helpOpen = false;
				ui.update(in, o, tmp);
				in.helpOpen = true;
				ui.update(in, o, tmp);
				ui.update(in, o, tmp);
				check(tmp.panels[4].texture == page0, "astuces fermées : la page des contrôles, à sa prochaine ouverture");
			}
			// Modifier : la fenêtre des boutons
			clickAt(helpAt(86, 486));
			ui.update(in, o, tmp);
			check(tmp.panels[4].texture != help.texture, "aide : Modifier ouvre la fenêtre des boutons");
			{ // (1.5.4) le profil « Classique », tel que le disent les README et le wiki (Commandes)
				const uint8_t *m = ui.buttonMap();
				check(m[kSlotA] == kFnAttack && m[kSlotB] == kFnMagic && m[kSlotX] == kFnNextSpell && m[kSlotY] == kFnStore &&
				          m[kSlotGrip] == kFnNextChar && m[kSlotL3] == kFnView && m[kSlotR3] == kFnRecenter,
				      "boutons : Classique = A attaque, B magie, X sort suivant, Y clic droit, poignées personnage, L3 vue, R3 recentrer (comme la doc)");
			}
			const uint8_t before = ui.buttonMap()[kSlotY];
			{ // (1.31) la ligne de Y : sa liste s'ouvre, toutes les actions ; ailleurs elle se referme, dessus elle choisit
				const int top = 84, kDropRowH = 30, want = (before + 1) % kFnCount;
				clickAt(helpAt(500, 100 + 3 * 40 + 20));
				const bool opened = ui.buttonMap()[kSlotY] == before;
				clickAt(helpAt(100, 300));
				const bool closed = ui.buttonMap()[kSlotY] == before;
				clickAt(helpAt(500, 100 + 3 * 40 + 20));
				ui.update(in, o, tmp);
				clickAt(helpAt(460, (float)(top + 4 + want * kDropRowH + kDropRowH / 2)));
				check(opened && closed && ui.buttonMap()[kSlotY] == want, "boutons : la liste de Y s'ouvre, se referme à côté, et choisit l'action (aussitôt)");
				check(top >= 42 && top + kFnCount * kDropRowH + 8 <= 520, "boutons : la liste tient dans la page");
				ui.update(in, o, tmp);
			}
			UiFrameOutput sn = clickAt(helpAt(240, 458)); // Nouveau profil
			check(sn.action == kUiActionOpenKeyboard, "boutons : Nouveau profil ouvre le clavier");
			in.keyboardOpen = true;
			ui.update(in, o, tmp);
			press(0.5f, 1.5f); // q
			UiFrameOutput enk = press(9.5f, 4.5f); // Entrée
			check(enk.action == kUiActionCloseKeyboard && enk.keyCount == 0 && enk.layoutChanged, "boutons : le nom tapé, Entrée enregistre le profil");
			in.keyboardOpen = false;
			ui.update(in, o, tmp);
			const std::string saved = ui.profilesText();
			check(saved.find("profil ") != std::string::npos && saved.find(" q\n") != std::string::npos && saved.find("profilactif q") != std::string::npos, "boutons : le profil « q » est enregistré et choisi");
			clickAt(helpAt(394, 458)); // Supprimer
			check(ui.profilesText() == "profilactif \n" && ui.buttonMap()[kSlotY] == before, "boutons : Supprimer, retour à Classique");
			clickAt(helpAt(550, 458)); // Retour
			check(clickAt(helpAt(554, 486)).action == kUiActionCloseHelp, "aide : Fermer");
			in.helpOpen = false;
			{ // (1.9) La note d'une astuce : affichée, visée elle prend le clic et se ferme ; rien ne va au jeu
				ui.update(in, o, tmp);
				auto tipPanel = [&]() -> const SceneState::Panel * {
					for (const SceneState::Panel &p : tmp.panels)
						if (p.visible && p.texW == 440)
							return &p;
					return nullptr;
				};
				check(!tipPanel(), "astuces : aucune note sans astuce");
				bool all = true, takes = true;
				for (int t = 0; t < kTipCount; t++) {
					if (Tips::retired(t))
						continue;
					in.tipId = t;
					in.aimValid = false;
					ui.update(in, o, tmp);
					const SceneState::Panel *p = tipPanel();
					all = all && p && p->texture;
					if (!p)
						continue;
					in.aimValid = true;
					UiFrameOutput c = clickAt(p->center);
					takes = takes && c.tipClosed && !c.buttonsToGame && !c.pointerValid && !c.pressPending;
				}
				check(all, "astuces : chaque note s'affiche");
				check(takes, "astuces : visée, la gâchette la ferme, et rien d'autre");
				in.tipId = -1;
				ui.update(in, o, tmp);
				check(!tipPanel(), "astuces : la note finie disparaît");
			}
			{ // (1.9.3) La fenêtre du menu : dessinée ou pas ; la porte peinte
				std::vector<uint8_t> img((size_t)320 * 200 * 4);
				for (int i = 0; i < 320 * 200; i++)
					for (int k = 0; k < 4; k++)
						img[(size_t)i * 4 + k] = (uint8_t)((i * 37 + (i / 320) * 91) >> k);
				const uint32_t rect = 32u | (89u << 9) | (256u << 16) | (30u << 25);
				check(!menuDrawn(img, 320, 200, rect), "menu : l'image du donjon n'est pas une fenêtre");
				for (int y = 89; y < 149; y++)
					for (int x = 32; x < 288; x++)
						memset(&img[((size_t)y * 320 + x) * 4], y == 89 || x == 32 ? 200 : 90, 4);
				check(menuDrawn(img, 320, 200, rect), "menu : la fenêtre dessinée est reconnue");
				// (1.12.2) la même découpe pour le mur fixe et pour la vue en direct
				static DungeonTextures dt;
				for (int c = 0; c < 128; c++)
					dt.planeColFoot[9][c] = c < 28 || c >= 100 ? 96 : 81;
				const std::vector<FootBand> bands = footBands(dt, 9, 0, 128);
				check(bands.size() == 3 && bands[1].x0 == 28 && bands[1].x1 == 100 && fabsf(bands[1].foot * 128.0f - 81.0f) < 0.01f && bands[2].x1 == 128, "porte peinte : ses colonnes et son pied");
			}
			{ // (1.12.1) Un mur de côté cliqué, puis le retour : aussi quand la première touche s'est perdue
				bool good = true;
				for (int side = -1; side <= 1; side += 2)
					for (int start = 0; start < 4; start++) {
						int dir = start;
						float facing = 2.0f;
						const float front = 2.0f;
						auto turn = [&](int s) { dir = (dir + s) & 3; facing -= (float)s * 1.5707963f; }; // (dungeon_view.cpp)
						good = good && quartersToFront(facing, front) == 0;
						turn(side);
						for (int k = 0; k < 3; k++) { // (deux perdues)
							const int back = quartersToFront(facing, front);
							good = good && back == -side;
							if (k == 2)
								turn(back);
						}
						good = good && dir == start && quartersToFront(facing, front) == 0;
					}
				check(good, "boussole (1.12.1) : après un mur de côté, le groupe revient droit devant");
			}
			{ // (1.9) La règle des astuces (tips.h), sans dessin
				LevelSnapshot lv;
				lv.block = 16 * 32 + 16;
				lv.spellCount = 1;
				for (int i = 0; i < 2; i++) {
					lv.charHp[i] = lv.charHpMax[i] = 30;
					lv.charMp[i] = lv.charMpMax[i] = 20;
				}
				TipInputs ti;
				ti.calm = ti.attackButton = ti.charButton = ti.magicButton = ti.zzzShown = ti.floppyShown = true;
				ti.characters = 1;
				Tips tips;
				tips.setSeenMask(1u << kTipComfort); // (elle a son essai, plus bas)
				auto run = [&](double sec) { // (72 images par seconde) ; la première garde les gestes et la fermeture
					for (int k = 0, n = (int)(sec * 72.0); k < n; k++) {
						ti.now += 1.0 / 72.0;
						tips.update(ti, lv);
						ti.gestures = 0;
						ti.closed = ti.foughtNow = false;
					}
				};
				run(3.0);
				check(tips.shown() == -1, "astuces : pas de note dès l'arrivée");
				run(2.0);
				check(tips.shown() == kTipFloppy, "astuces : dans le donjon, la disquette");
				run(600.0);
				check(tips.shown() == kTipFloppy, "astuces : dix minutes après, elle est toujours là");
				ti.calm = false;
				run(0.1);
				check(tips.shown() == -1, "astuces : une scène commence, la note se cache");
				ti.calm = true;
				run(2.0);
				check(tips.shown() == kTipFloppy, "astuces : la scène finie, elle revient");
				ti.foughtNow = true;
				run(0.1);
				check(tips.shown() == -1, "astuces : un combat, la disquette attend");
				run(4.5);
				check(tips.shown() == kTipAttack, "astuces : au combat, le bouton d'attaque");
				ti.foughtNow = true;
				ti.gestures = 1u << kTipAttack;
				run(0.2);
				check(tips.shown() == -1 && (tips.seenMask() & (1u << kTipAttack)), "astuces : l'attaque faite, la note part");
				run(4.0);
				check(tips.shown() == -1, "astuces : un répit entre deux notes");
				ti.foughtNow = true;
				run(2.0);
				check(tips.shown() == kTipSpell, "astuces : seul, pas un mot des poignées ; les sorts ensuite");
				ti.gestures = 1u << kTipSpell;
				run(0.1);
				check(tips.shown() == kTipSpell, "astuces : le geste fait tout de suite, elle reste le temps d'être lue");
				run(2.5);
				check(tips.shown() == -1, "astuces : puis elle part");
				run(12.0);
				check(tips.shown() == -1 && (tips.seenMask() & (1u << kTipFloppy)), "astuces (1.12.2) : le combat fini, la disquette, déjà lue, ne revient pas");
				ti.closed = true;
				run(0.1);
				check(tips.shown() == -1 && (tips.seenMask() & (1u << kTipFloppy)), "astuces : fermée de la gâchette, elle ne revient plus");
				lv.charHp[0] = 14;
				lv.sprites.resize(1);
				lv.sprites[0].x = 18 << 8;
				lv.sprites[0].y = 16 << 8;
				run(30.0);
				check(tips.shown() == kTipRest, "astuces : la barre au jaune, un monstre dans les parages : le repos");
				lv.sprites.clear();
				ti.zzzShown = false;
				run(2.0);
				check(tips.shown() == -1, "astuces : le ZZZ absent de l'écran, pas un mot dessus");
				lv.charHp[0] = 30;
				ti.invRow = 1;
				for (int i = 8; i < 15; i++)
					lv.invUsed[i] = 1;
				run(3.0);
				check(tips.shown() == -1, "astuces : la rangée pas tout à fait pleine : rien");
				lv.invUsed[15] = 1;
				run(3.0);
				check(tips.shown() == kTipInventory, "astuces : la rangée visible pleine : l'inventaire");
				// (1.9.2)
				Tips t2;
				auto run2 = [&](double sec) {
					for (int k = 0, n = (int)(sec * 72.0); k < n; k++) {
						ti.now += 1.0 / 72.0;
						t2.update(ti, lv);
						ti.gestures = 0;
						ti.closed = ti.foughtNow = false;
					}
				};
				const int invRowWas = ti.invRow;
				ti.invRow = -1;
				ti.floppyShown = false;
				run2(20.0);
				check(t2.shown() == kTipComfort, "astuces : les réglages de confort");
				t2.setSeenMask(1u << kTipComfort);
				ti.closed = true;
				run2(8.0);
				ti.foughtNow = true;
				ti.gestures = 1u << kTipAttack; // (l'appui déjà parti dans la mêlée)
				run2(0.5);
				check(t2.shown() == kTipAttack && t2.freezes(), "astuces : Aux armes, le jeu attend");
				run2(30.0);
				check(t2.shown() == kTipAttack && t2.freezes(), "astuces : ... aussi longtemps qu'il faut");
				ti.gestures = 1u << kTipAttack;
				run2(0.05);
				check(t2.shown() == -1 && !t2.freezes(), "astuces : l'attaque, et le jeu reprend aussitôt");
				run2(5.2);
				ti.foughtNow = true;
				run2(1.0);
				check(t2.shown() == kTipSpell && !t2.freezes(), "astuces : les sorts, sans figer le jeu");
				run2(60.0);
				check(t2.shown() == kTipSpell, "astuces : les sorts restent après le combat");
				ti.closed = true;
				run2(8.0);
				lv.itemInHand = 1;
				lv.handUsable = true;
				run2(3.0);
				check(t2.shown() == kTipPotion, "astuces : l'aloès en main");
				lv.itemInHand = 0;
				run2(8.0);
				lv.itemInHand = 1;
				run2(3.0);
				check(t2.shown() == -1, "astuces : rangé puis repris, elle ne revient pas");
				lv.itemInHand = 0;
				lv.charMp[0] = 0;
				ti.zzzShown = true;
				run2(3.0);
				check(t2.shown() == -1, "astuces : la magie vide seule ne parle pas du repos");
				lv.charHp[0] = 14;
				run2(3.0);
				check(t2.shown() == kTipRest, "astuces : sous la moitié de la vie, le repos");
				ti.gestures = 1u << kTipRest;
				run2(9.0);
				{ // (1.18) au rouge en plein combat : fuir ; pas hors du combat
					Tips t4;
					TipInputs fi = ti;
					fi.gestures = 0;
					fi.zzzShown = false;
					fi.floppyShown = false;
					LevelSnapshot fl = lv;
					fl.charHp[0] = 5;
					t4.setSeenMask(~(1u << kTipFlee));
					auto run4 = [&](double secs, bool hits) {
						for (double e = fi.now + secs; fi.now < e; fi.now += 0.05) {
							fi.foughtNow = hits;
							t4.update(fi, fl);
						}
					};
					run4(3.0, false);
					check(t4.shown() == -1, "astuces (1.18) : au rouge sans combat, rien sur la fuite");
					run4(3.0, true);
					check(t4.shown() == kTipFlee, "astuces (1.18) : au rouge en plein combat, fuir est permis");
				}
				check(Tips::retired(kTipSort), "astuces (1.22) : la note du tri est retirée");
				run2(8.0);
				ti.lanternIconShown = ti.atlasIconShown = true;
				lv.partyHas = 4;
				run2(3.0);
				check(t2.shown() == kTipLantern, "astuces : la lanterne");
				ti.lanternIconShown = ti.atlasIconShown = false;
				lv.charHp[0] = 30;
				lv.charMp[0] = 20;
				ti.zzzShown = false;
				ti.floppyShown = true;
				ti.invRow = invRowWas;
				Tips again; // (l'application relancée : les vues le restent)
				again.setSeenMask(tips.seenMask() | (1u << kTipInventory) | (1u << kTipComfort));
				for (int k = 0; k < 720; k++) {
					ti.now += 1.0 / 72.0;
					again.update(ti, lv);
				}
				check(again.shown() == -1, "astuces : vues, elles ne reviennent pas au lancement suivant");
				again.reset();
				for (int k = 0; k < 720; k++) {
					ti.now += 1.0 / 72.0;
					again.update(ti, lv);
				}
				check(again.shown() == kTipFloppy && again.takeChanged(), "astuces : « Revoir les astuces » les remet");
			}
			{ // (1.11) Les notes du manuel : la porte, la forêt, Timothy, à terre, dans le dos, le menu, la carte
				LevelSnapshot lv;
				lv.block = 16 * 32 + 16;
				for (int i = 0; i < 2; i++) {
					lv.charHp[i] = lv.charHpMax[i] = 30;
					lv.charMp[i] = lv.charMpMax[i] = 20;
				}
				TipInputs ti;
				ti.calm = ti.attackButton = ti.charButton = ti.magicButton = ti.zzzShown = ti.floppyShown = true;
				ti.characters = 1;
				Tips t3;
				auto run3 = [&](double sec) {
					for (int k = 0, n = (int)(sec * 72.0); k < n; k++) {
						ti.now += 1.0 / 72.0;
						t3.update(ti, lv);
						ti.gestures = 0;
						ti.closed = ti.foughtNow = ti.hitBehind = false;
					}
				};
				ti.calm = false;
				ti.menuOpen = true;
				run3(1.0);
				check(t3.shown() == kTipMenuWin && !t3.freezes(), "astuces (1.11) : le menu ouvert la première fois, ses coins");
				ti.menuOpen = false;
				ti.calm = true;
				run3(0.5);
				check(t3.shown() == -1, "astuces (1.11) : le menu refermé trop tôt, elle se cache");
				ti.calm = false;
				ti.menuOpen = true;
				run3(8.0);
				ti.menuOpen = false;
				ti.calm = true;
				run3(3.0);
				check(!(t3.seenMask() & (1u << kTipMenuWin)), "astuces (1.12.2) : placer les fenêtres, seul un clic la ferme");
				ti.calm = false;
				ti.menuOpen = true;
				run3(3.0);
				check(t3.shown() == kTipMenuWin, "astuces (1.12.2) : ... elle revient avec le menu");
				ti.closed = true;
				run3(0.1);
				ti.menuOpen = false;
				ti.calm = true;
				check((t3.seenMask() & (1u << kTipMenuWin)) != 0, "astuces (1.12.2) : cliquée, vue");
				run3(12.0);
				check(t3.shown() == kTipFloppy, "astuces (1.11) : ensuite la disquette");
				ti.lanternIconShown = true;
				lv.partyHas = 4;
				run3(5.0);
				check(t3.shown() == kTipLantern, "astuces (1.11) : la lanterne passe devant la disquette");
				run3(2.0);
				ti.lanternIconShown = false;
				run3(2.0);
				check((t3.seenMask() & (1u << kTipLantern)) && t3.shown() != kTipLantern, "astuces (1.12.2) : son moment passé sans la fermer, lue");
				ti.lanternIconShown = true;
				run3(9.0);
				check(t3.shown() != kTipLantern && t3.shown() != kTipFloppy, "astuces (1.12.2) : elle ne revient pas ; la disquette, lue avant, non plus");
				ti.lanternIconShown = false;
				lv.partyHas = 0;
				ti.closed = true;
				run3(6.0);
				lv.partyHas = 1; // (1.14.1) la boussole : plus de note
				ti.atlasIconShown = true;
				run3(9.0);
				check(t3.shown() == -1, "astuces (1.14.1) : la boussole, rien (elle n'est pas dans le manuel)");
				lv.partyHas = 0;
				ti.atlasIconShown = false;
				ti.characters = 2;
				run3(3.0);
				check(t3.shown() == kTipGrips, "astuces (1.11) : Timothy arrive, changer de personnage, sans combat");
				ti.foughtNow = ti.hitBehind = true;
				run3(0.5);
				check(t3.shown() == kTipBehind && t3.freezes(), "astuces (1.11) : un coup dans le dos, tout de suite, le jeu attend");
				run3(60.0);
				check(t3.shown() == kTipBehind, "astuces (1.11) : ... aussi longtemps qu'il faut");
				ti.closed = true;
				run3(0.1);
				check(t3.shown() != kTipBehind && !t3.freezes(), "astuces (1.11) : fermée, le jeu reprend");
				lv.charHp[1] = 0;
				run3(8.0);
				check(t3.shown() == kTipFallen && t3.freezes(), "astuces (1.11) : un personnage à terre, le jeu attend");
				ti.gestures = 1u << kTipAttack;
				run3(0.1);
				check(t3.shown() != kTipFallen, "astuces (1.11) : le bouton d'attaque la ferme aussi");
				lv.charHp[0] = 0;
				Tips t4;
				t4.setSeenMask(~(1u << kTipFallen));
				for (int k = 0; k < 720; k++) {
					ti.now += 1.0 / 72.0;
					t4.update(ti, lv);
				}
				check(t4.shown() == -1, "astuces (1.11) : tout le groupe à terre, c'est la défaite : rien");
				ti.calm = false;
				ti.mapOpen = ti.mapCalm = true;
				lv.charHp[0] = lv.charHp[1] = 30;
				Tips t5;
				for (int k = 0; k < 144; k++) {
					ti.now += 1.0 / 72.0;
					t5.update(ti, lv);
				}
				check(t5.shown() == kTipAtlasUse, "astuces (1.11) : la carte ouverte, la lire");
			}
			// Premier lancement : la fenêtre du choix de la vue, deux boutons.
			in.chooserOpen = true;
			ui.update(in, o, tmp);
			SceneState::Panel ch = tmp.panels[4];
			check(ch.visible && ch.texture != 0 && ch.texture != help.texture, "choix de la vue : la fenêtre est affichée");
			auto pressAt = [&](float px, float py) {
				aimAt(ch.center + ch.right * ((px / 640.0f * 2.0f - 1.0f) * ch.halfW) + ch.up * ((1.0f - py / 772.0f * 2.0f) * ch.halfH));
				in.triggerDown = in.triggerPressed = true;
				ui.update(in, o, tmp);
				UiFrameOutput r = o;
				in.triggerDown = in.triggerPressed = false;
				ui.update(in, o, tmp);
				return r;
			};
			// (1.21) Un mode se choisit sans fermer la fenêtre ; « Confirmer », en bas, l'applique.
			check(pressAt(160, 200).action == kUiActionNone && pressAt(320, 733).action == kUiActionChooseClassic, "choix de la vue : classique, puis confirmer");
			check(pressAt(320, 200).action == kUiActionNone && pressAt(320, 733).action == kUiActionChooseMixed, "choix de la vue : réalité mixte, puis confirmer");
			check(pressAt(520, 200).action == kUiActionNone && pressAt(320, 733).action == kUiActionChooseImmersive, "choix de la vue : immersif, puis confirmer");
			UiFrameOutput fr = pressAt(320, 358), de = pressAt(522, 358), en = pressAt(118, 358);
			check(fr.action == kUiActionChooseLanguage && fr.language == kLangFrench && de.language == kLangGerman && en.language == kLangEnglish,
			      "choix de la vue : les trois boutons de langue");
			const UiFrameOutput s1 = pressAt(470, 471), s0 = pressAt(570, 471), t0 = pressAt(570, 435);
			check(s1.action == kUiActionChooseSubtitles && s1.subtitlesOn && s0.action == kUiActionChooseSubtitles && !s0.subtitlesOn && t0.action == kUiActionChooseTips && !t0.tipsOn,
			      "choix de la vue : les sous-titres, oui ou non, et les notes d'aide");
			UiFrameOutput none = pressAt(320, 505);
			check(none.action == kUiActionNone && !none.buttonsToGame, "choix de la vue : à côté des boutons, rien");
			in.chooserOpen = false;
			in.triggerDown = in.triggerPressed = false;
			in.helpOpen = false;
			// Menu du poignet : l'engrenage n'apparaît que si l'on regarde la main gauche
			in.wristValid = true;
			in.wristPos = {-0.20f, 0.90f, -0.30f};
			in.wristRot = {0.0f, 0.0f, -0.70710678f, 0.70710678f}; // la main tournée : le dessus vers le haut
			in.headPos = seat;
			in.headDir = {0, 0, -1};
			ui.update(in, o, tmp);
			int shown = 0;
			for (int i = 0; i < SceneState::kMaxPanels; i++) shown += tmp.panels[i].visible ? 1 : 0;
			// Premier lancement : une invitation sous le regard, tant que le menu n'a jamais été ouvert
			in.gearHint = true;
			ui.update(in, o, tmp);
			int withHint = 0;
			for (int i = 0; i < SceneState::kMaxPanels; i++) withHint += tmp.panels[i].visible ? 1 : 0;
			check(withHint == shown + 1, "premier lancement : l'invitation à regarder la main gauche est affichée");
			// (1.21) Le mode pas encore choisi : même au grand écran, l'engrenage est au bras, et ouvre le choix
			{
				UiFrameInput pi = in;
				ui.setDungeonOption(0);
				ui.setVrState(0, 0);
				auto gearAction = [&](bool pending) {
					pi.modePending = pending;
					pi.triggerDown = pi.triggerPressed = false;
					ui.update(pi, o, tmp);
					pi.aimValid = true;
					pi.tip = pi.headPos;
					pi.dir = normalize(pi.wristPos + rotate(pi.wristRot, wristSlotOffset(true, 1.0f)) - pi.tip);
					pi.triggerDown = pi.triggerPressed = true;
					ui.update(pi, o, tmp);
					const int a = (int)o.action;
					pi.triggerDown = pi.triggerPressed = false;
					ui.update(pi, o, tmp);
					return a;
				};
				check(gearAction(true) == kUiActionOpenChooser, "premier lancement (1.21) : au grand écran, l'engrenage du bras ouvre le choix du mode");
				check(gearAction(false) != kUiActionOpenChooser, "premier lancement (1.21) : le mode choisi, plus rien au bras au grand écran");
				ui.setVrState(0, 1);
				ui.setDungeonOption(1);
				ui.update(in, o, tmp);
			}
			// La paume droite tournée vers soi et regardée : le repos (ZZZ) ; un clic de la main gauche
			{
				UiFrameInput pi = in;
				pi.gearHint = false;
				pi.wristValid = false;
				ui.setMapClassic(true); // (0.96 : sans les icônes des poignets, la boussole et la bourse à droite)
				// (une image du jeu sans le bouton de repos, comme dans l'introduction : pas de ZZZ). (0.98 : le
				// ZZZ est sur le poignet de l'engrenage, le gauche d'un droitier, au plus près de la main.)
				static std::vector<uint8_t> zf((size_t)320 * 200 * 4, 60);
				pi.gameRgba = zf.data();
				pi.gameW = 320;
				pi.gameH = 200;
				pi.wristValid = true;
				pi.wristPos = {-0.20f, 0.90f, -0.30f};
				pi.wristRot = {0.0f, 0.0f, -0.70710678f, 0.70710678f}; // le dessus de la main vers le haut
				const Vec3 zc = pi.wristPos + rotate(pi.wristRot, wristSlotOffset(true, 0.0f));
				pi.headDir = normalize(zc - pi.headPos);
				ui.update(pi, o, tmp);
				int intro = 0;
				for (int i = 0; i < SceneState::kMaxPanels; i++) intro += tmp.panels[i].visible ? 1 : 0;
				// (le bouton de repos du jeu : des lettres jaunes sur son fond rose)
				for (int y = 180; y < 200; y++)
					for (int x = 33; x < 53; x++) {
						uint8_t *q = &zf[((size_t)y * 320 + x) * 4];
						q[0] = 150; q[1] = 75; q[2] = 68;
					}
				for (int y = 184; y < 196; y++)
					for (int x = 38; x < 52; x++)
						if ((x + y) % 3 == 0) {
							uint8_t *q = &zf[((size_t)y * 320 + x) * 4];
							q[0] = 230; q[1] = 160; q[2] = 50;
						}
				ui.update(pi, o, tmp);
				int withPalm = 0;
				for (int i = 0; i < SceneState::kMaxPanels; i++) withPalm += tmp.panels[i].visible ? 1 : 0;
				check(withPalm == intro + 1, "pas de bouton de repos dans l'image du jeu : pas de ZZZ (avec : le ZZZ)");
				pi.wristRot = {0, 0, 0, 1};
				pi.headDir = normalize(pi.wristPos + rotate(pi.wristRot, wristButtonOffset(true)) - pi.headPos);
				ui.update(pi, o, tmp);
				ui.update(pi, o, tmp);
				int restingPalm = 0;
				for (int i = 0; i < SceneState::kMaxPanels; i++) restingPalm += tmp.panels[i].visible ? 1 : 0;
				check(restingPalm == withPalm, "poignet gauche (0.98 : ZZZ) : toujours au poignet, main tournée ou non");
				pi.wristRot = {0.0f, 0.0f, -0.70710678f, 0.70710678f};
				pi.headDir = normalize(zc - pi.headPos);
				ui.update(pi, o, tmp);
				pi.tip = {0.20f, 0.95f, -0.30f};
				pi.dir = normalize(zc - pi.tip);
				pi.triggerDown = pi.triggerPressed = true;
				ui.update(pi, o, tmp);
				check(o.restClick && !o.buttonsToGame, "poignet gauche (0.98) : un clic sur le ZZZ, le repos du jeu");
				pi.triggerDown = pi.triggerPressed = false;
				// (0.98) La carte flottante : la bande de pierre (boussole, atlas, lanterne, bourse) sur la main droite.
				ui.setMapClassic(false);
				pi.palmValid = true;
				pi.palmPos = {0.20f, 0.90f, -0.30f};
				pi.palmRot = {0, 0, 0, 1};
				ui.update(pi, o, tmp);
				int withIcons = 0;
				for (int i = 0; i < SceneState::kMaxPanels; i++) withIcons += tmp.panels[i].visible ? 1 : 0;
				pi.palmValid = false;
				ui.update(pi, o, tmp);
				int iconsGone = 0;
				for (int i = 0; i < SceneState::kMaxPanels; i++) iconsGone += tmp.panels[i].visible ? 1 : 0;
				check(withIcons == iconsGone + 1, "poignet droit (0.98) : la bande de pierre des icônes");
				pi.wristValid = false;
				ui.setMapClassic(true);
				ui.update(pi, o, tmp);
			}
			// (1.6) La bande des icônes lue entre-temps (l'image du jeu des essais du poignet) : avec la carte
			// classique aussi, les icônes de la colonne passent sur le bras. Le compte de référence, refait.
			{
				UiFrameInput base = in;
				base.gearHint = false;
				ui.update(base, o, tmp);
				shown = 0;
				for (int i = 0; i < SceneState::kMaxPanels; i++) shown += tmp.panels[i].visible ? 1 : 0;
				check(!tmp.panels[kPanelColumn].visible, "carte classique (1.6) : les icônes de la colonne sur le bras, plus dans l'interface");
			}
			// La main posée (tenue comme au repos, assis) : regardée, pas de disquette
			{
				UiFrameInput rest = in;
				rest.wristRot = {0, 0, 0, 1};
				rest.headDir = normalize(rest.wristPos + rotate(rest.wristRot, wristButtonOffset(true)) - rest.headPos);
				rest.gearHint = false;
				ui.update(rest, o, tmp);
				int restShown = 0;
				for (int i = 0; i < SceneState::kMaxPanels; i++) restShown += tmp.panels[i].visible ? 1 : 0;
				check(restShown == shown, "montre gauche : toujours au poignet, même la main au repos");
			}
			in.headDir = normalize(in.wristPos + rotate(in.wristRot, wristButtonOffset(true)) - in.headPos);
			ui.update(in, o, tmp);
			int shown2 = 0, gear = -1;
			for (int i = 0; i < SceneState::kMaxPanels; i++)
				if (tmp.panels[i].visible) { shown2++; gear = i; }
			check(shown2 == shown, "montre gauche regardée : l'invitation s'efface");
			Vec3 gearPos = tmp.panels[gear].center;
			in.tip = {0.25f, 0.95f, -0.30f};
			aimAt(gearPos);
			in.triggerDown = in.triggerPressed = true;
			ui.update(in, o, tmp);
			check(o.gearMenuOpened && o.action == kUiActionGameMenu, "poignet : l'engrenage ouvre le menu du jeu (l'invitation ne reviendra plus)");
			{ // (1.27.3) sans partie (l'introduction), le même bouton ouvre les réglages VR : jamais une image à l'origine du monde
				in.triggerDown = in.triggerPressed = false;
				ui.update(in, o, tmp);
				const bool ok0 = in.gearOk;
				in.gearOk = false;
				in.triggerDown = in.triggerPressed = true;
				bool lost = false, there = false;
				for (int n = 0; n < 3; n++) {
					ui.update(in, o, tmp);
					for (const SceneState::Panel &p : tmp.panels) {
						lost = lost || (p.visible && length(p.center) < 0.01f);
						there = there || (p.visible && p.texW == 208 && length(p.center - in.wristPos) < 0.8f);
					}
					in.triggerDown = in.triggerPressed = false;
				}
				check(!lost && there, "réglages VR ouverts au poignet : pas une image devant les yeux avant");
				in.gearOk = ok0;
				ui.closeMenu();
				ui.update(in, o, tmp);
			}
			in.gearHint = false;
			in.triggerDown = in.triggerPressed = false;
			ui.update(in, o, tmp);
			int shown3 = 0;
			for (int i = 0; i < SceneState::kMaxPanels; i++) shown3 += tmp.panels[i].visible ? 1 : 0;
			check(shown3 == shown2, "poignet : l'engrenage n'ouvre pas la fenêtre des réglages VR");
			// La disquette, à côté de l'engrenage (une partie en cours) : une sauvegarde rapide
			{
				UiFrameInput qi = in;
				qi.quickSaveOk = true;
				ui.update(qi, o, tmp);
				int withFloppy = 0, floppy = -1;
				for (int i = 0; i < SceneState::kMaxPanels; i++)
					if (tmp.panels[i].visible) { withFloppy++; if (tmp.panels[i].texW == 64 && length(tmp.panels[i].center - gearPos) > 0.03f) floppy = i; }
				check(withFloppy == shown3 + 1 && floppy >= 0 && length(tmp.panels[floppy].center - gearPos) < 0.08f, "poignet : la disquette juste à côté de l'engrenage");
				if (floppy >= 0) {
					const Vec3 fp = tmp.panels[floppy].center;
					qi.tip = in.tip;
					qi.dir = normalize(fp - qi.tip);
					qi.triggerDown = qi.triggerPressed = true;
					ui.update(qi, o, tmp);
					const bool pressNothing = o.action == kUiActionNone && !o.buttonsToGame;
					qi.triggerPressed = false;
					qi.dt = 0.3f;
					ui.update(qi, o, tmp);
					qi.triggerDown = false;
					ui.update(qi, o, tmp);
					check(pressNothing && o.action == kUiActionQuickSave, "poignet (0.97) : la disquette, un clic court : une sauvegarde rapide au relâchement");
					// Tenue 2 s : le chargement rapide, une seule fois ; le relâchement ensuite ne sauve pas.
					qi.triggerDown = qi.triggerPressed = true;
					ui.update(qi, o, tmp);
					qi.triggerPressed = false;
					qi.dt = 0.5f;
					int loads = 0;
					float hold = 0.0f;
					for (int k = 0; k < 6; k++) {
						ui.update(qi, o, tmp);
						loads += o.action == kUiActionQuickLoad ? 1 : 0;
						hold = fmaxf(hold, o.floppyHold);
					}
					qi.triggerDown = false;
					ui.update(qi, o, tmp);
					check(loads == 1 && hold > 0.9f && o.action == kUiActionNone, "poignet (0.97) : la disquette tenue 2 s, le chargement rapide (une fois)");
					qi.dt = in.dt;
				}
				{ // (1.21.1) Après un chargement, la flèche prend la place de la plume, sans bouton de plus
					const Vec3 fp = floppy >= 0 ? tmp.panels[floppy].center : gearPos;
					qi.undoButton = true;
					qi.triggerDown = qi.triggerPressed = false;
					ui.update(qi, o, tmp);
					int n = 0, at = 0;
					for (int i = 0; i < SceneState::kMaxPanels; i++)
						if (tmp.panels[i].visible) { n++; at += length(tmp.panels[i].center - fp) < 0.002f; }
					qi.dir = normalize(fp - qi.tip);
					qi.triggerDown = qi.triggerPressed = true;
					ui.update(qi, o, tmp);
					check(n == withFloppy && at == 1 && o.action == kUiActionUndoLoad, "poignet (1.21.1) : la flèche à la place de la plume : elle annule le chargement");
					qi.undoButton = qi.triggerDown = qi.triggerPressed = false;
					ui.update(qi, o, tmp);
				}
				qi.quickSaveOk = false;
				ui.update(qi, o, tmp);
			}
			// « Réglages VR » choisi dans le menu du jeu : (0.96) la fenêtre s'ouvre au-dessus du poignet gauche
			in.headDir = {0, 0, -1};
			ui.openMenu();
			ui.update(in, o, tmp);
			int shown4 = 0, menu = -1;
			for (int i = 0; i < SceneState::kMaxPanels; i++)
				if (tmp.panels[i].visible) { shown4++; if (tmp.panels[i].texW == kMenuW / 2) menu = i; }
			SceneState::Panel m = tmp.panels[menu >= 0 ? menu : 0];
			const Vec3 wb = wristCuffPoint(in.wristPos, in.wristRot);
			check(menu >= 0 && shown4 >= shown + 1 && m.center.y > wb.y + 0.02f && length(m.center - wb) < 0.5f, "réglages VR (0.96) : la fenêtre s'ouvre au-dessus du poignet gauche");
			// (1.2) Son bord du bas à la hauteur réglée au-dessus de la manchette ; une tige dessous.
			check(fabsf((m.center.y - m.halfH) - (wb.y + kWristCuffTop + ui.wristMenuLift())) < 0.002f, "poignet (1.2) : le menu à la hauteur de sa tige");
			// (1.4) Plus de tige : la gâchette tenue sur le menu (son titre), la main levée de 5 cm : il monte.
			{
				UiFrameInput li = in;
				const Vec3 at = m.center + m.up * (m.halfH * 0.92f);
				li.dir = normalize(at - li.tip);
				const float lift0 = ui.wristMenuLift();
				li.triggerDown = li.triggerPressed = true;
				ui.update(li, o, tmp);
				li.triggerPressed = false;
				for (int k = 1; k <= 5; k++) {
					li.tip.y += 0.01f;
					ui.update(li, o, tmp);
				}
				li.triggerDown = false;
				ui.update(li, o, tmp);
				check(ui.wristMenuLift() > lift0 + 0.02f && ui.wristMenuLift() < lift0 + 0.07f, "poignet (1.4) : la gâchette tenue sur le menu, la main levée : il monte");
				ui.setWristMenuLift(lift0);
				ui.update(in, o, tmp);
			}
			int rows = 11; // mode immersif : titre, mode VR, interface, cinéma, avant-partie, carte, confort, manettes, astuces, crédits, fermer
			check(fabsf(m.halfH / m.halfW - (11.0f * (float)kMenuRowH + (float)kMenuFootH) / (float)kMenuW) < 0.01f, "réglages VR : mode immersif, onze lignes (l'interface, le cinéma, la carte, le confort)");
			auto row = [&](int r) { return m.center + m.up * ((1.0f - 2.0f * (r + 0.5f) * (float)kMenuRowH / ((float)kMenuRowH * rows + (float)kMenuFootH)) * m.halfH); };
			in.tip = in.headPos + Vec3{0.15f, -0.15f, 0.0f};
			float clickX = 180.0f; // (où viser dans la ligne, en pixels de la fenêtre : le milieu)
			auto click = [&](int r) {
				aimAt(row(r) + m.right * ((clickX / 180.0f - 1.0f) * m.halfW));
				in.triggerDown = in.triggerPressed = true;
				ui.update(in, o, tmp);
				UiFrameOutput r1 = o;
				in.triggerDown = in.triggerPressed = false;
				ui.update(in, o, tmp);
				return r1;
			};
			UiFrameOutput c1 = click(1);
			check(c1.action == kUiActionToggleDungeon && !c1.buttonsToGame, "réglages VR : première ligne, le mode VR suivant");
			check(click(2).action == kUiActionToggleHud, "réglages VR (immersif) : deuxième ligne, l'interface (colonne ou regroupée)");
			check(click(3).action == kUiActionCycleCinema, "réglages VR (immersif) : troisième ligne, la taille du mode cinéma");
			check(click(4).action == kUiActionToggleCinemaIntro, "réglages VR (immersif) : quatrième ligne, l'avant-partie dans le noir");
			check(click(5).action == kUiActionToggleMapClassic, "réglages VR (immersif) : cinquième ligne, la carte (minicarte ou classique)");
			// Le confort : un sous-menu (titre, six réglages, retour)
			{
				UiFrameOutput cf = click(6);
				SceneState::Panel pm = m;
				for (int i = 0; i < SceneState::kMaxPanels; i++)
					if (tmp.panels[i].visible && tmp.panels[i].texW == kMenuW / 2) pm = tmp.panels[i];
				check(cf.action == kUiActionNone && fabsf(pm.halfH / pm.halfW - (12.0f * (float)kMenuRowH + (float)kMenuFootH) / (float)kMenuW) < 0.01f, "réglages VR : sixième ligne, le confort (sa page, douze lignes)");
				m = pm;
				rows = 12;
				UiComfort c0 = ui.comfort();
				check(c0.vignette == 0 && c0.step == 0 && c0.haptics == 2 && c0.brightness == 0 && c0.presencePause && !c0.spatialAudio && !c0.spriteRelief,
				      "confort : tout désactivé par défaut (vibrations normales, pause au retrait)");
				UiFrameOutput v1 = click(1);
				check(v1.action == kUiActionComfortChanged && ui.comfort().vignette == 1, "confort : la vignette (aucune, légère, forte)");
				check(click(2).action == kUiActionComfortChanged && ui.comfort().step == 1, "confort : les pas (glissés, fondu, instantanés)");
				check(click(3).action == kUiActionComfortChanged && ui.comfort().haptics == 3, "confort : les vibrations (coupées .. fortes)");
				clickX = 330.0f;
				click(4);
				check(click(4).action == kUiActionComfortChanged && ui.comfort().brightness == 2, "confort : la luminosité, plus à droite du bouton");
				clickX = 215.0f;
				check(click(4).action == kUiActionComfortChanged && ui.comfort().brightness == 1, "confort : la luminosité, moins à gauche");
				clickX = 180.0f;
				check(click(5).action == kUiActionCalibrateHeight, "confort : calibrer ma hauteur");
				check(click(6).action == kUiActionComfortChanged && !ui.comfort().presencePause, "confort : la pause au retrait du casque");
				check(click(7).action == kUiActionComfortChanged && ui.comfort().spatialAudio, "confort : le son 3D");
				check(click(8).action == kUiActionToggleHanded, "confort (0.96) : la main, droitier ou gaucher");
				check(click(9).action == kUiActionComfortChanged && !ui.comfort().tips, "confort (1.9.2) : les astuces, oui ou non");
				ui.setComfort(UiComfort());
				// (1.5) La page « Poignet » : la ligne 10 du confort ; un clic à droite de « Menus : gauche-droite » : +1 cm
				click(10);
				const SceneState::Panel pc = m;
				for (int i = 0; i < SceneState::kMaxPanels; i++)
					if (tmp.panels[i].visible && tmp.panels[i].texW == kMenuW / 2) m = tmp.panels[i];
				rows = 10;
				clickX = 330.0f;
				const UiFrameOutput adj = click(1);
				check(adj.wristLiftChanged && fabsf(ui.wristAdjust(0).x - 0.01f) < 1e-4f, "poignet (1.5) : la page des fenêtres du poignet, gauche-droite +1 cm");
				clickX = 180.0f;
				ui.setWristAdjust(0, WristAdjust());
				click(9); // (retour au confort)
				m = pc;
				rows = 12;
				UiFrameOutput back = click(11); // (0.90 : plus de relief des monstres ; 1.5 : la page « Poignet » avant)
				for (int i = 0; i < SceneState::kMaxPanels; i++)
					if (tmp.panels[i].visible && tmp.panels[i].texW == kMenuW / 2) pm = tmp.panels[i];
				check(back.action == kUiActionNone && fabsf(pm.halfH / pm.halfW - (11.0f * (float)kMenuRowH + (float)kMenuFootH) / (float)kMenuW) < 0.01f, "confort : retour aux réglages VR");
				m = pm;
				rows = 11;
			}
			check(click(7).action == kUiActionToggleHelp, "réglages VR (immersif) : septième ligne, les manettes");
			ui.openMenu();
			ui.update(in, o, tmp);
			{ // (1.38) les astuces ont leur ligne ; déjà ouvertes, la même ligne les ferme ; les contrôles ouverts, elle les remplace
				check(click(8).action == kUiActionToggleHelp, "réglages VR (immersif) : huitième ligne, les astuces");
				in.helpOpen = true;
				ui.update(in, o, tmp);
				auto page = [&]() {
					for (int i = 0; i < SceneState::kMaxPanels; i++)
						if (tmp.panels[i].visible && tmp.panels[i].texW == 640) return tmp.panels[i].texture;
					return 0u;
				};
				const unsigned list = page();
				ui.openMenu();
				ui.update(in, o, tmp);
				const int toControls = click(7).action;
				ui.update(in, o, tmp);
				const unsigned controls = page();
				check(toControls == kUiActionNone && list && controls && list != controls, "réglages VR : des astuces aux contrôles, la fenêtre reste ouverte");
				in.helpOpen = false;
				ui.update(in, o, tmp);
			}
			ui.setDungeonOption(0);
			ui.setVrState(1, 0);
			ui.openMenu();
			ui.update(in, o, tmp);
			for (int i = 0; i < SceneState::kMaxPanels; i++)
				if (tmp.panels[i].visible && tmp.panels[i].texW == kMenuW / 2) m = tmp.panels[i];
			rows = 8;
			check(fabsf(m.halfH / m.halfW - (8.0f * (float)kMenuRowH + (float)kMenuFootH) / (float)kMenuW) < 0.01f, "réglages VR : vue classique, huit lignes");
			check(click(2).action == kUiActionCycleView, "réglages VR : deuxième ligne, la vue (classique, réalité mixte)");
			ui.openMenu();
			ui.update(in, o, tmp);
			{
				click(3);
				SceneState::Panel pm = m;
				for (int i = 0; i < SceneState::kMaxPanels; i++)
					if (tmp.panels[i].visible && tmp.panels[i].texW == kMenuW / 2) pm = tmp.panels[i];
				check(fabsf(pm.halfH / pm.halfW - (12.0f * (float)kMenuRowH + (float)kMenuFootH) / (float)kMenuW) < 0.01f, "réglages VR (classique) : troisième ligne, le confort");
				{ // (1.38) en réalité mixte, une ligne de plus : la vraie pièce assombrie, sous la luminosité ; le reste descend d'une ligne
					ui.setVrState(2, 0);
					ui.update(in, o, tmp);
					const SceneState::Panel m0 = m;
					for (int i = 0; i < SceneState::kMaxPanels; i++)
						if (tmp.panels[i].visible && tmp.panels[i].texW == kMenuW / 2) m = tmp.panels[i];
					rows = 13;
					clickX = 330.0f;
					const bool lighter = click(5).action == kUiActionComfortChanged && ui.comfort().roomDim == 0;
					clickX = 215.0f;
					for (int k = 0; k < 9; k++)
						click(5);
					check(lighter && ui.comfort().roomDim == kRoomDimMax, "confort (réalité mixte) : la pièce, de 0 à -70 %, jamais au delà");
					clickX = 180.0f;
					check(click(6).action == kUiActionCalibrateHeight && click(10).action == kUiActionComfortChanged && !ui.comfort().tips, "confort (réalité mixte) : les lignes d'après, une plus bas");
					ui.setComfort(UiComfort());
					ui.setVrState(1, 0);
					m = m0;
					rows = 8;
				}
				ui.openMenu(); // (rouvert : la page des réglages)
				ui.update(in, o, tmp);
			}
			check(click(4).action == kUiActionToggleHelp, "réglages VR : quatrième ligne, les manettes (et la fenêtre se ferme)");
			ui.openMenu();
			ui.update(in, o, tmp);
			int shown4b = 0;
			for (int i = 0; i < SceneState::kMaxPanels; i++) shown4b += tmp.panels[i].visible ? 1 : 0;
			{
				UiFrameOutput cr = click(6);
				int withNotice = 0;
				for (int i = 0; i < SceneState::kMaxPanels; i++) withNotice += tmp.panels[i].visible ? 1 : 0;
				ui.update(in, o, tmp);
				int after = 0;
				for (int i = 0; i < SceneState::kMaxPanels; i++) after += tmp.panels[i].visible ? 1 : 0;
				check(cr.action == kUiActionNone && after >= shown4b, "réglages VR : crédits et prérequis, un petit mot s'ouvre");
				(void)withNotice;
				// un clic le ferme (0.96 : au poignet)
				Vec3 noteAt = in.headPos + in.headDir * 0.8f;
				for (int i = 0; i < SceneState::kMaxPanels; i++)
					if (tmp.panels[i].visible && tmp.panels[i].texW == 480) noteAt = tmp.panels[i].center;
				aimAt(noteAt);
				in.triggerDown = in.triggerPressed = true;
				ui.update(in, o, tmp);
				in.triggerDown = in.triggerPressed = false;
				ui.update(in, o, tmp);
				ui.openMenu();
				ui.update(in, o, tmp);
			}
			UiFrameOutput c4 = click(7);
			int shown5 = 0;
			for (int i = 0; i < SceneState::kMaxPanels; i++) shown5 += tmp.panels[i].visible ? 1 : 0;
			check(c4.action == kUiActionNone && shown5 == shown4b - 1, "réglages VR : dernière ligne, fermer");
			ui.setDungeonOption(1);
			ui.update(in, o, tmp);
			shown5 = 0; // (0.98 : l'option change ce qui est montré : la bande de pierre)
			for (int i = 0; i < SceneState::kMaxPanels; i++) shown5 += tmp.panels[i].visible ? 1 : 0;
			// Le rappel « L3 change la vue » : devant le joueur, un clic le ferme
			ui.openViewNotice();
			ui.update(in, o, tmp);
			int shown6 = 0, notice = -1;
			for (int i = 0; i < SceneState::kMaxPanels; i++)
				if (tmp.panels[i].visible) { shown6++; if (tmp.panels[i].texW == 480) notice = i; }
			if (notice < 0) notice = 0;
			check(shown6 == shown5 + 1 && tmp.panels[notice].center.z < in.headPos.z - 0.4f, "rappel de la vue : la fenêtre s'ouvre devant le joueur");
			aimAt(tmp.panels[notice].center);
			in.triggerDown = in.triggerPressed = true;
			ui.update(in, o, tmp);
			in.triggerDown = in.triggerPressed = false;
			ui.update(in, o, tmp);
			int shown7 = 0;
			for (int i = 0; i < SceneState::kMaxPanels; i++) shown7 += tmp.panels[i].visible ? 1 : 0;
			check(shown7 == shown5, "rappel de la vue : un clic le ferme");
			in.triggerDown = in.triggerPressed = false;
			// Mode développeur : le rapport ; son billet se choisit aux flèches, il s'enregistre par son bouton.
			{
				in.devMode = true;
				ui.openDevPanel(3);
				ui.update(in, o, tmp);
				ui.update(in, o, tmp);
				int dev = -1;
				for (int i = 0; i < SceneState::kMaxPanels; i++)
					if (tmp.panels[i].visible && tmp.panels[i].texW == 480 && tmp.panels[i].texH == 540) dev = i;
				check(dev >= 0 && o.devReportOpen, "mode développeur : la fenêtre du rapport est ouverte");
				if (dev >= 0) {
					const SceneState::Panel rp = tmp.panels[dev];
					auto press = [&](float x, float y) {
						aimAt(rp.center + rp.right * (rp.halfW * (x / 480.0f * 2.0f - 1.0f)) + rp.up * (rp.halfH * (1.0f - y / 540.0f * 2.0f)));
						ui.update(in, o, tmp);
						in.triggerDown = in.triggerPressed = true;
						ui.update(in, o, tmp);
						in.triggerDown = in.triggerPressed = false;
					};
					press(438, 92);
					ui.update(in, o, tmp);
					press(377, 92);
					ui.update(in, o, tmp);
					press(377, 92);
					ui.update(in, o, tmp);
					check(o.devTicket == 12, "rapport : +10, +1, +1 : le billet 12");
					press(150, 506);
					check(o.devSubmit, "mode développeur : « Enregistrer le rapport »");
					ui.update(in, o, tmp);
				}
				// (application d'essai) La fiche « Mon test » : ses boutons, puis le bilan.
				in.testTitle = "Test 1 sur 2";
				in.testTodo = "Essayer";
				ui.openDevPanel(4);
				ui.update(in, o, tmp);
				ui.update(in, o, tmp);
				dev = -1;
				for (int i = 0; i < SceneState::kMaxPanels; i++)
					if (tmp.panels[i].visible && tmp.panels[i].texW == 480 && tmp.panels[i].texH == 540) dev = i;
				check(dev >= 0 && ui.testOpen() && !o.devReportOpen, "fiche « Mon test » : ouverte");
				if (dev >= 0) {
					const SceneState::Panel rp = tmp.panels[dev];
					auto press = [&](float x, float y) {
						aimAt(rp.center + rp.right * (rp.halfW * (x / 480.0f * 2.0f - 1.0f)) + rp.up * (rp.halfH * (1.0f - y / 540.0f * 2.0f)));
						ui.update(in, o, tmp);
						in.triggerDown = in.triggerPressed = true;
						ui.update(in, o, tmp);
						in.triggerDown = in.triggerPressed = false;
					};
					press(85, 430);
					check(o.testAnswer == 1, "fiche : « Marche »");
					press(239, 430);
					check(o.testAnswer == 2, "fiche : « Presque »");
					press(394, 430);
					check(o.testAnswer == 3, "fiche : « Ne marche pas »");
					press(52, 505);
					check(o.testBrowse == -1 && !o.testAnswer, "fiche : la précédente");
					press(140, 505);
					check(o.testBrowse == 1, "fiche : la suivante");
					press(392, 505);
					check(o.testDone, "fiche : « J'ai terminé »");
					in.testEnd = true;
					ui.update(in, o, tmp);
					press(85, 430);
					check(!o.testAnswer && ui.testOpen(), "bilan : pas de réponse à cliquer");
					press(248, 505);
					check(!ui.testOpen(), "fiche : « Fermer »");
					in.testEnd = false;
				}
				in.devMode = false;
				ui.update(in, o, tmp);
			}
			in.wristValid = false;
			in.keyboardOpen = false;
		}
		// 10. Image entière : pas de fenêtres, le coin de l'écran donne le coin de l'image
		{
			in.split = false;
			in.screenPos = in.basePos;
			in.dispW = 2.4f; in.dispH = 1.8f;
			in.cropX = 0; in.cropY = 0; in.cropW = 320; in.cropH = 200;
			aimAt(in.screenPos + Vec3{-1.19f, 0.89f, 0});
			ui.update(in, o, tmp);
			int n = 0;
			for (int i = 0; i < SceneState::kMaxPanels; i++) n += tmp.panels[i].visible ? 1 : 0;
			check(n == 0 && o.pointerValid && o.gu * 320 < 3.0f && o.gv * 200 < 3.0f, "image entière : aucune fenêtre, coin haut gauche");
			aimAt(in.screenPos + Vec3{2.2f, 0, 0});
			ui.update(in, o, tmp);
			check(!o.pointerValid && o.pointerLong, "loin de l'écran : rayon entier, pas de clic envoyé au jeu");
			// (1.16.1) Les icônes du bras pendant une scène : la boussole qui arrive suit l'image, l'atlas déjà là non, et
			// l'image d'une auberge par-dessus la colonne ne laisse rien.
			std::vector<uint8_t> col((size_t)320 * 200 * 4, 90);
			auto fill = [&](int y0, int y1, uint8_t v) {
				for (int y = y0; y < y1; y++)
					memset(&col[((size_t)y * 320 + 288) * 4], v, 32 * 4);
			};
			auto version = [&]() { ui.update(in, o, tmp); return ui.stripVersion(); };
			in.gameRgba = col.data(); in.gameW = 320; in.gameH = 200;
			in.partyHas = 2;
			in.stripUnsafe = false;
			const int v0 = version();
			in.stripUnsafe = true;
			fill(28, 55, 40);
			check(version() == v0, "icônes du bras : en scène, l'atlas garde son dessin");
			fill(0, 28, 200);
			const int v1 = version();
			check(v1 != v0, "icônes du bras : en scène, la boussole qui arrive se voit tout de suite");
			fill(0, 122, 150);
			check(version() == v1, "icônes du bras : l'image d'une auberge sur la colonne n'y laisse rien");
			in.stripUnsafe = false;
			in.gameRgba = nullptr;
		}
		// (Essai) Les gestes (gestures.h) : des mains inventées, à 72 images par seconde.
		{
			struct Bench {
				Gestures g;
				GestureInput in;
				int attacks = 0, casts = 0, notches = 0, taps = 0, cancels = 0, who = -1, level = -1, orb = -1;
				Bench(int mode) {
					in.mode = mode;
					in.head = {0, 1.6f, 0};
					for (int h = 0; h < 2; h++) {
						in.pos[h] = {h ? 0.2f : -0.2f, 1.2f, -0.3f};
						in.valid[h] = true;
					}
					in.calm = in.enemyAhead = true;
					in.characters = 3;
					in.ready = 7;
					for (int c = 0; c < 4; c++)
						in.levels[c] = 3;
					run(0.6, 1, {0, 0, 0});
				}
				// « d » mètres en « sec » secondes, la tête qui suit ou non, la main qui tourne de « bend » (en tangage)
				void run(double sec, int h, Vec3 d, bool withHead = false, float bend = 0.0f) {
					const int n = (int)(sec * 72.0 + 0.5);
					for (int i = 0; i < n; i++) {
						in.now += 1.0 / 72.0;
						in.pos[h] = in.pos[h] + d * (1.0f / (float)n);
						if (withHead)
							in.head = in.head + d * (1.0f / (float)n);
						if (bend != 0.0f) {
							const float a = 0.5f * bend * (float)(i + 1) / (float)n;
							in.rot[h] = {sinf(a), 0, 0, cosf(a)};
						}
						const GestureOutput o = g.update(in);
						if (o.attack >= 0) attacks++, who = o.attack;
						if (o.cast >= 0) casts++, who = o.cast, level = o.castLevel;
						notches += o.notch;
						cancels += o.cancelled;
						taps += o.tapped[0] + o.tapped[1];
						orb = o.orbHand >= 0 ? o.orbLevel : -1;
					}
				}
			};
			auto blow = [&](int mode, Vec3 d, double sec, float bend = 0.0f) { Bench b(mode); b.run(sec, 1, d, false, bend); b.run(0.5, 1, {0, 0, 0}); return b.attacks; };
			check(blow(2, {-0.6f, 0, -0.1f}, 0.2) == 1 && blow(2, {0.6f, 0, -0.1f}, 0.2) == 1 && blow(2, {0, -0.6f, -0.1f}, 0.2) == 1 && blow(2, {0, 0, -0.5f}, 0.2) == 1, "gestes : tranche des deux côtés, coup vers le bas, estoc : un coup chacun");
			check(blow(2, {0, 0.6f, 0}, 0.2) == 0 && blow(2, {0, 0, 0.6f}, 0.2) == 0 && blow(2, {-0.6f, 0, 0}, 0.8) == 0 && blow(2, {-0.12f, 0, 0}, 0.05) == 0, "gestes : lever ou ramener la main, un geste lent ou tout petit : rien");
			check(blow(1, {0, -0.05f, 0}, 0.15, -1.2f) == 1 && blow(2, {0, -0.05f, 0}, 0.15, -1.2f) == 0 && blow(0, {-0.6f, 0, 0}, 0.2) == 0, "gestes : un coup de poignet, en « petits » seulement ; désactivés : rien");
			{
				Bench b(2);
				b.run(0.25, 1, {-0.8f, 0, 0}, true);
				check(b.attacks == 0, "gestes : se déplacer, la main avec la tête : rien");
				b.in.selected = 1;
				b.run(0.4, 1, {0, 0, 0});
				b.run(0.2, 1, {-0.6f, 0, 0});
				const int first = b.who;
				b.in.ready = 5; // (le deuxième recharge)
				b.run(0.4, 1, {0, 0, 0});
				b.run(0.2, 1, {0.6f, 0, 0});
				const int second = b.who;
				b.in.ready = 1;
				b.run(0.4, 1, {0, 0, 0});
				b.run(0.2, 1, {-0.6f, 0, 0});
				check(b.attacks == 3 && first == 1 && second == 2 && b.who == 0, "gestes : le personnage encadré, puis le suivant prêt, à droite, puis le premier");
				b.in.ready = 0;
				b.run(0.4, 1, {0, 0, 0});
				b.run(0.2, 1, {0.6f, 0, 0});
				b.in.ready = 7;
				b.run(0.6, 1, {0, 0, 0});
				check(b.attacks == 3, "gestes : personne de prêt : rien, et rien n'attend");
				b.in.enemyAhead = false;
				b.run(0.2, 1, {-0.6f, 0, 0});
				check(b.attacks == 3, "gestes : pas de monstre hostile devant : rien");
				b.in.enemyFar = true;
				b.in.shooters = 4;
				b.in.selected = 0;
				b.run(0.6, 1, {0, 0, 0});
				b.run(0.2, 1, {0, 0, -0.6f});
				check(b.attacks == 4 && b.who == 2, "gestes : monstre au loin : seul celui qui a une arme qui tire");
				b.in.shooters = 0;
				b.run(0.6, 1, {0, 0, 0});
				b.run(0.2, 1, {0.6f, 0, 0});
				check(b.attacks == 4, "gestes : monstre au loin, aucune arme qui tire : rien");
			}
			{
				Bench b(2);
				b.in.hold[1] = true;
				b.run(0.1, 1, {0, 0, 0});
				b.in.hold[1] = false;
				b.run(0.1, 1, {0, 0, 0});
				check(b.taps == 1 && b.casts == 0 && b.cancels == 0, "gestes : B, un appui court : le menu des niveaux, comme avant");
				b.in.hold[1] = true;
				b.run(1.0, 1, {0, 0, 0});
				check(b.orb == 1 && b.notches == 1, "gestes : B tenu : la lumière, un niveau de plus au cran");
				b.run(0.15, 1, {0, 0, -0.45f});
				check(b.casts == 1 && b.level == 1 && b.who == 0 && b.attacks == 0, "gestes : pousser devant soi lance ce niveau, sans donner de coup");
				b.in.hold[1] = false;
				b.run(0.5, 1, {0, 0, 0.45f});
				check(b.taps == 1 && b.casts == 1 && b.attacks == 0, "gestes : le bouton relâché après le sort : rien de plus");
				b.in.hold[0] = true;
				b.run(1.95, 0, {0, 0, 0});
				check(b.orb == 0, "gestes : après le plus haut niveau, le premier");
				b.in.hold[0] = false;
				b.run(0.2, 0, {0, 0, 0});
				check(b.casts == 1 && b.cancels == 1 && b.taps == 1 && b.orb == -1, "gestes : relâcher sans pousser éteint la lumière, sans rien lancer");
				b.in.lastLevel[0] = 2;
				b.in.hold[1] = true;
				b.run(0.12, 1, {0, 0, 0});
				b.run(0.15, 1, {0, 0, -0.45f});
				check(b.casts == 2 && b.level == 2, "gestes : pousser tout de suite relance le dernier niveau de ce personnage");
				b.in.hold[1] = false;
				b.run(0.5, 1, {0, 0, 0});
				for (int c = 0; c < 4; c++) b.in.levels[c] = 0;
				b.in.hold[1] = true;
				b.run(0.6, 1, {0, 0, 0});
				b.run(0.15, 1, {0, 0, -0.45f});
				check(b.casts == 2 && b.orb == -1, "gestes : pas assez de magie : ni lumière ni sort");
			}
		}
		{ // (1.35) La Colonne classique : à droite de l'écran ; chaque vue garde sa disposition
			Ui u;
			UiFrameInput in;
			UiFrameOutput o;
			SceneState t;
			std::vector<uint8_t> game((size_t)320 * 200 * 4, 120), bag((size_t)176 * 132 * 3, 90);
			in.dt = 0.05f;
			in.anchorPos = in.headPos = {0, 1.30f, 0.0f};
			in.headDir = {0, 0, -1};
			in.basePos = {0, 1.30f, -2.2f};
			in.fullW = 2.0f;
			in.screenPos = in.basePos + Vec3{0, 2.0f * kSplitViewLift, 0};
			in.dispH = 2.0f * kSplitViewHeight;
			in.dispW = in.dispH * 176.0f / 144.0f;
			in.cropX = 112; in.cropW = 176; in.cropH = 120;
			in.split = true;
			in.characters = 3;
			in.gameRgba = game.data();
			in.gameW = 320; in.gameH = 200; in.gameSerial = 1;
			in.invRgb = bag.data();
			in.invSerial = 1;
			u.setDungeonOption(1);
			u.setHudMode(4);
			u.resetLayout(in);
			auto run = [&]() { for (int k = 0; k < 6; k++) u.update(in, o, t); };
			run();
			u.placement[kPanelParty].a -= 0.2f; // (le joueur l'a déplacée)
			run();
			const UiPlacement mine = u.placement[kPanelParty];
			u.setDungeonOption(0);
			u.setVrState(1, 1);
			run();
			const UiPlacement win = u.placement[kPanelParty];
			check(o.quickSlots == 8 && fabsf(win.a) < 0.3f, "vues classiques : les fenêtres, sous l'écran");
			u.setVrState(1, 3);
			run();
			const UiPlacement col = u.placement[kPanelParty];
			const Vec3 at = in.anchorPos + Vec3{-sinf(in.anchorYaw + col.a) * cosf(col.b), sinf(col.b), -cosf(in.anchorYaw + col.a) * cosf(col.b)} * col.c;
			check(o.quickSlots == 6 && at.x - 37.0f * col.scale > in.screenPos.x + in.dispW * (0.5f + kFrameRim), "Colonne classique : à droite de l'écran, hors de son cadre");
			check(u.bagRight(), "Colonne classique : le sac s'ouvre vers l'extérieur");
			u.setColumn(1, false);
			{ // (1.37) collée au bord de l'écran, elle le suit ; tirée, elle change de bord ou se libère
				float off, sc, off2, sc2;
				in.holdToMove = true;
				in.tip = in.headPos + Vec3{0.1f, -0.2f, -0.3f};
				in.aimValid = true;
				const Vec3 scr = in.screenPos;
				auto where = [&]() { const UiPlacement &pl = u.placement[kPanelParty]; return in.anchorPos + Vec3{-sinf(in.anchorYaw + pl.a) * cosf(pl.b), sinf(pl.b), -cosf(in.anchorYaw + pl.a) * cosf(pl.b)} * pl.c; };
				auto inner = [&]() { return where().x - 33.0f * u.placement[kPanelParty].scale - in.screenPos.x - in.dispW * 0.5f; };
				check(u.stickSide(kPanelParty, off, sc) == 2 && inner() > kFrameRim * in.dispW && inner() < 0.16f * in.dispW, "Colonne classique : collée au bord droit de l'écran");
				const float s0 = u.placement[kPanelParty].scale, gap0 = inner();
				in.screenPos.x += 0.3f;
				in.dispW *= 1.2f; in.dispH *= 1.2f; in.fullW *= 1.2f;
				run();
				check(fabsf(inner() - gap0 * 1.2f) < 0.004f && fabsf(u.placement[kPanelParty].scale - s0 * 1.2f) < 1e-5f, "fenêtre collée : elle suit l'écran déplacé et agrandi");
				in.curveRadius = in.dispW * 2.6f;
				run();
				check(where().z > in.screenPos.z + 0.02f, "fenêtre collée : sur la courbe de l'écran");
				in.curveRadius = 0.0f;
				in.screenPos = scr;
				in.dispW /= 1.2f; in.dispH /= 1.2f; in.fullW /= 1.2f;
				run();
				auto take = [&](Vec3 to) {
					const Vec3 from = where();
					in.dir = normalize(from - in.tip);
					in.triggerDown = in.triggerPressed = false;
					in.time += 1.0;
					run();
					in.triggerDown = in.triggerPressed = true;
					u.update(in, o, t);
					in.triggerPressed = false;
					in.time += 0.5;
					u.update(in, o, t);
					for (int k = 1; k <= 30; k++) {
						in.dir = normalize(from + (to - from) * ((float)k / 30.0f) - in.tip);
						in.time += 0.02;
						u.update(in, o, t);
					}
					in.triggerDown = false;
					run();
				};
				const Vec3 mid = in.screenPos;
				take(mid + Vec3{-in.dispW * 0.5f - (where().x - mid.x - in.dispW * 0.5f), 0, 0});
				check(u.stickSide(kPanelParty, off2, sc2) == 1 && !u.bagRight(), "fenêtre collée : tirée au bord gauche, elle s'y colle, le sac vers l'extérieur");
				take(mid + Vec3{in.dispW * 1.6f, 0.2f, 0});
				check(u.stickSide(kPanelParty, off2, sc2) == 0, "fenêtre collée : tirée au loin, elle se libère");
				u.replaceParty();
				run();
				check(u.stickSide(kPanelParty, off2, sc2) == 2 && fabsf(off2 - off) < 1e-4f && u.bagRight(), "Colonne classique : remise à sa place, contre l'écran");
				u.setStick(kPanelParty, 0, 0.0f, 0.0f);
				in.aimValid = false;
			}
			u.placement[kPanelParty] = col;
			u.placement[kPanelParty].b += 0.1f;
			run();
			u.setVrState(1, 1);
			run();
			check(o.quickSlots == 8 && fabsf(u.placement[kPanelParty].a - win.a) < 0.001f && fabsf(u.placement[kPanelParty].b - win.b) < 0.001f, "retour aux fenêtres : à leur place");
			u.setVrState(1, 3);
			run();
			check(fabsf(u.placement[kPanelParty].b - col.b - 0.1f) < 0.001f, "retour à la Colonne classique : là où le joueur l'a mise");
			u.setDungeonOption(1);
			run();
			check(o.quickSlots == 6 && !u.bagRight() && fabsf(u.placement[kPanelParty].a - mine.a) < 0.001f, "retour à l'immersif : sa Colonne n'a pas bougé");
		}
		printf("%s\n", failures ? "ÉCHEC" : "TOUT EST BON");
		// Avec LOLVR_UI_DUMP : les fenêtres redessinées en français (les images remplacent les anglaises).
		if (getenv("LOLVR_UI_DUMP")) {
			const char *dl = getenv("LOLVR_UI_DUMP_LANG");
			ui.setLanguage(dl && !strcmp(dl, "de") ? kLangGerman : kLangFrench);
			ui.openMenu();
			ui.openViewNotice();
			in.split = true;
			in.chooserOpen = true;
			ui.update(in, o, tmp);
			in.chooserOpen = false;
			for (int k = 0; k < kTipCount; k++) { // (1.11 : toutes les astuces)
				if (Tips::retired(k))
					continue;
				in.tipId = k;
				in.spellsMany = true;
				ui.update(in, o, tmp);
			}
			in.tipId = -1;
			in.helpOpen = true;
			in.keyboardOpen = true;
			ui.update(in, o, tmp);
		}
		return failures ? 1 : 0;
	}

	std::vector<uint8_t> buf(W * H * 4);
	for (const Shot &sh : shots) {
		bool wanted = argc <= 2;
		for (int i = 2; i < argc; i++)
			if (!strcmp(argv[i], sh.name))
				wanted = true;
		if (!wanted)
			continue;
		st.environment = sh.env;
		st.theme = sh.theme;
		const bool split = sh.mode == 1 || (sh.mode >= 3 && sh.mode != 6 && (sh.mode < 11 || sh.mode >= 13) && sh.mode < 23);
		const bool cineShot = sh.mode >= 11 && sh.mode <= 14;
		// Écran : image entière (4:3), ou vue du donjon seule à la même hauteur.
		float fullW = 2.4f;
		Vec3 screenPos = {0, 1.30f, -2.2f};
		if (isCrtEnv(sh.env)) {
			fullW = 0.62f;
			screenPos = {0, 1.02f, -0.95f};
		} else if (sh.env == kEnvPassthroughFrame) {
			fullW = 1.8f;
			screenPos = {0, 1.25f, -2.0f};
		}
		float rect[4] = {0, 0, 1, 1};
		float quadW = fullW, quadH = fullW * 0.75f;
		Vec3 basePos = screenPos;
		if (split) {
			rect[0] = 112.0f / 320.0f; rect[1] = 0.0f; rect[2] = 176.0f / 320.0f; rect[3] = 120.0f / 200.0f;
			quadH = fullW * kSplitViewHeight;
			quadW = quadH * 176.0f / 144.0f;
			screenPos.y += fullW * kSplitViewLift;
		}
		st.screenPos = screenPos;
		st.screenWidth = quadW;
		st.screenAspect = quadH / quadW;
		for (int h = 0; h < 2; h++) {
			HandState &hand = st.hands[h];
			hand.visible = sh.hands;
			float sx = h == 0 ? -1.0f : 1.0f;
			hand.pos = {sx * 0.24f, 0.90f, -0.36f};
			hand.rot = multiply(quatYaw(-sx * 0.12f), quatAxisAngle({1, 0, 0}, 0.12f));
			hand.trigger = sh.trigger;
			hand.grip = sh.grip;
			hand.pointing = h == 1;
		}
		// Interface : mêmes calculs que dans le casque
		UiFrameInput in;
		in.anchorPos = seat;
		in.anchorYaw = 0.0f;
		in.screenPos = st.screenPos;
		in.screenRot = st.screenRot;
		in.dispW = quadW;
		in.dispH = quadH;
		in.cropX = rect[0] * 320.0f; in.cropY = rect[1] * 200.0f; in.cropW = rect[2] * 320.0f; in.cropH = rect[3] * 200.0f;
		in.crt = isCrtEnv(sh.env);
		in.split = split;
		in.basePos = basePos;
		in.fullW = fullW;
		in.roomClamp = isLibraryEnv(sh.env);
		in.keyboardOpen = sh.mode == 2;
		in.screenLocked = cineShot; // (mode cinéma : pas de poignée)
		// Mode cinéma (comme dans le casque) : l'écran courbe à 2,5 m, 53° de large, la ligne des yeux
		// des personnages (38 % du haut) à hauteur des yeux ; les fenêtres passent dessous.
		const float cineR = 2.5f; // (1.13)
		if (cineShot) {
			const float w = 2.0f * cineR * tanf(26.5f * 3.14159265f / 180.0f);
			in.dispH = w * quadH / quadW;
			in.dispW = w;
			in.screenPos = seat + Vec3{0, -0.12f * in.dispH, -cineR};
			in.curveRadius = cineR;
			in.cinemaOn = in.columnBeside = split;
			in.cinemaYaw = 0.0f;
		}
		in.aimValid = sh.hands;
		if (sh.hands) {
			const HandState &hand = st.hands[1];
			in.tip = hand.pos + rotate(hand.rot, gloveFingertip(false, 0.0f));
			if (sh.mode == 2) {
				// Le doigt vise une touche du clavier
				st.hands[1].rot = multiply(quatYaw(0.30f), quatAxisAngle({1, 0, 0}, -0.55f));
				in.tip = st.hands[1].pos + rotate(st.hands[1].rot, gloveFingertip(false, 0.0f));
			}
			in.dir = rotate(st.hands[1].rot, {0, 0, -1});
			if (sh.mode == 3) // le doigt vise le coin haut droit du cadre de l'écran
				in.dir = normalize(in.screenPos + Vec3{in.dispW * 0.595f, in.dispH * 0.5f + in.dispW * 0.095f, 0} - in.tip);
		}
		ui.setInfo("Images : fenetre OUI, portrait OUI, tableau1 non, tableau2 non", "Dossier decor : fenetre.png portrait.png");
		in.helpOpen = sh.mode == 4;
		if (in.helpOpen && getenv("LOLVR_ASTUCES")) // (1.27.1) la liste des astuces, page N
			ui.showTips(atoi(getenv("LOLVR_ASTUCES")));
		if (in.helpOpen && getenv("LOLVR_PAGE")) // (1.27.2) la page des contrôles, 0 ou 1
			ui.setHelpPage(atoi(getenv("LOLVR_PAGE")));
		ui.setLanguage(sh.mode != 4 ? kLangEnglish : getenv("LOLVR_LANGUE") ? atoi(getenv("LOLVR_LANGUE")) : kLangFrench);
		if (sh.mode == 5) {
			// La main gauche levée devant le visage, l'engrenage puis le menu
			st.hands[0].pos = {-0.10f, 1.08f, -0.42f};
			st.hands[0].rot = {0.0f, 0.0f, -0.70710678f, 0.70710678f}; // le dessus de la main vers soi
			in.wristValid = true;
			in.wristPos = st.hands[0].pos;
			in.wristRot = st.hands[0].rot;
			in.headPos = sh.eye;
			in.headDir = normalize(in.wristPos + rotate(in.wristRot, wristButtonOffset(true)) - in.headPos);
		}
		// (0.94) La minicarte au poignet : la main tendue devant soi, la carte ouverte. (1.0 : au-dessus du
		// bras droit d'un droitier, celui des icônes)
		static std::vector<uint8_t> shotMap((size_t)320 * 200 * 3);
		static lolvr::UiMap shotUiMap;
		if (sh.mode == 17 || sh.mode == 18) {
			st.hands[1].pos = {0.14f, 0.98f, -0.38f};
			st.hands[1].rot = quatYaw(-0.35f);
			in.palmValid = true;
			in.palmPos = st.hands[1].pos;
			in.palmRot = st.hands[1].rot;
			in.headPos = sh.eye;
			in.headDir = normalize(in.palmPos - in.headPos);
			for (int y = 0; y < 200; y++)
				for (int x = 0; x < 320; x++) {
					uint8_t *q = &shotMap[((size_t)y * 320 + x) * 3];
					const bool wall = (x / 10 + y / 10) % 5 == 0;
					q[0] = wall ? 200 : 60; q[1] = wall ? 170 : 45; q[2] = wall ? 110 : 30;
				}
			shotUiMap.serial = 7;
			shotUiMap.available = true;
			shotUiMap.rgb = shotMap.data();
			in.map = &shotUiMap;
			in.atlasOn = true;
			ui.setAtlasOption(true);
			ui.setMapWrist(1);
			ui.setWristMapWidth(sh.mode == 18 ? 0.32f : 0.20f); // (0.95 : agrandie par un coin)
		}
		// (0.96) Les deux poignets, les icônes de la colonne en boutons (l'image du jeu : LOLVR_SHOT_GAME, un
		// PPM 320 x 200 relevé sur le banc) ; puis le menu des réglages VR au-dessus du poignet gauche.
		static std::vector<uint8_t> shotGame;
		ui.setLeftHanded(sh.mode == 21);
		if (sh.mode == 19 || sh.mode == 20 || sh.mode == 21 || sh.mode == 22) {
			if (shotGame.empty()) {
				shotGame.assign((size_t)320 * 200 * 4, 80);
				const char *gp = getenv("LOLVR_SHOT_GAME");
				FILE *gf = gp ? fopen(gp, "rb") : nullptr;
				if (gf) {
					char magic[3] = {0};
					int w = 0, h = 0, mx = 0;
					if (fscanf(gf, "%2s %d %d %d", magic, &w, &h, &mx) == 4 && w == 320 && h == 200) {
						fgetc(gf);
						for (int i = 0; i < 320 * 200; i++)
							if (fread(&shotGame[(size_t)i * 4], 1, 3, gf) != 3)
								break;
					}
					fclose(gf);
				}
			}
			st.hands[0].pos = {-0.13f, 0.98f, -0.36f};
			st.hands[0].rot = quatYaw(0.30f);
			st.hands[1].pos = {0.13f, 0.98f, -0.36f};
			st.hands[1].rot = quatYaw(-0.30f);
			in.wristValid = in.palmValid = true;
			in.wristPos = st.hands[0].pos;
			in.wristRot = st.hands[0].rot;
			in.palmPos = st.hands[1].pos;
			in.palmRot = st.hands[1].rot;
			in.headPos = sh.eye;
			in.headDir = normalize(Vec3{0, 0.98f, -0.36f} - in.headPos);
			in.gameRgba = shotGame.data();
			in.gameW = 320;
			in.gameH = 200;
			in.quickSaveOk = true;
			shotUiMap.serial = 7;
			shotUiMap.available = true;
			shotUiMap.rgb = shotMap.data();
			in.map = &shotUiMap;
			if (sh.mode == 20) {
				st.hands[1].pos = {0.20f, 0.92f, -0.30f};
				in.palmPos = st.hands[1].pos;
				ui.openMenu();
			}
			if (sh.mode == 22) { // (le menu ouvert pour la vue d'avant, au poignet : les mains baissées, hors de la vue)
				st.hands[0].pos.y = st.hands[1].pos.y = 0.40f;
				in.wristPos = st.hands[0].pos;
				in.palmPos = st.hands[1].pos;
			}
		}
		in.devMode = sh.mode == 16;
		in.devNote = sh.mode == 16 ? "La grille fermée revient un instant avant la forêt, juste après l'animation." : "";
		in.devStatus = sh.mode == 16 ? "Rapport enregistré : rapport_001.zip" : "";
		if (in.devMode) {
			if (const char *billet = getenv("LOLVR_FICHE")) { // (la fiche « Mon test » : un fichier de séance, et le numéro de la fiche)
				TestSession ts;
				std::vector<uint8_t> f;
				devReadFile(billet, f);
				ts.load(std::string(f.begin(), f.end()));
				ts.browse(getenv("LOLVR_FICHE_N") ? atoi(getenv("LOLVR_FICHE_N")) : 0);
				if (!ts.cards.empty()) {
					const TestCard &c = ts.cards[ts.at];
					in.testTitle = "Test " + std::to_string(ts.at + 1) + " sur " + std::to_string(ts.cards.size()) + "  -  billet " + c.id;
					in.testPlace = c.place; in.testSave = c.save; in.testTodo = c.todo; in.testSee = c.see;
				}
				ui.openDevPanel(4);
			} else {
				ui.openDevPanel(3);
			}
			in.headPos = sh.eye;
			in.headDir = {0, 0, -1};
		}
		in.gearHint = sh.mode == 6;
		if (sh.mode == 6) {
			in.headPos = sh.eye;
			in.headDir = {0, 0, -1};
		}
		static std::vector<uint8_t> shotInv((size_t)176 * 132 * 3);
		ui.setVrState(isLibraryEnv(sh.env) ? 1 : 2, isCrtEnv(sh.env) ? 2 : split ? 1 : 0);
		if (sh.mode == 23) { // (1.13) les réglages VR dans l'écran
			ui.setDungeonOption(0);
			ui.setLanguage(kLangFrench);
			in.headPos = sh.eye;
			in.headDir = {0, 0, -1};
			ui.openMenu();
		}
		in.chooserOpen = sh.mode == 24;
		if (sh.mode == 24)
			ui.setLanguage(kLangFrench);
		if (sh.mode >= 8 && sh.mode < 23) {
			// Les fenêtres séparées, puis le grand bloc fermé et ouvert (des cases en damier pour l'inventaire)
			for (int y = 0; y < 132; y++)
				for (int x = 0; x < 176; x++) {
					uint8_t *q = &shotInv[((size_t)y * 176 + x) * 3];
					const bool edge = x % 22 == 0 || y % 22 == 0;
					q[0] = edge ? 30 : (uint8_t)(60 + (y / 22) * 30); q[1] = edge ? 20 : 70; q[2] = edge ? 10 : (uint8_t)(40 + (x / 22) * 20);
				}
			if (FILE *vf = getenv("LOLVR_SHOT_INV") ? fopen(getenv("LOLVR_SHOT_INV"), "rb") : nullptr) { // (un vrai sac, relevé par « inv NOM deplie »)
				int w = 0, h = 0, mx = 0;
				if (fscanf(vf, "P6 %d %d %d", &w, &h, &mx) == 3 && w >= 176 && h >= 132) {
					fgetc(vf);
					std::vector<uint8_t> all((size_t)w * h * 3);
					if (fread(all.data(), 1, all.size(), vf) == all.size())
						for (int y = 0; y < 132; y++)
							memcpy(&shotInv[(size_t)y * 176 * 3], &all[(size_t)y * w * 3], 176 * 3);
				}
				fclose(vf);
			}
			in.invRgb = shotInv.data();
			in.invSerial = 3;
			in.characters = 3;
			in.partyHas = 15;
			in.partyMark[0] = 149; in.partyMark[1] = 143; in.partyMark[2] = 66; in.partyMark[3] = 34;
			if (getenv("LOLVR_COLONNE")) { // (comme dans le casque)
				in.partyMark[2] = 0;
				in.holdToMove = true;
			}
			if (const char *n = getenv("LOLVR_SORTS")) // (1.33 : combien de sorts dans le livre)
				in.spellCount = atoi(n);
			static std::vector<uint8_t> sheetPx;
			if (const char *sp = getenv("LOLVR_SHOT_FICHE")) { // (1.33 : une fiche relevée sur le banc, « fiche NOM »)
				if (FILE *f = fopen(sp, "rb")) {
					sheetPx.assign(208 * 120 * 3, 0);
					fseek(f, -(long)sheetPx.size(), SEEK_END);
					if (fread(sheetPx.data(), 1, sheetPx.size(), f) == sheetPx.size())
						in.sheetRgb = sheetPx.data();
					fclose(f);
				}
				in.sheetSerial = 1;
			}
			ui.setDungeonOption(1);
			ui.setHudMode(getenv("LOLVR_COLONNE") ? 4 : sh.mode == 8 || sh.mode == 14 ? 2 : 0); // (8 : fenêtres séparées ; 9, 10 : le grand bloc, fermé puis ouvert)
			if (const char *col = getenv("LOLVR_COLONNE")) { // (1.24 : 0 fermé, 1 une rangée, 2 tout le sac, 3 le livre, 4 les deux)
				if (getenv("LOLVR_CLASSIQUE")) { // (1.35) la Colonne à droite de l'écran
					ui.setDungeonOption(0);
					ui.setVrState(isLibraryEnv(sh.env) ? 1 : 2, 3);
					ui.resetLayout(in);
				}
				ui.setColumn(atoi(col) == 4 ? 2 : atoi(col) % 3, atoi(col) >= 3);
				for (int k = getenv("LOLVR_SAC_PAS") ? atoi(getenv("LOLVR_SAC_PAS")) : 0; k > 0; k--) // (le joystick vers la gauche, k fois)
					ui.stepBag(false);
				in.screenHidden = !getenv("LOLVR_CLASSIQUE");
			}
			if (getenv("LOLVR_COURBE")) // (1.37 : l'écran courbé, et ce qui s'y colle)
				in.curveRadius = in.dispW * kScreenCurve;
			if (getenv("LOLVR_CLASSIQUE") && !getenv("LOLVR_COLONNE")) { // (1.37 : les fenêtres de la vue classique, sous l'écran)
				ui.setHudMode(0);
				ui.setDungeonOption(0);
				ui.setVrState(1, 1);
				ui.resetLayout(in);
				in.screenHidden = false;
			}
			ui.setInventoryExpanded(sh.mode == 10);
			// (1.3) Avec LOLVR_SHOT_GAME (une image du jeu 320 x 200 relevée sur le banc) : les vraies cases
			// des personnages, découpées.
			static std::vector<uint8_t> blockGame;
			const char *gp = getenv("LOLVR_SHOT_GAME");
			if (gp && blockGame.empty()) {
				FILE *gf = fopen(gp, "rb");
				char magic[3] = {0};
				int w = 0, h = 0, mx = 0;
				if (gf && fscanf(gf, "%2s %d %d %d", magic, &w, &h, &mx) == 4 && w == 320 && h == 200) {
					fgetc(gf);
					blockGame.assign((size_t)320 * 200 * 4, 255);
					for (int i = 0; i < 320 * 200; i++)
						if (fread(&blockGame[(size_t)i * 4], 1, 3, gf) != 3)
							break;
				}
				if (gf)
					fclose(gf);
			}
			if (!blockGame.empty()) {
				in.gameRgba = blockGame.data();
				in.gameW = 320;
				in.gameH = 200;
				in.gameSerial++;
				static std::vector<uint8_t> comp((size_t)32 * 28 * 3); // (1.25.3 : la boussole, que le moteur donne à part)
				for (int i = 0; i < 32 * 28; i++)
					memcpy(&comp[(size_t)i * 3], &blockGame[((size_t)(i / 32) * 320 + 288 + i % 32) * 4], 3);
				in.compassRgb = comp.data();
				in.compassSerial = 1;
			}
			if (const char *mg = getenv("LOLVR_MAGIE")) { // (1.25.1) le menu des niveaux ouvert (l'image du jeu le montre) : le niveau en surbrillance
				in.magicMark[0] = 167 + 44; in.magicMark[1] = 144.0f + 8.0f * (float)atoi(mg); in.magicMark[2] = 22; in.magicMark[3] = 8;
			}
			in.compassBlank = getenv("LOLVR_FICHE") != nullptr; // (1.17) la fiche d'un personnage ouverte
		}
		if (sh.mode == 1) {
			in.partyMark[0] = 149; in.partyMark[1] = 143; in.partyMark[2] = 66; in.partyMark[3] = 34;
		}
		ui.resetLayout(in);
		UiFrameOutput uo;
		if (sh.mode == 5) {
			UiFrameInput click = in;
			click.dir = normalize(in.wristPos + rotate(in.wristRot, wristButtonOffset(true)) - in.tip);
			click.triggerDown = click.triggerPressed = true;
			ui.update(click, uo, st);
			if (!uo.clicked) { // refermé par une prise précédente : on rouvre
				if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
				ui.update(in, uo, st);
				ui.update(click, uo, st);
			}
		}
		if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
		ui.update(in, uo, st);
		if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
		ui.update(in, uo, st);
		in.dt = 0.1f;
		for (int k = 0; cineShot && k < 40; k++) // (mode cinéma : les fenêtres descendent)
			if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
			ui.update(in, uo, st);
		if (getenv("LOLVR_FONDU")) { // (1.23 : le bloc effacé, comme en « Grouped-fade »)
			ui.setHudMode(3);
			const Vec3 hd = in.headDir;
			in.headDir = normalize(st.panels[0].center - in.headPos);
			in.aimValid = false;
			in.fadeBehind = 1;
			for (int k = 0; k < 20; k++)
				if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
				ui.update(in, uo, st);
			in.fadeBehind = 0;
			in.headDir = hd;
		}
		if (getenv("LOLVR_SHOT_MODAL")) { // (1.5 : un menu du jeu seul par-dessus — la défaite)
			in.gameModal = true;
			in.gameSerial++;
			if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
			ui.update(in, uo, st);
			if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
			ui.update(in, uo, st);
		}
		if (sh.mode == 7) {
			// Le curseur du jeu (un objet tenu) : image détourée, dessinée par-dessus tout. Un disque
			// rouge sur fond transparent, devant le joueur.
			static GLuint cursorTex = 0;
			const int cw = 22, ch = 20;
			std::vector<uint8_t> px(cw * ch * 4, 0);
			for (int y = 0; y < ch; y++)
				for (int x = 0; x < cw; x++) {
					const float dx = x + 0.5f - cw * 0.5f, dy = y + 0.5f - ch * 0.5f;
					uint8_t *q = &px[(y * cw + x) * 4];
					if (dx * dx + dy * dy < 64.0f) { q[0] = 220; q[1] = 20; q[2] = 20; q[3] = 255; }
				}
			glGenTextures(1, &cursorTex);
			glBindTexture(GL_TEXTURE_2D, cursorTex);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, cw, ch, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
			SceneState::Panel &cp = st.panels[SceneState::kMaxPanels - 1];
			cp = SceneState::Panel();
			cp.visible = cp.cutout = cp.onTop = true;
			cp.texture = cursorTex;
			cp.texW = cw;
			cp.texH = ch;
			cp.center = sh.eye + Vec3{0, 0, -1.0f};
			cp.halfW = 0.11f;
			cp.halfH = 0.10f;
		}
		// Mode cinéma (11 plein, 12 à mi-fondu) : l'image entière sur l'écran courbe, sans calque quad.
		st.cinema = sh.mode == 12 ? 0.5f : cineShot ? 1.0f : 0.0f;
		st.screenVisible = st.cinema <= 0.0f;
		if (const char *mm = getenv("LOLVR_MANETTES")) { // (1.27) gauche.glb,droite.glb : comme le casque les donnerait
			const std::string both = mm;
			const size_t cut = both.find(',');
			for (int h = 0; h < 2 && cut != std::string::npos; h++) {
				std::vector<uint8_t> f;
				Model3D md;
				std::string why;
				if (!devReadFile(h ? both.substr(cut + 1) : both.substr(0, cut), f) || !loadModel(f.data(), f.size(), md, why)) {
					printf("manette %d : %s\n", h, why.c_str());
					continue;
				}
				for (Model3D::Image &im : md.images)
					if (!decodeModelImage(im, 1024, why))
						printf("image : %s\n", why.c_str());
				printf("manette %d : %zu sommets, de %.3f %.3f %.3f à %.3f %.3f %.3f\n", h, md.verts.size(), md.lo.x, md.lo.y, md.lo.z, md.hi.x, md.hi.y, md.hi.z);
				in.controllerKnown[h] = findControllerPieces(md, h);
				printf("%s", md.notes.c_str() + (md.notes.size() > 1200 ? md.notes.size() - 1200 : 0));
				if (const char *hole = getenv("LOLVR_TROUS")) { // (1.35) une image transparente sous les boutons, la gâchette et le grip ; 2 : comptée, comme avant
					for (Model3D::Part &p : md.parts) {
						if (p.image < 0 || md.images[(size_t)p.image].rgba.empty())
							continue;
						Model3D::Image &im = md.images[(size_t)p.image];
						for (uint32_t i = p.first; i + 2 < p.first + p.count; i += 3) {
							const Model3D::Vert &a = md.verts[md.index[i]], &b = md.verts[md.index[i + 1]], &c = md.verts[md.index[i + 2]];
							const int k = (int)a.kind;
							if (k != kPieceTrigger && k != kPieceGrip && k != kPieceLower && k != kPieceUpper)
								continue;
							for (int u = 0; u <= 60; u++)
								for (int v = 0; u + v <= 60; v++) {
									const float fu = (float)u / 60.0f, fv = (float)v / 60.0f, x = a.uv[0] + (b.uv[0] - a.uv[0]) * fu + (c.uv[0] - a.uv[0]) * fv, y = a.uv[1] + (b.uv[1] - a.uv[1]) * fu + (c.uv[1] - a.uv[1]) * fv;
									const int px = (int)((x - floorf(x)) * (float)im.w) % im.w, py = (int)((y - floorf(y)) * (float)im.h) % im.h;
									im.rgba[((size_t)py * im.w + px) * 4 + 3] = 0;
								}
						}
						p.blend = atoi(hole) == 2;
					}
					printf("%s", controllerPaintNotes(md).c_str());
				}
				in.heldButtons = getenv("LOLVR_TENU") ? (uint32_t)strtoul(getenv("LOLVR_TENU"), nullptr, 0) : 0;
				scene.setController(h, md);
				if (const char *t = getenv("LOLVR_PENCHE")) { // (1.34.1 : joystick x y, gâchette, grip, les mêmes pour les deux mains)
					in.controllerKnown[h] = in.controllerKnown[h] && sscanf(t, "%f,%f,%f,%f", &in.stickAt[h][0], &in.stickAt[h][1], &in.pull[h], &in.squeeze[h]) == 4;
				}
				if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
				ui.update(in, uo, st);
				for (int g = 0; g <= h; g++) {
					st.controllers[g] = uo.controls[g];
					st.controllers[g].visible = uo.controlsShown;
					st.controllers[g].dressed = in.controllerKnown[g];
				}
			}
		}
		if (getenv("LOLVR_DECOLLE") && getenv("LOLVR_COLONNE")) { // (1.26) le sac et le livre décollés
			if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
			ui.update(in, uo, st);
			ui.placement[kPanelInventory].a += 0.25f;
			ui.placement[kPanelSpells].a += 0.95f;
			ui.placement[kPanelSpells].b += 0.25f;
			ui.setColumnOff(true, true, 2);
			if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
			ui.update(in, uo, st);
			if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
			ui.update(in, uo, st);
		}
		if (getenv("LOLVR_MAGIE") && getenv("LOLVR_COLONNE")) { // (1.25.1) chaque niveau, visé dans la colonne : l'endroit du jeu qui reçoit le clic
			for (const SceneState::Panel &p : st.panels)
				if (p.visible && p.texW == 72)
					for (int k = 0; k < 4; k++) {
						UiFrameInput a = in;
						UiFrameOutput ao;
						SceneState as;
						const Vec3 at = p.center + p.right * ((55.0f / 33.0f - 1.0f) * p.halfW) + p.up * ((1.0f - (36.0f + 1.0f + 8.0f * (float)k + 4.0f) / 53.0f) * p.halfH);
						a.aimValid = true;
						a.tip = a.headPos;
						a.dir = normalize(at - a.tip);
						ui.update(a, ao, as);
						printf("niveau %d : jeu x %.1f y %.1f, clic %d%s\n", k + 1, ao.gu * 320.0f, ao.gv * 200.0f, (int)(ao.pointerValid && ao.buttonsToGame), (int)(ao.gv * 200.0f - 144.0f) / 8 == k ? "" : " FAUX");
					}
			if (getenv("LOLVR_LIVRE_HAUT")) ui.setBookTop(true); // (1.32)
			ui.update(in, uo, st);
		}
		if (getenv("LOLVR_COLONNE")) // (dans le donjon, rien du décor ne passe devant les fenêtres)
			for (SceneState::Panel &p : st.panels)
				p.onTop = true;
		if ((getenv("LOLVR_COLONNE") && !getenv("LOLVR_CLASSIQUE")) || getenv("LOLVR_SANS_ECRAN")) // (comme en immersif : pas de grand écran)
			st.screenVisible = false;
		st.screenCurved = getenv("LOLVR_COURBE") != nullptr; // (1.18) le grand écran courbé
		if (const char *ge = getenv("LOLVR_GESTE")) { // (essai) les gestes : la lame (1) ou la flèche (2) à droite, la lumière du sort à gauche
			st.bladeHand = 1;
			st.bladeShoots = atoi(ge) == 2;
			st.orbHand = 0;
			st.orbLevel = atoi(ge);
			st.orbAge = 1.0f;
		}
		if (st.cinema > 0.0f) {
			st.cinemaPos = in.screenPos;
			st.cinemaRot = st.screenRot;
			st.cinemaRadius = cineR;
			st.cinemaHalfAngle = atanf(in.dispW * 0.5f / cineR);
			st.cinemaHalfH = in.dispH * 0.5f;
			st.cinemaRect[0] = rect[0]; st.cinemaRect[1] = rect[1]; st.cinemaRect[2] = rect[0] + rect[2]; st.cinemaRect[3] = rect[1] + rect[3];
			st.cinemaScreenAlpha = 1.0f;
			st.panels[SceneState::kMaxPanels - 2] = SceneState::Panel();
			st.cinemaBandFrac = 0.0f;
			st.cinemaVoid = {0.006f, 0.004f, 0.003f};
			st.cinemaEdge[0] = {0.30f, 0.12f, 0.04f}; st.cinemaEdge[1] = {0.05f, 0.10f, 0.30f};
			st.cinemaEdge[2] = {0.20f, 0.20f, 0.20f}; st.cinemaEdge[3] = {0.04f, 0.25f, 0.06f};
		}
		st.hitValid = uo.hitValid;
		st.hit = uo.hit;
		st.hitRight = uo.hitRight;
		st.hitUp = uo.hitUp;
		st.hitRadius = uo.hitRadius;
		st.pointerLong = uo.pointerLong;
		st.clickPulse = 0.3f;
		// Changement de thème : attendre la tâche de fond
		for (int i = 0; i < 4000; i++) {
			scene.prepare(st);
			st.time += 0.016;
			if (i > 2 && scene.ready())
				break;
			usleep(2000);
		}
		for (int i = 0; i < 150; i++) {
			usleep(3000);
			scene.prepare(st);
		}
		Quat rot = multiply(quatYaw(sh.yawDeg * 3.14159265f / 180.0f), quatAxisAngle({1, 0, 0}, sh.pitchDeg * 3.14159265f / 180.0f));
		Mat4 view = viewFromPose(sh.eye, rot);
		float th = sh.tanHalf, tv = th * (float)H / (float)W;
		Mat4 proj = projectionFromTangents(-th, th, -tv, tv, 0.05f, 100.0f);
		// (1.30.2) Les menus de l'app sur leur propre couche (LOLVR_FLOU=1 : dans l'image 3D, comme avant)
		static GLuint sharpTex[2] = {0, 0}, sharpFb = 0;
		const SceneState::Panel *sharp[2] = {nullptr, nullptr};
		for (int k = 0; k < 2; k++) {
			st.sharpReady[k] = false;
			if (getenv("LOLVR_FLOU"))
				continue;
			const SceneState::Panel *pn = nullptr;
			for (const SceneState::Panel &q : st.panels)
				if (q.visible && q.sharp == k)
					pn = &q;
			if (!pn)
				continue;
			const int n = std::min(1440 / pn->texW, 1440 / pn->texH);
			if (!sharpFb)
				glGenFramebuffers(1, &sharpFb);
			if (sharpTex[k])
				glDeleteTextures(1, &sharpTex[k]);
			glGenTextures(1, &sharpTex[k]);
			glBindTexture(GL_TEXTURE_2D, sharpTex[k]);
			glTexStorage2D(GL_TEXTURE_2D, 1, GL_SRGB8_ALPHA8, pn->texW * n, pn->texH * n);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glBindFramebuffer(GL_FRAMEBUFFER, sharpFb);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sharpTex[k], 0);
			sharp[k] = scene.renderSharp(st, k, pn->texW * n, pn->texH * n);
			st.sharpReady[k] = sharp[k] != nullptr;
			// (l'orientation donnée au casque : la même que celle du panneau)
			const Quat q = quatBasis(pn->right, pn->up);
			if (length(rotate(q, {1, 0, 0}) - pn->right) > 0.01f || length(rotate(q, {0, 1, 0}) - pn->up) > 0.01f) {
				fprintf(stderr, "couche nette : orientation fausse, ÉCHEC\n");
				return 1;
			}
		}
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glViewport(0, 0, W, H);
		scene.render(view, proj, st);
		// Compositeur simulé : image du jeu sous le décor, puis faux passthrough sous le tout.
		glEnable(GL_BLEND);
		glBlendFunc(GL_ONE_MINUS_DST_ALPHA, GL_ONE);
		glUseProgram(under);
		glBindVertexArray(qvao);
		for (int k = 0; k < 2; k++)
			if (st.sharpReady[k]) {
				Mat4 fit = identity();
				fit.m[0] = 2.0f * (sharp[k]->halfW + sharp[k]->border);
				fit.m[5] = 2.0f * (sharp[k]->halfH + sharp[k]->border) / 0.75f;
				Mat4 mvp = multiply(multiply(multiply(proj, view), poseMatrix(sharp[k]->center, quatBasis(sharp[k]->right, sharp[k]->up), 1.0f)), fit);
				glUniformMatrix4fv(glGetUniformLocation(under, "uMvp"), 1, GL_FALSE, mvp.m);
				glUniform4f(glGetUniformLocation(under, "uRect"), 0, 1, 1, -1);
				glUniform1f(glGetUniformLocation(under, "uMode"), 0.0f);
				glActiveTexture(GL_TEXTURE0);
				glBindTexture(GL_TEXTURE_2D, sharpTex[k]);
				glDrawArrays(GL_TRIANGLES, 0, 6);
			}
		if (Scene::usesQuadLayer(sh.env) && st.cinema <= 0.0f) {
			// Le quad de test mesure 1 x 0,75 : on l'étire à la taille réelle de la vue affichée.
			Mat4 stretch = identity();
			stretch.m[0] = quadW;
			stretch.m[5] = quadH / 0.75f;
			Mat4 mvp = multiply(multiply(multiply(proj, view), poseMatrix(st.screenPos, st.screenRot, 1.0f)), stretch);
			glUniformMatrix4fv(glGetUniformLocation(under, "uMvp"), 1, GL_FALSE, mvp.m);
			glUniform4f(glGetUniformLocation(under, "uRect"), rect[0], rect[1], rect[2], rect[3]);
			glUniform1f(glGetUniformLocation(under, "uMode"), 0.0f);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, game);
			glDrawArrays(GL_TRIANGLES, 0, 6);
		}
		if (!isLibraryEnv(sh.env)) {
			Mat4 full = identity();
			full.m[0] = 2.0f;
			full.m[5] = 2.0f / 0.75f;
			glUniformMatrix4fv(glGetUniformLocation(under, "uMvp"), 1, GL_FALSE, full.m);
			glUniform4f(glGetUniformLocation(under, "uRect"), 0, 0, 1, 1);
			glUniform1f(glGetUniformLocation(under, "uMode"), 1.0f);
			glDrawArrays(GL_TRIANGLES, 0, 6);
		}
		glDisable(GL_BLEND);
		glBindVertexArray(0);
		glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
		std::string path = out + "/" + sh.name + ".ppm";
		FILE *f = fopen(path.c_str(), "wb");
		fprintf(f, "P6\n%d %d\n255\n", W, H);
		for (int y = H - 1; y >= 0; y--)
			for (int x = 0; x < W; x++)
				fwrite(&buf[(y * W + x) * 4], 1, 3, f);
		fclose(f);
		fprintf(stderr, "écrit %s (GL %x)\n", path.c_str(), glGetError());
		if (sh.mode == 7) {
			const uint8_t *c = &buf[((H / 2) * W + W / 2) * 4], *e = &buf[((H / 2) * W + W / 2 + (int)(W * 0.083f)) * 4];
			const bool ok = c[0] > 150 && c[1] < 80 && c[2] < 80 && !(e[0] > 150 && e[1] < 80 && e[2] < 80);
			fprintf(stderr, "curseur : centre %d,%d,%d, coin %d,%d,%d %s\n", c[0], c[1], c[2], e[0], e[1], e[2], ok ? "ok" : "ÉCHEC");
			if (!ok)
				return 1;
			st.panels[SceneState::kMaxPanels - 1].visible = false;
		}
	}
	return 0;
}

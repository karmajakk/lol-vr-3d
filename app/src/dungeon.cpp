// lol-vr-3d — rendu du donjon en 3D. Voir dungeon.h.
#include "dungeon.h"

#include <GLES3/gl3.h>
#include <math.h>
#include <string>

#ifdef __ANDROID__
#include <android/log.h>
#define DUNGEON_LOG(...) __android_log_print(ANDROID_LOG_INFO, "lolvr-dungeon", __VA_ARGS__)
#else
#include <stdio.h>
#define DUNGEON_LOG(...) (fprintf(stderr, __VA_ARGS__), fprintf(stderr, "\n"))
#endif

namespace lolvr {

namespace {

const char *kVs = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aUvl;
layout(location = 2) in float aShade;
uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec3 uEye;
out vec3 vUvl;
out float vShade;
out float vDist;
void main() {
	vec4 w = uModel * vec4(aPos, 1.0);
	vUvl = aUvl;
	vShade = aShade;
	vDist = distance(w.xyz, uEye);
	gl_Position = uViewProj * w;
}
)";

const char *kFs = R"(
precision highp float;
precision highp sampler2DArray;
uniform sampler2DArray uTex;
uniform float uLight;
uniform float uReach;
uniform mat3 uTintM;
uniform float uTintW;
uniform float uGamma; // la luminosité (le confort) : < 1 éclaircit les ombres
in vec3 vUvl;
in float vShade;
in float vDist;
out vec4 oColor;
void main() {
	vec4 t = texture(uTex, vUvl);
	if (t.a < 0.5)
		discard;
	vec3 c = t.rgb;
	// (un sort qui change les couleurs de toute la vue, Freeze : tout en bleu, comme la palette du jeu ;
	// avant le passage en linéaire, la palette est en sRGB)
	c = mix(c, clamp(uTintM * c, 0.0, 1.0), uTintW);
#ifdef MANUAL_SRGB
	c = pow(c, vec3(2.2));
#endif
	if (vShade > 1.5) {
		// Le ciel : pas de pénombre.
		c *= (vShade - 2.0) * uLight;
	} else {
		// Comme dans le jeu : bien éclairé tout près, la pénombre gagne en trois ou quatre pas ;
		// dans un lieu sombre, la lanterne dit jusqu'où l'on voit (éteinte : une pénombre, au loin un
		// reste de lueur, comme dans le jeu).
		float k = clamp(1.15 - vDist / uReach, 0.0, 1.0);
		k = k * k * (3.0 - 2.0 * k);
		c *= vShade * uLight * mix(uReach < 5.5 ? 0.10 : 0.04, uReach < 5.5 ? 0.75 : 1.0, k);
	}
	c = pow(max(c, vec3(0.0)), vec3(uGamma));
#ifdef MANUAL_SRGB
	c = pow(c, vec3(1.0 / 2.2));
#endif
	oColor = vec4(c, 1.0);
}
)";

GLuint compileShader(GLenum type, const std::string &src) {
	GLuint s = glCreateShader(type);
	const char *p = src.c_str();
	glShaderSource(s, 1, &p, nullptr);
	glCompileShader(s);
	GLint ok = 0;
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[2048] = {0};
		glGetShaderInfoLog(s, sizeof(log) - 1, nullptr, log);
		DUNGEON_LOG("erreur de shader (donjon) : %s", log);
	}
	return s;
}

} // namespace

struct Dungeon::Impl {
	bool srgb = false;
	GLuint program = 0, vao = 0, vbo = 0, tex = 0;
	GLuint spriteVao = 0, spriteVbo = 0, spriteTex = 0, effectTex = 0;
	bool effectOn = false;
	int effectMode = 0;
	float effectX = 0, effectZ = 0;
	int effectDir = 0;
	std::vector<DungeonSprite> sprites;
	GLint uViewProj = -1, uModel = -1, uEye = -1, uLight = -1, uReach = -1, uTex = -1, uTintM = -1, uTintW = -1, uGamma = -1;
	GLsizei count = 0;
	int layers = 0;
};

Dungeon::Dungeon() : d(new Impl()) {}

Dungeon::~Dungeon() {
	delete d;
}

bool Dungeon::init(bool srgbTarget) {
	d->srgb = srgbTarget;
	std::string head = "#version 300 es\n";
	if (!srgbTarget)
		head += "#define MANUAL_SRGB 1\n";
	d->program = glCreateProgram();
	GLuint v = compileShader(GL_VERTEX_SHADER, head + kVs);
	GLuint f = compileShader(GL_FRAGMENT_SHADER, head + kFs);
	glAttachShader(d->program, v);
	glAttachShader(d->program, f);
	glLinkProgram(d->program);
	glDeleteShader(v);
	glDeleteShader(f);
	GLint ok = 0;
	glGetProgramiv(d->program, GL_LINK_STATUS, &ok);
	if (!ok) {
		DUNGEON_LOG("erreur de liaison (donjon)");
		return false;
	}
	d->uViewProj = glGetUniformLocation(d->program, "uViewProj");
	d->uModel = glGetUniformLocation(d->program, "uModel");
	d->uEye = glGetUniformLocation(d->program, "uEye");
	d->uLight = glGetUniformLocation(d->program, "uLight");
	d->uReach = glGetUniformLocation(d->program, "uReach");
	d->uTintM = glGetUniformLocation(d->program, "uTintM");
	d->uTintW = glGetUniformLocation(d->program, "uTintW");
	d->uGamma = glGetUniformLocation(d->program, "uGamma");
	d->uTex = glGetUniformLocation(d->program, "uTex");
	glGenVertexArrays(1, &d->vao);
	glGenBuffers(1, &d->vbo);
	glBindVertexArray(d->vao);
	glBindBuffer(GL_ARRAY_BUFFER, d->vbo);
	const GLsizei stride = (GLsizei)sizeof(DungeonVertex);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const void *)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void *)12);
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, stride, (const void *)24);
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	// Monstres et objets
	glGenVertexArrays(1, &d->spriteVao);
	glGenBuffers(1, &d->spriteVbo);
	glBindVertexArray(d->spriteVao);
	glBindBuffer(GL_ARRAY_BUFFER, d->spriteVbo);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const void *)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void *)12);
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, stride, (const void *)24);
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glGenTextures(1, &d->spriteTex);
	glBindTexture(GL_TEXTURE_2D_ARRAY, d->spriteTex);
	glTexStorage3D(GL_TEXTURE_2D_ARRAY, 1, d->srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, kSpriteTexW, kSpriteTexH, kMaxSprites + 1); // + les effets des sorts
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	glGenTextures(1, &d->effectTex);
	glBindTexture(GL_TEXTURE_2D_ARRAY, d->effectTex);
	glTexStorage3D(GL_TEXTURE_2D_ARRAY, 1, d->srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, kEffectW, kEffectH, 1);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	return true;
}

void Dungeon::setSpriteImage(int layer, const uint8_t *rgba) {
	if (!d->spriteTex || layer < 0 || layer >= kMaxSprites)
		return;
	glBindTexture(GL_TEXTURE_2D_ARRAY, d->spriteTex);
	glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, layer, kSpriteTexW, kSpriteTexH, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

void Dungeon::setEffect(const uint8_t *rgba, float partyX, float partyZ, int dir, int mode) {
	d->effectOn = rgba != nullptr && d->effectTex;
	if (!d->effectOn)
		return;
	d->effectMode = mode;
	d->effectX = partyX;
	d->effectZ = partyZ;
	d->effectDir = dir & 3;
	glBindTexture(GL_TEXTURE_2D_ARRAY, d->effectTex);
	glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, kEffectW, kEffectH, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

void Dungeon::setSprites(const std::vector<DungeonSprite> &sprites) {
	d->sprites = sprites;
}

void Dungeon::setTextures(const DungeonTextures &tex) {
	if (d->tex) {
		glDeleteTextures(1, &d->tex);
		d->tex = 0;
	}
	d->layers = tex.layers;
	if (tex.layers <= 0)
		return;
	glGenTextures(1, &d->tex);
	glBindTexture(GL_TEXTURE_2D_ARRAY, d->tex);
	const int levels = 8; // 128 -> 1
	glTexStorage3D(GL_TEXTURE_2D_ARRAY, levels, d->srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, kDunTexSize, kDunTexSize, tex.layers);
	glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, kDunTexSize, kDunTexSize, tex.layers, GL_RGBA, GL_UNSIGNED_BYTE, tex.rgba.data());
	glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
	// Pixels nets de près, sans scintillement de loin.
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

void Dungeon::setMesh(const std::vector<DungeonVertex> &verts) {
	glBindBuffer(GL_ARRAY_BUFFER, d->vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(DungeonVertex)), verts.empty() ? nullptr : verts.data(), GL_STATIC_DRAW);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	d->count = (GLsizei)verts.size();
}

bool Dungeon::hasContent() const {
	return d->program && d->tex && d->count > 0;
}

void Dungeon::render(const Mat4 &viewProj, const Mat4 &model, Vec3 eye, float light, float reach, const float *tint, float gamma) const {
	if (!hasContent())
		return;
	glUseProgram(d->program);
	glUniformMatrix4fv(d->uViewProj, 1, GL_FALSE, viewProj.m);
	glUniformMatrix4fv(d->uModel, 1, GL_FALSE, model.m);
	glUniform3f(d->uEye, eye.x, eye.y, eye.z);
	glUniform1f(d->uLight, light);
	glUniform1f(d->uReach, reach);
	glUniform1f(d->uGamma, gamma);
	{
		// (tint : la matrice par lignes, puis sa part ; GLSL la veut par colonnes)
		static const float ident[10] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0};
		const float *t = tint ? tint : ident;
		glUniformMatrix3fv(d->uTintM, 1, GL_TRUE, t);
		glUniform1f(d->uTintW, t[9]);
	}
	glUniform1i(d->uTex, 0);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D_ARRAY, d->tex);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	glFrontFace(GL_CCW);
	glDisable(GL_BLEND);
	glBindVertexArray(d->vao);
	glDrawArrays(GL_TRIANGLES, 0, d->count);

	// Monstres et objets, tournés vers l'œil (repère du niveau : on y ramène la position de l'œil).
	if (!d->sprites.empty() && d->spriteTex) {
		Vec3 c0{model.m[0], model.m[1], model.m[2]}, c1{model.m[4], model.m[5], model.m[6]}, c2{model.m[8], model.m[9], model.m[10]};
		Vec3 rel = eye - Vec3{model.m[12], model.m[13], model.m[14]};
		Vec3 cam{dot(c0, rel), dot(c1, rel), dot(c2, rel)};
		std::vector<DungeonVertex> v;
		v.reserve(d->sprites.size() * 6);
		auto put = [&](float x, float y, float z, float u, float vv, float layer) {
			DungeonVertex dv;
			dv.pos[0] = x; dv.pos[1] = y; dv.pos[2] = z;
			dv.uvl[0] = u; dv.uvl[1] = vv; dv.uvl[2] = layer;
			dv.shade = 1.0f;
			v.push_back(dv);
		};
		for (const DungeonSprite &s : d->sprites) {
			float tx = cam.x - s.x, tz = cam.z - s.z;
			float tl = sqrtf(tx * tx + tz * tz);
			if (tl < 1e-3f)
				continue;
			// Droite de l'image, vue de l'œil : perpendiculaire au regard, à l'horizontale. Un monstre ou un
			// personnage reste à plat dans la vue du groupe, comme le jeu le dessine : il ne pivote pas
			// vers nous, il se tourne (change d'image) comme dans le jeu.
			float rx = tz / tl, rz = -tx / tl;
			if (s.faceParty) {
				rx = partyRx;
				rz = partyRz;
			}
			float cx = s.x + rx * s.offset, cz = s.z + rz * s.offset;
			float hw = s.width * 0.5f;
			float y0 = s.ceiling ? kWallHeight - s.height : s.base, y1 = y0 + s.height;
			float L = (float)s.layer;
			float ax = cx - rx * hw, az = cz - rz * hw, bx = cx + rx * hw, bz = cz + rz * hw;
			put(ax, y0, az, s.u0, s.v1, L);
			put(bx, y0, bz, s.u1, s.v1, L);
			put(bx, y1, bz, s.u1, s.v0, L);
			put(ax, y0, az, s.u0, s.v1, L);
			put(bx, y1, bz, s.u1, s.v0, L);
			put(ax, y1, az, s.u0, s.v0, L);
		}
		if (!v.empty()) {
			glBindBuffer(GL_ARRAY_BUFFER, d->spriteVbo);
			glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(v.size() * sizeof(DungeonVertex)), v.data(), GL_STREAM_DRAW);
			glBindBuffer(GL_ARRAY_BUFFER, 0);
			glDisable(GL_CULL_FACE);
			glBindTexture(GL_TEXTURE_2D_ARRAY, d->spriteTex);
			glBindVertexArray(d->spriteVao);
			glDrawArrays(GL_TRIANGLES, 0, (GLsizei)v.size());
			glEnable(GL_CULL_FACE);
		}
	}
	// Les effets d'un sort : la vue du jeu (176 x 120) remise à sa place, là où le jeu la montre — le
	// mur d'une case devant (128 x 96 pixels) à une demi-case du groupe. Toujours visibles.
	if (d->effectOn && d->effectTex) {
		static const int dx[4] = {0, 1, 0, -1}, dz[4] = {-1, 0, 1, 0};
		const float S = kBlockSize;
		float fx = (float)dx[d->effectDir], fz = (float)dz[d->effectDir], rx = -fz, rz = fx;
		// Tout l'écran du jeu, posé au milieu de la case devant, debout sur le sol : la ligne où le jeu pose
		// les pieds de ce qui se tient au milieu de la case devant (Scotia, ligne 95) touche le sol en 3D,
		// et un personnage que le jeu dessine en gros plan — Scotia, 73 pixels de haut — fait à peu près
		// la taille des gardes en 3D (1,85 m). (Le centre de la vue en x 200 ; les pixels du jeu, 1,2 fois
		// plus hauts que larges.) Avant : 2 m de haut, flottant à 25 cm du sol.
		// (Scotia : une femme de taille ordinaire, 1,65 m pour ses 73 pixels ; les sorts gardent l'échelle des
		// gardes. L'éclair, que le jeu dessine au bas de sa vue : remonté là où le jeu le montre, la ligne
		// d'horizon de la vue — la ligne 56, le milieu du mur d'en face — à la hauteur de ses yeux.)
		const float kv = (d->effectMode == kEffectPerson ? 1.65f : 1.85f) / 73.0f, kh = kv / 1.2f;
		const float floorRow = d->effectMode == kEffectRaised ? 56.0f + kWallHeight * 0.5f / kv : 95.5f;
		float cx = d->effectX + fx * S, cz = d->effectZ + fz * S;
		float l0 = -200.0f * kh, l1 = 120.0f * kh;
		auto rowY = [&](float r) { return (floorRow - r) * kv; };
		float yTop = rowY(0.0f), yBot = rowY(200.0f);
		float vb = 1.0f, L = 0.0f;
		std::vector<DungeonVertex> v;
		auto put = [&](float lat, float y, float u, float vv) {
			DungeonVertex dv;
			dv.pos[0] = cx + rx * lat; dv.pos[1] = y; dv.pos[2] = cz + rz * lat;
			dv.uvl[0] = u; dv.uvl[1] = vv; dv.uvl[2] = L;
			dv.shade = 3.0f; // pas de pénombre due à la distance
			v.push_back(dv);
		};
		if (d->effectMode == kEffectRaised) {
			// L'éclair : le jeu le dessine sur le sol de sa vue, du milieu de la vue jusqu'en bas, vers le
			// groupe. Chaque pixel de la vue est reposé là où son rayon (depuis l'œil du jeu, au milieu de la
			// case du groupe, à 1,35 m) touche le sol ; au-dessus, un mur debout à 6 m. Vu des yeux, l'éclair
			// garde la forme du jeu, couché sur les dalles, sans rien dans l'interface.
			// (0.80 : non plus sur le sol mais couché à hauteur des mains, à 1 m : il part des mains et file
			// droit devant ; même projection depuis l'œil, donc la même forme que dans le jeu)
			const float eye = 1.35f, hands = 1.0f, fCols = 64.0f, fRows = 64.0f / 1.2f, dMax = 6.0f;
			const float rCut = 56.0f + (eye - hands) * fRows / dMax;
			auto at = [&](float x, float r, float &lat, float &y, float &dd) {
				dd = r > rCut ? (eye - hands) * fRows / (r - 56.0f) : dMax;
				lat = (x - 200.0f) / fCols * dd;
				y = r > rCut ? hands : eye + dd * (56.0f - r) / fRows;
			};
			auto put3 = [&](float x, float r) {
				float lat, y, dd;
				at(x, r, lat, y, dd);
				DungeonVertex dv;
				dv.pos[0] = d->effectX + fx * dd + rx * lat; dv.pos[1] = y; dv.pos[2] = d->effectZ + fz * dd + rz * lat;
				dv.uvl[0] = x / 320.0f; dv.uvl[1] = r / 200.0f; dv.uvl[2] = L;
				dv.shade = 3.0f;
				v.push_back(dv);
			};
			std::vector<float> rows = {0.0f, rCut};
			for (float r = floorf(rCut) + 1.0f; r < 120.0f; r += 1.0f)
				rows.push_back(r);
			rows.push_back(120.0f);
			for (size_t i = 0; i + 1 < rows.size(); i++)
				for (float x = 112.0f; x < 288.0f; x += 8.0f) {
					const float r0 = rows[i], r1 = rows[i + 1], x1 = x + 8.0f;
					put3(x, r1); put3(x1, r1); put3(x1, r0);
					put3(x, r1); put3(x1, r0); put3(x, r0);
				}
		} else {
		// (sous la vue, les portraits d'où partent les boules de feu : tassés, juste sous la vue, et non
		// loin sous le sol)
		const float yMid = rowY(120.0f), vm = 120.0f / 200.0f;
		yBot = yMid - (yMid - yBot) * 0.4f;
		put(l0, yMid, 0, vm); put(l1, yMid, 1, vm); put(l1, yTop, 1, 0);
		put(l0, yMid, 0, vm); put(l1, yTop, 1, 0); put(l0, yTop, 0, 0);
		put(l0, yBot, 0, vb); put(l1, yBot, 1, vb); put(l1, yMid, 1, vm);
		put(l0, yBot, 0, vb); put(l1, yMid, 1, vm); put(l0, yMid, 0, vm);
		}
		glBindBuffer(GL_ARRAY_BUFFER, d->spriteVbo);
		glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(v.size() * sizeof(DungeonVertex)), v.data(), GL_STREAM_DRAW);
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glDisable(GL_CULL_FACE);
		glDisable(GL_DEPTH_TEST);
		glBindTexture(GL_TEXTURE_2D_ARRAY, d->effectTex);
		glBindVertexArray(d->spriteVao);
		glDrawArrays(GL_TRIANGLES, 0, (GLsizei)v.size());
		glEnable(GL_DEPTH_TEST);
		glEnable(GL_CULL_FACE);
	}
	glBindVertexArray(0);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

} // namespace lolvr

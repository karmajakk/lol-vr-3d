// lol-vr — objets attachés à l'écran (cadre, moniteur cathodique) et aux mains (gants).

#include "room.h"

#include <algorithm>

namespace lolvr {

namespace {

const float kPi = 3.14159265f;
float rad(float deg) { return deg * kPi / 180.0f; }

const Vec3 kBrass = {0.85f, 0.62f, 0.25f};

// Ellipsoïde (sphère aplatie) centré en c.
void ellipsoid(MeshBuilder &mb, Vec3 c, Vec3 r, const Material &m, int rings = 6, int segs = 10) {
	auto point = [&](int i, int j, Vec3 &p, Vec3 &n) {
		float a = -kPi * 0.5f + kPi * (float)i / (float)rings;
		float b = 2.0f * kPi * (float)j / (float)segs;
		Vec3 u{cosf(a) * cosf(b), sinf(a), cosf(a) * sinf(b)};
		p = c + mul(u, r);
		n = normalize(Vec3{u.x / r.x, u.y / r.y, u.z / r.z});
	};
	for (int i = 0; i < rings; i++)
		for (int j = 0; j < segs; j++) {
			Vec3 p00, p01, p10, p11, n00, n01, n10, n11;
			point(i, j, p00, n00);
			point(i, j + 1, p01, n01);
			point(i + 1, j, p10, n10);
			point(i + 1, j + 1, p11, n11);
			float u0 = (float)j / segs * 2.0f, u1 = (float)(j + 1) / segs * 2.0f, v0 = (float)i / rings, v1 = (float)(i + 1) / rings;
			mb.vertex(p01, n01, u1, v0, m);
			mb.vertex(p00, n00, u0, v0, m);
			mb.vertex(p10, n10, u0, v1, m);
			mb.vertex(p01, n01, u1, v0, m);
			mb.vertex(p10, n10, u0, v1, m);
			mb.vertex(p11, n11, u1, v1, m);
		}
}

// Disque plein de normale n.
void disc(MeshBuilder &mb, Vec3 c, Vec3 n, float r, const Material &m, int segs = 10) {
	Vec3 ref = fabsf(n.y) > 0.9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
	Vec3 z = normalize(cross(ref, n));
	Vec3 x = cross(n, z);
	const float uv[6] = {0.5f, 0.5f, 0.6f, 0.5f, 0.5f, 0.6f};
	for (int i = 0; i < segs; i++) {
		float a0 = (float)i / segs * 2.0f * kPi, a1 = (float)(i + 1) / segs * 2.0f * kPi;
		Vec3 d0 = x * cosf(a0) + z * sinf(a0), d1 = x * cosf(a1) + z * sinf(a1);
		mb.tri(c, c + d1 * r, c + d0 * r, n, uv, m);
	}
}

// Rosace en laiton avec un cabochon, face vers +z, centrée en c.
void rosette(MeshBuilder &mb, Vec3 c, float r, Vec3 gem, float gemGlow) {
	Mat4 saved = mb.xf;
	mb.setTransform(multiply(saved, poseMatrix(c, quatAxisAngle({1, 0, 0}, rad(90.0f)))));
	const ProfilePoint p[] = {{r, 0.0f}, {r, r * 0.20f}, {r * 0.80f, r * 0.42f}, {r * 0.55f, r * 0.36f}, {r * 0.50f, r * 0.50f}};
	mb.lathe({0, 0, 0}, p, 5, 12, mat(kTexMetal, kBrass, 6.0f, 0.03f));
	ProfilePoint g[5];
	for (int i = 0; i < 5; i++) {
		float a = kPi * 0.5f * (float)i / 4.0f;
		g[i] = {cosf(a) * r * 0.50f, r * 0.45f + sinf(a) * r * 0.42f};
	}
	mb.lathe({0, 0, 0}, g, 5, 10, mat(kTexWhite, gem, 1.0f, gemGlow));
	mb.setTransform(saved);
}

} // namespace

void buildScreenFrame(MeshBuilder &mb, float aspect) {
	mb.verts.clear();
	mb.resetTransform();
	const float w = 1.0f, h = aspect;
	// Le bord intérieur part exactement du bord de l'image : aucun pixel du jeu n'est caché.
	// (1.13) Deux fois moins large qu'avant (4,6 % de l'image au lieu de 9,2 %), pour l'accompagner sans l'écraser : une
	// gorge sombre contre l'image, un filet d'or fin, une bande de bois, puis la baguette d'or du bord. L'or paraît plus
	// clair à côté du sombre. Quatre petites rosaces aux coins, plus de fleurons ni de volutes.
	const Material dark = mat(kTexWood, {0.46f, 0.22f, 0.17f}, 3.0f), gold = mat(kTexGold, {1.12f, 1.08f, 1.0f});
	const ProfilePoint inner[] = {{0.000f, -0.002f}, {0.000f, 0.006f}, {0.004f, 0.009f}};
	const ProfilePoint bead[] = {{0.004f, 0.009f}, {0.006f, 0.015f}, {0.010f, 0.017f}, {0.014f, 0.014f}, {0.015f, 0.010f}};
	const ProfilePoint band[] = {{0.015f, 0.010f}, {0.022f, 0.008f}, {0.030f, 0.012f}};
	const ProfilePoint edge[] = {{0.030f, 0.012f}, {0.031f, 0.021f}, {0.036f, 0.026f}, {0.042f, 0.023f}, {0.046f, 0.012f}, {0.046f, -0.016f}};
	mb.frame(w, h, inner, 3, dark, 4.2f);
	mb.frame(w, h, bead, 5, gold, 4.2f);
	mb.frame(w, h, band, 3, dark, 4.2f);
	mb.frame(w, h, edge, 6, gold, 4.2f);
	// Dos du cadre
	mb.box({0, 0, -0.012f}, {w * 0.5f + 0.046f, h * 0.5f + 0.046f, 0.005f}, mat(kTexWood, {0.5f, 0.45f, 0.42f}, 2.0f), 16);
	// Rosaces d'angle
	const Vec3 sapphire{0.15f, 0.30f, 0.90f};
	for (int i = 0; i < 4; i++) {
		float sx = (i & 1) ? 1.0f : -1.0f, sy = (i & 2) ? 1.0f : -1.0f;
		rosette(mb, {sx * (w * 0.5f + 0.024f), sy * (h * 0.5f + 0.024f), 0.018f}, 0.020f, sapphire, 0.45f);
	}
}

// (1.18) Courbe un objet bâti dans le plan de l'écran (largeur 1), comme l'écran lui-même : x devient un arc. Les longs
// triangles sont d'abord coupés tous les 5 % de la largeur, aux mêmes endroits pour tous (sans fente entre eux).
void bendMesh(MeshBuilder &mb, float radius) {
	const float step = 0.05f, A = atanf(0.5f / radius);
	typedef Vertex V;
	auto mix = [](const V &a, const V &b, float t) {
		V v = a;
		for (int k = 0; k < 3; k++) {
			v.pos[k] = a.pos[k] + (b.pos[k] - a.pos[k]) * t;
			v.normal[k] = a.normal[k] + (b.normal[k] - a.normal[k]) * t;
			v.uvl[k] = a.uvl[k] + (b.uvl[k] - a.uvl[k]) * t;
		}
		v.ao = (uint8_t)((float)a.ao + ((float)b.ao - (float)a.ao) * t);
		return v;
	};
	std::vector<V> out;
	std::vector<V> poly, left, right;
	for (size_t i = 0; i + 2 < mb.verts.size(); i += 3) {
		poly.assign(mb.verts.begin() + (long)i, mb.verts.begin() + (long)i + 3);
		auto emit = [&](const std::vector<V> &p) {
			for (size_t k = 1; k + 1 < p.size(); k++) {
				out.push_back(p[0]);
				out.push_back(p[k]);
				out.push_back(p[k + 1]);
			}
		};
		float x0 = 1e9f, x1 = -1e9f;
		for (const V &v : poly) {
			x0 = fminf(x0, v.pos[0]);
			x1 = fmaxf(x1, v.pos[0]);
		}
		for (float cut = (floorf(x0 / step) + 1.0f) * step; cut < x1 - 1e-5f && poly.size() >= 3; cut += step) {
			left.clear();
			right.clear();
			for (size_t k = 0; k < poly.size(); k++) {
				const V &a = poly[k], &b = poly[(k + 1) % poly.size()];
				const float da = a.pos[0] - cut, db = b.pos[0] - cut;
				if (da <= 0.0f)
					left.push_back(a);
				if (da >= 0.0f)
					right.push_back(a);
				if ((da < 0.0f && db > 0.0f) || (da > 0.0f && db < 0.0f)) {
					const V m = mix(a, b, da / (da - db));
					left.push_back(m);
					right.push_back(m);
				}
			}
			emit(left);
			poly = right;
		}
		emit(poly);
	}
	for (V &v : out) {
		const float a = v.pos[0] * 2.0f * A, z = v.pos[2], ca = cosf(a), sa = sinf(a);
		const float nx = v.normal[0], nz = v.normal[2];
		v.pos[0] = (radius - z) * sa;
		v.pos[2] = radius - (radius - z) * ca;
		v.normal[0] = nx * ca - nz * sa;
		v.normal[2] = nx * sa + nz * ca;
	}
	mb.verts.swap(out);
}

Vec3 crtLedPosition() {
	return {0.47f, -0.508f, 0.046f};
}

namespace {
const float kCrtBulge = 0.030f;
const float kCrtR2 = 0.5f * 0.5f + 0.375f * 0.375f;
} // namespace

float crtGlassZ(float x, float y) {
	x = clampf(x, -0.5f, 0.5f);
	y = clampf(y, -0.375f, 0.375f);
	return kCrtBulge * (1.0f - (x * x + y * y) / kCrtR2) - 0.004f;
}

void buildCrt(MeshBuilder &body, MeshBuilder &glass) {
	body.verts.clear();
	glass.verts.clear();
	body.resetTransform();
	glass.resetTransform();
	const float w = 1.0f, h = 0.75f;
	const Vec3 beige{0.80f, 0.76f, 0.66f}, beigeDark{0.66f, 0.62f, 0.53f};
	Material plastic = mat(kTexWhite, beige);

	// Dalle bombée
	const int nx = 16, ny = 12;
	const float bulge = kCrtBulge, r2 = kCrtR2;
	auto gp = [&](int i, int j, Vec3 &p, Vec3 &n, float &u, float &v) {
		float x = -0.5f + (float)i / nx, y = -0.375f + 0.75f * (float)j / ny;
		p = {x * w, y, crtGlassZ(x, y)};
		n = normalize(Vec3{2.0f * bulge * x / r2, 2.0f * bulge * y / r2, 1.0f});
		u = x + 0.5f;
		v = 0.5f - y / h;
	};
	Material gm = mat(kTexWhite);
	for (int j = 0; j < ny; j++)
		for (int i = 0; i < nx; i++) {
			Vec3 p[4], n[4];
			float u[4], v[4];
			gp(i, j, p[0], n[0], u[0], v[0]);
			gp(i + 1, j, p[1], n[1], u[1], v[1]);
			gp(i + 1, j + 1, p[2], n[2], u[2], v[2]);
			gp(i, j + 1, p[3], n[3], u[3], v[3]);
			const int idx[6] = {0, 1, 2, 0, 2, 3};
			for (int k : idx)
				glass.vertex(p[k], n[k], u[k], v[k], gm);
		}

	// Contour de l'écran
	const ProfilePoint prof[] = {{-0.012f, -0.010f}, {0.000f, 0.022f}, {0.030f, 0.036f}, {0.085f, 0.042f}, {0.095f, 0.034f}, {0.095f, -0.05f}};
	body.frame(w, h, prof, 6, plastic, 1.0f);
	// Bandeau inférieur avec boutons
	const float outW = w * 0.5f + 0.095f, outH = h * 0.5f + 0.095f;
	body.box({0, -outH - 0.038f, -0.004f}, {outW, 0.038f, 0.046f}, plastic, 63 & ~8);
	body.box({-0.36f, -outH - 0.036f, 0.044f}, {0.11f, 0.014f, 0.002f}, mat(kTexWhite, beigeDark));
	for (int i = 0; i < 3; i++)
		body.box({0.20f + 0.075f * (float)i, -outH - 0.038f, 0.046f}, {0.022f, 0.012f, 0.005f}, mat(kTexWhite, beigeDark));
	body.box({0.41f, -outH - 0.038f, 0.046f}, {0.026f, 0.016f, 0.006f}, mat(kTexWhite, beigeDark * 0.9f));
	Vec3 led = crtLedPosition();
	body.box(led, {0.008f, 0.008f, 0.003f}, mat(kTexWhite, {0.2f, 1.0f, 0.3f}, 1.0f, 1.0f));

	// Caisson qui se rétrécit vers l'arrière
	const float zf = -0.05f, zb = -0.92f;
	const float fy0 = -outH - 0.076f, fy1 = outH;
	const float bw = 0.34f, by0 = -0.36f, by1 = 0.26f;
	Vec3 f00{-outW, fy0, zf}, f10{outW, fy0, zf}, f11{outW, fy1, zf}, f01{-outW, fy1, zf};
	Vec3 b00{-bw, by0, zb}, b10{bw, by0, zb}, b11{bw, by1, zb}, b01{-bw, by1, zb};
	Material shell = mat(kTexWhite, beige * 0.96f);
	body.quad(f01, f11, b11, b01, shell); // dessus
	body.quad(f10, f00, b00, b10, shell); // dessous
	body.quad(f11, f10, b10, b11, shell); // droite
	body.quad(f00, f01, b01, b00, shell); // gauche
	body.quad(b10, b00, b01, b11, mat(kTexWhite, beigeDark)); // arrière
	// Ouïes d'aération sur le dessus
	for (int i = 0; i < 7; i++) {
		float t = 0.30f + 0.08f * (float)i;
		Vec3 l = lerp(f01, b01, t), r = lerp(f11, b11, t);
		Vec3 l2 = lerp(f01, b01, t + 0.03f), r2v = lerp(f11, b11, t + 0.03f);
		Vec3 up{0, 0.003f, 0};
		body.quad(lerp(l, r, 0.2f) + up, lerp(l, r, 0.8f) + up, lerp(l2, r2v, 0.8f) + up, lerp(l2, r2v, 0.2f) + up, mat(kTexWhite, {0.12f, 0.12f, 0.11f}));
	}
	// Pied pivotant
	body.cylinder({0, fy0 - 0.07f, -0.42f}, 0.16f, 0.14f, 0.09f, 16, mat(kTexWhite, beigeDark), false, false);
	body.cylinder({0, fy0 - 0.10f, -0.42f}, 0.34f, 0.32f, 0.035f, 20, plastic, true, true);

	// --- L'ordinateur de bureau (un « 486 » du début des années 90) sous le moniteur ---
	{
		const float top = fy0 - 0.10f, ch = 0.36f, cy = top - ch * 0.5f;
		const float hw = 0.76f, zFront = 0.10f, zBack = -1.06f, zc = (zFront + zBack) * 0.5f, hd = (zFront - zBack) * 0.5f;
		Material dark = mat(kTexWhite, beigeDark);
		Material slot = mat(kTexWhite, {0.07f, 0.07f, 0.07f});
		body.box({0, cy, zc}, {hw, ch * 0.5f, hd}, mat(kTexWhite, beige * 0.98f));
		// Façade : léger retrait en bas, baies de lecteurs à droite
		const float zf = zFront;
		body.box({0, cy - 0.135f, zf + 0.002f}, {hw - 0.01f, 0.035f, 0.004f}, dark, 63 & ~16);
		// Lecteur 5 pouces 1/4
		body.box({0.40f, cy + 0.085f, zf + 0.004f}, {0.30f, 0.062f, 0.006f}, mat(kTexWhite, beige * 0.90f), 63 & ~16);
		body.box({0.40f, cy + 0.092f, zf + 0.011f}, {0.26f, 0.006f, 0.002f}, slot, 63 & ~16);
		body.box({0.40f, cy + 0.106f, zf + 0.014f}, {0.030f, 0.020f, 0.008f}, dark, 63 & ~16);
		body.box({0.15f, cy + 0.045f, zf + 0.011f}, {0.010f, 0.006f, 0.002f}, mat(kTexWhite, {0.25f, 0.9f, 0.3f}, 1.0f, 0.5f), 63 & ~16);
		// Lecteur de disquettes 3 pouces 1/2
		body.box({0.46f, cy - 0.045f, zf + 0.004f}, {0.24f, 0.045f, 0.006f}, mat(kTexWhite, beige * 0.90f), 63 & ~16);
		body.box({0.46f, cy - 0.036f, zf + 0.011f}, {0.19f, 0.007f, 0.002f}, slot, 63 & ~16);
		body.box({0.62f, cy - 0.066f, zf + 0.012f}, {0.030f, 0.010f, 0.005f}, dark, 63 & ~16);
		body.box({0.27f, cy - 0.066f, zf + 0.011f}, {0.010f, 0.006f, 0.002f}, mat(kTexWhite, {0.25f, 0.9f, 0.3f}, 1.0f, 0.4f), 63 & ~16);
		// Panneau de commande à gauche : afficheur de vitesse, turbo, reset, serrure, marche
		body.box({-0.44f, cy + 0.045f, zf + 0.004f}, {0.25f, 0.10f, 0.005f}, mat(kTexWhite, beige * 0.92f), 63 & ~16);
		body.box({-0.56f, cy + 0.085f, zf + 0.010f}, {0.085f, 0.038f, 0.003f}, mat(kTexWhite, {0.05f, 0.02f, 0.02f}), 63 & ~16);
		// Chiffres « 66 » en segments rouges
		Material seg = mat(kTexWhite, {1.0f, 0.16f, 0.08f}, 1.0f, 1.0f);
		for (float dx : {-0.036f, 0.036f}) {
			float x0 = -0.56f + dx;
			body.box({x0, cy + 0.111f, zf + 0.014f}, {0.020f, 0.004f, 0.001f}, seg, 32);
			body.box({x0, cy + 0.085f, zf + 0.014f}, {0.020f, 0.004f, 0.001f}, seg, 32);
			body.box({x0, cy + 0.059f, zf + 0.014f}, {0.020f, 0.004f, 0.001f}, seg, 32);
			body.box({x0 - 0.020f, cy + 0.098f, zf + 0.014f}, {0.004f, 0.013f, 0.001f}, seg, 32);
			body.box({x0 - 0.020f, cy + 0.072f, zf + 0.014f}, {0.004f, 0.013f, 0.001f}, seg, 32);
			body.box({x0 + 0.020f, cy + 0.072f, zf + 0.014f}, {0.004f, 0.013f, 0.001f}, seg, 32);
		}
		body.box({-0.40f, cy + 0.100f, zf + 0.012f}, {0.035f, 0.014f, 0.006f}, dark, 63 & ~16);  // turbo
		body.box({-0.40f, cy + 0.062f, zf + 0.012f}, {0.035f, 0.014f, 0.006f}, dark, 63 & ~16);  // reset
		body.box({-0.31f, cy + 0.100f, zf + 0.011f}, {0.008f, 0.006f, 0.002f}, mat(kTexWhite, {0.25f, 0.9f, 0.3f}, 1.0f, 1.0f), 63 & ~16);
		body.box({-0.31f, cy + 0.062f, zf + 0.011f}, {0.008f, 0.006f, 0.002f}, mat(kTexWhite, {1.0f, 0.55f, 0.1f}, 1.0f, 0.6f), 63 & ~16);
		Mat4 saved = body.xf;
		body.setTransform(multiply(saved, poseMatrix({-0.25f, cy + 0.000f, zf + 0.004f}, quatAxisAngle({1, 0, 0}, kPi * 0.5f))));
		body.cylinder({0, 0, 0}, 0.024f, 0.022f, 0.012f, 12, mat(kTexMetal, {0.75f, 0.75f, 0.78f}, 6.0f), true, false); // serrure
		body.setTransform(saved);
		body.box({-0.25f, cy, zf + 0.018f}, {0.004f, 0.012f, 0.002f}, slot, 63 & ~16);
		body.box({-0.60f, cy - 0.010f, zf + 0.013f}, {0.050f, 0.026f, 0.008f}, mat(kTexWhite, beige * 1.04f), 63 & ~16); // marche/arrêt
		// Ouïes d'aération
		for (int i = 0; i < 5; i++)
			body.box({-0.42f, cy - 0.075f - 0.012f * (float)i, zf + 0.003f}, {0.22f, 0.003f, 0.001f}, slot, 32);
		// Pieds
		for (float sx : {-1.0f, 1.0f})
			for (float z : {zFront - 0.10f, zBack + 0.10f})
				body.box({sx * (hw - 0.10f), cy - ch * 0.5f - 0.008f, z}, {0.05f, 0.008f, 0.05f}, slot);
	}
}

// ---------------------------------------------------------------------------
// Gants

namespace {

struct Finger {
	float y;          // hauteur de l'articulation sur la paume
	float len[3];
	float radius;
};

const Finger kFingers[4] = {
	{0.030f, {0.040f, 0.026f, 0.022f}, 0.0108f}, // index
	{0.010f, {0.044f, 0.028f, 0.023f}, 0.0110f},
	{-0.010f, {0.040f, 0.026f, 0.022f}, 0.0104f},
	{-0.030f, {0.032f, 0.020f, 0.019f}, 0.0094f},
};

const float kGloveScale = 1.12f;
// Centre de la paume dans le repère de visée (main droite).
const Vec3 kPalm = {0.016f, -0.046f, 0.088f};

void fingerAngles(int finger, float trigger, float grip, float out[3]) {
	if (finger == 0) {
		const float open[3] = {6.0f, 9.0f, 7.0f}, closed[3] = {50.0f, 66.0f, 42.0f};
		for (int i = 0; i < 3; i++)
			out[i] = rad(mixf(open[i], closed[i], trigger));
	} else {
		const float rest[3] = {42.0f, 52.0f, 34.0f}, closed[3] = {70.0f, 82.0f, 58.0f};
		for (int i = 0; i < 3; i++)
			out[i] = rad(mixf(rest[i], closed[i], grip));
	}
}

// Calcule les articulations d'un doigt (repère de la main droite, avant mise à l'échelle).
void fingerJoints(int finger, float trigger, float grip, Vec3 joints[4]) {
	const Finger &f = kFingers[finger];
	float ang[3];
	fingerAngles(finger, trigger, grip, ang);
	Vec3 p{-0.004f, f.y, -0.046f};
	float a = 0.0f;
	joints[0] = p;
	for (int i = 0; i < 3; i++) {
		a += ang[i];
		// Les doigts se replient vers la paume (côté -x pour la main droite).
		p = p + Vec3{-sinf(a), 0, -cosf(a)} * f.len[i];
		joints[i + 1] = p;
	}
}

Vec3 handToAim(Vec3 p, bool leftHand) {
	Vec3 q = kPalm + p * kGloveScale;
	if (leftHand)
		q.x = -q.x;
	return q;
}

} // namespace

Vec3 gloveFingertip(bool leftHand, float trigger) {
	Vec3 joints[4];
	fingerJoints(0, trigger, 0.0f, joints);
	return handToAim(joints[3], leftHand);
}

// Un triangle tourné vers l'extérieur (n : la normale voulue).
static void outTri(MeshBuilder &mb, Vec3 a, Vec3 b, Vec3 c, Vec3 na, Vec3 nb, Vec3 nc, const float uv[6], const Material &m) {
	if (dot(cross(b - a, c - a), na + nb + nc) < 0.0f) {
		std::swap(b, c);
		std::swap(nb, nc);
		const float uv2[6] = {uv[0], uv[1], uv[4], uv[5], uv[2], uv[3]};
		mb.vertex(a, na, uv2[0], uv2[1], m);
		mb.vertex(b, nb, uv2[2], uv2[3], m);
		mb.vertex(c, nc, uv2[4], uv2[5], m);
		return;
	}
	mb.vertex(a, na, uv[0], uv[1], m);
	mb.vertex(b, nb, uv[2], uv[3], m);
	mb.vertex(c, nc, uv[4], uv[5], m);
}

// Une grille de points (rangées x colonnes) en surface : normales par différences, tournées vers
// « dehors » (loin de inside[rangée]).
static void surfaceGrid(MeshBuilder &mb, const std::vector<Vec3> &P, int rows, int cols, bool wrap, const std::vector<Vec3> &inside, const Material &m, float uvU, float uvV) {
	auto at = [&](int i, int j) {
		i = i < 0 ? 0 : i >= rows ? rows - 1 : i;
		if (wrap)
			j = (j % cols + cols) % cols;
		else
			j = j < 0 ? 0 : j >= cols ? cols - 1 : j;
		return P[(size_t)i * cols + j];
	};
	std::vector<Vec3> N(P.size());
	for (int i = 0; i < rows; i++)
		for (int j = 0; j < cols; j++) {
			Vec3 n = cross(at(i, j + 1) - at(i, j - 1), at(i + 1, j) - at(i - 1, j));
			if (length(n) < 1e-9f)
				n = at(i, j) - inside[i];
			n = normalize(n);
			if (dot(n, at(i, j) - inside[i]) < 0.0f)
				n = n * -1.0f;
			N[(size_t)i * cols + j] = n;
		}
	const int jc = wrap ? cols : cols - 1;
	for (int i = 0; i + 1 < rows; i++)
		for (int j = 0; j < jc; j++) {
			const int j1 = (j + 1) % cols;
			const Vec3 a = at(i, j), b = at(i, j1), c = at(i + 1, j1), d = at(i + 1, j);
			const Vec3 na = N[(size_t)i * cols + j], nb = N[(size_t)i * cols + j1], nc = N[(size_t)(i + 1) * cols + j1], nd = N[(size_t)(i + 1) * cols + j];
			const float u0 = (float)j / cols * uvU, u1 = (float)(j + 1) / cols * uvU, v0 = (float)i / rows * uvV, v1 = (float)(i + 1) / rows * uvV;
			const float t1[6] = {u0, v0, u1, v0, u1, v1}, t2[6] = {u0, v0, u1, v1, u0, v1};
			outTri(mb, a, b, c, na, nb, nc, t1, m);
			outTri(mb, a, c, d, na, nc, nd, t2, m);
		}
}

// Une section « carrée arrondie » (superellipse) : rx selon ax, ry selon ay.
static Vec3 superPt(Vec3 c, Vec3 ax, Vec3 ay, float rx, float ry, float t, float pw) {
	const float co = cosf(t), si = sinf(t);
	const float x = (co < 0 ? -1.0f : 1.0f) * powf(fabsf(co), 2.0f / pw) * rx;
	const float y = (si < 0 ? -1.0f : 1.0f) * powf(fabsf(si), 2.0f / pw) * ry;
	return c + ax * x + ay * y;
}

// Un tube de sections superellipses (fermé autour), le long des centres c[i].
static void loft(MeshBuilder &mb, const Vec3 *c, const Vec3 *ax, const Vec3 *ay, const float *rx, const float *ry, int n, int segs, float pw, const Material &m) {
	std::vector<Vec3> P((size_t)n * segs), in(n);
	for (int i = 0; i < n; i++) {
		in[i] = c[i];
		for (int j = 0; j < segs; j++)
			P[(size_t)i * segs + j] = superPt(c[i], ax[i], ay[i], rx[i], ry[i], (float)j / segs * 2.0f * kPi, pw);
	}
	surfaceGrid(mb, P, n, segs, true, in, m, 3.0f, 2.0f);
}

void buildGlove(MeshBuilder &out, bool leftHand, float trigger, float grip) {
	MeshBuilder mb;
	// Un gantelet de cuir patiné (repères : la main droite ; +x le dos de la main, -z vers les doigts,
	// +y vers le pouce) : dos en plaque d'acier rivetée, doigts en cuir avec des écailles d'acier sur
	// la première phalange, manchette longue à deux sangles et boucles de laiton, coutures claires.
	Material leather = mat(kTexLeather, {0.31f, 0.19f, 0.115f}, 22.0f);
	Material leatherDark = mat(kTexLeather, {0.19f, 0.115f, 0.07f}, 22.0f);
	Material strap = mat(kTexLeather, {0.15f, 0.085f, 0.05f}, 30.0f);
	Material steel = mat(kTexMetal, {0.30f, 0.30f, 0.31f}, 14.0f, 0.0f);
	Material brass = mat(kTexMetal, {0.78f, 0.58f, 0.28f}, 12.0f, 0.03f);
	Material thread = mat(kTexWhite, {0.80f, 0.70f, 0.52f});
	const Vec3 X{1, 0, 0}, Y{0, 1, 0};

	// 1. La main : des sections du poignet aux phalanges
	const int kN = 7;
	const float zs[kN] = {0.056f, 0.030f, 0.004f, -0.020f, -0.038f, -0.050f, -0.057f};
	const float rxs[kN] = {0.019f, 0.020f, 0.020f, 0.019f, 0.017f, 0.014f, 0.007f};
	const float rys[kN] = {0.027f, 0.036f, 0.043f, 0.045f, 0.045f, 0.042f, 0.030f};
	const float cxs[kN] = {0.000f, 0.002f, 0.003f, 0.003f, 0.002f, 0.000f, -0.001f};
	{
		Vec3 c[kN], ax[kN], ay[kN];
		for (int i = 0; i < kN; i++) {
			c[i] = {cxs[i], 0.0f, zs[i]};
			ax[i] = X;
			ay[i] = Y;
		}
		loft(mb, c, ax, ay, rxs, rys, kN, 20, 3.2f, leather);
	}
	// la surface du dos de la main, en (y, z) : pour y poser la plaque
	auto backX = [&](float y, float z) {
		int i = 0;
		while (i + 2 < kN && zs[i + 1] > z)
			i++;
		const float t = fminf(fmaxf((zs[i] - z) / (zs[i] - zs[i + 1]), 0.0f), 1.0f);
		const float rx = rxs[i] + (rxs[i + 1] - rxs[i]) * t, ry = rys[i] + (rys[i + 1] - rys[i]) * t;
		const float cx = cxs[i] + (cxs[i + 1] - cxs[i]) * t;
		const float q = fminf(fabsf(y) / ry, 0.999f);
		return cx + rx * powf(1.0f - powf(q, 3.2f), 1.0f / 3.2f);
	};
	// 2. La plaque d'acier du dos, bombée, un peu au-dessus du cuir, avec son épaisseur
	{
		const int R = 9, C = 9;
		const float y0 = -0.034f, y1 = 0.032f, z0 = 0.030f, z1 = -0.036f, lift = 0.0006f, th = 0.0020f;
		std::vector<Vec3> top((size_t)R * C), ins(R);
		for (int i = 0; i < R; i++) {
			const float z = z0 + (z1 - z0) * (float)i / (R - 1);
			ins[i] = {cxs[2] - 0.03f, 0.0f, z};
			for (int j = 0; j < C; j++) {
				// (coins arrondis : les bords se rapprochent un peu aux deux bouts)
				const float e = 1.0f - 0.10f * powf(fabsf(2.0f * (float)i / (R - 1) - 1.0f), 3.0f);
				const float y = (y0 + (y1 - y0) * (float)j / (C - 1)) * e;
				top[(size_t)i * C + j] = {backX(y, z) + lift + th, y, z};
			}
		}
		surfaceGrid(mb, top, R, C, false, ins, steel, 1.0f, 1.0f);
		// le chant de la plaque, tout autour
		auto edge = [&](Vec3 a, Vec3 b) {
			const Vec3 a2 = a - X * th, b2 = b - X * th;
			const Vec3 mid = (a + b) * 0.5f;
			Vec3 n = normalize(cross(b - a, X));
			if (dot(n, mid - Vec3{cxs[2], 0.0f, 0.0f}) < 0.0f)
				n = n * -1.0f;
			const float uv[6] = {0, 0, 1, 0, 1, 1};
			outTri(mb, a, b, b2, n, n, n, uv, steel);
			outTri(mb, a, b2, a2, n, n, n, uv, steel);
		};
		for (int j = 0; j + 1 < C; j++) {
			edge(top[j], top[j + 1]);
			edge(top[(size_t)(R - 1) * C + j], top[(size_t)(R - 1) * C + j + 1]);
		}
		for (int i = 0; i + 1 < R; i++) {
			edge(top[(size_t)i * C], top[(size_t)(i + 1) * C]);
			edge(top[(size_t)i * C + C - 1], top[(size_t)(i + 1) * C + C - 1]);
		}
		// rivets aux coins et au milieu des bords, et une arête bombée au centre
		const int rv[8][2] = {{1, 1}, {1, C - 2}, {R - 2, 1}, {R - 2, C - 2}, {1, C / 2}, {R - 2, C / 2}, {R / 2, 1}, {R / 2, C - 2}};
		for (const auto &q : rv)
			ellipsoid(mb, top[(size_t)q[0] * C + q[1]], {0.0028f, 0.0028f, 0.0028f}, brass, 3, 6);
		for (int i = 2; i < R - 2; i++)
			ellipsoid(mb, top[(size_t)i * C + C / 2], {0.0016f, 0.0030f, 0.0050f}, steel, 3, 6);
	}

	// 3. Les doigts : cuir, anneaux sombres aux articulations, écaille d'acier sur la première
	// phalange, bout arrondi
	for (int f = 0; f < 4; f++) {
		Vec3 j[4];
		fingerJoints(f, trigger, grip, j);
		const float r = kFingers[f].radius * 0.94f;
		for (int sgm = 0; sgm < 3; sgm++) {
			const float r0 = r * (1.0f - 0.09f * (float)sgm), r1 = r * (1.0f - 0.09f * (float)(sgm + 1));
			mb.rod(j[sgm], j[sgm + 1], r0, r1, 10, sgm == 0 ? leather : leatherDark, false);
			ellipsoid(mb, j[sgm + 1], {r1, r1, r1}, leatherDark, 4, 10);
			const Vec3 d = normalize(j[sgm + 1] - j[sgm]);
			// le dos du doigt : perpendiculaire au doigt, dans le plan où il se plie (x, z)
			const Vec3 back = normalize(Vec3{-d.z, 0.0f, d.x}) * (d.z < 0.0f ? -1.0f : 1.0f);
			const Vec3 bk = dot(back, X) < 0.0f ? back * -1.0f : back;
			// un anneau de cuir sombre près de l'articulation
			const Vec3 ra = j[sgm + 1] - d * 0.0035f;
			mb.rod(ra - d * 0.0015f, ra + d * 0.0015f, r1 * 1.12f, r1 * 1.12f, 10, strap, false);
			if (sgm == 0) {
				// l'écaille : une plaque courbe sur le dos de la première phalange
				const Vec3 mid = (j[0] + j[1]) * 0.5f + bk * (r0 * 0.78f);
				const float len = length(j[1] - j[0]);
				std::vector<Vec3> P, in;
				const int R = 4, C = 5;
				for (int i = 0; i < R; i++) {
					const float s = ((float)i / (R - 1) - 0.5f) * len * 0.72f;
					in.push_back(j[0] + d * (len * 0.5f + s));
					for (int k = 0; k < C; k++) {
						const float a = ((float)k / (C - 1) - 0.5f) * 1.9f; // ±55°
						const Vec3 side = normalize(cross(d, bk));
						P.push_back(j[0] + d * (len * 0.5f + s) + (bk * cosf(a) + side * sinf(a)) * (r0 * 1.12f));
					}
				}
				surfaceGrid(mb, P, R, C, false, in, steel, 1.0f, 1.0f);
				ellipsoid(mb, mid + bk * (r0 * 0.36f), {0.0015f, 0.0015f, 0.0015f}, brass, 3, 5);
			}
		}
		ellipsoid(mb, j[0], {r * 1.08f, r * 1.08f, r * 1.08f}, leather, 5, 10);
		// le bout du doigt, un peu allongé
		const Vec3 d3 = normalize(j[3] - j[2]);
		ellipsoid(mb, j[3] + d3 * 0.002f, {r * 0.80f, r * 0.80f, r * 0.80f}, leatherDark, 4, 10);
	}
	// Pouce, posé sur le dessus de la manette
	{
		Vec3 b{-0.006f, 0.036f, 0.018f};
		Vec3 d1 = normalize(Vec3{-0.30f, 0.42f, -0.86f}), d2 = normalize(Vec3{-0.52f, 0.18f, -0.84f});
		Vec3 m = b + d1 * 0.036f, t = m + d2 * 0.028f;
		mb.rod(b, m, 0.0132f, 0.0115f, 10, leather, false);
		mb.rod(m, t, 0.0115f, 0.0098f, 10, leatherDark, false);
		mb.rod(m - d1 * 0.004f, m - d1 * 0.001f, 0.0128f, 0.0128f, 10, strap, false);
		ellipsoid(mb, b, {0.0145f, 0.0145f, 0.0145f}, leather, 5, 10);
		ellipsoid(mb, m, {0.0115f, 0.0115f, 0.0115f}, leatherDark, 4, 10);
		ellipsoid(mb, t + d2 * 0.002f, {0.0090f, 0.0090f, 0.0090f}, leatherDark, 4, 10);
		// une écaille sur le pouce
		const Vec3 bk = normalize(cross(d1, Vec3{0, 0, 1}) * -1.0f + X * 0.6f);
		ellipsoid(mb, (b + m) * 0.5f + bk * 0.0105f, {0.0035f, 0.0080f, 0.0110f}, steel, 4, 8);
	}

	// 4. La manchette : longue, évasée, deux sangles à boucle de laiton, couture sur le dessus
	{
		const Vec3 w0{0.0f, -0.002f, 0.050f};
		const Vec3 dir = normalize(Vec3{0.0f, -0.34f, 1.0f});
		const Vec3 cy = normalize(cross(dir, X)) * -1.0f; // (≈ +y, dans le plan de la manchette)
		const Vec3 cyy = dot(cy, Y) < 0.0f ? cy * -1.0f : cy;
		const int N = 7;
		const float ts[N] = {0.0f, 0.020f, 0.045f, 0.075f, 0.105f, 0.130f, 0.138f};
		const float rx[N] = {0.024f, 0.026f, 0.031f, 0.038f, 0.045f, 0.052f, 0.054f};
		const float ry[N] = {0.031f, 0.033f, 0.037f, 0.043f, 0.050f, 0.057f, 0.059f};
		Vec3 c[N], ax[N], ay[N];
		for (int i = 0; i < N; i++) {
			c[i] = w0 + dir * ts[i];
			ax[i] = X;
			ay[i] = cyy;
		}
		loft(mb, c, ax, ay, rx, ry, N, 24, 2.4f, leather);
		// le revers de la manchette (un bourrelet sombre) et l'intérieur
		{
			Vec3 c2[2] = {c[N - 1] - dir * 0.004f, c[N - 1] + dir * 0.002f}, ax2[2] = {X, X}, ay2[2] = {cyy, cyy};
			const float rx2[2] = {rx[N - 1] + 0.0025f, rx[N - 1] + 0.0025f}, ry2[2] = {ry[N - 1] + 0.0025f, ry[N - 1] + 0.0025f};
			loft(mb, c2, ax2, ay2, rx2, ry2, 2, 24, 2.4f, leatherDark);
			disc(mb, c[N - 1] + dir * 0.0015f, dir, ry[N - 1], mat(kTexWhite, {0.04f, 0.025f, 0.02f}), 16);
		}
		// le poignet : un liseré de cuir sombre entre gant et manchette
		{
			Vec3 c2[2] = {c[0] - dir * 0.003f, c[0] + dir * 0.004f}, ax2[2] = {X, X}, ay2[2] = {cyy, cyy};
			const float rx2[2] = {rx[0] + 0.0020f, rx[0] + 0.0020f}, ry2[2] = {ry[0] + 0.0020f, ry[0] + 0.0020f};
			loft(mb, c2, ax2, ay2, rx2, ry2, 2, 24, 2.4f, strap);
		}
		// deux sangles et leurs boucles (côté opposé au pouce)
		for (int k = 0; k < 2; k++) {
			const float t = k ? 0.092f : 0.040f;
			const float u = t / ts[N - 1];
			int i = 0;
			while (i + 2 < N && ts[i + 1] < t)
				i++;
			const float f = (t - ts[i]) / (ts[i + 1] - ts[i]);
			const float srx = rx[i] + (rx[i + 1] - rx[i]) * f + 0.0022f, sry = ry[i] + (ry[i + 1] - ry[i]) * f + 0.0022f;
			const Vec3 sc = w0 + dir * t;
			Vec3 c2[2] = {sc - dir * 0.0055f, sc + dir * 0.0055f}, ax2[2] = {X, X}, ay2[2] = {cyy, cyy};
			const float rx2[2] = {srx, srx}, ry2[2] = {sry, sry};
			loft(mb, c2, ax2, ay2, rx2, ry2, 2, 24, 2.4f, strap);
			(void)u;
			// la boucle : un cadre de laiton sur le côté, l'ardillon, et le bout de la sangle qui dépasse
			const float ang = 0.75f; // (vers le pouce, sur le dessus : visible)
			const Vec3 bp = superPt(sc, X, cyy, srx + 0.0012f, sry + 0.0012f, ang, 2.4f);
			const Vec3 bn = normalize(bp - sc);
			const Vec3 bt = normalize(cross(dir, bn));
			const float hw = 0.0072f, hh = 0.0062f, rr = 0.0011f;
			const Vec3 p00 = bp - dir * hh - bt * hw, p01 = bp - dir * hh + bt * hw, p10 = bp + dir * hh - bt * hw, p11 = bp + dir * hh + bt * hw;
			mb.rod(p00, p01, rr, rr, 6, brass, true);
			mb.rod(p10, p11, rr, rr, 6, brass, true);
			mb.rod(p00, p10, rr, rr, 6, brass, true);
			mb.rod(p01, p11, rr, rr, 6, brass, true);
			mb.rod(bp - bt * hw, bp + bt * (hw * 0.4f), rr * 0.7f, rr * 0.7f, 5, brass, true);
			mb.box(bp + bt * (hw + 0.006f) + bn * 0.0008f, {0.0012f, 0.0012f, 0.0012f}, strap); // (un petit bout de sangle)
		}
		// la couture sur le dessus : des points clairs
		for (int k = 0; k < 14; k++) {
			const float t = 0.010f + (float)k * 0.0088f;
			int i = 0;
			while (i + 2 < N && ts[i + 1] < t)
				i++;
			const float f = (t - ts[i]) / (ts[i + 1] - ts[i]);
			const float r = rx[i] + (rx[i + 1] - rx[i]) * f + 0.0004f;
			const Vec3 p = w0 + dir * t + X * r;
			mb.rod(p - dir * 0.0024f, p + dir * 0.0024f, 0.0007f, 0.0007f, 4, thread, false);
		}
		// des rivets sur le dessus, près du poignet
		for (int k = -1; k <= 1; k += 2) {
			const Vec3 p = superPt(c[1], X, cyy, rx[1] + 0.0008f, ry[1] + 0.0008f, (float)k * 0.55f, 2.4f);
			ellipsoid(mb, p, {0.0024f, 0.0024f, 0.0024f}, brass, 3, 6);
		}
	}
	// Passage dans le repère de visée ; la main gauche est le miroir de la droite.
	size_t n = mb.verts.size();
	out.verts.reserve(out.verts.size() + n);
	for (size_t i = 0; i + 2 < n; i += 3) {
		Vertex tri[3] = {mb.verts[i], mb.verts[i + 1], mb.verts[i + 2]};
		for (Vertex &v : tri) {
			Vec3 p = handToAim({v.pos[0], v.pos[1], v.pos[2]}, leftHand);
			Vec3 nn{leftHand ? -v.normal[0] : v.normal[0], v.normal[1], v.normal[2]};
			Vec3 wp = transformPoint(out.xf, p);
			Vec3 wn = normalize(transformDir(out.xf, nn));
			v.pos[0] = wp.x; v.pos[1] = wp.y; v.pos[2] = wp.z;
			v.normal[0] = wn.x; v.normal[1] = wn.y; v.normal[2] = wn.z;
		}
		if (leftHand)
			std::swap(tri[1], tri[2]);
		out.verts.push_back(tri[0]);
		out.verts.push_back(tri[1]);
		out.verts.push_back(tri[2]);
	}
}

} // namespace lolvr

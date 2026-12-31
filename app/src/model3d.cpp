// lol-vr-3d — model3d.cpp (voir model3d.h). Tout ce qui vient du fichier est borné avant d'être lu.
#include "model3d.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <utility>

namespace lolvr {
namespace {

// --- Le JSON, réduit à ce qu'il faut ---
struct Json {
	enum Kind { kNull, kBool, kNum, kStr, kArr, kObj } kind = kNull;
	double num = 0.0;
	std::string str;
	std::vector<Json> items;                         // tableau
	std::vector<std::pair<std::string, Json>> named; // objet

	const Json &operator[](const char *key) const {
		static const Json none;
		for (const auto &p : named)
			if (p.first == key)
				return p.second;
		return none;
	}
	const Json &at(size_t i) const {
		static const Json none;
		return i < items.size() ? items[i] : none;
	}
	double number(double other) const { return kind == kNum ? num : other; }
	int integer(int other) const { return kind == kNum && num >= -2e9 && num <= 2e9 ? (int)num : other; }
};

struct Reader {
	const char *p, *end;
	int depth = 0, count = 0;
	void space() {
		while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t'))
			p++;
	}
	bool word(const char *w) {
		const size_t n = strlen(w);
		if ((size_t)(end - p) < n || memcmp(p, w, n))
			return false;
		p += n;
		return true;
	}
	bool text(std::string &out) {
		if (p >= end || *p != '"')
			return false;
		for (p++; p < end && *p != '"'; p++) {
			if (*p == '\\') {
				if (++p >= end)
					return false;
				if (*p == 'u') { // (les noms ne servent qu'aux rapports)
					if (end - p < 5)
						return false;
					p += 4;
					out += '?';
				} else {
					out += *p == 'n' || *p == 't' || *p == 'r' ? ' ' : *p;
				}
			} else {
				out += *p;
			}
		}
		if (p >= end)
			return false;
		p++;
		return true;
	}
	bool value(Json &out) {
		if (++count > 200000 || depth > 32)
			return false;
		space();
		if (p >= end)
			return false;
		if (*p == '{' || *p == '[') {
			const bool obj = *p == '{';
			const char close = obj ? '}' : ']';
			out.kind = obj ? Json::kObj : Json::kArr;
			p++;
			depth++;
			for (bool first = true;; first = false) {
				space();
				if (p < end && *p == close && first)
					break;
				std::string key;
				if (obj) {
					if (!text(key))
						return false;
					space();
					if (p >= end || *p++ != ':')
						return false;
				}
				Json v;
				if (!value(v))
					return false;
				if (obj)
					out.named.emplace_back(std::move(key), std::move(v));
				else
					out.items.push_back(std::move(v));
				space();
				if (p < end && *p == ',') {
					p++;
					continue;
				}
				if (p < end && *p == close)
					break;
				return false;
			}
			p++;
			depth--;
			return true;
		}
		if (*p == '"') {
			out.kind = Json::kStr;
			return text(out.str);
		}
		if (word("true")) {
			out.kind = Json::kBool;
			out.num = 1.0;
			return true;
		}
		if (word("false")) {
			out.kind = Json::kBool;
			return true;
		}
		if (word("null"))
			return true;
		char buf[48];
		size_t n = 0;
		while (p < end && n < sizeof(buf) - 1 && (strchr("+-.eE", *p) || (*p >= '0' && *p <= '9')) && *p)
			buf[n++] = *p++;
		buf[n] = 0;
		if (!n)
			return false;
		out.kind = Json::kNum;
		out.num = strtod(buf, nullptr);
		return std::isfinite(out.num);
	}
};

uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

const uint32_t kMaxVerts = 400000, kMaxIndex = 1500000;

struct Loader {
	const Json &j;
	const uint8_t *bin;
	size_t binSize;
	Model3D &out;
	std::string &why;
	int visits = 0;

	bool view(int id, const uint8_t *&p, size_t &n, size_t &stride) const {
		const Json &v = j["bufferViews"].at((size_t)id);
		if (id < 0 || v.kind != Json::kObj || v["buffer"].integer(0) != 0)
			return false;
		const double off = v["byteOffset"].number(0.0), len = v["byteLength"].number(-1.0), st = v["byteStride"].number(0.0);
		if (off < 0.0 || len < 0.0 || off + len > (double)binSize || st < 0.0 || st > 252.0)
			return false;
		p = bin + (size_t)off;
		n = (size_t)len;
		stride = (size_t)st;
		return true;
	}

	// Les valeurs d'un accesseur, en nombres à virgule (dims par élément) ; ou des entiers.
	bool read(int id, int dims, std::vector<float> *f, std::vector<uint32_t> *u, uint32_t limit) const {
		const Json &a = j["accessors"].at((size_t)id);
		if (id < 0 || a.kind != Json::kObj || a["sparse"].kind != Json::kNull)
			return false;
		static const char *const types[5] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
		if (a["type"].str != (dims == 16 ? "MAT4" : types[dims]))
			return false;
		const double cnt = a["count"].number(-1.0), off = a["byteOffset"].number(0.0);
		if (cnt < 0.0 || cnt > (double)limit || off < 0.0)
			return false;
		const int ct = a["componentType"].integer(0);
		const size_t cs = ct == 5120 || ct == 5121 ? 1 : ct == 5122 || ct == 5123 ? 2 : ct == 5125 || ct == 5126 ? 4 : 0;
		const uint8_t *p = nullptr;
		size_t n = 0, stride = 0;
		if (!cs || !view(a["bufferView"].integer(-1), p, n, stride))
			return false;
		const size_t size = cs * (size_t)dims, c = (size_t)cnt;
		if (!stride)
			stride = size;
		if (c && ((double)off + (double)(c - 1) * (double)stride + (double)size > (double)n))
			return false;
		const bool norm = a["normalized"].num != 0.0;
		p += (size_t)off;
		if (f)
			f->reserve(c * (size_t)dims);
		if (u)
			u->reserve(c);
		for (size_t i = 0; i < c; i++)
			for (int k = 0; k < dims; k++) {
				const uint8_t *q = p + i * stride + (size_t)k * cs;
				double v = 0.0;
				if (ct == 5120)
					v = norm ? fmax((double)(int8_t)q[0] / 127.0, -1.0) : (double)(int8_t)q[0];
				else if (ct == 5121)
					v = norm ? q[0] / 255.0 : q[0];
				else if (ct == 5122) {
					const int16_t s = (int16_t)(q[0] | q[1] << 8);
					v = norm ? fmax(s / 32767.0, -1.0) : s;
				} else if (ct == 5123) {
					const uint16_t s = (uint16_t)(q[0] | q[1] << 8);
					v = norm ? s / 65535.0 : s;
				} else if (ct == 5125) {
					v = le32(q);
				} else {
					float x;
					memcpy(&x, q, 4);
					if (!std::isfinite(x))
						return false;
					v = x;
				}
				if (f)
					f->push_back((float)v);
				if (u)
					u->push_back((uint32_t)v);
			}
		return true;
	}

	int imageOf(const Json &material) const {
		const Json &t = material["pbrMetallicRoughness"]["baseColorTexture"]["index"];
		const Json &unlit = material["emissiveTexture"]["index"];
		const int ti = t.integer(unlit.integer(-1));
		if (ti < 0)
			return -1;
		const Json &tex = j["textures"].at((size_t)ti);
		const int img = tex["extensions"]["KHR_texture_basisu"]["source"].integer(tex["source"].integer(-1));
		return img >= 0 && (size_t)img < out.images.size() ? img : -1;
	}

	static Mat4 local(const Json &n) {
		Mat4 m = identity();
		if (n["matrix"].items.size() == 16) {
			for (int i = 0; i < 16; i++)
				m.m[i] = (float)n["matrix"].at((size_t)i).number(0.0);
			return m;
		}
		const Json &t = n["translation"], &r = n["rotation"], &s = n["scale"];
		Quat q = {(float)r.at(0).number(0.0), (float)r.at(1).number(0.0), (float)r.at(2).number(0.0), (float)r.at(3).number(1.0)};
		m = poseMatrix({(float)t.at(0).number(0.0), (float)t.at(1).number(0.0), (float)t.at(2).number(0.0)}, q);
		for (int c = 0; c < 3; c++)
			for (int k = 0; k < 3; k++)
				m.m[c * 4 + k] *= (float)s.at((size_t)c).number(1.0);
		return m;
	}

	// (1.28.2) Les places de tous les nœuds, et les os d'une forme articulée : sa matrice au repos, la pièce qu'il porte.
	std::vector<Mat4> world;
	struct Bone {
		Mat4 at;
		float kind;
	};
	void place(int id, const Mat4 &parent, int depth) {
		const Json &n = j["nodes"].at((size_t)id);
		if (id < 0 || n.kind != Json::kObj || depth > 32 || ++visits > 4096 || (size_t)id >= world.size())
			return;
		world[(size_t)id] = multiply(parent, local(n));
		for (const Json &c : n["children"].items)
			place(c.integer(-1), world[(size_t)id], depth + 1);
	}
	static float boneKind(const std::string &n) {
		auto ends = [&](const char *t) { return n.size() >= strlen(t) && !n.compare(n.size() - strlen(t), std::string::npos, t); };
		if (n.find("trigger_front") != std::string::npos)
			return (float)kPieceTrigger;
		if (n.find("trigger_grip") != std::string::npos)
			return (float)kPieceGrip;
		if (n.find("thumbstick") != std::string::npos)
			return (float)kPieceStick;
		if (n.find("button_oculus") != std::string::npos)
			return (float)kPieceMenu;
		return ends("button_x") || ends("button_a") ? (float)kPieceLower : ends("button_y") || ends("button_b") ? (float)kPieceUpper : 0.0f;
	}
	bool bones(int skin, std::vector<Bone> &b) const {
		const Json &s = j["skins"].at((size_t)skin);
		const std::vector<Json> &js = s["joints"].items;
		std::vector<float> inv;
		if (js.empty() || js.size() > 256)
			return false;
		if (s["inverseBindMatrices"].kind == Json::kNum && (!read(s["inverseBindMatrices"].integer(-1), 16, &inv, nullptr, 256) || inv.size() < js.size() * 16))
			return false;
		for (size_t i = 0; i < js.size(); i++) {
			const int id = js[i].integer(-1);
			if (id < 0 || (size_t)id >= world.size())
				return false;
			Mat4 m = identity();
			if (!inv.empty())
				memcpy(m.m, &inv[i * 16], sizeof(m.m));
			b.push_back({multiply(world[(size_t)id], m), boneKind(j["nodes"].at((size_t)id)["name"].str)});
		}
		return true;
	}

	bool mesh(int id, const Mat4 &at, const std::string &name, int skin) {
		std::vector<Bone> bone;
		if (skin >= 0 && !bones(skin, bone))
			out.notes += "  os illisibles : la forme telle quelle\n";
		const Json &prims = j["meshes"].at((size_t)id)["primitives"];
		if (prims.items.size() > 64)
			return false;
		for (const Json &pr : prims.items) {
			if (pr["mode"].integer(4) != 4)
				continue; // (des lignes, des points)
			if (pr["extensions"]["KHR_draco_mesh_compression"].kind != Json::kNull) {
				why = "maillage compressé (Draco)";
				return false;
			}
			std::vector<float> pos, nor, uv;
			std::vector<uint32_t> idx;
			const Json &at2 = pr["attributes"];
			if (!read(at2["POSITION"].integer(-1), 3, &pos, nullptr, kMaxVerts)) {
				why = "positions illisibles";
				return false;
			}
			const size_t n = pos.size() / 3;
			std::vector<float> jn, jw;
			const bool jointed = !bone.empty() && read(at2["JOINTS_0"].integer(-1), 4, &jn, nullptr, kMaxVerts) && read(at2["WEIGHTS_0"].integer(-1), 4, &jw, nullptr, kMaxVerts) && jn.size() == n * 4 && jw.size() == n * 4;
			out.skinned = out.skinned || jointed;
			if (!read(at2["NORMAL"].integer(-1), 3, &nor, nullptr, kMaxVerts) || nor.size() != pos.size())
				nor.clear();
			if (!read(at2["TEXCOORD_0"].integer(-1), 2, &uv, nullptr, kMaxVerts) || uv.size() != n * 2)
				uv.clear();
			if (pr["indices"].kind == Json::kNum) {
				if (!read(pr["indices"].integer(-1), 1, nullptr, &idx, kMaxIndex)) {
					why = "triangles illisibles";
					return false;
				}
			} else {
				for (uint32_t i = 0; i < (uint32_t)n; i++)
					idx.push_back(i);
			}
			idx.resize(idx.size() / 3 * 3);
			if (out.verts.size() + n > kMaxVerts || out.index.size() + idx.size() > kMaxIndex) {
				why = "modèle démesuré";
				return false;
			}
			Model3D::Part part;
			part.first = (uint32_t)out.index.size();
			part.count = (uint32_t)idx.size();
			const Json &mt = j["materials"].at((size_t)pr["material"].integer(1 << 20));
			const Json &bc = mt["pbrMetallicRoughness"]["baseColorFactor"];
			for (int k = 0; k < 4; k++)
				part.color[k] = clampf((float)bc.at((size_t)k).number(1.0), 0.0f, 1.0f);
			part.image = imageOf(mt);
			part.blend = mt["alphaMode"].str == "BLEND";
			part.mask = mt["alphaMode"].str == "MASK";
			const uint32_t base = (uint32_t)out.verts.size();
			// (1.34.1) L'os du corps : celui, hors des pièces, qui porte le plus de sommets. Dans sa pose, tout est comme sur la
			// manette au repos ; au « repos » de ses os, le casque la donne gâchette, grip et boutons enfoncés dans le corps.
			int bodyBone = -1;
			if (jointed) {
				std::vector<float> load(bone.size(), 0.0f);
				for (size_t i = 0; i < n * 4; i++)
					if (jn[i] >= 0.0f && (size_t)jn[i] < bone.size() && bone[(size_t)jn[i]].kind == 0.0f)
						load[(size_t)jn[i]] += jw[i];
				for (size_t b = 0; b < load.size(); b++)
					if (load[b] > 0.0f && (bodyBone < 0 || load[b] > load[(size_t)bodyBone]))
						bodyBone = (int)b;
			}
			Vec3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
			for (size_t i = 0; i < n; i++) {
				Model3D::Vert v = {};
				const Vec3 raw = {pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2]}, rawN = nor.empty() ? Vec3{0, 0, 0} : Vec3{nor[i * 3], nor[i * 3 + 1], nor[i * 3 + 2]};
				Vec3 p = transformPoint(at, raw), m = transformDir(at, rawN);
				if (jointed) { // (porté par ses os, au repos)
					Vec3 sp = {0, 0, 0}, sn = {0, 0, 0};
					float sum = 0.0f, most = 0.0f;
					for (size_t k = 0; k < 4; k++) {
						const float w = jw[i * 4 + k];
						const size_t b = (size_t)(jn[i * 4 + k] < 0.0f ? 0.0f : jn[i * 4 + k]);
						if (w <= 0.0f || b >= bone.size())
							continue;
						sp = sp + transformPoint(bone[b].at, raw) * w;
						sn = sn + transformDir(bone[b].at, rawN) * w;
						sum += w;
						if (w > most) {
							most = w;
							v.kind = bone[b].kind;
						}
					}
					if (sum > 0.01f) {
						p = sp * (1.0f / sum);
						m = sn;
					}
				}
				if (length(m) > 1e-9f)
					m = normalize(m);
				v.pos[0] = p.x; v.pos[1] = p.y; v.pos[2] = p.z;
				v.normal[0] = m.x; v.normal[1] = m.y; v.normal[2] = m.z;
				if (!uv.empty()) {
					v.uv[0] = uv[i * 2];
					v.uv[1] = uv[i * 2 + 1];
				}
				out.verts.push_back(v);
				if (bodyBone >= 0) {
					const Vec3 q = transformPoint(bone[(size_t)bodyBone].at, raw), qn = transformDir(bone[(size_t)bodyBone].at, rawN), u = length(qn) > 1e-9f ? normalize(qn) : qn;
					v.pos[0] = q.x; v.pos[1] = q.y; v.pos[2] = q.z;
					v.normal[0] = u.x; v.normal[1] = u.y; v.normal[2] = u.z;
				}
				out.bind.push_back(v);
				lo = {fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z)};
				hi = {fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z)};
			}
			for (uint32_t i : idx) {
				if (i >= n) {
					why = "triangle hors du modèle";
					return false;
				}
				out.index.push_back(base + i);
			}
			if (out.parts.empty()) {
				out.lo = lo;
				out.hi = hi;
			} else {
				out.lo = {fminf(lo.x, out.lo.x), fminf(lo.y, out.lo.y), fminf(lo.z, out.lo.z)};
				out.hi = {fmaxf(hi.x, out.hi.x), fmaxf(hi.y, out.hi.y), fmaxf(hi.z, out.hi.z)};
			}
			out.parts.push_back(part);
			if (out.notes.size() < 16000) {
				char line[240];
				snprintf(line, sizeof(line), "  forme « %.60s » : %u triangles, image %d, de %.3f %.3f %.3f à %.3f %.3f %.3f\n", name.c_str(), part.count / 3, part.image, lo.x, lo.y, lo.z, hi.x, hi.y, hi.z);
				out.notes += line;
			}
		}
		return true;
	}

	bool node(int id, const Mat4 &parent, int depth) {
		const Json &n = j["nodes"].at((size_t)id);
		if (id < 0 || n.kind != Json::kObj)
			return true;
		if (depth > 32 || ++visits > 4096) {
			why = "pièces en boucle";
			return false;
		}
		const Mat4 at = multiply(parent, local(n));
		if (out.notes.size() < 16000) {
			char line[160];
			snprintf(line, sizeof(line), "  pièce « %.60s » en %.3f %.3f %.3f\n", n["name"].str.c_str(), at.m[12], at.m[13], at.m[14]);
			out.notes += line;
		}
		const int m = n["mesh"].integer(-1);
		if (m >= 0 && !mesh(m, n["skin"].kind == Json::kNum ? identity() : at, n["name"].str, n["skin"].integer(-1))) {
			if (why.empty())
				why = "forme illisible";
			return false;
		}
		for (const Json &c : n["children"].items)
			if (!node(c.integer(-1), at, depth + 1))
				return false;
		return true;
	}

	bool run() {
		for (const Json &im : j["images"].items) {
			Model3D::Image img;
			const uint8_t *p = nullptr;
			size_t n = 0, stride = 0;
			if (view(im["bufferView"].integer(-1), p, n, stride))
				img.file.assign(p, p + n);
			out.images.push_back(std::move(img));
			if (out.images.size() > 32) {
				why = "trop d'images";
				return false;
			}
		}
		const Json &scene = j["scenes"].at((size_t)(j["scene"].integer(0) < 0 ? 0 : j["scene"].integer(0)));
		world.assign(std::min<size_t>(j["nodes"].items.size(), 4096), identity());
		for (const Json &r : scene["nodes"].items)
			place(r.integer(-1), identity(), 0);
		visits = 0;
		for (const Json &r : scene["nodes"].items)
			if (!node(r.integer(-1), identity(), 0))
				return false;
		if (out.index.empty()) {
			why = "aucun triangle";
			return false;
		}
		return true;
	}
};

} // namespace

bool loadModel(const uint8_t *data, size_t size, Model3D &out, std::string &why) {
	out = Model3D();
	why.clear();
	if (!data || size < 20 || memcmp(data, "glTF", 4) || le32(data + 4) != 2) {
		why = "ce n'est pas un modèle glTF 2 binaire";
		return false;
	}
	const uint8_t *bin = nullptr;
	size_t binSize = 0;
	Json j;
	bool have = false;
	for (size_t at = 12; at + 8 <= size;) {
		const size_t n = le32(data + at);
		const uint32_t kind = le32(data + at + 4);
		if (n > size - at - 8) {
			why = "fichier coupé";
			return false;
		}
		if (kind == 0x4E4F534Au && !have) {
			Reader r{(const char *)data + at + 8, (const char *)data + at + 8 + n};
			have = r.value(j) && j.kind == Json::kObj;
			if (!have) {
				why = "description illisible";
				return false;
			}
		} else if (kind == 0x004E4942u && !bin) {
			bin = data + at + 8;
			binSize = n;
		}
		at += 8 + ((n + 3) & ~(size_t)3);
	}
	if (!have) {
		why = "sans description";
		return false;
	}
	for (const Json &e : j["extensionsRequired"].items) {
		out.notes += "  extension exigée : " + e.str.substr(0, 60) + "\n";
		if (e.str != "KHR_texture_basisu" && e.str != "KHR_mesh_quantization" && e.str != "KHR_materials_unlit" && e.str != "KHR_texture_transform") {
			why = "extension inconnue : " + e.str.substr(0, 60);
			return false;
		}
	}
	Loader l{j, bin, binSize, out, why};
	return l.run();
}

// --- (1.28) Les pièces d'une manette ---
namespace {
struct PieceBox {
	const char *name;
	Vec3 lo, hi; // (la gauche ; la droite est son miroir)
};
const PieceBox kBoxes[kPieceCount] = {
	{"corps", {-0.030f, -0.039f, -0.050f}, {0.038f, 0.022f, 0.074f}},
	{"gâchette", {-0.006f, -0.039f, -0.043f}, {0.025f, -0.018f, -0.009f}},
	{"grip", {0.001f, -0.011f, 0.004f}, {0.012f, 0.013f, 0.025f}},
	{"joystick", {-0.018f, -0.011f, -0.041f}, {0.000f, 0.007f, -0.023f}},
	{"bouton du bas", {-0.003f, 0.004f, -0.023f}, {0.007f, 0.013f, -0.013f}},
	{"bouton du haut", {0.008f, -0.004f, -0.033f}, {0.018f, 0.005f, -0.023f}},
	{"menu", {0, 0, 0}, {0, 0, 0}},
};
uint32_t rootOf(std::vector<uint32_t> &up, uint32_t i) {
	while (up[i] != i) {
		up[i] = up[up[i]];
		i = up[i];
	}
	return i;
}
} // namespace

Vec3 controllerAnchor(int hand, int piece) {
	Vec3 c = {0, 0, 0};
	if (piece == kPieceMenu)
		c = {-0.0118f, 0.0101f, -0.0172f};
	else if (piece > kPieceBody && piece < kPieceCount)
		c = (kBoxes[piece].lo + kBoxes[piece].hi) * 0.5f;
	if (piece == kPieceStick)
		c = {-0.009f, 0.0045f, -0.0375f}; // (le dessus du joystick)
	return {hand ? -c.x : c.x, c.y, c.z};
}

Vec3 controllerWay(int hand, int piece) {
	Vec3 c = controllerAnchor(0, piece) + kControllerUp * 0.014f;
	if (piece == kPieceTrigger)
		c = {0.043f, -0.026f, -0.042f};
	else if (piece == kPieceGrip)
		c = {0.040f, 0.001f, 0.018f};
	return {hand ? -c.x : c.x, c.y, c.z};
}

static bool piecesAsPlaced(Model3D &m, int hand, bool say) {
	const float side = hand ? -1.0f : 1.0f, tol = 0.0025f;
	auto fits = [&](Vec3 lo, Vec3 hi, const PieceBox &b, float t) {
		return lo.x >= b.lo.x - t && lo.y >= b.lo.y - t && lo.z >= b.lo.z - t && hi.x <= b.hi.x + t && hi.y <= b.hi.y + t && hi.z <= b.hi.z + t;
	};
	auto covers = [&](Vec3 lo, Vec3 hi, const PieceBox &b, float part) {
		return hi.x - lo.x >= part * (b.hi.x - b.lo.x) && hi.y - lo.y >= part * (b.hi.y - b.lo.y) && hi.z - lo.z >= part * (b.hi.z - b.lo.z);
	};
	const Vec3 wlo = hand ? Vec3{-m.hi.x, m.lo.y, m.lo.z} : m.lo, whi = hand ? Vec3{-m.lo.x, m.hi.y, m.hi.z} : m.hi;
	if (!fits(wlo, whi, kBoxes[kPieceBody], 0.006f) || !covers(wlo, whi, kBoxes[kPieceBody], 0.85f)) {
		if (say)
			m.notes += "  repérage : pas la forme d'une manette Touch Plus\n";
		return false;
	}
	// Les morceaux d'un seul tenant : les sommets au même endroit n'en font qu'un, puis ceux d'un même triangle.
	const size_t n = m.verts.size();
	std::vector<uint32_t> up(n);
	std::unordered_map<uint64_t, uint32_t> seen;
	for (const Model3D::Part &p : m.parts) {
		seen.clear(); // (deux formes qui se touchent restent deux morceaux)
		for (uint32_t i = p.first; i < p.first + p.count; i++) {
			const uint32_t v = m.index[i];
			const Model3D::Vert &q = m.verts[v];
			auto grid = [](float x) { return (uint64_t)((int64_t)lroundf(clampf(x, -1.0f, 1.0f) * 100000.0f) + 200000) & 0xFFFFF; };
			up[v] = seen.emplace(grid(q.pos[0]) | grid(q.pos[1]) << 20 | grid(q.pos[2]) << 40, v).first->second;
		}
	}
	for (size_t i = 0; i + 2 < m.index.size(); i += 3)
		for (int k = 1; k < 3; k++)
			up[rootOf(up, m.index[i + (size_t)k])] = rootOf(up, m.index[i]);
	struct Box {
		Vec3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
		void add(Vec3 a, Vec3 b) {
			lo = {fminf(lo.x, a.x), fminf(lo.y, a.y), fminf(lo.z, a.z)};
			hi = {fmaxf(hi.x, b.x), fmaxf(hi.y, b.y), fmaxf(hi.z, b.z)};
		}
	};
	std::unordered_map<uint32_t, Box> boxes;
	for (uint32_t i : m.index) {
		const Vec3 p = {m.verts[i].pos[0] * side, m.verts[i].pos[1], m.verts[i].pos[2]};
		boxes[rootOf(up, i)].add(p, p);
	}
	std::unordered_map<uint32_t, int> kinds;
	Box found[kPieceCount];
	for (const auto &b : boxes)
		for (int k = kPieceTrigger; k <= kPieceUpper; k++)
			if (fits(b.second.lo, b.second.hi, kBoxes[k], tol)) {
				kinds[b.first] = k;
				found[k].add(b.second.lo, b.second.hi);
				break;
			}
	bool all = true;
	for (int k = kPieceTrigger; k <= kPieceUpper; k++) {
		const bool ok = covers(found[k].lo, found[k].hi, kBoxes[k], 0.7f);
		all = all && ok;
		if (say)
			m.notes += std::string("  repérage : ") + kBoxes[k].name + (ok ? " trouvé\n" : " absent\n");
	}
	if (say)
		m.notes += "  morceaux d'un seul tenant : " + std::to_string(boxes.size()) + "\n";
	int listed = 0;
	for (const auto &b : boxes) // (pour ajuster les places si une pièce manque)
		if (say && !all && listed++ < 60) {
			char line[160];
			snprintf(line, sizeof(line), "    de %.3f %.3f %.3f à %.3f %.3f %.3f\n", b.second.lo.x, b.second.lo.y, b.second.lo.z, b.second.hi.x, b.second.hi.y, b.second.hi.z);
			m.notes += line;
		}
	for (uint32_t i : m.index) {
		const auto k = kinds.find(rootOf(up, i));
		m.verts[i].kind = all && k != kinds.end() ? (float)k->second : 0.0f;
	}
	return all;
}

// (1.27.1) Le casque ne donne pas forcément le modèle dans le repère attendu (chez le mainteneur, il était à l'envers) : on
// essaie les 24 orientations droites, son coin ramené au bon endroit, et on garde celle où toutes les pièces sont à leur place.
// (1.28.2) Une manette d'une seule forme articulée (celle que donne le Quest 3) : les os disent quelle pièce est où. On la
// tourne et la déplace pour que ses cinq pièces tombent sur celles qu'on attend (moindres carrés, quaternion de Horn).
static bool piecesByBones(Model3D &m, int hand) {
	Vec3 lo[kPieceCount], hi[kPieceCount];
	for (int k = 0; k < kPieceCount; k++)
		lo[k] = {1e9f, 1e9f, 1e9f}, hi[k] = {-1e9f, -1e9f, -1e9f};
	for (const Model3D::Vert &v : m.verts) {
		const int k = (int)v.kind;
		lo[k] = {fminf(lo[k].x, v.pos[0]), fminf(lo[k].y, v.pos[1]), fminf(lo[k].z, v.pos[2])};
		hi[k] = {fmaxf(hi[k].x, v.pos[0]), fmaxf(hi[k].y, v.pos[1]), fmaxf(hi[k].z, v.pos[2])};
	}
	Vec3 from[5], to[5], cf = {0, 0, 0}, ct = {0, 0, 0};
	bool all = true;
	for (int k = kPieceTrigger; k <= kPieceUpper; k++) {
		const bool have = lo[k].x < hi[k].x;
		m.notes += std::string("  os : ") + kBoxes[k].name + (have ? " trouvé\n" : " absent\n");
		all = all && have;
		const int i = k - kPieceTrigger;
		const Vec3 b = (kBoxes[k].lo + kBoxes[k].hi) * 0.5f;
		from[i] = (lo[k] + hi[k]) * 0.5f;
		to[i] = {hand ? -b.x : b.x, b.y, b.z};
		cf = cf + from[i] * 0.2f;
		ct = ct + to[i] * 0.2f;
	}
	if (!all)
		return false;
	float s[3][3] = {{0}};
	for (int i = 0; i < 5; i++) {
		const Vec3 a = from[i] - cf, b = to[i] - ct;
		const float av[3] = {a.x, a.y, a.z}, bv[3] = {b.x, b.y, b.z};
		for (int r = 0; r < 3; r++)
			for (int c = 0; c < 3; c++)
				s[r][c] += av[r] * bv[c] * 1e4f;
	}
	const float n[4][4] = {{s[0][0] + s[1][1] + s[2][2], s[1][2] - s[2][1], s[2][0] - s[0][2], s[0][1] - s[1][0]},
	                       {s[1][2] - s[2][1], s[0][0] - s[1][1] - s[2][2], s[0][1] + s[1][0], s[2][0] + s[0][2]},
	                       {s[2][0] - s[0][2], s[0][1] + s[1][0], s[1][1] - s[0][0] - s[2][2], s[1][2] + s[2][1]},
	                       {s[0][1] - s[1][0], s[2][0] + s[0][2], s[1][2] + s[2][1], s[2][2] - s[0][0] - s[1][1]}};
	float shift = 0.0f; // (la plus grande valeur propre : la matrice décalée pour qu'elle soit aussi la plus grande en taille)
	for (int r = 0; r < 4; r++) {
		float sum = 0.0f;
		for (int c = 0; c < 4; c++)
			sum += fabsf(n[r][c]);
		shift = fmaxf(shift, sum);
	}
	float q[4] = {0.6f, 0.5f, 0.4f, 0.3f};
	for (int it = 0; it < 3000; it++) {
		float x[4], len = 0.0f;
		for (int r = 0; r < 4; r++) {
			x[r] = shift * q[r];
			for (int c = 0; c < 4; c++)
				x[r] += n[r][c] * q[c];
			len += x[r] * x[r];
		}
		len = sqrtf(len);
		if (!(len > 1e-12f))
			return false;
		for (int r = 0; r < 4; r++)
			q[r] = x[r] / len;
	}
	const Quat rot = {q[1], q[2], q[3], q[0]};
	float worst = 0.0f;
	for (int i = 0; i < 5; i++)
		worst = fmaxf(worst, length(rotate(rot, from[i] - cf) + ct - to[i]));
	char line[160];
	snprintf(line, sizeof(line), "  os : tournée de %.0f degrés, écart au plus %.1f mm\n", 2.0f * acosf(clampf(fabsf(q[0]), 0.0f, 1.0f)) * 57.29578f, worst * 1000.0f);
	m.notes += line;
	if (worst > 0.020f) // (une autre manette)
		return false;
	m.lo = {1e9f, 1e9f, 1e9f};
	m.hi = {-1e9f, -1e9f, -1e9f};
	for (Model3D::Vert &v : m.verts) {
		const Vec3 p = rotate(rot, Vec3{v.pos[0], v.pos[1], v.pos[2]} - cf) + ct, d = rotate(rot, Vec3{v.normal[0], v.normal[1], v.normal[2]});
		v.pos[0] = p.x; v.pos[1] = p.y; v.pos[2] = p.z;
		v.normal[0] = d.x; v.normal[1] = d.y; v.normal[2] = d.z;
		m.lo = {fminf(m.lo.x, p.x), fminf(m.lo.y, p.y), fminf(m.lo.z, p.z)};
		m.hi = {fmaxf(m.hi.x, p.x), fmaxf(m.hi.y, p.y), fmaxf(m.hi.z, p.z)};
		if ((int)v.kind == kPieceMenu) // (elle n'a pas sa propre teinte)
			v.kind = 0.0f;
	}
	return true;
}

// (1.35) Ce que l'image dit de chaque pièce, pour les rapports : sa transparence et sa clarté, à ses sommets.
std::string controllerPaintNotes(const Model3D &m) {
	float alpha[kPieceCount] = {0}, light[kPieceCount] = {0};
	int count[kPieceCount] = {0};
	std::string notes;
	for (const Model3D::Part &p : m.parts) {
		notes += p.blend ? "  matière : transparente\n" : p.mask ? "  matière : découpée\n" : "  matière : opaque\n";
		if (p.image < 0 || (size_t)p.image >= m.images.size() || (size_t)p.first + p.count > m.index.size())
			continue;
		const Model3D::Image &img = m.images[(size_t)p.image];
		if (img.w < 1 || img.h < 1 || img.rgba.size() < (size_t)img.w * img.h * 4)
			continue;
		for (uint32_t i = p.first; i < p.first + p.count; i++) {
			const Model3D::Vert &v = m.verts[m.index[i]];
			const int k = (int)v.kind;
			if (k < 0 || k >= kPieceCount || !(fabsf(v.uv[0]) < 100.0f) || !(fabsf(v.uv[1]) < 100.0f))
				continue;
			const int x = std::min(img.w - 1, (int)((v.uv[0] - floorf(v.uv[0])) * (float)img.w)), y = std::min(img.h - 1, (int)((v.uv[1] - floorf(v.uv[1])) * (float)img.h));
			const uint8_t *q = &img.rgba[((size_t)y * img.w + x) * 4];
			alpha[k] += q[3];
			light[k] += (float)(q[0] + q[1] + q[2]) / 3.0f;
			count[k]++;
		}
	}
	for (int k = 0; k < kPieceCount; k++)
		if (count[k]) {
			char line[160];
			snprintf(line, sizeof(line), "  image de « %s » : opaque à %.0f sur 255, claire à %.0f\n", kBoxes[k].name, alpha[k] / (float)count[k], light[k] / (float)count[k]);
			notes += line;
		}
	return notes;
}

// (1.34.1) Le haut d'une pièce ronde au-dessus du plateau autour d'elle.
float controllerRise(const Model3D &m, int hand, int piece) {
	const Vec3 at = controllerAnchor(hand, piece);
	float top = -1e9f, plate = -1e9f;
	for (const Model3D::Vert &v : m.verts) {
		const Vec3 p = Vec3{v.pos[0], v.pos[1], v.pos[2]} - at;
		const float h = dot(p, kControllerUp), side = length(p - kControllerUp * h);
		if ((int)v.kind == piece)
			top = fmaxf(top, h);
		else if ((int)v.kind == kPieceBody && side < 0.009f && fabsf(h) < 0.012f && dot(Vec3{v.normal[0], v.normal[1], v.normal[2]}, kControllerUp) > 0.7f)
			plate = fmaxf(plate, h);
	}
	return top < -1.0f || plate < -1.0f ? -1.0f : top - plate;
}

bool findControllerPieces(Model3D &m, int hand) {
	if (m.skinned) {
		auto report = [&](const char *pose, bool ok) {
			char line[160];
			snprintf(line, sizeof(line), "  pose « %s » : %s, les boutons dépassent de %.1f et %.1f mm\n", pose, ok ? "reconnue" : "non reconnue", controllerRise(m, hand, kPieceLower) * 1000.0f, controllerRise(m, hand, kPieceUpper) * 1000.0f);
			m.notes += line;
		};
		// (les deux poses, et celle où les boutons dépassent le mieux du plateau, de deux millimètres)
		const std::vector<Model3D::Vert> rest = m.verts;
		auto off = [&]() {
			const float a = controllerRise(m, hand, kPieceLower), b = controllerRise(m, hand, kPieceUpper);
			return fabsf(a - 0.0020f) + fabsf(b - 0.0020f);
		};
		const bool restOk = piecesByBones(m, hand);
		report("os", restOk);
		const float restOff = restOk ? off() : 1e9f;
		if (m.bind.size() == rest.size()) {
			const std::vector<Model3D::Vert> fitted = m.verts;
			const Vec3 lo = m.lo, hi = m.hi;
			m.verts = m.bind;
			const bool bindOk = piecesByBones(m, hand);
			report("fabrication", bindOk);
			if (!bindOk || off() > restOff) {
				m.verts = fitted;
				m.lo = lo;
				m.hi = hi;
			}
			m.bind.clear();
			m.bind.shrink_to_fit();
			if (restOk || bindOk) {
				// (dernier recours : un bouton encore sous le plateau est remonté)
				for (int k = kPieceStick + 1; k <= kPieceUpper; k++) {
					const float rise = controllerRise(m, hand, k);
					if (rise > 0.0006f || rise < -0.02f)
						continue;
					for (Model3D::Vert &v : m.verts)
						if ((int)v.kind == k) {
							const Vec3 up = kControllerUp * (0.0020f - rise);
							v.pos[0] += up.x; v.pos[1] += up.y; v.pos[2] += up.z;
						}
					m.notes += "  bouton remonté\n";
				}
				return true;
			}
		} else if (restOk) {
			return true;
		}
		m.verts = rest;
		for (Model3D::Vert &v : m.verts)
			v.kind = 0.0f;
	}
	if (piecesAsPlaced(m, hand, false))
		return piecesAsPlaced(m, hand, true);
	const std::vector<Model3D::Vert> verts = m.verts;
	const Vec3 lo0 = m.lo, hi0 = m.hi;
	const PieceBox &body = kBoxes[kPieceBody];
	const Vec3 mid = {(hand ? -0.5f : 0.5f) * (body.lo.x + body.hi.x), 0.5f * (body.lo.y + body.hi.y), 0.5f * (body.lo.z + body.hi.z)};
	static const int perm[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
	for (int p = 0; p < 6; p++)
		for (int s = 0; s < 8; s++) {
			const float sg[3] = {s & 1 ? -1.0f : 1.0f, s & 2 ? -1.0f : 1.0f, s & 4 ? -1.0f : 1.0f};
			const bool odd = p == 1 || p == 2 || p == 5;
			if ((sg[0] * sg[1] * sg[2] < 0.0f) != odd)
				continue; // (une rotation, pas un miroir)
			auto turn = [&](const float *v) { return Vec3{v[perm[p][0]] * sg[0], v[perm[p][1]] * sg[1], v[perm[p][2]] * sg[2]}; };
			const float a[3] = {lo0.x, lo0.y, lo0.z}, b[3] = {hi0.x, hi0.y, hi0.z};
			const Vec3 ta = turn(a), tb = turn(b), move = mid - (ta + tb) * 0.5f;
			for (size_t i = 0; i < verts.size(); i++) {
				const Vec3 q = turn(verts[i].pos) + move, n = turn(verts[i].normal);
				Model3D::Vert &v = m.verts[i];
				v.pos[0] = q.x; v.pos[1] = q.y; v.pos[2] = q.z;
				v.normal[0] = n.x; v.normal[1] = n.y; v.normal[2] = n.z;
			}
			m.lo = {fminf(ta.x, tb.x) + move.x, fminf(ta.y, tb.y) + move.y, fminf(ta.z, tb.z) + move.z};
			m.hi = {fmaxf(ta.x, tb.x) + move.x, fmaxf(ta.y, tb.y) + move.y, fmaxf(ta.z, tb.z) + move.z};
			if (piecesAsPlaced(m, hand, false)) {
				char line[120];
				snprintf(line, sizeof(line), "  repérage : modèle tourné (sens %d%d) et déplacé de %.3f %.3f %.3f\n", p, s, move.x, move.y, move.z);
				m.notes += line;
				return piecesAsPlaced(m, hand, true);
			}
		}
	m.verts = verts;
	m.lo = lo0;
	m.hi = hi0;
	return piecesAsPlaced(m, hand, true);
}

} // namespace lolvr

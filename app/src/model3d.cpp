// lol-vr-3d — model3d.cpp (voir model3d.h). Tout ce qui vient du fichier est borné avant d'être lu.
#include "model3d.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
		if (a["type"].str != types[dims])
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

	bool mesh(int id, const Mat4 &at, const std::string &name) {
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
			const uint32_t base = (uint32_t)out.verts.size();
			Vec3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
			for (size_t i = 0; i < n; i++) {
				Model3D::Vert v = {};
				const Vec3 p = transformPoint(at, {pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2]});
				Vec3 m = nor.empty() ? Vec3{0, 0, 0} : transformDir(at, {nor[i * 3], nor[i * 3 + 1], nor[i * 3 + 2]});
				if (length(m) > 1e-9f)
					m = normalize(m);
				v.pos[0] = p.x; v.pos[1] = p.y; v.pos[2] = p.z;
				v.normal[0] = m.x; v.normal[1] = m.y; v.normal[2] = m.z;
				if (!uv.empty()) {
					v.uv[0] = uv[i * 2];
					v.uv[1] = uv[i * 2 + 1];
				}
				out.verts.push_back(v);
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
		// (une forme articulée est donnée au repos : ses pièces ne la déplacent pas)
		const int m = n["mesh"].integer(-1);
		if (m >= 0 && !mesh(m, n["skin"].kind == Json::kNum ? identity() : at, n["name"].str)) {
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

} // namespace lolvr

// lol-vr-3d — mode développeur : voir devtools.h.
#include "devtools.h"

#include <cstdio>
#include <cstring>

namespace lolvr {

void DevJournal::add(double t, const std::string &line) {
	if (line == last_)
		return;
	last_ = line;
	entries_.push_back({t, line});
	// (30 s gardées, et pas plus de 4000 lignes)
	size_t drop = 0;
	while (drop < entries_.size() && (t - entries_[drop].t > 30.0 || entries_.size() - drop > 4000))
		drop++;
	if (drop > 0)
		entries_.erase(entries_.begin(), entries_.begin() + (long)drop);
}

std::string DevJournal::text(double now, double seconds) const {
	std::string s;
	char head[32];
	for (const Entry &e : entries_) {
		if (now - e.t > seconds)
			continue;
		snprintf(head, sizeof head, "%8.2f s : ", e.t - now);
		s += head + e.line + "\n";
	}
	return s;
}

static uint32_t crc32(const uint8_t *p, size_t n) {
	static uint32_t table[256];
	static bool ready = false;
	if (!ready) {
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;
			for (int k = 0; k < 8; k++)
				c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			table[i] = c;
		}
		ready = true;
	}
	uint32_t c = 0xFFFFFFFFu;
	for (size_t i = 0; i < n; i++)
		c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
	return c ^ 0xFFFFFFFFu;
}

void ZipWriter::add(const std::string &name, const std::vector<uint8_t> &data) {
	files_.push_back({name, data, crc32(data.data(), data.size())});
}

void ZipWriter::add(const std::string &name, const std::string &text) {
	add(name, std::vector<uint8_t>(text.begin(), text.end()));
}

static void put16(std::vector<uint8_t> &o, uint32_t v) {
	o.push_back(v & 0xFF);
	o.push_back((v >> 8) & 0xFF);
}
static void put32(std::vector<uint8_t> &o, uint32_t v) {
	put16(o, v & 0xFFFF);
	put16(o, v >> 16);
}

bool ZipWriter::write(const std::string &path) const {
	std::vector<uint8_t> out, central;
	for (const File &f : files_) {
		const uint32_t offset = (uint32_t)out.size();
		// en-tête local : version 1.0, drapeau 0x800 (noms en UTF-8), sans compression
		put32(out, 0x04034b50);
		put16(out, 10);
		put16(out, 0x800);
		put16(out, 0);
		put16(out, 0);
		put16(out, 0x21); // (1980-01-01)
		put32(out, f.crc);
		put32(out, (uint32_t)f.data.size());
		put32(out, (uint32_t)f.data.size());
		put16(out, (uint32_t)f.name.size());
		put16(out, 0);
		out.insert(out.end(), f.name.begin(), f.name.end());
		out.insert(out.end(), f.data.begin(), f.data.end());
		put32(central, 0x02014b50);
		put16(central, 10);
		put16(central, 10);
		put16(central, 0x800);
		put16(central, 0);
		put16(central, 0);
		put16(central, 0x21);
		put32(central, f.crc);
		put32(central, (uint32_t)f.data.size());
		put32(central, (uint32_t)f.data.size());
		put16(central, (uint32_t)f.name.size());
		put16(central, 0);
		put16(central, 0);
		put16(central, 0);
		put16(central, 0);
		put32(central, 0);
		put32(central, offset);
		central.insert(central.end(), f.name.begin(), f.name.end());
	}
	const uint32_t cdOffset = (uint32_t)out.size();
	out.insert(out.end(), central.begin(), central.end());
	put32(out, 0x06054b50);
	put16(out, 0);
	put16(out, 0);
	put16(out, (uint32_t)files_.size());
	put16(out, (uint32_t)files_.size());
	put32(out, (uint32_t)central.size());
	put32(out, cdOffset);
	put16(out, 0);
	FILE *fp = fopen(path.c_str(), "wb");
	if (!fp)
		return false;
	const bool ok = fwrite(out.data(), 1, out.size(), fp) == out.size();
	return fclose(fp) == 0 && ok;
}

std::vector<uint8_t> devPpm(const uint8_t *rgba, int w, int h, int shrink, bool flipY) {
	if (shrink < 1)
		shrink = 1;
	const int ow = w / shrink, oh = h / shrink;
	char head[64];
	const int n = snprintf(head, sizeof head, "P6\n%d %d\n255\n", ow, oh);
	std::vector<uint8_t> out(head, head + n);
	out.reserve(out.size() + (size_t)ow * oh * 3);
	for (int y = 0; y < oh; y++) {
		const int sy = (flipY ? oh - 1 - y : y) * shrink;
		for (int x = 0; x < ow; x++) {
			const uint8_t *p = rgba + ((size_t)sy * w + (size_t)x * shrink) * 4;
			out.push_back(p[0]);
			out.push_back(p[1]);
			out.push_back(p[2]);
		}
	}
	return out;
}

std::vector<uint8_t> devWav(const std::vector<int16_t> &samples, int rate) {
	const uint32_t bytes = (uint32_t)(samples.size() * 2);
	std::vector<uint8_t> out;
	out.reserve(44 + bytes);
	auto text = [&](const char *s) { out.insert(out.end(), s, s + 4); };
	auto num = [&](uint32_t v, int n) {
		for (int i = 0; i < n; i++)
			out.push_back((uint8_t)(v >> (8 * i)));
	};
	text("RIFF");
	num(36 + bytes, 4);
	text("WAVE");
	text("fmt ");
	num(16, 4);
	num(1, 2); // (PCM)
	num(1, 2); // (mono)
	num((uint32_t)rate, 4);
	num((uint32_t)rate * 2, 4);
	num(2, 2);
	num(16, 2);
	text("data");
	num(bytes, 4);
	for (int16_t s : samples)
		num((uint16_t)s, 2);
	return out;
}

void devDrawScreen(std::vector<uint8_t> &rgba, int w, int h, const DevEye &eye, const DevScreen &screen, const uint8_t *game, int gw, int gh) {
	if (w < 1 || h < 1 || gw < 1 || gh < 1 || screen.w <= 0 || screen.h <= 0 || rgba.size() < (size_t)w * h * 4)
		return;
	const Quat back = conjugate(screen.rot);
	const Vec3 o = rotate(back, eye.pos - screen.center);
	const float R = screen.curve;
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			uint8_t *p = &rgba[((size_t)y * w + x) * 4];
			if (p[3] == 255)
				continue;
			const Vec3 d = rotate(back, rotate(eye.rot, Vec3{eye.left + (eye.right - eye.left) * (x + 0.5f) / w, eye.down + (eye.up - eye.down) * (y + 0.5f) / h, -1.0f}));
			float t, sx;
			if (R > 0) { // (un cylindre vertical, son axe à R devant l'écran)
				const float oz = o.z - R, a = d.x * d.x + d.z * d.z, b = o.x * d.x + oz * d.z, c = o.x * o.x + oz * oz - R * R;
				const float q = b * b - a * c;
				if (a < 1e-9f || q < 0)
					continue;
				t = (-b + sqrtf(q)) / a;
				sx = screen.w * atan2f(o.x + t * d.x, -(oz + t * d.z)) / (2.0f * atanf(screen.w * 0.5f / R)); // (le même arc que la couche)
			} else {
				if (d.z > -1e-6f)
					continue;
				t = -o.z / d.z;
				sx = o.x + t * d.x;
			}
			const float u = sx / screen.w + 0.5f, v = 0.5f - (o.y + t * d.y) / screen.h;
			if (t <= 0 || u < 0 || u >= 1 || v < 0 || v >= 1)
				continue;
			const uint8_t *g = game + ((size_t)(int)(v * gh) * gw + (int)(u * gw)) * 3;
			for (int k = 0; k < 3; k++) {
				const int c = p[k] + g[k] * (255 - p[3]) / 255;
				p[k] = (uint8_t)(c > 255 ? 255 : c);
			}
		}
}

bool devReadFile(const std::string &path, std::vector<uint8_t> &out) {
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	out.clear();
	uint8_t buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, f)) > 0)
		out.insert(out.end(), buf, buf + n);
	fclose(f);
	return true;
}

} // namespace lolvr

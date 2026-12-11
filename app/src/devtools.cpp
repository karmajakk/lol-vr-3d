// lol-vr-3d — mode développeur : voir devtools.h.
#include "devtools.h"

#include <cstdio>
#include <cstring>

namespace lolvr {

// Les points qui restent à vérifier (mis à jour à chaque version). Une ligne par point :
// identifiant | région | point | ce que tu devrais voir.
static const char *const kChecklist = R"(intro|Château de Richard|Intro du jeu (nouvelle partie)|Le noir jusqu'au gros plan du garde ; plus d'image du garde dans le couloir juste avant.
portes|Château de Richard|Portes du château, des boutiques, du trône (saves 094, 090)|La porte en direct reste exactement à la place de la porte 3D ; elle ne monte plus.
flaques|South wood|Flaques d'eau (niveau 3)|Immobiles quand tu tournes la tête ou le groupe.
plafond|Mine|Porte à bouton, porte de fer (save 071, niveau 6)|La porte touche le linteau, plus de jour au-dessus.
scotia3|North wood|Scotia (save 080)|Plus de trous dans ses cheveux.
auberge|Divers|Devant l'auberge (save 082)|Plus d'écran tout noir en attendant la scène.
lueur3|Divers|Timothy à l'auberge|Plus de blanc autour de la boîte de texte.
sortie|Divers|Sortie de l'auberge|Retour direct à la forêt, aucune fenêtre de scène un instant.
devdrag|Divers|Fenêtre du mode développeur|Tu la déplaces en tenant sa barre de titre.
devnom|Divers|Nom d'un rapport|Champ « Nom du rapport » : clique dedans et tape ; le .zip porte ce nom.
ui|Divers|Interface pendant les scènes (save 089)|Les fenêtres ne bougent plus au début ni à la fin d'une scène.
parchemin2|Divers|Lecture d'un parchemin (save 089)|Le parchemin et son texte, en gros plan ; plus de fenêtre noire.
marina2|Southern wood|Entrée dans la marina (save 081)|Plus de sursaut ni de micro-image de la dame avant le bateau.
quitter|Divers|Quitter le jeu (menu disquette)|La question « quitter ? » toujours à hauteur des yeux.
barriere3|Upper Opinwood|Barrière de Scotia (save 076)|En la détruisant, plus de gros plan : l'animation reste sur la barrière.
eclair3|Mine|Sort éclair|L'éclair couché sur le sol, du milieu de la vue jusqu'à toi, comme dans le jeu ; plus d'éclair dans l'interface.
bois|Mine|Escalier de bois qui monte (niveau 12)|De vraies marches en 3D, comme l'escalier de pierre.
portail2|Mine|Entrer dans un portail (niveau 16)|Le noir tout de suite, puis l'arrivée ; plus pris dans l'image du portail.
devmode|Divers|Mode développeur|« Liste » et « Signaler » dans le menu du poignet ; un rapport crée un .zip dans le dossier rapports.
)";

std::vector<DevItem> devChecklist() {
	std::vector<DevItem> out;
	const char *p = kChecklist;
	while (*p) {
		const char *e = strchr(p, '\n');
		if (!e)
			e = p + strlen(p);
		std::string line(p, e);
		p = *e ? e + 1 : e;
		DevItem it;
		std::string *f[4] = {&it.id, &it.region, &it.point, &it.expect};
		size_t k = 0, s = 0;
		for (int i = 0; i < 4; i++) {
			k = i < 3 ? line.find('|', s) : std::string::npos;
			*f[i] = line.substr(s, k == std::string::npos ? std::string::npos : k - s);
			if (k == std::string::npos)
				break;
			s = k + 1;
		}
		if (!it.id.empty() && !it.point.empty())
			out.push_back(it);
	}
	return out;
}

void devLoadChecks(std::vector<DevItem> &items, const std::string &path) {
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return;
	char buf[1024];
	while (fgets(buf, sizeof buf, f)) {
		char *tab = strchr(buf, '\t');
		if (!tab)
			continue;
		*tab = 0;
		const bool on = tab[1] == '1';
		for (DevItem &it : items)
			if (it.id == buf)
				it.checked = on;
	}
	fclose(f);
}

std::string devChecksText(const std::vector<DevItem> &items) {
	std::string s;
	for (const DevItem &it : items)
		s += it.id + "\t" + (it.checked ? "1" : "0") + "\t" + it.region + " : " + it.point + "\n";
	return s;
}

bool devSaveChecks(const std::vector<DevItem> &items, const std::string &path) {
	FILE *f = fopen(path.c_str(), "wb");
	if (!f)
		return false;
	const std::string s = devChecksText(items);
	const bool ok = fwrite(s.data(), 1, s.size(), f) == s.size();
	fclose(f);
	return ok;
}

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

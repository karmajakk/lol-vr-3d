// lol-vr-3d — mode développeur : voir devtools.h.
#include "devtools.h"

#include <cstdio>
#include <cstring>

namespace lolvr {

// Les points qui restent à vérifier (mis à jour à chaque version). Une ligne par point :
// identifiant | région | point | ce que tu devrais voir.
static const char *const kChecklist = R"(magie1280a|Combat|1.28 : B tenu, lâcher à chaque niveau ; puis très vite, en combat|Le niveau monte de 1 à 4 en une seconde environ, une vibration à chaque cran ; lâcher lance. Dis si c'est trop lent ou trop vite
magie1280b|Combat|1.28 : B tenu, puis Y sans lâcher B|Les niveaux se ferment, rien ne part
sac1280|Interface|1.28 : décoller le sac, l'approcher de l'autre côté de la colonne ; relancer le jeu|Il se colle de ce côté et y reste
scene1280|Scènes|1.28 : Timothy à l'auberge, un compagnon qui parle, puis une boutique|La Colonne disparaît, puis revient ; en boutique elle reste, sans couvrir l'image
porte1280|Portes|1.28 : la colonne devant le bouton d'une porte|Elle s'éclaircit au regard, s'efface quand la main vise le bouton ; le clic ouvre la porte
vue1280|Interface|1.28 : Réglages VR → Interface|Colonne, puis Regroupée, puis Colonne ; chacune où tu l'avais laissée
sac1273a|Interface|1.27.3 : ouvrir la barre rapide, puis tout le sac, puis le livre|Cases plus grandes, gros boutons ; le bas du sac à la hauteur du bas du livre
sac1273b|Interface|1.27.3 : la barre rapide dans le sac ouvert|Un cadre de pierre, plus de jaune
menu1273a|Menus au poignet|1.27.3 : pendant l'introduction, cliquer la disquette|Le menu au poignet, aucun éclair devant les yeux
menu1273b|Menus au poignet|1.27.3 : devant la marina, la disquette, puis « Charger une partie »|La liste au poignet, jamais un grand écran devant
lieu1273|Lieux|1.27.3 : avancer vers l'auberge et la marina|L'image du lieu, le décor autour immobile
controles1272a|Interface|1.27.2 : Réglages VR → Manettes et boutons, page 1 puis « Page 2 »|Tout se lit sans s'approcher ; aucune ligne plus petite que les autres
controles1272b|Interface|1.27.2 : la page 1 ouverte, enfoncer le joystick gauche|La page 2 arrive, sa ligne s'allume ; la gâchette et les joysticks ne tournent pas la page
controles1272c|Interface|1.27.2 : les étiquettes des manettes|L'action seule, au long ; on voit quel bouton grâce au fil
colonne1271a|Interface|1.27.1 : ouvrir le sac, puis tout le sac|Les boutons sont sous les cases, sur un socle de pierre ; rien ne dépasse
colonne1271b|Interface|1.27.1 : décoller le sac, l'agrandir par un coin, le recoller ; pareil pour le livre|L'équerre paraît au coin ; recollé, il reprend sa taille
texte1271a|Textes|1.27.1 : foncer dans une porte fermée ou cliquer la bourse, gâchette tenue sur le texte, le déplacer|Il suit le doigt et reste tant que tu tiens ; le texte suivant paraît là
texte1271b|Textes|1.27.1 : le même texte, par un coin|Il grandit et rapetisse
texte1271c|Textes|1.27.1 : un clic bref à travers le texte|Il agit sur le donjon derrière
scene1271|Scènes|1.27.1 : l'auberge, puis une boutique, sac ouvert|La Colonne est à côté de l'image, sans la couvrir ; après, elle est où tu l'avais
auberge1271|Lieux|1.27.1 : face à l'auberge, deux quarts de tour, puis deux autres|Son image d'un coup, jamais le mur de forêt
marina1271|Lieux|1.27.1 : la même chose à la marina|Pas de noir en se détournant, pas de forêt en revenant
plume1271|Menus|1.27.1 : la plume tenue une seconde|La sauvegarde rapide se recharge
astuces1271|Astuces|1.27.1 : Manettes et boutons → Astuces|Trois pages à lire ; rien ne revient en jeu
manettes1271|Interface|1.27.1 : Réglages VR → Manettes et boutons|La page devant toi ; les manettes à l'endroit, habillées, avec leurs étiquettes ; un bouton enfoncé s'allume
manettes1270a|Interface|1.27 : Réglages VR → Manettes et boutons|Tes vraies manettes de chaque côté de la page, la gauche à gauche, les boutons visibles ; elles pivotent doucement
colonne1260a|Interface|1.26 (Colonne) : gâchette tenue sur le sac ouvert, le tirer, le lâcher|Il se décolle avec une petite vibration et reste là ; les personnages ne bougent pas ; ses boutons le suivent
colonne1260b|Interface|1.26 (Colonne) : rapporter le sac près de sa place|Il se recolle à la pierre, une vibration
colonne1260c|Interface|1.26 (Colonne) : la même chose avec le livre de sorts|Il se décolle et se recolle ; la pierre se referme et se rouvre
colonne1260d|Interface|1.26 (Colonne) : sac décollé, passer d'une rangée à tout le sac, l'agrandir par un coin, le fermer et le rouvrir|La barre rapide ne bouge pas ; il garde sa place et sa taille
colonne1260e|Interface|1.26 (Colonne) : tout placer, quitter, relancer|La colonne, le sac et le livre sont où tu les as laissés
livre1260|Scènes|1.26 (Colonne) : recevoir les sorts après l'empoisonnement de Richard|Le livre s'ouvre seul et se forme sur la pierre, sous les boutons ; il reste ouvert
sortie1163|Manoir de Roland|1.16.3 : sortir du manoir|Le noir dès le dernier pas, jamais dans un mur, puis la forêt.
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

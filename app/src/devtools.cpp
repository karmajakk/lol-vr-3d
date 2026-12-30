// lol-vr-3d — mode développeur : voir devtools.h.
#include "devtools.h"

#include <cstdio>
#include <cstring>

namespace lolvr {

// Les points qui restent à vérifier (mis à jour à chaque version). Une ligne par point :
// identifiant | région | point | ce que tu devrais voir.
static const char *const kChecklist = R"(engrenage1301|Interface|1.30.1 : l'engrenage au poignet, sur la page des contrôles et dans l'image du jeu|Argent partout
filet1301|Interface|1.30.1 : la barre rapide, seule puis avec tout le sac|Un mince filet doré autour d'elle seulement
auberge1301|Lieux|1.30.1 : sur la case de l'auberge, se tourner vers elle|Son image tout de suite, sans mur de forêt avant
menu1301|Lieux|1.30.1 : devant la fenêtre de l'auberge, avant d'entrer, cliquer l'engrenage|Le menu s'ouvre ; refermé, on est encore devant l'auberge
boite1301|Interface|1.30.1 : la fin d'un dialogue, et entre deux répliques|Jamais de boîte vide
utiliser1300|Combat|1.30 : un remède en main, garder la gâchette sur un personnage blessé|Un cercle se remplit, puis il l'utilise ; relâcher avant la fin ne fait rien ; un clic bref ouvre la fiche
joystick1300|Combat|1.30 : un remède en main, joystick droit vers le haut|Le personnage visé l'utilise, sinon celui au cadre bleu ; jamais en tournant
ranger1300|Interface|1.30 : Y, un objet en main, puis Y en visant un objet au sol|Il va dans le sac, après la barre rapide ; celui du sol y va d'un coup
bourse1300|Interface|1.30 : cliquer la bourse, un objet en main|L'objet est rangé, le sac reste ouvert ou fermé
plein1300|Interface|1.30 : ranger, le sac et la barre rapide pleins|L'objet reste en main, la manette vibre fort, le jeu dit que le sac est plein
colonne1290|Interface|1.29 : ouvrir le sac, puis tout le sac, puis le livre|Même hauteur que les personnages, collé sans décalage ; les boutons dehors ; le livre dans la pierre, dessous
fiche1290|Interface|1.29 : cliquer un personnage, puis le même|Sa fiche contre la Colonne, à l'opposé du sac ; elle se ferme ; prendre et équiper un objet y marche
coins1290|Interface|1.29 : le sac et le livre ouverts, viser un coin de l'ensemble|L'équerre est au coin de l'ensemble ; tout grandit ensemble
livre1290|Scènes|1.29 : recevoir le livre de sorts|Le bloc s'ouvre seul sous les personnages, le parchemin s'y forme
magie1282|Combat|1.28.2 : B, le joystick droit vers le haut ou le bas, B|Le niveau change d'une ligne par poussée, sans tourner ; le sort part ; Y annule
engrenage1282|Menus|1.28.2 : le poignet gauche, puis l'image du jeu en grand écran|L'engrenage ouvre le menu, la disquette sauvegarde ; l'engrenage est aussi dans l'image du jeu
nettete1282|Menus|1.28.2 : ouvrir le menu du jeu, puis Réglages VR|La même netteté et les mêmes couleurs
escalier1282|Lieux|1.28.2 : dans les mines, un escalier qui descend, une case avant|Les marches se voient, leur bord est clair
manettes1282|Interface|1.28.2 : Réglages VR → Manettes et boutons|Les manettes à l'endroit, avec leurs étiquettes ; sinon, un rapport de là
lyle1281|Scènes|1.28.1 : parler à Lyle jusqu'à sa question|Les trois réponses se voient et se cliquent ; pas de Colonne
objet1281|Scènes|1.28.1 : la marina, le marais, Draracle : quelqu'un attend un objet|La Colonne est cachée pendant qu'on parle, et revient pour donner l'objet
auberge1281|Lieux|1.28.1 : sortir de l'auberge avec Timothy|Aucune boîte vide ; la Colonne se voit quand le compas apparaît
texte1281|Textes|1.28.1 : prendre un objet, viser la boîte de texte, la tenir ; puis un clic bref|Elle se déplace de partout ; le clic bref la ferme ; son cadre est entier
clavier1281|Clavier|1.28.1 : taper vite un nom de sauvegarde ou de rapport|Les bonnes lettres
scene1280|Scènes|1.28 : Timothy à l'auberge, un compagnon qui parle, puis une boutique|La Colonne disparaît, puis revient ; en boutique elle reste, sans couvrir l'image
porte1280|Portes|1.28 : la colonne devant le bouton d'une porte|Elle s'éclaircit au regard, s'efface quand la main vise le bouton ; le clic ouvre la porte
menu1273a|Menus au poignet|1.27.3 : pendant l'introduction, cliquer l'engrenage|Le menu au poignet, aucun éclair devant les yeux
menu1273b|Menus au poignet|1.27.3 : devant la marina, l'engrenage, puis « Charger une partie »|La liste au poignet, jamais un grand écran devant
lieu1273|Lieux|1.27.3 : avancer vers l'auberge et la marina|L'image du lieu, le décor autour immobile
colonne1271b|Interface|1.27.1 : décoller le sac, l'agrandir par un coin, le recoller ; pareil pour le livre|L'équerre paraît au coin ; recollé, il reprend sa taille
scene1271|Scènes|1.27.1 : l'auberge, puis une boutique, sac ouvert|La Colonne est à côté de l'image, sans la couvrir ; après, elle est où tu l'avais
plume1271|Menus|1.27.1 : la disquette du poignet tenue une seconde|La sauvegarde rapide se recharge
astuces1271|Astuces|1.27.1 : Manettes et boutons → Astuces|Trois pages à lire ; rien ne revient en jeu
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

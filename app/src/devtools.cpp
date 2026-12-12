// lol-vr-3d — mode développeur : voir devtools.h.
#include "devtools.h"

#include <cstdio>
#include <cstring>

namespace lolvr {

// Les points qui restent à vérifier (mis à jour à chaque version). Une ligne par point :
// identifiant | région | point | ce que tu devrais voir.
static const char *const kChecklist = R"(relief3|Confort|0.89 : Relief monstres sur Oui, devant un monstre ou un garde ; bouge la tête de côté|Le corps a du volume (il bombe vers toi) ; avec Non, plat comme avant.
dos1|Confort|0.89 : laisse un monstre te frapper de dos|Trois petites vibrations rapides dans les deux mains, et un bord rouge bien visible autour de la vue.
auberge3|Lieux|0.89 : un pas vers l'auberge, puis vers la marina|Du mur à l'écran de la scène d'un coup, déjà allumé ; plus de fondu ni d'effet de mise au point.
sortie5|Lieux|0.89 : sortie de l'auberge par EXIT|Le noir, puis la forêt en 3D ; jamais l'écran du jeu avec le panneau de pierre, pas de deuxième noir.
marina5|Lieux|0.89 : la marina — payer la dame, puis le bateau|Son fondu, le noir, puis le bateau ; elle ne revient pas un instant en rouge.
poignet2|Confort|0.89 : poignet gauche, en partie|La disquette côté main, l'engrenage côté coude, à la même hauteur.
poignet3|Confort|0.89 : dans une boutique ou une scène|L'engrenage grisé (rien au clic) ; la disquette marche encore. Dehors, l'engrenage normal.
modes1|Général|0.89 : immersif (fenêtres déplacées ou agrandies), puis classique, puis immersif|Les fenêtres reviennent où elles étaient, à leur taille, groupées ou séparées comme avant.
pause1|Général|0.89 : menu du jeu → Réglages VR, puis Confort, puis Manettes ; attends devant un monstre|Le jeu reste en pause tant que ces fenêtres sont ouvertes ; il reprend à la fermeture.
rangement1|Général|0.87 (rangement) : un tour rapide — menu de l'engrenage, mode immersif, réalité mixte, une boutique, une sauvegarde rapide|Tout se comporte exactement comme en 0.86.
relief1|Confort|Confort : Relief monstres sur Oui, devant un monstre puis un personnage ; bouge la tête de côté|Ils ont du volume (le milieu plus proche que les bords), la silhouette ne change pas ; pas de trou ni de pointe.
relief2|Confort|Relief : un monstre qui s'anime, qui se tourne|Le relief suit chaque image, sans clignotement.
coup1|Confort|Laisse un monstre te frapper de face, puis de côté, puis de dos (tourne-toi)|Face : les deux mains d'un coup. Côté : surtout la main de ce côté. Dos : deux coups gauche-droite et un bord rouge discret.
coup2|Confort|Poison ou piège|Les deux mains, sans bord rouge.
son3d1|Confort|Confort : Son 3D sur Oui, puis un monstre ou une porte sur le côté, puis derrière toi|Le bruit vient de sa case ; tourne la tête : il reste à sa place. Derrière un mur : étouffé.
son3d2|Confort|Son 3D : la musique, les voix, tes coups et tes sorts|Inchangés (pas déplacés), aucun craquement.
engrenage2|Confort|Poignet gauche|Le nouvel engrenage d'acier, gros, à six dents.
poignet1|Confort|Poignet gauche|Deux boutons : l'engrenage ouvre le menu du jeu ; la disquette fait trois petites vibrations et une nouvelle sauvegarde « Rapide jj/mm hh:mm » apparaît dans Charger.
retrait1|Confort|Enlève le casque en plein donjon, puis remets-le|Le menu du jeu est ouvert (le jeu en pause) ; dans une boutique : le jeu figé, il reprend au retour.
confort1|Confort|Réglages VR, Confort : vignette légère puis forte, en marchant et en tournant|Les bords s'assombrissent pendant le mouvement seulement ; rien à l'arrêt.
confort2|Confort|Confort : pas en fondu, puis instantanés|Fondu : un bref noir à chaque pas et virage. Instantanés : la pièce saute d'une case, les virages aussi.
confort3|Confort|Confort : luminosité +1 à +4 dans la mine|Le donjon, l'écran et le mode cinéma plus clairs ; les fenêtres et menus inchangés.
confort4|Confort|Confort : vibrations coupées, faibles, fortes ; marcher contre un mur|Les vibrations suivent le réglage ; une secousse en butant contre un mur.
confort5|Confort|Confort : calibrer ma hauteur, assis puis debout|Les yeux à la hauteur du jeu, sans que la vue tourne.
auberge2|Divers|Arrivée à l'auberge (save 082 : un pas)|L'écran de la scène apparaît une seule fois, d'un coup ; plus de noir au milieu ni de saut de place.
sortie4|Divers|Sortie de l'auberge par EXIT|Le fondu au noir du jeu, puis directement le donjon ; plus d'écran avec le cadre du jeu.
marina4|Southern wood|Marina (save 081) : l'arrivée, puis payer la dame|Une seule apparition de l'écran à l'arrivée ; plus d'image de la dame entre le noir et le bateau.
barriere6|Upper Opinwood|Barrière de Scotia (save 076)|La même image du mur à un pas ou à deux pas (approche-toi une fois, puis recule).
portail3|Mine|Portail (save 100)|Le noir dès le pas dans le portail, comme les autres.
descend2|Mine|Escalier qui descend (save 101)|Le même escalier 3D que les autres.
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

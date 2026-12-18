// lol-vr-3d — mode développeur : voir devtools.h.
#include "devtools.h"

#include <cstdio>
#include <cstring>

namespace lolvr {

// Les points qui restent à vérifier (mis à jour à chaque version). Une ligne par point :
// identifiant | région | point | ce que tu devrais voir.
static const char *const kChecklist = R"(compas1|Auberge de Timothy|1.4.1 : d'une partie sauvée avant d'avoir le compas, le récupérer chez Philippe puis sortir|L'aiguille se pose aussitôt sur la bonne direction, sans tourner en rond.
modes2|Général|1.4 : passer en mode classique (toutes ses vues), puis revenir en immersif|L'engrenage et la disquette restent sur le bras dans tous les modes.
lieu6|Auberge de Timothy|1.4 : s'avancer devant l'auberge (sa fenêtre s'ouvre), puis un pas ou un clic|On entre dans l'auberge d'un coup : plus d'étape devant la porte.
curseur1|Général|1.4 : viser l'écran, les fenêtres, le menu de départ|Plus de flèche du jeu nulle part ; le point du pointeur un peu plus grand. Un objet tenu suit toujours le pointeur.
poignet7|Menus au poignet|1.4 : tenir la gâchette sur un menu du poignet (ou la carte) et lever ou baisser la main|La fenêtre monte ou descend (gardé) ; plus de tige. Elle dépasse un peu plus vers la main, tournée de 15° de moins vers le bras.
contour1|Interface|1.4 : regarder autour du parchemin et des cases des personnages|Plus de liseré autour du vide découpé.
onglet1|Inventaire|1.4 : l'onglet de gauche de l'inventaire et le parchemin|Un espace entre les deux.
lyle3|Lyle|1.4 : faire face à Lyle|Sa scène commence sans montrer d'abord le cadre de sa fenêtre.
tour2|Tour blanche|1.4 : regarder le sol de la Tour blanche, puis le trou de l'escalier qui descend|De vraies dalles alignées d'une case à l'autre ; plus de barre au milieu du trou.
menuvr1|Menus au poignet|1.4 : ouvrir le menu VR au poignet, puis le menu du jeu|Même largeur, sans bande noire autour.
texte2|Auberge de Timothy|1.4 : une longue réplique dans l'auberge|Toutes les lignes visibles dans la boîte de texte.
parchemin3|Général|1.4 : lire un parchemin ou une note|Moitié moins grand qu'avant.
charger1|Menu du jeu|1.4 : menu, Charger une partie (puis, après une défaite, Charger)|Plus d'image du jeu ni de fenêtre noire entre les deux fenêtres.
timothy2|Personnages|1.4 : Timothy se joint au groupe|Sa case apparaît avec son portrait, sans cases de pierre vides avant.
cases1|Personnages|1.3 : regarder les cases des personnages (interface regroupée, puis fenêtres séparées)|Chaque case entière (portrait, nom, barres, mains) et la ligne de messages ; plus de pierre autour ni entre elles.
texte1|Auberge de Timothy|1.3 : parler à Timothy, puis une remarque d'un personnage dans le donjon|La boîte de texte aussi large que l'inventaire, bords alignés ; le texte va à la ligne dans cette largeur.
lieu5|Lieux|1.3 : sur la case d'un lieu, viser son image de côté et cliquer|On entre d'un clic, sans quart de tour.
tour1|Tour blanche|1.3 : l'escalier qui descend, puis le mur du fond au bout de la salle|L'ouverture de l'escalier à hauteur d'homme (environ 2 m) ; l'image du mur du fond comme celle du jeu.
marina2|Marina|1.3 : donner le parchemin à la dame, jusqu'au bateau|La dame reste, puis le bateau d'un coup : plus de fondu au noir ni de dame pâle entre les deux.
poignet1|Menus au poignet|1.2 : ouvrir le menu de l'engrenage (et le menu VR), puis la carte au poignet|Leur bord côté main au-dessus du poignet, sur le milieu de l'avant-bras, plus haut qu'avant ; ils ne dépassent plus loin après le coude.
poignet3|Menus au poignet|1.2 : le menu ouvert, ouvrir le coude (l'avant-bras vers l'avant), puis tourner le poignet sur lui-même|Le coude : le menu tourne à moitié avec l'avant-bras. Le poignet : il ne bouge pas. Toujours droit.
poignet4|Menu du jeu|1.2 : le menu du jeu au poignet (Charger, Sauvegarder…)|Moins large qu'avant (24 cm), sur la même tige ; un coin l'agrandit encore.
plantage1|Général|1.1 : si le jeu plante (un livre, un parchemin), le relancer puis faire un rapport|Le rapport emporte plantage.txt : ce qui se passait et où le programme a planté.
mort1|Général|1.1 : mourir, puis charger une partie depuis la fenêtre de défaite|La liste des parties devant soi, pas au poignet, sans écran noir entre les deux.
buck1|Hutte de Buck|1.1 : sortir de la hutte par EXIT|Le groupe est posé sur le chemin, sans pas en arrière glissé.
auberge3|Auberge de Timothy|1.0 : s'avancer vers l'auberge, cliquer sur sa fenêtre, puis sur la porte|Sur la case de la porte, l'image de l'auberge tout de suite (plus de forêt une demi-seconde, plus de fondus) ; un clic entre aussitôt.
auberge4|Auberge de Timothy|1.0 : cliquer EXIT en tenant déjà le joystick vers l'avant|Le groupe repart dès que le donjon revient, sans relâcher le joystick.
carte5|Carte au poignet|1.0 : carte au poignet, ouvrir l'atlas (droitier, puis gaucher)|La carte au-dessus du bras des icônes (le droit d'un droitier, le gauche d'un gaucher), même avec un menu ouvert sur l'autre bras.
menu6|Menus au poignet|1.0 : ouvrir le menu de l'engrenage, puis la carte|Les fenêtres montent du milieu de l'avant-bras, sur la ligne des boutons, plus penchées vers soi.
escalier6|Mines|1.0 : s'approcher d'un escalier qui descend dans les mines|L'ouverture noire d'avant (comme en 0.98) ; dans la Tour blanche, le passage qui s'assombrit reste.
parchemin2|Général|1.0 : interface Regroupée ou Fenêtres, avec des sorts|Plus de liseré gris ni de pixels de pierre au bord du parchemin (au-dessus du rouleau du haut surtout).
escalier4|Général|0.99 : s'approcher d'un escalier qui descend (la Tour blanche, les mines)|Plus de rectangle noir net : le passage continue, de plus en plus sombre, jusqu'au noir.
escalier5|Général|0.99 : sur la case à côté d'un escalier qui descend, sans y faire face, regarder de côté|On voit son ouverture comme de face, pas un mur.
parchemin1|Général|0.99 : interface Regroupée, puis Fenêtres, avec des sorts|Le parchemin seul, sans la pierre grise autour ; en Regroupée, il flotte à gauche du bloc. Les clics sur les sorts marchent.
bras1|Général|0.98 : mode immersif, carte « Poignet » ; regarder les deux avant-bras, puis tenir le bras devant soi comme une montre|Gauche, du coude vers la main : disquette, engrenage, ZZZ. Droit : une bande de pierre — boussole, atlas, lanterne, bourse — de la main vers le coude. Tout à l'endroit, sur les deux bras ; pas de curseur de souris dans les icônes.
bras2|Général|0.98 : Confort → Main « Gaucher », puis revenir à « Droitier »|Tout change de bras et reste à l'endroit.
bras3|Général|0.98 : Mode VR Classique (grand écran), puis Réalité mixte PC 486, puis Réalité mixte Fenêtres|Classique et PC 486 : rien sur les bras, les menus devant. Fenêtres : disquette, engrenage et ZZZ seulement.
bras4|Général|0.98 : dans l'introduction (le choix du héros), l'engrenage|Il n'est plus grisé : les Réglages VR s'ouvrent.
menu5|Général|0.98 : l'engrenage, puis Réglages VR ; la carte au poignet|Le menu du jeu, les Réglages VR et la carte : droits, au-dessus du milieu de l'avant-bras.
ecran1|Général|0.98 : une scène (le roi Richard) : viser un coin de l'écran courbe|L'équerre est tout contre le coin.
auberge1|Général|0.98 : avancer sur la case devant l'auberge, cliquer la porte tout de suite ; puis EXIT et avancer aussitôt|On entre dès la première image ; dehors, le groupe avance tout de suite.
auberge2|Général|0.98 : dans l'auberge, l'engrenage ; et les textes du jeu coupés|Le menu du jeu s'ouvre sur l'écran, pas l'image de l'auberge au poignet ; la ligne de messages reste la ligne de messages.
fiche1|Général|0.98 : interface Fenêtres, la fiche d'un personnage|Plus de barre noire à côté de l'écran.
lyle2|Général|0.98 : à côté de la cellule de Lyle, regarder son mur de côté|Son image à plat sur le mur, comme un tableau ; plus de vide ni d'image de profil.
rapide4|Général|0.97 : la disquette tenue 2 s dans une boutique|Rien ne se charge : deux petites vibrations.
menu3|Général|0.96 : l'engrenage ; puis « Réglages VR », Confort, Manettes, Crédits ; un coin d'une de ces fenêtres|Le menu du jeu, puis chaque fenêtre, s'ouvrent au-dessus du poignet de l'engrenage (la carte s'efface le temps du menu). Un coin agrandit ou rapetisse ; elles restent collées au poignet.
menu4|Général|0.96 : mode développeur, « Signaler un bug » ; et la défaite (le groupe vaincu)|Le rapport s'ouvre devant, avec le clavier ; la boîte de la défaite aussi, devant.
carte3|Général|0.96 : Carte « Classique », puis « Flottante »|Classique : aucune icône aux poignets, la colonne revient, la page du jeu en plein écran. Flottante : les icônes aux poignets, la fenêtre de la carte à sa place d'avant.
coupe1|Scènes|0.92 : l'auberge (entrer, sortir), Lyle, la marina (la dame puis le bateau)|Jamais de noir entre deux images d'une scène : l'image reste, puis la suivante d'un coup. La sortie : noir jusqu'à la 3D.
lieux2|Lieux|0.92 : face à l'auberge, clic sur la porte dans la fenêtre|On entre d'un seul clic, sans fondu.
escalier3|Mine|0.92 : un escalier qui descend, en approchant|Une pente douce, des marches qu'on devine jusqu'au noir.
alcove1|Mine|0.92 : le parchemin de l'alcôve, de face puis de côté|Il reste à plat dans l'alcôve, sans en dépasser.
lyle1|Tour blanche|0.91 : la cellule de Lyle, avant de le rencontrer|Lyle enchaîné sur le mur du fond ; dès que la rencontre commence, il quitte le mur.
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

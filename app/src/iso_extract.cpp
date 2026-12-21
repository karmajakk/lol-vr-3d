// lol-vr-3d — iso_extract.cpp (voir iso_extract.h)
#include "iso_extract.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <set>

namespace lolvr {

void syncDir(const std::string &dir);

namespace {

// Bornes : un CD fait au plus 900 Mo ; Lands of Lore, 209 fichiers.
const int kMaxFiles = 20000, kMaxDepth = 8;
const uint32_t kMaxDirBytes = 4u * 1024u * 1024u;

uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

struct Reader {
	int fd = -1;
	const IsoImage *img = nullptr;
	~Reader() {
		if (fd >= 0)
			close(fd);
	}
	bool readRaw(uint64_t off, void *dst, size_t n) const {
		uint8_t *d = (uint8_t *)dst;
		while (n) {
			const ssize_t r = pread(fd, d, n, (off_t)off);
			if (r < 0 && errno == EINTR)
				continue;
			if (r <= 0)
				return false;
			d += r;
			off += (uint64_t)r;
			n -= (size_t)r;
		}
		return true;
	}
	// n octets de données à partir du secteur logique lba (le saut des en-têtes des secteurs bruts compris)
	bool read(uint32_t lba, uint32_t skip, void *dst, size_t n) const {
		uint8_t *d = (uint8_t *)dst;
		uint64_t sector = lba + skip / 2048;
		uint32_t in = skip % 2048;
		while (n) {
			const size_t part = std::min<size_t>(n, 2048 - in);
			const uint64_t off = sector * (uint64_t)img->sectorBytes + (uint64_t)img->dataOffset + in;
			if (off + part > img->fileBytes || !readRaw(off, d, part))
				return false;
			d += part;
			n -= part;
			in = 0;
			sector++;
		}
		return true;
	}
};

// Le nom d'une entrée, sans « ;1 » ni point final ; vide s'il n'est pas sûr (seulement lettres, chiffres, _ - .)
std::string cleanName(const uint8_t *p, int len) {
	std::string s((const char *)p, (size_t)len);
	const size_t semi = s.find(';');
	if (semi != std::string::npos)
		s.resize(semi);
	while (!s.empty() && s.back() == '.')
		s.pop_back();
	if (s.empty() || s == "." || s == ".." || s.size() > 64)
		return std::string();
	for (char c : s)
		if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.'))
			return std::string();
	return s;
}

struct Entry {
	std::string name;
	uint32_t lba, size;
	bool dir;
};

// Les entrées d'un dossier. Faux : dossier illisible ou suspect.
bool listDir(const Reader &rd, uint32_t lba, uint32_t size, std::vector<Entry> &out, std::string &detail) {
	if (size == 0 || size > kMaxDirBytes) {
		detail = "dossier de taille impossible";
		return false;
	}
	std::vector<uint8_t> buf(size);
	if (!rd.read(lba, 0, buf.data(), size)) {
		detail = "dossier illisible";
		return false;
	}
	uint32_t i = 0;
	while (i < size) {
		const uint8_t len = buf[i];
		if (len == 0) { // (la suite au secteur suivant)
			i = (i / 2048 + 1) * 2048;
			continue;
		}
		if (len < 34 || i + len > size) {
			detail = "entrée de dossier abîmée";
			return false;
		}
		const uint8_t *r = &buf[i];
		const int nameLen = r[32];
		if (33 + nameLen > len) {
			detail = "nom d'entrée abîmé";
			return false;
		}
		const bool isDir = (r[25] & 2) != 0;
		if (!(nameLen == 1 && (r[33] == 0 || r[33] == 1))) { // (pas « . » ni « .. »)
			if ((r[25] & 0x80) || r[26] || r[27]) { // (fichier en plusieurs morceaux, entrelacé : pas sur ce CD)
				detail = "fichier en plusieurs parties";
				return false;
			}
			Entry e;
			e.name = cleanName(r + 33, nameLen);
			if (e.name.empty()) {
				detail = "nom de fichier inattendu";
				return false;
			}
			e.lba = le32(r + 2);
			e.size = le32(r + 10);
			e.dir = isDir;
			out.push_back(e);
		}
		i += len;
	}
	return true;
}

bool upperEq(const std::string &a, const char *b) {
	if (a.size() != strlen(b))
		return false;
	for (size_t i = 0; i < a.size(); i++)
		if (toupper((unsigned char)a[i]) != toupper((unsigned char)b[i]))
			return false;
	return true;
}

bool mkdirs(const std::string &path) {
	size_t pos = 1;
	while (true) {
		pos = path.find('/', pos);
		const std::string part = pos == std::string::npos ? path : path.substr(0, pos);
		if (mkdir(part.c_str(), 0700) != 0 && errno != EEXIST)
			return false;
		if (pos == std::string::npos)
			return true;
		pos++;
	}
}

// Les noms des fichiers et des sous-dossiers, sur le disque aussi
void syncDirs(const std::string &dir) {
	if (DIR *d = opendir(dir.c_str())) {
		while (dirent *e = readdir(d)) {
			const std::string full = dir + "/" + e->d_name;
			struct stat st;
			if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..") && lstat(full.c_str(), &st) == 0 && S_ISDIR(st.st_mode))
				syncDirs(full);
		}
		closedir(d);
	}
	syncDir(dir);
}

} // namespace

void syncDir(const std::string &dir) {
	const int fd = open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd >= 0) {
		fsync(fd);
		close(fd);
	}
}

// (1.7.2) GAME.DAT d'abord ; sinon la première image .iso ou .bin qui s'ouvre et contient le jeu ; sinon la
// première par ordre de nom (pour dire ce qui ne va pas) : un autre gros fichier .bin ne bloque plus rien.
std::string isoPickImage(const std::string &dir, uint64_t minBytes, bool &isGameDat) {
	isGameDat = false;
	std::vector<std::string> others;
	std::string gameDat;
	if (DIR *d = opendir(dir.c_str())) {
		while (dirent *e = readdir(d)) {
			const std::string n = e->d_name;
			if (n[0] == '.')
				continue;
			const bool dat = upperEq(n, "GAME.DAT");
			const std::string ext = n.size() > 4 ? n.substr(n.size() - 4) : std::string();
			if (!dat && !upperEq(ext, ".ISO") && !upperEq(ext, ".BIN"))
				continue;
			struct stat st;
			const std::string full = dir + "/" + n;
			if (stat(full.c_str(), &st) != 0 || !S_ISREG(st.st_mode) || (uint64_t)st.st_size < minBytes)
				continue;
			if (dat)
				gameDat = full;
			else
				others.push_back(full);
		}
		closedir(d);
	}
	if (!gameDat.empty()) {
		isGameDat = true;
		return gameDat;
	}
	std::sort(others.begin(), others.end());
	if (others.size() > 1)
		for (const std::string &o : others) {
			IsoImage im;
			std::string why;
			if (isoOpen(o, im, why) == kIsoOk)
				return o;
		}
	return others.empty() ? std::string() : others[0];
}

IsoResult isoOpen(const std::string &imagePath, IsoImage &img, std::string &detail) {
	img = IsoImage();
	img.imagePath = imagePath;
	Reader rd;
	rd.img = &img;
	rd.fd = open(imagePath.c_str(), O_RDONLY | O_CLOEXEC);
	struct stat st;
	if (rd.fd < 0 || fstat(rd.fd, &st) != 0 || !S_ISREG(st.st_mode)) {
		detail = "fichier illisible";
		return kIsoNotIso;
	}
	img.fileBytes = (uint64_t)st.st_size;
	// Le descripteur principal (secteur 16) : en secteurs de 2048, ou bruts de 2352
	uint8_t pvd[2048];
	bool found = false;
	for (int mode = 0; mode < 2 && !found; mode++) {
		img.sectorBytes = mode ? 2352 : 2048;
		img.dataOffset = mode ? 16 : 0;
		found = rd.read(16, 0, pvd, sizeof pvd) && pvd[0] == 1 && !memcmp(pvd + 1, "CD001", 5);
	}
	if (!found) {
		detail = "pas une image de CD";
		return kIsoNotIso;
	}
	if (le32(pvd + 128) % 65536 != 2048) { // (la taille de bloc logique, sur 16 bits)
		detail = "taille de bloc inattendue";
		return kIsoNotIso;
	}
	const char *v = (const char *)pvd + 40;
	img.volumeName.assign(v, 32);
	while (!img.volumeName.empty() && img.volumeName.back() == ' ')
		img.volumeName.pop_back();
	img.volumeBytes = (uint64_t)le32(pvd + 80) * (uint64_t)img.sectorBytes;
	if (img.volumeBytes > img.fileBytes) {
		detail = "image incomplète";
		return kIsoTruncated;
	}
	const uint8_t *root = pvd + 156;
	// Le dossier des données : celui qui contient GENERAL.PAK, à la racine ou un ou deux niveaux plus bas
	struct Dir {
		uint32_t lba, size;
		std::string path;
		int depth;
	};
	std::vector<Dir> queue{{le32(root + 2), le32(root + 10), std::string(), 0}};
	std::set<uint32_t> seen;
	int dataIndex = -1;
	std::vector<std::vector<Entry>> listed;
	for (size_t q = 0; q < queue.size() && dataIndex < 0; q++) {
		if (!seen.insert(queue[q].lba).second)
			continue;
		std::vector<Entry> es;
		if (!listDir(rd, queue[q].lba, queue[q].size, es, detail))
			return kIsoNotIso;
		for (const Entry &e : es)
			if (!e.dir && upperEq(e.name, "GENERAL.PAK"))
				dataIndex = (int)q;
		if (queue[q].depth < 2)
			for (const Entry &e : es)
				if (e.dir)
					queue.push_back({e.lba, e.size, queue[q].path + e.name + "/", queue[q].depth + 1});
	}
	if (dataIndex < 0) {
		detail = "GENERAL.PAK absent";
		return kIsoNoGame;
	}
	// Le dossier des données et ses sous-dossiers
	std::vector<Dir> todo{{queue[dataIndex].lba, queue[dataIndex].size, std::string(), 0}};
	seen.clear();
	while (!todo.empty()) {
		const Dir d = todo.back();
		todo.pop_back();
		if (!seen.insert(d.lba).second || d.depth > kMaxDepth)
			continue;
		std::vector<Entry> es;
		if (!listDir(rd, d.lba, d.size, es, detail))
			return kIsoNotIso;
		for (const Entry &e : es) {
			if (e.dir) {
				todo.push_back({e.lba, e.size, d.path + e.name + "/", d.depth + 1});
				continue;
			}
			const uint64_t end = ((uint64_t)e.lba + ((uint64_t)e.size + 2047) / 2048) * (uint64_t)img.sectorBytes;
			if (end > img.fileBytes) {
				detail = "fichier hors de l'image";
				return kIsoTruncated;
			}
			if ((int)img.files.size() >= kMaxFiles) {
				detail = "trop de fichiers";
				return kIsoNotIso;
			}
			img.files.push_back({d.path + e.name, e.lba, e.size});
			img.dataBytes += e.size;
		}
	}
	return kIsoOk;
}

IsoResult isoExtract(const IsoImage &img, const std::string &destDir, std::atomic<float> *progress,
                     const std::atomic<bool> *cancel, std::string &detail) {
	Reader rd;
	rd.img = &img;
	rd.fd = open(img.imagePath.c_str(), O_RDONLY | O_CLOEXEC);
	if (rd.fd < 0) {
		detail = "image illisible";
		return kIsoNotIso;
	}
	if (mkdir(destDir.c_str(), 0700) != 0) {
		detail = "dossier de destination impossible à créer";
		return kIsoWriteError;
	}
	std::vector<uint8_t> buf(1024 * 1024), back(1024 * 1024);
	uint64_t done = 0; // (écrits, puis relus : deux fois le total)
	IsoResult res = kIsoOk;
	for (const IsoFile &f : img.files) {
		const std::string out = destDir + "/" + f.path;
		const size_t slash = out.rfind('/');
		if (slash != std::string::npos && !mkdirs(out.substr(0, slash))) {
			detail = "dossier impossible à créer";
			res = kIsoWriteError;
			break;
		}
		const int fd = open(out.c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
		if (fd < 0) {
			detail = errno == ENOSPC ? "plus de place" : "fichier impossible à créer";
			res = errno == ENOSPC ? kIsoNoSpace : kIsoWriteError;
			break;
		}
		uint32_t pos = 0;
		while (pos < f.size && res == kIsoOk) {
			if (cancel && cancel->load()) {
				res = kIsoCancelled;
				break;
			}
			const size_t n = std::min<size_t>(buf.size(), f.size - pos);
			if (!rd.read(f.sector, pos, buf.data(), n)) {
				detail = "lecture de l'image impossible";
				res = kIsoTruncated;
				break;
			}
			size_t w = 0;
			while (w < n) {
				const ssize_t r = write(fd, buf.data() + w, n - w);
				if (r < 0 && errno == EINTR)
					continue;
				if (r <= 0) {
					detail = errno == ENOSPC ? "plus de place" : "écriture impossible";
					res = errno == ENOSPC ? kIsoNoSpace : kIsoWriteError;
					break;
				}
				w += (size_t)r;
			}
			pos += (uint32_t)n;
			done += n;
			if (progress && img.dataBytes)
				progress->store((float)((double)done / (2.0 * (double)img.dataBytes)));
		}
		// (1.7.2) Vraiment sur le disque (fsync), puis relu et comparé à l'image : l'image est effacée ensuite,
		// une coupure ou un disque fautif ne doit pas laisser un jeu abîmé sans elle.
		if (res == kIsoOk && fsync(fd) != 0) {
			detail = errno == ENOSPC ? "plus de place" : "écriture impossible";
			res = errno == ENOSPC ? kIsoNoSpace : kIsoWriteError;
		}
		if (res == kIsoOk) {
			posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED); // (relu du disque, pas de la mémoire)
			for (uint32_t p = 0; p < f.size && res == kIsoOk;) {
				if (cancel && cancel->load()) {
					res = kIsoCancelled;
					break;
				}
				const size_t n = std::min<size_t>(buf.size(), f.size - p);
				size_t got = 0;
				while (got < n) {
					const ssize_t r = pread(fd, back.data() + got, n - got, (off_t)(p + got));
					if (r < 0 && errno == EINTR)
						continue;
					if (r <= 0)
						break;
					got += (size_t)r;
				}
				if (got != n || !rd.read(f.sector, p, buf.data(), n) || memcmp(buf.data(), back.data(), n) != 0) {
					detail = "fichier relu différent";
					res = kIsoWriteError;
					break;
				}
				p += (uint32_t)n;
				done += n;
				if (progress && img.dataBytes)
					progress->store((float)((double)done / (2.0 * (double)img.dataBytes)));
			}
		}
		if (close(fd) != 0 && res == kIsoOk) {
			detail = "écriture impossible";
			res = kIsoWriteError;
		}
		if (res != kIsoOk)
			break;
	}
	if (res == kIsoOk)
		syncDirs(destDir);
	if (res != kIsoOk)
		removeTree(destDir);
	else if (progress)
		progress->store(1.0f);
	return res;
}

bool removeTree(const std::string &dir) {
	struct stat st;
	if (lstat(dir.c_str(), &st) != 0)
		return errno == ENOENT;
	if (!S_ISDIR(st.st_mode))
		return unlink(dir.c_str()) == 0;
	if (DIR *d = opendir(dir.c_str())) {
		while (dirent *e = readdir(d)) {
			if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
				continue;
			removeTree(dir + "/" + e->d_name);
		}
		closedir(d);
	}
	return rmdir(dir.c_str()) == 0;
}

} // namespace lolvr

// lol-vr-3d — mode développeur (le temps des travaux) : les
// rapports de bug (une sauvegarde, une capture de la vue, l'image du jeu, le journal des dernières
// secondes et une note, réunis dans un seul .zip).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lolvr {

// Le journal : une ligne par changement de l'état du jeu et de l'application, gardée 30 s.
class DevJournal {
public:
	void add(double t, const std::string &line); // (ignorée si c'est la même que la précédente)
	std::string text(double now, double seconds) const;

private:
	struct Entry {
		double t;
		std::string line;
	};
	std::vector<Entry> entries_;
	std::string last_;
};

// Un .zip sans compression (lisible partout).
class ZipWriter {
public:
	void add(const std::string &name, const std::vector<uint8_t> &data);
	void add(const std::string &name, const std::string &text);
	bool write(const std::string &path) const;

private:
	struct File {
		std::string name;
		std::vector<uint8_t> data;
		uint32_t crc;
	};
	std::vector<File> files_;
};

// Une image RVBA en PPM (P6), réduite d'un facteur entier, retournée de haut en bas au besoin.
std::vector<uint8_t> devPpm(const uint8_t *rgba, int w, int h, int shrink, bool flipY);
bool devReadFile(const std::string &path, std::vector<uint8_t> &out);

} // namespace lolvr

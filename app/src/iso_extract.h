// lol-vr-3d — iso_extract.h
// (1.7.0) Le jeu à partir de l'image de son CD : le joueur copie GAME.DAT (GOG) — ou l'image .iso / .bin
// de son propre CD — tel quel dans le dossier du jeu ; au premier lancement, l'application en extrait le
// dossier des données (celui qui contient GENERAL.PAK, avec ses sous-dossiers de langue), relit chaque
// fichier, puis efface GAME.DAT (1.7.2 : pas l'image .iso ou .bin du joueur).
//
// L'image est lue comme un CD de données ordinaire (ISO 9660, le seul descripteur principal : les noms
// courts en majuscules, sans extension Joliet ni Rock Ridge), en secteurs de 2048 octets, ou bruts de
// 2352 (une copie .bin d'un CD, MODE1 : les données à +16 dans chaque secteur). Aucune bibliothèque :
// une lecture bornée de partout (tailles, nombre de fichiers, profondeur, noms), parce que le fichier
// vient du joueur.
//
// Rien ici ne dépend d'Android : le banc d'essai (app/test/iso_test.cpp) l'essaie sur PC.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace lolvr {

enum IsoResult {
	kIsoOk = 0,
	kIsoNotIso,      // pas une image de CD de données lisible
	kIsoTruncated,   // l'image est plus courte que ce qu'elle annonce (copie incomplète)
	kIsoNoGame,      // une image lisible, mais sans GENERAL.PAK : pas le CD de Lands of Lore
	kIsoNoSpace,     // pas assez de place dans le casque
	kIsoWriteError,  // une écriture a échoué
	kIsoCancelled,
};

struct IsoFile {
	std::string path;     // chemin relatif au dossier des données, « / » entre les dossiers (ex. ENG/LANDS.ENG)
	uint32_t sector = 0;  // premier secteur logique
	uint32_t size = 0;    // octets
};

struct IsoImage {
	std::string imagePath;
	uint64_t fileBytes = 0;    // taille du fichier
	uint64_t volumeBytes = 0;  // taille annoncée par le CD (en octets de fichier, secteurs bruts compris)
	int sectorBytes = 2048;    // 2048, ou 2352 (secteurs bruts)
	int dataOffset = 0;        // 0, ou 16 (les données dans un secteur brut)
	std::string volumeName;
	std::vector<IsoFile> files;  // le dossier des données (celui de GENERAL.PAK) et ses sous-dossiers
	uint64_t dataBytes = 0;      // leur total
};

// Ouvre l'image et liste le dossier des données. kIsoOk, kIsoNotIso, kIsoTruncated ou kIsoNoGame.
IsoResult isoOpen(const std::string &imagePath, IsoImage &out, std::string &detail);

// Extrait les fichiers listés dans destDir (créé ; il ne doit pas exister). progress : de 0 à 1.
// cancel : mis à vrai, l'extraction s'arrête (kIsoCancelled). En cas d'échec, destDir est effacé.
IsoResult isoExtract(const IsoImage &img, const std::string &destDir, std::atomic<float> *progress,
                     const std::atomic<bool> *cancel, std::string &detail);

// (1.7.2) L'image à utiliser dans ce dossier (chemin complet, ou vide) : GAME.DAT d'abord, sinon un .iso ou un
// .bin d'au moins minBytes, de préférence un qui contient le jeu. isGameDat : c'est GAME.DAT, que
// l'application efface après l'extraction ; l'image de son propre CD (.iso, .bin) reste au joueur.
std::string isoPickImage(const std::string &dir, uint64_t minBytes, bool &isGameDat);

// (1.7.2) Les noms d'un dossier écrits sur le disque (après un renommage)
void syncDir(const std::string &dir);

// Efface un dossier et tout ce qu'il contient (sans suivre les liens). Vrai si plus rien n'existe.
bool removeTree(const std::string &dir);

} // namespace lolvr

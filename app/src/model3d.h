// lol-vr-3d — (1.27) un modèle 3D au format glTF binaire (GLB), tel que le casque fournit ses propres manettes.
// Lecture seule, sans OpenGL ni OpenXR (essayée hors du casque : scene_test, « modele »).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "vecmath.h"

namespace lolvr {

struct Model3D {
	struct Vert {
		float pos[3], normal[3], uv[2];
		float kind; // (1.28) à quelle pièce de la manette il est (kPiece...), une fois repérée
	};
	struct Part { // des triangles, avec leur couleur et leur image (-1 : aucune)
		uint32_t first = 0, count = 0;
		float color[4] = {1, 1, 1, 1};
		int image = -1;
		bool blend = false;
		bool mask = false;
	};
	struct Image {
		std::vector<uint8_t> file; // l'image telle qu'elle est dans le modèle (KTX2, PNG ou JPEG)
		int w = 0, h = 0;
		std::vector<uint8_t> rgba; // … et décodée (voir decodeModelImage)
	};
	std::vector<Vert> verts; // (chaque pièce déjà à sa place dans le modèle)
	std::vector<uint32_t> index;
	std::vector<Part> parts;
	std::vector<Image> images;
	Vec3 lo = {0, 0, 0}, hi = {0, 0, 0}; // ses dimensions, en mètres
	std::vector<Vert> bind;  // (1.34.1) forme articulée : la même, chaque pièce là où elle est sur la manette au repos (vide sinon)
	bool skinned = false; // (1.28.2) forme articulée : kind vient du nom de l'os qui porte chaque sommet
	std::string notes; // ce qu'il contient (pièces, places), pour les rapports
};

// Faux si le fichier est abîmé, démesuré ou d'une sorte qu'on ne lit pas : why dit pourquoi.
bool loadModel(const uint8_t *data, size_t size, Model3D &out, std::string &why);
// Décode l'image vers rgba, au plus maxSide de côté si elle a des tailles réduites (model_image.cpp).
bool decodeModelImage(Model3D::Image &img, int maxSide, std::string &why);

// (1.28) Les pièces d'une manette Touch Plus (Quest 3 et 3S), repérées par leur place : le casque peut les donner en un seul
// morceau et sans nom. Vrai si elles y sont toutes ; sinon la manette garde l'aspect que le casque lui donne, sans étiquettes.
enum ControllerPiece { kPieceBody = 0, kPieceTrigger, kPieceGrip, kPieceStick, kPieceLower, kPieceUpper, kPieceMenu, kPieceCount };
bool findControllerPieces(Model3D &m, int hand);
// Où pointe l'étiquette d'une pièce, dans le repère du modèle (hand : 0 la gauche).
Vec3 controllerAnchor(int hand, int piece);
// (1.34) … et par où son fil arrive : au-dessus du bouton, ou par le côté pour la gâchette et le grip, sinon le plateau le cachait.
Vec3 controllerWay(int hand, int piece);
// (1.34.1) De combien une pièce ronde dépasse du plateau, en mètres (repère du modèle).
float controllerRise(const Model3D &m, int hand, int piece);
std::string controllerPaintNotes(const Model3D &m);
// Le plateau : l'axe qui en sort, et le haut des lettres.
const Vec3 kControllerUp = {0.0f, 0.7915f, -0.6112f}, kControllerTop = {0.0f, -0.6112f, -0.7915f};

} // namespace lolvr

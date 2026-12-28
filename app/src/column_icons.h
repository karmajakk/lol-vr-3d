// Fait par scripts/dev/make_icons.py : ne pas modifier à la main.
// Les deux icônes de la colonne, en pixels du jeu : 0 transparent, sinon une couleur de la palette.
#pragma once

#include <cstdint>

namespace lolvr {

const int kColIconW = 19, kColIconH = 22;
const uint8_t kPouchPal[20][3] = {{0, 0, 0}, {22, 14, 10}, {31, 19, 13}, {50, 32, 21}, {66, 46, 35}, {82, 55, 37}, {95, 64, 42}, {103, 70, 45}, {57, 68, 105}, {111, 76, 50}, {94, 78, 77}, {117, 81, 53}, {123, 85, 56}, {129, 90, 60}, {133, 94, 63}, {139, 99, 67}, {148, 107, 73}, {105, 107, 131}, {156, 118, 87}, {177, 137, 97}};
const char *const kPouchArt[kColIconH] = {
	"...................",
	"......bb..bb..bb...",
	".....bttbbsqbbljb..",
	"....bttsstsmlmlb...",
	".....btshmqfehb....",
	"......bthloefb.....",
	".....brrrrkekb.....",
	".....brriiiiib.....",
	"....borrikkeegb....",
	"...bpsirijqljhfb...",
	"..bpsririfqoljgfb..",
	".bpqrilrifpnmjhgfb.",
	"bpqrifqrigqomjhhfb.",
	"bpqqhnqrihoonlhgfeb",
	"bpqqqqprignmmlhgfeb",
	"booppoppgjmljjgfedb",
	"blmnnoonmljjhhfeddb",
	".bjjmmmmljghgfedcb.",
	"..bggjlhjhgffedcb..",
	"...bffgghgfedccb...",
	"....bbffffdcbbb....",
	"......bbbbbb.......",
};
const uint8_t kScrollPal[20][3] = {{0, 0, 0}, {22, 14, 10}, {56, 31, 22}, {61, 43, 27}, {75, 50, 32}, {97, 68, 44}, {125, 71, 49}, {116, 90, 60}, {141, 85, 58}, {137, 111, 76}, {148, 119, 78}, {152, 124, 84}, {173, 147, 111}, {196, 167, 121}, {202, 177, 131}, {209, 184, 139}, {212, 188, 144}, {217, 193, 149}, {216, 197, 159}, {234, 217, 180}};
const char *const kScrollArt[kColIconH] = {
	"...................",
	"...................",
	"...................",
	".............bbbb..",
	"...........bbtmmtb.",
	"..........bnosefhsb",
	".........bnoqshlmjt",
	".......bbopqpqsjjht",
	".....bbijorqsmlmosb",
	"....bgigilnqlljfdb.",
	"...bbmgggghhlhedb..",
	"..bnopnifgeeeedb...",
	".boorqppgeeccbb....",
	"bnprrrqlkfccb......",
	"bqrqrmkjhfdb.......",
	".bqsllhfebb........",
	"..bjkhedb..........",
	"...bhedb...........",
	"....bbb............",
	"...................",
	"...................",
	"...................",
};

} // namespace lolvr

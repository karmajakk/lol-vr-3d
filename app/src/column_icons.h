// Fait par scripts/dev/make_icons.py : ne pas modifier à la main.
// Les deux icônes de la colonne, en demi-pixels du jeu : 0 transparent, sinon une couleur de la palette.
#pragma once

#include <cstdint>

namespace lolvr {

struct ColIcon {
	int w, h;
	const uint8_t (*pal)[3];
	const char *const *art;
};

const uint8_t kPouchPal[25][3] = {{0, 0, 0}, {22, 14, 10}, {32, 20, 13}, {56, 36, 24}, {39, 38, 51}, {74, 48, 31}, {83, 55, 36}, {91, 61, 39}, {49, 57, 88}, {98, 66, 42}, {104, 70, 45}, {109, 74, 48}, {112, 78, 52}, {117, 81, 53}, {122, 85, 55}, {67, 79, 118}, {127, 89, 58}, {133, 94, 62}, {139, 99, 67}, {145, 105, 72}, {152, 111, 77}, {93, 109, 152}, {125, 116, 125}, {161, 122, 88}, {179, 139, 99}};
const char *const kPouchArt[36] = {
	"...........bbbb....bbbb....bb.....",
	"..........byyyybbbbxuutbbbbnmb....",
	".........byyyyyyyxxxutsrqonmb.....",
	".........byyyutyyxxurkkrqnnb......",
	"..........byyxqkqsttogdfkmb.......",
	"..........bxyxrjjottlfdfkb........",
	"...........byytkhotrhddhlb........",
	"...........bxyulhntqfdfkb.........",
	"...........bwwxmjnsmddhb..........",
	"..........bvvvvvvvvvpppb..........",
	"..........bvvvvppppppppib.........",
	".........bbvvvpiiiiiiiiib.........",
	"........brsvpvpiemiieeeekb........",
	".......bqsuvpvpiettsolkllkb.......",
	"......brsxwvipvpenutrnlmmkhb......",
	".....brsuxvpiivpehttsqonmljgb.....",
	"....bqsuxvpidsvpifttsrqnnmlhfb....",
	"...bttxxwvieotvpifuttsqonmlkjgb...",
	"..brsuxwvpenuuvpegttsrronnljjhfb..",
	"..bstuxvpigxuwvpegssqqqonnljjhffb.",
	".brtuuwpiesutwvpektrqrrqnnlkjhgfb.",
	".brttuumggttswviemtsqrqonljkjhgfb.",
	"bqrsuuuuuutrrwvienrsoonmlkjjjhgffb",
	"boqstttttuttswviekoqommmlkkjjjhffb",
	"boqsstttttttstwiegqronnmnljjjjhfdb",
	"bnoqsttssssrrrqhhmrronnllljkkjhfdb",
	".booqsrrqrsrrrrqoqqonnnkjkjhhgfddb",
	".blmnqrrqqqrsrqooonmlkkjghhfffddb.",
	"..bjknqrqqorronnoommlkhhhggfddccb.",
	"..bjhjmooqooonmmmnlkkjhhgfdddccb..",
	"...bhhklmmlmnnmmkkljhhhhgfddccb...",
	"....bjjhjkkkmmlkjjhggffffdcccb....",
	".....bbhgghjkkjhjhgffdddccccb.....",
	".......bhggghjjggfffddccccbb......",
	"........bbbfffghgfddcccbbb........",
	"...........bbbbbbbbbbbb...........",
};
const ColIcon kPouch = {34, 36, kPouchPal, kPouchArt};
const uint8_t kScrollPal[25][3] = {{0, 0, 0}, {22, 14, 10}, {48, 26, 19}, {59, 42, 26}, {68, 43, 28}, {77, 49, 31}, {83, 62, 39}, {104, 56, 39}, {106, 80, 51}, {131, 74, 51}, {126, 98, 64}, {153, 92, 62}, {141, 113, 76}, {156, 126, 86}, {167, 137, 96}, {180, 154, 112}, {193, 167, 122}, {198, 175, 132}, {207, 181, 135}, {211, 187, 142}, {216, 193, 147}, {220, 197, 153}, {219, 201, 164}, {230, 212, 173}, {236, 219, 182}};
const char *const kScrollArt[31] = {
	"............................bb........",
	"..........................bbyybb......",
	".........................bxyyyyybb....",
	".......................bbryxkfinwyb...",
	"......................bqrsyqffffgpyb..",
	".....................bqqsuyrffimifpyb.",
	"...................bbqqqsvxyifnppmfuyb",
	"..................bpqrsstuvxtgipppimyb",
	".................bqqruvttuutxsgiopkiyy",
	"...............bbqsstvutttsvxtwmfgfoyy",
	".............bbikptvvusstvytmkqxxtwyyb",
	"............bhjlkmpuvusuxwmknnmknqrrb.",
	"..........bbllhhlmnotuvyommnmkiigedb..",
	".........blhhlljhjlmmpxmmoomkiigddb...",
	".........bnljhjljhjlkknkonmkifedbb....",
	".......bbrspljhjljhhjiggmkiifddb......",
	"......bqrstusnlhhjjfehhddggeddb.......",
	".....bqqsttuvtolhfhjfcehedddbb........",
	"...bbqrstvvutttqjhdfhfcceedb..........",
	"..brssstvvvussypkjhccffcccb...........",
	".bqrttuuuuuttxpkonihccdecb............",
	"bsstuvvuttvxwpknnmkhfcccb.............",
	".bbuvvvvtwwnkmmmkiigdecb..............",
	"..bvvvuvyrnmonmkigedbbb...............",
	"..bvuttxrknnnmkigddb..................",
	"...bbswwknnmkigfddb...................",
	".....bbkmnmkigedbb....................",
	"......bnnmkigedb......................",
	".......bkkigddb.......................",
	"........bbbdbb........................",
	"...........b..........................",
};
const ColIcon kScroll = {38, 31, kScrollPal, kScrollArt};

} // namespace lolvr

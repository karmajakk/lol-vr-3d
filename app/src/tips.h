// lol-vr — les astuces en jeu (1.9) : une petite note, au moment où elle sert, qui part quand le geste est
// fait. Ici, seulement la règle du jeu (quand, laquelle, jusqu'à quand), sans dessin ni casque : elle se
// teste sur PC (scene_test). Les textes et la note elle-même : ui_pages.cpp (renderTip) et ui_frame.cpp.
//
// Les règles, décidées par le mainteneur (docs/suivi.md) :
//   - une note à la fois, les autres attendent ;
//   - elle part quand le geste est fait, ou fermée de la gâchette, jamais après un délai ;
//   - (1.12.2) lue une fois, elle ne revient pas, même partie sans son geste (son moment passé) ; seules les deux
//     qui parlent de placer les fenêtres attendent leur clic, et reviennent jusque-là ;
//   - chacune une seule fois par installation (« Revoir les astuces » les remet) ;
//   - rien pendant une scène, un dialogue, un menu ; jamais un mot sur ce qui n'est pas à l'écran.
#pragma once

#include <stdint.h>

namespace lolvr {

struct LevelSnapshot;

// Le numéro est gardé dans les réglages (un bit par astuce) : une nouvelle s'ajoute à la fin, sans changer
// les autres. L'ordre où elles passent quand plusieurs sont prêtes : kOrder (tips.cpp).
enum TipId {
	kTipAttack = 0, // au combat : le bouton qui attaque
	kTipGrips,      // à plusieurs (1.11 : dès l'arrivée de Timothy) : changer de personnage
	kTipSpell,      // au combat : ouvrir et lancer un sort
	kTipPotion,     // un objet qui s'utilise en main : le clic droit sur un personnage
	kTipRest,       // le groupe fatigué, sans danger : le ZZZ
	kTipFloppy,     // dans le donjon : la sauvegarde rapide
	kTipInventory,  // la rangée visible de l'inventaire pleine
	kTipAtlas,      // l'atlas magique trouvé
	kTipWindows,    // (retirée en 1.21 : elle répétait kTipMenuWin)
	kTipSort,       // (1.9.2) l'inventaire ouvert en entier : le bouton de tri
	kTipLantern,    // la lanterne trouvée : son huile
	kTipWall,       // (retirée en 1.14.1 : les leviers ; voir retired)
	kTipComfort,    // l'engrenage connu : les réglages VR, le confort
	kTipMenuWin,    // (1.11) la première fois que l'engrenage ouvre le menu : agrandir et déplacer les fenêtres
	kTipDoor,       // (retirée en 1.14.1 : la première porte)
	kTipAtlasUse,   // la carte ouverte pour la première fois : la lire
	kTipForest,     // (retirée en 1.14.1 : la première forêt)
	kTipFallen,     // un personnage à terre : le sommeil n'y suffit pas (le jeu attend)
	kTipBehind,     // un premier coup dans le dos : l'éclair rouge (le jeu attend)
	kTipCompass,    // (retirée en 1.14.1 : la boussole)
	kTipFlee,       // (1.18) au combat, quelqu'un au rouge : fuir est permis (le manuel : « Fight or flee! »)
	kTipCount,
	kTipMenuLater = 100 // (1.10) pas une astuce : « le menu revient après la scène »
};

// Ce que l'application sait à cet instant.
struct TipInputs {
	double now = 0.0;
	bool calm = false;        // dans le donjon, sans scène, dialogue, menu ni fenêtre de réglages
	bool menuOpen = false;    // (1.11) le menu du jeu est ouvert (sans autre fenêtre par-dessus)
	bool mapCalm = false;     // la carte est ouverte, et rien d'autre
	bool hitBehind = false;   // un coup vient d'arriver de dos
	bool foughtNow = false;   // un monstre vient de blesser le groupe, ou le groupe d'en toucher un
	int characters = 0, selected = 0;
	bool sleeping = false;
	// Ce qui est à l'écran ou au poignet dans le mode en cours, et les boutons du profil actif
	bool attackButton = false, charButton = false, magicButton = false, useButton = false;
	bool zzzShown = false, floppyShown = false, atlasIconShown = false, windowsShown = false;
	bool lanternIconShown = false, sortShown = false;
	int invRow = -1;          // la rangée visible de l'inventaire fermé (-1 : ouvert, ou pas de fenêtre)
	bool mapOpen = false;     // la carte est déjà ouverte
	uint32_t gestures = 0;    // les gestes faits depuis la dernière image (un bit par TipId)
	bool closed = false;      // la note vient d'être fermée de la gâchette
};

class Tips {
public:
	void update(const TipInputs &in, const LevelSnapshot &level);
	int shown() const { return visible ? current : -1; } // la note à montrer (-1 : aucune)
	static bool freezing(int tip) { return tip == kTipAttack || tip == kTipFallen || tip == kTipBehind; } // (1.11 : trois)
	bool freezes() const { return freezing(shown()); } // (1.9.2) le jeu attend tant qu'elle est là
	bool appeared() const { return justShown; }          // elle vient d'apparaître (une petite vibration)
	uint32_t seenMask() const { return seen; }           // pour les réglages
	void setSeenMask(uint32_t m) { seen = m; }
	bool takeChanged() { const bool c = changed; changed = false; return c; } // (à enregistrer)
	// (1.14.1) La règle du mainteneur : sur le jeu, seulement ce que dit son manuel ; sur le mod, ce que la VR change.
	// Ces quatre-là n'y étaient pas. Leur numéro reste pris (les réglages gardent un bit par note).
	static bool retired(int tip) { return tip == kTipWall || tip == kTipDoor || tip == kTipForest || tip == kTipCompass || tip == kTipWindows; }
	void reset();                                        // « Revoir les astuces »

private:
	uint32_t seen = 0;
	int current = -1;
	bool visible = false, justShown = false, changed = false, gestureDone = false;
	double shownFor = 0.0, last = -1.0;       // depuis combien de temps elle se montre
	double readySince[kTipCount] = {0}, lostSince = 0.0, calmSince = -1.0, nextAt = 0.0, foughtAt = -1e9, behindAt = -1e9;
	bool wasReady[kTipCount] = {false};
};

} // namespace lolvr

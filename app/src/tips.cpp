// lol-vr — les astuces en jeu (voir tips.h)
#include "tips.h"

#include "core_host.h"

#include <stdlib.h>

namespace lolvr {

static const double kFightFor = 8.0;   // un combat : tant qu'un coup a porté il y a moins de 8 s
static const double kQuietAfter = 6.0; // sans danger : aucun coup depuis 6 s
static const double kMinShown = 2.0;   // le geste fait dès qu'elle apparaît : elle reste le temps d'être lue
static const double kBetween = 5.0;    // un répit entre deux notes
static const double kLeverFor = 20.0;  // le levier vient d'être actionné
// (1.12.2) Celles qui ne partent que d'un clic sur elles : placer ses fenêtres.
static bool needsClick(int tip) { return tip == kTipMenuWin || tip == kTipWindows; }
static const int kOrder[kTipCount] = {kTipFallen, kTipBehind, kTipAttack, kTipMenuWin, kTipAtlasUse, kTipCompass, kTipGrips, kTipForest, kTipSpell, kTipPotion, kTipRest,
                                      kTipDoor, kTipSort, kTipWall, kTipLantern, kTipAtlas, kTipFloppy, kTipComfort, kTipInventory, kTipWindows};

void Tips::reset() {
	seen = 0;
	current = -1;
	visible = false;
	changed = true;
}

void Tips::update(const TipInputs &in, const LevelSnapshot &l) {
	const double dt = last >= 0.0 && in.now > last ? in.now - last : 0.0;
	last = in.now;
	justShown = false;
	if (in.foughtNow)
		foughtAt = in.now;
	const bool fight = in.now - foughtAt < kFightFor;

	if (in.hitBehind && !(seen & (1u << kTipBehind)))
		behindAt = in.now;
	if (in.leverUsed)
		leverAt = in.now;

	// Blessé : quelqu'un aux deux tiers de sa vie ou moins ; aucun monstre à deux cases (1.10.2 : à la moitié, et quatre
	// cases, elle venait bien trop tard : un monstre traîne toujours dans la forêt).
	bool tired = false;
	for (int i = 0; i < in.characters && i < 4; i++)
		tired = tired || (l.charHpMax[i] > 0 && l.charHp[i] * 3 <= l.charHpMax[i] * 2);
	bool monsterNear = false;
	for (const LevelSprite &s : l.sprites)
		monsterNear = monsterNear || (s.kind == 0 && abs((s.x >> 8) - (l.block & 31)) <= 2 && abs((s.y >> 8) - (l.block >> 5)) <= 2);
	const int c = in.selected >= 0 && in.selected < 4 ? in.selected : 0;
	bool rowFull = in.invRow >= 0 && in.invRow < 6;
	for (int i = 0; rowFull && i < 8; i++)
		rowFull = l.invUsed[in.invRow * 8 + i] != 0;

	int used = 0;
	for (uint8_t u : l.invUsed)
		used += u;

	// (1.9.2) Une note du combat, une fois là, reste après le combat, jusqu'au geste : elle partait huit
	// secondes après le dernier coup, avant d'être lue.
	auto stays = [&](int i) { return fight || current == i; };
	bool ready[kTipCount];
	ready[kTipAttack] = stays(kTipAttack) && in.characters > 0 && in.attackButton;
	ready[kTipGrips] = in.characters > 1 && in.charButton; // (1.11 : dès que Timothy arrive, la scène finie)
	ready[kTipSpell] = in.magicButton && l.spellCount > 0 && (current == kTipSpell || (fight && l.charMp[c] > 0));
	ready[kTipPotion] = in.useButton && l.itemInHand && l.handUsable;
	ready[kTipRest] = in.zzzShown && tired && !monsterNear && in.now - foughtAt > kQuietAfter && !in.sleeping;
	ready[kTipFloppy] = !fight && in.floppyShown;
	ready[kTipInventory] = !fight && rowFull;
	ready[kTipAtlas] = !fight && in.atlasIconShown && l.map.available && !in.mapOpen;
	ready[kTipWindows] = !fight && in.windowsShown;
	ready[kTipSort] = !fight && in.sortShown && used >= 3;
	ready[kTipLantern] = !fight && in.lanternIconShown && (l.partyHas & 4);
	ready[kTipCompass] = !fight && in.atlasIconShown && (l.partyHas & 1);
	ready[kTipWall] = !fight && in.now - leverAt < (current == kTipWall ? 1e9 : kLeverFor);
	ready[kTipComfort] = !fight;
	// (1.11)
	ready[kTipMenuWin] = in.menuOpen;
	ready[kTipAtlasUse] = in.mapOpen && !fight;
	ready[kTipDoor] = in.doorAhead && !fight;
	ready[kTipForest] = in.inForest && !fight && in.attackButton;
	bool fallen = false, standing = false;
	for (int i = 0; i < in.characters && i < 4; i++)
		if (l.charHpMax[i] > 0)
			(l.charHp[i] <= 0 ? fallen : standing) = true;
	ready[kTipFallen] = fallen && standing;
	ready[kTipBehind] = current == kTipBehind || in.now - behindAt < 12.0;
	// Les notes sans urgence (la disquette, le confort, le sac, les fenêtres) laissent leur place à celles qui
	// parlent de ce que l'on a devant soi ; elles reviennent ensuite.
	bool here = false;
	static const int kHere[] = {kTipCompass, kTipGrips, kTipForest, kTipDoor, kTipAtlas, kTipAtlasUse, kTipLantern, kTipRest};
	for (int i : kHere)
		here = here || (ready[i] && !(seen & (1u << i)));
	if (here)
		ready[kTipFloppy] = ready[kTipComfort] = ready[kTipInventory] = ready[kTipWindows] = false;
	for (int i = 0; i < kTipCount; i++) {
		if (ready[i] && !wasReady[i])
			readySince[i] = in.now;
		wasReady[i] = ready[i];
	}
	if (!in.calm)
		calmSince = -1.0;
	else if (calmSince < 0.0)
		calmSince = in.now;
	const bool still = in.calm && in.now - calmSince >= 0.8; // (une scène qui commence ou finit : pas de clignotement)
	// (1.11 : deux notes parlent du menu et de la carte ouverts, où les autres se taisent)
	auto calmFor = [&](int i) { return i == kTipMenuWin ? in.menuOpen : i == kTipAtlasUse ? still || in.mapCalm : still; };

	// La note en cours : finie (le geste fait, ou fermée), ou son moment passé (elle reviendra).
	if (current >= 0) {
		if (visible)
			shownFor += dt;
		// (celle qui fige le jeu : un appui après une seconde, pas celui qui était déjà parti dans la mêlée)
		gestureDone = gestureDone || (shownFor > (current == kTipAttack ? 1.0 : 0.0) && (in.gestures & (1u << current)));
		// (les deux autres qui figent le jeu : le bouton d'attaque les ferme aussi, une fois lues)
		if ((current == kTipFallen || current == kTipBehind) && shownFor > 2.0 && (in.gestures & (1u << kTipAttack)))
			gestureDone = true;
		if ((in.closed && visible) || (gestureDone && (freezing(current) || shownFor >= kMinShown))) {
			seen |= 1u << current;
			if (needsClick(current))
				seen |= (1u << kTipMenuWin) | (1u << kTipWindows); // (elles disent la même chose)
			changed = true;
			current = -1;
			nextAt = in.now + kBetween;
		} else {
			// (1.12.2) Son moment passé (la porte dépassée, l'objet rangé, une scène, un menu) : lue, elle ne revient
			// pas ; à peine entrevue, elle reviendra.
			const bool read = !needsClick(current) && shownFor >= kMinShown;
			if (gestureDone || (ready[current] && (calmFor(current) || !read))) {
				lostSince = in.now;
			} else if (in.now - lostSince > 1.0) {
				if (read) {
					seen |= 1u << current;
					changed = true;
				}
				current = -1;
				nextAt = in.now + 1.0;
			}
		}
	}
	// (1.11) Une note qui fige le jeu passe devant celle en cours ; de même celles du menu et de la carte, qui
	// s'ouvrent pendant qu'une autre attend.
	static const int kFirst[] = {kTipFallen, kTipBehind, kTipMenuWin, kTipAtlasUse};
	for (int i : kFirst)
		if (current >= 0 && i != current && !gestureDone && !freezing(current) && ready[i] && !(seen & (1u << i)) && calmFor(i) &&
		    (freezing(i) || !calmFor(current) || i == kTipAtlasUse)) {
			current = -1;
			nextAt = in.now < nextAt ? in.now : nextAt;
		}
	// La suivante
	if (current < 0)
		for (int k = 0; k < kTipCount && current < 0; k++) {
			const int i = kOrder[k];
			const double hold = i == kTipFloppy || i == kTipWindows || i == kTipComfort ? 4.0 : i == kTipAtlas || i == kTipLantern || i == kTipCompass || i == kTipForest ? 1.5 : i == kTipGrips ? 1.0 : i == kTipMenuWin ? 0.6 : 0.3; // (le temps d'arriver)
			// (1.11 : les trois qui figent le jeu n'attendent que deux secondes après une autre)
			if (!calmFor(i) || in.now < nextAt - (freezing(i) ? 3.0 : 0.0))
				continue;
			if (!ready[i] || (seen & (1u << i)) || in.now - readySince[i] < hold)
				continue;
			current = i;
			gestureDone = false;
			shownFor = 0.0;
			lostSince = in.now;
			justShown = true;
		}
	// (le geste fait tout de suite : elle reste ses deux secondes, même si son moment est passé — la potion bue)
	visible = current >= 0 && calmFor(current) && (ready[current] || gestureDone);
}

} // namespace lolvr

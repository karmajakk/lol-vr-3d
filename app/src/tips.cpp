// lol-vr — les astuces en jeu (voir tips.h)
#include "tips.h"

#include "core_host.h"

#include <stdlib.h>

namespace lolvr {

static const double kFightFor = 8.0;   // un combat : tant qu'un coup a porté il y a moins de 8 s
static const double kQuietAfter = 15.0; // sans danger : aucun coup depuis 15 s
static const double kMinShown = 2.0;   // le geste fait dès qu'elle apparaît : elle reste le temps d'être lue
static const double kBetween = 5.0;    // un répit entre deux notes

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

	// Fatigué : quelqu'un sous la moitié de sa vie ou de sa magie ; aucun monstre à quatre cases.
	bool tired = false;
	for (int i = 0; i < in.characters && i < 4; i++)
		tired = tired || (l.charHpMax[i] > 0 && l.charHp[i] * 2 < l.charHpMax[i]) || (l.charMpMax[i] > 0 && l.charMp[i] * 2 < l.charMpMax[i]);
	bool monsterNear = false;
	for (const LevelSprite &s : l.sprites)
		monsterNear = monsterNear || (s.kind == 0 && abs((s.x >> 8) - (l.block & 31)) <= 4 && abs((s.y >> 8) - (l.block >> 5)) <= 4);
	const int c = in.selected >= 0 && in.selected < 4 ? in.selected : 0;
	bool rowFull = in.invRow >= 0 && in.invRow < 6;
	for (int i = 0; rowFull && i < 8; i++)
		rowFull = l.invUsed[in.invRow * 8 + i] != 0;

	bool ready[kTipCount];
	ready[kTipAttack] = fight && in.characters > 0 && in.attackButton;
	ready[kTipGrips] = fight && in.characters > 1 && in.charButton;
	ready[kTipSpell] = fight && in.magicButton && l.spellCount > 0 && l.charMp[c] > 0;
	ready[kTipPotion] = in.useButton && l.itemInHand && l.handUsable;
	ready[kTipRest] = in.zzzShown && tired && !monsterNear && in.now - foughtAt > kQuietAfter && !in.sleeping;
	ready[kTipFloppy] = !fight && in.floppyShown;
	ready[kTipInventory] = !fight && rowFull;
	ready[kTipAtlas] = !fight && in.atlasIconShown && l.map.available && !in.mapOpen;
	ready[kTipWindows] = !fight && in.windowsShown;
	for (int i = 0; i < kTipCount; i++) {
		if (ready[i] && !wasReady[i])
			readySince[i] = in.now;
		wasReady[i] = ready[i];
	}
	if (!in.calm)
		calmSince = -1.0;
	else if (calmSince < 0.0)
		calmSince = in.now;
	const bool calm = in.calm && in.now - calmSince >= 0.8; // (une scène qui commence ou finit : pas de clignotement)

	// La note en cours : finie (le geste fait, ou fermée), ou son moment passé (elle reviendra).
	if (current >= 0) {
		if (visible)
			shownFor += dt;
		gestureDone = gestureDone || (shownFor > 0.0 && (in.gestures & (1u << current)));
		if ((in.closed && visible) || (gestureDone && shownFor >= kMinShown)) {
			seen |= 1u << current;
			changed = true;
			current = -1;
			nextAt = in.now + kBetween;
		} else if (ready[current] || gestureDone) {
			lostSince = in.now;
		} else if (in.now - lostSince > 1.0) {
			current = -1;
			nextAt = in.now + 1.0;
		}
	}
	// La suivante
	if (current < 0 && calm && in.now >= nextAt)
		for (int i = 0; i < kTipCount && current < 0; i++) {
			const double hold = i == kTipFloppy || i == kTipWindows ? 4.0 : 0.3; // (le temps d'arriver)
			if (!ready[i] || (seen & (1u << i)) || in.now - readySince[i] < hold)
				continue;
			current = i;
			gestureDone = false;
			shownFor = 0.0;
			lostSince = in.now;
			justShown = true;
		}
	// (le geste fait tout de suite : elle reste ses deux secondes, même si son moment est passé — la potion bue)
	visible = current >= 0 && calm && (ready[current] || gestureDone);
}

} // namespace lolvr

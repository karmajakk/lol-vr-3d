#!/usr/bin/env bash
# Plays the regression cases (scripts/dev/cas/*.cas): one fixed bug each, on the real game, from a real save.
# Usage: cas.sh [NUMBER...]      e.g. cas.sh 50 23 (none: all of them)
#   LOLVR_GAME   the game folder ; LOLVR_SAVES  the folder holding the private saves the cases name (never in the repo:
#   they hold a picture of the game) ; LOLVR_CAS_J  how many at once (default 4) ; LOLVR_CAS_OUT  where the logs go
# A case that fails is played again: twice failed = ÉCHEC, once = instable (to look at, not a proof). A missing save is an
# ÉCHEC too: what was not played is not passed. A case proves the logic only, never comfort, sound or legibility.
# A case is a small shell file: BILLET, TITRE, SAUVE (a file name in LOLVR_SAVES), ACTIONS (see e2e_test.cpp), and if needed
# LANGUE (0 English, 1 French, 2 German) and INI (lines added to scummvm.ini).
source "$(dirname "$0")/common.sh"
: "${LOLVR_SAVES:?set LOLVR_SAVES to the folder of the private saves}"
need_sysdir
GAME="$(game_dir)"
OUT="${LOLVR_CAS_OUT:-$DEV/cas}"
mkdir -p "$OUT"
LOAD="wait 8; key esc; wait 3; key esc; wait 3; click 0.5 0.875; wait 2; click 0.5 0.38; wait 5"

play() { # play CASE-FILE TRY : its own system and saves folders, so that several run at once
	local BILLET="" TITRE="" SAUVE="" ACTIONS="" LANGUE=1 INI="" save w log
	source "$1"
	log="$OUT/$(basename "$1" .cas).$2.log"
	save="$(find "$LOLVR_SAVES" -name "$SAUVE" -type f | head -1)"
	[ -n "$save" ] || { echo "ÉCHEC save not found: $SAUVE" > "$log"; return 1; }
	w="$(mktemp -d)"
	mkdir -p "$w/saves" "$w/sys/scummvm/extra"
	chmod 755 "$w"
	cp "$save" "$w/saves/lol.000"
	cp "$SCUMMVM/dists/engine-data/kyra.dat" "$w/sys/scummvm/extra/"
	printf '[scummvm]\nsavepath=%s\nextrapath=%s\nlibretro_playlist_path=%s\n%s\n' "$w/saves" "$w/sys/scummvm/extra" "$w/sys" "$INI" > "$w/sys/scummvm.ini"
	local rc=0
	LOLVR_LANG="$LANGUE" timeout 180 "$BIN/e2e_test" "$w/sys" "$w/saves" "$GAME" "$OUT" "$LOAD; $ACTIONS" > "$log" 2>&1 || rc=1
	# (a game that did not start, or a scenario cut short, is no success)
	grep -aq "failed to instantiate engine" "$log" && rc=1
	grep -aq "^fin du scénario" "$log" || rc=1
	rm -rf "$w"
	return $rc
}
one() {
	local BILLET="" TITRE="" SAUVE="" ACTIONS="" LANGUE="" INI="" r
	source "$1"
	if play "$1" 1; then r="ok"; elif play "$1" 2; then r="instable"; else r="ÉCHEC"; fi
	printf '%-9s billet %-4s %s\n' "$r" "$BILLET" "$TITRE" | tee "$OUT/$(basename "$1" .cas).res"
}
CASES=()
for c in "$ROOT"/scripts/dev/cas/*.cas; do
	n="$(basename "$c" .cas)"
	[ $# -eq 0 ] || [[ " $* " == *" ${n%%-*} "* ]] || continue
	CASES+=("$c")
done
[ ${#CASES[@]} -gt 0 ] || { echo "no such case: $*"; exit 1; }
rm -f "$OUT"/*.res
echo "version $(cat "$ROOT/VERSION"), commit $(git -C "$ROOT" rev-parse --short HEAD)$(git -C "$ROOT" diff --quiet HEAD 2>/dev/null || echo " + changements")"
for c in "${CASES[@]}"; do
	while [ "$(jobs -rp | wc -l)" -ge "${LOLVR_CAS_J:-4}" ]; do wait -n || true; done
	one "$c" &
done
wait
good="$(cat "$OUT"/*.res | grep -c '^ok' || true)"
echo "$good / ${#CASES[@]} ok (logs: $OUT)"
[ "$good" = "${#CASES[@]}" ]

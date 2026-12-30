#!/usr/bin/env bash
# In which direction does the game show a place's picture (inn, marina…) from its own block?
# Usage: E2E_SAVE=<a saved game> places.sh LEVEL BLOCK      prints the direction (0 north, 1 east, 2 south, 3 west), or nothing
# Fills the table placeFacing in app/src/dungeon_view.cpp. About a minute.
source "$(dirname "$0")/common.sh"
[ $# = 2 ] || { sed -n 2,5p "$0"; exit 2; }
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
T="key turnr; etat 1"
"$ROOT/scripts/dev/e2e_save.sh" "$OUT" "goto $1 $2 0; $T; $T; $T; $T" 2>&1 | grep -a "mode" |
	sed -E 's/.*(niveau [0-9]+).*(case [0-9]+ dir [0-9]).* (lieu [0-9-]+).*/\1 \2 \3/' | { grep -v "lieu -1" || true; } | sort | uniq -c

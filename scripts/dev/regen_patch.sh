#!/usr/bin/env bash
# Regenerates patches/0004 from the engine changes in $SCUMMVM (the patched tree), against the
# upstream files with 0001, 0002 and 0003 applied. Those three are kept as they are (0003: the fixes
# meant for ScummVM itself, edited by hand).
# Prints the files covered; check them with "git diff --stat patches/".
source "$(dirname "$0")/common.sh"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
cd "$SCUMMVM"
FILES=$(git status --short --untracked-files=no | awk '{print $2}' | grep '^engines/kyra\|^backends/platform/libretro/src\|^audio/mixer.cpp' || true)
for f in $FILES; do
	mkdir -p "$T/$(dirname "$f")"
	git show "HEAD:$f" > "$T/$f"
done
cd "$T"
git init -q
BASE=("$ROOT/patches/0001-"*.patch "$ROOT/patches/0002-"*.patch "$ROOT/patches/0003-"*.patch)
git apply "${BASE[@]}" 2>/dev/null || {
	# 0001/0002 touch files that are not all in FILES: apply them one file at a time
	for p in "${BASE[@]}"; do
		for f in $(grep '^diff --git' "$p" | awk '{print substr($3,3)}'); do
			[ -f "$f" ] || { mkdir -p "$(dirname "$f")"; git -C "$SCUMMVM" show "HEAD:$f" > "$f"; }
		done
	done
	git apply "${BASE[@]}"
}
git add -A
git -c user.email=dev@local -c user.name=dev commit -qm base
for f in $FILES; do cp "$SCUMMVM/$f" "$T/$f"; done
OUT="$(ls "$ROOT/patches/0004-"*.patch)"
git diff > "$OUT"
git diff --stat | tail -1

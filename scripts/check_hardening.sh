#!/usr/bin/env bash
# lol-vr-3d — checks the hardening of the native libraries inside an APK (1.5.5).
# Usage: scripts/check_hardening.sh <file.apk>
# For each lib/arm64-v8a/*.so it prints: RELRO (read-only relocations), BIND_NOW (all of them, at
# load), the stack (must not be executable) and TEXTREL (code patched at load: must be absent).
# A library without RELRO, with an executable stack or with TEXTREL stops the build; BIND_NOW is only
# reported (the OpenXR loader comes built by Khronos).
set -euo pipefail
APK="$1"
command -v readelf > /dev/null || { echo "readelf introuvable (paquet binutils)"; exit 1; }
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
unzip -q -o "$APK" 'lib/arm64-v8a/*.so' -d "$T"
FAIL=0
printf '%-24s %-6s %-9s %-10s %s\n' bibliothèque RELRO BIND_NOW pile TEXTREL
for so in "$T"/lib/arm64-v8a/*.so; do
	PH="$(readelf -lW "$so")"
	DY="$(readelf -dW "$so")"
	relro=non; grep -q GNU_RELRO <<< "$PH" && relro=oui
	now=non; grep -Eq 'BIND_NOW|FLAGS_1.*NOW' <<< "$DY" && now=oui
	stack="$(awk '/GNU_STACK/ {print $(NF-1)}' <<< "$PH")"
	case "$stack" in *E*) stack="EXÉCUTABLE";; "") stack="?";; *) stack="ok ($stack)";; esac
	textrel=non; grep -q TEXTREL <<< "$DY" && textrel=OUI
	printf '%-24s %-6s %-9s %-10s %s\n' "$(basename "$so")" "$relro" "$now" "$stack" "$textrel"
	[ "$relro" = oui ] && [ "$stack" != "EXÉCUTABLE" ] && [ "$stack" != "?" ] && [ "$textrel" = non ] || FAIL=1
done
[ "$FAIL" = 0 ] || { echo "ERREUR : une bibliothèque n'a pas le durcissement attendu (voir ci-dessus)."; exit 1; }
echo "Durcissement : ok"

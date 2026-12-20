#!/usr/bin/env bash
# lol-vr-3d — signe une APK avec la clé de l'application (1.5.4).
# Usage : LOLVR_KEYSTORE_B64=… LOLVR_KEYSTORE_PASS=… scripts/sign_apk.sh <non-signée.apk> <sortie.apk>
# LOLVR_KEYSTORE_B64 : le fichier .keystore en base64 ; LOLVR_KEYSTORE_PASS : son mot de passe (celui
# de la clé « lolvr » aussi). Sur GitHub, ce sont deux secrets du dépôt, donnés seulement à l'étape de
# publication. Le mot de passe passe par l'environnement, jamais par la ligne de commande.
set -euo pipefail
IN="$1"; OUT="$2"
[ -n "${LOLVR_KEYSTORE_B64:-}" ] && [ -n "${LOLVR_KEYSTORE_PASS:-}" ] || {
	echo "La clé de l'application manque (secrets LOLVR_KEYSTORE_B64 et LOLVR_KEYSTORE_PASS) : pas de publication sans elle."
	exit 1
}
SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
BUILD_TOOLS="$SDK/build-tools/$(ls "$SDK/build-tools" | sort -V | tail -1)"
KS="$(mktemp)"
trap 'rm -f "$KS"' EXIT
printf '%s' "$LOLVR_KEYSTORE_B64" | base64 -d > "$KS"
"$BUILD_TOOLS/apksigner" sign --ks "$KS" --ks-pass env:LOLVR_KEYSTORE_PASS --key-pass env:LOLVR_KEYSTORE_PASS \
	--ks-key-alias lolvr --out "$OUT" "$IN"
"$BUILD_TOOLS/apksigner" verify --print-certs "$OUT" | grep -i "SHA-256 digest" | head -1
rm -f "$OUT.idsig"

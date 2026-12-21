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
# (1.8.1) The same pinned build tools as scripts/build.sh; else the most recent stable ones (never a beta).
WANTED="$(grep -oE '^BUILD_TOOLS_VERSION="[^"]+"' "$(dirname "$0")/build.sh" | cut -d'"' -f2)"
BUILD_TOOLS="$SDK/build-tools/$WANTED"
if [ -z "$WANTED" ] || [ ! -x "$BUILD_TOOLS/apksigner" ]; then
	BUILD_TOOLS="$SDK/build-tools/$(ls "$SDK/build-tools" | grep -E '^[0-9]+\.[0-9]+\.[0-9]+$' | sort -V | tail -1)"
	echo "AVERTISSEMENT : build-tools ${WANTED:-?} absents, on signe avec $BUILD_TOOLS"
fi
KS="$(mktemp)"
trap 'rm -f "$KS"' EXIT
printf '%s' "$LOLVR_KEYSTORE_B64" | base64 -d > "$KS"
"$BUILD_TOOLS/apksigner" sign --ks "$KS" --ks-pass env:LOLVR_KEYSTORE_PASS --key-pass env:LOLVR_KEYSTORE_PASS \
	--ks-key-alias lolvr --out "$OUT" "$IN"
# (1.5.5) The certificate must be the application's: a wrong key in the secrets would publish an APK
# that cannot update the one installed (Android refuses another signer). Change this line only with a
# new key, and say so in the release notes.
EXPECTED="e216b7429594563155ec0d911715ca44e8b05b94c2c586cdf32fd08387d4e21a"
GOT="$("$BUILD_TOOLS/apksigner" verify --print-certs "$OUT" | grep -i "certificate SHA-256 digest" | head -1 | awk '{print $NF}' | tr 'A-F' 'a-f')"
echo "Certificat SHA-256 : $GOT"
[ "$GOT" = "$EXPECTED" ] || { echo "ERREUR : ce n'est pas le certificat de l'application (attendu $EXPECTED)."; rm -f "$OUT"; exit 1; }
rm -f "$OUT.idsig"

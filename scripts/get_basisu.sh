#!/usr/bin/env bash
# (1.27) Les sources de Basis Universal (décodage seulement), au commit attendu, copiées à plat dans un dossier :
#   get_basisu.sh <clone> <dossier de sortie>
# Une seule version, écrite dans scripts/build.sh, pour l'application et pour les essais sur PC.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
TAG="$(grep -m1 '^BASISU_TAG=' "$HERE/build.sh" | cut -d'"' -f2)"
COMMIT="$(grep -m1 '^BASISU_COMMIT=' "$HERE/build.sh" | cut -d'"' -f2)"
SRC="$1"; OUT="$2"
if [ "$(cat "$OUT/.lolvr-stamp" 2>/dev/null || true)" = "$COMMIT" ]; then
	exit 0
fi
[ -d "$SRC/.git" ] && [ "$(git -C "$SRC" rev-parse HEAD)" = "$COMMIT" ] || { rm -rf "$SRC"; git clone -q --depth 1 --branch "$TAG" https://github.com/BinomialLLC/basis_universal.git "$SRC"; }
[ "$(git -C "$SRC" rev-parse HEAD)" = "$COMMIT" ] || { echo "Basis Universal $TAG n'est pas le commit attendu $COMMIT"; exit 1; }
rm -rf "$OUT"
mkdir -p "$OUT"
cp "$SRC"/transcoder/*.h "$SRC"/transcoder/*.inc "$SRC"/transcoder/*.cpp "$OUT/"
cp "$SRC"/zstd/zstd.h "$SRC"/zstd/zstddeclib.c "$OUT/"
sed -i 's|"\.\./zstd/zstd\.h"|"zstd.h"|' "$OUT"/*.cpp "$OUT"/*.h
echo "$COMMIT" > "$OUT/.lolvr-stamp"

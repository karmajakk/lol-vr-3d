#!/usr/bin/env bash
# The trial application: an APK built by the CI for a branch, under another package name and another label, so that it
# installs next to the real mod without touching it or its saves. Signed with the repository's debug key: never published.
# usage: trial_apk.sh <APK from the CI artifact> <output.apk> [label]
# Needs aapt2, apksigner, zipalign (Ubuntu: apt install aapt apksigner zipalign) and an android.jar (ANDROID_JAR, or
# downloaded once into $LOLVR_DEV, pinned by its SHA-256).
source "$(dirname "$0")/common.sh"
BASE="$(realpath "$1")"; OUT="$(realpath -m "$2")"; LABEL="${3:-ESSAI Lands of Lore}"
PKG="com.karmajakk.lolvr3d.essai"
JAR="${ANDROID_JAR:-$DEV/android-all-12.jar}"
JAR_SHA256="687ec0ce42646cb4172c3e1958bfd91783933a66ef049d472b90ab1fdf07541c"
if [ ! -f "$JAR" ]; then
	curl -fsSL --retry 3 https://repo1.maven.org/maven2/org/robolectric/android-all/12-robolectric-7732740/android-all-12-robolectric-7732740.jar -o "$JAR.part"
	[ "$(sha256sum "$JAR.part" | cut -d' ' -f1)" = "$JAR_SHA256" ] || { echo "android.jar: unexpected SHA-256"; exit 1; }
	mv "$JAR.part" "$JAR"
fi
W="$(mktemp -d)"
trap 'rm -rf "$W"' EXIT
mkdir "$W/x"
(cd "$W/x" && unzip -q "$BASE" 'lib/*' 'assets/*')
sed -e "s/package=\"com.karmajakk.lolvr3d\"/package=\"$PKG\"/" -e "s/android:label=\"[^\"]*\"/android:label=\"$LABEL\"/" "$ROOT/android/AndroidManifest.xml" > "$W/AndroidManifest.xml"
grep -q "package=\"$PKG\"" "$W/AndroidManifest.xml" || { echo "the package name was not changed"; exit 1; }
aapt2 compile --dir "$ROOT/android/res" -o "$W/res.zip"
aapt2 link -o "$W/a.apk" --manifest "$W/AndroidManifest.xml" -I "$JAR" --version-code "$(date +%y%m%d%H)" --version-name "essai-$(git -C "$ROOT" rev-parse --short HEAD)" "$W/res.zip"
(cd "$W/x" && zip -q -r "$W/a.apk" lib assets)
zipalign -f -p 4 "$W/a.apk" "$W/b.apk"
apksigner sign --ks "$ROOT/keystore/debug.keystore" --ks-pass pass:android --key-pass pass:android --ks-key-alias lolvr --out "$OUT" "$W/b.apk"
rm -f "$OUT.idsig"
apksigner verify "$OUT"
aapt2 dump badging "$OUT" | grep -E "^package|^application:|uses-permission"
sha256sum "$OUT"

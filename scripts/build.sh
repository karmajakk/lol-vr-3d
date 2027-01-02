#!/usr/bin/env bash
# lol-vr-3d — construit l'APK pour Meta Quest.
#
# Prérequis : Android SDK (ANDROID_HOME) et NDK (ANDROID_NDK_HOME), git, curl, unzip, zip.
# Sur GitHub Actions, tout est déjà installé. Résultat : build/lol-vr-3d.apk
#
# Signature (1.5.4) : build/lol-vr-3d.apk est signée avec la clé de débogage du dépôt
# (keystore/debug.keystore, publique) : pour les essais, elle ne s'installe pas par-dessus la
# version officielle. build/non-signee.apk est la même, sans signature : la publication la signe
# avec la clé de l'application (scripts/sign_apk.sh, secrets du dépôt sur GitHub).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/build"
# (1.5.4) Les versions, et ce qu'on attend d'elles : un téléchargement différent arrête la compilation.
SCUMMVM_TAG="v2026.4.0"
SCUMMVM_COMMIT="7d2709da5136866589f7602f5f5a7b17de03420e"
OPENAL_TAG="1.25.2"
OPENAL_COMMIT="b2c48f7718ef3fcf67921a8b6534c4914e328970"
BASISU_TAG="1.16.4"           # (1.27) images KTX2 des manettes
BASISU_COMMIT="900e40fb5d2502927360fe2f31762bdbb624455f"
OPENXR_VERSION="1.1.65"
OPENXR_SHA256="a298c326085b09181c85235fb04d37510939bd30938ed4322c093c09780e8643"
NDK_VERSION="30.0.16248370"
BUILD_TOOLS_VERSION="37.0.0"   # (1.5.5) build-tools: aapt2, zipalign, apksigner
PLATFORM_VERSION="android-36"  # (1.5.5) android.jar for aapt2 (stable, not a beta)
VERSION_NAME="${LOLVR_VERSION_NAME:-0.1-dev}"
VERSION_CODE="${LOLVR_VERSION_CODE:-1}"
# LOLVR_ESSAI=1 : l'application d'essai, à côté du mod (autre nom de paquet), avec les outils de signalement des bugs.
# Jamais publiée : sans cette variable, rien de tout cela n'est compilé.
ESSAI="${LOLVR_ESSAI:-0}"
[ "$ESSAI" = 0 ] || [ "$ESSAI" = 1 ] || { echo "LOLVR_ESSAI : 0 ou 1"; exit 1; }
COMMIT="$(git -C "$ROOT" rev-parse --short=10 HEAD 2>/dev/null || echo inconnu)"
[ "$COMMIT" = inconnu ] || git -C "$ROOT" diff --quiet HEAD -- || COMMIT="$COMMIT+modifs"
JOBS="$(nproc)"

SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
# Le NDK : la version épinglée si elle est installée ; sinon le plus récent, avec un avertissement.
NDK=""
[ -n "$SDK" ] && [ -x "$SDK/ndk/$NDK_VERSION/ndk-build" ] && NDK="$SDK/ndk/$NDK_VERSION"
if [ -z "$NDK" ]; then
	NDK="${ANDROID_NDK_LATEST_HOME:-${ANDROID_NDK_HOME:-}}"
	echo "AVERTISSEMENT : NDK $NDK_VERSION absent, on prend $NDK (mettre NDK_VERSION à jour dans scripts/build.sh)"
fi
[ -n "$NDK" ] && [ -x "$NDK/ndk-build" ] || { echo "NDK introuvable (ANDROID_NDK_HOME)"; exit 1; }
[ -n "$SDK" ] && [ -d "$SDK/build-tools" ] || { echo "SDK introuvable (ANDROID_HOME)"; exit 1; }
# (1.5.5) Build tools and platform pinned like the NDK: the pinned one if installed; else the most recent
# STABLE one (never a beta: GitHub's image of December 2026 had android-38.0-beta1 as its latest), with
# a warning. Only aapt2 uses the platform (to link the manifest against android.jar).
if [ -x "$SDK/build-tools/$BUILD_TOOLS_VERSION/aapt2" ]; then
	BUILD_TOOLS="$SDK/build-tools/$BUILD_TOOLS_VERSION"
else
	BUILD_TOOLS="$SDK/build-tools/$(ls "$SDK/build-tools" | grep -E '^[0-9]+\.[0-9]+\.[0-9]+$' | sort -V | tail -1)"
	echo "AVERTISSEMENT : build-tools $BUILD_TOOLS_VERSION absents, on prend $BUILD_TOOLS (mettre BUILD_TOOLS_VERSION à jour)"
fi
if [ -f "$SDK/platforms/$PLATFORM_VERSION/android.jar" ]; then
	PLATFORM_JAR="$SDK/platforms/$PLATFORM_VERSION/android.jar"
else
	echo "Plateformes installées : $(ls "$SDK/platforms" | tr '\n' ' ')"
	PLATFORM_JAR="$SDK/platforms/$(ls "$SDK/platforms" | grep -E '^android-[0-9]+(\.[0-9]+)?$' | sort -V | tail -1)/android.jar"
	echo "AVERTISSEMENT : plateforme $PLATFORM_VERSION absente, on prend $PLATFORM_JAR (mettre PLATFORM_VERSION à jour)"
fi
[ -x "$BUILD_TOOLS/aapt2" ] && [ -f "$PLATFORM_JAR" ] || { echo "build-tools ou plateforme Android introuvables"; exit 1; }
echo "NDK : $NDK"
echo "Outils : $BUILD_TOOLS"
echo "Plateforme : $PLATFORM_JAR"

mkdir -p "$BUILD"
PREBUILT="$ROOT/android/jni/prebuilt"
rm -rf "$PREBUILT"
mkdir -p "$PREBUILT/include"

step() { echo; echo "=== $* ==="; }

# ---------------------------------------------------------------------------
step "1/6 Sources de ScummVM ($SCUMMVM_TAG)"
SCUMMVM="$BUILD/scummvm"
# (1.5.4) Un dossier déjà là ne sert que s'il a été fait avec la même version et les mêmes correctifs.
SCUMMVM_STAMP="$SCUMMVM_TAG $SCUMMVM_COMMIT $(cat "$ROOT"/patches/*.patch | sha256sum | cut -c1-16)"
if [ -d "$SCUMMVM/.git" ] && [ "$(cat "$SCUMMVM/.lolvr-stamp" 2>/dev/null)" != "$SCUMMVM_STAMP" ]; then
	echo "ScummVM : version ou correctifs changés, on recommence"
	rm -rf "$SCUMMVM"
fi
if [ ! -d "$SCUMMVM/.git" ]; then
	git clone --depth 1 --branch "$SCUMMVM_TAG" https://github.com/scummvm/scummvm.git "$SCUMMVM"
	[ "$(git -C "$SCUMMVM" rev-parse HEAD)" = "$SCUMMVM_COMMIT" ] || { echo "ScummVM $SCUMMVM_TAG n'est pas le commit attendu $SCUMMVM_COMMIT"; exit 1; }
	for p in "$ROOT"/patches/*.patch; do
		echo "Correctif : $(basename "$p")"
		git -C "$SCUMMVM" apply "$p"
	done
	echo "$SCUMMVM_STAMP" > "$SCUMMVM/.lolvr-stamp"
fi
LIBRETRO="$SCUMMVM/backends/platform/libretro"
cp "$ROOT/core/Android.mk" "$ROOT/core/Application.mk" "$LIBRETRO/jni/"
cp "$ROOT/core/lite_engines.list" "$LIBRETRO/lite_engines.list"
cp "$ROOT/core/lolvr_abi.h" "$SCUMMVM/engines/kyra/engine/lolvr_abi.h" # (1.5.5) the structures shared with the app

# ---------------------------------------------------------------------------
step "2/6 Chargeur OpenXR pour Android"
OPENXR="$BUILD/openxr"
# (1.5.4) Une version fixe, vérifiée par son empreinte (avant : la dernière publiée, sans vérification).
if [ -f "$OPENXR/loader.aar" ] && [ "$(cat "$OPENXR/version.txt" 2>/dev/null)" != "$OPENXR_VERSION" ]; then
	rm -rf "$OPENXR"
fi
if [ ! -f "$OPENXR/loader.aar" ]; then
	mkdir -p "$OPENXR"
	MAVEN="https://repo1.maven.org/maven2/org/khronos/openxr/openxr_loader_for_android"
	echo "Version du chargeur OpenXR : $OPENXR_VERSION"
	# (1.5.5) Maven Central refuse parfois un instant (HTTP 429, trop de requêtes) : on réessaie trois
	# fois, 15 s d'écart (curl réessaie de lui-même sur 429 et les erreurs 5xx passagères).
	curl -fsSL --retry 3 --retry-delay 15 "$MAVEN/$OPENXR_VERSION/openxr_loader_for_android-$OPENXR_VERSION.aar" -o "$OPENXR/loader.aar.part"
	GOT="$(sha256sum "$OPENXR/loader.aar.part" | cut -d' ' -f1)"
	[ "$GOT" = "$OPENXR_SHA256" ] || { echo "Chargeur OpenXR : empreinte $GOT, attendue $OPENXR_SHA256"; exit 1; }
	mv "$OPENXR/loader.aar.part" "$OPENXR/loader.aar"
	echo "$OPENXR_VERSION" > "$OPENXR/version.txt"
	(cd "$OPENXR" && unzip -q -o loader.aar -d aar)
fi
LOADER_SO="$(find "$OPENXR/aar" -name libopenxr_loader.so -path '*arm64-v8a*' | head -1)"
[ -n "$LOADER_SO" ] || { echo "libopenxr_loader.so (arm64) introuvable dans l'AAR"; find "$OPENXR/aar" | head -50; exit 1; }
cp "$LOADER_SO" "$PREBUILT/libopenxr_loader.so"
OPENXR_H="$(find "$OPENXR/aar" -name openxr.h | head -1)"
if [ -n "$OPENXR_H" ]; then
	mkdir -p "$PREBUILT/include/openxr"
	cp "$(dirname "$OPENXR_H")"/*.h "$PREBUILT/include/openxr/"
else
	echo "En-têtes absents de l'AAR : récupération depuis OpenXR-SDK"
	[ -d "$OPENXR/sdk" ] || git clone --depth 1 --branch "release-$(cat "$OPENXR/version.txt")" https://github.com/KhronosGroup/OpenXR-SDK.git "$OPENXR/sdk"
	mkdir -p "$PREBUILT/include/openxr"
	cp "$OPENXR/sdk/include/openxr"/*.h "$PREBUILT/include/openxr/"
fi

# ---------------------------------------------------------------------------
step "2b/6 OpenAL Soft $OPENAL_TAG (son 3D, chargé à la demande par l'application)"
OPENAL_SRC="$BUILD/openal-soft"
OPENAL_OUT="$BUILD/openal-build"
if [ -f "$OPENAL_OUT/libopenal.so" ] && [ "$(cat "$OPENAL_OUT/.lolvr-stamp" 2>/dev/null)" != "$OPENAL_COMMIT" ]; then
	rm -rf "$OPENAL_SRC" "$OPENAL_OUT" # (une autre version : on recommence)
fi
if [ ! -f "$OPENAL_OUT/libopenal.so" ]; then
	[ -d "$OPENAL_SRC/.git" ] || git clone --depth 1 --branch "$OPENAL_TAG" https://github.com/kcat/openal-soft.git "$OPENAL_SRC"
	[ "$(git -C "$OPENAL_SRC" rev-parse HEAD)" = "$OPENAL_COMMIT" ] || { echo "OpenAL $OPENAL_TAG n'est pas le commit attendu $OPENAL_COMMIT"; exit 1; }
	cmake -S "$OPENAL_SRC" -B "$OPENAL_OUT" -DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a \
		-DANDROID_PLATFORM=android-29 -DANDROID_STL=c++_static \
		-DALSOFT_UTILS=OFF -DALSOFT_EXAMPLES=OFF -DALSOFT_TESTS=OFF -DALSOFT_INSTALL=OFF \
		-DALSOFT_INSTALL_CONFIG=OFF -DALSOFT_INSTALL_HRTF_DATA=OFF -DALSOFT_INSTALL_AMBDEC_PRESETS=OFF \
		-DALSOFT_BACKEND_OBOE=OFF -DALSOFT_EMBED_HRTF_DATA=ON
	cmake --build "$OPENAL_OUT" -j"$JOBS"
	echo "$OPENAL_COMMIT" > "$OPENAL_OUT/.lolvr-stamp"
fi
[ -f "$OPENAL_OUT/libopenal.so" ] || { echo "libopenal.so introuvable"; exit 1; }
"$(ls "$NDK"/toolchains/llvm/prebuilt/*/bin/llvm-strip | head -1)" --strip-unneeded -o "$PREBUILT/libopenal.so" "$OPENAL_OUT/libopenal.so"

# ---------------------------------------------------------------------------
step "2c/6 Basis Universal $BASISU_TAG (images des manettes du casque)"
"$ROOT/scripts/get_basisu.sh" "$BUILD/basisu" "$PREBUILT/basisu"

# ---------------------------------------------------------------------------
step "3/6 Dépendances du cœur et vérification rapide du code de l'application"
# Un premier passage de ndk-build à vide télécharge les dépendances du cœur (libretro-common),
# dont l'en-tête libretro.h nécessaire à l'application.
(cd "$LIBRETRO/jni" && "$NDK/ndk-build" LITE=1 -n >/dev/null 2>&1 || true)
LIBRETRO_H="$LIBRETRO/deps/libretro-common/include/libretro.h"
[ -f "$LIBRETRO_H" ] || { echo "libretro.h introuvable"; (cd "$LIBRETRO/jni" && "$NDK/ndk-build" LITE=1 -n | tail -40); exit 1; }
cp "$LIBRETRO_H" "$PREBUILT/include/"
# Compilation à blanc (sans édition de liens) : détecte les erreurs en quelques secondes,
# avant la longue compilation de ScummVM.
CLANG="$(ls "$NDK"/toolchains/llvm/prebuilt/*/bin/clang++ | head -1)"
# (1.5.4) La liste vient de android/jni/Android.mk (avant : recopiée ici, et des fichiers y manquaient).
APP_SOURCES="$(grep -oE 'app/src/[A-Za-z0-9_/.-]+\.(cpp|cc|c)' "$ROOT/android/jni/Android.mk" | sed 's|app/src/||' | sort -u)"
[ -n "$APP_SOURCES" ] || { echo "aucune source trouvée dans android/jni/Android.mk"; exit 1; }
# (1.5.5) Every source file of app/src (subfolders too) must be in Android.mk, and every one listed
# must exist: a file forgotten there is not built, and the error only shows at link time, or not at all.
ON_DISK="$(cd "$ROOT/app/src" && find . -type f \( -name '*.cpp' -o -name '*.cc' -o -name '*.c' \) | sed 's|^\./||' | sort -u)"
if [ "$ON_DISK" != "$APP_SOURCES" ]; then
	echo "ERREUR : android/jni/Android.mk ne liste pas exactement les sources de app/src :"
	diff <(echo "$APP_SOURCES") <(echo "$ON_DISK") | grep '^[<>]' | sed 's/^</  dans Android.mk seulement :/; s/^>/  absent d'\''Android.mk :/'
	exit 1
fi
for src in $APP_SOURCES; do
	"$CLANG" --target=aarch64-linux-android29 -std=c++17 -fsyntax-only -Wall -Wextra -Wno-missing-field-initializers \
		-I"$PREBUILT/include" -isystem "$PREBUILT/basisu" -I"$NDK/sources/android/native_app_glue" "$ROOT/app/src/$src"
done
# L'autre variante aussi (mod ou application d'essai), là où le geste « bug » change le code.
for src in $(cd "$ROOT/app/src" && grep -l LOLVR_ESSAI *.cpp); do
	"$CLANG" --target=aarch64-linux-android29 -std=c++17 -fsyntax-only -Wall -Wextra -Wno-missing-field-initializers -DLOLVR_ESSAI=$((1 - ESSAI)) \
		-I"$PREBUILT/include" -isystem "$PREBUILT/basisu" -I"$NDK/sources/android/native_app_glue" "$ROOT/app/src/$src"
done
echo "Code de l'application : OK"

# ---------------------------------------------------------------------------
step "4/6 Compilation du cœur ScummVM (Lands of Lore uniquement)"
(cd "$LIBRETRO/jni" && "$NDK/ndk-build" LITE=1 -j"$JOBS")
CORE_SO="$LIBRETRO/libs/arm64-v8a/libretro.so"
[ -f "$CORE_SO" ] || { echo "libretro.so introuvable"; exit 1; }
cp "$CORE_SO" "$PREBUILT/libretro.so"

# ---------------------------------------------------------------------------
step "5/6 Compilation de l'application"
mkdir -p "$PREBUILT/include"
printf '#define LOLVR_VERSION_NAME "%s"\n#define LOLVR_COMMIT "%s"\n#ifndef LOLVR_ESSAI\n#define LOLVR_ESSAI %s\n#endif\n' "$VERSION_NAME" "$COMMIT" "$ESSAI" > "$PREBUILT/include/lolvr_version.h"
(cd "$ROOT/android" && "$NDK/ndk-build" -j"$JOBS")
ls -la "$ROOT/android/libs/arm64-v8a/"

# ---------------------------------------------------------------------------
step "6/6 Assemblage et signature de l'APK"
APK_DIR="$BUILD/apk"
rm -rf "$APK_DIR" "$BUILD"/*.apk
mkdir -p "$APK_DIR/lib/arm64-v8a" "$APK_DIR/assets/scummvm/theme" "$APK_DIR/assets/scummvm/extra"
cp "$ROOT/android/libs/arm64-v8a/"*.so "$APK_DIR/lib/arm64-v8a/"
cp "$PREBUILT/libopenal.so" "$APK_DIR/lib/arm64-v8a/"
# Données de ScummVM : thèmes de l'interface, données du moteur Kyra, clavier virtuel.
cp "$SCUMMVM"/gui/themes/scummmodern.zip "$SCUMMVM"/gui/themes/scummclassic.zip "$SCUMMVM"/gui/themes/scummremastered.zip \
   "$SCUMMVM"/gui/themes/gui-icons.dat "$SCUMMVM"/gui/themes/translations.dat "$APK_DIR/assets/scummvm/theme/"
cp "$SCUMMVM"/dists/engine-data/kyra.dat "$SCUMMVM"/dists/engine-data/fonts.dat \
   "$SCUMMVM"/backends/vkeybd/packs/vkeybd_default.zip "$APK_DIR/assets/scummvm/extra/"

# (1.16.2) L'icône de l'application (android/res, dessinée par scripts/dev/make_icon.py).
"$BUILD_TOOLS/aapt2" compile --dir "$ROOT/android/res" -o "$BUILD/res.zip"
MANIFEST="$ROOT/android/AndroidManifest.xml"
if [ "$ESSAI" = 1 ]; then
	sed -e 's/package="com.karmajakk.lolvr3d"/package="com.karmajakk.lolvr3d.essai"/' \
	    -e 's/android:label="Lands of Lore VR 3D"/android:label="ESSAI Lands of Lore"/' \
	    -e 's|^    <application$|    <uses-permission android:name="android.permission.RECORD_AUDIO" />\n&|' "$MANIFEST" > "$BUILD/AndroidManifest.xml"
	MANIFEST="$BUILD/AndroidManifest.xml"
	[ "$(grep -c 'lolvr3d.essai"\|ESSAI Lands of Lore\|RECORD_AUDIO' "$MANIFEST")" = 3 ] || { echo "ERREUR : manifeste de l'application d'essai"; exit 1; }
fi
"$BUILD_TOOLS/aapt2" link -o "$BUILD/base.apk" --manifest "$MANIFEST" -I "$PLATFORM_JAR" \
	--version-code "$VERSION_CODE" --version-name "$VERSION_NAME" "$BUILD/res.zip"
# Les licences : celle du projet, des composants tiers, et celles de ScummVM.
mkdir -p "$APK_DIR/assets/licenses/scummvm"
cp "$ROOT/COPYING" "$ROOT/THIRD_PARTY_NOTICES.md" "$ROOT"/LICENSES/*.txt "$APK_DIR/assets/licenses/"
cp "$SCUMMVM/COPYRIGHT" "$SCUMMVM/AUTHORS" "$APK_DIR/assets/licenses/scummvm/"
cp -r "$SCUMMVM/LICENSES" "$APK_DIR/assets/licenses/scummvm/"
(cd "$APK_DIR" && zip -q -r "$BUILD/base.apk" lib assets)
"$BUILD_TOOLS/zipalign" -f -p 4 "$BUILD/base.apk" "$BUILD/aligned.apk"
"$BUILD_TOOLS/apksigner" sign --ks "$ROOT/keystore/debug.keystore" --ks-pass pass:android --key-pass pass:android \
	--ks-key-alias lolvr --out "$BUILD/lol-vr-3d.apk" "$BUILD/aligned.apk"
cp "$BUILD/aligned.apk" "$BUILD/non-signee.apk"
"$BUILD_TOOLS/apksigner" verify "$BUILD/lol-vr-3d.apk"
"$BUILD_TOOLS/aapt2" dump badging "$BUILD/lol-vr-3d.apk" > "$BUILD/badging.txt"
grep "^application:" "$BUILD/badging.txt"
# Le mod publié ne demande ni Internet ni micro ; l'application d'essai ne se fait jamais passer pour lui.
if [ "$ESSAI" = 0 ]; then
	grep -q "^package: name='com.karmajakk.lolvr3d' " "$BUILD/badging.txt" || { echo "ERREUR : nom de paquet inattendu"; exit 1; }
	! grep -E "^uses-permission.*(INTERNET|RECORD_AUDIO|CAMERA)" "$BUILD/badging.txt" || { echo "ERREUR : permission interdite dans le mod publié"; exit 1; }
	! grep -q "android.permission.RECORD_AUDIO" "$ROOT/android/libs/arm64-v8a/liblolvr.so" || { echo "ERREUR : le code du micro est dans le mod publié"; exit 1; }
else
	grep -q "^package: name='com.karmajakk.lolvr3d.essai' " "$BUILD/badging.txt" || { echo "ERREUR : nom de paquet inattendu"; exit 1; }
	! grep -E "^uses-permission.*(INTERNET|CAMERA)" "$BUILD/badging.txt" || { echo "ERREUR : permission interdite dans l'application d'essai"; exit 1; }
fi
grep -q "^application:.*icon='res/" "$BUILD/badging.txt" || { echo "ERREUR : l'APK n'a pas d'icône"; exit 1; }
rm -f "$BUILD/base.apk" "$BUILD/aligned.apk" "$BUILD/lol-vr-3d.apk.idsig"
ls -la "$BUILD/lol-vr-3d.apk"
# (1.1) Les bibliothèques non réduites, pour retrouver les fonctions d'un plantage (rapports/plantage.txt).
SYMS="$BUILD/symboles"
rm -rf "$SYMS" "$BUILD/symboles.zip"
mkdir -p "$SYMS"
cp "$ROOT/android/obj/local/arm64-v8a/liblolvr.so" "$SYMS/" 2>/dev/null || true
cp "$LIBRETRO/obj/local/arm64-v8a/libretro.so" "$SYMS/" 2>/dev/null || true
(cd "$BUILD" && zip -q -r symboles.zip symboles) && ls -la "$BUILD/symboles.zip" || true
# (1.5) Un plantage à décoder : scripts/dev/pile.txt (« libretro.so 0x538238 » par ligne) ; les fonctions
# et les lignes s'écrivent dans le journal de la compilation.
if [ -f "$ROOT/scripts/dev/pile.txt" ]; then
	A2L="$(ls "$NDK"/toolchains/llvm/prebuilt/*/bin/llvm-addr2line | head -1)"
	echo "=== Pile décodée ==="
	while read -r lib off; do
		[ -n "$lib" ] && [ -f "$SYMS/$lib" ] || continue
		echo "--- $lib $off"
		"$A2L" -f -C -i -e "$SYMS/$lib" "$off" | sed "s|$ROOT/||; s|$SCUMMVM/||"
	done < "$ROOT/scripts/dev/pile.txt"
fi
echo "APK prêt : build/lol-vr-3d.apk"

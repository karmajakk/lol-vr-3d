# lol-vr-3d dev tools: shared settings. Sourced by the other scripts, not run on its own.
#
# Environment variables (all optional except LOLVR_GAME for the game tests):
#   LOLVR_DEV   work folder (default: <repo>/build/dev)
#   SCUMMVM     ScummVM source tree with the project's patches applied
#               (default: $LOLVR_DEV/scummvm, cloned and patched on first use)
#   LOLVR_GAME  your Lands of Lore folder (the one holding GENERAL.PAK, or its parent)
#   KHRONOS     folder holding the EGL-Registry and OpenGL-Registry clones (headers for Linux tests)
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DEV="${LOLVR_DEV:-$ROOT/build/dev}"
SCUMMVM="${SCUMMVM:-$DEV/scummvm}"
KHRONOS="${KHRONOS:-$DEV/khronos}"
SCUMMVM_TAG="$(grep -m1 '^SCUMMVM_TAG=' "$ROOT/scripts/build.sh" | cut -d'"' -f2)"
LIBRETRO="$SCUMMVM/backends/platform/libretro"
CORE="$LIBRETRO/scummvm_libretro.so"
BIN="$DEV/bin"
mkdir -p "$DEV" "$BIN"

need_scummvm() {
	if [ ! -d "$SCUMMVM/.git" ]; then
		echo "ScummVM $SCUMMVM_TAG -> $SCUMMVM"
		git clone --depth 1 --branch "$SCUMMVM_TAG" https://github.com/scummvm/scummvm.git "$SCUMMVM"
		for p in "$ROOT"/patches/*.patch; do
			echo "patch: $(basename "$p")"
			git -C "$SCUMMVM" apply "$p"
		done
	fi
	cp "$ROOT/core/lite_engines.list" "$LIBRETRO/lite_engines.list"
	cp "$ROOT/core/lolvr_abi.h" "$SCUMMVM/engines/kyra/engine/lolvr_abi.h" # (1.5.5) the structures shared with the app
}

need_khronos() {
	[ -d "$KHRONOS/EGL-Registry/api" ] || git clone --depth 1 https://github.com/KhronosGroup/EGL-Registry.git "$KHRONOS/EGL-Registry"
	[ -d "$KHRONOS/OpenGL-Registry/api" ] || git clone --depth 1 https://github.com/KhronosGroup/OpenGL-Registry.git "$KHRONOS/OpenGL-Registry"
	GL_INCLUDES="-I$KHRONOS/EGL-Registry/api -I$KHRONOS/OpenGL-Registry/api"
}

# (1.27) Basis Universal, for the pictures of the headset's controllers (same pinned version as the app).
need_basisu() {
	"$ROOT/scripts/get_basisu.sh" "$DEV/basisu-src" "$DEV/basisu"
	if [ ! -f "$DEV/basisu/basisu.a" ]; then
		(cd "$DEV/basisu" && g++ -std=c++17 -O2 -w -fno-strict-aliasing -c basisu_transcoder.cpp -o t.o && gcc -O2 -w -c zstddeclib.c -o z.o && ar rcs basisu.a t.o z.o)
	fi
}

# The ScummVM system folder for the tests: settings, kyra.dat; saves in $DEV/saves.
need_sysdir() {
	SYS="$DEV/sys"
	mkdir -p "$SYS/scummvm/extra" "$DEV/saves"
	cp -u "$SCUMMVM/dists/engine-data/kyra.dat" "$SYS/scummvm/extra/"
	cat > "$SYS/scummvm.ini" <<INI
[scummvm]
savepath=$DEV/saves
extrapath=$SYS/scummvm/extra
libretro_playlist_path=$SYS
INI
}

game_dir() {
	: "${LOLVR_GAME:?set LOLVR_GAME to your Lands of Lore folder}"
	local pak
	# (the shallowest one: with the headset's copy, GER/GENERAL.PAK came first and the game did not start)
	pak="$(find "$LOLVR_GAME" -maxdepth 3 -iname GENERAL.PAK -printf '%d %p\n' | sort -n | head -1 | cut -d' ' -f2-)"
	[ -n "$pak" ] || { echo "GENERAL.PAK not found under $LOLVR_GAME"; exit 1; }
	# The game folder is the parent of the DATA folder when there is one (CD version), else the PAK's folder.
	local d; d="$(dirname "$pak")"
	case "$(basename "$d")" in DATA|data) dirname "$d" ;; *) echo "$d" ;; esac
}

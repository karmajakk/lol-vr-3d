#!/usr/bin/env bash
# (1.5) The core and e2e_test watched by AddressSanitizer: each memory write out of bounds, or after a
# free, stops the bench at once and says where (instead of a crash much later, elsewhere).
# Builds in a copy of the ScummVM tree ($DEV/scummvm-asan), so the normal build is untouched.
# (without detect_stack_use_after_return=0, a false "Emulation stack at 1299 KB" warning: ASan moves locals
# elsewhere; the real peak, measured on 2026-12-21, is 41 KB of 1024.)
# Then: ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 $BIN/e2e_asan <same arguments as e2e_test>
# Slow (the whole core, about 20 minutes the first time).
source "$(dirname "$0")/common.sh"
need_scummvm
need_khronos
A="$DEV/scummvm-asan"
mkdir -p "$A"
(cd "$SCUMMVM" && tar --exclude=.git --exclude='*.o' --exclude='*.d' --exclude='*.so' --exclude='*.a' -cf - .) | (cd "$A" && tar xf -)
cd "$A/backends/platform/libretro"
# (1.8.2: the Kyra engine always rebuilt whole: after a change in a header, make kept objects with the old
# layout, and the bench stopped on errors that were not there)
find "$A/engines/kyra" "$A" -path "*kyra*" -name "*.o" -delete
FL="-fsanitize=address -fno-omit-frame-pointer -g"
CFLAGS="$FL" CXXFLAGS="$FL" make LITE=1 FORCE_OPENGLNONE=1 -j"$(nproc)" > "$DEV/asan_build.log" 2>&1 || { tail -20 "$DEV/asan_build.log"; exit 1; }
cd "$ROOT"
g++ -std=c++17 -O1 $FL -Wno-missing-field-initializers -Iapp/src $GL_INCLUDES -I"$A/backends/platform/libretro/deps/libretro-common/include" \
	app/test/e2e_test.cpp app/src/core_host.cpp app/src/dungeon.cpp app/src/dungeon_textures.cpp app/src/dungeon_mesh.cpp app/src/dungeon_stairs.cpp app/src/ui.cpp app/src/ui_compose.cpp app/src/ui_pages.cpp app/src/ui_frame.cpp app/src/tips.cpp app/src/devtools.cpp app/src/room.cpp app/src/props.cpp app/src/mesh.cpp app/src/proctex.cpp \
	app/src/spatial.cpp app/src/crashlog.cpp \
	-o "$BIN/e2e_asan" "$A/backends/platform/libretro/scummvm_libretro.so" /usr/lib/x86_64-linux-gnu/libEGL.so.1 /usr/lib/x86_64-linux-gnu/libGLESv2.so.2 -lpthread -ldl -Wl,-rpath,"$A/backends/platform/libretro"
echo "built $BIN/e2e_asan"

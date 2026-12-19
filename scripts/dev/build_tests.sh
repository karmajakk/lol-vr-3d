#!/usr/bin/env bash
# Builds the Linux test benches into $LOLVR_DEV/bin:
#   scene_test  the app's 3D scene and interface (no game needed): run "scene_test <out> uitest"
#   e2e_test    the real game through the core (needs build_core.sh first)
source "$(dirname "$0")/common.sh"
need_khronos
cd "$ROOT"
GLLIBS="/usr/lib/x86_64-linux-gnu/libEGL.so.1 /usr/lib/x86_64-linux-gnu/libGLESv2.so.2"
g++ -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers $GL_INCLUDES \
	app/test/scene_test.cpp app/src/ui.cpp app/src/ui_compose.cpp app/src/ui_pages.cpp app/src/ui_frame.cpp app/src/devtools.cpp app/src/scene.cpp app/src/room.cpp app/src/props.cpp app/src/mesh.cpp \
	app/src/proctex.cpp app/src/dungeon.cpp app/src/dungeon_textures.cpp app/src/dungeon_mesh.cpp \
	-o "$BIN/scene_test" $GLLIBS -lpthread
echo "built $BIN/scene_test"
if [ -f "$CORE" ]; then
	g++ -std=c++17 -O1 -Wall -Wno-missing-field-initializers -Iapp/src $GL_INCLUDES \
		-I"$LIBRETRO/deps/libretro-common/include" \
		app/test/e2e_test.cpp app/src/core_host.cpp app/src/dungeon.cpp app/src/dungeon_textures.cpp app/src/dungeon_mesh.cpp app/src/ui.cpp app/src/ui_compose.cpp app/src/ui_pages.cpp app/src/ui_frame.cpp app/src/devtools.cpp app/src/room.cpp app/src/props.cpp app/src/mesh.cpp app/src/proctex.cpp \
		app/src/spatial.cpp \
		-o "$BIN/e2e_test" "$CORE" $GLLIBS -lpthread -ldl -Wl,-rpath,"$LIBRETRO"${OPENAL_DIR:+ -Wl,-rpath,$OPENAL_DIR}
	echo "built $BIN/e2e_test"
else
	echo "no core yet: run build_core.sh, then this again, for e2e_test"
fi

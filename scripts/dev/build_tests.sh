#!/usr/bin/env bash
# Builds the Linux test benches into $LOLVR_DEV/bin:
#   scene_test     the app's 3D scene and interface (no game needed): run "scene_test <out> uitest"
#   iso_test       (1.7.0) the CD image (GAME.DAT) extraction, on images it makes (no game); with an image and
#                  a folder as arguments, also a real one compared file by file
#   ambience_test  the room's sound, worked out offline (no game, no screen): checks its levels
#   tex_dump       each generated texture into a PPM picture
#   dungeon_test   the 3D dungeon built straight from the game's files: dungeon_test <DATA> <out> [level]
#   e2e_test       the real game through the core (needs build_core.sh first)
#   host_test      the bare core running, pictures every few seconds (needs build_core.sh first)
source "$(dirname "$0")/common.sh"
need_khronos
need_basisu
cd "$ROOT"
GLLIBS="/usr/lib/x86_64-linux-gnu/libEGL.so.1 /usr/lib/x86_64-linux-gnu/libGLESv2.so.2"
g++ -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers $GL_INCLUDES \
	app/test/scene_test.cpp app/src/ui.cpp app/src/ui_compose.cpp app/src/ui_pages.cpp app/src/ui_frame.cpp app/src/tips.cpp app/src/devtools.cpp app/src/scene.cpp app/src/room.cpp app/src/props.cpp app/src/mesh.cpp \
	app/src/proctex.cpp app/src/dungeon.cpp app/src/dungeon_textures.cpp app/src/dungeon_mesh.cpp app/src/dungeon_stairs.cpp \
	app/src/model3d.cpp app/src/model_image.cpp -Iapp/src -isystem "$DEV/basisu" \
	-o "$BIN/scene_test" "$DEV/basisu/basisu.a" $GLLIBS -lpthread
echo "built $BIN/scene_test"
# (1.5.4) the other benches, so that none can rot unseen
g++ -std=c++17 -O2 -Wall -Wextra -Iapp/src app/test/ambience_test.cpp app/src/ambience.cpp app/src/proctex.cpp -o "$BIN/ambience_test"
# (1.7.0) l'extraction de l'image du CD (GAME.DAT), sans le jeu
g++ -std=c++17 -O2 -Wall -Wextra -Iapp/src app/test/iso_test.cpp app/src/iso_extract.cpp -o "$BIN/iso_test"
# (1.8.1) l'écriture d'un coup des réglages
g++ -std=c++17 -O2 -Wall -Wextra -Iapp/src app/test/file_test.cpp app/src/atomic_file.cpp app/src/devtools.cpp -lpthread -o "$BIN/file_test"
g++ -std=c++17 -O2 -Wall -Wextra -Iapp/src app/test/tex_dump.cpp app/src/proctex.cpp -o "$BIN/tex_dump"
g++ -std=c++17 -O1 -Wall -Wno-missing-field-initializers -Iapp/src $GL_INCLUDES \
	app/test/dungeon_test.cpp app/src/dungeon_textures.cpp app/src/dungeon_mesh.cpp app/src/dungeon_stairs.cpp app/src/dungeon.cpp \
	-o "$BIN/dungeon_test" $GLLIBS
echo "built $BIN/ambience_test, tex_dump, dungeon_test"
if [ -f "$CORE" ]; then
	g++ -std=c++17 -O1 -Wall -Wno-missing-field-initializers -Iapp/src $GL_INCLUDES \
		-I"$LIBRETRO/deps/libretro-common/include" \
		app/test/e2e_test.cpp app/src/model3d.cpp app/src/scene.cpp app/src/core_host.cpp app/src/dungeon.cpp app/src/dungeon_textures.cpp app/src/dungeon_mesh.cpp app/src/dungeon_stairs.cpp app/src/ui.cpp app/src/ui_compose.cpp app/src/ui_pages.cpp app/src/ui_frame.cpp app/src/tips.cpp app/src/devtools.cpp app/src/room.cpp app/src/props.cpp app/src/mesh.cpp app/src/proctex.cpp \
		app/src/spatial.cpp app/src/crashlog.cpp \
		-o "$BIN/e2e_test" "$CORE" $GLLIBS -lpthread -ldl -Wl,-rpath,"$LIBRETRO"${OPENAL_DIR:+ -Wl,-rpath,$OPENAL_DIR}
	echo "built $BIN/e2e_test"
	g++ -std=c++17 -O1 -Wall -Wno-missing-field-initializers -Iapp/src -I"$LIBRETRO/deps/libretro-common/include" \
		app/test/host_test.cpp app/src/core_host.cpp app/src/spatial.cpp app/src/crashlog.cpp \
		-o "$BIN/host_test" "$CORE" -lpthread -ldl -Wl,-rpath,"$LIBRETRO"
	echo "built $BIN/host_test"
else
	echo "no core yet: run build_core.sh, then this again, for e2e_test"
fi

# lol-vr — application Quest. Les bibliothèques déjà compilées (cœur ScummVM, chargeur OpenXR)
# et leurs en-têtes sont copiés dans jni/prebuilt par scripts/build.sh.
LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := retro
LOCAL_SRC_FILES := prebuilt/libretro.so
include $(PREBUILT_SHARED_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := openxr_loader
LOCAL_SRC_FILES := prebuilt/libopenxr_loader.so
LOCAL_EXPORT_C_INCLUDES := $(LOCAL_PATH)/prebuilt/include
include $(PREBUILT_SHARED_LIBRARY)

# (1.27) Basis Universal : décode les images des manettes que donne le casque (scripts/build.sh en copie les sources).
include $(CLEAR_VARS)
LOCAL_MODULE := basisu
LOCAL_SRC_FILES := prebuilt/basisu/basisu_transcoder.cpp prebuilt/basisu/zstddeclib.c
LOCAL_CPPFLAGS := -std=c++17 -O2 -w -fno-strict-aliasing
LOCAL_CFLAGS := -O2 -w -DBASISD_SUPPORT_KTX2=1 -DBASISD_SUPPORT_KTX2_ZSTD=1 -DBASISD_SUPPORT_BC7=0 -DBASISD_SUPPORT_DXT1=0 \
	-DBASISD_SUPPORT_DXT5A=0 -DBASISD_SUPPORT_PVRTC1=0 -DBASISD_SUPPORT_PVRTC2=0 -DBASISD_SUPPORT_ATC=0 -DBASISD_SUPPORT_FXT1=0 \
	-DBASISD_SUPPORT_ETC2_EAC_RG11=0
include $(BUILD_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := lolvr
LOCAL_SRC_FILES := ../../app/src/main_xr.cpp ../../app/src/core_host.cpp \
	../../app/src/util.cpp ../../app/src/audio_out.cpp ../../app/src/mic.cpp ../../app/src/xr_platform.cpp ../../app/src/xr_meta.cpp \
	../../app/src/game.cpp ../../app/src/game_cd.cpp ../../app/src/iso_extract.cpp ../../app/src/input.cpp ../../app/src/settings.cpp ../../app/src/tips.cpp ../../app/src/atomic_file.cpp ../../app/src/placement.cpp \
	../../app/src/game_events.cpp ../../app/src/screen_layout.cpp ../../app/src/decor.cpp ../../app/src/ui_bridge.cpp \
	../../app/src/devreport.cpp ../../app/src/render.cpp ../../app/src/dungeon_view.cpp \
	../../app/src/scene.cpp ../../app/src/room.cpp ../../app/src/props.cpp ../../app/src/mesh.cpp ../../app/src/model3d.cpp ../../app/src/model_image.cpp \
	../../app/src/proctex.cpp ../../app/src/ambience.cpp ../../app/src/ui.cpp ../../app/src/ui_compose.cpp ../../app/src/ui_pages.cpp ../../app/src/ui_frame.cpp \
	../../app/src/dungeon.cpp ../../app/src/dungeon_textures.cpp ../../app/src/dungeon_mesh.cpp ../../app/src/dungeon_stairs.cpp ../../app/src/devtools.cpp ../../app/src/spatial.cpp ../../app/src/crashlog.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH)/prebuilt/include $(LOCAL_PATH)/prebuilt/basisu
LOCAL_CPPFLAGS := -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers
LOCAL_LDLIBS := -llog -landroid -lEGL -lGLESv3 -laaudio -ldl
# Point d'entrée de NativeActivity, fourni par android_native_app_glue.
LOCAL_LDFLAGS := -u ANativeActivity_onCreate
LOCAL_STATIC_LIBRARIES := android_native_app_glue basisu
LOCAL_SHARED_LIBRARIES := retro openxr_loader
include $(BUILD_SHARED_LIBRARY)

$(call import-module,android/native_app_glue)
